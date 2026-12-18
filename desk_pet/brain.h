// What the pet says and feels. Runs entirely on the board: keyword matching, not AI.
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <time.h>

enum Mood { NORMAL, HAPPY, CURIOUS, SLEEPY, ASLEEP, ANGRY, SCARED, LOVE, SAD, LISTENING, THINKING };
enum Act { NOTHING, GO_SLEEP, WAKE_UP, RUN_DOOM };
struct Reply { String text; Mood mood; Act act; };

struct Timer_ { uint32_t due; String what; bool on; };
struct Pet {
  String name = "Pixel", owner;
  float food = 80, fun = 80, energy = 80;     // 0..100
  int32_t tzOffset = 0;                        // seconds east of UTC, sent by the phone
  Timer_ timers[4] = {};
  Preferences store;
  void load() { store.begin("pet"); name = store.getString("name", name); owner = store.getString("owner", ""); tzOffset = store.getInt("tz", 0);
    food = store.getFloat("food", food); fun = store.getFloat("fun", fun); energy = store.getFloat("energy", energy); }
  void save() { store.putString("name", name); store.putString("owner", owner); store.putInt("tz", tzOffset); store.putFloat("food", food); store.putFloat("fun", fun); store.putFloat("energy", energy); }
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
  if (has(t, "help|what can you do|commands")) return {"Ask me for a joke, the time, a timer or a reminder. Feed me, play with me, or say: play Doom!", HAPPY, NOTHING};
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
    {"I love doom", CURIOUS, ""}, {"you're so cute", LOVE, "love"}, {"I'm sad today", SAD, "here"}, {"tell me a joke", HAPPY, ""}, {"what is the capital of France?", THINKING, ""}, {"", CURIOUS, "catch"}, {"!!!", CURIOUS, "catch"}};
  String n = pet.name, o = pet.owner; float f = pet.food, u = pet.fun, e = pet.energy; Timer_ keep[4]; for (int i = 0; i < 4; i++) { keep[i] = pet.timers[i]; pet.timers[i].on = false; }
  int bad = 0; for (auto &x : c) { Reply r = think(x.in); if (r.mood != x.m || r.text.indexOf(x.contains) < 0) { bad++; Serial.printf("FAIL '%s' -> mood %d '%s'\n", x.in, r.mood, r.text.c_str()); } }
  for (int i = 0; i < 4; i++) pet.timers[i] = keep[i]; pet.name = n; pet.owner = o; pet.food = f; pet.fun = u; pet.energy = e; pet.save();
  Serial.printf("SELFTEST %s: %d of %d failed\n", bad ? "FAILED" : "PASSED", bad, (int)(sizeof c / sizeof *c)); }
