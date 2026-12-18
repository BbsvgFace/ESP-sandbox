// Desk pet for an ESP32-S3 with an ILI9341 display and a joystick. Talk to it from your phone: docs/index.html
#include "brain.h"
#include "face.h"
#include "link.h"
#include "tft.h"
#include "games.h"
#include "net.h"
#include "esp_ota_ops.h"

#define JOY_X 47
#define JOY_Y 48
#define JOY_SW 45
#define BTN_BOOT 0

void render();
static uint32_t drawUs;
static void shot();
static String heard, said; static bool hearing; static uint32_t saidAt, thinkUntil, chatUntil, moodUntil, lastTouch; static Reply next_; static bool asleep, nightSleep;
static Act pendingGame = NOTHING; static uint32_t pendingAt;

static void say(const Reply &r) { said = r.text; saidAt = millis(); chatUntil = saidAt + 5000 + r.text.length() * 70; face.mood = r.mood; moodUntil = chatUntil; linkSay(r.text); }
static void wake() { asleep = false; nightSleep = false; lastTouch = millis(); tftBrightness(230); }
static void act(Act a) {
  if (a == GO_SLEEP) asleep = true; // closes its eyes once the bubble is gone
  if (a == OPEN_GAMES || a == PLAY_SNAKE || a == PLAY_SIMON) { pendingGame = a; pendingAt = millis() + 1600; }   // let the bubble show first
  if (a == RUN_DOOM) { const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, NULL);
    if (p && esp_ota_set_boot_partition(p) == ESP_OK) { for (uint32_t t = millis(); millis() - t < 2500;) render(); pet.save(); tftBrightness(0); esp_restart(); } say({"I can't find Doom. Flash it first!", SAD, NOTHING}); } }
static void respond(const Reply &r) { wake(); heard = ""; hearing = false; say(r); act(r.act); }

static void onLine(const char *s) {
  if (s[0] == '@') {
    long a = 0, b = 0; float la, lo;
    if (sscanf(s, "@time %ld %ld", &a, &b) == 2 && a > 1700000000 && labs(b) <= 14 * 60) { struct timeval tv = {a, 0}; settimeofday(&tv, NULL); if (pet.tzOffset != b * 60) { pet.tzOffset = b * 60; pet.save(); } }
    else if (!strncmp(s, "@listen ", 8)) { hearing = s[8] == '1'; if (hearing) { wake(); heard = ""; said = ""; thinkUntil = 0; face.mood = LISTENING; chatUntil = moodUntil = millis() + 15000; } else if (!thinkUntil && !said.length()) chatUntil = moodUntil = 0; }
    else if (!strncmp(s, "@hear ", 6)) { if (hearing) { heard = s + 6; chatUntil = moodUntil = millis() + 15000; } }
    else if (!strncmp(s, "@look ", 6)) { int i = findName(LOOKS, String(s + 6)); if (i >= 0) { pet.look = i; pet.save(); respond({String("New eyes: ") + LOOKS[i].name + "!", LOVE, NOTHING}); } }
    else if (!strncmp(s, "@pupil ", 7)) { int i = findName(PUPILS, String(s + 7)); if (i >= 0) { pet.pupil = i; pet.save(); respond({String(PUPILS[i].name) + " pupils! How do I look?", LOVE, NOTHING}); } }
    else if (!strncmp(s, "@style ", 7)) { int i = -1; for (int k = 0; k < 2; k++) if (!strcmp(s + 7, STYLES[k])) i = k; if (i >= 0) { pet.style = i; pet.save(); respond({i ? "Candle eyes on! Cosy." : "Back to my classic eyes!", i ? LOVE : HAPPY, NOTHING}); } }
    else if (!strcmp(s, "@scan")) { int n = netScan(); String r = "@nets"; for (int i = 0; i < n && r.length() < 220; i++) if (WiFi.SSID(i).length() && r.indexOf("\t" + WiFi.SSID(i) + "\t") < 0 && !(r + "\t").endsWith("\t" + WiFi.SSID(i) + "\t")) r += "\t" + WiFi.SSID(i); WiFi.scanDelete(); linkSay(r); }   // for the phone page network list
    else if (!strcmp(s, "@net")) { String r = netReport(); Serial.println(r); respond({r, CURIOUS, NOTHING}); }
    else if (!strcmp(s, "@wifi forget")) { netForget(); respond({"Okay, I forgot the Wi-Fi.", NORMAL, NOTHING}); }
    else if (!strncmp(s, "@wifi ", 6)) { const char *tab = strchr(s + 6, '\t'); if (tab && tab > s + 6) { netSetWifi(String(s + 6).substring(0, tab - s - 6), String(tab + 1)); respond({"Joining " + String(s + 6).substring(0, tab - s - 6) + "...", THINKING, NOTHING}); } }
    else if (sscanf(s, "@loc %f %f", &la, &lo) == 2 && fabsf(la) <= 90 && fabsf(lo) <= 180) { netSetLoc(la, lo); respond({netUp() ? "Got your location! Checking the sky..." : "Got your location! I'll check the weather once I'm on Wi-Fi.", CURIOUS, NOTHING}); }
    else if (!strncmp(s, "@key ", 5)) { lastKey(atoi(s + 5)); }                          // joystick over USB, for tests
    else if (!strcmp(s, "@shot")) shot();
    else if (!strcmp(s, "@selftest")) brainSelfTest();
    else if (!strncmp(s, "@mood ", 6)) { face.mood = (Mood)constrain(atoi(s + 6), 0, (int)THINKING); moodUntil = millis() + 9000; } // for screenshots
    return; }
  if (game) game = G_NONE, face.forced = false;    // talking ends a game
  Serial.printf("HEARD: %s\n", s); wake(); hearing = false; heard = s; said = ""; next_ = think(heard); face.mood = THINKING; thinkUntil = millis() + 700; chatUntil = moodUntil = millis() + 8000; }

// GPIO47/48 have no ADC: near a supply rail both pull directions read the same, in the middle they differ.
static int axis(int p) { pinMode(p, INPUT_PULLUP); delayMicroseconds(8); int u = digitalRead(p); pinMode(p, INPUT_PULLDOWN); delayMicroseconds(8); int d = digitalRead(p); return u == d ? (u ? 1 : -1) : 0; }
// One push: 1 press, 2 BOOT, 3 left, 4 right, 5 up, 6 down (the same numbers as games.h Key)
void lastKey(int v) {
  if (game) { lastTouch = millis(); gameKey((Key)v); return; }
  if (v == 1) respond(stroke()); if (v == 2) respond({"Rip and tear! Press RESET to get me back.", ANGRY, RUN_DOOM}); if (v == 3) respond(feed());
  if (v == 4) { wake(); game = G_MENU; menuSel = 0; } if (v == 5) respond(status());
  if (v == 6) { if (asleep) respond({"Huh? I'm awake!", SCARED, WAKE_UP}); else respond({"Nap time... zzz", SLEEPY, GO_SLEEP}); } }
static void buttons() { // acts once per push
  static int last = 0, cand = 0, same = 0; int x = axis(JOY_X), y = axis(JOY_Y), v = !digitalRead(JOY_SW) ? 1 : !digitalRead(BTN_BOOT) ? 2 : x < 0 ? 3 : x > 0 ? 4 : y < 0 ? 5 : y > 0 ? 6 : 0;
  if (v != cand) { cand = v; same = 0; } else if (same < 2 && ++same == 2 && v != last) { last = v; if (v) lastKey(v); } }

static void live() { // moods, needs, timers, games, Wi-Fi news, and the day/night routine
  uint32_t t = millis(); static uint32_t lastMin = 0, lastNag = 0, nextIdle = 8000, lastSave = 0;
  for (auto &x : pet.timers) if (x.on && (int32_t)(t - x.due) >= 0) { x.on = false; game = G_NONE; respond({x.what.length() ? "Ding ding! Time to " + x.what + "!" : "Ding ding ding! Time's up!", HAPPY, NOTHING}); chatUntil = moodUntil = t + 30000; }
  if (t - lastMin >= 60000) { lastMin = t; pet.live(1, asleep); } if (t - lastSave > 900000) { lastSave = t; pet.save(); }
  if (thinkUntil && t > thinkUntil) { thinkUntil = 0; say(next_); act(next_.act); }
  if (pendingGame && (int32_t)(t - pendingAt) >= 0) { openGame(pendingGame); pendingGame = NOTHING; chatUntil = moodUntil = 0; heard = said = ""; }
  if (game) { lastTouch = t; gameTick(); return; }
  if (int e = netEvent) { netEvent = 0;
    if (e == 1) respond({"I'm on the Wi-Fi! Now I know the real time.", HAPPY, NOTHING});
    if (e == 2) respond({netWhy(), SAD, NOTHING});
    if (e == 3 && !asleep) respond(weather()); }
  if (t < chatUntil || t < moodUntil) return;
  heard = said = ""; hearing = false;
  // night: from 22:00 to 7:00 it goes to sleep after a minute alone, and greets you when morning comes
  bool night = false; if (pet.clockSet()) { int h = pet.now().tm_hour; night = h >= 22 || h < 7; }
  if (asleep && nightSleep && !night) { wake(); Reply r = weather(); respond({"Good morning" + (pet.owner.length() ? ", " + pet.owner : String("")) + "! " + (pet.wx ? r.text : String("Did you sleep well?")), HAPPY, NOTHING}); return; }
  if (!asleep && night && t - lastTouch > 60000) { say({"It's late... good night!", SLEEPY, NOTHING}); asleep = nightSleep = true; return; }
  if (!asleep && (t - lastTouch > 300000 || pet.energy < 3)) asleep = true; if (asleep && !night && pet.energy > 99 && t - lastTouch > 3600000) { asleep = false; lastTouch = t; }
  if (asleep) { if (face.mood != ASLEEP) { face.mood = ASLEEP; tftBrightness(night ? 15 : 40); } return; }
  if (t - lastTouch > 240000) { face.mood = SLEEPY; return; }
  if ((pet.food < 20 || pet.fun < 20) && t - lastNag > 600000) { lastNag = t; uint32_t keep = lastTouch; say({pet.food < 20 ? "My tummy is rumbling..." : "I'm bored. Play a game with me?", SAD, NOTHING}); lastTouch = keep; return; }
  if (t > nextIdle || face.mood == ASLEEP || (face.mood != NORMAL && face.mood != CURIOUS && face.mood != HAPPY && face.mood != SCARED)) {
    int r = random(10); face.mood = r < 5 ? NORMAL : r < 9 ? CURIOUS : HAPPY;
    if (pet.wx && pet.wcode >= 95 && r == 0) face.mood = SCARED;                       // thunder!
    nextIdle = t + (face.mood == HAPPY || face.mood == SCARED ? 1500 : random(5000, 11000)); } }

void render() {
  uint32_t t = millis();
  if (game) { gameDraw(); tftPushAsync((const uint8_t *)g.getBuffer()); return; }
  int shown = said.length() ? (t - saidAt) / 32 : 0; face.chat = t < chatUntil && (heard.length() || said.length() || hearing || thinkUntil); face.talking = said.length() && shown < (int)said.length();
  uint32_t d0 = micros(); face.draw(); drawUs = micros() - d0;
  if (face.chat && face.s < .6f) { int y = 10;
    if (heard.length() || hearing) { String h = heard.length() ? heard : String("..."); y += bubble(h, 999, y, 3, true) + 14; } else y = 70;
    if (said.length()) bubble(said, shown, y, (236 - y - 14) / 22, false); else if (thinkUntil) { static const char *const d[] = {".", ". .", ". . ."}; bubble(d[t / 200 % 3], 9, y, 1, false); } }
  else if (!face.chat) { g.setFont(&fonts::FreeSans9pt7b); g.setTextColor(0x4C4668u);
    if (pet.clockSet()) { char b[8]; struct tm n = pet.now(); strftime(b, sizeof b, "%H:%M", &n); g.setCursor(8, 222); g.print(b); }
    if (pet.wx) { char b[12]; snprintf(b, sizeof b, "%d\xB0", (int)lroundf(pet.temp)); g.setCursor(64, 222); g.print(b); }
    g.fillCircle(308, 228, 4, linked ? 0x5470F0u : 0x2A2838u);                               // blue dot = phone connected
    if (netUp()) for (int i = 0; i < 3; i++) g.fillRect(286 + i * 5, 231 - i * 3, 3, 3 + i * 3, 0x4C4668u); }  // bars = on Wi-Fi
  tftPushAsync((const uint8_t *)g.getBuffer()); }

static void shot() { static const char H[] = "0123456789abcdef"; static char b[1281]; uint16_t *p = (uint16_t *)g.getBuffer(); Serial.setTxTimeoutMs(1000); Serial.println("FRAME"); for (int y = 0; y < 240; y++) { for (int x = 0; x < 320; x++) { uint16_t v = __builtin_bswap16(p[y * 320 + x]); for (int k = 0; k < 4; k++) b[x * 4 + k] = H[(v >> (12 - 4 * k)) & 15]; } b[1280] = 0; Serial.println(b); } Serial.println("ENDFRAME"); Serial.setTxTimeoutMs(20); }

void setup() {
  Serial.begin(115200); Serial.setTxTimeoutMs(20); pinMode(JOY_SW, INPUT_PULLUP); pinMode(BTN_BOOT, INPUT_PULLUP);
  tftBegin(); g.setPsram(true); g.setColorDepth(16);   /* PSRAM: internal RAM is needed for Wi-Fi and Bluetooth */ if (!g.createSprite(320, 240)) { Serial.println("no memory for screen"); while (1) delay(1000); }
  pet.load(); linkBegin("DeskPet"); netBegin(); wake(); say({pet.owner.length() ? "Hi " + pet.owner + "! " + pet.name + " is awake!" : "Hi! I'm " + pet.name + ". Connect your phone and talk to me!", HAPPY, NOTHING}); Serial.println("PET READY"); }

void loop() {
  static uint32_t stat, n; Line l; while (linkPoll(l)) onLine(l.s); buttons(); live(); render(); n++;
  if (millis() - stat > 10000) { Serial.printf("STAT fps=%.1f draw=%ums wait=%ums linked=%d wifi=%d game=%d mood=%d heap=%u min=%u\n", n * 1000.0 / (millis() - stat), (unsigned)(drawUs / 1000), (unsigned)(pushWaitUs / 1000), linked, netUp(), game, face.mood, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap()); stat = millis(); n = 0; } delay(1); }
