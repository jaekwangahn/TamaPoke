#pragma once

#include <stdint.h>

enum class OfficePetState : uint8_t { Awake, Sleeping, Egg, Empty, Busy };
enum class OfficePetAction : uint8_t { None, Feed, Play, Clean };
enum class OfficePetResult : uint8_t { None, Applied, Rejected, Uncertain };

struct OfficePetSnapshot {
  char key[26] = {};
  char nickname[12] = {};
  int16_t species = -1;
  uint16_t level = 1;
  uint8_t fullness = 0, joy = 0, energy = 0, hygiene = 0, bond = 0;
  OfficePetState state = OfficePetState::Empty;
  bool sick = false;
};

struct OfficePetCommand {
  char id[33] = {};
  char key[26] = {};
  OfficePetAction action = OfficePetAction::None;
};

struct OfficePetAck {
  char id[33] = {};
  OfficePetResult result = OfficePetResult::None;
};

struct OfficePetExchange {
  bool ready = false;
  OfficePetSnapshot snapshot;
  OfficePetAck ack;
};

// The game loop owns the pet and its persistent journal; the worker exchanges copies only.
void officePetTick(uint32_t now);
OfficePetExchange officePetRead();
void officePetReceive(const OfficePetAck &sent, const OfficePetCommand &command);
void officePetReset();
