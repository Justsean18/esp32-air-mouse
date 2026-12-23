// Turns gyro readings (degrees per second) into mouse movement.
// No Arduino code in here, so it can be tested on a normal computer.
#pragma once
#include <math.h>
#include <stdint.h>

class AxisFilter {
 public:
  AxisFilter(float countsPerDegree, float deadzoneDps, float smoothing)
      : gain_(countsPerDegree), deadzone_(deadzoneDps), alpha_(smoothing) {}

  // rateDps: turn rate with bias removed. dt: seconds since the last call.
  // Returns the mouse counts to send, from -127 to 127.
  int8_t update(float rateDps, float dt) {
    smoothed_ += alpha_ * (rateDps - smoothed_);

    // Ignore tiny movement. Subtracting the deadzone avoids a sudden jump.
    float rate = 0.0f;
    if (smoothed_ > deadzone_) rate = smoothed_ - deadzone_;
    if (smoothed_ < -deadzone_) rate = smoothed_ + deadzone_;

    // Keep the fraction, so slow movement is not lost to rounding.
    float total = rate * dt * gain_ + remainder_;
    float whole = truncf(total);
    if (whole > 127.0f) whole = 127.0f;
    if (whole < -127.0f) whole = -127.0f;
    remainder_ = total - whole;
    if (remainder_ > 1.0f) remainder_ = 1.0f;
    if (remainder_ < -1.0f) remainder_ = -1.0f;
    return static_cast<int8_t>(whole);
  }

  void reset() { smoothed_ = 0.0f; remainder_ = 0.0f; }

 private:
  float gain_, deadzone_, alpha_;
  float smoothed_ = 0.0f, remainder_ = 0.0f;
};
