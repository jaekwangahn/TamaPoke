#include "office_timer.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_random.h>
#include "office_pet.h"
#include "office_roots.h"
#include "rtcbat.h"
#include "walltime.h"

namespace {
constexpr uint32_t duration = 1500;
constexpr uint32_t petPoll = 12000, protocolRecheck = 300000;
constexpr char endpoint[] = "https://office.ajkwin.net/api/tamapoke/";
enum class OfficePoll : uint8_t { Skipped, Served, Unauthorized };
struct Session {
  uint32_t started;
  uint32_t deadline;
  char id[33];
};

QueueHandle_t commands;
portMUX_TYPE viewLock = portMUX_INITIALIZER_UNLOCKED;
OfficeView view{0, -1, false, false, false, false, false, {}};

uint8_t badgeCount(JsonVariantConst value) {
  if (!value.is<uint32_t>()) return 0;
  return min(value.as<uint32_t>(), uint32_t(100));
}

String randomHex(size_t count) {
  String result;
  for (size_t i = 0; i < count; ++i) {
    char byte[3];
    snprintf(byte, sizeof(byte), "%02x", unsigned(esp_random() & 255));
    result += byte;
  }
  return result;
}

uint32_t utcNow(uint32_t wall) {
  if (!wall) return 0;
  const time_t now = time(nullptr);
  if (now >= 1700000000 && abs(int64_t(wallFromUtc(now)) - wall) < 10) return now;
  return 0;
}

int request(const char *action, const String &secret, JsonDocument &payload, JsonDocument &reply) {
  WiFiClientSecure transport;
  transport.setCACert(OFFICE_ROOTS);
  HTTPClient http;
  http.setConnectTimeout(3500);
  http.setTimeout(3500);
  if (!http.begin(transport, String(endpoint) + action)) return -1;
  http.addHeader("Authorization", "Bearer " + secret);
  http.addHeader("Content-Type", "application/json");
  String body;
  serializeJson(payload, body);
  const int status = http.POST(body);
  const int length = http.getSize();
  if (status == 200 && (length < 1 || length > 2048 ||
                         deserializeJson(reply, http.getString()))) {
    http.end();
    return -1;
  }
  http.end();
  return status;
}

const char *petStateName(OfficePetState state) {
  switch (state) {
    case OfficePetState::Awake: return "awake";
    case OfficePetState::Sleeping: return "sleeping";
    case OfficePetState::Egg: return "egg";
    case OfficePetState::Busy: return "busy";
    default: return "empty";
  }
}

const char *petResultName(OfficePetResult result) {
  switch (result) {
    case OfficePetResult::Applied: return "applied";
    case OfficePetResult::Rejected: return "rejected";
    default: return "uncertain";
  }
}

OfficePetCommand readPetCommand(JsonObjectConst json, const char *currentKey) {
  OfficePetCommand command;
  const char *id = json["id"] | "";
  const char *key = json["key"] | "";
  const char *action = json["action"] | "";
  if (strlen(id) != 32 || strspn(id, "0123456789abcdef") != 32 || strcmp(key, currentKey))
    return command;
  if (!strcmp(action, "feed")) command.action = OfficePetAction::Feed;
  else if (!strcmp(action, "play")) command.action = OfficePetAction::Play;
  else if (!strcmp(action, "clean")) command.action = OfficePetAction::Clean;
  else return command;
  strlcpy(command.id, id, sizeof(command.id));
  strlcpy(command.key, key, sizeof(command.key));
  return command;
}

__attribute__((noinline)) OfficePoll pollPet(bool online, bool linked, const String &secret) {
  static uint32_t nextUpdate = 0;
  static bool wasConnected = false;
  static bool endpointAvailable = false;
  static char lastAckAttempt[sizeof(OfficePetAck::id)] = {};
  if (!online || !linked) {
    wasConnected = false;
    return OfficePoll::Skipped;
  }
  const auto frame = officePetRead();
  if (!frame.ready) {
    wasConnected = false;
    return OfficePoll::Skipped;
  }

  const uint32_t tick = millis();
  if (!wasConnected) nextUpdate = tick;
  wasConnected = true;
  const bool newAck = endpointAvailable && frame.ack.id[0] &&
    strcmp(frame.ack.id, lastAckAttempt);
  if (!newAck && int32_t(tick - nextUpdate) < 0) return OfficePoll::Skipped;
  strlcpy(lastAckAttempt, frame.ack.id, sizeof(lastAckAttempt));

  JsonDocument payload, reply;
  const auto &snapshot = frame.snapshot;
  JsonObject json = payload["snapshot"].to<JsonObject>();
  json["key"] = snapshot.key;
  json["nickname"] = snapshot.nickname;
  json["species"] = snapshot.species;
  json["level"] = snapshot.level;
  json["fullness"] = snapshot.fullness;
  json["joy"] = snapshot.joy;
  json["energy"] = snapshot.energy;
  json["hygiene"] = snapshot.hygiene;
  json["bond"] = snapshot.bond;
  json["state"] = petStateName(snapshot.state);
  json["sick"] = snapshot.sick;
  if (frame.ack.id[0]) {
    JsonObject ack = payload["ack"].to<JsonObject>();
    ack["id"] = frame.ack.id;
    ack["result"] = petResultName(frame.ack.result);
  } else {
    payload["ack"] = nullptr;
  }

  const int status = request("pet-sync", secret, payload, reply);
  const bool accepted = status == 200 && reply.as<JsonObjectConst>().containsKey("command");
  if (accepted) {
    if (!endpointAvailable) Serial.println("OFFICE PET SYNC READY");
    officePetReceive(frame.ack, readPetCommand(reply["command"].as<JsonObjectConst>(), snapshot.key));
  }
  endpointAvailable = accepted;
  const bool unsupported = status == 404 || status == 400 || (status == 200 && !accepted);
  nextUpdate = millis() + (unsupported ? protocolRecheck : petPoll);
  return status == 401 ? OfficePoll::Unauthorized : OfficePoll::Served;
}

void run(void *) {
  Preferences prefs;
  prefs.begin("office-timer", false);
  String secret = prefs.getString("secret", "");
  bool linked = prefs.getBool("linked", false);
  Session session{};
  if (prefs.getBytesLength("session") == sizeof(session))
    prefs.getBytes("session", &session, sizeof(session));
  bool pairing = false, checkin = false, checked = false;
  OfficeBadges badges;
  OfficeInformation information;
  int code = -1;
  uint32_t nextRequest = millis();
  while (true) {
    const uint32_t wall = rtcEpoch();
    const uint32_t utc = utcNow(wall);
    const bool online = WiFi.status() == WL_CONNECTED;
    OfficeCommand command;
    if (xQueueReceive(commands, &command, 0) == pdTRUE) {
      switch (command) {
        case OfficeCommand::Pair:
          if (!linked && secret.length() != 64) {
            const String fresh = randomHex(32);
            if (prefs.putString("secret", fresh)) secret = fresh;
          }
          pairing = !linked && secret.length() == 64;
          break;
        case OfficeCommand::Checkin:
          checkin = linked && online;
          break;
        case OfficeCommand::Start:
          if (linked && utc && !session.started) {
            Session next{utc, wall + duration, {}};
            randomHex(16).toCharArray(next.id, sizeof(next.id));
            if (prefs.putBytes("session", &next, sizeof(next)) == sizeof(next)) session = next;
          }
          break;
        case OfficeCommand::Stop:
          if (session.started && wall && wall < session.deadline && prefs.remove("session")) session = {};
          break;
      }
      nextRequest = millis();
    }
    const bool completed = session.started && wall && wall >= session.deadline;
    OfficeView current{session.started && wall && wall < session.deadline
                          ? min(duration, session.deadline - wall) : 0,
                       code, linked, checked, completed, online, bool(utc),
                       online && linked ? badges : OfficeBadges{},
                       linked ? information : OfficeInformation{}};
    portENTER_CRITICAL(&viewLock);
    view = current;
    portEXIT_CRITICAL(&viewLock);
    if (online && (pairing || linked) && int32_t(millis() - nextRequest) >= 0) {
      JsonDocument payload, reply;
      payload.to<JsonObject>();
      const char *action = pairing ? "pair" : checkin ? "checkin" : completed ? "focus" : "status";
      if (!strcmp(action, "status")) payload["displayVersion"] = 2;
      if (!strcmp(action, "focus")) {
        payload["event"] = session.id;
        payload["started"] = session.started;
      }
      const int status = request(action, secret, payload, reply);
      if (!strcmp(action, "status")) {
        if (status == 200) {
          const OfficeInformation last = information;
          information = {};
          information.fetched = millis();
          const JsonObjectConst display = reply["display"];
          information.serverNow = display["now"] | uint32_t(0);
          information.meetingAt = display["meetingAt"] | uint32_t(0);
          const char *meetingCode = display["meetingCode"] | "";
          if (strlen(meetingCode) == 24 && strspn(meetingCode, "0123456789abcdef") == 24)
            strlcpy(information.meetingCode, meetingCode, sizeof(information.meetingCode));
          information.meetingAlerts = display["meetingAlerts"] | true;
          information.badgeAlerts = display["badgeAlerts"] | true;
          information.showOther = display["showOther"] | true;
          information.brightness = display["brightness"] | 0;
          information.quietFrom = display["quietFrom"] | -1;
          information.quietTo = display["quietTo"] | -1;
          for (int i = 0; i < 3; ++i) {
            const int panel = display["favorites"][i] | i;
            if (panel >= 0 && panel < 4) information.favorites[i] = panel;
          }
          const JsonObjectConst sensor = display["environment"];
          information.sensorAge = sensor["age"] | uint32_t(0);
          information.sensorOffline = !strcmp(sensor["state"] | "", "offline");
          const char *measures[] = {"temperature", "humidity", "co2"};
          for (int i = 0; i < 3; ++i) {
            if (!sensor[measures[i]].is<float>()) continue;
            information.sensorValues[i] = sensor[measures[i]].as<float>();
            information.sensorFields |= 1 << i;
          }
          const JsonObjectConst info = reply["information"];
          const JsonObjectConst printer = info["bambu"];
          auto &bambu = information.bambu;
          strlcpy(bambu.state, printer["state"] | "", sizeof(bambu.state));
          bambu.progress = printer["progress"] | -1;
          bambu.minutes = printer["minutes"] | -1;
          bambu.nozzle = printer["nozzle"] | -1;
          bambu.bed = printer["bed"] | -1;
          bambu.chamber = printer["chamber"] | -1;
          bambu.layer = printer["layer"] | -1;
          bambu.layers = printer["layers"] | -1;
          information.bambuAvailable = !printer.isNull();
          information.bambuAt = information.bambuAvailable ? information.serverNow : last.bambuAt;
          if (!information.bambuAvailable) bambu = last.bambu;
          strlcpy(information.slack, info["slackPresence"] | "", sizeof(information.slack));
          strlcpy(information.officeStatus, info["officeStatus"] | "", sizeof(information.officeStatus));
          information.codexAvailable = !info["codex"].isNull();
          information.codexAt = information.codexAvailable ? information.serverNow : last.codexAt;
          for (int i = 0; i < 2; ++i) {
            const JsonObjectConst window = info["codex"][i];
            information.codexRemaining[i] = window["remaining"] | -1;
            information.codexWindow[i] = window["minutes"] | 0;
            information.codexReset[i] = window["resetAt"] | uint32_t(0);
            if (info["codex"].isNull()) {
              information.codexRemaining[i] = last.codexRemaining[i];
              information.codexWindow[i] = last.codexWindow[i];
              information.codexReset[i] = last.codexReset[i];
            }
          }
        }
        const JsonObjectConst counts = reply["badges"].as<JsonObjectConst>();
        badges = status == 200
          ? OfficeBadges{badgeCount(counts["meetings"]), badgeCount(counts["approvals"]),
                         badgeCount(counts["direct"]), badgeCount(counts["slack"])}
          : OfficeBadges{};
      }
      if (status == 200 && pairing) {
        code = reply["code"].is<const char *>() ? atoi(reply["code"].as<const char *>()) : -1;
        if (reply["connected"] | false) {
          if (prefs.putBool("linked", true)) {
            linked = true;
            pairing = false;
            code = -1;
          }
        }
      } else if (status == 200) {
        checkin = false;
        checked = reply["checkedIn"] | false;
        if (completed && !strcmp(action, "focus") && prefs.remove("session")) session = {};
      } else if (status == 401 && linked) {
        prefs.putBool("linked", false);
        prefs.remove("secret");
        prefs.remove("session");
        linked = checked = checkin = false;
        badges = {};
        information = {};
        officePetReset();
        secret = "";
        session = {};
      } else if (status == 400 && completed && !strcmp(action, "focus") &&
                 utc && uint64_t(session.started) + 7 * 86400 < utc && prefs.remove("session")) {
        session = {};
      }
      nextRequest = millis() + (pairing || completed || checkin ? 5000 : 20000);
    } else if (pollPet(online, linked, secret) == OfficePoll::Unauthorized) {
      nextRequest = millis();
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}
}

void officeBegin() {
  if (commands) return;
  commands = xQueueCreate(4, sizeof(OfficeCommand));
  if (commands && xTaskCreate(run, "office_timer", 12288, nullptr, 1, nullptr) != pdPASS) {
    vQueueDelete(commands);
    commands = nullptr;
  }
}

void officeCommand(OfficeCommand command) {
  officeBegin();
  if (commands) xQueueSend(commands, &command, 0);
}

OfficeView officeView() {
  portENTER_CRITICAL(&viewLock);
  const OfficeView snapshot = view;
  portEXIT_CRITICAL(&viewLock);
  return snapshot;
}
