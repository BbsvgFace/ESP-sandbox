// The pet's face: the whole screen is the face, two big flat eyes on black, plus the chat bubbles.
// Look inspired by Lil Guy (lilguy.net, "cat-starboy" eyes) and SukunDev/ESP32-Pet-Robot; the drawing code and shapes here are original.
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "brain.h"
#include "candle.h"   // the Candle face style (from variants/candle); pet.style chooses it

static LGFX_Sprite g; // the whole screen; tft.h sends it to the display

struct Col { float r, g, b; };
static Col C3(uint32_t c) { return {(float)((c >> 16) & 255), (float)((c >> 8) & 255), (float)(c & 255)}; }
static Col lerpC(Col a, Col b, float k) { return {a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k}; }
static uint32_t U(Col c) { return lgfx::color888(c.r, c.g, c.b); }
static inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static uint16_t *fb; // the sprite's pixels: RGB565, high byte first
static inline void blendPx(int x, int y, const Col &c, float a) {
  if (a <= .004f) return; uint16_t &p = fb[y * 320 + x]; float r = c.r, gg = c.g, b = c.b;
  if (a < .996f) { uint16_t v = __builtin_bswap16(p); r = (v >> 11) * 8.226f; gg = ((v >> 5) & 63) * 4.048f; b = (v & 31) * 8.226f; r += (c.r - r) * a; gg += (c.g - gg) * a; b += (c.b - b) * a; }
  p = __builtin_bswap16((((int)r >> 3) << 11) | (((int)gg >> 2) << 5) | ((int)b >> 3)); }

// One eye: a flat, slightly leaning oval. Lids cut straight lines across it (tilt lowers the inner end), smile cuts it
// from below into an arc. The pupil is an oval too (round by default, tiny when scared). All in the eye's own rotated frame.
struct Eye { float cx, cy, rx, ry, rot, lidT, tilt, lidB, smile, px, py, pw, ph, glow; Col white, pupil; };
static Eye lerpE(const Eye &a, const Eye &b, float k) { Eye e = a; float *p = &e.cx; const float *q = &b.cx; for (int i = 0; i < 14; i++) p[i] += (q[i] - p[i]) * k; e.white = lerpC(a.white, b.white, k); e.pupil = lerpC(a.pupil, b.pupil, k); return e; }
static void drawEye(const Eye &e, bool innerIsRight, bool heart) {
  const float R = max(e.rx, e.ry), pad = 3 + (e.glow > .02f ? R * .35f : 0), rmin = min(e.rx, e.ry), cs = cosf(e.rot), sn = sinf(e.rot), tilt = innerIsRight ? e.tilt : -e.tilt;
  const int x0 = max(0, (int)(e.cx - R - pad)), x1 = min(319, (int)(e.cx + R + pad)), y0 = max(0, (int)(e.cy - R - pad)), y1 = min(239, (int)(e.cy + R + pad));
  const float topY = -e.ry + e.lidT * 2 * e.ry, botY = e.ry - e.lidB * 2 * e.ry, scy = e.ry * (2.3f - 1.65f * e.smile), srx = e.rx * 1.35f, sry = e.ry * 1.2f;
  const float pcx = e.px * e.rx * .42f, pcy = e.py * e.ry * .42f, prx = max(.01f, e.pw * e.rx), pry = max(.01f, e.ph * e.ry), pmin = min(prx, pry); const Col black = {0, 0, 0};
  // no divisions in the loop: the ESP32-S3 has no fast hardware divide
  const float irx2 = 1 / (e.rx * e.rx), iry2 = 1 / (e.ry * e.ry), iprx2 = 1 / (prx * prx), ipry2 = 1 / (pry * pry), isrx2 = 1 / (srx * srx), isry2 = 1 / (sry * sry), hr = rmin * .5f, hp = pmin * .5f, hs = min(srx, sry) * .5f, ipry = 1.15f / pry;
  const float span = (e.glow > .02f ? R * 1.36f : R) + 2;               // only the eye itself, plus its glow if any
  for (int y = y0; y <= y1; y++) {
    const float dy = y + .5f - e.cy, h2 = span * span - dy * dy; if (h2 <= 0) continue; const float hw = sqrtf(h2);
    const int xa = max(x0, (int)(e.cx - hw)), xb = min(x1, (int)(e.cx + hw)); const float dx0 = xa + .5f - e.cx;
    float lx = dx0 * cs + dy * sn, ly = -dx0 * sn + dy * cs;
    for (int x = xa; x <= xb; x++, lx += cs, ly -= sn) {
      const float en = lx * lx * irx2 + ly * ly * iry2;
      if (en > 1.8f) continue;
      if (e.glow > .02f && en > .9f) blendPx(x, y, e.white, e.glow * .3f * clamp01(1 - (en - 1) * 1.7f) * clamp01((ly - (topY + tilt * lx)) / (R * .25f) + 1));  // soft glow, not above the lid
      float a = clamp01((1 - en) * hr + .5f); if (a <= 0) continue;
      a *= clamp01(ly - (topY + tilt * lx) + .5f) * clamp01(botY - ly + .5f);
      if (e.smile > .01f) { float sy = ly - scy; a *= 1 - clamp01((1 - lx * lx * isrx2 - sy * sy * isry2) * hs + .5f); }
      if (a <= .004f) continue;
      Col c = e.white;
      if (e.pw > .03f) { const float qx = lx - pcx, qy = ly - pcy; float pc;
        if (heart) { float hx = qx * ipry, hy = -qy * ipry + .3f, t = hx * hx + hy * hy - 1; pc = t * t * t - hx * hx * hy * hy * hy <= 0 ? 1 : 0; }
        else pc = clamp01((1 - qx * qx * iprx2 - qy * qy * ipry2) * hp + .5f);
        if (pc > 0) c = lerpC(c, e.pupil, pc); }
      blendPx(x, y, c, a); } } }

static const uint32_t STAR_WHITE = 0xF6F2FF, STAR_BLUE = 0x5B74F2, GLOW_PURPLE = 0xB48CFF, GLOW_DOT = 0xFFF4C2;

static struct Face {
  Mood mood = NORMAL; bool chat = false, talking = false; float s = 1, night = 0;
  Eye L, R; bool started = false; uint32_t nextBlink = 2000, blinkAt = 0, gazeAt = 0; float gx = 0, gy = 0;
  bool forced = false; float fgx = 0, fgy = 0;   // a game steers the gaze
  // where each mood puts the eyes, before the face is moved and scaled
  void target(Eye &l, Eye &r, uint32_t t) {
    // the chosen look; "classic" is Lil Guy style white eyes with big round periwinkle pupils
    const LookDef &lk = LOOKS[pet.look]; const PupilDef &pd = PUPILS[pet.pupil];
    Eye b = {0, 0, 62, 70, 0, 0, 0, 0, 0, 0, gy * .7f + .12f, pd.w, pd.h, 0, C3(lk.white), C3(lk.pupil)}; l = b; r = b;
    l.rot = -.13f; r.rot = .13f; l.px = .32f + gx * .6f; r.px = -.32f + gx * .6f;  // separate ovals leaning outward, pupils toward the middle
    auto both = [&](auto f) { f(l); f(r); };
    switch (mood) {
      case HAPPY: both([](Eye &e) { e.smile = 1; e.pw = 0; e.ry *= .92f; }); break;
      case CURIOUS: l.rx *= .86f; l.ry *= .86f; r.rx *= 1.12f; r.ry *= 1.12f; both([&](Eye &e) { e.px = gx >= 0 ? .85f : -.85f; e.pw = .5f; e.ph = .41f; }); break;
      case SLEEPY: both([](Eye &e) { e.lidT = .52f; e.tilt = .04f; e.pw = .1f; e.ph = .1f; e.py = .35f; e.glow = .55f; e.white = C3(GLOW_PURPLE); e.pupil = C3(GLOW_DOT); }); break;
      case ASLEEP: both([](Eye &e) { e.lidT = 1; e.pw = 0; e.white = C3(GLOW_PURPLE); }); break;
      case ANGRY: both([](Eye &e) { e.lidT = .42f; e.tilt = .34f; e.pw = .1f; e.ph = .08f; e.px = 0; e.py = .25f; e.glow = 1; e.white = C3(GLOW_PURPLE); e.pupil = C3(GLOW_DOT); }); break;
      case SCARED: both([](Eye &e) { e.rx *= .9f; e.ry *= 1.12f; e.pw = .16f; e.ph = .13f; e.px = random(-10, 11) / 40.0f; e.py = 0; }); break;
      case LOVE: both([&](Eye &e) { e.pw = e.ph = .6f + .05f * sinf(t / 110.0f); e.px = 0; e.py = .05f; e.pupil = C3(0xFF4F9A); }); break;
      case SAD: both([](Eye &e) { e.lidT = .3f; e.tilt = -.3f; e.py = .6f; e.px = 0; e.pw = .42f; e.ph = .34f; }); break;
      case LISTENING: both([](Eye &e) { e.rx *= 1.05f; e.ry *= 1.08f; e.pw = .48f; e.ph = .39f; e.px = 0; e.py = -.15f; }); break;
      case THINKING: both([](Eye &e) { e.px = .55f; e.py = -.65f; e.lidT = .1f; e.pw = .36f; e.ph = .29f; }); r.lidT = .22f; break;
      default: break; }
    if (talking && mood != ASLEEP) { float k = 1 + .07f * sinf(t / 65.0f); l.ry *= k; r.ry *= k; }
  }
  // rain, snow or lightning behind the eyes, from the live weather
  void weatherFx(uint32_t t) {
    if (!pet.wx || chat) return; int c = pet.wcode; bool storm = c >= 95, rain = (c >= 51 && c <= 67) || (c >= 80 && c <= 82) || storm, snow = (c >= 71 && c <= 77) || c == 85 || c == 86;
    if (storm && (t / 50) % 97 == 0) g.fillScreen(0x1E1C33u);
    if (rain) for (int i = 0; i < 26; i++) { int x = (i * 97 + (int)(t / 30)) % 340 - 10, y = (int)((t / 4 + i * 61) % 270) - 20; g.drawLine(x, y, x - 3, y + 9, 0x24345Eu); }
    if (snow) for (int i = 0; i < 30; i++) { int y = (int)((t / 28 + i * 53) % 260) - 10, x = (i * 71) % 320 + (int)(6 * sinf(t / 700.0f + i)); g.fillCircle(x, y, 1 + i % 2, 0x8E95B8u); } }
  candle::Face candleEyes;   // keeps its own animation state, about 5 KB
  void drawCandle() {
    static constexpr candle::Mood M[] = {candle::Rest, candle::Happy, candle::Curious, candle::Sleepy, candle::Asleep, candle::Angry,
                                         candle::Scared, candle::Love, candle::Sad, candle::Listening, candle::Thinking};
    static_assert(THINKING == 10, "keep the Candle mood order in step with brain.h");
    candle::Input in; in.mood = M[mood]; in.shape = (candle::Shape)pet.pupil; in.shell = LOOKS[pet.look].white; in.light = LOOKS[pet.look].pupil;
    in.chat = chat; in.talking = talking; in.steer = forced; in.x = fgx; in.y = fgy;
    candleEyes.draw((uint16_t *)g.getBuffer(), millis(), in); s = candleEyes.scale(); }
  void draw() {
    if (pet.style == 1) { drawCandle(); return; }
    uint32_t t = millis(); fb = (uint16_t *)g.getBuffer(); g.fillScreen(0); weatherFx(t); night += ((mood == ASLEEP ? 1.f : 0.f) - night) * .06f;
    s += ((chat ? .42f : 1) - s) * .22f;  // (frame-based; fine for a short slide)
    // eyes wander, blink, and look at the bubbles while chatting
    if (t > gazeAt) { gx = random(-100, 101) / 110.0f; gy = random(-100, 101) / 160.0f; gazeAt = t + random(900, 3200); }
    if (chat) { gx = .7f; gy = 0; }
    if (forced) { gx = fgx; gy = fgy; }
    if (t > nextBlink) { blinkAt = t; nextBlink = t + random(2200, 5500); }
    Eye l, r; target(l, r, t);
    if (mood != ASLEEP && t - blinkAt < 150) { float k = 1 - fabsf((t - blinkAt) / 75.0f - 1); l.lidT = max(l.lidT, k); r.lidT = max(r.lidT, k); }
    // place the face
    float fx = chat ? 62 : 160 + 9 * sinf(t / 2300.0f), fy = chat ? 112 : 116 + 5 * sinf(t / 1700.0f), sc = s;
    if (mood == HAPPY) fy -= fabsf(sinf(t / 160.0f)) * 10 * sc;
    if (mood == ANGRY && (t / 60) % 2) fx += 3;
    if (mood == SCARED) { fx += random(-2, 3); fy += random(-2, 3); }
    for (Eye *e : {&l, &r}) { e->cx = fx + (e == &l ? -74 : 74) * sc; e->cy = fy + e->cy * sc; e->rx *= sc; e->ry *= sc; }
    if (!started) { L = l; R = r; started = true; }
    static uint32_t last = t; float dt = min<uint32_t>(100, t - last) / 40.0f; last = t;            // same speed at any frame rate
    float k = 1 - powf(1 - (mood == SCARED ? .5f : .28f), dt); L = lerpE(L, l, k); R = lerpE(R, r, k);
    if (mood == ASLEEP) for (Eye *e : {&L, &R}) {                                          // closed: soft smiling lines
      float w = max(3.0f, e->rx * .12f); g.fillEllipseArc(e->cx, e->cy - e->ry * .15f, e->rx * .62f, e->rx * .62f - w, e->ry * .32f, e->ry * .32f - w, 25, 155, U(lerpC(C3(GLOW_PURPLE), C3(0), .2f))); }
    else { drawEye(L, true, mood == LOVE); drawEye(R, false, mood == LOVE); }
    extras(t, fx, fy, sc); }

  void heart(int x, int y, int d, uint32_t c) { int q = d / 4; g.fillSmoothCircle(x - q, y - q / 2, q + 1, c); g.fillSmoothCircle(x + q, y - q / 2, q + 1, c); g.fillTriangle(x - d / 2 + 1, y, x + d / 2 - 1, y, x, y + d / 2, c); }
  void drop(int x, int y, int r, uint32_t c) { g.fillSmoothCircle(x, y, r, c); g.fillTriangle(x - r + 1, y - 1, x + r - 1, y - 1, x, y - r * 2, c); }
  void extras(uint32_t t, float fx, float fy, float sc) {
    const int top = fy - 92 * sc, u = max(2, (int)(6 * sc));
    if (mood == LOVE) for (int i = 0; i < 3; i++) { float q = fmodf(t / 1900.0f + i / 3.0f, 1); heart(fx + (i - 1) * 70 * sc + sinf(q * 9) * 6 * sc, fy + 60 * sc - q * 150 * sc, (int)(18 * sc) + 4, U(lerpC(C3(0xFF4F9A), C3(0), q * q))); }
    if (mood == SAD) { float q = fmodf(t / 1400.0f, 1); drop(fx - 95 * sc, fy + 20 * sc + q * 60 * sc, max(3, (int)(7 * sc)), U(lerpC(C3(0x6FB8FF), C3(0), q * q))); }
    if (mood == SCARED) drop(fx + 112 * sc, fy - 70 * sc + (int)((t / 50) % (uint32_t)(20 * sc + 1)), max(3, (int)(6 * sc)), 0x6FB8FFu);
    if (mood == ANGRY) { int x = fx + 100 * sc, y = top + 6; uint32_t c = GLOW_PURPLE; for (int i = -1; i <= 1; i += 2) { g.fillRect(x + i * u - u / 2, y - 2 * u, u, 4 * u, c); g.fillRect(x - 2 * u, y + i * u - u / 2, 4 * u, u, c); } }
    if (mood == CURIOUS) { g.setFont(&fonts::FreeSansBold18pt7b); g.setTextSize(sc * 1.2f + .3f); g.setTextColor(0xC9C2F2u); g.setCursor(fx + 96 * sc, max(4, top - (int)((t / 350) % 2) * u)); g.print("?"); g.setTextSize(1); }
    if (mood == THINKING) for (int i = 0; i < 3; i++) g.fillSmoothCircle(fx + 80 * sc + i * 16 * sc, max(8, top + 4), (t / 300) % 4 > (uint32_t)i ? 3 + 2 * sc : 2, 0xC9C2F2u);
    if (mood == ASLEEP) { g.setFont(&fonts::FreeSansBold12pt7b); for (int i = 0; i < 3; i++) { float q = fmodf(t / 2600.0f + i / 3.0f, 1); g.setTextSize((.6f + q * .9f) * (.5f + sc / 2)); g.setTextColor(U(lerpC(C3(0xC9C2F2), C3(0), q * q))); g.setCursor(fx + (70 + 50 * q) * sc, fy - (10 + 90 * q) * sc); g.print("z"); } g.setTextSize(1); }
    if (mood == LISTENING) for (int i = 0; i < 5; i++) { int bh = (4 + 16 * fabsf(sinf(t / 130.0f + i * .9f))) * sc + 2; g.fillSmoothRoundRect(fx - 30 * sc + i * 14 * sc - 3, min(232 - bh, (int)(fy + 104 * sc - bh / 2)), 6, bh, 3, LOOKS[pet.look].pupil); }
    if (mood == HAPPY) for (int i = 0; i < 4; i++) { float q = fmodf(t / 1500.0f + i / 4.0f, 1); int x = fx + (i - 1.5f) * 60 * sc, y = fy - 40 * sc - q * 70 * sc, r = (int)((1 - q) * 5 * sc) + 1; uint32_t c = U(lerpC(C3(0xFFF4C2), C3(0), q)); g.fillRect(x - r, y, 2 * r + 1, 1, c); g.fillRect(x, y - r, 1, 2 * r + 1, c); } }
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
