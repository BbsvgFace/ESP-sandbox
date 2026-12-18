// The pet's face and chat bubbles on a 320x240 ILI9341.
// Look and moods are inspired by SukunDev/ESP32-Pet-Robot and FluxGarage RoboEyes; the drawing code here is new.
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "brain.h"

class Screen : public lgfx::LGFX_Device { lgfx::Panel_ILI9341 p; lgfx::Bus_SPI b; lgfx::Light_PWM l;
public: Screen() {
    { auto c = b.config(); c.spi_host = SPI2_HOST; c.spi_mode = 0; c.freq_write = 40000000; c.freq_read = 2000000; c.dma_channel = SPI_DMA_CH_AUTO; c.pin_sclk = 14; c.pin_mosi = 13; c.pin_miso = 12; c.pin_dc = 2; b.config(c); p.setBus(&b); }
    { auto c = p.config(); c.pin_cs = 15; c.pin_rst = -1; c.pin_busy = -1; c.bus_shared = false; c.readable = true; p.config(c); }
    { auto c = l.config(); c.pin_bl = 21; c.freq = 20000; c.pwm_channel = 1; l.config(c); p.setLight(&l); }
    setPanel(&p); } };
static Screen lcd; static LGFX_Sprite g(&lcd);

static const uint32_t BG = 0x05070D;
static uint32_t shade(uint32_t c, float k) { return lgfx::color888(((c >> 16) & 255) * k, ((c >> 8) & 255) * k, (c & 255) * k); }

struct Pose { float w, h, tired, angry, happy; uint32_t col; };
static const Pose POSES[] = { // in Mood order
  {84, 96, 0, 0, 0, 0x35DFFF}, {88, 90, 0, 0, .48, 0x4DFFB8}, {84, 96, 0, 0, 0, 0x35DFFF}, {84, 58, .5, 0, 0, 0x7A8CFF}, {84, 8, 0, 0, 0, 0x4A55B0}, {86, 82, 0, .5, 0, 0xFF5A3C},
  {70, 100, .3, 0, 0, 0xFFE27A}, {92, 92, 0, 0, 0, 0xFF6FA5}, {80, 80, .55, 0, 0, 0x5B9BFF}, {94, 104, 0, 0, 0, 0x35DFFF}, {80, 72, 0, 0, 0, 0xB79BFF}};

static struct Face {
  Mood mood = NORMAL; bool chat = false, talking = false;
  Pose now = POSES[0]; float cx = 160, cy = 112, s = 1, gx = 0, gy = 0, tx = 0, ty = 0; uint32_t nextGaze = 0, nextBlink = 2000, blinkAt = 0; float r = 0x35, gr = 0xDF, bl = 0xFF;
  void heart(int x, int y, int d, uint32_t c) { int q = d / 4; g.fillSmoothCircle(x - q, y - q / 2, q + 1, c); g.fillSmoothCircle(x + q, y - q / 2, q + 1, c); g.fillTriangle(x - d / 2 + 1, y, x + d / 2 - 1, y, x, y + d / 2, c); g.fillRect(x - q, y - q / 2, q * 2, q, c); }
  void eye(float x, float y, float w, float h, bool left, uint32_t c) {
    if (mood == LOVE) { heart(x, y, w * (1 + .08f * sinf(millis() / 120.0f)), c); return; }
    h = max(h, 3.0f); int X = x - w / 2, Y = y - h / 2, W = w, H = h, R = min(w, h) * .28f, m = 5 * s + 1;
    g.fillSmoothRoundRect(X - m, Y - m, W + 2 * m, H + 2 * m, R + m, shade(c, .22f)); g.fillSmoothRoundRect(X, Y, W, H, R, c);
    int t = now.tired * H, a = now.angry * H, hp = now.happy * H;
    if (t > 1) { if (left) g.fillTriangle(X - m, Y - m - 1, X + W + m, Y - m - 1, X - m, Y + t, BG); else g.fillTriangle(X - m, Y - m - 1, X + W + m, Y - m - 1, X + W + m, Y + t, BG); }
    if (a > 1) { if (left) g.fillTriangle(X - m, Y - m - 1, X + W + m, Y - m - 1, X + W + m, Y + a, BG); else g.fillTriangle(X - m, Y - m - 1, X + W + m, Y - m - 1, X - m, Y + a, BG); }
    if (hp > 1) g.fillSmoothRoundRect(X - m - 1, Y + H - hp, W + 2 * m + 2, H, R, BG); }
  void draw() {
    uint32_t t = millis(); const Pose &p = POSES[mood]; const float k = .28f;
    now.w += (p.w - now.w) * k; now.h += (p.h - now.h) * k; now.tired += (p.tired - now.tired) * k; now.angry += (p.angry - now.angry) * k; now.happy += (p.happy - now.happy) * k;
    r += (((p.col >> 16) & 255) - r) * k; gr += (((p.col >> 8) & 255) - gr) * k; bl += ((p.col & 255) - bl) * k; uint32_t c = lgfx::color888(r, gr, bl);
    cx += ((chat ? 52 : 160) - cx) * .2f; cy += ((chat ? 120 : 112) - cy) * .2f; s += ((chat ? .42f : 1) - s) * .2f;
    if (mood == THINKING) { tx = .2; ty = -.9; } else if (mood == ASLEEP || mood == SLEEPY) { tx = 0; ty = .6; } else if (chat) { tx = .15; ty = 0; }
    else if (t > nextGaze) { bool far = mood == CURIOUS; tx = random(-100, 101) / (far ? 100.0f : 220.0f); ty = random(-100, 101) / (far ? 130.0f : 260.0f); nextGaze = t + random(1200, far ? 2500 : 4500); }
    gx += (tx - gx) * .3f; gy += (ty - gy) * .3f;
    if (t > nextBlink) { blinkAt = t; nextBlink = t + random(2200, 5500); } float lid = 1; if (mood != ASLEEP && mood != LOVE && t - blinkAt < 190) lid = max(.05f, fabsf(1 - (t - blinkAt) / 95.0f));
    float x = cx + gx * 44 * s, y = cy + gy * 26 * s; if (mood == HAPPY) y += 5 * s * sinf(t / 70.0f) * (talking ? 1 : .5f); if (mood == ANGRY) x += (t / 50 & 1) ? 2 : -2; if (mood == SCARED) { x += random(-3, 4) * s; y += random(-2, 3) * s; } if (mood == ASLEEP || mood == SLEEPY) y += 3 * s * sinf(t / 900.0f);
    float w = now.w * s, h = now.h * s * lid, d = (now.w + 34) / 2 * s, big = mood == CURIOUS ? gx * .16f : 0;
    eye(x - d, y, w, h * (1 - min(big, 0.0f)), true, c); eye(x + d, y, w, h * (1 + max(big, 0.0f)), false, c);
    if (talking && mood != ASLEEP) { int mh = (4 + 8 * fabsf(sinf(t / 75.0f))) * (.5f + s / 2), mw = 40 * s + 6; g.fillSmoothRoundRect(x - mw / 2, cy + 72 * s - mh / 2, mw, mh, mh / 2, shade(c, .8f)); }
    if (mood == SCARED) for (int i = 0; i < 3; i++) { int yy = (t / 12 + i * 37) % 60; g.fillSmoothCircle(cx + (i - 1) * 88 * s, cy - 78 * s + yy * s, 4 * s + 1, 0x7CC8FFu); }
    if (mood == ASLEEP) { g.setFont(&fonts::FreeSansBold18pt7b); for (int i = 0; i < 3; i++) { float q = fmodf(t / 2600.0f + i / 3.0f, 1); g.setTextSize((.4f + q * .7f) * (.5f + s / 2)); g.setTextColor(shade(0x8C9BFF, sinf(q * 3.1416f))); g.setCursor(cx + (50 + 55 * q) * s, cy - (20 + 80 * q) * s); g.print("z"); } g.setTextSize(1); }
    if (mood == LISTENING) for (int i = 0; i < 5; i++) { int bh = (8 + 22 * fabsf(sinf(t / 130.0f + i * .9f))) * (.4f + s * .6f); g.fillSmoothRoundRect(cx - 26 * (.5f + s / 2) + i * 13 * (.5f + s / 2) - 3, cy + 82 * s + 8 - bh / 2, 6, bh, 3, c); }
  }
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
