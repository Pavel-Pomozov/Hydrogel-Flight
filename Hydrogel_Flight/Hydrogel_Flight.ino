//test
#include <Arduino.h>
#include <MicroLab.h>
#include <Wire.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "ExperimentConfig.h"

using namespace HydrogelConfig;

enum class ExperimentState : uint8_t {
  INITIAL_TEMPERATURE,
  WAITING_FOR_START,
  WATER_INJECTION,
  MIXING,
  MIX_CAPTURE_WAIT,
  OPTICAL_CALIBRATION,
  GELATION,
  BLOCKAGE_CHECK,
  BLOCKAGE_CLEARING,
  BLOCKAGE_SETTLE,
  PBS_INJECTION,
  DATA_CAPTURE,
  COMPLETE,
  FAULT
};

enum class FaultCode : uint8_t {
  NONE = 0,
  INVALID_PIN_MAP = 1,
  CONTROL_LINK_ERROR = 2,
  TEMPERATURE_SENSOR_ERROR = 3,
  OVER_TEMPERATURE = 4,
  CAMERA_INITIALIZATION_ERROR = 5,
  CAMERA_CAPTURE_ERROR = 6,
  MIXING_TIMEOUT = 7,
  OPTICAL_REFERENCE_TOO_LOW = 8,
  GELATION_TIMEOUT = 9,
  BLOCKAGE_NOT_CLEARED = 10,
  ABORTED_BY_OPERATOR = 11
};

struct DebouncedInput {
  bool rawActive;
  bool stableActive;
  uint32_t changedAtMs;
};

struct OpticalReading {
  uint16_t darkCounts;
  uint16_t led1Counts;
  uint16_t led2Counts;
  float darkVolts;
  float led1Volts;
  float led2Volts;
  float correctedLed1Counts;
  float correctedLed2Counts;
  float turbidityPercent;
  bool valid;
};

// Dashboard-bound control values. Values are clamped before every use.
int controlStart = 0;
int controlAbort = 0;
int controlReset = 0;
int controlMixUniform = 0;
int controlWaterPumpMs = DEFAULT_WATER_PUMP_MS;
int controlPbsPumpMs = DEFAULT_PBS_PUMP_MS;
int controlMixCycleMs = DEFAULT_MIX_CYCLE_MS;
float controlGelTargetPercent = DEFAULT_GEL_TARGET_PERCENT;
int controlGelMaxMinutes = DEFAULT_GEL_MAX_MINUTES;
int controlCaptureMinutes = DEFAULT_CAPTURE_MINUTES;
int controlManualPicture = 0;

ExperimentState currentState = ExperimentState::INITIAL_TEMPERATURE;
FaultCode currentFault = FaultCode::NONE;
uint32_t stateEnteredAtMs = 0;
uint32_t experimentStartedAtMs = 0;
bool experimentHasStarted = false;

bool pumpWaterOn = false;
bool pumpPbsOn = false;
bool mixerOn = false;
bool fanOn = false;
bool clearingValveOn = false;

DebouncedInput inletClearInput = {false, false, 0};
DebouncedInput visionUniformInput = {false, false, 0};

float temperatureC = -999.0f;
float humidityPercent = -999.0f;
bool temperatureValid = false;
uint8_t consecutiveTemperatureFailures = 0;
uint32_t lastTemperatureReadAtMs = 0;
bool initialTemperatureReviewed = false;

OpticalReading latestOptical = {0, 0, 0, 0.0f, 0.0f, 0.0f,
                                0.0f, 0.0f, 0.0f, false};
float opticalReferenceLed1Counts = 0.0f;
float opticalReferenceLed2Counts = 0.0f;
float opticalReferenceSumLed1 = 0.0f;
float opticalReferenceSumLed2 = 0.0f;
uint8_t opticalReferenceSamplesCollected = 0;
uint8_t gelConfirmationCount = 0;
uint32_t lastOpticalReadAtMs = 0;
uint32_t gelationStartedAtMs = 0;
uint32_t lastGelationPhotoAtMs = 0;

bool cameraConfigured = false;
bool cameraRequestOutstanding = false;
bool cameraHasTakenPicture = false;
uint8_t consecutiveCameraFailures = 0;
uint32_t cameraRequestedAtMs = 0;
uint32_t lastCameraRequestAtMs = 0;
uint32_t lastCameraAttemptAtMs = 0;

uint32_t mixingStartedAtMs = 0;
uint8_t blockageClearAttempts = 0;
uint32_t pbsDeliveredOnTimeMs = 0;
uint32_t pbsPulseChangedAtMs = 0;
uint32_t dataCaptureStartedAtMs = 0;
uint32_t lastTimelapsePhotoAtMs = 0;
uint32_t lastTelemetryAtMs = 0;

// Forward declarations keep this sketch valid both in the Arduino build and
// in the host-side C++ test harness.
void setFault(FaultCode code, const char* eventName);
void transitionTo(ExperimentState next, const char* eventName);
void beginOpticalCalibration();
void beginPbsInjection();
void beginBlockageClearing();
void beginDataCapture();

template <typename T>
T clampValue(T value, T low, T high) {
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

bool elapsedAtLeast(uint32_t now, uint32_t start, uint32_t interval) {
  return static_cast<uint32_t>(now - start) >= interval;
}

void writeActuator(uint8_t pin, bool on) {
  digitalWrite(pin, on ? ACTUATOR_ON : ACTUATOR_OFF);
}

void setPumpWater(bool on) {
  pumpWaterOn = on;
  writeActuator(PIN_PUMP_WATER, on);
}

void setPumpPbs(bool on) {
  pumpPbsOn = on;
  writeActuator(PIN_PUMP_PBS, on);
}

void setMixer(bool on) {
  mixerOn = on;
  writeActuator(PIN_MIXER, on);
}

void setFan(bool on) {
  fanOn = on;
  writeActuator(PIN_FAN, on);
}

void setClearingValve(bool on) {
  clearingValveOn = on;
  writeActuator(PIN_CLEARING_VALVE, on);
}

void setOpticalLeds(bool led1On, bool led2On) {
  writeActuator(PIN_OPTICAL_LED_1, led1On);
  writeActuator(PIN_OPTICAL_LED_2, led2On);
}

void stopHazardousOutputs() {
  setPumpWater(false);
  setPumpPbs(false);
  setMixer(false);
  setClearingValve(false);
  setOpticalLeds(false, false);
}

bool validatePinMap() {
  const uint8_t pins[] = {
      PIN_I2C_SDA,          PIN_I2C_SCL,        PIN_PUMP_WATER,
      PIN_PUMP_PBS,         PIN_OPTICAL_LED_1,  PIN_OPTICAL_LED_2,
      PIN_MIXER,            PIN_FAN,            PIN_CLEARING_VALVE,
      PIN_INLET_CLEAR,      PIN_VISION_UNIFORM, PIN_OPTICAL_SENSOR};
  const size_t count = sizeof(pins) / sizeof(pins[0]);
  for (size_t i = 0; i < count; ++i) {
    if (pins[i] == 20 || pins[i] == 21) return false;
    for (size_t j = i + 1; j < count; ++j) {
      if (pins[i] == pins[j]) return false;
    }
  }
  return true;
}

void clampControls() {
  controlWaterPumpMs =
      clampValue(controlWaterPumpMs, MIN_WATER_PUMP_MS, MAX_WATER_PUMP_MS);
  controlPbsPumpMs =
      clampValue(controlPbsPumpMs, MIN_PBS_PUMP_MS, MAX_PBS_PUMP_MS);
  controlMixCycleMs = clampValue(
      controlMixCycleMs, static_cast<int>(MIN_MIX_CYCLE_MS),
      static_cast<int>(MAX_MIX_CYCLE_MS));
  controlGelTargetPercent =
      clampValue(controlGelTargetPercent, MIN_GEL_TARGET_PERCENT,
                 MAX_GEL_TARGET_PERCENT);
  controlGelMaxMinutes =
      clampValue(controlGelMaxMinutes, MIN_GEL_MAX_MINUTES,
                 MAX_GEL_MAX_MINUTES);
  controlCaptureMinutes =
      clampValue(controlCaptureMinutes, MIN_CAPTURE_MINUTES,
                 MAX_CAPTURE_MINUTES);
}

bool readActiveLevel(uint8_t pin, uint8_t activeLevel) {
  return digitalRead(pin) == activeLevel;
}

void seedDebouncedInput(DebouncedInput& input, bool active, uint32_t now) {
  input.rawActive = active;
  input.stableActive = active;
  input.changedAtMs = now;
}

void updateDebouncedInput(DebouncedInput& input, bool active, uint32_t now) {
  if (active != input.rawActive) {
    input.rawActive = active;
    input.changedAtMs = now;
  }
  if (input.stableActive != input.rawActive &&
      elapsedAtLeast(now, input.changedAtMs, INPUT_DEBOUNCE_MS)) {
    input.stableActive = input.rawActive;
  }
}

void serviceDigitalInputs(uint32_t now) {
  updateDebouncedInput(
      inletClearInput,
      readActiveLevel(PIN_INLET_CLEAR, INLET_CLEAR_LEVEL), now);
  updateDebouncedInput(
      visionUniformInput,
      readActiveLevel(PIN_VISION_UNIFORM, VISION_UNIFORM_LEVEL), now);
}

uint8_t sht30Crc(const uint8_t* data, size_t length) {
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

bool readSht30(float& outTemperatureC, float& outHumidityPercent) {
  Wire1.beginTransmission(SHT30_I2C_ADDRESS);
  Wire1.write(0x24);  // high-repeatability single-shot, no clock stretching
  Wire1.write(0x00);
  if (Wire1.endTransmission() != 0) return false;

  MicroLab.delay(SHT30_CONVERSION_MS);
  if (Wire1.requestFrom(SHT30_I2C_ADDRESS, static_cast<uint8_t>(6)) != 6) {
    return false;
  }

  uint8_t bytes[6];
  for (uint8_t i = 0; i < 6; ++i) bytes[i] = Wire1.read();
  if (sht30Crc(bytes, 2) != bytes[2] || sht30Crc(bytes + 3, 2) != bytes[5]) {
    return false;
  }

  const uint16_t rawTemperature =
      (static_cast<uint16_t>(bytes[0]) << 8) | bytes[1];
  const uint16_t rawHumidity =
      (static_cast<uint16_t>(bytes[3]) << 8) | bytes[4];
  outTemperatureC =
      -45.0f + 175.0f * static_cast<float>(rawTemperature) / 65535.0f;
  outHumidityPercent =
      100.0f * static_cast<float>(rawHumidity) / 65535.0f;
  return isfinite(outTemperatureC) && isfinite(outHumidityPercent);
}

void serviceTemperature(uint32_t now) {
  if (!elapsedAtLeast(now, lastTemperatureReadAtMs,
                      TEMPERATURE_INTERVAL_MS)) {
    return;
  }
  lastTemperatureReadAtMs = now;

  float measuredTemperature = 0.0f;
  float measuredHumidity = 0.0f;
  if (!readSht30(measuredTemperature, measuredHumidity)) {
    temperatureValid = false;
    if (consecutiveTemperatureFailures < 255) {
      ++consecutiveTemperatureFailures;
    }
    if (consecutiveTemperatureFailures >= MAX_TEMPERATURE_FAILURES &&
        currentState != ExperimentState::FAULT) {
      setFan(false);
      setFault(FaultCode::TEMPERATURE_SENSOR_ERROR, "temperature_sensor_fault");
    }
    return;
  }

  temperatureC = measuredTemperature;
  humidityPercent = measuredHumidity;
  temperatureValid = true;
  consecutiveTemperatureFailures = 0;

  if (temperatureC >= TEMPERATURE_HARD_LIMIT_C &&
      currentState != ExperimentState::FAULT) {
    setFan(true);
    setFault(FaultCode::OVER_TEMPERATURE, "hard_temperature_limit");
    return;
  }

  if (temperatureC >= FAN_ON_C) {
    setFan(true);
  } else if (temperatureC <= FAN_OFF_C) {
    setFan(false);
  }
}

uint16_t averageAnalogCounts() {
  uint32_t total = 0;
  for (uint8_t i = 0; i < OPTICAL_SAMPLES; ++i) {
    total += static_cast<uint16_t>(analogRead(PIN_OPTICAL_SENSOR));
    if (i + 1 < OPTICAL_SAMPLES) MicroLab.delay(1);
  }
  return static_cast<uint16_t>(total / OPTICAL_SAMPLES);
}

float countsToVolts(uint16_t counts) {
  const uint32_t fullScale = (1UL << ADC_BITS) - 1UL;
  return ADC_REFERENCE_VOLTS * static_cast<float>(counts) /
         static_cast<float>(fullScale);
}

void calculateTurbidity() {
  if (opticalReferenceLed1Counts <= 0.0f ||
      opticalReferenceLed2Counts <= 0.0f) {
    latestOptical.turbidityPercent = 0.0f;
    return;
  }
  const float transmission1 =
      latestOptical.correctedLed1Counts / opticalReferenceLed1Counts;
  const float transmission2 =
      latestOptical.correctedLed2Counts / opticalReferenceLed2Counts;
  const float meanTransmission = 0.5f * (transmission1 + transmission2);
  latestOptical.turbidityPercent =
      clampValue(100.0f * (1.0f - meanTransmission), 0.0f, 100.0f);
}

void takeOpticalReading() {
  setOpticalLeds(false, false);
  MicroLab.delay(OPTICAL_LED_SETTLE_MS);
  latestOptical.darkCounts = averageAnalogCounts();

  setOpticalLeds(true, false);
  MicroLab.delay(OPTICAL_LED_SETTLE_MS);
  latestOptical.led1Counts = averageAnalogCounts();
  setOpticalLeds(false, false);

  MicroLab.delay(OPTICAL_LED_SETTLE_MS);
  setOpticalLeds(false, true);
  MicroLab.delay(OPTICAL_LED_SETTLE_MS);
  latestOptical.led2Counts = averageAnalogCounts();
  setOpticalLeds(false, false);

  latestOptical.darkVolts = countsToVolts(latestOptical.darkCounts);
  latestOptical.led1Volts = countsToVolts(latestOptical.led1Counts);
  latestOptical.led2Volts = countsToVolts(latestOptical.led2Counts);
  latestOptical.correctedLed1Counts =
      fmaxf(0.0f, static_cast<float>(latestOptical.led1Counts) -
                       static_cast<float>(latestOptical.darkCounts));
  latestOptical.correctedLed2Counts =
      fmaxf(0.0f, static_cast<float>(latestOptical.led2Counts) -
                       static_cast<float>(latestOptical.darkCounts));
  latestOptical.valid = true;
  calculateTurbidity();
  lastOpticalReadAtMs = millis();
}

const char* stateName(ExperimentState state) {
  switch (state) {
    case ExperimentState::INITIAL_TEMPERATURE: return "initial_temperature";
    case ExperimentState::WAITING_FOR_START: return "waiting_for_start";
    case ExperimentState::WATER_INJECTION: return "water_injection";
    case ExperimentState::MIXING: return "mixing";
    case ExperimentState::MIX_CAPTURE_WAIT: return "mix_capture_wait";
    case ExperimentState::OPTICAL_CALIBRATION: return "optical_calibration";
    case ExperimentState::GELATION: return "gelation";
    case ExperimentState::BLOCKAGE_CHECK: return "blockage_check";
    case ExperimentState::BLOCKAGE_CLEARING: return "blockage_clearing";
    case ExperimentState::BLOCKAGE_SETTLE: return "blockage_settle";
    case ExperimentState::PBS_INJECTION: return "pbs_injection";
    case ExperimentState::DATA_CAPTURE: return "data_capture";
    case ExperimentState::COMPLETE: return "complete";
    case ExperimentState::FAULT: return "fault";
  }
  return "unknown";
}

int phaseNumber(ExperimentState state) {
  switch (state) {
    case ExperimentState::INITIAL_TEMPERATURE:
    case ExperimentState::WAITING_FOR_START: return 1;
    case ExperimentState::WATER_INJECTION:
    case ExperimentState::MIXING:
    case ExperimentState::MIX_CAPTURE_WAIT: return 2;
    case ExperimentState::OPTICAL_CALIBRATION:
    case ExperimentState::GELATION: return 3;
    case ExperimentState::BLOCKAGE_CHECK:
    case ExperimentState::BLOCKAGE_CLEARING:
    case ExperimentState::BLOCKAGE_SETTLE:
    case ExperimentState::PBS_INJECTION: return 4;
    case ExperimentState::DATA_CAPTURE:
    case ExperimentState::COMPLETE: return 5;
    case ExperimentState::FAULT: return 0;
  }
  return 0;
}

int stepNumber(ExperimentState state) {
  switch (state) {
    case ExperimentState::INITIAL_TEMPERATURE:
    case ExperimentState::WAITING_FOR_START: return 2;
    case ExperimentState::WATER_INJECTION: return 3;
    case ExperimentState::MIXING: return 4;
    case ExperimentState::MIX_CAPTURE_WAIT: return 6;
    case ExperimentState::OPTICAL_CALIBRATION: return 9;
    case ExperimentState::GELATION: return 10;
    case ExperimentState::PBS_INJECTION: return 11;
    case ExperimentState::BLOCKAGE_CHECK:
    case ExperimentState::BLOCKAGE_CLEARING:
    case ExperimentState::BLOCKAGE_SETTLE: return 12;
    case ExperimentState::DATA_CAPTURE: return 13;
    case ExperimentState::COMPLETE: return 14;
    case ExperimentState::FAULT: return 0;
  }
  return 0;
}

bool mixingIsUniform() {
  const bool pinVerdict =
      USE_VISION_UNIFORM_PIN && visionUniformInput.stableActive;
  return pinVerdict || controlMixUniform != 0;
}

void publishEvent(const char* eventName) {
  if (eventName != nullptr && eventName[0] != '\0') {
    MicroLab.write("event", eventName);
    MicroLab.serial.print("[EVENT] ");
    MicroLab.serial.println(eventName);
  }
}

void publishTelemetry(uint32_t now) {
  if (!elapsedAtLeast(now, lastTelemetryAtMs, TELEMETRY_INTERVAL_MS)) return;
  lastTelemetryAtMs = now;

  // Eighteen lines per frame leave room in MicroLab's 20-line outbound queue
  // for state-transition events without exceeding the one-second flush cap.
  MicroLab.write("phase", phaseNumber(currentState));
  MicroLab.write("step", stepNumber(currentState));
  MicroLab.write("state", stateName(currentState));
  MicroLab.write("fault_code", static_cast<int>(currentFault));
  MicroLab.write("temperature_c", temperatureC);
  MicroLab.write("humidity_pct", humidityPercent);
  MicroLab.write("fan_on", fanOn ? 1 : 0);
  MicroLab.write("optical_dark_v", latestOptical.darkVolts);
  MicroLab.write("optical_led1_v", latestOptical.led1Volts);
  MicroLab.write("optical_led2_v", latestOptical.led2Volts);
  MicroLab.write("turbidity_pct", latestOptical.turbidityPercent);
  MicroLab.write("pump_a_on", pumpWaterOn ? 1 : 0);
  MicroLab.write("pump_b_on", pumpPbsOn ? 1 : 0);
  MicroLab.write("mixer_on", mixerOn ? 1 : 0);
  MicroLab.write("valve_on", clearingValveOn ? 1 : 0);
  MicroLab.write("inlet_clear", inletClearInput.stableActive ? 1 : 0);
  MicroLab.write("mix_uniform", mixingIsUniform() ? 1 : 0);
  const uint32_t elapsedSeconds =
      experimentHasStarted ? (now - experimentStartedAtMs) / 1000UL : 0UL;
  MicroLab.write("elapsed_s", static_cast<int>(elapsedSeconds));
}

void transitionTo(ExperimentState next, const char* eventName) {
  currentState = next;
  stateEnteredAtMs = millis();
  publishEvent(eventName);
}

void setFault(FaultCode code, const char* eventName) {
  stopHazardousOutputs();
  if (code == FaultCode::TEMPERATURE_SENSOR_ERROR) setFan(false);
  if (code == FaultCode::OVER_TEMPERATURE) setFan(true);
  currentFault = code;
  currentState = ExperimentState::FAULT;
  stateEnteredAtMs = millis();
  publishEvent(eventName);
}

bool requestCameraPicture(uint32_t now, const char* eventName) {
  if (!cameraConfigured || cameraRequestOutstanding) return false;
  if (cameraHasTakenPicture &&
      !elapsedAtLeast(now, lastCameraRequestAtMs,
                      CAMERA_PICTURE_COOLDOWN_MS)) {
    return false;
  }
  if (!elapsedAtLeast(now, lastCameraAttemptAtMs, CAMERA_RETRY_INTERVAL_MS)) {
    return false;
  }

  lastCameraAttemptAtMs = now;
  if (!MicroLab.cameraReady() || !MicroLab.takePicture(0)) {
    if (consecutiveCameraFailures < 255) ++consecutiveCameraFailures;
    if (consecutiveCameraFailures >= MAX_CAMERA_FAILURES) {
      setFault(FaultCode::CAMERA_CAPTURE_ERROR, "camera_capture_fault");
    }
    return false;
  }

  consecutiveCameraFailures = 0;
  cameraRequestOutstanding = true;
  cameraRequestedAtMs = now;
  lastCameraRequestAtMs = now;
  cameraHasTakenPicture = true;
  publishEvent(eventName);
  return true;
}

void serviceCamera(uint32_t now) {
  if (!cameraRequestOutstanding) return;
  if (MicroLab.cameraReady()) {
    cameraRequestOutstanding = false;
    return;
  }
  if (elapsedAtLeast(now, cameraRequestedAtMs,
                     CAMERA_RESPONSE_TIMEOUT_MS)) {
    cameraRequestOutstanding = false;
    setFault(FaultCode::CAMERA_CAPTURE_ERROR, "camera_response_timeout");
  }
}

void resetExperiment() {
  stopHazardousOutputs();
  setFan(false);
  currentFault = FaultCode::NONE;
  experimentHasStarted = false;
  experimentStartedAtMs = 0;
  initialTemperatureReviewed = false;
  temperatureValid = false;
  consecutiveTemperatureFailures = 0;
  latestOptical = {0, 0, 0, 0.0f, 0.0f, 0.0f,
                   0.0f, 0.0f, 0.0f, false};
  opticalReferenceLed1Counts = 0.0f;
  opticalReferenceLed2Counts = 0.0f;
  opticalReferenceSamplesCollected = 0;
  gelConfirmationCount = 0;
  cameraRequestOutstanding = false;
  consecutiveCameraFailures = 0;
  mixingStartedAtMs = 0;
  blockageClearAttempts = 0;
  pbsDeliveredOnTimeMs = 0;
  dataCaptureStartedAtMs = 0;
  const uint32_t now = millis();
  seedDebouncedInput(
      inletClearInput,
      readActiveLevel(PIN_INLET_CLEAR, INLET_CLEAR_LEVEL), now);
  seedDebouncedInput(
      visionUniformInput,
      readActiveLevel(PIN_VISION_UNIFORM, VISION_UNIFORM_LEVEL), now);
  lastTemperatureReadAtMs = now - TEMPERATURE_INTERVAL_MS;
  lastOpticalReadAtMs = now - OPTICAL_INTERVAL_MS;
  lastTelemetryAtMs = now - TELEMETRY_INTERVAL_MS;
  transitionTo(ExperimentState::INITIAL_TEMPERATURE, "experiment_reset");
}

void startExperiment() {
  if (currentState != ExperimentState::WAITING_FOR_START) return;
  clampControls();
  currentFault = FaultCode::NONE;
  experimentHasStarted = true;
  experimentStartedAtMs = millis();
  opticalReferenceLed1Counts = 0.0f;
  opticalReferenceLed2Counts = 0.0f;
  opticalReferenceSamplesCollected = 0;
  gelConfirmationCount = 0;
  blockageClearAttempts = 0;
  pbsDeliveredOnTimeMs = 0;
  setPumpWater(true);
  transitionTo(ExperimentState::WATER_INJECTION, "water_injection_started");
}

void handleControls(uint32_t now) {
  (void)now;
  clampControls();

  if (MicroLab.received("abort") && controlAbort != 0) {
    controlAbort = 0;
    if (currentState != ExperimentState::FAULT &&
        currentState != ExperimentState::COMPLETE) {
      setFault(FaultCode::ABORTED_BY_OPERATOR, "operator_abort");
    }
  }

  if (MicroLab.received("reset") && controlReset != 0) {
    controlReset = 0;
    resetExperiment();
  }

  if (MicroLab.received("start") && controlStart != 0) {
    controlStart = 0;
    startExperiment();
  }

  if (MicroLab.received("manual_picture") && controlManualPicture != 0) {
    controlManualPicture = 0;
    if (currentState == ExperimentState::WAITING_FOR_START ||
        currentState == ExperimentState::COMPLETE) {
      requestCameraPicture(millis(), "manual_picture");
    }
  }
}

void beginOpticalCalibration() {
  setMixer(false);
  setOpticalLeds(false, false);
  opticalReferenceSumLed1 = 0.0f;
  opticalReferenceSumLed2 = 0.0f;
  opticalReferenceSamplesCollected = 0;
  lastOpticalReadAtMs = millis() - OPTICAL_INTERVAL_MS;
  transitionTo(ExperimentState::OPTICAL_CALIBRATION,
               "optical_calibration_started");
}

void finishOpticalCalibration() {
  if (AUTO_CALIBRATE_OPTICAL_REFERENCE) {
    opticalReferenceLed1Counts =
        opticalReferenceSumLed1 / opticalReferenceSamplesCollected;
    opticalReferenceLed2Counts =
        opticalReferenceSumLed2 / opticalReferenceSamplesCollected;
  } else {
    opticalReferenceLed1Counts = MANUAL_REFERENCE_LED_1_COUNTS;
    opticalReferenceLed2Counts = MANUAL_REFERENCE_LED_2_COUNTS;
  }

  if (opticalReferenceLed1Counts < MIN_REFERENCE_SIGNAL_COUNTS ||
      opticalReferenceLed2Counts < MIN_REFERENCE_SIGNAL_COUNTS) {
    setFault(FaultCode::OPTICAL_REFERENCE_TOO_LOW,
             "optical_reference_too_low");
    return;
  }

  calculateTurbidity();
  gelConfirmationCount = 0;
  gelationStartedAtMs = millis();
  lastGelationPhotoAtMs = gelationStartedAtMs;
  transitionTo(ExperimentState::GELATION, "gelation_started");
}

void beginBlockageClearing() {
  setPumpPbs(false);
  if (blockageClearAttempts >= MAX_BLOCKAGE_CLEAR_ATTEMPTS) {
    setFault(FaultCode::BLOCKAGE_NOT_CLEARED, "blockage_not_cleared");
    return;
  }
  ++blockageClearAttempts;
  setClearingValve(true);
  transitionTo(ExperimentState::BLOCKAGE_CLEARING,
               "blockage_clear_attempt");
}

void beginPbsInjection() {
  setClearingValve(false);
  if (pbsDeliveredOnTimeMs >= static_cast<uint32_t>(controlPbsPumpMs)) {
    beginDataCapture();
    return;
  }
  setPumpPbs(true);
  pbsPulseChangedAtMs = millis();
  transitionTo(ExperimentState::PBS_INJECTION, "pbs_injection_started");
}

void beginDataCapture() {
  setPumpPbs(false);
  dataCaptureStartedAtMs = millis();
  lastTimelapsePhotoAtMs =
      dataCaptureStartedAtMs - TIMELAPSE_INTERVAL_MS;
  lastOpticalReadAtMs = dataCaptureStartedAtMs - OPTICAL_INTERVAL_MS;
  transitionTo(ExperimentState::DATA_CAPTURE, "swelling_capture_started");
}

void handleInitialTemperature() {
  if (!temperatureValid || initialTemperatureReviewed) return;
  initialTemperatureReviewed = true;
  if (temperatureC < TEMPERATURE_NOMINAL_MIN_C ||
      temperatureC > TEMPERATURE_NOMINAL_MAX_C) {
    publishEvent("initial_temperature_warning");
  }
  transitionTo(ExperimentState::WAITING_FOR_START, "ready_for_start");
}

void handleWaitingForStart(uint32_t now) {
  if (AUTO_START_ON_BOOT &&
      elapsedAtLeast(now, stateEnteredAtMs, AUTO_START_DELAY_MS)) {
    startExperiment();
  }
}

void handleWaterInjection(uint32_t now) {
  if (!elapsedAtLeast(now, stateEnteredAtMs,
                      static_cast<uint32_t>(controlWaterPumpMs))) {
    return;
  }
  setPumpWater(false);
  setMixer(true);
  mixingStartedAtMs = now;
  transitionTo(ExperimentState::MIXING, "mixing_started");
}

void handleMixing(uint32_t now) {
  if (elapsedAtLeast(now, mixingStartedAtMs, MAX_TOTAL_MIXING_MS)) {
    setFault(FaultCode::MIXING_TIMEOUT, "mixing_timeout");
    return;
  }
  if (!elapsedAtLeast(now, stateEnteredAtMs,
                      static_cast<uint32_t>(controlMixCycleMs))) {
    return;
  }
  if (requestCameraPicture(now, "mixing_check_photo")) {
    transitionTo(ExperimentState::MIX_CAPTURE_WAIT,
                 "waiting_for_mix_verdict");
  }
}

void handleMixCaptureWait(uint32_t now) {
  if (elapsedAtLeast(now, mixingStartedAtMs, MAX_TOTAL_MIXING_MS)) {
    setFault(FaultCode::MIXING_TIMEOUT, "mixing_timeout");
    return;
  }
  if (cameraRequestOutstanding) return;
  if (mixingIsUniform()) {
    beginOpticalCalibration();
  } else {
    transitionTo(ExperimentState::MIXING, "mixing_retry");
  }
}

void handleOpticalCalibration(uint32_t now) {
  if (!AUTO_CALIBRATE_OPTICAL_REFERENCE) {
    opticalReferenceSamplesCollected = 1;
    finishOpticalCalibration();
    return;
  }
  if (cameraRequestOutstanding ||
      !elapsedAtLeast(now, lastOpticalReadAtMs, OPTICAL_INTERVAL_MS)) {
    return;
  }

  takeOpticalReading();
  opticalReferenceSumLed1 += latestOptical.correctedLed1Counts;
  opticalReferenceSumLed2 += latestOptical.correctedLed2Counts;
  ++opticalReferenceSamplesCollected;
  if (opticalReferenceSamplesCollected >= OPTICAL_REFERENCE_SAMPLES) {
    finishOpticalCalibration();
  }
}

void handleGelation(uint32_t now) {
  const uint32_t gelationLimitMs =
      static_cast<uint32_t>(controlGelMaxMinutes) * MINUTE_MS;
  if (elapsedAtLeast(now, gelationStartedAtMs, gelationLimitMs)) {
    setFault(FaultCode::GELATION_TIMEOUT, "gelation_timeout");
    return;
  }

  if (!cameraRequestOutstanding &&
      elapsedAtLeast(now, lastOpticalReadAtMs, OPTICAL_INTERVAL_MS)) {
    takeOpticalReading();
    if (elapsedAtLeast(millis(), gelationStartedAtMs, MIN_GELATION_MS) &&
        latestOptical.turbidityPercent >= controlGelTargetPercent) {
      if (gelConfirmationCount < 255) ++gelConfirmationCount;
    } else {
      gelConfirmationCount = 0;
    }

    if (gelConfirmationCount >= GEL_CONFIRMATION_READINGS) {
      setOpticalLeds(false, false);
      pbsDeliveredOnTimeMs = 0;
      blockageClearAttempts = 0;
      transitionTo(ExperimentState::BLOCKAGE_CHECK, "gelation_complete");
      return;
    }
  }

  if (!cameraRequestOutstanding &&
      elapsedAtLeast(now, lastGelationPhotoAtMs,
                     GELATION_PHOTO_INTERVAL_MS)) {
    if (requestCameraPicture(now, "gelation_photo")) {
      lastGelationPhotoAtMs = now;
    }
  }
}

void handleBlockageCheck(uint32_t now) {
  if (!elapsedAtLeast(now, stateEnteredAtMs, INPUT_DEBOUNCE_MS)) return;
  if (inletClearInput.stableActive) {
    beginPbsInjection();
  } else {
    beginBlockageClearing();
  }
}

void handleBlockageClearing(uint32_t now) {
  if (!elapsedAtLeast(now, stateEnteredAtMs, VALVE_OPEN_MS)) return;
  setClearingValve(false);
  transitionTo(ExperimentState::BLOCKAGE_SETTLE, "blockage_recheck_wait");
}

void handleBlockageSettle(uint32_t now) {
  if (!elapsedAtLeast(now, stateEnteredAtMs, VALVE_SETTLE_MS)) return;
  if (inletClearInput.stableActive) {
    beginPbsInjection();
  } else {
    beginBlockageClearing();
  }
}

void addPbsOnTime(uint32_t interval) {
  const uint32_t target = static_cast<uint32_t>(controlPbsPumpMs);
  const uint32_t remaining =
      pbsDeliveredOnTimeMs < target ? target - pbsDeliveredOnTimeMs : 0;
  pbsDeliveredOnTimeMs += interval < remaining ? interval : remaining;
}

void handlePbsInjection(uint32_t now) {
  if (!inletClearInput.stableActive) {
    if (pumpPbsOn) addPbsOnTime(now - pbsPulseChangedAtMs);
    setPumpPbs(false);
    if (pbsDeliveredOnTimeMs >= static_cast<uint32_t>(controlPbsPumpMs)) {
      beginDataCapture();
      return;
    }
    beginBlockageClearing();
    return;
  }

  const uint32_t target = static_cast<uint32_t>(controlPbsPumpMs);
  if (pumpPbsOn) {
    const uint32_t pulseElapsed = now - pbsPulseChangedAtMs;
    const uint32_t remaining = target - pbsDeliveredOnTimeMs;
    if (pulseElapsed >= PBS_PULSE_ON_MS || pulseElapsed >= remaining) {
      addPbsOnTime(pulseElapsed);
      setPumpPbs(false);
      pbsPulseChangedAtMs = now;
      if (pbsDeliveredOnTimeMs >= target) beginDataCapture();
    }
  } else if (elapsedAtLeast(now, pbsPulseChangedAtMs, PBS_PULSE_OFF_MS)) {
    setPumpPbs(true);
    pbsPulseChangedAtMs = now;
  }
}

void handleDataCapture(uint32_t now) {
  if (!cameraRequestOutstanding &&
      elapsedAtLeast(now, lastOpticalReadAtMs, OPTICAL_INTERVAL_MS)) {
    takeOpticalReading();
  }

  if (!cameraRequestOutstanding &&
      elapsedAtLeast(now, lastTimelapsePhotoAtMs, TIMELAPSE_INTERVAL_MS)) {
    if (requestCameraPicture(now, "swelling_photo")) {
      lastTimelapsePhotoAtMs = now;
    }
    if (currentState == ExperimentState::FAULT) return;
  }

  const uint32_t captureDurationMs =
      static_cast<uint32_t>(controlCaptureMinutes) * MINUTE_MS;
  if (elapsedAtLeast(now, dataCaptureStartedAtMs, captureDurationMs) &&
      !cameraRequestOutstanding) {
    stopHazardousOutputs();
    transitionTo(ExperimentState::COMPLETE, "experiment_complete");
  }
}

void configurePins() {
  pinMode(PIN_PUMP_WATER, OUTPUT);
  pinMode(PIN_PUMP_PBS, OUTPUT);
  pinMode(PIN_OPTICAL_LED_1, OUTPUT);
  pinMode(PIN_OPTICAL_LED_2, OUTPUT);
  pinMode(PIN_MIXER, OUTPUT);
  pinMode(PIN_FAN, OUTPUT);
  pinMode(PIN_CLEARING_VALVE, OUTPUT);
  pinMode(PIN_INLET_CLEAR, INPUT_PULLDOWN);
  pinMode(PIN_VISION_UNIFORM, INPUT_PULLDOWN);
  pinMode(PIN_OPTICAL_SENSOR, INPUT);
  stopHazardousOutputs();
  setFan(false);
  analogReadResolution(ADC_BITS);
}

bool linkDashboardControls() {
  bool ok = true;
  ok &= MicroLab.linkToTopic("start", controlStart);
  ok &= MicroLab.linkToTopic("abort", controlAbort);
  ok &= MicroLab.linkToTopic("reset", controlReset);
  ok &= MicroLab.linkToTopic("mix_uniform_cmd", controlMixUniform);
  ok &= MicroLab.linkToTopic("water_ms", controlWaterPumpMs);
  ok &= MicroLab.linkToTopic("pbs_ms", controlPbsPumpMs);
  ok &= MicroLab.linkToTopic("mix_cycle_ms", controlMixCycleMs);
  ok &= MicroLab.linkToTopic("gel_target_pct", controlGelTargetPercent);
  ok &= MicroLab.linkToTopic("gel_max_min", controlGelMaxMinutes);
  ok &= MicroLab.linkToTopic("capture_min", controlCaptureMinutes);
  ok &= MicroLab.linkToTopic("manual_picture", controlManualPicture);
  return ok;
}

bool configureCamera() {
  if (!MicroLab.turnOnCamera()) return false;
  if (!MicroLab.setCameraResolution(CAMERA_RESOLUTION)) return false;
  if (!MicroLab.setCameraLED(CAMERA_LED_MODE)) return false;
  return true;
}

void setup() {
  configurePins();
  Wire1.setSDA(PIN_I2C_SDA);
  Wire1.setSCL(PIN_I2C_SCL);
  Wire1.begin();

  MicroLab.beginDebugSerial(115200);
  MicroLab.begin();

  const uint32_t now = millis();
  stateEnteredAtMs = now;
  lastCameraAttemptAtMs = now - CAMERA_RETRY_INTERVAL_MS;
  lastTemperatureReadAtMs = now - TEMPERATURE_INTERVAL_MS;
  lastTelemetryAtMs = now - TELEMETRY_INTERVAL_MS;
  seedDebouncedInput(
      inletClearInput,
      readActiveLevel(PIN_INLET_CLEAR, INLET_CLEAR_LEVEL), now);
  seedDebouncedInput(
      visionUniformInput,
      readActiveLevel(PIN_VISION_UNIFORM, VISION_UNIFORM_LEVEL), now);

  if (!validatePinMap()) {
    setFault(FaultCode::INVALID_PIN_MAP, "invalid_pin_map");
    return;
  }
  if (!linkDashboardControls()) {
    setFault(FaultCode::CONTROL_LINK_ERROR, "control_link_error");
    return;
  }

  cameraConfigured = configureCamera();
  if (!cameraConfigured && REQUIRE_CAMERA) {
    setFault(FaultCode::CAMERA_INITIALIZATION_ERROR,
             "camera_initialization_fault");
    return;
  }

  publishEvent("firmware_initialized");
}

void loop() {
  MicroLab.doBackgroundTasks();
  uint32_t now = millis();
  serviceDigitalInputs(now);
  handleControls(now);
  serviceCamera(millis());
  serviceTemperature(millis());
  now = millis();

  switch (currentState) {
    case ExperimentState::INITIAL_TEMPERATURE:
      handleInitialTemperature();
      break;
    case ExperimentState::WAITING_FOR_START:
      handleWaitingForStart(now);
      break;
    case ExperimentState::WATER_INJECTION:
      handleWaterInjection(now);
      break;
    case ExperimentState::MIXING:
      handleMixing(now);
      break;
    case ExperimentState::MIX_CAPTURE_WAIT:
      handleMixCaptureWait(now);
      break;
    case ExperimentState::OPTICAL_CALIBRATION:
      handleOpticalCalibration(now);
      break;
    case ExperimentState::GELATION:
      handleGelation(now);
      break;
    case ExperimentState::BLOCKAGE_CHECK:
      handleBlockageCheck(now);
      break;
    case ExperimentState::BLOCKAGE_CLEARING:
      handleBlockageClearing(now);
      break;
    case ExperimentState::BLOCKAGE_SETTLE:
      handleBlockageSettle(now);
      break;
    case ExperimentState::PBS_INJECTION:
      handlePbsInjection(now);
      break;
    case ExperimentState::DATA_CAPTURE:
      handleDataCapture(now);
      break;
    case ExperimentState::COMPLETE:
    case ExperimentState::FAULT:
      break;
  }

  publishTelemetry(millis());
}
