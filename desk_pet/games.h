// Mini-games on the pet's screen. Joystick to move, press to choose, BOOT to go back to the pet.
#pragma once
#include "face.h"

static void respond(const Reply &r);   // in desk_pet.ino
static void act(Act a);

enum Game { G_NONE, G_MENU, G_SNAKE, G_SIMON };
static Game game = G_NONE;
enum Key { K_NONE, K_PRESS, K_BOOT, K_LEFT, K_RIGHT, K_UP, K_DOWN };
static const int DX[] = {0, 0, 0, -1, 1, 0, 0}, DY[] = {0, 0, 0, 0, 0, -1, 1};

static void title(const char *s, int y = 6) { g.setFont(&fonts::FreeSansBold12pt7b); g.setTextColor(0xF6F2FFu); g.setCursor(10, y); g.print(s); }
static void small(const char *s, int x, int y, uint32_t c = 0x8C86AAu) { g.setFont(&fonts::FreeSans9pt7b); g.setTextColor(c); g.setCursor(x, y); g.print(s); }

// Ends a game: the pet reacts to the score and remembers records.
static void gameOver(int score, int16_t &best, const char *what) {
  game = G_NONE; face.forced = false; pet.add(pet.fun, 15 + min(score, 20)); char b[96];
  if (score > best) { best = score; pet.save(); snprintf(b, sizeof b, "New %s record: %d! I'm so proud of you!", what, score); respond({b, LOVE, NOTHING}); }
  else if (score * 2 >= best && score > 2) { snprintf(b, sizeof b, "%d points! So close to your best of %d!", score, best); respond({b, HAPPY, NOTHING}); }
  else { snprintf(b, sizeof b, "Oops, %d. Your best is %d. Again?", score, best); respond({b, SAD, NOTHING}); } }

// ---- menu
static const char *const MENU[] = {"Snake", "Follow the eyes", "Doom", "Back to Muffin"};
static int menuSel = 0;
static void startSnake(); static void startSimon();
static void menuKey(Key k) {
  if (k == K_UP) menuSel = (menuSel + 3) % 4; if (k == K_DOWN) menuSel = (menuSel + 1) % 4;
  if (k == K_BOOT || (k == K_PRESS && menuSel == 3)) game = G_NONE;
  else if (k == K_PRESS || k == K_RIGHT) { if (menuSel == 0) startSnake(); if (menuSel == 1) startSimon(); if (menuSel == 2) { game = G_NONE; respond({"Rip and tear! Press RESET to get me back.", ANGRY, RUN_DOOM}); } } }
static void menuDraw() {
  g.fillScreen(0); title("Games"); uint32_t c = LOOKS[pet.look].pupil;
  for (int i = 0; i < 4; i++) { int y = 46 + i * 44; bool on = i == menuSel;
    g.fillSmoothRoundRect(20, y, 280, 36, 18, on ? c : 0x1A1826u); small(MENU[i], 40, y + 9, on ? 0xFFFFFFu : 0xB8B2D6u);
    char b[24]; if (i == 0) { snprintf(b, sizeof b, "best %d", pet.bestSnake); small(b, 222, y + 9, on ? 0xE6E2FFu : 0x6C6690u); }
    if (i == 1) { snprintf(b, sizeof b, "best %d", pet.bestSimon); small(b, 222, y + 9, on ? 0xE6E2FFu : 0x6C6690u); } }
  small("up/down to pick, press to play", 10, 224); }

// ---- Snake. 20x13 grid of 16 px cells under a score bar.
static const int SW = 20, SH = 13, CELL = 16, TOP = 32;
static uint8_t sx[SW * SH], sy[SW * SH]; static int slen, sdir, snext, fx_, fy_, sscore; static uint32_t sstep, sdeadAt; static bool sdead;
static void snakeFood() { for (;;) { fx_ = random(SW); fy_ = random(SH); bool hit = false; for (int i = 0; i < slen; i++) hit |= sx[i] == fx_ && sy[i] == fy_; if (!hit) return; } }
static void startSnake() { game = G_SNAKE; slen = 3; for (int i = 0; i < slen; i++) { sx[i] = 8 - i; sy[i] = 6; } sdir = snext = K_RIGHT; sscore = 0; sdead = false; sstep = millis(); snakeFood(); }
static void snakeKey(Key k) { if (k == K_BOOT) { game = G_NONE; return; } if (k >= K_LEFT && (DX[k] != -DX[sdir] || DY[k] != -DY[sdir])) snext = k; }
static void snakeTick() {
  uint32_t t = millis(); if (sdead) { if (t - sdeadAt > 1500) gameOver(sscore, pet.bestSnake, "Snake"); return; }
  if (t - sstep < (uint32_t)max(70, 160 - sscore * 4)) return; sstep = t; sdir = snext;
  int hx = sx[0] + DX[sdir], hy = sy[0] + DY[sdir];
  bool hit = hx < 0 || hy < 0 || hx >= SW || hy >= SH; for (int i = 0; i < slen - 1 && !hit; i++) hit = sx[i] == hx && sy[i] == hy;
  if (hit) { sdead = true; sdeadAt = t; return; }
  bool ate = hx == fx_ && hy == fy_; if (ate && slen < SW * SH) slen++;
  for (int i = slen - 1; i > 0; i--) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; } sx[0] = hx; sy[0] = hy;
  if (ate) { sscore++; snakeFood(); } }
static void snakeDraw() {
  const LookDef &lk = LOOKS[pet.look]; g.fillScreen(0); char b[32]; snprintf(b, sizeof b, "Snake  %d", sscore); title(b); snprintf(b, sizeof b, "best %d", pet.bestSnake); small(b, 240, 9);
  g.drawRoundRect(0, TOP - 1, 320, SH * CELL + 2, 4, 0x2A2838u);
  int hx = fx_ * CELL + 8, hy = TOP + fy_ * CELL + 8, q = 3; uint32_t pink = 0xFF4F9A;      // food: a little heart
  g.fillSmoothCircle(hx - q, hy - 2, q + 1, pink); g.fillSmoothCircle(hx + q, hy - 2, q + 1, pink); g.fillTriangle(hx - 7, hy - 1, hx + 7, hy - 1, hx, hy + 6, pink);
  for (int i = slen - 1; i >= 0; i--) { uint32_t c = sdead && (millis() / 150) % 2 ? 0x55304Au : i ? lk.pupil : lk.white; g.fillSmoothRoundRect(sx[i] * CELL + 1, TOP + sy[i] * CELL + 1, CELL - 2, CELL - 2, 5, c); }
  int ex = sx[0] * CELL + 8 + DX[sdir] * 2, ey = TOP + sy[0] * CELL + 8 + DY[sdir] * 2;   // the head has Muffin's eyes
  for (int s : {-1, 1}) g.fillCircle(ex + (DY[sdir] ? s * 3 : 0), ey + (DX[sdir] ? s * 3 : 0), 2, lk.pupil);
  if (sdead) small("Game over!", 118, 110, 0xFFFFFFu); }

// ---- Follow the eyes: Muffin looks somewhere, you copy the whole sequence with the joystick.
static uint8_t seq[64]; static int slen2, spos, sphase; static uint32_t sat; static bool sgood;   // phase 0 show, 1 your turn, 2 result
static void startSimon() { game = G_SIMON; slen2 = 1; seq[0] = K_LEFT + random(4); spos = 0; sphase = 0; sat = millis() + 700; face.forced = true; face.fgx = face.fgy = 0; face.mood = NORMAL; }
static void simonLook(int k) { face.fgx = DX[k] * 1.1f; face.fgy = DY[k] * 1.3f; }
static void simonKey(Key k) {
  if (k == K_BOOT) { game = G_NONE; face.forced = false; return; }
  if (sphase != 1 || k < K_LEFT) return; simonLook(k); sat = millis() + 350;
  if (k != seq[spos]) { sphase = 2; sgood = false; face.mood = SAD; sat = millis() + 1400; return; }
  if (++spos == slen2) { sphase = 2; sgood = true; face.mood = HAPPY; sat = millis() + 900; } }
static void simonTick() {
  uint32_t t = millis(); if ((int32_t)(t - sat) < 0) return;
  if (sphase == 0) {                                     // show step spos: look 600 ms, then centre 250 ms
    if (spos < slen2 * 2) { if (spos % 2 == 0) { simonLook(seq[spos / 2]); sat = t + 600; } else { face.fgx = face.fgy = 0; sat = t + 250; } spos++; }
    else { sphase = 1; spos = 0; face.mood = CURIOUS; face.fgx = face.fgy = 0; } }
  else if (sphase == 1) { face.fgx = face.fgy = 0; }
  else if (sgood) { if (slen2 < 64) seq[slen2++] = K_LEFT + random(4); spos = 0; sphase = 0; face.mood = NORMAL; face.fgx = face.fgy = 0; sat = t + 500; }
  else gameOver(slen2 - 1, pet.bestSimon, "Follow the eyes"); }
static void simonDraw() {
  face.chat = false; face.talking = false; face.draw(); char b[32]; snprintf(b, sizeof b, "Round %d", slen2); title(b);
  small(sphase == 0 ? "Watch my eyes..." : sphase == 1 ? "Your turn! Copy with the stick" : sgood ? "Yes!" : "Oops!", 10, 222, 0xC9C2F2u); }

// ---- called from the main loop
static void gameKey(Key k) { if (game == G_MENU) menuKey(k); else if (game == G_SNAKE) snakeKey(k); else if (game == G_SIMON) simonKey(k); }
static void gameTick() { if (game == G_SNAKE) snakeTick(); if (game == G_SIMON) simonTick(); }
static void gameDraw() { if (game == G_MENU) menuDraw(); if (game == G_SNAKE) snakeDraw(); if (game == G_SIMON) simonDraw(); }
static void openGame(Act a) { if (a == OPEN_GAMES) { game = G_MENU; menuSel = 0; } if (a == PLAY_SNAKE) startSnake(); if (a == PLAY_SIMON) startSimon(); }
