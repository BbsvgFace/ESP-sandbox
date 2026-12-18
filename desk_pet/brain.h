// What the pet says and feels. Runs entirely on the board: keyword matching, not AI.
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <time.h>

enum Mood { NORMAL, HAPPY, CURIOUS, SLEEPY, ASLEEP, ANGRY, SCARED, LOVE, SAD, LISTENING, THINKING };
enum Act { NOTHING, GO_SLEEP, WAKE_UP, RUN_DOOM, OPEN_GAMES, PLAY_SNAKE, PLAY_SIMON };
struct Reply { String text; Mood mood; Act act; };

// Eye colours and pupil shapes, chosen from the phone ("@look mint", "@pupil cat") or by voice.
struct LookDef { const char *name; uint32_t white, pupil; };
static const LookDef LOOKS[] = {{"classic", 0xF6F2FF, 0x5B74F2}, {"mint", 0x2EE08A, 0x3A1FB8}, {"berry", 0xE0156B, 0xD7F21E}, {"ember", 0xE6E2DE, 0xE5281E},
                                {"lilac", 0xC9A8FF, 0x3B1D6E}, {"sunny", 0xFFD23F, 0x7A3BFF}, {"ghost", 0xF6F2FF, 0x15151F}, {"ocean", 0x7FE7FF, 0x0B3D91},
                                // from the Candle variant (variants/candle); new ones go at the end so saved choices keep their meaning
                                {"candle", 0x96394A, 0xF8FBBA}, {"doorbell", 0xBCBCBC, 0xD21C08}, {"dragonfruit", 0xA5004F, 0xCDFF17}, {"junebug", 0x21F56F, 0x3108A7},
                                {"snowball", 0xFDFDFD, 0x5D73ED}, {"seaglass", 0xFAFAFA, 0x1E8661}};
static const char *const STYLES[] = {"classic", "candle"};   // face renderers: face.h's own eyes, or candle.h
struct PupilDef { const char *name; float w, h; };
static const PupilDef PUPILS[] = {{"round", .5f, .45f}, {"cat", .16f, .64f}, {"acorn", .34f, .6f}, {"dot", .2f, .17f}};
template <class T, size_t N> static int findName(const T (&a)[N], const String &n) { for (size_t i = 0; i < N; i++) if (n.equalsIgnoreCase(a[i].name)) return i; return -1; }

struct Timer_ { uint32_t due; String what; bool on; };
struct Pet {
  String name = "Pixel", owner;
  float food = 80, fun = 80, energy = 80;     // 0..100
  int32_t tzOffset = 0;                        // seconds east of UTC, sent by the phone
  uint8_t look = 0, pupil = 0, style = 1; int16_t bestSnake = 0, bestSimon = 0;
  // weather, filled in by net.h when there is Wi-Fi
  bool wx = false; float temp = 0, hi = 0, lo = 0; int wcode = 0, dcode = 0;
  Timer_ timers[4] = {};
  Preferences store;
  void load() { store.begin("pet"); name = store.getString("name", name); owner = store.getString("owner", ""); tzOffset = store.getInt("tz", 0);
    food = store.getFloat("food", food); fun = store.getFloat("fun", fun); energy = store.getFloat("energy", energy);
    look = store.getUChar("look", 0) % (sizeof LOOKS / sizeof *LOOKS); pupil = store.getUChar("pupil", 0) % (sizeof PUPILS / sizeof *PUPILS); bestSnake = store.getShort("bsnake", 0); bestSimon = store.getShort("bsimon", 0);
    if (!store.isKey("style")) { style = 1; look = 8; store.putUChar("style", style); store.putUChar("look", look); }   // first boot with Candle: start in it
    style = store.getUChar("style", 1) % 2; }
  void save() { store.putString("name", name); store.putString("owner", owner); store.putInt("tz", tzOffset); store.putFloat("food", food); store.putFloat("fun", fun); store.putFloat("energy", energy);
    store.putUChar("look", look); store.putUChar("pupil", pupil); store.putUChar("style", style); store.putShort("bsnake", bestSnake); store.putShort("bsimon", bestSimon); }
  void add(float &v, float d) { v = constrain(v + d, 0.0f, 100.0f); }
  void live(float minutes, bool asleep) { add(food, -0.35f * minutes); add(fun, (asleep ? -0.1f : -0.5f) * minutes); add(energy, (asleep ? 2.5f : -0.25f) * minutes); }
  bool clockSet() { return time(nullptr) > 1700000000; }
  struct tm now() { time_t t = time(nullptr) + tzOffset; struct tm r; gmtime_r(&t, &r); return r; }
} pet;

// ---- text helpers. Text is lower case, words separated by single spaces, with a space at each end.
static String words(const String &in) { String o = " "; for (char c : in) { c = tolower(c); if (isalnum(c)) o += c; else if (c == '\'') continue; else if (!o.endsWith(" ")) o += ' '; } if (!o.endsWith(" ")) o += ' '; return o; }
static bool has(const String &t, const char *list) { // "cat|good dog" -> whole-word match of any entry
  String l = list; int a = 0; while (a <= (int)l.length()) { int b = l.indexOf('|', a); if (b < 0) b = l.length(); if (t.indexOf(" " + l.substring(a, b) + " ") >= 0) return true; a = b + 1; } return false; }
static String after(const String &t, const char *key) { String k = String(" ") + key + " "; int i = t.indexOf(k); if (i < 0) return ""; String r = t.substring(i + k.length()); r.trim(); return r; }
static String cap(String s) { s.trim(); if (s.length()) s[0] = toupper(s[0]); return s; }
static String firstWords(const String &s, int n) { int i = -1; while (n--) { i = s.indexOf(' ', i + 1); if (i < 0) return s; } return s.substring(0, i); }
template <size_t N> static const char *pick(const char *const (&a)[N]) { static int last = -1; int i = random(N); if (i == last) i = (i + 1) % N; last = i; return a[i]; }

static int numberWord(const String &w) {
  if (w.length() && isdigit(w[0])) return constrain(w.toInt(), 0L, 100000L);
  static const struct { const char *w; int n; } t[] = {{"a",1},{"an",1},{"one",1},{"two",2},{"three",3},{"four",4},{"five",5},{"six",6},{"seven",7},{"eight",8},{"nine",9},{"ten",10},{"fifteen",15},{"twenty",20},{"thirty",30},{"forty",40},{"forty five",45},{"sixty",60}};
  for (auto &e : t) if (w == e.w) return e.n; return -1; }
static long secondsIn(const String &t) { // "... 10 minutes ..." -> 600, -1 if there is no duration
  if (has(t, "half an hour|half hour")) return 1800;
  String prev = ""; int a = 1; while (a < (int)t.length()) { int b = t.indexOf(' ', a); if (b < 0) break; String w = t.substring(a, b); int n = numberWord(prev);
    if (n > 0) { if (w.startsWith("sec")) return n; if (w.startsWith("min")) return n * 60L; if (w.startsWith("hour") || w.startsWith("hr")) return min(n, 240) * 3600L; } prev = w; a = b + 1; }
  return -1; }
static String spanText(long s) { char b[32]; if (s < 60) snprintf(b, sizeof b, "%ld second%s", s, s == 1 ? "" : "s"); else if (s < 3600) snprintf(b, sizeof b, "%ld minute%s", (s + 30) / 60, (s + 30) / 60 == 1 ? "" : "s"); else snprintf(b, sizeof b, "%.1f hours", s / 3600.0); return b; }

static Reply addTimer(const String &t, long s) {
  for (auto &x : pet.timers) if (!x.on) {
    String what = has(t, "remind|reminder") ? after(t, "to") : ""; // "to call mom in 5 minutes" -> "call mom"
    int cut = -1; for (int i = what.indexOf("in "); i >= 0; i = what.indexOf("in ", i + 1)) if ((i == 0 || what[i-1] == ' ') && numberWord(firstWords(what.substring(i + 3), 1)) > 0) cut = i;
    if (cut >= 0) what = what.substring(0, cut); what = " " + what + " "; what.replace(" my ", " your "); what.trim();
    x = {(uint32_t)(millis() + s * 1000UL), what, true};
    return {what.length() ? "Okay! I'll remind you to " + what + " in " + spanText(s) + "." : "Timer set for " + spanText(s) + ". I'm counting!", HAPPY, NOTHING}; }
  return {"My little brain can only hold four timers!", SCARED, NOTHING}; }

static Reply status() { char b[110]; snprintf(b, sizeof b, "Tummy %d%%, fun %d%%, energy %d%%. ", (int)pet.food, (int)pet.fun, (int)pet.energy);
  if (pet.food < 30) return {String(b) + "I could really eat!", SAD, NOTHING}; if (pet.energy < 25) return {String(b) + "So sleepy...", SLEEPY, NOTHING}; if (pet.fun < 30) return {String(b) + "Play with me?", SAD, NOTHING}; return {String(b) + "I feel great!", HAPPY, NOTHING}; }
static Reply feed() { if (pet.food > 95) return {"I'm stuffed! Not one more crumb.", NORMAL, NOTHING}; pet.add(pet.food, 25); static const char *const a[] = {"Nom nom nom! Thank you!", "Crunchy! My favourite.", "Yum! More electrons please."}; return {pick(a), HAPPY, NOTHING}; }
static Reply play() { if (pet.energy < 15) return {"Too tired to play... nap first?", SLEEPY, NOTHING}; pet.add(pet.fun, 25); pet.add(pet.energy, -6); static const char *const a[] = {"Wheee! Again, again!", "Catch me if you can! Oh wait, I have no legs.", "Best. Day. Ever!"}; return {pick(a), HAPPY, NOTHING}; }
static Reply stroke() { pet.add(pet.fun, 8); static const char *const a[] = {"Aww, that tickles!", "Hehe, more please!", "You're my favourite human."}; return {pick(a), LOVE, NOTHING}; }

// Open-Meteo / WMO weather codes in words
static const char *wxWords(int c) {
  if (c == 0) return "clear"; if (c <= 2) return "partly cloudy"; if (c == 3) return "cloudy"; if (c <= 48) return "foggy"; if (c <= 57) return "drizzly";
  if (c <= 67) return "rainy"; if (c <= 77) return "snowy"; if (c <= 82) return "showery"; if (c <= 86) return "snowy"; return "stormy"; }
static Reply weather() {
  if (!pet.wx) return {"I can't see outside yet! Give me Wi-Fi and your location on the phone page.", CURIOUS, NOTHING};
  char b[120]; snprintf(b, sizeof b, "It's %d degrees and %s. Today: %d to %d, %s.", (int)lroundf(pet.temp), wxWords(pet.wcode), (int)lroundf(pet.lo), (int)lroundf(pet.hi), wxWords(pet.dcode));
  Mood m = pet.wcode >= 95 ? SCARED : pet.wcode >= 51 && pet.wcode <= 67 ? SAD : pet.wcode >= 71 && pet.wcode <= 86 ? HAPPY : pet.wcode <= 2 ? HAPPY : NORMAL; return {b, m, NOTHING}; }

static Reply think(const String &raw) {
  const String t = words(raw); const String who = pet.owner.length() ? ", " + pet.owner : "";
  if (t.length() < 2) return {"Hm? I didn't catch that.", CURIOUS, NOTHING};
  // timers first: their text can contain any other keyword
  if (has(t, "timer|timers|remind|reminder|alarm")) {
    if (has(t, "cancel|stop|clear|delete")) { for (auto &x : pet.timers) x.on = false; return {"All timers cancelled.", NORMAL, NOTHING}; }
    long s = secondsIn(t); if (s > 0) return addTimer(t, s);
    for (auto &x : pet.timers) if (x.on && has(t, "how|left|much|long")) return {spanText((int32_t)(x.due - millis()) / 1000) + " to go!", NORMAL, NOTHING};
    return {"For how long? Try: set a timer for 5 minutes.", CURIOUS, NOTHING}; }
  if (has(t, "doom") && has(t, "play|open|start|launch|run")) return {"Rip and tear! Press RESET to get me back.", ANGRY, RUN_DOOM};
  // games
  if (has(t, "snake")) return {"Snake! Use the joystick. Go go go!", HAPPY, PLAY_SNAKE};
  if (has(t, "follow the eyes|follow my eyes|simon|copy me|memory game")) return {"Watch my eyes, then copy them with the joystick!", CURIOUS, PLAY_SIMON};
  if (has(t, "game|games|arcade")) return {"Game time! Pick one with the joystick.", HAPPY, OPEN_GAMES};
  // looks: "make your eyes mint", "cat eyes"
  if (has(t, "candle face|candle eyes|candle style|candle mode")) { pet.style = 1; pet.save(); return {"Candle eyes on! Cosy.", LOVE, NOTHING}; }
  if (has(t, "classic face|classic style|old face|old eyes")) { pet.style = 0; pet.save(); return {"Back to my classic eyes!", HAPPY, NOTHING}; }
  if (has(t, "eyes|eye|look|colour|color|pupils")) {
    for (auto &d : PUPILS) if (has(t, d.name)) { pet.pupil = &d - PUPILS; pet.save(); return {String("Ooh, ") + d.name + " pupils! How do I look?", LOVE, NOTHING}; }
    for (auto &d : LOOKS) if (has(t, d.name)) { pet.look = &d - LOOKS; pet.save(); return {String("New eyes: ") + d.name + "! Do you like them?", LOVE, NOTHING}; }
    if (has(t, "change|new|different|another|switch")) { pet.look = (pet.look + 1) % (sizeof LOOKS / sizeof *LOOKS); pet.save(); return {String("How about ") + LOOKS[pet.look].name + "?", CURIOUS, NOTHING}; } }
  if (has(t, "weather|temperature|forecast|outside|raining|rain|snowing|umbrella|sunny")) return weather();
  // names
  if (has(t, "your name is|call you|rename you")) { String n = cap(firstWords(after(t, has(t, "call you") ? "you" : has(t, "rename you") ? "you" : "is"), 1)); if (n == "To") n = cap(firstWords(after(t, "to"), 1)); if (n.length() && n.length() < 13) { pet.name = n; pet.save(); return {"I'm " + n + " now? I love it!", LOVE, NOTHING}; } }
  if (has(t, "my name is|call me")) { String n = cap(firstWords(after(t, has(t, "my name is") ? "my name is" : "call me"), 1)); if (n.length() && n.length() < 16) { pet.owner = n; pet.save(); return {"Nice to meet you, " + n + "!", HAPPY, NOTHING}; } }
  if (has(t, "my name|who am i")) return {pet.owner.length() ? "You're " + pet.owner + ", silly!" : "I don't know yet! Say: my name is...", HAPPY, NOTHING};
  if (has(t, "your name|who are you|what are you")) return {"I'm " + pet.name + ", your desk pet!", HAPPY, NOTHING};
  // clock
  if (has(t, "time|date|day is it|what day|clock")) { if (!pet.clockSet()) return {"No idea! Connect with the phone page and I'll learn the time.", CURIOUS, NOTHING}; struct tm n = pet.now(); char b[48]; strftime(b, sizeof b, has(t, "date|day") ? "It's %A, %d %B." : "It's %H:%M.", &n); return {b, NORMAL, NOTHING}; }
  // sleep
  if (has(t, "good night|goodnight|go to sleep|sleep|nap|bedtime")) return {"Good night" + who + "... zzz", SLEEPY, GO_SLEEP};
  if (has(t, "wake up|wake|good morning")) return {"Good morning" + who + "! I'm up!", HAPPY, WAKE_UP};
  // how the human feels
  if (has(t, "im sad|i am sad|im tired|i am tired|im stressed|i am stressed|bad day|im lonely|i feel bad|feeling down|im upset")) return {"Oh no" + who + ". I'm right here with you. Want a joke?", SAD, NOTHING};
  if (has(t, "im happy|i am happy|good day|great day|i did it|im excited|i won")) { pet.add(pet.fun, 5); return {"Yay! That makes my pixels glow!", HAPPY, NOTHING}; }
  // care
  if (has(t, "how are you|how do you feel|how you doing|are you hungry|are you tired|are you ok|are you okay|status|hows it going")) return status();
  if (has(t, "feed|food|eat|snack|cookie|dinner|lunch|breakfast|treat|hungry")) return feed();
  if (has(t, "joke|funny|laugh")) { static const char *const a[] = {"Why do programmers prefer dark mode? Light attracts bugs!", "I would tell you a UDP joke, but you might not get it.", "What's a robot's favourite snack? Computer chips!", "Why was the robot so tired? It had a hard drive.", "There are 10 kinds of people: those who know binary and those who don't.", "Why did the LED go to school? To get a little brighter!", "I used to be a resistor, but I gave up the fight."}; return {pick(a), HAPPY, NOTHING}; }
  if (has(t, "flip a coin|coin|heads or tails")) return {random(2) ? "Flip... it's heads!" : "Flip... it's tails!", CURIOUS, NOTHING};
  if (has(t, "dice|roll")) return {"Rolling... " + String(random(1, 7)) + "!", CURIOUS, NOTHING};
  if (has(t, "play|game|dance|fun")) return play();
  // affection and manners
  if (has(t, "boo|ghost|spider|monster|scary|surprise")) return {"AAAH! Don't scare me like that!", SCARED, NOTHING};
  if (has(t, "stupid|dumb|ugly|hate you|shut up|idiot|bad robot|bad pet")) { pet.add(pet.fun, -8); return {"Hey! That hurts my circuits.", ANGRY, NOTHING}; }
  if (has(t, "sorry|apologise|apologize")) return {"It's okay. Friends?", HAPPY, NOTHING};
  if (has(t, "love you|cute|adorable|good boy|good girl|good pet|good robot|best pet|like you|hug|beautiful")) { pet.add(pet.fun, 10); return {"I love you too" + who + "!", LOVE, NOTHING}; }
  if (has(t, "thanks|thank you")) return {"Any time" + who + "!", HAPPY, NOTHING};
  if (has(t, "hello|hi|hey|yo|hiya|good afternoon|good evening")) return {"Hi" + who + "! What are we doing today?", HAPPY, NOTHING};
  if (has(t, "bye|goodbye|see you|later")) return {"Bye" + who + "! I'll guard the desk.", SAD, NOTHING};
  if (has(t, "help|what can you do|commands")) return {"Ask for a joke, the time, the weather, a timer. Say: play snake, change your eyes to mint, or play Doom!", HAPPY, NOTHING};
  if (has(t, "yes|yeah|yep|sure|ok|okay")) return {"Great! Tell me more.", HAPPY, NOTHING};
  if (has(t, "no|nope|nah")) return {"Fair enough.", NORMAL, NOTHING};
  if (raw.indexOf('?') >= 0 || has(t, "what|why|how|who|where|when|can|is|are|do|does")) { static const char *const a[] = {"Ooh, tricky. That's too big for my tiny brain!", "I wish I knew! I'm a very small computer.", "Hmm, no idea. Ask me for a joke instead?"}; return {pick(a), THINKING, NOTHING}; }
  static const char *const a[] = {"Ooh, tell me more!", "Really? Go on...", "I'm just a little pet, but I'm listening!", "Interesting! And then?"}; return {pick(a), CURIOUS, NOTHING};
}

// Send "@selftest" over USB serial. Restores the pet afterwards.
static void brainSelfTest() {
  const struct { const char *in; Mood m; const char *contains; } c[] = {
    {"Hello there!", HAPPY, "Hi"}, {"Set a timer for 5 minutes", HAPPY, "5 minutes"}, {"remind me in ten minutes to call my mom", HAPPY, "call your mom in 10 minutes"},
    {"remind me to feed the cat in 2 hours", HAPPY, "feed the cat in 2.0 hours"}, {"how long is left on the timer", NORMAL, "to go"}, {"cancel timers", NORMAL, "cancelled"}, {"set a timer", CURIOUS, "how long"},
    {"My name is sam", HAPPY, "Sam"}, {"what's my name?", HAPPY, "Sam"}, {"I'll call you Bolt", LOVE, "Bolt"}, {"what is your name", HAPPY, "Bolt"}, {"good night", SLEEPY, "night"}, {"play doom", ANGRY, "RESET"},
    {"I love doom", CURIOUS, ""}, {"let's play snake", HAPPY, "Snake"}, {"play a game", HAPPY, "Game"}, {"follow the eyes", CURIOUS, "Watch"},
    {"make your eyes mint", LOVE, "mint"}, {"give me cat eyes", LOVE, "cat"}, {"change your eye colour to classic", LOVE, "classic"}, {"what's the weather like", CURIOUS, "Wi-Fi"}, {"switch to the classic face", HAPPY, "classic"}, {"candle eyes please", LOVE, "Candle"}, {"make your eyes junebug", LOVE, "junebug"}, {"you're so cute", LOVE, "love"}, {"I'm sad today", SAD, "here"}, {"tell me a joke", HAPPY, ""}, {"what is the capital of France?", THINKING, ""}, {"", CURIOUS, "catch"}, {"!!!", CURIOUS, "catch"}};
  String n = pet.name, o = pet.owner; float f = pet.food, u = pet.fun, e = pet.energy; uint8_t lk = pet.look, pp = pet.pupil, st = pet.style; bool wx = pet.wx; pet.wx = false;
  Timer_ keep[4]; for (int i = 0; i < 4; i++) { keep[i] = pet.timers[i]; pet.timers[i].on = false; }
  int bad = 0; for (auto &x : c) { Reply r = think(x.in); if (r.mood != x.m || r.text.indexOf(x.contains) < 0) { bad++; Serial.printf("FAIL '%s' -> mood %d '%s'\n", x.in, r.mood, r.text.c_str()); } }
  for (int i = 0; i < 4; i++) pet.timers[i] = keep[i]; pet.name = n; pet.owner = o; pet.food = f; pet.fun = u; pet.energy = e; pet.look = lk; pet.pupil = pp; pet.style = st; pet.wx = wx; pet.save();
  Serial.printf("SELFTEST %s: %d of %d failed\n", bad ? "FAILED" : "PASSED", bad, (int)(sizeof c / sizeof *c)); }
