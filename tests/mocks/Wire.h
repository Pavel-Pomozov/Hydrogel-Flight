#pragma once

#include <stdint.h>

extern bool mockSht30Failure;
extern float mockTemperatureC;
extern float mockHumidityPercent;

class TwoWire {
 public:
  void setSDA(uint8_t pin) { sda_ = pin; }
  void setSCL(uint8_t pin) { scl_ = pin; }
  void begin() {}
  void beginTransmission(uint8_t address) { address_ = address; }
  size_t write(uint8_t) { return 1; }
  uint8_t endTransmission(bool = true) { return mockSht30Failure ? 4 : 0; }
  uint8_t requestFrom(uint8_t address, uint8_t count);
  int read();

 private:
  uint8_t sda_ = 0;
  uint8_t scl_ = 0;
  uint8_t address_ = 0;
  uint8_t response_[6] = {0};
  uint8_t responseIndex_ = 0;
};

extern TwoWire Wire1;

