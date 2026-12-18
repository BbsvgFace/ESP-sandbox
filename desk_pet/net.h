// Wi-Fi: internet time and live weather from Open-Meteo (free, no account). Set up from the phone page:
//   @wifi <ssid><TAB><password>     @loc <latitude> <longitude>     @wifi forget
// Credentials and location stay on the board (NVS). Runs in its own task so a slow network never stalls the face.
#pragma once
#include <WiFi.h>
#include <HTTPClient.h>
#include "brain.h"

static Preferences netStore; static String wifiSsid, wifiPass; static float lat = NAN, lon = NAN;
static volatile int netEvent;          // 1 connected, 2 wrong password / not found, 3 first weather, read by the main loop
static volatile bool wxFresh;          // weather was just updated
static uint32_t wxAt; static SemaphoreHandle_t netMx;   // guards wifiSsid/wifiPass between the two tasks
static volatile bool netScanning;  // pauses joining so the radio is free to scan
static volatile int netReason;      // why the last attempt failed (Wi-Fi disconnect reason code)

static bool fetchWeather() {
  char url[260]; snprintf(url, sizeof url, "http://api.open-meteo.com/v1/forecast?latitude=%.3f&longitude=%.3f&current=temperature_2m,weather_code"
                          "&daily=temperature_2m_max,temperature_2m_min,weather_code&timezone=auto&forecast_days=1", lat, lon);
  HTTPClient http; http.setTimeout(8000); if (!http.begin(url)) return false;
  int code = http.GET(); String body = code == 200 ? http.getString() : ""; http.end(); if (code != 200) { Serial.printf("weather HTTP %d\n", code); return false; }
  auto num = [&](const char *section, const char *key) -> float { int s = body.indexOf(section); if (s < 0) return NAN; int k = body.indexOf(key, s); if (k < 0) return NAN;
    k += strlen(key); while (k < (int)body.length() && (body[k] == '[' || body[k] == ' ')) k++; return body.substring(k).toFloat(); };
  float t = num("\"current\":{", "\"temperature_2m\":"), w = num("\"current\":{", "\"weather_code\":");
  float hi = num("\"daily\":{", "\"temperature_2m_max\":"), lo = num("\"daily\":{", "\"temperature_2m_min\":"), dw = num("\"daily\":{", "\"weather_code\":");
  if (isnan(t) || isnan(w)) return false;
  pet.temp = t; pet.wcode = (int)w; pet.hi = isnan(hi) ? t : hi; pet.lo = isnan(lo) ? t : lo; pet.dcode = isnan(dw) ? pet.wcode : (int)dw; pet.wx = true;
  Serial.printf("weather %.1fC code %d, today %.0f..%.0f\n", t, pet.wcode, pet.lo, pet.hi); return true; }

static void netTask(void *) {
  bool timeSet = false; uint32_t tries = 0;
  for (;;) {
    if (!wifiSsid.length() || netScanning) { vTaskDelay(pdMS_TO_TICKS(500)); continue; }
    if (WiFi.status() != WL_CONNECTED) {
      xSemaphoreTake(netMx, portMAX_DELAY); String s = wifiSsid, p = wifiPass; xSemaphoreGive(netMx); if (!s.length()) continue;
      netReason = 0; WiFi.mode(WIFI_STA); WiFi.begin(s.c_str(), p.c_str()); uint32_t t0 = millis();   // keep the first failure reason; our own retries add others
      while (WiFi.status() != WL_CONNECTED && !netScanning && millis() - t0 < 15000) vTaskDelay(pdMS_TO_TICKS(250));
      if (WiFi.status() != WL_CONNECTED) { if (tries++ == 0) netEvent = 2; WiFi.disconnect(); vTaskDelay(pdMS_TO_TICKS(min<uint32_t>(300000, 20000 * tries))); continue; }
      tries = 0; netEvent = 1; Serial.printf("Wi-Fi connected, %s\n", WiFi.localIP().toString().c_str());
      configTime(0, 0, "pool.ntp.org", "time.google.com"); timeSet = false; }
    if (!timeSet && time(nullptr) > 1700000000) { timeSet = true; Serial.println("time from the internet"); }
    if (!isnan(lat) && (!pet.wx || millis() - wxAt > 20 * 60000)) { bool first = !pet.wx; if (fetchWeather()) { wxAt = millis(); wxFresh = true; if (first) netEvent = 3; } else wxAt = millis() - 15 * 60000; }  // retry in 5 min
    vTaskDelay(pdMS_TO_TICKS(2000)); } }

static void netBegin() {
  netMx = xSemaphoreCreateMutex(); netStore.begin("net"); wifiSsid = netStore.getString("ssid", ""); wifiPass = netStore.getString("pass", ""); lat = netStore.getFloat("lat", NAN); lon = netStore.getFloat("lon", NAN);
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t i) { if (!netReason) netReason = i.wifi_sta_disconnected.reason; Serial.printf("Wi-Fi disconnected, reason %d\n", netReason); }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.setAutoReconnect(true); xTaskCreatePinnedToCore(netTask, "net", 8192, NULL, 1, NULL, 0); }
static void netSetWifi(const String &ssid, const String &pass) { netStore.putString("ssid", ssid); netStore.putString("pass", pass); xSemaphoreTake(netMx, portMAX_DELAY); wifiPass = pass; wifiSsid = ssid; xSemaphoreGive(netMx); WiFi.disconnect(); }
static void netForget() { netStore.remove("ssid"); netStore.remove("pass"); xSemaphoreTake(netMx, portMAX_DELAY); wifiSsid = ""; wifiPass = ""; xSemaphoreGive(netMx); WiFi.disconnect(true); }
static void netSetLoc(float a, float b) { lat = a; lon = b; netStore.putFloat("lat", a); netStore.putFloat("lon", b); pet.wx = false; }
static bool netUp() { return WiFi.status() == WL_CONNECTED; }
static int netScan();
// What went wrong, in words, from the Wi-Fi disconnect reason
static String netWhy() {
  int r = netReason;
  if (r == 201) return "I can't find \"" + wifiSsid + "\". I only see 2.4 GHz networks, so it might be 5 GHz only, or the name is spelled differently.";
  if (r == 15 || r == 202 || r == 204 || r == 2 || r == 205) return "\"" + wifiSsid + "\" said no. I think the password is wrong.";
  return "I couldn't join \"" + wifiSsid + "\" (reason " + String(r) + "). Is the name and password right?"; }
// "@net": status, and the networks the board can see. Never prints the password.
static String netReport() {
  String s = "Wi-Fi: " + String(netUp() ? "connected to " + wifiSsid + ", " + WiFi.localIP().toString() : wifiSsid.length() ? "not connected to " + wifiSsid + " (last reason " + String(netReason) + ")" : "not set up");
  int n = netScan(); s += ". I can see " + String(max(n, 0)) + " networks"; for (int i = 0; i < n && i < 8; i++) s += (i ? ", " : ": ") + WiFi.SSID(i) + " (" + String(WiFi.RSSI(i)) + " dBm)";
  WiFi.scanDelete(); return s; }
// Scans for networks. Joining attempts pause meanwhile, because the radio can't scan while it is joining.
static int netScan() {
  netScanning = true; if (!netUp()) { WiFi.disconnect(); vTaskDelay(pdMS_TO_TICKS(300)); }
  int n = WiFi.scanNetworks(); if (n < 0) { vTaskDelay(pdMS_TO_TICKS(500)); n = WiFi.scanNetworks(); }
  netScanning = false; return max(n, 0); }
