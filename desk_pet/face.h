// The pet: a pixel-art shiba with moods, plus the chat bubbles, drawn into one 320x240 sprite.
// Style inspired by SukunDev/ESP32-Pet-Robot and classic pixel shibas; all art here is original.
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "brain.h"

static LGFX_Sprite g; // the whole screen; tft.h sends it to the display

// 20x20 sprite facing left, chibi proportions. K outline, O fur, D fur shade, C cream. Ears, tail and legs are drawn separately.
static const char *const BODY[] = {
  "", "", "", "",
  "KOOOOOOOOOOK........", "KOOOOOOOOOOOK.......", "KOOOOOOOOOOOK.......", "KOOOOOOOOOOOK.......",
  "KCCCCOOOOOOOK.......", "KCCCCCCOOOOOKKKOOK..", ".KCCCCCCOOOOOOOOOK..", ".KCCCCCOOOOOOOOOOK..",
  ".KCCCCOOOOOOOOOOOK..", ".KOCCOOOODDDDOOOOK..", ".KOOOOOOOOOOOOOOOK..", ".KOOKKOOKKKKOOKOOK.."};
static const char *const EARS_UP[] = {"..KK.....KK.", ".KDK....KDK.", ".KDOK..KODK.", ".KDOOKKOODK."};
static const char *const EARS_PERK[] = {"..K......K..", ".KDK....KDK.", ".KDK....KDK.", ".KDOK..KODK.", ".KDOOKKOODK."}; // one row taller
static const char *const EARS_DOWN[] = {"", "", ".KK......KK.", "KDDKKKKKKDDK"};
static const char *const EARS_BACK[] = {"", "...KK...KK..", "..KDDK.KDDKK", ".KOOOKKOOOK."};
static const char *const LEGS_A[] = {".KOOKKOOK..KOOKOOK..", ".KDOKKDOK..KDOKDOK..", ".KKKKKKKK..KKKKKKK.."};
static const char *const LEGS_B[] = {"KOOK..KOOKKOOK.KOOK.", "KDOK..KDOKKDOK.KDOK.", "KKKK..KKKKKKKK.KKKK."};
static const char *const TAIL_UP[] = {"..KK.", ".KCCK", "KCCCK", "KOCK.", "KOOK."};        // at x=14, y=4
static const char *const TAIL_WAG[] = {"...KK.", "..KCCK", ".KCCCK", "KOCCK.", "KOOK.."}; // leaning, at x=14, y=4
static const char *const TAIL_DOWN[] = {"KOOOK", "...KCK", "...KCK", "....K"};             // drooping, at x=14, y=9

static uint32_t PAL(char c) { switch (c) { case 'K': return 0x7A1F1F; case 'O': return 0xFF8C00; case 'D': return 0xF2641A; case 'C': return 0xFFDDB0; case 'E': return 0x1A0A00;
  case 'M': return 0x5A0E00; case 'P': return 0xFF8FA0; case 'W': return 0xFFFFFF; case 'R': return 0xE8505B; case 'B': return 0x6EC8FF; default: return 0; } }
static uint32_t mix(uint32_t a, uint32_t b, float k) { auto ch = [&](int s) { int p = (a >> s) & 255, q = (b >> s) & 255; return (int)(p + (q - p) * k); }; return lgfx::color888(ch(16), ch(8), ch(0)); }

static struct Face {
  Mood mood = NORMAL; bool chat = false, talking = false;
  float s = 1, x = 160, tx = 160, hopT = 0, night = 0; int dir = -1; uint32_t nextWalk = 3000, nextBlink = 2000, blinkAt = 0, stepAt = 0; int step = 0, gaze = 0; uint32_t gazeAt = 0;
  int S, ox, oy; bool flip;
  void dot(int px, int py, char c) { if (c == '.' || !c) return; int X = flip ? 19 - px : px; g.fillRect(ox + X * S, oy + py * S, S, S, PAL(c)); }
  void rows(const char *const *r, int n, int x0, int y0) { for (int j = 0; j < n; j++) for (int i = 0; r[j][i]; i++) dot(x0 + i, y0 + j, r[j][i]); }
  void icon(const char *const *r, int n, int X, int Y, int u, uint32_t c) { for (int j = 0; j < n; j++) for (int i = 0; r[j][i]; i++) if (r[j][i] != '.') g.fillRect(X + i * u, Y + j * u, u, u, c); }

  // the face. Head spans columns 1-11, eyes sit on rows 6-7, muzzle and mouth on rows 8-10.
  void eyes(uint32_t t) {
    bool blink = mood != ASLEEP && mood != LOVE && t - blinkAt < 140; int e = gaze;
    if (mood == ASLEEP || blink) { for (int c : {2, 3, 4}) dot(c, 7, 'K'); for (int c : {7, 8, 9}) dot(c, 7, 'K'); return; }
    switch (mood) {
      case HAPPY: for (int c : {0, 5}) { dot(2 + c, 7, 'E'); dot(3 + c, 6, 'E'); dot(4 + c, 6, 'E'); dot(5 + c, 7, 'E'); } break;
      case LOVE: for (int c : {0, 5}) { dot(2 + c, 6, 'P'); dot(4 + c, 6, 'P'); dot(2 + c, 7, 'P'); dot(3 + c, 7, 'P'); dot(4 + c, 7, 'P'); dot(3 + c, 8, 'P'); } break;
      case SLEEPY: for (int c : {0, 5}) { dot(3 + c, 7, 'E'); dot(4 + c, 7, 'E'); dot(2 + c, 6, 'D'); dot(3 + c, 6, 'D'); dot(4 + c, 6, 'D'); } break;
      case ANGRY: for (int c : {0, 5}) { dot(3 + c, 7, 'E'); dot(4 + c, 7, 'E'); } dot(2, 5, 'K'); dot(3, 5, 'K'); dot(4, 6, 'K'); dot(9, 5, 'K'); dot(8, 5, 'K'); dot(7, 6, 'K'); break; // brows slope down to the middle
      case SCARED: for (int c : {0, 5}) { dot(2 + c, 6, 'W'); dot(3 + c, 6, 'W'); dot(4 + c, 6, 'W'); dot(2 + c, 7, 'W'); dot(4 + c, 7, 'W'); dot(3 + c, 7, 'E'); } break;
      case SAD: for (int c : {0, 5}) { dot(3 + c, 6, 'E'); dot(4 + c, 6, 'E'); dot(3 + c, 7, 'E'); dot(4 + c, 7, 'E'); dot(4 + c, 6, 'W'); } dot(2, 5, 'K'); dot(10, 5, 'K'); break;      // brows slope up to the middle
      case THINKING: for (int c : {0, 5}) { dot(4 + c, 6, 'E'); dot(3 + c, 6, 'E'); dot(3 + c, 7, 'O'); } break;                                                   // looking up
      case LISTENING: for (int c : {0, 5}) { dot(3 + c, 6, 'E'); dot(4 + c, 6, 'E'); dot(3 + c, 7, 'E'); dot(4 + c, 7, 'E'); dot(3 + c, 6, 'W'); } break;
      default: for (int c : {0, 5}) { dot(3 + c + e, 6, 'E'); dot(4 + c + e, 6, 'E'); dot(3 + c + e, 7, 'E'); dot(4 + c + e, 7, 'E'); dot(4 + c + e, 6, 'W'); } } }
  void mouth(uint32_t t) {
    dot(1, 8, 'E');                                            // nose
    bool open = talking && (t / 110) % 2;
    if (open || mood == HAPPY || (mood == LISTENING)) { dot(2, 9, 'M'); dot(3, 9, 'M'); dot(4, 9, 'M'); dot(2, 10, 'M'); dot(3, 10, 'R'); dot(4, 10, 'M'); return; }
    switch (mood) {
      case SCARED: dot(2, 10, 'M'); dot(3, 9, 'M'); dot(4, 10, 'M'); dot(5, 9, 'M'); break;            // wobbly
      case ANGRY: dot(2, 10, 'M'); dot(3, 9, 'W'); dot(4, 9, 'W'); dot(5, 10, 'M'); break;            // teeth
      case SAD: case SLEEPY: dot(2, 10, 'M'); dot(3, 9, 'M'); dot(4, 9, 'M'); dot(5, 10, 'M'); break;   // frown
      case CURIOUS: case THINKING: dot(3, 9, 'M'); break;                                              // small o
      case ASLEEP: dot(3, 9, 'M'); break;
      default: dot(2, 9, 'M'); dot(3, 10, 'M'); dot(4, 10, 'M'); dot(5, 9, 'M'); }                      // smile
    if (mood == LOVE || mood == HAPPY || mood == NORMAL) { dot(6, 8, 'P'); dot(11, 8, 'P'); } }          // blush

  uint32_t background() { float k = night; return mix(0xEFE264, 0x1C2340, k); }
  void draw() {
    uint32_t t = millis(); const bool lying = mood == ASLEEP;
    night += ((lying ? 1.f : 0.f) - night) * .06f; g.fillScreen(background());
    s += ((chat ? .42f : 1) - s) * .22f; S = s > .9f ? 8 : s < .5f ? 4 : 6;                     // whole pixels keep it crisp
    // where to be: beside the bubbles when chatting, wandering when idle
    if (chat) { tx = 58; } else if (!lying && (mood == NORMAL || mood == CURIOUS) && t > nextWalk) { tx = random(10 * S + 8, 312 - 10 * S); nextWalk = t + random(5000, 11000); }
    float dx = tx - x; bool walking = fabsf(dx) > 3 && !lying; if (walking) { x += constrain(dx, -2.2f, 2.2f) * (chat ? 3 : 1); dir = dx < 0 ? -1 : 1; if (t - stepAt > 140) { stepAt = t; step ^= 1; } } else step = 0;
    if (chat) dir = 1;                                                                            // face the bubbles
    if (t > nextBlink) { blinkAt = t; nextBlink = t + random(2000, 5000); }
    if (t > gazeAt) { gaze = mood == CURIOUS ? (random(2) ? -1 : 1) : random(3) - 1; gazeAt = t + random(900, 2600); if (mood != NORMAL && mood != CURIOUS) gaze = 0; }
    flip = dir > 0;
    int ground = chat ? 214 : 206, bounce = 0;
    if (mood == HAPPY && !walking) bounce = -(int)(fabsf(sinf(t / 140.0f)) * S * 2);
    if (walking) bounce = -(step * S / 2);
    int shake = (mood == SCARED) ? random(-1, 2) * (S / 3 + 1) : (mood == ANGRY && (t / 60) % 2) ? S / 2 : 0;
    ox = (int)x - 10 * S + shake; oy = ground - 19 * S + bounce + (lying ? 4 * S : 0);
    g.fillEllipse((int)x, ground + 2, 9 * S, S + 2, mix(background(), 0x000000, .16f));              // shadow
    // ears
    if (lying || mood == SAD) rows(EARS_DOWN, 4, 0, 0); else if (mood == SCARED || mood == ANGRY) rows(EARS_BACK, 4, 0, 0);
    else if (mood == LISTENING || mood == CURIOUS || (mood == THINKING && (t / 400) % 2)) rows(EARS_PERK, 5, 0, -1); else rows(EARS_UP, 4, 0, 0);
    rows(BODY, lying ? 15 : 16, 0, 0);
    if (lying) { for (int i = 1; i < 18; i++) dot(i, 15, 'K'); for (int i = 1; i < 6; i++) dot(i, 14, i == 1 || i == 5 ? 'K' : 'C'); } // curled up, paws tucked
    else rows(step ? LEGS_B : LEGS_A, 3, 0, 16);
    // tail
    bool wag = mood == HAPPY || mood == LOVE || mood == LISTENING || walking || (talking && mood != SAD);
    if (mood == SAD || mood == SCARED || lying) rows(TAIL_DOWN, 4, 14, 9);
    else if (wag && (t / (mood == HAPPY ? 90 : 180)) % 2) rows(TAIL_WAG, 5, 14, 4); else rows(TAIL_UP, 5, 14, 4);
    eyes(t); mouth(t);
    extras(t); }

  // little effects around the dog, in screen pixels
  void extras(uint32_t t) {
    int hx = flip ? ox + 13 * S : ox + 6 * S, u = max(2, S / 2), top = max(oy - 2 * S, 18 * u);
    int fx = constrain(flip ? ox + 20 * S + u : ox - 6 * u, 2, 312 - 5 * u), fy = max(oy + S, 2);   // just in front of the face                 // above the head
    static const char *const HEART[] = {".X.X.", "XXXXX", "XXXXX", ".XXX.", "..X.."};
    static const char *const QMARK[] = {".XXX.", "X...X", "...X.", "..X..", ".....", "..X.."};
    static const char *const DROP[] = {"..X..", ".XXX.", "XXXXX", ".XXX."};
    static const char *const ANGER[] = {"X.X", ".X.", "X.X"};
    if (mood == LOVE) for (int i = 0; i < 3; i++) { float q = fmodf(t / 1800.0f + i / 3.0f, 1); icon(HEART, 5, hx - 3 * u + (i - 1) * 7 * u + sinf(q * 9) * u, top - q * 14 * u, u, mix(0xFF5A8C, background(), q * q)); }
    if (mood == CURIOUS || mood == THINKING) icon(QMARK, 6, fx, fy - ((t / 300) % 2) * u, u, 0x7A1F1F);
    if (mood == SCARED) icon(DROP, 4, flip ? ox + 7 * S : ox + 12 * S, oy + 3 * S + (t / 60) % (3 * S), u, 0x6EC8FF);
    if (mood == SAD) icon(DROP, 4, flip ? ox + 15 * S : ox + 3 * S, oy + 8 * S + (t / 40) % (6 * S), u, 0x6EC8FF);           // tear
    if (mood == ANGRY) icon(ANGER, 3, hx + 5 * u, top - 4 * u, u + 1, 0xD62B2B);
    if (mood == ASLEEP) { g.setFont(&fonts::FreeSansBold12pt7b); for (int i = 0; i < 3; i++) { float q = fmodf(t / 2600.0f + i / 3.0f, 1); g.setTextSize(.6f + q * .8f); g.setTextColor(mix(0xC9D3FF, background(), q * q)); g.setCursor(hx + (2 + 9 * q) * u * (flip ? 1 : -1), top + 4 * S - q * 18 * u); g.print("z"); } g.setTextSize(1); }
    if (mood == LISTENING) for (int i = 0; i < 5; i++) { int bh = (2 + 6 * fabsf(sinf(t / 130.0f + i * .9f))) * u; g.fillRect(constrain(flip ? ox + 20 * S + u : ox - 15 * u, 2, 300 - 15 * u) + i * 3 * u, fy + 3 * u - bh / 2, 2 * u, bh, 0x2C6BFF); }
    if (mood == HAPPY && !chat) for (int i = 0; i < 2; i++) { float q = fmodf(t / 1500.0f + i / 2.0f, 1); g.fillCircle(hx + (i ? 9 : -9) * u, top - q * 10 * u, u, mix(0xFFFFFF, background(), q)); } }
} face;

// ---- chat bubbles
static int wrap(const String &t, int maxW, String *out, int maxLines) { int n = 0; String cur; int a = 0; while (a < (int)t.length()) { int b = t.indexOf(' ', a); if (b < 0) b = t.length(); String w = t.substring(a, b); a = b + 1;
    while (g.textWidth(w.c_str()) > maxW) { int k = w.length() - 1; while (k > 1 && g.textWidth(w.substring(0, k).c_str()) > maxW) k--; if (cur.length() && n < maxLines) { out[n++] = cur; cur = ""; } if (n < maxLines) out[n++] = w.substring(0, k); w = w.substring(k); }
    String j = cur.length() ? cur + " " + w : w; if (g.textWidth(j.c_str()) > maxW) { if (n < maxLines) out[n++] = cur; cur = w; } else cur = j; }
  if (cur.length() && n < maxLines) out[n++] = cur; return n; }
// Draws text in a bubble; shown = letters typed so far. Returns the bubble's height.
static int bubble(const String &text, int shown, int y, int maxShow, bool mine) { // mine = said by the human
  static String L[20]; const int LH = 22, X0 = 118, X1 = 312, P = 11; g.setFont(&fonts::FreeSans9pt7b); int n = wrap(text, X1 - X0 - 2 * P, L, 20); if (!n) return 0;
  int w = 0; for (int i = 0; i < n; i++) w = max(w, (int)g.textWidth(L[i].c_str())); w += 2 * P; int vis = min(n, maxShow), h = vis * LH + 14, x = mine ? X1 - w : X0; uint32_t c = mine ? 0x2C6BFFu : 0xEEF4FFu;
  if (!mine) g.fillTriangle(x + 4, y + h / 2 - 8, x + 4, y + h / 2 + 8, x - 11, y + h / 2, c); g.fillSmoothRoundRect(x, y, w, h, 13, c); if (mine) g.fillTriangle(X1 - 16, y + h - 2, X1 - 4, y + h - 2, X1 - 3, y + h + 7, c);
  int typed = 0, cnt = 0; for (int i = 0; i < n && cnt < shown; i++) { cnt += L[i].length() + 1; typed = i; } int first = constrain(typed - vis + 1, 0, n - vis); // long text scrolls as it is typed
  int skip = 0; for (int i = 0; i < first; i++) skip += L[i].length() + 1; g.setTextColor(mine ? 0xFFFFFFu : 0x10182Bu);
  for (int i = 0; i < vis; i++) { int left = shown - skip; if (left <= 0) break; g.setCursor(x + P, y + 9 + i * LH); g.print(L[first + i].substring(0, left).c_str()); skip += L[first + i].length() + 1; }
  return h; }
