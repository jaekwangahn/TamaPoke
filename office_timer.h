#pragma once
#include <stdint.h>

enum class OfficeCommand : uint8_t { Pair, Checkin, Start, Stop };
struct OfficeBadges {
  uint8_t meetings = 0;
  uint8_t approvals = 0;
  uint8_t direct = 0;
  uint8_t slack = 0;
};
struct BambuView {
  char state[10] = {};
  int16_t progress = -1, nozzle = -1, bed = -1, chamber = -1;
  int32_t minutes = -1, layer = -1, layers = -1;
};
struct OfficeInformation {
  BambuView bambu;
  uint32_t fetched = 0, meetingAt = 0, serverNow = 0;
  uint32_t sensorAge = 0, codexAt = 0, bambuAt = 0;
  bool codexAvailable = false, bambuAvailable = false;
  float sensorValues[3] = {};
  uint8_t sensorFields = 0;
  bool sensorOffline = false;
  bool meetingAlerts = true, badgeAlerts = true, showOther = true;
  uint8_t brightness = 0;
  int16_t quietFrom = -1, quietTo = -1;

  bool alertsMuted(uint32_t age) const {
    if (!serverNow || quietFrom < 0 || quietTo < 0 || quietFrom == quietTo) return false;
    const int minute = ((uint64_t(serverNow) + age) / 60 + 9 * 60) % 1440;
    if (quietFrom < quietTo) return minute >= quietFrom && minute < quietTo;
    return minute >= quietFrom || minute < quietTo;
  }
  uint8_t favorites[3] = {0, 1, 2};
  int16_t codexRemaining[2] = {-1, -1};
  int32_t codexWindow[2] = {};
  uint32_t codexReset[2] = {};
  char meetingCode[25] = {};
  char slack[8] = {};
  char officeStatus[40] = {};
};
struct OfficeView {
  uint32_t remaining;
  int code;
  bool linked;
  bool checked;
  bool pending;
  bool online;
  bool clockReady;
  OfficeBadges badges;
  OfficeInformation information;
};
void officeBegin();
void officeCommand(OfficeCommand command);
OfficeView officeView();
