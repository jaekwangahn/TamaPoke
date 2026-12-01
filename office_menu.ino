static constexpr HomeDestination OFFICE_DESTINATIONS[] = {
  {321, 207, 0x058F, S_OFFICE_ATTEND},
  {409, 207, 0x245B, S_OFFICE_MEET},
  {145, 309, 0x7ADF, S_OFFICE_TASK},
  {233, 309, 0xBC45, S_OFFICE_CHAT},
  {321, 309, 0xCA50, S_OFFICE_SLACK},
  {57, 207, 0x348D, S_OFFICE_CODEX},
  {143, 388, 0x064A, S_OFFICE_CODEX},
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

void drawOfficeMenuTiles() {
  const auto badges = officeView().badges;
  const uint8_t counts[] = {0, badges.meetings, badges.approvals, badges.direct, badges.slack, 0, 0};
  for (int i = 0; i < int(sizeof(OFFICE_DESTINATIONS) / sizeof(OFFICE_DESTINATIONS[0])); ++i) {
    const auto &item = OFFICE_DESTINATIONS[i];
    if (i == 6) {
      gfx->fillCircle(item.x, item.y, 33, item.color);
      officeText("Bambu", item.x, item.y + 35, 1, UI_WHITE);
    } else drawHomeMenuTile(item);
    drawOfficeIcon(i, item.x, item.y, item.color);
    if (counts[i]) {
      char label[4];
      if (counts[i] >= 100) snprintf(label, sizeof(label), "99+");
      else snprintf(label, sizeof(label), "%u", unsigned(counts[i]));
      const int x = item.x + 18, y = item.y - 36;
      const int width = textW(label, 2) + 10;
      gfx->fillRoundRect(x - width / 2, y, width, 23, 11, 0xB8A6);
      gfx->drawRoundRect(x - width / 2, y, width, 23, 11, UI_WHITE);
      officeText(label, x, y + 4, 2, UI_WHITE);
    }
  }
}

bool openOfficeMenuTile(int16_t x, int16_t y) {
  for (int i = 0; i < int(sizeof(OFFICE_DESTINATIONS) / sizeof(OFFICE_DESTINATIONS[0])); ++i) {
    if (!homeMenuHit(OFFICE_DESTINATIONS[i], x, y)) continue;
    officePage = i;
    officeMenuOpen = true;
    officeBegin();
    sfxPlay(SFX_TAP);
    return true;
  }
  return false;
}

void officeMenuBack() {
  officeMenuOpen = false;
  officePage = -1;
}

static uint8_t codexGaugeWindow = 0;

static void renderCodexGauge(const OfficeInformation &info) {
  const bool hasSecond = info.codexRemaining[1] >= 0;
  const int window = hasSecond ? codexGaugeWindow : 0;
  const int percent = constrain(int(info.codexRemaining[window]), 0, 100);
  constexpr int centerY = 224, radius = 106, halfWidth = 12;
  constexpr uint16_t sky = 0x665E, track = 0x192C;
  gfx->fillScreen(0x0884);
  for (int r = radius - halfWidth; r <= radius + halfWidth; ++r)
    gfx->drawCircle(CX, centerY, r, track);
  if (percent > 0) {
    const int end = percent * 360;
    for (int step = 0; step <= end; step += 30) {
      const float angle = float(step) * 0.000174532925f;
      gfx->fillCircle(CX + int(roundf(sinf(angle) * radius)),
                      centerY - int(roundf(cosf(angle) * radius)), halfWidth, sky);
    }
  }
  officeText(T(S_OFFICE_CODEX), CX, 62, 2, UI_WHITE);
  char label[32];
  snprintf(label, sizeof(label), "%d%%", percent);
  officeText(label, CX, 185, 7, sky);
  const long minutes = info.codexWindow[window];
  if (minutes >= 1440 && minutes % 1440 == 0)
    snprintf(label, sizeof(label), "%ld-day limit", minutes / 1440);
  else if (minutes >= 60 && minutes % 60 == 0)
    snprintf(label, sizeof(label), "%ld-hour limit", minutes / 60);
  else if (minutes > 0)
    snprintf(label, sizeof(label), "%ld-minute limit", minutes);
  else
    snprintf(label, sizeof(label), "Remaining");
  officeText(label, CX, 252, 2, 0xB5DB);
  if (hasSecond) officeText("Tap ring to switch", CX, 279, 1, 0xB5DB);
  if (info.codexReset[window]) {
    time_t reset = time_t(info.codexReset[window]) + 9 * 3600;
    tm korean{};
    gmtime_r(&reset, &korean);
    strftime(label, sizeof(label), "Reset %m/%d %H:%M KST", &korean);
    officeText(label, CX, 351, 2, 0xB5DB);
  }
}

static void renderBambu(const BambuView &p) {
  constexpr uint16_t green = 0x37EA, dim = 0x2A4C;
  gfx->fillScreen(0x0864);
  officeText("Bambu Lab", CX, 53, 3, UI_WHITE);
  officeText(p.state[0] ? p.state : (p.progress >= 0 ? "LIVE" : "No printer data"), CX, 89, 2, green);
  char value[30];
  constexpr int ry = 190, radius = 72;
  gfx->fillArc(CX, ry, radius, radius - 10, 0, 360, dim);
  if (p.progress > 0)
    gfx->fillArc(CX, ry, radius, radius - 10, 270, 270 + p.progress * 3.6f, green);
  if (p.progress >= 0) snprintf(value, sizeof(value), "%d%%", p.progress);
  else strcpy(value, "--");
  officeText(value, CX, 171, 4, green);
  if (p.minutes >= 0) {
    snprintf(value, sizeof(value), "%ld min", long(p.minutes));
    officeText(value, CX, 216, 2, UI_WHITE);
  }
  const char* titles[] = {"Nozzle", "Bed", "Chamber"};
  const int values[] = {p.nozzle, p.bed, p.chamber};
  const int thresholds[] = {300, 120, 80};
  const uint16_t colors[] = {0xFDD4, 0x665E, green};
  for (int i = 0; i < 3; ++i) {
    const int x = CX + (i - 1) * 111;
    gfx->fillArc(x, 313, 37, 31, 135, 405, dim);
    if (values[i] > 0)
      gfx->fillArc(x, 313, 37, 31, 135, 135 + 270.0f * min(values[i], thresholds[i]) / thresholds[i], colors[i]);
    if (values[i] >= 0) snprintf(value, sizeof(value), "%dC", values[i]);
    else strcpy(value, "--");
    officeText(value, x, 303, 2, UI_WHITE);
    officeText(titles[i], x, 350, 1, colors[i]);
  }
  if (p.layer >= 0 && p.layers > 0) {
    snprintf(value, sizeof(value), "Layer %ld/%ld", long(p.layer), long(p.layers));
    officeText(value, CX, 370, 1, UI_WHITE);
  }
  gfx->fillRoundRect(CX - 63, 392, 126, 37, 16, 0x2337);
  officeText(T(S_BACK), CX, 403, 2, UI_WHITE);
}

void renderOfficeMenu() {
  if (officePage == 6) {
    renderBambu(officeView().information.bambu);
    gfx->flush();
    return;
  }
  const auto info = officeView().information;
  if (officePage == 5 && info.codexRemaining[0] >= 0) {
    renderCodexGauge(info);
    gfx->fillRoundRect(CX - 63, 390, 126, 38, 16, 0x2337);
    officeText(T(S_BACK), CX, 400, 2, UI_WHITE);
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
  if (officePage == 6) {
    if (abs(x - CX) <= 65 && y >= 391 && y <= 430) officeMenuBack();
    return;
  }
  if (officePage == 5 && officeView().information.codexRemaining[0] >= 0) {
    if (abs(x - CX) <= 65 && y >= 390 && y <= 430) officeMenuBack();
    else if (abs(x - CX) <= 120 && y >= 105 && y <= 344 &&
             officeView().information.codexRemaining[1] >= 0) codexGaugeWindow ^= 1;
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
