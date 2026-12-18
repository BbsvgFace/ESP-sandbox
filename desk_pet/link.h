// Bluetooth LE text link (Nordic UART Service), so the phone page and any "BLE UART" app can talk to the pet.
// Phone -> pet: one line of text = something said. Lines starting with @ are control messages:
//   @time <unix seconds> <minutes east of UTC>   @listen 1|0   @hear <words so far>
// Pet -> phone: the pet's replies as lines of text.
#pragma once
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>

static BLECharacteristic *tx_; static BLEServer *server_; static volatile bool linked, wasLinked; static QueueHandle_t lines_;
struct Line { char s[256]; };
static void pushLine(const char *s) { Line l; strlcpy(l.s, s, sizeof l.s); xQueueSend(lines_, &l, 0); }

struct LineReader { // plain apps may not send a newline, so a short pause also ends a line
  char b[256]; int n = 0; uint32_t last = 0;
  void feed(const uint8_t *d, size_t len) { for (size_t i = 0; i < len; i++) { uint8_t c = d[i];
      if (c == 0xE2 && i + 2 < len && d[i+1] == 0x80 && (d[i+2] == 0x99 || d[i+2] == 0x98)) { c = '\''; i += 2; } // curly apostrophe
      if (c == '\n' || c == '\r') flush(); else if (((c >= 32 && c < 127) || c == 9) && n < (int)sizeof b - 1) b[n++] = c; } last = millis(); }
  void flush() { if (n) { b[n] = 0; n = 0; pushLine(b); } }
  void tick() { if (n && millis() - last > 400) flush(); } };
static LineReader ble_, usb_; static portMUX_TYPE bleMux = portMUX_INITIALIZER_UNLOCKED; static uint8_t in_[1024]; static volatile int inN;

struct OnConn : BLEServerCallbacks { void onConnect(BLEServer *) override { linked = true; } void onDisconnect(BLEServer *) override { linked = false; } };
struct OnRx : BLECharacteristicCallbacks { void onWrite(BLECharacteristic *c) override { String v = c->getValue(); portENTER_CRITICAL(&bleMux); int k = min((int)v.length(), (int)sizeof in_ - inN); memcpy(in_ + inN, v.c_str(), k); inN += k; portEXIT_CRITICAL(&bleMux); } };

static void linkBegin(const char *name) {
  lines_ = xQueueCreate(8, sizeof(Line)); BLEDevice::init(name); BLEDevice::setMTU(247);
  server_ = BLEDevice::createServer(); server_->setCallbacks(new OnConn);
  BLEService *s = server_->createService("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");
  tx_ = s->createCharacteristic("6E400003-B5A3-F393-E0A9-E50E24DCCA9E", BLECharacteristic::PROPERTY_NOTIFY); tx_->addDescriptor(new BLE2902());
  s->createCharacteristic("6E400002-B5A3-F393-E0A9-E50E24DCCA9E", BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR)->setCallbacks(new OnRx);
  s->start(); BLEAdvertising *a = BLEDevice::getAdvertising(); a->addServiceUUID("6E400001-B5A3-F393-E0A9-E50E24DCCA9E"); a->setScanResponse(true); BLEDevice::startAdvertising(); }
static void linkSay(const String &s) { Serial.println("PET: " + s); if (!linked) return; String l = s + "\n"; for (unsigned i = 0; i < l.length(); i += 20) { String p = l.substring(i, i + 20); tx_->setValue((uint8_t *)p.c_str(), p.length()); tx_->notify(); delay(5); } } // 20 bytes fits every phone
static bool linkPoll(Line &l) { // true when a full line has arrived
  static uint8_t d[1024]; portENTER_CRITICAL(&bleMux); int n = inN; memcpy(d, in_, n); inN = 0; portEXIT_CRITICAL(&bleMux); if (n) ble_.feed(d, n); ble_.tick();
  while (Serial.available()) { uint8_t c = Serial.read(); usb_.feed(&c, 1); } usb_.tick();
  if (wasLinked && !linked) { delay(100); BLEDevice::startAdvertising(); ble_.n = 0; } wasLinked = linked;
  return xQueueReceive(lines_, &l, 0); }
