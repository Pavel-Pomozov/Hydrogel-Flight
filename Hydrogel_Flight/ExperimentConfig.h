#pragma once

#include <Arduino.h>

// All values in this file are assumptions until they are verified on the
// actual MicroLab carrier, driver board, fluid system, and hydrogel recipe.
// Keep the pin map and calibration values in one place so flight changes do
// not require edits to the experiment state machine.
namespace HydrogelConfig {

// The MicroLab library reserves GPIO 20 and 21 for its coprocessor UART.
constexpr uint8_t PIN_I2C_SDA = 2;
constexpr uint8_t PIN_I2C_SCL = 3;
constexpr uint8_t PIN_PUMP_WATER = 4;
constexpr uint8_t PIN_PUMP_PBS = 5;
constexpr uint8_t PIN_OPTICAL_LED_1 = 6;
constexpr uint8_t PIN_OPTICAL_LED_2 = 7;
constexpr uint8_t PIN_MIXER = 8;
constexpr uint8_t PIN_FAN = 9;
constexpr uint8_t PIN_CLEARING_VALVE = 10;
constexpr uint8_t PIN_INLET_CLEAR = 11;
constexpr uint8_t PIN_VISION_UNIFORM = 12;
constexpr uint8_t PIN_OPTICAL_SENSOR = 28;

constexpr uint8_t ACTUATOR_ON = HIGH;
constexpr uint8_t ACTUATOR_OFF = LOW;
constexpr uint8_t INLET_CLEAR_LEVEL = HIGH;
constexpr uint8_t VISION_UNIFORM_LEVEL = HIGH;

constexpr uint8_t SHT30_I2C_ADDRESS = 0x44;
constexpr uint8_t ADC_BITS = 12;
constexpr float ADC_REFERENCE_VOLTS = 3.3f;

// Keep false during bench integration. Set true only after all fluid volumes,
// polarities, and limits have been validated with the assembled hardware.
constexpr bool AUTO_START_ON_BOOT = false;
constexpr uint32_t AUTO_START_DELAY_MS = 5000UL;

// A theoretical digital vision result is accepted on PIN_VISION_UNIFORM.
// The dashboard mix_uniform_cmd control is also accepted as a manual override.
constexpr bool USE_VISION_UNIFORM_PIN = true;

// The camera is part of the scientific record, so initialization failure is
// fatal by default. Set false only for dry state-machine testing.
constexpr bool REQUIRE_CAMERA = true;
constexpr const char* CAMERA_RESOLUTION = "VGA";
constexpr const char* CAMERA_LED_MODE = "auto";

// Default operator controls. Pump values are motor ON-times, not calibrated
// volumes. These are conservative bench placeholders and must be replaced by
// measured values for the selected tubing and fluid head.
constexpr int DEFAULT_WATER_PUMP_MS = 3000;
constexpr int DEFAULT_PBS_PUMP_MS = 5000;
constexpr int DEFAULT_MIX_CYCLE_MS = 30000;
constexpr float DEFAULT_GEL_TARGET_PERCENT = 35.0f;
constexpr int DEFAULT_GEL_MAX_MINUTES = 60;
constexpr int DEFAULT_CAPTURE_MINUTES = 180;

constexpr int MIN_WATER_PUMP_MS = 100;
constexpr int MAX_WATER_PUMP_MS = 30000;
constexpr int MIN_PBS_PUMP_MS = 100;
constexpr int MAX_PBS_PUMP_MS = 60000;
constexpr int MIN_GEL_MAX_MINUTES = 1;
constexpr int MAX_GEL_MAX_MINUTES = 720;
constexpr int MIN_CAPTURE_MINUTES = 1;
constexpr int MAX_CAPTURE_MINUTES = 2880;
constexpr float MIN_GEL_TARGET_PERCENT = 1.0f;
constexpr float MAX_GEL_TARGET_PERCENT = 95.0f;

#ifdef HYDROGEL_HOST_TEST
constexpr uint32_t MILLISECOND_SCALE = 1UL;
constexpr uint32_t MINUTE_MS = 100UL;
constexpr uint32_t TELEMETRY_INTERVAL_MS = 40UL;
constexpr uint32_t TEMPERATURE_INTERVAL_MS = 15UL;
constexpr uint32_t INPUT_DEBOUNCE_MS = 3UL;
constexpr uint32_t SHT30_CONVERSION_MS = 1UL;
constexpr uint32_t MIN_MIX_CYCLE_MS = 20UL;
constexpr uint32_t MAX_MIX_CYCLE_MS = 100UL;
constexpr uint32_t MAX_TOTAL_MIXING_MS = 220UL;
constexpr uint32_t OPTICAL_INTERVAL_MS = 12UL;
constexpr uint32_t OPTICAL_LED_SETTLE_MS = 1UL;
constexpr uint8_t OPTICAL_SAMPLES = 3;
constexpr uint8_t OPTICAL_REFERENCE_SAMPLES = 3;
constexpr uint32_t MIN_GELATION_MS = 20UL;
constexpr uint8_t GEL_CONFIRMATION_READINGS = 3;
constexpr uint32_t GELATION_PHOTO_INTERVAL_MS = 70UL;
constexpr uint32_t PBS_PULSE_ON_MS = 15UL;
constexpr uint32_t PBS_PULSE_OFF_MS = 5UL;
constexpr uint32_t VALVE_OPEN_MS = 12UL;
constexpr uint32_t VALVE_SETTLE_MS = 8UL;
constexpr uint32_t TIMELAPSE_INTERVAL_MS = 30UL;
constexpr uint32_t CAMERA_PICTURE_COOLDOWN_MS = 12UL;
constexpr uint32_t CAMERA_RESPONSE_TIMEOUT_MS = 40UL;
constexpr uint32_t CAMERA_RETRY_INTERVAL_MS = 8UL;
#else
constexpr uint32_t MILLISECOND_SCALE = 1UL;
constexpr uint32_t MINUTE_MS = 60000UL;
constexpr uint32_t TELEMETRY_INTERVAL_MS = 1000UL;
constexpr uint32_t TEMPERATURE_INTERVAL_MS = 1000UL;
constexpr uint32_t INPUT_DEBOUNCE_MS = 50UL;
constexpr uint32_t SHT30_CONVERSION_MS = 20UL;
constexpr uint32_t MIN_MIX_CYCLE_MS = 30000UL;  // VGA camera cooldown is 25 s.
constexpr uint32_t MAX_MIX_CYCLE_MS = 300000UL;
constexpr uint32_t MAX_TOTAL_MIXING_MS = 600000UL;
constexpr uint32_t OPTICAL_INTERVAL_MS = 1000UL;
constexpr uint32_t OPTICAL_LED_SETTLE_MS = 5UL;
constexpr uint8_t OPTICAL_SAMPLES = 16;
constexpr uint8_t OPTICAL_REFERENCE_SAMPLES = 8;
constexpr uint32_t MIN_GELATION_MS = 60000UL;
constexpr uint8_t GEL_CONFIRMATION_READINGS = 5;
constexpr uint32_t GELATION_PHOTO_INTERVAL_MS = 300000UL;
constexpr uint32_t PBS_PULSE_ON_MS = 1000UL;
constexpr uint32_t PBS_PULSE_OFF_MS = 500UL;
constexpr uint32_t VALVE_OPEN_MS = 1500UL;
constexpr uint32_t VALVE_SETTLE_MS = 1000UL;
constexpr uint32_t TIMELAPSE_INTERVAL_MS = 60000UL;
constexpr uint32_t CAMERA_PICTURE_COOLDOWN_MS = 25000UL;  // VGA.
constexpr uint32_t CAMERA_RESPONSE_TIMEOUT_MS = 10000UL;
constexpr uint32_t CAMERA_RETRY_INTERVAL_MS = 2000UL;
#endif

constexpr uint8_t MAX_BLOCKAGE_CLEAR_ATTEMPTS = 3;
constexpr uint8_t MAX_CAMERA_FAILURES = 3;
constexpr uint8_t MAX_TEMPERATURE_FAILURES = 3;

constexpr float TEMPERATURE_NOMINAL_MIN_C = 18.0f;
constexpr float TEMPERATURE_NOMINAL_MAX_C = 30.0f;
constexpr float FAN_ON_C = 28.0f;
constexpr float FAN_OFF_C = 27.0f;
constexpr float TEMPERATURE_HARD_LIMIT_C = 40.0f;

// The reference is measured automatically from the mixed liquid immediately
// before gelation. Set this false only after obtaining stable external values.
constexpr bool AUTO_CALIBRATE_OPTICAL_REFERENCE = true;
constexpr float MANUAL_REFERENCE_LED_1_COUNTS = 2500.0f;
constexpr float MANUAL_REFERENCE_LED_2_COUNTS = 2500.0f;
constexpr float MIN_REFERENCE_SIGNAL_COUNTS = 100.0f;

}  // namespace HydrogelConfig
