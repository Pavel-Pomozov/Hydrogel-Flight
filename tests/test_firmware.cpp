#define HYDROGEL_HOST_TEST 1

#include "../Hydrogel_Flight/Hydrogel_Flight.ino"

#include <cstdlib>
#include <iostream>
#include <string>

static void fail(const std::string& message) {
  std::cerr << "FAIL: " << message << "\n";
  std::exit(1);
}

static void require(bool condition, const std::string& message) {
  if (!condition) fail(message);
}

static void tick(uint32_t count = 1) {
  for (uint32_t i = 0; i < count; ++i) {
    ++mockMillis;
    loop();
  }
}

static void runUntil(ExperimentState expected, uint32_t timeoutMs) {
  const uint32_t started = millis();
  while (currentState != expected &&
         static_cast<uint32_t>(millis() - started) < timeoutMs) {
    tick();
  }
  if (currentState != expected) {
    fail(std::string("timed out waiting for ") + stateName(expected) +
         "; current=" + stateName(currentState));
  }
}

static void configureFastControls() {
  MicroLab.inject("water_ms", 100);
  MicroLab.inject("pbs_ms", 100);
  MicroLab.inject("mix_cycle_ms", 20);
  MicroLab.inject("gel_target_pct", 30.0f);
  MicroLab.inject("gel_max_min", 2);
  MicroLab.inject("capture_min", 1);
  tick();
}

static void initializeAndStart(bool inletClear, bool uniformInitially) {
  mockPinValues[PIN_INLET_CLEAR] = inletClear ? HIGH : LOW;
  mockPinValues[PIN_VISION_UNIFORM] = uniformInitially ? HIGH : LOW;
  setup();
  runUntil(ExperimentState::WAITING_FOR_START, 100);
  configureFastControls();
  MicroLab.inject("start", 1);
  tick();
  require(currentState == ExperimentState::WATER_INJECTION,
          "start command did not begin water injection");
}

static void requireSafeHazardousOutputs() {
  require(!pumpWaterOn, "water pump remained on");
  require(!pumpPbsOn, "PBS pump remained on");
  require(!mixerOn, "mixer remained on");
  require(!clearingValveOn, "clearing valve remained on");
  require(mockPinValues[PIN_OPTICAL_LED_1] == LOW,
          "optical LED 1 remained on");
  require(mockPinValues[PIN_OPTICAL_LED_2] == LOW,
          "optical LED 2 remained on");
}

static void runHappy(bool exerciseBlockageRecovery) {
  initializeAndStart(!exerciseBlockageRecovery, false);
  bool sawMixRetry = false;
  bool sawValve = false;
  int priorPictures = 0;
  const uint32_t started = millis();

  while (currentState != ExperimentState::COMPLETE &&
         currentState != ExperimentState::FAULT &&
         static_cast<uint32_t>(millis() - started) < 2500) {
    if (currentState == ExperimentState::MIXING &&
        MicroLab.pictureCount > priorPictures) {
      sawMixRetry = true;
      mockPinValues[PIN_VISION_UNIFORM] = HIGH;
      priorPictures = MicroLab.pictureCount;
    }
    if (currentState == ExperimentState::GELATION) {
      mockOpticalLed1SignalCounts = 1500;
      mockOpticalLed2SignalCounts = 1500;
    }
    if (currentState == ExperimentState::BLOCKAGE_CLEARING) {
      sawValve = true;
      mockPinValues[PIN_INLET_CLEAR] = HIGH;
    }
    tick();
  }

  require(currentState == ExperimentState::COMPLETE,
          std::string("happy path ended in ") + stateName(currentState));
  require(currentFault == FaultCode::NONE, "happy path set a fault");
  require(sawMixRetry, "mixing retry path was not exercised");
  require(sawValve == exerciseBlockageRecovery,
          "blockage recovery result did not match scenario");
  require(MicroLab.pictureCount >= 3,
          "mixing and swelling camera captures were not made");
  require(MicroLab.writeTopics.size() == 19,
          "telemetry should use exactly 19 unique topics including events");
  requireSafeHazardousOutputs();
}

static void runGelTimeout() {
  initializeAndStart(true, true);
  const uint32_t started = millis();
  while (currentState != ExperimentState::FAULT &&
         static_cast<uint32_t>(millis() - started) < 1000) {
    tick();
  }
  require(currentState == ExperimentState::FAULT,
          "gel timeout did not fault");
  require(currentFault == FaultCode::GELATION_TIMEOUT,
          "gel timeout returned the wrong fault");
  requireSafeHazardousOutputs();
}

static void runMixTimeout() {
  initializeAndStart(true, false);
  runUntil(ExperimentState::FAULT, 1000);
  require(currentFault == FaultCode::MIXING_TIMEOUT,
          "mix timeout returned the wrong fault");
  requireSafeHazardousOutputs();
}

static void runBlockedFailure() {
  initializeAndStart(false, true);
  const uint32_t started = millis();
  while (currentState != ExperimentState::FAULT &&
         static_cast<uint32_t>(millis() - started) < 2000) {
    if (currentState == ExperimentState::GELATION) {
      mockOpticalLed1SignalCounts = 1500;
      mockOpticalLed2SignalCounts = 1500;
    }
    tick();
  }
  require(currentFault == FaultCode::BLOCKAGE_NOT_CLEARED,
          "permanent blockage returned the wrong fault");
  require(blockageClearAttempts == MAX_BLOCKAGE_CLEAR_ATTEMPTS,
          "blockage retry limit was not enforced");
  requireSafeHazardousOutputs();
}

static void runOverTemperature() {
  mockTemperatureC = 45.0f;
  mockPinValues[PIN_INLET_CLEAR] = HIGH;
  setup();
  runUntil(ExperimentState::FAULT, 100);
  require(currentFault == FaultCode::OVER_TEMPERATURE,
          "over-temperature returned the wrong fault");
  require(fanOn, "fan should remain on for an over-temperature fault");
  requireSafeHazardousOutputs();
}

static void runTemperatureSensorFailure() {
  mockSht30Failure = true;
  mockPinValues[PIN_INLET_CLEAR] = HIGH;
  setup();
  runUntil(ExperimentState::FAULT, 200);
  require(currentFault == FaultCode::TEMPERATURE_SENSOR_ERROR,
          "temperature sensor failure returned the wrong fault");
  require(!fanOn, "fan should be off when temperature is unknown");
  requireSafeHazardousOutputs();
}

static void runOpticalReferenceFailure() {
  mockOpticalLed1SignalCounts = 20;
  mockOpticalLed2SignalCounts = 20;
  initializeAndStart(true, true);
  runUntil(ExperimentState::FAULT, 1000);
  require(currentFault == FaultCode::OPTICAL_REFERENCE_TOO_LOW,
          "weak optical reference returned the wrong fault");
  requireSafeHazardousOutputs();
}

static void runCameraInitializationFailure() {
  MicroLab.forceCameraFailure = true;
  setup();
  require(currentState == ExperimentState::FAULT,
          "camera initialization failure did not fault");
  require(currentFault == FaultCode::CAMERA_INITIALIZATION_ERROR,
          "camera initialization returned the wrong fault");
  requireSafeHazardousOutputs();
}

static void runCameraCaptureFailure() {
  initializeAndStart(true, true);
  MicroLab.forceCameraFailure = true;
  runUntil(ExperimentState::FAULT, 1000);
  require(currentFault == FaultCode::CAMERA_CAPTURE_ERROR,
          "camera capture failure returned the wrong fault");
  requireSafeHazardousOutputs();
}

static void runAbortAndReset() {
  initializeAndStart(true, true);
  MicroLab.inject("abort", 1);
  tick();
  require(currentState == ExperimentState::FAULT,
          "operator abort did not latch a fault");
  require(currentFault == FaultCode::ABORTED_BY_OPERATOR,
          "operator abort returned the wrong fault");
  requireSafeHazardousOutputs();

  MicroLab.inject("reset", 1);
  tick();
  require(currentFault == FaultCode::NONE, "reset did not clear the fault");
  require(currentState == ExperimentState::INITIAL_TEMPERATURE ||
              currentState == ExperimentState::WAITING_FOR_START,
          "reset did not return to initialization");
}

int main(int argc, char** argv) {
  if (argc != 2) fail("scenario argument required");
  const std::string scenario = argv[1];
  if (scenario == "happy") runHappy(false);
  else if (scenario == "blockage_recovery") runHappy(true);
  else if (scenario == "gel_timeout") runGelTimeout();
  else if (scenario == "mix_timeout") runMixTimeout();
  else if (scenario == "blockage_failure") runBlockedFailure();
  else if (scenario == "over_temperature") runOverTemperature();
  else if (scenario == "temperature_sensor_failure")
    runTemperatureSensorFailure();
  else if (scenario == "optical_reference_failure")
    runOpticalReferenceFailure();
  else if (scenario == "camera_initialization_failure")
    runCameraInitializationFailure();
  else if (scenario == "camera_capture_failure")
    runCameraCaptureFailure();
  else if (scenario == "abort_reset")
    runAbortAndReset();
  else if (scenario == "millis_rollover") {
    mockMillis = 0xFFFFFF00UL;
    runHappy(false);
  }
  else
    fail("unknown scenario: " + scenario);

  std::cout << "PASS: " << scenario << "\n";
  return 0;
}
