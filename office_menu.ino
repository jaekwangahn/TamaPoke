#include <qrcode.h>

static void storeMeetingQr(esp_qrcode_handle_t qr);

static constexpr HomeDestination OFFICE_DESTINATIONS[] = {
  {321, 207, 0x058F, S_OFFICE_ATTEND},
  {409, 207, 0x245B, S_OFFICE_MEET},
  {145, 309, 0x7ADF, S_OFFICE_TASK},
  {233, 309, 0xBC45, S_OFFICE_CHAT},
  {321, 309, 0xCA50, S_OFFICE_SLACK},
  {57, 207, 0x348D, S_OFFICE_CODEX},
  {143, 388, 0x064A, S_OFFICE_CODEX},
  {322, 388, 0x0489, S_OFFICE_MEET},
};

static void officeText(const char *text, int x, int y, int size, uint16_t color) {
  setSize(size);
  gfx->setTextColor(color);
  setCur(x - textW(text, size) / 2, y);
  printT(text);
}

static void drawOfficeIcon(int i, int x, int y, uint16_t color) {
  switch (i) {
    case 0:
      gfx->drawRoundRect(x - 19, y - 14, 34, 28, 4, UI_WHITE);
      gfx->fillTriangle(x + 3, y - 9, x + 15, y, x + 3, y + 9, UI_WHITE);
      gfx->fillRect(x - 7, y - 2, 13, 5, UI_WHITE);
      break;
    case 1:
      gfx->fillRoundRect(x - 18, y - 16, 36, 32, 5, UI_WHITE);
      gfx->fillRect(x - 18, y - 8, 36, 4, color);
      gfx->fillRect(x - 9, y - 19, 4, 8, UI_WHITE);
      gfx->fillRect(x + 5, y - 19, 4, 8, UI_WHITE);
      gfx->fillCircle(x, y + 5, 5, color);
      break;
    case 2:
      gfx->fillRoundRect(x - 14, y - 18, 28, 36, 4, UI_WHITE);
      gfx->drawLine(x - 8, y + 1, x - 1, y + 8, color);
      gfx->drawLine(x - 1, y + 8, x + 9, y - 6, color);
      gfx->drawLine(x - 8, y + 2, x - 1, y + 9, color);
      gfx->drawLine(x - 1, y + 9, x + 9, y - 5, color);
      break;
    case 3:
      gfx->fillRoundRect(x - 18, y - 13, 36, 24, 7, UI_WHITE);
      gfx->fillTriangle(x - 11, y + 8, x - 11, y + 18, x + 1, y + 8, UI_WHITE);
      for (int dx : {-9, 0, 9}) gfx->fillCircle(x + dx, y - 1, 2, color);
      break;
    case 4:
      gfx->drawCircle(x, y, 17, UI_WHITE);
      gfx->fillCircle(x, y, 11, UI_WHITE);
      gfx->fillCircle(x + 11, y - 11, 5, color);
      gfx->fillCircle(x + 11, y - 11, 3, UI_WHITE);
      break;
    case 6:
      gfx->fillRect(x-17, y-15, 34, 25, UI_WHITE);
      gfx->fillRect(x-12, y-10, 24, 14, color);
      gfx->fillRect(x-19, y+13, 38, 5, UI_WHITE);
      gfx->fillTriangle(x-4, y-6, x+4, y-6, x, y+1, UI_WHITE);
      break;
    default:
      gfx->drawRoundRect(x - 19, y - 15, 38, 30, 5, UI_WHITE);
      gfx->drawLine(x - 11, y - 6, x - 4, y, UI_WHITE);
      gfx->drawLine(x - 4, y, x - 11, y + 6, UI_WHITE);
      gfx->drawFastHLine(x + 1, y + 6, 10, UI_WHITE);
  }
}

static int officePanel(int slot, const OfficeInformation &info) {
  if (slot == 5) return info.favorites[0];
  if (slot == 1) return info.favorites[1];
  if (slot == 6) return info.favorites[2];
  if (slot != 7) return -1;
  for (int panel = 0; panel < 4; ++panel)
    if (panel != info.favorites[0] && panel != info.favorites[1] && panel != info.favorites[2]) return panel;
  return -1;
}

static const char *officePanelLabel(int panel) {
  switch (panel) {
    case 0: return T(S_OFFICE_CODEX);
    case 1: return "Bambu Lab";
    case 2: return T(S_OFFICE_MEET);
    default: return "Environment";
  }
}

static int meetingQrSize = 0;
static bool meetingQrOpen = false;
static bool meetingQrModules[41][41];

static void storeMeetingQr(esp_qrcode_handle_t qr) {
  const int size = esp_qrcode_get_size(qr);
  if (size > 41 || size < 21) return;
  meetingQrSize = size;
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x)
      meetingQrModules[y][x] = esp_qrcode_get_module(qr, x, y);
}

static void openMeetingQr(const char *code) {
  char link[80];
  snprintf(link, sizeof(link), "https://office.ajkwin.net/#tama-meeting=%s", code);
  esp_qrcode_config_t config = {storeMeetingQr, 6, ESP_QRCODE_ECC_MED};
  meetingQrSize = 0;
  meetingQrOpen = true;
  esp_qrcode_generate(&config, link);
}

static void renderMeetingQr() {
  gfx->fillScreen(0x0884);
  officeText("Meeting QR", CX, 58, 3, UI_WHITE);
  if (meetingQrSize) {
    constexpr int module = 5, quietZone = 4;
    const int width = (meetingQrSize + 2 * quietZone) * module;
    const int left = CX - width / 2, top = 221 - width / 2;
    const int offset = quietZone * module;
    gfx->fillRect(left, top, width, width, UI_WHITE);
    for (int y = 0; y < meetingQrSize; ++y)
      for (int x = 0; x < meetingQrSize; ++x)
        if (meetingQrModules[y][x])
          gfx->fillRect(left + offset + x * module, top + offset + y * module, module, module, 0);
    officeText("Scan with phone camera", CX, 354, 2, UI_WHITE);
  } else officeText("QR unavailable", CX, 215, 3, UI_WHITE);
  gfx->fillRoundRect(CX - 63, 390, 126, 38, 16, 0x2337);
  officeText(T(S_BACK), CX, 400, 2, UI_WHITE);
}

static int activeOfficePanel = -1;
static uint8_t environmentMetric = 0;
static bool bambuDetails = false;

void drawOfficeMenuTiles() {
  const auto state = officeView();
  const auto &info = state.information;
  const bool showBadges = info.badgeAlerts && !info.alertsMuted(info.fetched ? (millis() - info.fetched)/1000 : 0);
  const auto badges = showBadges ? state.badges : OfficeBadges{};
  const uint8_t counts[] = {0, badges.meetings, badges.approvals, badges.direct, badges.slack, 0, 0, 0};
  for (int i = 0; i < int(sizeof(OFFICE_DESTINATIONS) / sizeof(OFFICE_DESTINATIONS[0])); ++i) {
    if (i == 7 && !info.showOther) continue;
    const auto &item = OFFICE_DESTINATIONS[i];
    const int panel = officePanel(i, state.information);
    const int icon = panel < 0 ? i : panel == 0 ? 5 : panel == 1 ? 6 : panel == 2 ? 1 : 4;
    if (panel >= 0) {
      gfx->fillCircle(item.x, item.y, 33, item.color);
      officeText(officePanelLabel(panel), item.x, item.y + 35, 1, UI_WHITE);
      for (int rank = 0; rank < 3; ++rank) {
        if (state.information.favorites[rank] != panel) continue;
        const char label[] = {char('1' + rank), 0};
        gfx->fillCircle(item.x - 21, item.y - 23, 9, 0x0884);
        officeText(label, item.x - 21, item.y - 27, 1, UI_WHITE);
      }
    } else drawHomeMenuTile(item);
    drawOfficeIcon(icon, item.x, item.y, item.color);
    const int count = panel == 2 ? badges.meetings : i == 1 ? 0 : counts[i];
    if (count) {
      char label[4];
      if (count >= 100) snprintf(label, sizeof(label), "99+");
      else snprintf(label, sizeof(label), "%u", unsigned(count));
      const int x = item.x + 18, y = item.y - 36;
      const int width = textW(label, 2) + 10;
      gfx->fillRoundRect(x - width / 2, y, width, 23, 11, 0xB8A6);
      gfx->drawRoundRect(x - width / 2, y, width, 23, 11, UI_WHITE);
      officeText(label, x, y + 4, 2, UI_WHITE);
    }
  }
}

bool openOfficeMenuTile(int16_t x, int16_t y) {
  const auto info = officeView().information;
  for (int i = 0; i < int(sizeof(OFFICE_DESTINATIONS) / sizeof(OFFICE_DESTINATIONS[0])); ++i) {
    if (i == 7 && !info.showOther) continue;
    if (!homeMenuHit(OFFICE_DESTINATIONS[i], x, y)) continue;
    officePage = i;
    activeOfficePanel = officePanel(i, info);
    officeMenuOpen = true;
    officeBegin();
    sfxPlay(SFX_TAP);
    return true;
  }
  return false;
}

void officeMenuBack() {
  meetingQrOpen = false;
  officeMenuOpen = false;
  officePage = -1;
}

static uint8_t codexGaugeWindow = 0;

static void renderOfficeGauge(const char *title, const char *value, const char *detail,
                              const char *footer, int percent, uint16_t color, bool stale) {
  constexpr int centerY = 224, radius = 106, width = 12;
  gfx->fillScreen(0x0884);
  if (stale) color = 0x8CB2;
  for (int r = radius - width; r <= radius + width; ++r)
    gfx->drawCircle(CX, centerY, r, 0x192C);
  if (percent > 0) {
    for (int step = 0; step <= min(percent, 100) * 12; step += 3) {
      const float angle = step * (PI / 600.0f);
      gfx->fillCircle(CX + int(roundf(sinf(angle) * radius)),
                      centerY - int(roundf(cosf(angle) * radius)), width, color);
    }
  }
  officeText(title, CX, 62, 2, UI_WHITE);
  officeText(value, CX, 190, 4, color);
  officeText(detail, CX, 251, 2, UI_WHITE);
  officeText(footer, CX, 351, 2, 0xB5DB);
  gfx->fillRoundRect(CX - 63, 390, 126, 38, 16, 0x2337);
  officeText(T(S_BACK), CX, 400, 2, UI_WHITE);
}

static void renderOfficeMonitor(OfficeView state, int panel) {
  const auto &info = state.information;
  const uint32_t age = info.fetched ? (millis() - info.fetched) / 1000 : 0;
  const bool stale = !state.online || age >= 60;
  char value[24] = "--", detail[32] = "", footer[32] = "";
  const uint32_t lastUpdate = panel == 0 ? info.codexAt : panel == 1 ? info.bambuAt : info.serverNow;
  const bool sourceStale = (panel == 0 && !info.codexAvailable) || (panel == 1 && !info.bambuAvailable);
  if ((stale || sourceStale) && info.fetched) {
    if (lastUpdate) {
      const time_t last = time_t(lastUpdate) + 9 * 3600;
      tm kst{};
      gmtime_r(&last, &kst);
      strftime(footer, sizeof(footer), "Last %H:%M KST", &kst);
    } else snprintf(footer, sizeof(footer), "Last sync %lum ago", (unsigned long)(age / 60));
  }
  int percent = 0;
  uint16_t color = 0x665E;
  bool expired = stale || sourceStale;
  if (panel == 0) {
    const int window = info.codexRemaining[1] >= 0 ? codexGaugeWindow : 0;
    if (info.codexRemaining[window] >= 0) {
      percent = info.codexRemaining[window];
      snprintf(value, sizeof(value), "%d%%", percent);
      if (!expired && info.codexReset[window]) {
        const time_t reset = time_t(info.codexReset[window]) + 9 * 3600;
        tm kst{};
        gmtime_r(&reset, &kst);
        strftime(footer, sizeof(footer), "Reset %m/%d %H:%M KST", &kst);
      }
      snprintf(detail, sizeof(detail), "%ld min window", long(info.codexWindow[window]));
    }
  } else if (panel == 1) {
    color = 0x37EA;
    const auto &p = info.bambu;
    if (p.progress >= 0) {
      percent = p.progress;
      snprintf(value, sizeof(value), "%d%%", percent);
    }
    if (p.minutes >= 0) snprintf(detail, sizeof(detail), "%ld min left", long(p.minutes));
    if (bambuDetails) {
      if (p.nozzle >= 0 || p.bed >= 0 || p.chamber >= 0) {
        char nozzle[8] = "--", bed[8] = "--", chamber[8] = "--";
        if (p.nozzle >= 0) snprintf(nozzle, sizeof(nozzle), "%dC", p.nozzle);
        if (p.bed >= 0) snprintf(bed, sizeof(bed), "%dC", p.bed);
        if (p.chamber >= 0) snprintf(chamber, sizeof(chamber), "%dC", p.chamber);
        snprintf(detail, sizeof(detail), "N %s  B %s  C %s", nozzle, bed, chamber);
      }
      if (!expired && p.layer >= 0 && p.layers > 0)
        snprintf(footer, sizeof(footer), "Layer %ld/%ld", long(p.layer), long(p.layers));
    } else if (!expired && p.state[0]) {
      if (p.nozzle >= 0 && p.bed >= 0)
        snprintf(footer, sizeof(footer), "%s | N %dC / B %dC", p.state, p.nozzle, p.bed);
      else snprintf(footer, sizeof(footer), "%s", p.state);
    }
  } else if (panel == 2 && info.serverNow) {
    if (info.meetingAt > uint64_t(info.serverNow) + age) {
      const uint32_t seconds = info.meetingAt - info.serverNow - age;
      const uint32_t minutes = (seconds + 59) / 60;
      if (minutes < 60) snprintf(value, sizeof(value), "%lu min", (unsigned long)minutes);
      else snprintf(value, sizeof(value), "%luh %02lum", (unsigned long)(minutes / 60), (unsigned long)(minutes % 60));
      percent = 100 - min(uint32_t(100), minutes * 100 / 60);
      const time_t start = time_t(info.meetingAt) + 9 * 3600;
      tm kst{};
      gmtime_r(&start, &kst);
      strftime(detail, sizeof(detail), "%m/%d %H:%M KST", &kst);
      if (!stale && info.meetingCode[0]) strcpy(footer, "Tap ring for QR");
      if (!stale && info.meetingAlerts && !info.alertsMuted(age) && minutes <= 10) color = minutes <= 5 ? 0xFB0D : 0xFE29;
    } else if (!stale) strcpy(detail, "No upcoming meeting");
  } else if (panel == 3) {
    color = 0x3F19;
    const char *labels[] = {"Temperature", "Humidity", "CO2"};
    const char *units[] = {"C", "%", " ppm"};
    const int metric = environmentMetric;
    snprintf(detail, sizeof(detail), "%s", labels[metric]);
    if (info.sensorFields & (1 << metric)) {
      const float reading = info.sensorValues[metric];
      snprintf(value, sizeof(value), "%.0f%s", reading, units[metric]);
      percent = constrain(int(metric == 0 ? reading * 2 : metric == 1 ? reading : reading / 20), 0, 100);
    }
    expired = stale || info.sensorOffline || (info.sensorFields && uint64_t(info.sensorAge) + age >= 180);
    if (expired && info.sensorFields && info.serverNow) {
      const uint32_t last = info.serverNow > info.sensorAge ? info.serverNow - info.sensorAge : 0;
      if (last) {
        const time_t at = time_t(last) + 9 * 3600;
        tm kst{};
        gmtime_r(&at, &kst);
        strftime(footer, sizeof(footer), "Last %H:%M KST", &kst);
      }
    } else if (!expired) strcpy(footer, info.sensorFields ? "Tap ring to switch" : "No sensor data");
  }
  if (expired) {
    if (!footer[0]) strcpy(footer, "Waiting for data");
    else if (detail[0]) {
      const size_t used = strlen(detail);
      snprintf(detail + used, sizeof(detail) - used, " / stale");
    } else strcpy(detail, "Waiting for refresh");
  } else if (!detail[0] && !strcmp(value, "--")) strcpy(detail, "Waiting for data");
  renderOfficeGauge(officePanelLabel(panel), value, detail, footer, percent, color, expired);
}

void renderOfficeMenu() {
  if (meetingQrOpen) {
    renderMeetingQr();
    gfx->flush();
    return;
  }
  if (activeOfficePanel >= 0) {
    renderOfficeMonitor(officeView(), activeOfficePanel);
    gfx->flush();
    return;
  }
  gfx->fillScreen(0x0884);
  gfx->fillCircle(CX, CY, 213, 0x10A9);
  gfx->drawCircle(CX, CY, 211, 0x31D3);
  const auto &item = OFFICE_DESTINATIONS[officePage];
  gfx->fillCircle(CX, 115, 42, item.color);
  drawOfficeIcon(officePage, CX, 115, item.color);
  officeText(T(item.label), CX, 169, 3, UI_WHITE);
  if (officePage == 0) {
    const auto state = officeView();
    if (state.code >= 0 && !state.linked) {
      officeText(T(S_OFFICE_PAIR_CODE), CX, 222, 2, UI_WHITE);
      char pin[12];
      snprintf(pin, sizeof(pin), "%08d", state.code);
      officeText(pin, CX, 252, 4, UI_WHITE);
    } else {
      const auto label = !state.linked ? S_OFFICE_PAIR : state.checked ? S_OFFICE_CHECKED : S_OFFICE_CHECKIN;
      gfx->fillRoundRect(CX - 115, 225, 230, 52, 14, 0x245B);
      officeText(T(label), CX, 242, 2, UI_WHITE);
      if (!state.online) officeText(T(S_OFFICE_OFFLINE), CX, 288, 2, 0xFBC9);
    }
    officeText("office.ajkwin.net", CX, 325, 2, 0xB5DB);
  } else if (officePage == 4 && officeView().information.slack[0]) {
    const auto info = officeView().information;
    officeText(!strcmp(info.slack, "active") ? "Slack Active" : "Slack Away", CX, 224, 3, UI_WHITE);
    if (info.officeStatus[0]) officeText(info.officeStatus, CX, 273, 2, 0xB5DB);
  } else if (officePage >= 1 && officePage <= 3 && officeView().linked && officeView().online) {
    const auto badges = officeView().badges;
    const uint8_t counts[] = {badges.meetings, badges.approvals, badges.direct};
    char label[8];
    snprintf(label, sizeof(label), "%u", unsigned(counts[officePage-1]));
    officeText(label, CX, 228, 4, UI_WHITE);
  } else {
    officeText(T(S_OFFICE_UNAVAILABLE), CX, 237, 2, 0xB5DB);
  }
  gfx->fillRoundRect(CX - 63, 367, 126, 43, 16, 0x2337);
  officeText(T(S_BACK), CX, 380, 2, UI_WHITE);
  gfx->flush();
}

void officeMenuTap(int16_t x, int16_t y) {
  if (meetingQrOpen) {
    if (abs(x - CX) <= 65 && y >= 390 && y <= 430) meetingQrOpen = false;
    return;
  }
  if (activeOfficePanel >= 0) {
    if (abs(x - CX) <= 65 && y >= 390 && y <= 430) officeMenuBack();
    else if (abs(x - CX) <= 120 && y >= 105 && y <= 344) {
      if (activeOfficePanel == 0 && officeView().information.codexRemaining[1] >= 0) codexGaugeWindow ^= 1;
      if (activeOfficePanel == 1) bambuDetails = !bambuDetails;
      if (activeOfficePanel == 2) {
        const auto state = officeView();
        const auto &info = state.information;
        const uint32_t age = (millis() - info.fetched) / 1000;
        if (state.online && info.fetched && age < 60 &&
            info.meetingAt > uint64_t(info.serverNow) + age && info.meetingCode[0])
          openMeetingQr(info.meetingCode);
      }
      if (activeOfficePanel == 3) environmentMetric = (environmentMetric + 1) % 3;
    }
    return;
  }
  if (abs(x - CX) <= 65 && y >= 365 && y <= 413) {
    officeMenuBack();
  } else if (officePage == 0 && abs(x - CX) <= 115 && y >= 225 && y <= 277) {
    const auto state = officeView();
    if (!state.online) return;
    if (!state.linked && state.code < 0) officeCommand(OfficeCommand::Pair);
    else if (state.linked && !state.checked) officeCommand(OfficeCommand::Checkin);
  }
}
