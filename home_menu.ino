static constexpr HomeDestination HOME_DESTINATIONS[] = {
  {145, 112, 0x058F, S_HUB_FARM},
  {233, 112, 0xC389, S_GYMS},
  {321, 112, 0x7ABF, S_GO_SHOP},
  {145, 207, 0x347A, S_SET_TIME},
  {233, 207, 0x8410, S_HOME_CLOCK},
};

static void homeMenuIcon(int index, int x, int y, uint16_t background) {
  const auto white = UI_WHITE;
  switch (index) {
    case 0:
      gfx->fillTriangle(x - 25, y - 6, x, y - 24, x + 25, y - 6, white);
      gfx->fillRoundRect(x - 18, y - 7, 36, 27, 4, white);
      gfx->fillRoundRect(x - 7, y + 4, 14, 17, 3, background);
      gfx->fillRect(x - 4, y - 10, 8, 6, background);
      break;
    case 1:
      gfx->fillRoundRect(x - 14, y - 20, 28, 27, 6, white);
      gfx->drawRoundRect(x - 22, y - 19, 44, 22, 6, white);
      gfx->fillRect(x - 3, y + 6, 6, 10, white);
      gfx->fillRoundRect(x - 14, y + 15, 28, 6, 2, white);
      gfx->fillCircle(x, y - 7, 5, background);
      break;
    case 2:
      gfx->drawCircle(x, y - 9, 12, white);
      gfx->drawCircle(x, y - 9, 11, white);
      gfx->fillRoundRect(x - 19, y - 4, 38, 27, 6, white);
      gfx->fillCircle(x - 8, y + 3, 2, background);
      gfx->fillCircle(x + 8, y + 3, 2, background);
      break;
    case 4:
      gfx->fillCircle(x, y, 24, 0x1084);
      gfx->drawCircle(x, y, 24, white);
      gfx->drawCircle(x, y, 23, white);
      gfx->drawLine(x, y, x - 9, y - 8, white);
      gfx->drawLine(x, y, x + 12, y - 13, white);
      gfx->drawFastVLine(x, y, 17, 0xFB29);
      gfx->fillCircle(x, y, 2, white);
      break;
    default:
      for (int i = 0; i < 8; ++i) {
        const float angle = i * 0.785398f;
        gfx->fillCircle(x + int(cosf(angle) * 18), y + int(sinf(angle) * 18), 6, white);
      }
      gfx->fillCircle(x, y, 17, white);
      gfx->fillCircle(x, y, 8, background);
      break;
  }
}

void drawHomeMenuTile(const HomeDestination &item) {
  gfx->fillCircle(item.x, item.y + 4, 34, 0x0865);
  gfx->fillCircle(item.x, item.y, 33, item.color);
  const uint16_t highlight = lerp565(item.color, UI_WHITE, 1, 4);
  for (int y = -31; y <= 31; ++y) {
    const int dx = int(sqrtf(31 * 31 - y * y));
    gfx->drawFastHLine(item.x - dx, item.y + y, 2 * dx + 1,
                       lerp565(highlight, item.color, y + 31, 62));
  }
  gfx->drawCircle(item.x, item.y, 33, lerp565(item.color, UI_WHITE, 1, 2));
  const char *name = T(item.label);
  const int size = textW(name, 2) <= 82 ? 2 : 1;
  setSize(size);
  gfx->setTextColor(UI_WHITE);
  setCur(item.x - textW(name, size) / 2, item.y + 39);
  printT(name);
}

void renderHomeMenu() {
  officeBegin();
  gfx->fillScreen(0x0884);
  for (int r = 218; r >= 40; r -= 12)
    gfx->fillCircle(CX, CY, r, lerp565(0x0884, 0x214F, 218 - r, 178));

  for (int i = 0; i < int(sizeof(HOME_DESTINATIONS) / sizeof(HOME_DESTINATIONS[0])); ++i) {
    const auto &item = HOME_DESTINATIONS[i];
    drawHomeMenuTile(item);
    homeMenuIcon(i, item.x, item.y, item.color);
  }
  drawOfficeMenuTiles();

  gfx->fillCircle(CX, 412, 22, 0x31D5);
  gfx->drawCircle(CX, 412, 22, 0x741B);
  for (int i = -1; i <= 1; ++i) {
    gfx->drawLine(CX - 7, 405 + i, CX + 7, 419 + i, UI_WHITE);
    gfx->drawLine(CX - 7, 419 + i, CX + 7, 405 + i, UI_WHITE);
  }
  drawToast();
  gfx->flush();
}

bool homeMenuHit(const HomeDestination &item, int x, int y) {
  const int dx = x - item.x, dy = y - item.y;
  return dx * dx + dy * dy <= 35 * 35 ||
         (abs(dx) <= 39 && dy >= 35 && dy <= 54);
}

void homeMenuTap(int16_t x, int16_t y) {
  if (openOfficeMenuTile(x, y)) return;
  for (int i = 0; i < int(sizeof(HOME_DESTINATIONS) / sizeof(HOME_DESTINATIONS[0])); ++i) {
    const auto &item = HOME_DESTINATIONS[i];
    if (!homeMenuHit(item, x, y)) continue;
    if (i == 0 && !farmReady()) { toast(T(S_NEED_SD)); return; }
    homeMenuOpen = false;
    sfxPlay(SFX_TAP);
    if (i == 0) openFarm();
    else if (i == 1) openGyms();
    else if (i == 2) openShop(0);
    else if (i == 3) { statsOpen = false; openClock(); }
    else manualClockOpen = true;
    return;
  }
  homeMenuOpen = false;
}
