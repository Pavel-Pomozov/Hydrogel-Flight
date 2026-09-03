#pragma once

#include <stddef.h>
#include <stdint.h>

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define INPUT_PULLDOWN 3

extern uint32_t mockMillis;
extern int mockPinModes[64];
extern int mockPinValues[64];
extern int mockOpticalDarkCounts;
extern int mockOpticalLed1SignalCounts;
extern int mockOpticalLed2SignalCounts;
extern uint8_t mockAdcBits;

uint32_t millis();
void delay(uint32_t ms);
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);
int analogRead(uint8_t pin);
void analogReadResolution(uint8_t bits);

class HardwareSerial {
 public:
  template <typename T>
  void print(const T&) {}
  template <typename T>
  void println(const T&) {}
  void println() {}
};

