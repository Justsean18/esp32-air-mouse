# ESP32 Air Mouse

A Bluetooth mouse you move by turning your wrist. It uses an ESP32 and an MPU6050 gyro, and needs no receiver or app on the computer.

**Status: first version. Not yet compiled for or tested on an ESP32.**

## Parts

- ESP32 dev board (ESP32-WROOM-32)
- MPU6050 module
- 3 push buttons

## Wiring

| Part | ESP32 pin |
|---|---|
| MPU6050 VCC | 3.3V |
| MPU6050 GND | GND |
| MPU6050 SDA | GPIO 21 |
| MPU6050 SCL | GPIO 22 |
| MPU6050 AD0 | GND |
| Left click button | GPIO 25 to GND |
| Right click button | GPIO 26 to GND |
| Move button | GPIO 27 to GND |

## Setup

1. Install the ESP32 board package in the Arduino IDE.
2. Install the **NimBLE-Arduino** library, version 2.6.x.
3. Open `air_mouse/air_mouse.ino` and upload it.
4. Keep the board still for about 2 seconds while it calibrates.
5. Pair your computer or phone with **Air Mouse**.
6. Hold the move button and turn your wrist.

## How it works

The gyro measures how fast the board is turning. The code removes the sensor's offset, smooths the signal, ignores tiny shakes and sends the result as mouse movement 100 times a second. Letting go of the move button freezes the cursor, so you can reposition your hand.

Speed, smoothing and direction settings are at the top of `air_mouse.ino`.

## Limits

- Movement is relative, like a normal mouse. It does not know where on the screen you are pointing.
- Tilting the board sideways mixes the two directions.

## Next steps

- [ ] Compile, test on hardware and tune the settings
- [ ] Correct for tilt using the accelerometer
- [ ] Battery and case

## License

MIT
