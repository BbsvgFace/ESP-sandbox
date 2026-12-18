// Sends finished frames to the ILI9341. Same start-up as doom_s3, which is proven on this display;
// LovyanGFX only draws into a memory sprite. Wiring: see README.
#pragma once
#include <SPI.h>
#define TFT_CS 15
#define TFT_DC 2
#define TFT_SCK 14
#define TFT_MOSI 13
#define TFT_MISO 12
#define TFT_BL 21
#define TFT_HZ 80000000   // tested error-free at 80 MHz on this wiring; tftPush re-wakes the panel if it ever glitches

static void tftCmd(uint8_t c, const uint8_t *d = nullptr, int n = 0) { digitalWrite(TFT_DC, 0); digitalWrite(TFT_CS, 0); SPI.write(c); digitalWrite(TFT_DC, 1); if (n) SPI.writeBytes(d, n); digitalWrite(TFT_CS, 1); }
#define TC(c, ...) do { const uint8_t a[] = {__VA_ARGS__}; tftCmd(c, a, sizeof a); } while (0)
// 0x9C = awake and showing. Read slowly.
static uint8_t tftPower() { SPI.setFrequency(2000000); digitalWrite(TFT_DC, 0); digitalWrite(TFT_CS, 0); SPI.write(0x0A); digitalWrite(TFT_DC, 1); uint8_t v = SPI.transfer(0); digitalWrite(TFT_CS, 1); SPI.setFrequency(TFT_HZ); return v; }
static bool tftInit() {
  for (int tries = 0; tries < 4; tries++) {
    SPI.setFrequency(4000000);
    tftCmd(0x01); delay(150); tftCmd(0x11); delay(150);
    TC(0xCF, 0x00, 0xC1, 0x30); TC(0xED, 0x64, 0x03, 0x12, 0x81); TC(0xE8, 0x85, 0x00, 0x78); TC(0xCB, 0x39, 0x2C, 0x00, 0x34, 0x02); TC(0xF7, 0x20); TC(0xEA, 0x00, 0x00);
    TC(0xC0, 0x23); TC(0xC1, 0x10); TC(0xC5, 0x3E, 0x28); TC(0xC7, 0x86); TC(0xB1, 0x00, 0x18); TC(0xB6, 0x08, 0x82, 0x27); TC(0xF2, 0x00); TC(0x26, 0x01);
    TC(0xE0, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00); TC(0xE1, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F);
    TC(0x3A, 0x55); TC(0x36, 0x28); tftCmd(0x20); tftCmd(0x13); tftCmd(0x29); delay(50);   // 0x28: landscape, same way up as Doom
    TC(0x2A, 0, 0, 1, 0x3F); TC(0x2B, 0, 0, 0, 0xEF);
    uint8_t p = tftPower(); Serial.printf("TFT init power=%02X (want 9C)\n", p); if (p == 0x9C) return true; }
  return false; }
static void tftBrightness(uint8_t v) { ledcWrite(TFT_BL, v); }
static void tftBegin() {
  pinMode(TFT_CS, OUTPUT); digitalWrite(TFT_CS, 1); pinMode(TFT_DC, OUTPUT); ledcAttach(TFT_BL, 20000, 8); tftBrightness(230);
  SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI, -1); tftInit(); }
// buf: 320x240 RGB565, high byte first (how LovyanGFX sprites store it)
static void tftPush(const uint8_t *buf) {
  static uint32_t frames; digitalWrite(TFT_DC, 0); digitalWrite(TFT_CS, 0); SPI.write(0x2C); digitalWrite(TFT_DC, 1); SPI.writeBytes(buf, 320 * 240 * 2); digitalWrite(TFT_CS, 1);
  if (++frames % 64 == 0) { uint8_t p = tftPower(); if (p != 0x9C) { Serial.printf("TFT lost: power=%02X\n", p); tftInit(); } } } // a loose jumper can reset the panel

// Sends frames from the other CPU core, so drawing the next frame overlaps with sending this one.
static uint8_t *front_; static SemaphoreHandle_t ready_, free_;
static void tftTask(void *) { for (;;) { xSemaphoreTake(ready_, portMAX_DELAY); tftPush(front_); xSemaphoreGive(free_); } }
static uint32_t pushWaitUs;
static void tftPushAsync(const uint8_t *buf) {
  if (!front_) { front_ = (uint8_t *)ps_malloc(320 * 240 * 2); ready_ = xSemaphoreCreateBinary(); free_ = xSemaphoreCreateBinary(); xSemaphoreGive(free_); xTaskCreatePinnedToCore(tftTask, "tft", 4096, NULL, 2, NULL, 0); }
  uint32_t w0 = micros(); xSemaphoreTake(free_, portMAX_DELAY); pushWaitUs = micros() - w0; memcpy(front_, buf, 320 * 240 * 2); xSemaphoreGive(ready_); }
