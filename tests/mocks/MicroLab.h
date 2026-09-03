#pragma once

#include "Arduino.h"

#include <set>
#include <string>
#include <unordered_map>
#include <vector>

class MicroLabClass {
 public:
  HardwareSerial serial;
  std::unordered_map<std::string, int*> intLinks;
  std::unordered_map<std::string, float*> floatLinks;
  std::set<std::string> freshTopics;
  std::set<std::string> writeTopics;
  std::vector<std::string> events;
  int pictureCount = 0;
  int writeCount = 0;
  bool forceCameraFailure = false;

  void begin() {}
  void beginDebugSerial(uint32_t = 115200) {}
  void doBackgroundTasks() {
    if (cameraBusy_ && static_cast<uint32_t>(millis() - cameraReadyAtMs_) <
                           0x80000000UL) {
      cameraBusy_ = false;
    }
  }
  void delay(uint32_t ms) {
    ::delay(ms);
    doBackgroundTasks();
  }

  bool linkToTopic(const char* topic, int& value) {
    intLinks[topic] = &value;
    return true;
  }
  bool linkToTopic(const char* topic, float& value) {
    floatLinks[topic] = &value;
    return true;
  }
  bool received(const char* topic) {
    auto found = freshTopics.find(topic);
    if (found == freshTopics.end()) return false;
    freshTopics.erase(found);
    return true;
  }
  void inject(const char* topic, int value) {
    auto found = intLinks.find(topic);
    if (found != intLinks.end()) *found->second = value;
    freshTopics.insert(topic);
  }
  void inject(const char* topic, float value) {
    auto found = floatLinks.find(topic);
    if (found != floatLinks.end()) *found->second = value;
    freshTopics.insert(topic);
  }

  bool write(const char* topic, int) {
    recordTopic(topic);
    return true;
  }
  bool write(const char* topic, float) {
    recordTopic(topic);
    return true;
  }
  bool write(const char* topic, double) {
    recordTopic(topic);
    return true;
  }
  bool write(const char* topic, const char* value) {
    recordTopic(topic);
    if (std::string(topic) == "event") events.emplace_back(value);
    return true;
  }

  bool turnOnCamera() {
    if (forceCameraFailure) return false;
    cameraOn_ = true;
    return true;
  }
  bool turnOffCamera() {
    cameraOn_ = false;
    return true;
  }
  bool setCameraResolution(const char*) {
    return cameraOn_ && !forceCameraFailure;
  }
  bool setCameraLED(const char*) {
    return cameraOn_ && !forceCameraFailure;
  }
  bool takePicture(uint32_t = 5000) {
    if (!cameraOn_ || cameraBusy_ || forceCameraFailure) return false;
    ++pictureCount;
    cameraBusy_ = true;
    cameraReadyAtMs_ = millis() + 2;
    return true;
  }
  bool cameraReady() const { return cameraOn_ && !cameraBusy_; }

 private:
  bool cameraOn_ = false;
  bool cameraBusy_ = false;
  uint32_t cameraReadyAtMs_ = 0;

  void recordTopic(const char* topic) {
    writeTopics.insert(topic);
    ++writeCount;
  }
};

extern MicroLabClass MicroLab;

