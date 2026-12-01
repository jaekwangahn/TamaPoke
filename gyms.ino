// Gimnasios: combates por turnos y torneos por equipos (gym.h: reglas; gyms.h: lideres, medallas y
// equipos de cada region). 8 por region, en orden, solo en regiones abiertas; al final, la
// liga (alto mando y campeon, uno tras otro). Se juega a 3 contra 3: el compañero y dos de
// la granja contra los tres del lider; en cada prueba uno contra uno, gana quien se lleve 2.
// Un intento al dia por gimnasio (y por liga). Las pruebas las juega sports.ino.
// (pestaña de TamaPoke.ino: Arduino la une al final del principal)

enum : uint8_t { GY_LIST = 0, GY_DETAIL, GY_TEAM, GY_ORDER, GY_END, GY_COMBAT };
static uint8_t gyStage = GY_LIST, gyRegion = 0, gySel = 0;  // gySel 0..7 gimnasio, 8 liga
static bool gyLeague = false;
static uint8_t lgMember = 0;             // liga: 0..3 alto mando, 4 campeon
static int16_t teamDex[3];               // 0 = el compañero, 1 y 2 de la granja
static Athlete teamA[3];
static int8_t farmPick[2] = { -1, -1 };  // indices en la granja
static uint8_t gyPage = 0;
static uint8_t gyEv[3], gyPerm[3], foePerm[3];  // pruebas; quien de cada equipo hace cada una
static uint8_t gyRound = 0, gyWins = 0, gyLost = 0;
static bool gyWon = false;
static uint8_t gyItem = 0xFF;            // regalo con la medalla
static bool gyNewBadge = false;
static uint32_t gyEndAt = 0;
static uint8_t combatSize = 0, combatAlly = 0, combatRival = 0;
static GymFighter allies[3], rivals[3];
static GymTurn combatLog;
static bool combatHasTurn = false;
static uint32_t combatLastTurn = 0;
static constexpr uint32_t COMBAT_IMPACT_MS = 430;
static constexpr uint32_t COMBAT_TURN_MS = 2 * COMBAT_IMPACT_MS;
static bool combatAnimating = false;
static bool combatAllyFirst = false;
static GymMove combatMove, combatReply;

static bool walkMatch = false;
static bool walkRewardSaved = false;
static WalkEgg walkReward;
static uint16_t walkOpponentLevel = 1;
static bool gyPractice = false;         // consola GYM: sin gastar el intento ni ganar nada

// Gym-person, city and badge proper names currently have EN/ZH source data.
// Korean uses their English spelling; all gym controls use translated T() text.
static const char *gtx(const char *en, const char *zh) { return gLang == LANG_ZH ? zh : en; }

static const GymPerson &foe() { return gyLeague ? LEAGUE[gyRegion][lgMember] : GYMS[gyRegion][gySel].leader; }
static uint8_t foeDifficulty() {
  return gyLeague ? leagueDifficulty(gyRegion, lgMember) : gymDifficulty(gyRegion, gySel);
}
static Athlete foeAthlete(int i) { return leaderAthlete(foe().team[i], foeDifficulty()); }

void openGyms() {
  if (pet.ceremony) return;
  walkMatch = false;
  gymsOpen = true;
  gyPractice = false;
  gyStage = GY_LIST;
  // la primera region abierta en la que aun falte algo
  gyRegion = 0;
  for (int r = 0; r < pet.unlockedRegions(); r++)
    if (!pet.leagueChampion(r)) { gyRegion = r; break; }
}

static void closeGyms() {
  gymsOpen = false;
  for (int i = 0; i < 2; i++) rivalPmd[i].unload();
}

// ---------- medallas ----------

// una medalla: aro dorado, el color del tipo dentro y un rombo brillante en medio; sin
// ganar, solo el contorno
void drawBadge(int cx, int cy, int r, uint8_t type, bool won) {
  uint16_t col = TYPE_COL[type < TY_COUNT ? type : 0];
  if (!won) {
    gfx->drawCircle(cx, cy, r, UI_TRACK);
    gfx->drawCircle(cx, cy, r - 1, UI_TRACK);
    return;
  }
  gfx->fillCircle(cx, cy, r, 0xE5CC);  // aro
  gfx->drawCircle(cx, cy, r, UI_INK);
  int ri = r * 3 / 4, d = ri * 2 / 3;
  gfx->fillCircle(cx, cy, ri, col);
  gfx->drawCircle(cx, cy, ri, UI_INK);
  gfx->fillTriangle(cx, cy - d, cx - d / 2, cy, cx + d / 2, cy, UI_WHITE);  // rombo: arriba claro,
  gfx->fillTriangle(cx, cy + d, cx - d / 2, cy, cx + d / 2, cy, 0xC618);    // abajo en sombra
  gfx->fillCircle(cx - r * 3 / 5, cy - r * 3 / 5, r / 8 + 1, UI_WHITE);     // brillo del aro
}

static void drawGymLock(int cx, int cy) {
  gfx->fillRoundRect(cx - 8, cy - 2, 16, 13, 3, UI_INK);
  gfx->drawCircle(cx, cy - 4, 6, UI_INK);
  gfx->drawCircle(cx, cy - 4, 5, UI_INK);
}

// ---------- lista: los 8 de una region y su liga (es tambien la vitrina de medallas) ----------

#define GL_Y0 96
#define GL_H 56
static void renderGymList() {
  gfx->fillScreen(RGB565_BLACK);
  gfx->fillCircle(CX, CY, 231, UI_BG_DAY);
  bool abierta = gyRegion < pet.unlockedRegions();
  char t[48];
  snprintf(t, sizeof(t), T(S_GYMS_TITLE_FMT), T((StrId)(S_REGION_1 + gyRegion)));
  gfx->setTextColor(abierta ? UI_INK : UI_HINT);
  setSize(3);
  setCur(centerX(t, 3), 34);
  printT(t);
  snprintf(t, sizeof(t), T(S_BADGES_FMT), (unsigned)pet.badgeCount(gyRegion));
  setSize(2);
  setCur(centerX(t, 2), 70);
  printT(t);
  for (int k = 0; k < GYMS_PER_REGION; k++) {
    int col = k % 2, row = k / 2;
    int x = col ? CX + 4 : CX - 170, y = GL_Y0 + row * GL_H;
    const GymInfo &g = GYMS[gyRegion][k];
    bool won = pet.hasBadge(gyRegion, k), open = pet.gymOpen(gyRegion, k);
    gfx->fillRoundRect(x, y, 166, 48, 12, won ? 0xFFDF : UI_WHITE);
    gfx->drawRoundRect(x, y, 166, 48, 12, UI_TRACK);
    drawBadge(x + 26, y + 24, 16, g.leader.type, won);
    if (!open && !won) drawGymLock(x + 26, y + 26);
    gfx->setTextColor(open || won ? UI_INK : UI_HINT);
    const char *n = gtx(g.leader.en, g.leader.zh);
    int ts = textW(n, 2) <= 108 ? 2 : 1;  // "Professor Kukui", "Crasher Wake"...
    setSize(ts);
    setCur(x + 50, y + (ts == 2 ? 16 : 20));
    printT(n);
  }
  // la liga: con las 8 medallas
  bool liga = pet.leagueOpen(gyRegion), campeon = pet.leagueChampion(gyRegion);
  int y = GL_Y0 + 4 * GL_H + 4;
  gfx->fillRoundRect(CX - 110, y, 220, 42, 14, campeon ? 0xE5CC : (liga ? 0x8B9A : UI_TRACK));
  gfx->setTextColor(campeon || liga ? UI_WHITE : UI_HINT);  // apagado: gris sobre gris claro
  setSize(2);
  const char *lt = T(campeon ? S_CHAMPION : S_LEAGUE);
  setCur(CX - textW(lt, 2) / 2, y + 13);
  printT(lt);
  gfx->setTextColor(UI_HINT);
  setCur(centerX(T(S_GYMS_HINT), 2), 396);
  printT(T(S_GYMS_HINT));
  drawToast();
}

static void gymListTap(int16_t x, int16_t y) {
  if (y >= GL_Y0 && y < GL_Y0 + 4 * GL_H) {
    int row = (y - GL_Y0) / GL_H, k = row * 2 + (x >= CX ? 1 : 0);
    gySel = k;
    gyLeague = false;
    gyStage = GY_DETAIL;
    sfxPlay(SFX_TAP);
  } else if (y >= GL_Y0 + 4 * GL_H && y < GL_Y0 + 4 * GL_H + 50 && abs(x - CX) < 110) {
    if (!pet.leagueOpen(gyRegion)) { toast(T(S_LEAGUE_LOCKED)); return; }
    gySel = 8;
    gyLeague = true;
    lgMember = 0;
    gyStage = GY_DETAIL;
    sfxPlay(SFX_TAP);
  }
}

// ---------- ficha de un gimnasio (o de la liga) ----------

// por que no se puede retar ahora (nullptr = si se puede)
static const char *gymBlocked() {
  if (gyPractice) return pet.vacant || pet.isEgg() ? T(S_HATCH_FIRST) : nullptr;
  const char *s = sportsBlocked();
  if (s) return s;
  if (gyRegion >= pet.unlockedRegions()) return T(S_REGION_LOCKED);
  if (gyLeague) {
    if (!pet.leagueOpen(gyRegion)) return T(S_LEAGUE_LOCKED);
    if (pet.leagueTriedToday(gyRegion)) return T(S_GYM_TRIED);
  } else {
    if (!pet.gymOpen(gyRegion, gySel)) return T(S_GYM_NEED_BADGE);
    if (pet.gymTriedToday(gyRegion, gySel)) return T(S_GYM_TRIED);
  }
  return nullptr;
}

static void drawTeamThumbs(const int16_t dex[3], int y) {
  for (int i = 0; i < 3; i++) {
    const uint8_t *t = thumbs.get(dex[i]);
    if (t) drawThumb(t, CX - 140 + i * 100, y, 2, false);
  }
}

static void renderGymDetail() {
  gfx->fillScreen(RGB565_BLACK);
  gfx->fillCircle(CX, CY, 231, UI_BG_DAY);
  const GymPerson &p = foe();
  uint8_t type = p.type < TY_COUNT ? p.type : TY_NORMAL;
  char t[64];
  if (gyLeague) {  // liga: quien toca (alto mando 1-4, luego campeon)
    snprintf(t, sizeof(t), "%s  %u/%u", T(lgMember < 4 ? S_ELITE : S_CHAMP_ROLE), (unsigned)lgMember + 1,
             (unsigned)LEAGUE_SIZE);
  } else {
    const GymInfo &g = GYMS[gyRegion][gySel];
    snprintf(t, sizeof(t), "%s", gtx(g.cityEn, g.cityZh));
  }
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(t, 2), 34);
  printT(t);
  setSize(3);
  setCur(centerX(gtx(p.en, p.zh), 3), 60);
  printT(gtx(p.en, p.zh));
  if (p.type < TY_COUNT) {
    gfx->setTextColor(TYPE_COL[type]);
    setSize(2);
    setCur(centerX(T((StrId)(S_TY_NORMAL + type)), 2), 98);
    printT(T((StrId)(S_TY_NORMAL + type)));
  }
  if (!gyLeague) {  // su medalla
    const GymInfo &g = GYMS[gyRegion][gySel];
    bool won = pet.hasBadge(gyRegion, gySel);
    drawBadge(CX - 90, 140, 14, type, true);
    gfx->setTextColor(won ? UI_BAR_OK : UI_INK);
    setSize(2);
    setCur(CX - 68, 132);
    printT(gtx(g.badgeEn, g.badgeZh));
  }
  // sus tres pruebas y sus tres pokemon
  gymEvents(type, gyEv);
  for (int i = 0; i < 3; i++) {
    gfx->fillRoundRect(CX - 186 + i * 126, 166, 120, 30, 10, EV_COL[gyEv[i]]);
    gfx->setTextColor(UI_WHITE);
    setSize(2);
    const char *n = T(EV_NAME[gyEv[i]]);
    int ts = textW(n, 2) <= 114 ? 2 : 1;
    setSize(ts);
    setCur(CX - 126 + i * 126 - textW(n, ts) / 2, 174);
    printT(n);
  }
  drawTeamThumbs(p.team, 206);
  const char *no = gymBlocked();
  if (!gyLeague) {
    gymCombatButton(CX - 148, 280, 140, "1:1", !no);
    gymCombatButton(CX + 8, 280, 140, "3:3", !no && farmCount() >= 2);
  }
  gymCombatButton(CX - 100, 333, 200, T(S_GYM_SPORTS), !no && farmCount() >= 2);
  if (no) {
    gfx->setTextColor(UI_BAR_BAD);
    setSize(2);
    setCur(centerX(no, 2), 390);
    printT(no);
  }
  drawToast();
}

static void gymDetailTap(int16_t x, int16_t y) {
  const bool fight = !gyLeague && y >= 280 && y < 324 &&
                     abs(x - CX) >= 8 && abs(x - CX) <= 148;
  const bool sports = y >= 333 && y < 377 && abs(x - CX) <= 100;
  if (!fight && !sports) { gyStage = GY_LIST; return; }
  if (const char *no = gymBlocked()) { toast(no); return; }
  combatSize = fight ? (x < CX ? 1 : 3) : 0;
  if (combatSize != 1 && farmCount() < 2) { toast(T(S_NEED_FARM2)); return; }
  sfxPlay(SFX_TAP);
  if (combatSize == 1) { startGymCombat(); return; }
  farmPick[0] = farmPick[1] = -1;
  gyPage = 0;
  gyStage = GY_TEAM;
}

// ---------- equipo: el compañero y dos de la granja ----------

#define FT_X0 (CX - 3 * 46)
#define FT_Y0 150
#define FT_CELL 92
static int farmPages9() { return (farmCount() + 5) / 6; }  // 6 por pagina (3 x 2)

// en una casilla de lado w: su tipo (punto, abajo a la izquierda) y una estrella (arriba a la
// derecha) si su tipo tiene ventaja en alguna de las pruebas de este gimnasio
static void drawFitMarks(int16_t dex, int x, int y, int w) {
  uint8_t ty = typeOf(dex);
  gfx->fillCircle(x + 12, y + w - 12, 6, TYPE_COL[ty]);
  gfx->drawCircle(x + 12, y + w - 12, 6, UI_INK);
  for (int i = 0; i < 3; i++)
    if (typeBonus(gyEv[i], ty) > 1.0f) {
      drawMap(SPR_ICON_STAR, 16, x + w - 22, y + 4, 1, false);
      break;
    }
}

static void renderGymTeam() {
  gfx->fillScreen(RGB565_BLACK);
  gfx->fillCircle(CX, CY, 231, UI_BG_DAY);
  gfx->setTextColor(UI_INK);
  setSize(3);
  setCur(centerX(T(S_PICK_TWO), 3), 34);
  printT(T(S_PICK_TWO));
  // el compañero siempre va
  const uint8_t *t = thumbs.get(pet.speciesId);
  if (t) drawThumb(t, CX - 32, 74, 2, false);
  if (!combatSize) drawFitMarks(pet.speciesId, CX - 40, 74, 80);
  for (int i = 0; i < 6; i++) {
    int idx = gyPage * 6 + i;
    if (idx >= farmCount()) break;
    int x = FT_X0 + (i % 3) * FT_CELL, y = FT_Y0 + (i / 3) * FT_CELL;
    bool sel = farmPick[0] == idx || farmPick[1] == idx;
    if (sel) gfx->fillRoundRect(x, y, FT_CELL - 6, FT_CELL - 6, 12, 0xB6F2);
    gfx->drawRoundRect(x, y, FT_CELL - 6, FT_CELL - 6, 12, sel ? UI_BAR_OK : UI_TRACK);
    const uint8_t *th = thumbs.get(farmAt(idx).speciesId);
    if (th) drawThumbIn(th, x, y, 2, false, FT_CELL - 6);
    if (!combatSize) drawFitMarks(farmAt(idx).speciesId, x, y, FT_CELL - 6);
  }
  bool listo = farmPick[0] >= 0 && farmPick[1] >= 0;
  gfx->fillRoundRect(CX - 90, 340, 180, 42, 14, listo ? UI_BAR_OK : UI_TRACK);
  gfx->setTextColor(listo ? UI_WHITE : UI_HINT);
  setSize(2);
  setCur(CX - textW(T(S_NEXT), 2) / 2, 353);
  printT(T(S_NEXT));
  drawToast();
}

// el atleta de uno de la granja: sus genes y su entrenamiento (de su ficha en la SD)
static Athlete farmAthlete(int idx) {
  PetRec r;
  Athlete a = athleteOf(farmAt(idx).speciesId);
  if (farmPeek(farmAt(idx).speciesId, r)) {
    a.geneAtk = r.geneAtk;
    a.geneDef = r.geneDef;
    a.geneSpe = r.geneSpe;
    a.trAtk = r.trAtk;
    a.trDef = r.trDef;
    a.trSpe = r.trSpe;
  }
  return a;
}

static void toOrder() {
  teamDex[0] = pet.speciesId;
  teamA[0] = petAthlete();
  for (int i = 0; i < 2; i++) {
    teamDex[i + 1] = farmAt(farmPick[i]).speciesId;
    teamA[i + 1] = farmAthlete(farmPick[i]);
  }
  const GymPerson &p = foe();
  gymEvents(p.type < TY_COUNT ? p.type : TY_NORMAL, gyEv);
  Athlete f[3] = { foeAthlete(0), foeAthlete(1), foeAthlete(2) };
  bestAssign(f, gyEv, foePerm);      // el lider pone a cada uno donde mejor va
  bestAssign(teamA, gyEv, gyPerm);   // y al jugador se le propone lo mismo (lo puede cambiar)
  gyStage = GY_ORDER;
}

static void gymTeamTap(int16_t x, int16_t y) {
  if (y >= 340 && y <= 382 && abs(x - CX) < 90) {
    if (farmPick[0] < 0 || farmPick[1] < 0) { toast(T(S_PICK_TWO)); return; }
    sfxPlay(SFX_TAP);
    if (combatSize == 3) startGymCombat();
    else toOrder();
    return;
  }
  if (x < FT_X0 || y < FT_Y0) return;
  int c = (x - FT_X0) / FT_CELL, r = (y - FT_Y0) / FT_CELL;
  if (c > 2 || r > 1) return;
  int idx = gyPage * 6 + r * 3 + c;
  if (idx >= farmCount()) return;
  sfxPlay(SFX_TAP);
  if (farmPick[0] == idx) farmPick[0] = -1;       // otra vez: se quita
  else if (farmPick[1] == idx) farmPick[1] = -1;
  else if (farmPick[0] < 0) farmPick[0] = idx;
  else if (farmPick[1] < 0) farmPick[1] = idx;
  else farmPick[1] = idx;                          // ya habia dos: cambia el segundo
}

// ---------- alineacion: quien hace cada prueba ----------

static const char *memberName(int i) {
  if (i == 0) return pet.nick[0] ? pet.nick : dexName(pet.speciesId);
  const FarmEntry &e = farmAt(farmPick[i - 1]);
  return e.nick[0] ? e.nick : dexName(e.speciesId);
}

#define OR_Y0 92
#define OR_H 74
static void renderGymOrder() {
  gfx->fillScreen(RGB565_BLACK);
  gfx->fillCircle(CX, CY, 231, UI_BG_DAY);
  char t[64];
  if (gyLeague) snprintf(t, sizeof(t), "%s  %s", T(S_LINEUP), gtx(foe().en, foe().zh));
  else snprintf(t, sizeof(t), "%s", T(S_LINEUP));
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(t, 2), 40);
  printT(t);
  setCur(centerX(T(S_LINEUP_HINT), 2), 66);
  gfx->setTextColor(UI_HINT);
  printT(T(S_LINEUP_HINT));
  for (int i = 0; i < 3; i++) {
    int y = OR_Y0 + i * OR_H;
    gfx->fillRoundRect(CX - 175, y, 350, OR_H - 6, 12, UI_WHITE);
    gfx->drawRoundRect(CX - 175, y, 350, OR_H - 6, 12, UI_TRACK);
    gfx->fillRoundRect(CX - 60, y + 6, 120, 26, 8, EV_COL[gyEv[i]]);
    gfx->setTextColor(UI_WHITE);
    const char *n = T(EV_NAME[gyEv[i]]);
    int ts = textW(n, 2) <= 114 ? 2 : 1;
    setSize(ts);
    setCur(CX - textW(n, ts) / 2, y + 12);
    printT(n);
    const uint8_t *mine = thumbs.get(teamDex[gyPerm[i]]), *his = thumbs.get(foe().team[foePerm[i]]);
    if (mine) drawThumb(mine, CX - 170, y + 2, 2, false);
    if (his) drawThumb(his, CX + 106, y + 2, 2, false);
    gfx->setTextColor(UI_INK);
    setSize(2);
    setCur(CX - textW("vs", 2) / 2, y + 40);
    printT("vs");
  }
  gfx->fillRoundRect(CX - 90, OR_Y0 + 3 * OR_H + 4, 180, 42, 14, UI_BAR_OK);
  gfx->setTextColor(UI_WHITE);
  setSize(2);
  setCur(CX - textW(T(S_START), 2) / 2, OR_Y0 + 3 * OR_H + 17);
  printT(T(S_START));
  drawToast();
}

static void startRound();

static void gymOrderTap(int16_t x, int16_t y) {
  if (y >= OR_Y0 + 3 * OR_H && y <= OR_Y0 + 3 * OR_H + 50 && abs(x - CX) < 90) {  // empezar
    bool ok = gyPractice || (gyLeague ? (lgMember > 0 || pet.startLeague(gyRegion)) : pet.startGym(gyRegion, gySel));
    if (!ok) { toast(T(S_GYM_TRIED)); return; }
    sfxPlay(SFX_TAP);
    gyRound = gyWins = gyLost = 0;
    startRound();
    return;
  }
  if (y < OR_Y0 || y >= OR_Y0 + 3 * OR_H || x > CX - 60) return;
  int i = (y - OR_Y0) / OR_H;  // tocar el suyo: lo cambia por el de la siguiente prueba
  int j = (i + 1) % 3;
  uint8_t t = gyPerm[i];
  gyPerm[i] = gyPerm[j];
  gyPerm[j] = t;
  sfxPlay(SFX_TAP);
}

// ---------- la serie: tres pruebas, gana quien se lleve dos ----------

static char roundTitle[48];
static void startRound() {
  uint8_t ev = gyEv[gyRound], mine = gyPerm[gyRound], his = foePerm[gyRound];
  PmdMon *pm = &pmd;
  if (mine != 0) {  // uno de la granja
    rivalPmd[0].load(teamDex[mine], false);
    pm = &rivalPmd[0];
  }
  rivalPmd[1].load(foe().team[his], false);
  snprintf(roundTitle, sizeof(roundTitle), T(S_ROUND_FMT), gtx(foe().en, foe().zh), (unsigned)gyRound + 1);
  sportsRound(ev, pm, memberName(mine), teamA[mine], &rivalPmd[1], dexName(foe().team[his]), foeAthlete(his),
              roundTitle);
}

// el marcador de la serie, en el resultado de cada prueba (ya contando esta)
void gymScoreLine(int y, bool won) {
  char t[48];
  snprintf(t, sizeof(t), "%s %u : %u %s", T(S_YOU), (unsigned)(gyWins + won), (unsigned)(gyLost + !won),
           gtx(foe().en, foe().zh));
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(t, 2), y);
  printT(t);
}

static void finishGym(bool won);

void gymRoundDone(bool won) {
  if (won) gyWins++;
  else gyLost++;
  if (gyWins < 2 && gyLost < 2) {  // aun no se ha decidido: la siguiente
    gyRound++;
    startRound();
    return;
  }
  finishGym(gyWins >= 2);
}

static void finishGym(bool won) {
  gyWon = won;
  if (walkMatch) {
    walkRewardSaved = won && !gyPractice && pet.winWalkBattle(walkReward);
    sfxPlay(won ? SFX_MEDAL : SFX_TAP);
    gyEndAt = millis();
    gyStage = GY_END;
    return;
  }
  gyItem = 0xFF;
  gyNewBadge = false;
  if (gyPractice) {
    if (gyLeague && gyWon && lgMember < LEAGUE_SIZE - 1) {
      lgMember++;
      toOrder();
      return;
    }
  } else if (gyLeague) {
    if (gyWon && lgMember < LEAGUE_SIZE - 1) {  // siguiente del alto mando (o el campeon)
      lgMember++;
      toOrder();
      return;
    }
    if (gyWon) gyNewBadge = pet.winLeague(gyRegion);
  } else if (gyWon) {
    gyNewBadge = pet.winGym(gyRegion, gySel, gyItem);
  }
  if (!gyPractice) pet.sportsDone(gyWon);
  sfxPlay(gyWon ? SFX_MEDAL : SFX_TAP);
  gyEndAt = millis();
  gyStage = GY_END;
  Serial.printf("gimnasio r=%u g=%u liga=%d %s medalla=%d regalo=%d\n", gyRegion, gySel, gyLeague, gyWon ? "gana" : "pierde",
                gyNewBadge, gyItem);
}

static void renderWalkResult() {
  gfx->fillScreen(0x1088);
  gfx->setTextColor(UI_WHITE);
  setSize(4);
  const char *title = T(gyWon ? S_WALK_VICTORY : S_WALK_DEFEAT);
  setCur(centerX(title, 4), 77);
  printT(title);
  if (walkRewardSaved) {
    drawBadge(CX - 55, 177, 28, typeOf(walkReward.dex), true);
    drawItemIcon(eggItem(walkReward.grade), CX + 26, 153);
    char reward[64];
    snprintf(reward, sizeof(reward), "%s +1   %s", T(S_WALK_EGG),
             T(ITEM_NAME[eggItem(walkReward.grade)]));
    setSize(2);
    setCur(centerX(T(S_WALK_MEDAL), 2), 231);
    printT(T(S_WALK_MEDAL));
    setCur(centerX(reward, 2), 263);
    printT(reward);
    const char *name = dexName(walkReward.dex);
    setCur(centerX(name, 2), 291);
    printT(name);
  }
  gymCombatButton(CX - 90, 350, 180, T(S_BACK), true);
}

static void renderGymEnd() {
  if (walkMatch) { renderWalkResult(); return; }
  gfx->fillScreen(RGB565_BLACK);
  gfx->fillCircle(CX, CY, 231, UI_BG_DAY);
  char t[64];
  if (!gyWon) {  // con quien se perdio, el marcador y que probar la proxima vez
    gfx->setTextColor(UI_INK);
    setSize(2);
    const char *m = T(gyLeague ? S_LEAGUE_LOST : S_GYM_LOST);
    setCur(centerX(m, 2), 84);
    printT(m);
    drawTeamThumbs(foe().team, 120);
    if (!combatSize) {
      snprintf(t, sizeof(t), "%s %u : %u %s", T(S_YOU), (unsigned)gyWins, (unsigned)gyLost, gtx(foe().en, foe().zh));
      setCur(centerX(t, 2), 212);
      printT(t);
    }
    gfx->setTextColor(UI_HINT);
    setCur(centerX(T(S_GYM_TIP1), 2), 262);
    printT(T(S_GYM_TIP1));
    setCur(centerX(T(S_GYM_TIP2), 2), 286);
    printT(T(S_GYM_TIP2));
  } else if (gyLeague) {
    drawBadge(CX, 150, 40, TY_DRAGON, true);
    gfx->setTextColor(0xBC23);  // oro oscuro: se lee sobre el fondo claro
    setSize(3);
    setCur(centerX(T(S_LEAGUE_WON), 3), 220);
    printT(T(S_LEAGUE_WON));
    if (gyNewBadge) {  // primera vez: huevo legendario y amuleto iris
      gfx->setTextColor(UI_BAR_OK);
      setSize(2);
      for (int k = 0; k < 2; k++) {
        snprintf(t, sizeof(t), T(S_ALSO_GOT_FMT), T(ITEM_NAME[k ? ITEM_SHINY_CHARM : ITEM_EGG_LEGEND]));
        setCur(centerX(t, 2), 270 + k * 28);
        printT(t);
      }
    }
  } else {
    const GymInfo &g = GYMS[gyRegion][gySel];
    drawBadge(CX, 150, 40, g.leader.type, true);
    snprintf(t, sizeof(t), T(S_GOT_BADGE_FMT), gtx(g.badgeEn, g.badgeZh));
    gfx->setTextColor(UI_INK);
    int ts = gyNewBadge && textW(t, 3) <= 380 ? 3 : 2;
    setSize(ts);
    setCur(centerX(t, ts), 220);
    printT(t);
    if (gyItem != 0xFF) {
      snprintf(t, sizeof(t), T(S_ALSO_GOT_FMT), T(ITEM_NAME[gyItem]));
      gfx->setTextColor(UI_BAR_OK);
      setSize(2);
      setCur(centerX(t, 2), 270);
      printT(t);
    }
  }
  gfx->setTextColor(UI_HINT);
  setSize(2);
  setCur(centerX(T(S_TAP_NEXT), 2), 372);
  printT(T(S_TAP_NEXT));
}

// consola: la ficha de un gimnasio (k = 8: la liga) para probar, sin requisitos ni premios
void gymsPractice(uint8_t r, uint8_t k) {
  if (r >= REGION_COUNT || k > 8) return;
  hubOpen = gymsOpen = true;
  walkMatch = false;
  gyPractice = true;
  gyRegion = r;
  gySel = k;
  gyLeague = k == 8;
  lgMember = 0;
  gyStage = GY_DETAIL;
}

static void gymCombatButton(int x, int y, int w, const char *label, bool enabled) {
  gfx->fillRoundRect(x, y, w, 44, 12, enabled ? UI_BAR_OK : UI_TRACK);
  gfx->setTextColor(enabled ? UI_WHITE : UI_INK);
  setSize(2);
  setCur(x + (w - textW(label, 2)) / 2, y + 14);
  printT(label);
}

static void startGymCombat() {
  if (const char *no = gymBlocked()) { toast(no); return; }
  if (!gyPractice && !pet.startGym(gyRegion, gySel)) { toast(T(S_GYM_TRIED)); return; }
  allies[0] = gymFighter(petAthlete(), pet.level());
  const uint8_t difficulty = foeDifficulty();
  const int rivalLevel = 5 + 2 * difficulty;
  for (int i = 0; i < combatSize; ++i) {
    if (i) {
      const int idx = farmPick[i - 1];
      allies[i] = gymFighter(farmAthlete(idx), farmLevel(farmAt(idx), pet));
    }
    const int foeSlot = combatSize == 1 ? 2 : i;
    rivals[i] = gymFighter(foeAthlete(foeSlot), rivalLevel);
  }
  combatAlly = combatRival = 0;
  combatHasTurn = combatAnimating = false;
  gyStage = GY_COMBAT;
}

void startWalkEncounter(bool practice) {
  if (!mainScreenFree() || sportsBlocked() || pet.ceremony) return;
  if (!practice && !pet.beginWalkBattle()) return;

  walkMatch = true;
  gyPractice = practice;
  walkRewardSaved = false;
  walkReward.dex = random(1, DEX_COUNT + 1);
  walkReward.grade = walkEggGrade(random(100));
  walkOpponentLevel = walkRivalLevel(pet.level(), random(-8, 9));
  allies[0] = gymFighter(petAthlete(), pet.level());
  rivals[0] = gymFighter(athleteOf(walkReward.dex), walkOpponentLevel);
  combatSize = 1;
  combatAlly = combatRival = 0;
  combatHasTurn = combatAnimating = false;
  gymsOpen = true;
  gyStage = GY_COMBAT;
  wakeScreen(millis());
}

void updateWalkEncounter() {
  if (!screenOff && pet.walkBattle.ready(pet.stepsTotal)) startWalkEncounter(false);
}

struct GymTypeMoveName {
  const char *en;
  const char *ko;
};

static constexpr GymTypeMoveName GYM_TYPE_MOVES[] = {
  {"Swift", "스피드스타"}, {"Flamethrower", "화염방사"}, {"Water Gun", "물대포"},
  {"Razor Leaf", "잎날가르기"}, {"Thunderbolt", "10만볼트"}, {"Blizzard", "눈보라"},
  {"Aura Sphere", "파동탄"}, {"Sludge Bomb", "오물폭탄"}, {"Earth Power", "대지의힘"},
  {"Gust", "바람일으키기"}, {"Psychic", "사이코키네시스"}, {"Struggle Bug", "벌레의저항"},
  {"Rock Slide", "스톤샤워"}, {"Night Shade", "나이트헤드"}, {"Dragon Pulse", "용의파동"},
  {"Dark Pulse", "악의파동"}, {"Flash Cannon", "러스터캐논"}, {"Draining Kiss", "드레인키스"},
};
static_assert(sizeof(GYM_TYPE_MOVES) / sizeof(GYM_TYPE_MOVES[0]) == TY_COUNT);

static const char *gymSkillName(GymMove move, uint8_t type) {
  if (move != GymMove::Pulse) return T(StrId(S_GYM_QUICK + uint8_t(move)));
  if (gLang == LANG_ZH) return T(StrId(S_TY_NORMAL + type));
  const auto &name = GYM_TYPE_MOVES[type];
  return gLang == LANG_KO ? name.ko : name.en;
}

static uint16_t gymSkillColor(GymMove move, uint8_t type) {
  constexpr uint16_t colors[] = {0x61FF, 0xFBA5, 0xA27F, 0x4F9A};
  return move == GymMove::Pulse && type != TY_NORMAL ? TYPE_COL[type] : colors[uint8_t(move)];
}

static constexpr int GYM_ALLY_X = 128, GYM_ALLY_GROUND = 296;
static constexpr int GYM_RIVAL_X = 326, GYM_RIVAL_GROUND = 202;

static void drawGymFighter(const GymFighter &fighter, int cx, int ground, bool hit) {
  gfx->fillEllipse(cx, ground, 54, 10, 0x2948);
  gfx->fillEllipse(cx, ground, 39, 6, 0x1906);
  if (hit) gfx->drawEllipse(cx, ground, 55, 11, 0xE5AC);
  if (fighter.dex == DEEPGONG_ID) {
    drawDeepgongPet(cx, ground - 2, 4, false, pet.deepgongStudyLevels + 1);
  } else if (const uint8_t *thumb = thumbs.get(fighter.dex)) {
    const int width = thumb[0], height = thumb[1];
    const auto *palette = thumb + 3;
    const auto *pixels = palette + 2 * thumb[2];
    int left = width, right = -1, top = height, bottom = -1;
    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) {
        if (pixels[y * width + x] == 0xFF) continue;
        left = min(left, x);
        right = max(right, x);
        top = min(top, y);
        bottom = y;
      }
    }
    if (right < left) return;
    const int visibleWidth = right - left + 1, visibleHeight = bottom - top + 1;
    const int scale = max(1, min(112 / visibleWidth, 96 / visibleHeight));
    const int ox = cx - visibleWidth * scale / 2, oy = ground - visibleHeight * scale - 3;
    drawIndexedRuns(visibleWidth, visibleHeight, scale, true,
                    [&](int x, int y) { return indexedKey(pixels[(y + top) * width + x + left], false); },
                    [&](int x, int y, int w, int h, int color) {
                      const uint16_t rgb = palette[2 * color] | (palette[2 * color + 1] << 8);
                      gfx->fillRect(ox + x, oy + y, w, h, rgb);
                    });
  }
}

static void drawGymHp(const GymFighter &fighter, int x, int y, int index, int hp) {
  const char *name = dexName(fighter.dex);
  gfx->fillRoundRect(x, y, 166, 65, 12, 0x1909);
  gfx->drawRoundRect(x, y, 166, 65, 12, 0x3A31);
  gfx->setTextColor(UI_WHITE);
  setSize(textW(name, 2) > 142 ? 1 : 2);
  setCur(x + 12, y + 10);
  printT(name);
  char label[28];
  snprintf(label, sizeof(label), "%d/%d   %d/%d", hp, fighter.maxHp, index + 1, combatSize);
  setSize(2);
  setCur(x + 12, y + 29);
  printT(label);
  gfx->fillRoundRect(x + 12, y + 50, 142, 7, 3, 0x398E);
  if (hp) gfx->fillRoundRect(x + 12, y + 50, 142 * hp / fighter.maxHp, 7, 3,
                            hp * 3 <= fighter.maxHp ? 0xFB66 : 0x4F9A);
}

static void gymImpact(GymMove move, bool fromAlly, int elapsed, int damage, bool shield, uint8_t type) {
  const int sx = fromAlly ? GYM_ALLY_X : GYM_RIVAL_X;
  const int sy = (fromAlly ? GYM_ALLY_GROUND : GYM_RIVAL_GROUND) - 57;
  const int tx = fromAlly ? GYM_RIVAL_X : GYM_ALLY_X;
  const int ty = (fromAlly ? GYM_RIVAL_GROUND : GYM_ALLY_GROUND) - 57;
  const uint16_t color = gymSkillColor(move, type);
  if (shield || move == GymMove::Guard) {
    const int guardX = move == GymMove::Guard ? sx : tx;
    const int guardY = move == GymMove::Guard ? sy : ty;
    for (int ring = 0; ring < 3; ++ring)
      gfx->drawCircle(guardX, guardY, 24 + elapsed / 12 + ring * 5, 0x4F9A);
  }
  if (!damage) return;
  if (elapsed < 165 && move == GymMove::Pulse) {
    const int x = sx + (tx - sx) * elapsed / 165;
    const int y = sy + (ty - sy) * elapsed / 165;
    const int trailX = x - (tx - sx) / 4;
    const int trailY = y - (ty - sy) / 4;
    gfx->drawLine(elapsed < 42 ? sx : trailX, elapsed < 42 ? sy : trailY, x, y, color);
    gfx->drawCircle(x, y, 12, color);
    gfx->fillCircle(x, y, 9, color);
    gfx->fillCircle(x, y, 4, UI_WHITE);
    return;
  }
  if (elapsed < 165) return;
  const int radius = 12 + (elapsed - 165) / 6;
  if (move == GymMove::Quick) {
    gfx->drawLine(tx - radius, ty + 12, tx + radius, ty - 14, color);
    gfx->drawLine(tx - radius + 8, ty + 18, tx + radius, ty - 5, UI_WHITE);
  } else {
    gfx->drawCircle(tx, ty, radius, color);
    if (move == GymMove::Heavy) gfx->drawCircle(tx, ty, radius + 5, color);
  }
  for (int i = 0; i < 8; ++i) {
    const float angle = i * 0.785398f;
    const int dx = int(cosf(angle) * radius), dy = int(sinf(angle) * radius);
    gfx->drawLine(tx + dx / 2, ty + dy / 2, tx + dx, ty + dy, color);
    gfx->fillCircle(tx + dx, ty + dy, i % 2 ? 1 : 2, i % 2 ? color : UI_WHITE);
  }
  char label[12];
  snprintf(label, sizeof(label), "-%d", damage);
  gfx->setTextColor(UI_WHITE);
  setSize(3);
  setCur(tx - textW(label, 3) / 2, ty - 35 - (elapsed - 165) / 9);
  printT(label);
}

static void finishCombatAnimation() {
  combatAnimating = false;
  if (!rivals[combatRival].hp && ++combatRival == combatSize) finishGym(true);
  else if (!allies[combatAlly].hp && ++combatAlly == combatSize) finishGym(false);
}

static void drawGymArena() {
  gfx->fillScreen(0x1127);
  for (int y = 0; y < 320; y += 4)
    gfx->fillRect(0, y, LCD_WIDTH, 4, lerp565(0x1127, 0x42EA, y, 320));

  // Receding ridge, low outer wall, and a segmented basalt ring.
  for (int x = 0; x < LCD_WIDTH; x += 41) {
    const int crest = 97 + (x * 17) % 46;
    gfx->fillTriangle(x - 25, 179, x + 16, crest, x + 70, 179, 0x2188);
  }
  gfx->fillRect(0, 167, LCD_WIDTH, 153, 0x39C9);
  gfx->drawFastHLine(0, 167, LCD_WIDTH, 0x63CF);
  for (int x = 8; x < LCD_WIDTH; x += 44)
    gfx->drawLine(x, 168, x + 9, 185, 0x2907);
  gfx->fillEllipse(CX, 244, 203, 78, 0x2187);
  gfx->fillEllipse(CX, 237, 196, 73, 0x4AAC);
  gfx->drawEllipse(CX, 237, 195, 72, 0xA54E);
  gfx->drawEllipse(CX, 237, 185, 65, 0x6BCF);
  for (int y = 198; y <= 282; y += 14) {
    const int half = 170 - abs(y - 240);
    gfx->drawFastHLine(CX - half, y, half * 2, 0x424A);
    for (int x = CX - 108 + (y % 4) * 9; x < CX + 132; x += 52)
      gfx->drawLine(x, y, x - 6, y + 13, 0x424A);
  }
  gfx->drawEllipse(CX, 238, 33, 11, 0x8C6E);
  gfx->drawLine(CX - 19, 238, CX + 19, 238, 0x8C6E);
  gfx->drawLine(CX, 231, CX, 245, 0x8C6E);
  for (int i = 0; i < 18; ++i) {
    const int x = (i * 97 + 41) % LCD_WIDTH, y = 76 + (i * 53) % 80;
    gfx->fillCircle(x, y, 1, i % 4 ? 0x63CF : 0xDE32);
  }
}

static void renderGymCombat() {
  const int elapsed = combatAnimating ? millis() - combatLastTurn : 0;
  if (combatAnimating && elapsed >= COMBAT_TURN_MS) {
    finishCombatAnimation();
    if (gyStage != GY_COMBAT) { renderGymEnd(); return; }
  }
  const int phase = elapsed % COMBAT_IMPACT_MS;
  const bool fromAlly = elapsed < COMBAT_IMPACT_MS ? combatAllyFirst : !combatAllyFirst;
  const auto move = fromAlly ? combatMove : combatReply;
  const int damage = fromAlly ? combatLog.dealt : combatLog.taken;
  const bool impact = combatAnimating && phase >= 165 && phase < 245 && damage;
  const int advance = combatAnimating && move != GymMove::Guard && damage && phase < 165
                        ? (phase < 82 ? phase : 165 - phase) / 4 : 0;
  drawGymArena();
  char title[48];
  snprintf(title, sizeof(title), "%s  %u:%u", T(walkMatch ? S_WALK_BATTLE : S_GYM_BATTLE), unsigned(combatSize), unsigned(combatSize));
  gfx->setTextColor(UI_WHITE);
  setSize(3);
  setCur(centerX(title, 3), 40);
  printT(title);
  if (walkMatch) {
    char level[18];
    snprintf(level, sizeof(level), "RIVAL Lv.%u", unsigned(walkOpponentLevel));
    setSize(2);
    setCur(centerX(level, 2), 66);
    printT(level);
  }
  const auto &mine = allies[combatAlly];
  const auto &rival = rivals[combatRival];
  drawGymFighter(rival, GYM_RIVAL_X - (!fromAlly ? advance : 0), GYM_RIVAL_GROUND, impact && fromAlly);
  drawGymFighter(mine, GYM_ALLY_X + (fromAlly ? advance : 0), GYM_ALLY_GROUND, impact && !fromAlly);
  const bool firstApplied = elapsed >= 165, secondApplied = elapsed >= COMBAT_IMPACT_MS + 165;
  drawGymHp(rival, 55, 91, combatRival,
            rival.hp + (combatAnimating && !(combatAllyFirst ? firstApplied : secondApplied) ? combatLog.dealt : 0));
  drawGymHp(mine, 241, 218, combatAlly,
            mine.hp + (combatAnimating && !(combatAllyFirst ? secondApplied : firstApplied) ? combatLog.taken : 0));
  const uint8_t allyType = typeOf(mine.dex);
  const uint8_t actingType = fromAlly ? allyType : typeOf(rival.dex);
  if (combatAnimating) gymImpact(move, fromAlly, phase, damage,
                               !fromAlly && combatMove == GymMove::Guard, actingType);

  char report[48];
  const char *message = T(S_GYM_CHOOSE_MOVE);
  if (combatHasTurn) {
    snprintf(report, sizeof(report), "%s %d / %s %d", T(S_GYM_DEALT), combatLog.dealt,
             T(S_GYM_TAKEN), combatLog.taken);
    message = combatAnimating ? gymSkillName(move, actingType) : report;
  }
  gfx->setTextColor(UI_WHITE);
  setSize(2);
  setCur(centerX(message, 2), 320);
  printT(message);
  for (int i = 0; i < 4; ++i) {
    const int x = CX - 123 + (i % 2) * 126, y = 345 + (i / 2) * 41;
    const uint16_t color = gymSkillColor(GymMove(i), allyType);
    const bool selected = combatAnimating && uint8_t(combatMove) == i;
    gfx->fillRoundRect(x, y, 120, 36, 10, selected ? 0x3190 : 0x1909);
    gfx->drawRoundRect(x, y, 120, 36, 10, color);
    const char *label = gymSkillName(GymMove(i), allyType);
    gfx->setTextColor(UI_WHITE);
    const int size = textW(label, 2) <= 112 ? 2 : 1;
    setSize(size);
    setCur(x + (120 - textW(label, size)) / 2, y + (size == 2 ? 11 : 14));
    printT(label);
  }
}

static void gymCombatTap(int16_t x, int16_t y) {
  const int col = x - (CX - 123), row = y - 345;
  if (combatAnimating || col < 0 || col >= 246 || row < 0 || row >= 77 ||
      col % 126 >= 120 || row % 41 >= 36) return;
  combatMove = GymMove(row / 41 * 2 + col / 126);
  combatReply = GymMove(random(3));
  GymFighter &mine = allies[combatAlly], &rival = rivals[combatRival];
  combatAllyFirst = gymMoveSpeed(mine, combatMove) >= gymMoveSpeed(rival, combatReply);
  combatLog = gymResolveTurn(mine, rival, combatMove, combatReply);
  if (combatMove == GymMove::Guard && mine.hp && rival.hp) {
    combatLog.dealt = min(rival.hp, 4 + mine.attack / 8);
    rival.hp -= combatLog.dealt;
  }
  combatHasTurn = combatAnimating = true;
  combatLastTurn = millis();
  sfxPlay(SFX_TAP);
}

// ---------- pantalla, toques y deslizar ----------

void renderGyms() {
  switch (gyStage) {
    case GY_COMBAT: renderGymCombat(); break;
    case GY_LIST: renderGymList(); break;
    case GY_DETAIL: renderGymDetail(); break;
    case GY_TEAM: renderGymTeam(); break;
    case GY_ORDER: renderGymOrder(); break;
    default: renderGymEnd();
  }
  gfx->flush();
}

void gymsTap(int16_t x, int16_t y) {
  switch (gyStage) {
    case GY_COMBAT: gymCombatTap(x, y); break;
    case GY_LIST: gymListTap(x, y); break;
    case GY_DETAIL: gymDetailTap(x, y); break;
    case GY_TEAM: gymTeamTap(x, y); break;
    case GY_ORDER: gymOrderTap(x, y); break;
    default:
      if (millis() - gyEndAt < 1500) break;  // no con un toque que aun llega
      for (int i = 0; i < 2; i++) rivalPmd[i].unload();
      if (walkMatch) closeGyms();
      else gyStage = GY_LIST;
  }
}

// en la lista: izquierda/derecha cambia de region (de la primera, a la derecha, se sale);
// en las demas pantallas, a la derecha se vuelve atras
void gymsSwipe(int dir) {
  if (gyStage == GY_COMBAT) {
    if (dir > 0) finishGym(false);
    return;
  }
  if (gyStage == GY_LIST) {
    int r = (int)gyRegion + (dir > 0 ? -1 : 1);
    if (r < 0) { closeGyms(); return; }
    if (r < REGION_COUNT) gyRegion = r;
    return;
  }
  if (dir <= 0) {
    if (gyStage == GY_TEAM && farmPages9() > 1) gyPage = (gyPage + 1) % farmPages9();
    return;
  }
  if (walkMatch && gyStage == GY_END) { closeGyms(); return; }
  if (gyStage == GY_DETAIL || gyStage == GY_END) gyStage = GY_LIST;
  else if (gyStage == GY_TEAM) gyStage = GY_DETAIL;
  else if (gyStage == GY_ORDER && !(gyLeague && lgMember > 0)) gyStage = GY_TEAM;  // la liga, ya empezada, sigue
}
