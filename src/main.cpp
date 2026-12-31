// xtreme house IR Bridge - IR-Befehle lernen, speichern und senden mit einem Wemos D1 mini (ESP8266)
// Empfänger KY-022 an D2, Sendediode an D1. Weboberfläche und Update kommen aus xtreme-house-core.

#include <Arduino.h>
#include <EEPROM.h>
#include <flash_hal.h>
#include <time.h>
#include <memory>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <host_name.h>
#include <Updater.h>
#include <ESPAsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <IRremoteESP8266.h>
#include <IRrecv.h>
#include <IRsend.h>
#include <IRutils.h>
#include "logic.h"
#include "wifi_join.h"
#include "ui.h"
#include <secure_io.h>
#include <web_auth.h>

// Startwerte für WLAN und MQTT nur im lokalen Build (env:local), nie in der verteilten Firmware
#ifdef USE_SECRETS
#include "secrets.h"
#else
#define WIFI1_SSID ""
#define WIFI1_PASS ""
#define WIFI2_SSID ""
#define WIFI2_PASS ""
#define MQTT_HOST ""
#define MQTT_USER ""
#define MQTT_PASS ""
#endif

#define FW_VERSION "0.2.0"
#define UPD_REPO "dr-apple/xtreme-house-ir-bridge"
#define FW_USER_AGENT "xhir-firmware"
#include <github_update.h>
#include <web_update.h>
#include <device_ip.h>
#include <device_button.h>
#include <power_reset.h>
#include <clock_keep.h>
#include <week_plan.h>
#include <wifi_rescue.h>
#include <wifi_scan.h>

static const char *MODEL = "IR Bridge";
static const char *EXPORT_FORMAT = "xhir-config";
static const char *AP_SSID = "XHIR-Setup";
static const uint32_t AP_AFTER_MS = 30000;  // ohne WLAN nach 30 s Setup-Netz öffnen

static const uint8_t PIN_SEND = 5;    // D1
static const uint8_t PIN_RECV = 4;    // D2
static const uint8_t PIN_LED = 2;     // D4, LED auf dem D1 mini, aktiv Low

static String gBase;  // xhir_<id>

// ---------------------------------------------------------------- Einstellungen (EEPROM)
struct Settings {
  uint32_t magic;
  char gname[25];
  char groom[25];
  uint16_t lastId;           // zuletzt vergebene Kennung
  uint8_t gone[MAX_ID / 8 + 1];  // gelöschte Befehle, die noch aus Home Assistant entfernt werden müssen
  uint8_t lastGrp;           // zuletzt vergebene Gerätekennung
};
struct NetCfg {
  uint32_t magic;
  char ssid1[33], pass1[65], ssid2[33], pass2[65];
  char mqttHost[65];
  uint16_t mqttPort;
  char mqttUser[33], mqttPass[65];
};
static const uint32_t SET_MAGIC = 0x58484952;  // "XHIR"
static const uint32_t NET_MAGIC = 0x4E455431;  // "NET1"
static const int SET_OFF = 0, NET_OFF = 200, AUTH_OFF = 700, EEPROM_SIZE = 1024;
static_assert(sizeof(Settings) <= 200, "Einstellungen zu groß");
static_assert(sizeof(NetCfg) <= 500, "Netz-Einstellungen zu groß");
static const int PLAN_OFF = EEPROM_SIZE - sizeof(XhPlan);
static_assert(AUTH_OFF + sizeof(XhWebAuth) <= PLAN_OFF, "EEPROM zu klein");

static Settings cfg;
static NetCfg net;
static XhWebAuth auth;
static bool cfgDirty = false;
static XhPlan plan, planNew;
static bool planNewPending = false, dirtyPlan = false;
static XhPlanClock planClock;
static const char TZ_LOCAL[] = "CET-1CEST,M3.5.0,M10.5.0/3";

static void copyStr(char *dst, size_t n, const String &s) {
  memset(dst, 0, n);
  size_t len = min(s.length(), n - 1);
  while (len && ((uint8_t)s[len] & 0xC0) == 0x80) len--;  // Umlaute nicht zerschneiden
  memcpy(dst, s.c_str(), len);
}

static String cleanName(const String &in) {
  String o;
  for (size_t i = 0; i < in.length(); i++) {
    const char c = in[i];
    if (c == '"' || c == '\\' || (uint8_t)c < 32) continue;
    o += c;
  }
  o.trim();
  return o;
}

static void saveSettings() {
  EEPROM.put(SET_OFF, cfg);
  EEPROM.commit();
}
static void saveNet() {
  net.magic = NET_MAGIC;
  EEPROM.put(NET_OFF, net);
  EEPROM.commit();
}

static void loadAll() {
  EEPROM.get(SET_OFF, cfg);
  if (cfg.magic != SET_MAGIC) {
    memset(&cfg, 0, sizeof(cfg));
    cfg.magic = SET_MAGIC;
  }
  cfg.gname[24] = cfg.groom[24] = 0;
  if (cfg.lastId > MAX_ID) cfg.lastId = 0;
  if (cfg.lastGrp > MAX_GRP) cfg.lastGrp = 0;
  EEPROM.get(NET_OFF, net);
  if (net.magic != NET_MAGIC) {
    memset(&net, 0, sizeof(net));
    copyStr(net.ssid1, sizeof(net.ssid1), WIFI1_SSID);
    copyStr(net.pass1, sizeof(net.pass1), WIFI1_PASS);
    copyStr(net.ssid2, sizeof(net.ssid2), WIFI2_SSID);
    copyStr(net.pass2, sizeof(net.pass2), WIFI2_PASS);
    copyStr(net.mqttHost, sizeof(net.mqttHost), MQTT_HOST);
    copyStr(net.mqttUser, sizeof(net.mqttUser), MQTT_USER);
    copyStr(net.mqttPass, sizeof(net.mqttPass), MQTT_PASS);
    net.mqttPort = 1883;
#ifdef USE_SECRETS
    saveNet();  // gleich merken, damit danach die verteilte Firmware ohne Startwerte läuft
  } else if (!net.ssid1[0] && !net.ssid2[0]) {  // WLAN zurückgesetzt: nur das WLAN wieder eintragen
    copyStr(net.ssid1, sizeof(net.ssid1), WIFI1_SSID);
    copyStr(net.pass1, sizeof(net.pass1), WIFI1_PASS);
    copyStr(net.ssid2, sizeof(net.ssid2), WIFI2_SSID);
    copyStr(net.pass2, sizeof(net.pass2), WIFI2_PASS);
    saveNet();
#endif
  }
  if (!net.mqttPort) net.mqttPort = 1883;
  EEPROM.get(PLAN_OFF, plan);
  xhPlanCheck(plan, MAX_ID);
  EEPROM.get(AUTH_OFF, auth);
  if (auth.enabled != 1) auth.enabled = 0;  // frisches EEPROM ist 0xFF
}

// ---------------------------------------------------------------- Flash: Sektor 2 zählt die Starts (5x stromlos),
// ab Sektor 8 liegen die Befehle, dahinter die Zwischenablage für den Import. Ein Dateisystem gibt es nicht
static const uint32_t SECTOR = 4096;
static const uint32_t STORE_ADDR = FS_PHYS_ADDR + 8 * SECTOR;
static const uint32_t STAGE_ADDR = STORE_ADDR + Store::SECTORS * SECTOR;
static const uint32_t STAGE_SIZE = 110 * SECTOR;
static Store store;
static bool storeOk = false;

static bool setupStore() {
  // Bei einem Chip mit weniger als 4 MB läge der Bereich in der Firmware
  if (ESP.getFlashChipRealSize() < 4UL * 1024 * 1024 || FS_PHYS_SIZE < 248 * SECTOR) return false;
  store.read = [](uint32_t off, void *buf, size_t n) { return ESP.flashRead(STORE_ADDR + off, (uint8_t *)buf, n); };
  store.write = [](uint32_t off, const void *buf, size_t n) { return ESP.flashWrite(STORE_ADDR + off, (const uint8_t *)buf, n); };
  store.erase = [](uint16_t s) { return ESP.flashEraseSector(STORE_ADDR / SECTOR + s); };
  store.load();
  return true;
}

// ---------------------------------------------------------------- Zustand
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
AsyncWebServer server(80);

static bool apOn = false;
static uint32_t wifiLostSince = 0;
static bool restartPending = false;
static uint32_t restartAt = 0;
static bool factoryPending = false;
static uint16_t pubStep = 0;  // nächster Schritt der Discovery, 0 = fertig
static bool goneDirty = false;
static bool syncDirty = true;  // Gerätename oder Raum noch nicht in allen Befehlen eines Geräts, beim Start prüfen
static uint32_t flashLedUntil = 0;

static void scheduleRestart() {
  restartPending = true;
  restartAt = millis() + 1500;
}
static void ledFlash() { flashLedUntil = millis() + 120; }

// ---------------------------------------------------------------- IR
// Pausen über 36 ms trennen zwei Signale: kürzer als der Abstand der NEC-Wiederholung, länger als die Pausen
// innerhalb der meisten Klimaanlagen-Signale
static IRrecv irrecv(PIN_RECV, MAX_RAW + 2, 36, true);
static IRsend irsend(PIN_SEND);
static decode_results rx;
static Press press;

enum LearnState : uint8_t { L_IDLE, L_WAIT, L_GOT, L_LONG, L_TIMEOUT };
static const uint32_t LEARN_MS = 30000;
static LearnState learn = L_IDLE;
static uint32_t learnAt = 0, learnNo = 0;
static Code got;                              // gelerntes Signal, noch ohne Namen
static std::unique_ptr<uint16_t[]> gotRaw;    // seine Zeiten, nur bei Rohsignal
static struct { uint32_t at = 0; uint16_t id = 0; Code c; } lastRx;  // zuletzt empfangen

static void setLearn(LearnState s) {
  learn = s;
  learnAt = millis();
  learnNo++;
  if (s != L_GOT) gotRaw.reset();
}

// RC5 und RC6 wechseln bei jedem Tastendruck ein Bit, sonst hielte der Empfänger die Taste für gehalten
static uint64_t toggled(const Code &c) {
  if (c.proto == RC5 || c.proto == RC5X) return irsend.toggleRC5(c.value());
  if (c.proto == RC6) return irsend.toggleRC6(c.value(), c.bits);
  return c.value();
}

static String signalText(const Code &c) {
  if (c.proto < 0) return "Raw";
  return typeToString((decode_type_t)c.proto);
}

static void irSend(const Code &c, const uint16_t *raw, uint8_t times) {
  static bool tog = false;
  tog = !tog;
  const uint64_t v = tog ? toggled(c) : c.value();
  irrecv.pause();  // das eigene Signal nicht empfangen
  for (uint8_t k = 0; k < times; k++) {
    if (k) delay(60);
    if (c.proto < 0) irsend.sendRaw(raw, c.rawLen, 38);
    else irsend.send((decode_type_t)c.proto, v, c.bits, IRsend::minRepeats((decode_type_t)c.proto));
    if (c.proto < 0) delay(40);
  }
  delay(5);
  irrecv.resume();
  ledFlash();
}

// Selbsttest: sendet und hört dabei mit dem eigenen Empfänger mit
enum SelfTest : uint8_t { T_NONE, T_OK, T_BAD, T_SILENT, T_OPEN };
static SelfTest selfTest = T_NONE;

static void runSelfTest() {
  // Mit dem schwachen internen Pull-up liegt der Pin nur dann auf High, wenn dort nichts angeschlossen ist:
  // die Basis eines Transistors zieht ihn auf etwa 0,7 V
  pinMode(PIN_SEND, INPUT_PULLUP);
  delay(2);
  const bool open = digitalRead(PIN_SEND);
  irsend.begin();
  bool any = false, ok = false;
  for (uint8_t k = 0; k < 3 && !ok; k++) {
    irrecv.resume();
    irsend.sendNEC(0x5AA51EE1);
    for (const uint32_t t = millis(); millis() - t < 120;) {
      if (irrecv.decode(&rx)) {
        any = true;
        ok |= rx.decode_type == NEC && rx.value == 0x5AA51EE1;
        irrecv.resume();
      }
      delay(1);
    }
  }
  selfTest = ok ? T_OK : any ? T_BAD : open ? T_OPEN : T_SILENT;
}

// Zeiten eines gespeicherten Rohsignals. Bei bekanntem Protokoll gibt es keine
static bool loadRaw(int i, std::unique_ptr<uint16_t[]> &raw) {
  const uint16_t n = store.e[i].rawLen;
  if (!n) return true;
  raw.reset(new (std::nothrow) uint16_t[n + 1]);
  if (!raw || !store.readRaw(store.e[i].sector, 0, raw.get(), n)) return false;
  raw[n] = 0;
  return true;
}

static bool sendCode(uint16_t id, uint8_t times) {
  const int i = store.find(id);
  Code c;
  std::unique_ptr<uint16_t[]> raw;
  if (i < 0 || !store.readHead(store.e[i].sector, c) || !loadRaw(i, raw)) return false;
  irSend(c, raw.get(), times ? times : constrain(c.rep, 1, 3));
  return true;
}

// ---------------------------------------------------------------- IR-Proxy für Home Assistant (Plattform "infrared")
// <gBase>/ir/send und <gBase>/ir/rx: Byte 0 = Trägerfrequenz in kHz (0 = 38), Byte 1 = 0, danach je Zeit 16 Bit in µs,
// little endian, abwechselnd Puls und Pause, beginnend mit dem Puls
static std::unique_ptr<uint16_t[]> proxyRaw;  // wartet auf das Senden in loop()
static uint16_t proxyLen = 0;
static uint8_t proxyKhz = 38;

static void proxyReceive(const byte *p, unsigned int len) {
  if (len < 4 || (len & 1) || len > 2 + 2 * MAX_RAW) return;
  const uint16_t n = (len - 2) / 2;
  proxyRaw.reset(new (std::nothrow) uint16_t[n]);
  if (!proxyRaw) return;
  memcpy(proxyRaw.get(), p + 2, 2 * n);
  proxyLen = n;
  proxyKhz = p[0] >= 30 && p[0] <= 60 ? p[0] : 38;
}

static void proxySendTick() {
  if (!proxyRaw) return;
  irrecv.pause();  // das eigene Signal nicht empfangen
  irsend.sendRaw(proxyRaw.get(), proxyLen, proxyKhz);
  delay(5);
  irrecv.resume();
  proxyRaw.reset();
  ledFlash();
}

// Jedes empfangene Signal unverändert an Home Assistant, auch Wiederholungen
static void proxyForward() {
  if (!mqtt.connected() || rx.overflow || rx.rawlen < 2) return;
  const uint16_t n = min((uint16_t)(rx.rawlen - 1), MAX_RAW);
  const String t = gBase + "/ir/rx";
  if (!mqtt.beginPublish(t.c_str(), 2 + 2 * n, false)) return;
  mqtt.write((uint8_t)38);
  mqtt.write((uint8_t)0);
  for (uint16_t i = 0; i < n; i++) {
    const uint16_t us = min((uint32_t)rx.rawbuf[i + 1] * kRawTick, (uint32_t)65535);
    mqtt.write((uint8_t)(us & 0xFF));
    mqtt.write((uint8_t)(us >> 8));
  }
  mqtt.endPublish();
}

static void onSignal() {
  if (rx.repeat) {  // NEC: Taste wird gehalten
    if (learn != L_WAIT) press.repeat(millis());
    return;
  }
  if (rx.overflow) {
    if (learn == L_WAIT) setLearn(L_LONG);
    return;
  }
  Code c;
  memset(&c, 0, sizeof(c));
  const bool known = rx.decode_type > 0;
  const uint16_t n = rx.rawlen > 1 ? rx.rawlen - 1 : 0;  // rawbuf[0] ist die Pause davor
  if (!n) return;
  std::unique_ptr<uint16_t[]> raw;
  c.proto = known ? (int16_t)rx.decode_type : -1;
  if (known) {
    c.bits = rx.bits;
    c.setValue(rx.value);
  } else {
    c.rawLen = n;
    raw.reset(new (std::nothrow) uint16_t[n + 1]);
    if (!raw) return;
    for (uint16_t i = 0; i < n; i++) raw[i] = min((uint32_t)rx.rawbuf[i + 1] * kRawTick, (uint32_t)65535);
    raw[n] = 0;
  }
  const int m = store.match(c.proto, c.bits, c.value(), toggled(c), raw.get(), c.rawLen);
  const uint16_t id = m < 0 ? 0 : store.e[m].id;
  ledFlash();
  if (learn == L_WAIT) {
    c.id = id;  // schon gespeichert unter dieser Kennung
    got = c;
    setLearn(L_GOT);
    gotRaw = std::move(raw);
    return;
  }
  lastRx.at = millis();
  lastRx.id = id;
  lastRx.c = c;
  if (id && learn == L_IDLE) press.frame(id, millis());
}

static void irTick() {
  if (irrecv.decode(&rx)) {
    proxyForward();
    onSignal();
    irrecv.resume();
  }
  press.tick(millis());
  if (learn == L_WAIT && millis() - learnAt > LEARN_MS) setLearn(L_TIMEOUT);
  if (learn > L_WAIT && millis() - learnAt > 600000UL) setLearn(L_IDLE);  // vergessenes Anlernen beenden
}

// ---------------------------------------------------------------- MQTT-Ausgabe
static String availTopic() { return gBase + "/availability"; }
static String chId(uint16_t id) { return String(id < 10 ? "ch0" : "ch") + id; }

static void pub(const String &topic, const String &payload, bool retain = true) {
  if (topic.startsWith("homeassistant/") && payload.startsWith("{")) {
    const String p = "{\"availability_topic\":\"" + availTopic() + "\"," + payload.substring(1);
    if (!mqtt.publish(topic.c_str(), p.c_str(), retain)) Serial.printf("MQTT zu lang: %s (%u)\n", topic.c_str(), p.length());
    return;
  }
  mqtt.publish(topic.c_str(), payload.c_str(), retain);
}

// Drücke auf der Fernbedienung an Home Assistant. Ohne Verbindung verfallen sie
static void onEdge(uint16_t id, bool on) {
  if (mqtt.connected()) pub(gBase + "/" + chId(id) + "/state", on ? "ON" : "OFF");
}
static void onGesture(uint16_t id, bool isLong) {
  if (!mqtt.connected()) return;
  const char *ev = isLong ? "long" : "single";
  pub(gBase + "/" + chId(id) + "/event/" + ev, String("{\"event_type\":\"") + ev + "\"}", false);
  pub(gBase + "/event", String("{\"ch\":") + id + ",\"event_type\":\"" + ev + "\"}", false);
}

// ---------------------------------------------------------------- Discovery: die Bridge und je Gerätename ein Gerät
static String devName() { return cfg.gname[0] ? cfg.gname : MODEL; }

static String device() {
  String s = "\"device\":{\"identifiers\":[\"" + gBase + "\"],\"name\":\"" + devName() + "\",\"model\":\"" + MODEL +
             "\",\"manufacturer\":\"xtreme house\",\"sw_version\":\"" FW_VERSION "\"";
  if (cfg.groom[0]) s += String(",\"suggested_area\":\"") + cfg.groom + "\"";
  return s + "}";
}

static String roomOf(const Code &c) { return c.room[0] ? c.room : cfg.groom; }  // ohne eigenen Raum gilt der der Bridge

// Home Assistant übernimmt den Raum nur beim Anlegen eines Geräts. Deshalb steckt er mit in der Kennung
static String groupIdent(const Code &c) {
  const String room = roomOf(c);
  char s[12];
  snprintf(s, sizeof(s), room.length() ? "_g%02u_%04x" : "_g%02u", c.grp, (unsigned)(crc32(0, room.c_str(), room.length()) & 0xFFFF));
  return gBase + s;
}
static String groupDevice(const Code &c) {
  String s = "\"device\":{\"identifiers\":[\"" + groupIdent(c) + "\"],\"name\":\"" + c.dev + "\",\"model\":\"" + MODEL +
             "\",\"manufacturer\":\"xtreme house\",\"via_device\":\"" + gBase + "\"";
  if (roomOf(c).length()) s += ",\"suggested_area\":\"" + roomOf(c) + "\"";
  return s + "}";
}

// Entitäten eines Befehls. Ohne c werden sie aus Home Assistant entfernt
static void discCode(uint16_t id, const Code *c) {
  const String ch = chId(id), uid = gBase + "_" + ch, topic = gBase + "/" + ch;
  const String name = c ? String(c->cmd) : String();
  auto ent = [&](const char *comp, const String &u, const String &body) {
    const String t = String("homeassistant/") + comp + "/" + u + "/config";
    if (c) pub(t, "{\"unique_id\":\"" + u + "\"," + body + "," + groupDevice(*c) + "}");
    else mqtt.publish(t.c_str(), "", true);
  };
  ent("button", uid + "_send", "\"name\":\"" + name + "\",\"command_topic\":\"" + topic + "/set\",\"icon\":\"mdi:remote\"");
  ent("binary_sensor", uid,
      "\"name\":\"" + name + " Empfang\",\"state_topic\":\"" + topic +
          "/state\",\"icon\":\"mdi:remote\",\"entity_category\":\"diagnostic\"");
  for (const char *ev : {"single", "long"})
    ent("event", uid + "_" + ev,
        "\"name\":\"" + name + (ev[0] == 's' ? " Einzel" : " Lang") + "\",\"state_topic\":\"" + topic + "/event/" + ev +
            "\",\"event_types\":[\"" + ev + "\"],\"icon\":\"mdi:gesture-tap-button\",\"entity_category\":\"diagnostic\"");
  if (c) pub(topic + "/state", "OFF");
  else mqtt.publish((topic + "/state").c_str(), "", true);
}

// ---------------------------------------------------------------- Zeitschaltuhr: Kanal = Kennung des Befehls
static bool planFits(const XhSlot &s) { return s.act == XP_SEND && store.find(s.ch) >= 0; }
static bool planOk(const XhPlan &p) {
  for (uint8_t i = 0; i < p.n; i++)
    if (!planFits(p.slot[i])) return false;
  return true;
}
// Schaltzeiten ohne ihren Befehl entfernen. Sonst würden sie später ein anderes Signal senden, wenn die Kennung neu vergeben wird
template <typename F>
static bool planDrop(XhPlan &p, F weg) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < p.n; i++)
    if (!weg(p.slot[i])) p.slot[n++] = p.slot[i];
  if (n == p.n) return false;
  memset(&p.slot[n], 0, sizeof(XhSlot) * (p.n - n));
  p.n = n;
  return true;
}

static void setPlan(const XhPlan &p) {
  dirtyPlan = true;  // auch ohne Änderung melden, Home Assistant wartet auf die Bestätigung
  if (!memcmp(&plan, &p, sizeof(plan))) return;
  plan = p;
  EEPROM.put(PLAN_OFF, plan);
  EEPROM.commit();
}

static String planWhat(const XhSlot &s) {
  Code c;
  const int i = store.find(s.ch);
  return i >= 0 && store.readHead(store.e[i].sector, c) ? String(c.dev) + " " + c.cmd : String("?");
}

// Was sich planen lässt: {"max":16,"ch":[{"c":1,"n":"Lampe An","a":["send"]}]}, wegen der Länge stückweise. "" = fertig
static String planInfoPart(int &id) {
  if (id > MAX_ID) return String();
  if (id < 0) {
    id = 0;
    return "\"max\":" + String(XH_PLAN_MAX) + ",\"ch\":[";
  }
  for (uint8_t i = 0; i < store.cnt; i++) {
    Code c;
    if (store.e[i].id <= id || !store.readHead(store.e[i].sector, c)) continue;
    String s = id ? "," : "";
    id = c.id;
    StaticJsonDocument<256> d;
    d["c"] = c.id;
    d["n"] = String(c.dev) + " " + c.cmd;
    d.createNestedArray("a").add("send");
    serializeJson(d, s);
    return s;
  }
  id = MAX_ID + 1;
  return "]";
}

static void publishPlanInfo() {
  size_t len = 2;
  int id = -1;
  for (String s; (s = planInfoPart(id)).length();) len += s.length();
  if (!mqtt.beginPublish((gBase + "/plan/info").c_str(), len, true)) return;
  mqtt.print("{");
  id = -1;
  for (String s; (s = planInfoPart(id)).length();) mqtt.print(s);
  mqtt.print("}");
  mqtt.endPublish();
}

static void publishPlanDiscovery() {
  const String dev = ",\"device\":{\"identifiers\":[\"" + gBase + "\"]}}";
  pub("homeassistant/switch/" + gBase + "_plan/config",
      "{\"name\":\"Zeitschaltuhr\",\"unique_id\":\"" + gBase + "_plan\",\"icon\":\"mdi:calendar-clock\",\"entity_category\":\"config\",\"command_topic\":\"" +
          gBase + "/plan_on/set\",\"state_topic\":\"" + gBase + "/plan_on/state\"" + dev);
  pub("homeassistant/sensor/" + gBase + "_plan_next/config",
      "{\"name\":\"Nächste Schaltung\",\"unique_id\":\"" + gBase + "_plan_next\",\"icon\":\"mdi:clock-outline\",\"entity_category\":\"diagnostic\",\"state_topic\":\"" +
          gBase + "/plan_next/state\"" + dev);
}

static void planFire(const XhSlot &s) {
  static uint32_t sent = 0;
  if (!planFits(s)) return;
  if (sent && millis() - sent < 150) delay(150);  // mehrere zur gleichen Minute: Pause zwischen den Signalen
  sendCode(s.ch, 0);
  sent = millis();
}

static void planTick() {
  static uint32_t at = 0, rev = 0;
  static String shown;
  if (planNewPending) {
    planNewPending = false;
    planDrop(planNew, [](const XhSlot &s) { return !planFits(s); });
    setPlan(planNew);
  }
  if (rev != store.rev && !syncDirty) {  // Befehle hinzugekommen, umbenannt oder gelöscht
    rev = store.rev;
    dirtyPlan = true;
  }
  const bool dirty = dirtyPlan && mqtt.connected();
  if (!dirty && millis() - at < 1000) return;
  at = millis();
  const time_t now = time(nullptr);
  planClock.tick(plan, now, planFire);
  if (!mqtt.connected()) return;
  if (dirty) {
    dirtyPlan = false;
    publishPlanInfo();
    pub(gBase + "/plan/state", xhPlanJson(plan));
    pub(gBase + "/plan_on/state", plan.on ? "ON" : "OFF");
  }
  const String next = xhPlanNextText(plan, now, planFits, planWhat);
  if (!dirty && next == shown) return;
  shown = next;
  pub(gBase + "/plan_next/state", next);
}

static void publishFwState() {
  const String latest = updLatest.length() ? updLatest : String(FW_VERSION);
  pub(gBase + "/fw/state", String("{\"installed_version\":\"") + FW_VERSION + "\",\"latest_version\":\"" + latest +
                               "\",\"release_url\":\"https://github.com/" UPD_REPO "/releases\",\"ip\":\"" + WiFi.localIP().toString() + "\"}");
}

// Ein Befehl je loop()-Durchlauf, damit der Empfang weiterläuft
static void discoveryTick() {
  if (!pubStep || !mqtt.connected()) return;
  if (pubStep == 1) {
    pub("homeassistant/update/" + gBase + "_fw/config",
        "{\"unique_id\":\"" + gBase + "_fw\",\"name\":\"Firmware\",\"state_topic\":\"" + gBase +
            "/fw/state\",\"value_template\":\"{{ dict(value_json.items()|rejectattr(0,'eq','ip'))|tojson }}\",\"entity_category\":\"config\",\"device_class\":\"firmware\"," +
            device() + "}");
    pub(xhIpDiscoveryTopic(gBase), xhIpDiscoveryPayload(gBase, devName(), MODEL, cfg.groom));
    pub(xhRebootDiscoveryTopic(gBase), xhRebootDiscoveryPayload(gBase, devName(), MODEL, cfg.groom, FW_VERSION));
    publishPlanDiscovery();
    dirtyPlan = true;
  } else if (pubStep - 2 < store.cnt) {
    Code c;
    if (store.readHead(store.e[pubStep - 2].sector, c)) discCode(c.id, &c);
  } else {
    pubStep = 0;
    publishFwState();
    pub(availTopic(), "online");  // zuletzt, damit HA die Zustände schon kennt
    return;
  }
  pubStep++;
}

static void setGone(uint16_t id, bool on) {
  const uint8_t bit = 1 << (id % 8);
  if (on) cfg.gone[id / 8] |= bit;
  else cfg.gone[id / 8] &= ~bit;
  cfgDirty = goneDirty = true;
}
// Gelöschte Befehle aus Home Assistant entfernen, auch wenn beim Löschen keine Verbindung bestand. Befehle, die das
// Gerät gewechselt haben, werden ebenfalls entfernt und danach neu angemeldet
static void goneTick() {
  if (!goneDirty || !mqtt.connected()) return;
  for (uint16_t id = 1; id <= MAX_ID; id++) {
    if (!((cfg.gone[id / 8] >> (id % 8)) & 1)) continue;
    discCode(id, nullptr);
    if (mqtt.connected()) setGone(id, false);
    if (store.find(id) >= 0) pubStep = 1;
    return;
  }
  goneDirty = false;
}

// ---------------------------------------------------------------- Befehle: ausgeführt werden sie in loop()
enum Op : uint8_t { OP_SEND, OP_TEST, OP_DEL, OP_LEARN, OP_LEARNSTOP, OP_SELFTEST };
struct Cmd { Op op; uint8_t id, v; };
static Cmd cmdq[8];
static volatile uint8_t cmdHead = 0, cmdCnt = 0;
static bool queueCmd(Op op, uint8_t id = 0, uint8_t v = 0) {
  if (cmdCnt >= 8) return false;
  cmdq[(cmdHead + cmdCnt) % 8] = {op, id, v};
  cmdCnt = cmdCnt + 1;
  return true;
}

// Speichern aus der Weboberfläche: neuer Befehl (id 0), Änderung oder neu angelerntes Signal. Mit onlyDev ändern sich
// Name und Raum des Geräts grp
static struct {
  volatile bool on = false;
  bool useGot, onlyDev;
  uint16_t id;
  uint8_t rep, grp;
  char dev[NAME_LEN], cmd[NAME_LEN], room[ROOM_LEN];
} edit;
static bool saveFailed = false;

// Speichert und meldet den Befehl neu an, wenn er in Home Assistant zu einem anderen Gerät gehört als bisher
static bool storeCode(Code &c, const uint16_t *raw) {
  Code old;
  const int i = store.find(c.id);
  const bool had = i >= 0 && store.readHead(store.e[i].sector, old);
  if (!store.save(c, raw)) return false;
  if (!had || groupIdent(old) != groupIdent(c)) setGone(c.id, true);
  pubStep = 1;
  return true;
}

static bool saveEdit() {
  Code c;
  std::unique_ptr<uint16_t[]> own;
  const uint16_t *raw = nullptr;
  uint16_t id = edit.id;
  if (edit.useGot) {
    if (learn != L_GOT) return false;
    c = got;
    raw = gotRaw.get();
    if (!id) id = store.freeId(cfg.lastId);
  } else {
    const int i = edit.onlyDev ? store.newest(edit.grp) : store.find(id);
    if (i < 0 || !store.readHead(store.e[i].sector, c) || !loadRaw(i, own)) return false;
    raw = own.get();
    id = c.id;
  }
  c.id = id;
  c.grp = edit.grp;
  memcpy(c.dev, edit.dev, NAME_LEN);
  memcpy(c.room, edit.room, ROOM_LEN);
  if (!edit.onlyDev) {
    c.rep = edit.rep;
    memcpy(c.cmd, edit.cmd, NAME_LEN);
  }
  const bool newDev = store.newest(c.grp) < 0;
  if (!storeCode(c, raw)) return false;
  if (newDev) cfg.lastGrp = c.grp;
  if (!edit.id && !edit.onlyDev) cfg.lastId = id;
  cfgDirty = true;
  syncDirty = true;
  if (edit.useGot) setLearn(L_IDLE);
  return true;
}

// Neuen Namen oder Raum in die übrigen Befehle des Geräts schreiben, einer je loop()-Durchlauf
static void syncTick() {
  if (!syncDirty || edit.on || !storeOk) return;
  Code c;
  std::unique_ptr<uint16_t[]> raw;
  const int i = store.syncNext(c);
  if (i >= 0 && loadRaw(i, raw) && storeCode(c, raw.get())) return;
  if (i >= 0) saveFailed = true;
  syncDirty = false;
}

static void removeCode(uint16_t id) {
  if (press.id == id) press.release();
  if (!store.remove(id)) return;
  if (lastRx.id == id) lastRx.id = 0;
  if (learn == L_GOT && got.id == id) got.id = 0;
  setGone(id, true);
  XhPlan p = plan;
  if (planDrop(p, [id](const XhSlot &s) { return s.ch == id; })) setPlan(p);
}

static void runCmds() {
  while (cmdCnt) {
    const Cmd c = cmdq[cmdHead];
    cmdHead = (cmdHead + 1) % 8;
    cmdCnt = cmdCnt - 1;
    switch (c.op) {
      case OP_SEND: sendCode(c.id, c.v); break;
      case OP_TEST: if (learn == L_GOT) irSend(got, gotRaw.get(), 1); break;
      case OP_DEL: removeCode(c.id); break;
      case OP_LEARN:
        if (press.id) press.release();
        setLearn(L_WAIT);
        break;
      case OP_LEARNSTOP: setLearn(L_IDLE); break;
      case OP_SELFTEST: runSelfTest(); break;
    }
  }
  if (edit.on) {
    saveFailed = !saveEdit();
    edit.on = false;
  }
}

// <gBase>/ch01/set: PRESS sendet so oft wie eingestellt, 1 bis 3 genau so oft
static void onMessage(char *topic, byte *payload, unsigned int len) {
  const String t(topic);
  if (t == xhRebootTopic(gBase)) return scheduleRestart();
  if (t == gBase + "/ir/send") return proxyReceive(payload, len);
  if (t == gBase + "/plan/set") {
    XhPlan p = plan;
    DynamicJsonDocument d(3072);
    if (!deserializeJson(d, (char *)payload, len) && xhPlanParse(d.as<JsonObjectConst>(), p, MAX_ID) && planOk(p)) setPlan(p);
    else dirtyPlan = true;  // abgelehnt: den gültigen Stand noch einmal melden
    return;
  }
  if (t == gBase + "/plan_on/set") {
    const bool on = len == 2 && !memcmp(payload, "ON", 2);
    if (!on && !(len == 3 && !memcmp(payload, "OFF", 3))) return;
    XhPlan p = plan;
    p.on = on;
    return setPlan(p);
  }
  if (!t.endsWith("/set") || !t.startsWith(gBase + "/ch")) return;
  const int id = t.substring(gBase.length() + 3, t.length() - 4).toInt();
  if (id < 1 || id > MAX_ID) return;
  queueCmd(OP_SEND, id, len == 1 && payload[0] >= '1' && payload[0] <= '3' ? payload[0] - '0' : 0);
}

// ---------------------------------------------------------------- WLAN, MQTT, LED
static WifiJoin wifiJoin;

static void setupWifi() {
  wifiJoin.have[0] = net.ssid1[0];
  wifiJoin.have[1] = net.ssid2[0];
  wifiJoin.startScan = [] { WiFi.scanNetworks(true); };
  wifiJoin.scanCount = [] { return (int)WiFi.scanComplete(); };
  wifiJoin.endScan = [] { WiFi.scanDelete(); };
  wifiJoin.scanCell = [](int i, WifiCell &c) {
    const String ssid = WiFi.SSID(i);
    if (!ssid.length() || (ssid != net.ssid1 && ssid != net.ssid2)) return false;
    memcpy(c.bssid, WiFi.BSSID(i), 6);
    c.channel = WiFi.channel(i);
    c.rssi = WiFi.RSSI(i);
    c.net = ssid == net.ssid1 ? 0 : 1;
    return true;
  };
  wifiJoin.join = [](const WifiCell &c) {
    const char *pass = c.net ? net.pass2 : net.pass1;
    WiFi.begin(c.net ? net.ssid2 : net.ssid1, pass[0] ? pass : nullptr, c.channel, c.channel ? c.bssid : nullptr);
  };
  wifiJoin.failed = [] {
    const wl_status_t st = WiFi.status();
    return st == WL_CONNECT_FAILED || st == WL_WRONG_PASSWORD || st == WL_NO_SSID_AVAIL;
  };
}

static void wifiTick() {
  if (WiFi.status() == WL_CONNECTED) {
    wifiLostSince = 0;
    wifiJoin.connected(millis());
    if (apOn) {
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      apOn = false;
    }
    return;
  }
  if (!wifiLostSince) wifiLostSince = max(1UL, millis());  // nie in der Zukunft, sonst öffnet das Setup-Netz sofort
  if (!apOn && (millis() - wifiLostSince > AP_AFTER_MS || (!net.ssid1[0] && !net.ssid2[0]))) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_SSID);  // offen, nur solange kein WLAN verbunden ist
    apOn = true;
  }
  if (!xhWifiScanBusy()) wifiJoin.tick(millis(), apOn ? 30000 : 5000);  // im Setup-Netz seltener, die Suche stört dessen Verbindung
}

static void mqttTick() {
  static uint32_t lastTry = 0;
  if (mqtt.connected() || WiFi.status() != WL_CONNECTED || !net.mqttHost[0]) return;
  // Der Aufbau kann einige Sekunden dauern: nicht während eines Tastendrucks oder beim Anlernen
  if (millis() - lastTry < 5000 || press.id || learn == L_WAIT) return;
  lastTry = millis();
  if (!mqtt.connect((gBase + "-fw").c_str(), net.mqttUser[0] ? net.mqttUser : nullptr, net.mqttPass[0] ? net.mqttPass : nullptr,
                    availTopic().c_str(), 0, true, "offline"))
    return;
  mqtt.subscribe((gBase + "/+/set").c_str());
  mqtt.subscribe((gBase + "/ir/send").c_str());
  pub(gBase + "/ir/proxy", "1");  // meldet der Integration: diese Bridge kann IR-Proxy
  pubStep = 1;
  goneDirty = true;
}

// Leuchtet nicht, wenn alles läuft. Schnell: kein WLAN, langsam: kein MQTT, dauerhaft: Anlernen, kurz: Signal
static void ledTick() {
  bool on = false;
  if ((int32_t)(flashLedUntil - millis()) > 0) on = learn != L_WAIT;
  else if (learn == L_WAIT) on = true;
  else if (WiFi.status() != WL_CONNECTED) on = (millis() / 150) & 1;
  else if (!mqtt.connected()) on = (millis() / 1000) & 1;
  digitalWrite(PIN_LED, on ? LOW : HIGH);
}

#include "web.h"

// ---------------------------------------------------------------- Setup / Loop
void setup() {
  digitalWrite(PIN_LED, HIGH);
  pinMode(PIN_LED, OUTPUT);
  irsend.begin();
  Serial.begin(115200);
  Serial.println("\nxhir start, Version " FW_VERSION);

  EEPROM.begin(EEPROM_SIZE);
  loadAll();
  xhClockRestore(TZ_LOCAL, planClock.last);  // läuft nach einem Neustart auch ohne WLAN weiter
  // Fünfmal kurz Strom aus und ein: WLAN vergessen, danach öffnet das Gerät sein Setup-Netz
  if (xhPowerReset(FS_PHYS_ADDR + 2 * XH_RESET_SECTOR)) {
    memset(net.ssid1, 0, sizeof(net.ssid1));
    memset(net.pass1, 0, sizeof(net.pass1));
    memset(net.ssid2, 0, sizeof(net.ssid2));
    memset(net.pass2, 0, sizeof(net.pass2));
    saveNet();
    xhPowerResetDone();
  }
  storeOk = setupStore();
  char id[8];
  snprintf(id, sizeof(id), "%06x", ESP.getChipId());
  gBase = String("xhir_") + id;

  press.edge = onEdge;
  press.gesture = onGesture;
  irrecv.setUnknownThreshold(16);  // kürzeres ist Störung (Lampen, Sonne)
  irrecv.enableIRIn();

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  xhHostBegin(cfg.gname, gBase.c_str());
  WiFi.setAutoReconnect(true);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  setupWifi();
  mqtt.setServer(net.mqttHost, net.mqttPort);
  mqtt.setBufferSize(2 * MAX_RAW + 100);  // längstes Signal von Home Assistant
  mqtt.setSocketTimeout(4);
  mqtt.setCallback(onMessage);
  setupWeb();
}

static void timeTick() {
  xhClockKeep(planClock.last);
  static bool started = false;
  if (started || WiFi.status() != WL_CONNECTED) return;
  started = true;
  static String gw;  // configTime merkt sich nur den Zeiger
  gw = WiFi.gatewayIP().toString();
  configTime(TZ_LOCAL, gw.c_str(), "pool.ntp.org");  // zuerst der Router
}

void loop() {
  irTick();
  runCmds();
  proxySendTick();
  importTick();
  if (!importing()) {
    syncTick();
    planTick();
  }
  if (cfgDirty) {
    cfgDirty = false;
    saveSettings();
  }
  ledTick();
  wifiTick();
  xhWifiScanTick(wifiJoin.state != WifiJoin::SCAN);
  timeTick();
  xhHostTick(cfg.gname, gBase.c_str());
  mqttTick();
  mqtt.loop();
  xhPowerResetLoop();

  static uint32_t fwAt = 0;
  if (mqtt.connected()) {
    if (goneDirty) goneTick();
    else if (!syncDirty) discoveryTick();
    if (!pubStep && millis() - fwAt > 60000) {
      fwAt = millis();
      publishFwState();
      pub(availTopic(), "online");
    }
  }
  // Die Prüfung blockiert loop() einige Sekunden: nicht beim Anlernen oder kurz nach einem Signal
  if (learn == L_IDLE && !press.id && !importing() && (!lastRx.at || millis() - lastRx.at > 10000)) updateTick();
  if (!restartPending && xhWifiRescue(net.ssid1[0] || net.ssid2[0], learn == L_IDLE && !press.id && !importing())) scheduleRestart();
  if (restartPending && !importing() && (int32_t)(millis() - restartAt) >= 0) {
    if (factoryPending) {
      while (store.cnt) removeCode(store.e[0].id);
      for (uint8_t k = 0; k < MAX_ID && goneDirty; k++) goneTick();
      for (int k = 0; k < EEPROM_SIZE; k++) EEPROM.write(k, 0xFF);
      EEPROM.commit();
    }
    if (mqtt.connected()) pub(availTopic(), "offline");
    mqtt.disconnect();
    delay(50);
    ESP.restart();
  }
  delay(1);
}
