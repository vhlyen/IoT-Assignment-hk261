// API bộ điều khiển dùng chung. Xem fan_control.cpp về mutex/GPIO và fan_policy.h về quy tắc.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "fan_policy.h"

bool beginFanControl();
fan_policy::State fanState();
fan_policy::Error commandFan(bool on);
fan_policy::Error commandMode(fan_policy::Mode mode);
void acceptSensorPacket(const board_link::SensorPacket& packet, uint32_t receivedAt);
void beginFirmwareUpdate();
void endFailedFirmwareUpdate();
void fan_control_task(void*);
void writeStateJson(JsonObject json, bool forCloud = false);
extern bool fanOutputConfigured;
