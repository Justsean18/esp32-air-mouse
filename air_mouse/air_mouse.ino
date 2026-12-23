// ESP32 air mouse: MPU6050 gyro -> Bluetooth LE mouse
// Hold the MOVE button and turn your wrist to move the cursor.
// Needs the NimBLE-Arduino library, version 2.6.x.
// SPDX-License-Identifier: MIT

#include <Arduino.h>
#include <Wire.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include "motion.h"

// ---- Wiring ----
const int PIN_SDA = 21;
const int PIN_SCL = 22;
const int PIN_LEFT = 25;   // each button connects its pin to GND
const int PIN_RIGHT = 26;
const int PIN_MOVE = 27;   // hold to move the cursor

// ---- Tuning ----
const float COUNTS_PER_DEGREE = 20.0f;  // higher = faster cursor
const float DEADZONE_DPS = 1.0f;        // higher = less shake
const float SMOOTHING = 0.4f;           // 0 to 1, lower = smoother but slower
const float X_SIGN = -1.0f;             // flip if left/right is reversed
const float Y_SIGN = -1.0f;             // flip if up/down is reversed

// ---- MPU6050 ----
const uint8_t MPU_ADDR = 0x68;          // AD0 connected to GND
const float LSB_PER_DPS = 65.5f;        // for the +/-500 deg/s range
const uint32_t LOOP_US = 10000;         // 100 updates per second

// Standard 3-button mouse with X, Y and wheel, report ID 1.
static uint8_t reportMap[] = {
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x01, 0x09, 0x01, 0xA1, 0x00,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01,
    0x95, 0x03, 0x75, 0x01, 0x81, 0x02,  // 3 buttons
    0x95, 0x01, 0x75, 0x05, 0x81, 0x03,  // 5 bits of padding
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38,
    0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06,  // X, Y, wheel
    0xC0, 0xC0};

NimBLEServer* server = nullptr;
NimBLECharacteristic* mouseInput = nullptr;
AxisFilter axisX(COUNTS_PER_DEGREE, DEADZONE_DPS, SMOOTHING);
AxisFilter axisY(COUNTS_PER_DEGREE, DEADZONE_DPS, SMOOTHING);
float biasX = 0, biasZ = 0;
uint8_t lastButtons = 0;
uint32_t lastUs = 0;

bool writeRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

int16_t readWord() {
  uint8_t high = Wire.read();
  uint8_t low = Wire.read();
  return (int16_t)((high << 8) | low);
}

// Reads pitch rate (X) and yaw rate (Z) in degrees per second.
bool readGyro(float& x, float& z) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write((uint8_t)0x43);  // GYRO_XOUT_H
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MPU_ADDR, 6) != 6) return false;
  int16_t rawX = readWord();
  readWord();  // Y (roll) is not used
  int16_t rawZ = readWord();
  x = rawX / LSB_PER_DPS;
  z = rawZ / LSB_PER_DPS;
  return true;
}

bool startMpu() {
  if (!writeRegister(0x6B, 0x01)) return false;  // wake up, use gyro clock
  delay(100);
  return writeRegister(0x1A, 0x03) &&            // low-pass filter, ~42 Hz
         writeRegister(0x1B, 0x08);              // +/-500 deg/s
}

// Measures the gyro offset. Starts again if the board is moved.
void calibrate() {
  const int SAMPLES = 500;
  while (true) {
    Serial.println("Calibrating, keep the board still...");
    float sumX = 0, sumZ = 0;
    float minX = 1e6, maxX = -1e6, minZ = 1e6, maxZ = -1e6;
    int good = 0;
    for (int i = 0; i < SAMPLES; i++) {
      float x, z;
      if (readGyro(x, z)) {
        sumX += x; sumZ += z;
        minX = min(minX, x); maxX = max(maxX, x);
        minZ = min(minZ, z); maxZ = max(maxZ, z);
        good++;
      }
      delay(3);
    }
    if (good > SAMPLES / 2 && maxX - minX < 5.0f && maxZ - minZ < 5.0f) {
      biasX = sumX / good;
      biasZ = sumZ / good;
      Serial.printf("Offset: x=%.2f z=%.2f deg/s\n", biasX, biasZ);
      return;
    }
    Serial.println("Movement or read errors found, trying again.");
  }
}

void startBluetooth() {
  NimBLEDevice::init("Air Mouse");
  NimBLEDevice::setSecurityAuth(true, false, true);  // bonding, no PIN
  server = NimBLEDevice::createServer();
  server->advertiseOnDisconnect(true);

  static NimBLEHIDDevice hid(server);
  hid.setManufacturer("DIY");
  hid.setPnp(0x02, 0xFFFF, 0x0001, 0x0100);  // placeholder IDs
  hid.setHidInfo(0x00, 0x01);
  hid.setReportMap(reportMap, sizeof(reportMap));
  mouseInput = hid.getInputReport(1);
  server->start();

  NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();
  advertising->setName("Air Mouse");
  advertising->setAppearance(0x03C2);  // mouse
  advertising->addServiceUUID(hid.getHidService()->getUUID());
  advertising->start();
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LEFT, INPUT_PULLUP);
  pinMode(PIN_RIGHT, INPUT_PULLUP);
  pinMode(PIN_MOVE, INPUT_PULLUP);

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  while (!startMpu()) {
    Serial.println("MPU6050 not found. Check the wiring.");
    delay(1000);
  }
  calibrate();
  startBluetooth();
  Serial.println("Ready. Pair with 'Air Mouse'.");
  lastUs = micros();
}

void loop() {
  uint32_t now = micros();
  if (now - lastUs < LOOP_US) return;
  float dt = min((now - lastUs) / 1e6f, 0.05f);
  lastUs = now;

  uint8_t buttons = 0;
  if (digitalRead(PIN_LEFT) == LOW) buttons |= 1;
  if (digitalRead(PIN_RIGHT) == LOW) buttons |= 2;

  int8_t dx = 0, dy = 0;
  float x, z;
  if (digitalRead(PIN_MOVE) == LOW && readGyro(x, z)) {
    dx = axisX.update(X_SIGN * (z - biasZ), dt);
    dy = axisY.update(Y_SIGN * (x - biasX), dt);
  } else {
    axisX.reset();
    axisY.reset();
  }

  if (server->getConnectedCount() == 0) return;
  if (dx == 0 && dy == 0 && buttons == lastButtons) return;

  uint8_t report[4] = {buttons, (uint8_t)dx, (uint8_t)dy, 0};
  if (mouseInput->notify(report, sizeof(report))) lastButtons = buttons;
}
