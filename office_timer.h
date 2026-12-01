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
  int16_t codexRemaining[2] = {-1, -1};
  int32_t codexWindow[2] = {};
  uint32_t codexReset[2] = {};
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
