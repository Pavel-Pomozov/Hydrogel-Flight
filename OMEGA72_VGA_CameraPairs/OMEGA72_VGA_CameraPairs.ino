/*
  OMEGA-72: VGA paired photos using two different light sources.

  Photo A: both external red LEDs (IO5, IO6) ON; camera flash OFF.
  Photo B: red LEDs OFF; built-in camera flash ON.
  After Photo B, switch camera flash OFF and repeat.

  One MicroLab camera cannot take these simultaneously. At VGA (640x480),
  the included MicroLab library enforces >=25 seconds between photos.
  This sketch requests a new pair every 10 seconds, but does not bypass
  that cooldown; in steady operation pairs start about 50+ seconds apart.

  IO7 is RESERVED for the vibration-motor driver; never activated here.
  External LEDs require suitable current-limiting resistors.
  Never connect a motor directly to an MCU GPIO.

  Existing QUEST control topics:
    resolution (0..15): defaults to 8 (VGA); applies between pairs
    take_picture (1): request a pair when the camera becomes available
    flash_mode: retained for compatibility; managed by the sketch
*/

#include <MicroLab.h>

#define LED_REDONE 5
#define LED_REDTWO 6
#define VIBRATION  7

// Default VGA: 640x480. Keep this value at 8 on the dashboard.
int resolution = 8;
int take_picture = 0;
int flash_mode = 0;  // Controlled internally; do not use dashboard to change it.

const char* const resolutionNames[16] = {
  "96x96", "QQVGA", "QCIF", "HQVGA", "240x240", "QVGA",
  "CIF", "HVGA", "VGA", "SVGA", "XGA", "HD",
  "SXGA", "UXGA", "QHDA", "WQXGA"
};

// Verified against the uploaded MicroLabLibrary's PICTURE_COOLDOWN_MS table.
// The cooldown is based on the resolution of the PREVIOUS photograph.
const uint32_t pictureCooldownMs[16] = {
   3000UL,  5000UL,  7000UL, 10000UL,
  12000UL, 15000UL, 17000UL, 20000UL,
  25000UL, 30000UL, 35000UL, 40000UL,
  45000UL, 50000UL, 55000UL, 60000UL
};

const uint32_t REQUESTED_PAIR_PERIOD_MS = 10000UL;
const uint32_t RED_SETTLE_MS = 400UL;
const uint32_t FLASH_SETTLE_MS = 400UL;
const uint32_t CAMERA_TIMEOUT_MS = 20000UL;
const uint32_t CAMERA_POWER_RETRY_MS = 5000UL;
const uint32_t COMMAND_RETRY_MS = 1500UL;
const uint32_t COOLDOWN_MARGIN_MS = 500UL;

enum Stage {
  CAMERA_START,
  INITIAL_FLASH_OFF,
  APPLY_RESOLUTION,
  IDLE,
  RED_SETTLE,
  RED_PHOTO,
  WAIT_FOR_FLASH_COOLDOWN,
  FLASH_ON,
  FLASH_SETTLE,
  FLASH_PHOTO,
  FINAL_FLASH_OFF
};

Stage stage = CAMERA_START;
bool cameraOn = false;
bool flashOff = false;
bool haveShot = false;
bool haveStartedPair = false;
bool manualPairPending = false;
int appliedResolution = -1;
int pairResolution = 8;

uint32_t lastCameraStartTryMs = 0;
uint32_t lastCommandTryMs = 0;
uint32_t stageStartMs = 0;
uint32_t lastPhotoAttemptStartMs = 0;
uint32_t lastPhotoGapMs = 25000UL;
uint32_t lastPairStartMs = 0;

int pairCount = 0;
int redPhotoCount = 0;
int flashPhotoCount = 0;

bool elapsed(uint32_t now, uint32_t since, uint32_t period) {
  return (uint32_t)(now - since) >= period;
}

void redLeds(bool on) {
  digitalWrite(LED_REDONE, on ? HIGH : LOW);
  digitalWrite(LED_REDTWO, on ? HIGH : LOW);
}

bool pictureCooldownComplete(uint32_t now) {
  return !haveShot ||
         elapsed(now, lastPhotoAttemptStartMs,
                 lastPhotoGapMs + COOLDOWN_MARGIN_MS);
}

void recordPhotoAttempt(uint32_t requestStartMs) {
  haveShot = true;
  lastPhotoAttemptStartMs = requestStartMs;
  lastPhotoGapMs = pictureCooldownMs[pairResolution];
}

void finishPair() {
  redLeds(false);
  ++pairCount;
  MicroLab.write("pair_count", pairCount);
  stage = IDLE;
}

void setup() {
  digitalWrite(LED_REDONE, LOW);
  digitalWrite(LED_REDTWO, LOW);
  pinMode(LED_REDONE, OUTPUT);
  pinMode(LED_REDTWO, OUTPUT);

  // Keep IO7 inactive. This must drive a suitable motor DRIVER, not a motor.
  digitalWrite(VIBRATION, LOW);
  pinMode(VIBRATION, OUTPUT);

  MicroLab.begin();
  MicroLab.beginDebugSerial(115200);
  MicroLab.linkToTopic("resolution", resolution);
  MicroLab.linkToTopic("take_picture", take_picture);
  MicroLab.linkToTopic("flash_mode", flash_mode);
}

void loop() {
  MicroLab.doBackgroundTasks();
  const uint32_t now = millis();

  if (MicroLab.received("take_picture") && take_picture == 1) {
    manualPairPending = true;
    take_picture = 0;
  }
  if (MicroLab.received("flash_mode")) {
    flash_mode = 0;  // Camera lighting belongs to the sequence.
  }
  if (MicroLab.received("resolution")) {
    if (resolution < 0 || resolution >= 16) resolution = 8;
    // Apply the new resolution between complete pairs.
  }

  switch (stage) {
    case CAMERA_START:
      if (!elapsed(now, lastCameraStartTryMs, CAMERA_POWER_RETRY_MS)) break;
      lastCameraStartTryMs = now;
      cameraOn = MicroLab.turnOnCamera();
      if (cameraOn) {
        lastCommandTryMs = now;
        stage = INITIAL_FLASH_OFF;
      }
      break;

    case INITIAL_FLASH_OFF:
      if (!MicroLab.cameraReady() ||
          !elapsed(now, lastCommandTryMs, COMMAND_RETRY_MS)) break;
      lastCommandTryMs = now;
      if (MicroLab.setCameraLED("off")) {
        flashOff = true;
        stage = APPLY_RESOLUTION;
      }
      break;

    case APPLY_RESOLUTION:
      if (!MicroLab.cameraReady() ||
          !elapsed(now, lastCommandTryMs, COMMAND_RETRY_MS)) break;
      lastCommandTryMs = now;
      if (MicroLab.setCameraResolution(resolutionNames[resolution])) {
        appliedResolution = resolution;
        stage = IDLE;
      }
      break;

    case IDLE:
      if (!cameraOn || !flashOff || !MicroLab.cameraReady()) break;
      if (appliedResolution != resolution) {
        stage = APPLY_RESOLUTION;
        break;
      }
      if (haveStartedPair && !manualPairPending &&
          !elapsed(now, lastPairStartMs, REQUESTED_PAIR_PERIOD_MS)) break;
      if (!pictureCooldownComplete(now)) break;

      manualPairPending = false;
      pairResolution = appliedResolution;
      redLeds(true);
      stageStartMs = now;
      stage = RED_SETTLE;
      break;

    case RED_SETTLE:
      if (elapsed(now, stageStartMs, RED_SETTLE_MS)) stage = RED_PHOTO;
      break;

    case RED_PHOTO: {
      if (!MicroLab.cameraReady() || !pictureCooldownComplete(now)) break;
      const uint32_t startedMs = millis();
      haveStartedPair = true;
      lastPairStartMs = startedMs;
      // Blocks until camera acknowledges completion or times out.
      const bool ok = MicroLab.takePicture(CAMERA_TIMEOUT_MS);
      // Turn off both red LEDs as soon as the picture request completes.
      redLeds(false);
      recordPhotoAttempt(startedMs);
      if (ok) {
        ++redPhotoCount;
        MicroLab.write("red_photo_count", redPhotoCount);
        stage = WAIT_FOR_FLASH_COOLDOWN;
      } else {
        MicroLab.write("photo_pair_error", 1);
        stage = FINAL_FLASH_OFF;
      }
      break;
    }

    case WAIT_FOR_FLASH_COOLDOWN:
      // Red LEDs OFF and camera flash OFF during the wait (VGA: >=25s).
      if (MicroLab.cameraReady() && pictureCooldownComplete(now)) {
        stage = FLASH_ON;
      }
      break;

    case FLASH_ON:
      if (!MicroLab.cameraReady() ||
          !elapsed(now, lastCommandTryMs, COMMAND_RETRY_MS)) break;
      lastCommandTryMs = now;
      if (MicroLab.setCameraLED("on")) {
        flashOff = false;
        stageStartMs = millis();
        stage = FLASH_SETTLE;
      }
      break;

    case FLASH_SETTLE:
      if (elapsed(now, stageStartMs, FLASH_SETTLE_MS)) stage = FLASH_PHOTO;
      break;

    case FLASH_PHOTO: {
      if (!MicroLab.cameraReady() || !pictureCooldownComplete(now)) break;
      const uint32_t startedMs = millis();
      // Red LEDs OFF; only built-in camera flash ON.
      const bool ok = MicroLab.takePicture(CAMERA_TIMEOUT_MS);
      recordPhotoAttempt(startedMs);
      if (ok) {
        ++flashPhotoCount;
        MicroLab.write("flash_photo_count", flashPhotoCount);
      } else {
        MicroLab.write("photo_pair_error", 2);
      }
      stage = FINAL_FLASH_OFF;
      break;
    }

    case FINAL_FLASH_OFF:
      // Ensure both lighting systems are OFF before the next pair.
      redLeds(false);
      if (!MicroLab.cameraReady()) break;
      if (flashOff) {
        finishPair();  // Flash already off if red photo failed.
        break;
      }
      if (!elapsed(now, lastCommandTryMs, COMMAND_RETRY_MS)) break;
      lastCommandTryMs = now;
      if (MicroLab.setCameraLED("off")) {
        flashOff = true;
        finishPair();
      }
      break;
  }
}
