#include "Arduino.h"
#include "MicroLab.h"
#include "Wire.h"

#include <algorithm>
#include <cmath>

uint32_t mockMillis = 0;
int mockPinModes[64] = {0};
int mockPinValues[64] = {0};
int mockOpticalDarkCounts = 100;
int mockOpticalLed1SignalCounts = 3000;
int mockOpticalLed2SignalCounts = 3000;
uint8_t mockAdcBits = 10;

bool mockSht30Failure = false;
float mockTemperatureC = 24.0f;
float mockHumidityPercent = 45.0f;

TwoWire Wire1;
MicroLabClass MicroLab;

uint32_t millis() { return mockMillis; }

void delay(uint32_t ms) { mockMillis += ms; }

void pinMode(uint8_t pin, uint8_t mode) { mockPinModes[pin] = mode; }

void digitalWrite(uint8_t pin, uint8_t value) { mockPinValues[pin] = value; }

int digitalRead(uint8_t pin) { return mockPinValues[pin]; }

int analogRead(uint8_t) {
  if (mockPinValues[6] == HIGH) {
    return mockOpticalDarkCounts + mockOpticalLed1SignalCounts;
  }
  if (mockPinValues[7] == HIGH) {
    return mockOpticalDarkCounts + mockOpticalLed2SignalCounts;
  }
  return mockOpticalDarkCounts;
}

void analogReadResolution(uint8_t bits) { mockAdcBits = bits; }

static uint8_t crc8(const uint8_t* data, size_t length) {
  uint8_t crc = 0xFF;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x31)
                         : static_cast<uint8_t>(crc << 1);
    }
  }
  return crc;
}

uint8_t TwoWire::requestFrom(uint8_t, uint8_t count) {
  if (mockSht30Failure || count != 6) return 0;
  const float boundedTemperature =
      std::max(-45.0f, std::min(130.0f, mockTemperatureC));
  const float boundedHumidity =
      std::max(0.0f, std::min(100.0f, mockHumidityPercent));
  const uint16_t rawTemperature = static_cast<uint16_t>(
      std::lround((boundedTemperature + 45.0f) * 65535.0f / 175.0f));
  const uint16_t rawHumidity = static_cast<uint16_t>(
      std::lround(boundedHumidity * 65535.0f / 100.0f));
  response_[0] = static_cast<uint8_t>(rawTemperature >> 8);
  response_[1] = static_cast<uint8_t>(rawTemperature & 0xFF);
  response_[2] = crc8(response_, 2);
  response_[3] = static_cast<uint8_t>(rawHumidity >> 8);
  response_[4] = static_cast<uint8_t>(rawHumidity & 0xFF);
  response_[5] = crc8(response_ + 3, 2);
  responseIndex_ = 0;
  return 6;
}

int TwoWire::read() {
  if (responseIndex_ >= 6) return -1;
  return response_[responseIndex_++];
}

