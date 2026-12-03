#include "office_pet.h"
#if __has_include("aiot_door.h")
#include "aiot_door.h"
#endif

namespace {
portMUX_TYPE officePetLock = portMUX_INITIALIZER_UNLOCKED;
OfficePetExchange officePetExchange;
OfficePetCommand officePetPending;
Preferences officePetJournal;
OfficePetAck lastOfficePetAction;

OfficePetState currentOfficePetState() {
  if (pet.vacant) return OfficePetState::Empty;
  if (pet.isEgg()) return OfficePetState::Egg;
  if (pet.ceremony != CER_NONE || pet.evolving() || pet.questAway() ||
      pet.eating() || studyScreenOpen() || gymsOpen || chOpen || funOpen)
    return OfficePetState::Busy;
  return pet.sleeping ? OfficePetState::Sleeping : OfficePetState::Awake;
}

// Copy complete UTF-8 code points only, excluding ASCII controls.
void copyOfficePetNickname(char (&out)[12]) {
  const auto *name = reinterpret_cast<const uint8_t *>(pet.nick);
  size_t copied = 0;
  const size_t length = strnlen(pet.nick, sizeof(pet.nick));
  for (size_t i = 0; i < length && copied < sizeof(out) - 1;) {
    const uint8_t lead = name[i];
    const size_t count = lead < 0x80 ? 1 : lead >= 0xc2 && lead <= 0xdf ? 2
      : lead >= 0xe0 && lead <= 0xef ? 3 : lead >= 0xf0 && lead <= 0xf4 ? 4 : 0;
    if (!count || i + count > length || copied + count > sizeof(out) - 1) break;
    bool valid = true;
    for (size_t j = 1; j < count; ++j) valid &= (name[i + j] & 0xc0) == 0x80;
    if ((lead == 0xe0 && name[i + 1] < 0xa0) || (lead == 0xed && name[i + 1] >= 0xa0) ||
        (lead == 0xf0 && name[i + 1] < 0x90) || (lead == 0xf4 && name[i + 1] >= 0x90)) valid = false;
    if (!valid) break;
    if (lead >= 0x20 && lead != 0x7f) {
      memcpy(out + copied, name + i, count);
      copied += count;
    }
    i += count;
  }
  out[copied] = '\0';
}

OfficePetSnapshot officePetSnapshot() {
  OfficePetSnapshot frame;
  frame.state = currentOfficePetState();
  frame.species = frame.state == OfficePetState::Empty || frame.state == OfficePetState::Egg ? -1 : pet.speciesId;
  snprintf(frame.key, sizeof(frame.key), "%u-%lu-%d", unsigned(pet.raisedCount),
           static_cast<unsigned long>(pet.bornEpoch), int(frame.species));
  copyOfficePetNickname(frame.nickname);
  frame.level = min(pet.level(), uint16_t(999));
  frame.fullness = pet.fullness;
  frame.joy = pet.joy;
  frame.energy = pet.energy;
  frame.hygiene = pet.hygiene;
  frame.bond = pet.bond;
  frame.sick = pet.sick;
  return frame;
}

bool saveOfficePetAction(const OfficePetAck &ack) {
  if (officePetJournal.putBytes("last-care", &ack, sizeof(ack)) != sizeof(ack)) return false;
  lastOfficePetAction = ack;
  return true;
}

OfficePetAck applyOfficePetAction(const OfficePetCommand &command) {
  static bool journalReady = false;
  OfficePetAck result;
  strlcpy(result.id, command.id, sizeof(result.id));
  result.result = OfficePetResult::Uncertain;
  if (!journalReady) {
    journalReady = officePetJournal.begin("office-pet", false);
    if (!journalReady) return result;
    if (officePetJournal.getBytesLength("last-care") == sizeof(lastOfficePetAction))
      officePetJournal.getBytes("last-care", &lastOfficePetAction, sizeof(lastOfficePetAction));
    lastOfficePetAction.id[sizeof(lastOfficePetAction.id) - 1] = '\0';
  }
  if (!strcmp(command.id, lastOfficePetAction.id)) {
    if (lastOfficePetAction.result == OfficePetResult::Applied ||
        lastOfficePetAction.result == OfficePetResult::Rejected)
      return lastOfficePetAction;
    return result;
  }

  const auto current = officePetSnapshot();
  if (current.state != OfficePetState::Awake || strcmp(current.key, command.key)) {
    result.result = OfficePetResult::Rejected;
    if (!saveOfficePetAction(result)) result.result = OfficePetResult::Uncertain;
    return result;
  }

  // Commit intent first. After an interrupted mutation, never repeat the same action.
  if (!saveOfficePetAction(result)) return result;
  switch (command.action) {
    case OfficePetAction::Feed: pet.feed(); break;
    case OfficePetAction::Play: pet.play(); break;
    case OfficePetAction::Clean: pet.clean(); break;
    default: return result;
  }
  pet.flushSave();
  result.result = OfficePetResult::Applied;
  if (!saveOfficePetAction(result)) result.result = OfficePetResult::Uncertain;
  return result;
}
}

void officePetTick(uint32_t now) {
  static uint32_t sampledAt = 0;
  static bool enabledLastTime = false;
  #if __has_include("aiot_door.h")
  const bool enabled = !aiotDoorEnabled();
  #else
  const bool enabled = true;
  #endif
  if (!enabled) {
    if (enabledLastTime) {
      portENTER_CRITICAL(&officePetLock);
      officePetExchange = {};
      officePetPending = {};
      portEXIT_CRITICAL(&officePetLock);
    }
    enabledLastTime = false;
    return;
  }
  const bool started = !enabledLastTime;
  enabledLastTime = true;
  OfficePetCommand command;
  portENTER_CRITICAL(&officePetLock);
  command = officePetPending;
  officePetPending = {};
  portEXIT_CRITICAL(&officePetLock);
  if (!started && !command.id[0] && now - sampledAt < 500) return;

  const OfficePetAck ack = command.id[0] ? applyOfficePetAction(command) : OfficePetAck{};
  const auto snapshot = officePetSnapshot();
  portENTER_CRITICAL(&officePetLock);
  officePetExchange.snapshot = snapshot;
  officePetExchange.ready = true;
  if (ack.id[0]) officePetExchange.ack = ack;
  portEXIT_CRITICAL(&officePetLock);
  sampledAt = now;
}

OfficePetExchange officePetRead() {
  portENTER_CRITICAL(&officePetLock);
  const auto result = officePetExchange;
  portEXIT_CRITICAL(&officePetLock);
  return result;
}

void officePetReceive(const OfficePetAck &sent, const OfficePetCommand &command) {
  portENTER_CRITICAL(&officePetLock);
  if (sent.id[0] && !strcmp(officePetExchange.ack.id, sent.id) &&
      officePetExchange.ack.result == sent.result) officePetExchange.ack = {};
  if (officePetExchange.ready && !officePetPending.id[0] && command.id[0] &&
      strcmp(officePetExchange.ack.id, command.id)) officePetPending = command;
  portEXIT_CRITICAL(&officePetLock);
}

void officePetReset() {
  portENTER_CRITICAL(&officePetLock);
  officePetExchange.ack = {};
  officePetPending = {};
  portEXIT_CRITICAL(&officePetLock);
}
