// Web-API. Gleiche Adressen und Formate wie bei den anderen xtreme-house-Modulen.
// Handler laufen im Netzwerk-Kontext: Senden, Lernen und Speichern erledigt loop().
#pragma once

#define AUTH_OR_RETURN(req) if (!xhAuthOk(req, auth)) { xhAuthChallenge(req); return; }

template <typename T>
static String jsonStr(const T &doc) {
  String s;
  serializeJson(doc, s);
  return s;
}
static void sendOk(AsyncWebServerRequest *req) { req->send(200, "application/json", "{\"ok\":true}"); }
static void sendErr(AsyncWebServerRequest *req, int code, const char *err) {
  req->send(code, "application/json", String("{\"ok\":false,\"err\":\"") + err + "\"}");
}

// Die TLS-Verbindung der Update-Prüfung braucht fast den ganzen freien Speicher, solange kurz ablehnen
static bool busyChecking(AsyncWebServerRequest *req) {
  if (updState != "checking") return false;
  req->send(503, "application/json", "{\"ok\":false,\"busy\":true}");
  return true;
}

static uint32_t impAt = 0;  // > 0: Import läuft, Befehle ab dieser Stelle einlesen
static bool importing() { return impAt != 0; }

static String hex64(uint64_t v) {
  char b[20];
  snprintf(b, sizeof(b), "%08x%08x", (uint32_t)(v >> 32), (uint32_t)v);
  const char *p = b;
  while (*p == '0' && p[1]) p++;
  return p;
}

static void signalJson(JsonObject o, const Code &c) {
  o["p"] = signalText(c);
  if (c.proto < 0) o["n"] = c.rawLen;
  else o["v"] = "0x" + hex64(c.value());
}

static void sendState(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(1536);
  JsonObject sys = d.createNestedObject("sys");
  sys["v"] = FW_VERSION;
  sys["up"] = millis() / 1000;
  sys["heap"] = ESP.getFreeHeap();
  sys["sta"] = WiFi.status() == WL_CONNECTED;
  sys["ip"] = WiFi.localIP().toString();
  sys["ssid"] = WiFi.SSID();
  sys["rssi"] = WiFi.RSSI();
  sys["ap"] = apOn;
  sys["mqtt"] = mqtt.connected();
  sys["reset"] = ESP.getResetReason();
  sys["flash"] = ESP.getFlashChipRealSize() / 1024;
  d["ok"] = storeOk;
  d["rev"] = store.rev;
  d["cnt"] = store.cnt;
  d["max"] = MAX_CODES;
  d["busy"] = edit.on || importing() || syncDirty;
  d["bad"] = saveFailed;
  static const char *const self[] = {"", "ok", "bad", "silent", "open"};
  d["self"] = self[selfTest];
  JsonObject l = d.createNestedObject("learn");
  static const char *const st[] = {"idle", "wait", "got", "long", "timeout"};
  l["st"] = st[learn];
  l["no"] = learnNo;
  if (learn == L_WAIT) l["left"] = (LEARN_MS - min((uint32_t)(millis() - learnAt), (uint32_t)LEARN_MS)) / 1000;
  if (learn == L_GOT) {
    signalJson(l, got);
    l["id"] = got.id;
  }
  if (lastRx.at) {
    JsonObject r = d.createNestedObject("rx");
    r["ago"] = (millis() - lastRx.at) / 1000;
    r["id"] = lastRx.id;
    signalJson(r, lastRx.c);
  }
  req->send(200, "application/json", jsonStr(d));
}

// Lange Antworten stückweise: next() liefert den nächsten Teil, leer = fertig
static void sendParts(AsyncWebServerRequest *req, std::function<String()> next) {
  struct St { String part; size_t at = 0; bool end = false; };
  auto st = std::make_shared<St>();
  req->send(req->beginChunkedResponse("application/json", [st, next](uint8_t *buf, size_t maxLen, size_t) -> size_t {
    size_t out = 0;
    while (out < maxLen && !st->end) {
      if (st->at >= st->part.length()) {
        st->part = next();
        st->at = 0;
        if (!st->part.length()) st->end = true;
        continue;
      }
      const size_t n = min(maxLen - out, st->part.length() - st->at);
      memcpy(buf + out, st->part.c_str() + st->at, n);
      out += n;
      st->at += n;
    }
    return out;
  }));
}

// Alle Befehle als JSON-Liste. Reihenfolge nach Kennung, deshalb stört eine Änderung währenddessen nicht
static std::function<String()> codeParts(String head, String tail, bool full) {
  auto id = std::make_shared<int>(-1);
  return [id, head, tail, full]() -> String {
    if (*id > MAX_ID) return String();
    if (*id < 0) {
      *id = 0;
      return head + "[";
    }
    for (uint8_t i = 0; i < store.cnt; i++) {
      if (store.e[i].id <= *id) continue;
      const Store::Entry e = store.e[i];
      Code c;
      if (!store.readHead(e.sector, c)) continue;
      const bool first = *id == 0;
      *id = e.id;
      StaticJsonDocument<512> d;
      d["id"] = c.id;
      d["d"] = (const char *)c.dev;
      d["c"] = (const char *)c.cmd;
      d["r"] = c.rep;
      d["room"] = (const char *)c.room;
      if (!full) d["g"] = c.grp;
      if (!full) signalJson(d.as<JsonObject>(), c);
      else {
        d["p"] = c.proto;
        d["b"] = c.bits;
        d["v"] = hex64(c.value());
      }
      String s = first ? "" : ",";
      serializeJson(d, s);
      if (full && c.rawLen) {
        s.remove(s.length() - 1);
        s.reserve(s.length() + c.rawLen * 5 + 16);
        s += ",\"raw\":\"";
        uint16_t buf[32];
        for (uint16_t k = 0; k < c.rawLen; k += 32) {
          const uint16_t n = min(32, c.rawLen - k);
          store.readRaw(e.sector, k, buf, n);
          for (uint16_t j = 0; j < n; j++) {
            if (k + j) s += ' ';
            s += buf[j];
          }
        }
        s += "\"}";
      }
      return s;
    }
    *id = MAX_ID + 1;
    return "]" + tail;
  };
}

static void sendCodes(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  sendParts(req, codeParts("{\"rev\":" + String(store.rev) + ",\"codes\":", "}", false));
}

static void netJson(JsonObject nw, bool secrets) {
  nw["ssid1"] = net.ssid1;
  nw["ssid2"] = net.ssid2;
  nw["host"] = net.mqttHost;
  nw["port"] = net.mqttPort;
  nw["user"] = net.mqttUser;
  if (secrets) {
    nw["pass1"] = net.pass1;
    nw["pass2"] = net.pass2;
    nw["mqttPass"] = net.mqttPass;
  } else {
    nw["hasPass1"] = net.pass1[0] != 0;
    nw["hasPass2"] = net.pass2[0] != 0;
    nw["hasMqttPass"] = net.mqttPass[0] != 0;
  }
}

static void sendConfig(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(1024);
  d["id"] = gBase;
  d["name"] = cfg.gname;
  d["groom"] = cfg.groom;
  netJson(d.createNestedObject("net"), false);
  req->send(200, "application/json", jsonStr(d));
}

// Body-Puffer für POST mit JSON. Die Bibliothek gibt _tempObject mit free() frei, daher malloc/free
static void bodyCollect(AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total) {
  if (total == 0 || total > 6144 || index + len > total) return;
  if (index == 0) {
    if (req->_tempObject) free(req->_tempObject);
    req->_tempObject = malloc(total + 1);
  }
  if (!req->_tempObject) return;
  memcpy((uint8_t *)req->_tempObject + index, data, len);
  if (index + len >= total) ((char *)req->_tempObject)[total] = 0;
}
static String takeBody(AsyncWebServerRequest *req) {
  String s = req->_tempObject ? String((char *)req->_tempObject) : String();
  if (req->_tempObject) free(req->_tempObject);
  req->_tempObject = nullptr;
  return s;
}

static void jsonName(JsonVariantConst v, char *dst, size_t n) {
  if (v.is<const char *>()) copyStr(dst, n, cleanName(v.as<const char *>()));
}

static void applyConfigJson(JsonObjectConst d) {
  const String room = cfg.groom;
  jsonName(d["name"], cfg.gname, sizeof(cfg.gname));
  jsonName(d["groom"], cfg.groom, sizeof(cfg.groom));
  if (room != cfg.groom)  // Geräte ohne eigenen Raum ziehen mit um
    for (uint8_t i = 0; i < store.cnt; i++) setGone(store.e[i].id, true);
  cfgDirty = true;
  pubStep = 1;
}

static void applyConfig(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(512);
  if (deserializeJson(d, body)) return sendErr(req, 400, "body");
  applyConfigJson(d.as<JsonObjectConst>());
  sendOk(req);
}

static void applyNetJson(JsonObjectConst d) {
  auto wifi = [&](const char *ks, const char *kp, char *ssid, char *pass) {
    if (d.containsKey(ks)) {
      const String s = d[ks].as<String>();
      if (s != String(ssid)) pass[0] = 0;  // neues WLAN ohne Passwort: altes nicht übernehmen
      copyStr(ssid, 33, s);
    }
    const String p = d[kp] | "";
    if (p.length()) copyStr(pass, 65, p);
  };
  wifi("ssid1", "pass1", net.ssid1, net.pass1);
  wifi("ssid2", "pass2", net.ssid2, net.pass2);
  if (d.containsKey("host")) copyStr(net.mqttHost, sizeof(net.mqttHost), d["host"].as<String>());
  if (d.containsKey("port")) {
    const int p = d["port"].as<int>();
    net.mqttPort = (p < 1 || p > 65535) ? 1883 : p;
  }
  if (d.containsKey("user")) copyStr(net.mqttUser, sizeof(net.mqttUser), d["user"].as<String>());
  const String mp = d["mqttPass"] | "";
  if (mp.length()) copyStr(net.mqttPass, sizeof(net.mqttPass), mp);
}

static void applyNetwork(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(1024);
  if (deserializeJson(d, body)) return sendErr(req, 400, "body");
  const NetCfg before = net;
  applyNetJson(d.as<JsonObjectConst>());
  saveNet();
  sendOk(req);
  if (memcmp(&before, &net, sizeof(net))) scheduleRestart();
}

static void applyPassword(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  DynamicJsonDocument d(256);
  if (deserializeJson(d, body)) return sendErr(req, 400, "body");
  const String pw = d["pw"] | "";
  if (pw.length() == 0) {
    auth.enabled = 0;
  } else if (pw.length() < 8) {
    return sendErr(req, 400, "short");
  } else {
    if (os_get_random(auth.salt, sizeof(auth.salt)) != 0) return sendErr(req, 500, "rand");
    xhPwHash(pw, auth.salt, auth.hash);
    auth.enabled = 1;
  }
  EEPROM.put(AUTH_OFF, auth);
  EEPROM.commit();
  sendOk(req);
}

// ---------------------------------------------------------------- Befehle
static bool nameTaken(uint8_t grp, const char *cmd, uint16_t except) {
  Code c;
  for (uint8_t i = 0; i < store.cnt; i++)
    if (store.e[i].grp == grp && store.e[i].id != except && store.readHead(store.e[i].sector, c) && !strcasecmp(c.cmd, cmd)) return true;
  return false;
}

// Gerät mit diesem Namen: Kennung, Schreibweise und Raum übernehmen. Sonst ein neues
static uint8_t groupFor(char *dev, char *room) {
  const uint8_t g = store.findDev(dev);
  Code c;
  if (!g || !store.readHead(store.e[store.newest(g)].sector, c)) return store.freeGrp(cfg.lastGrp);
  memcpy(dev, c.dev, NAME_LEN);
  memcpy(room, c.room, ROOM_LEN);
  return g;
}

// Body: {"id":0,"d":"Gerät","room":"Raum","c":"Befehl","r":1,"got":true}. id 0 = neu, got = das gelernte Signal
// verwenden. room zählt nur, wenn es das Gerät noch nicht gibt
static void applyCode(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  if (edit.on || importing() || syncDirty) return sendErr(req, 503, "busy");
  DynamicJsonDocument d(512);
  if (deserializeJson(d, body)) return sendErr(req, 400, "body");
  const int id = d["id"] | 0;
  edit.useGot = d["got"] | false;
  if (!storeOk) return sendErr(req, 400, "flash");
  if (id ? store.find(id) < 0 : !edit.useGot) return sendErr(req, 400, "id");
  if (edit.useGot && learn != L_GOT) return sendErr(req, 400, "learn");
  if (!id && store.cnt >= MAX_CODES) return sendErr(req, 400, "full");
  jsonName(d["d"], edit.dev, sizeof(edit.dev));
  jsonName(d["c"], edit.cmd, sizeof(edit.cmd));
  if (!d["d"].is<const char *>() || !d["c"].is<const char *>() || !edit.dev[0] || !edit.cmd[0]) return sendErr(req, 400, "name");
  memset(edit.room, 0, sizeof(edit.room));
  jsonName(d["room"], edit.room, sizeof(edit.room));
  edit.grp = groupFor(edit.dev, edit.room);
  if (nameTaken(edit.grp, edit.cmd, id)) return sendErr(req, 409, "dup");
  edit.id = id;
  edit.rep = constrain(d["r"] | 1, 1, 3);
  edit.onlyDev = false;
  saveFailed = false;
  edit.on = true;
  sendOk(req);
}

// Name und Raum eines Geräts für alle seine Befehle ändern: {"g":1,"d":"Name","room":"Raum"}
static void applyDevice(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  if (edit.on || importing() || syncDirty) return sendErr(req, 503, "busy");
  DynamicJsonDocument d(512);
  if (deserializeJson(d, body)) return sendErr(req, 400, "body");
  const int g = d["g"] | 0, i = g >= 1 && g <= MAX_GRP ? store.newest(g) : -1;
  Code c;
  if (i < 0 || !store.readHead(store.e[i].sector, c)) return sendErr(req, 400, "id");
  memcpy(edit.dev, c.dev, NAME_LEN);
  memcpy(edit.room, c.room, ROOM_LEN);
  jsonName(d["d"], edit.dev, sizeof(edit.dev));
  jsonName(d["room"], edit.room, sizeof(edit.room));
  if (!edit.dev[0]) return sendErr(req, 400, "name");
  const uint8_t other = store.findDev(edit.dev);
  if (other && other != g) return sendErr(req, 409, "dupdev");
  edit.id = c.id;
  edit.grp = g;
  edit.useGot = false;
  edit.onlyDev = true;
  saveFailed = false;
  edit.on = true;
  sendOk(req);
}

// ---------------------------------------------------------------- Export / Import
// Zugangsdaten sind verschlüsselt, die IR-Befehle stehen als Liste daneben. Sie wären zusammen zu groß für den Speicher
static void applyExport(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument in(512);
  if (deserializeJson(in, body)) return sendErr(req, 400, "body");
  const bool secrets = in["secrets"] | false;
  const String pass = in["pass"] | "";
  if (secrets && pass.length() < 8) return sendErr(req, 400, "pass");
  String plain;
  {
    DynamicJsonDocument d(1024);
    d["name"] = cfg.gname;
    d["groom"] = cfg.groom;
    if (secrets) netJson(d.createNestedObject("net"), true);
    plain = jsonStr(d);
  }
  String head = String("{\"format\":\"") + EXPORT_FORMAT + "\",\"version\":1,\"encrypted\":";
  if (!secrets) {
    head += "false,\"config\":" + plain;
  } else {
    String s, iv, dt, mc;
    if (!sealConfig(pass, (const uint8_t *)plain.c_str(), plain.length(), s, iv, dt, mc)) return sendErr(req, 500, "crypto");
    head += String("true,\"kdf\":\"PBKDF2-HMAC-SHA256\",\"iter\":") + KDF_ITER + ",\"salt\":\"" + s + "\",\"iv\":\"" + iv + "\",\"data\":\"" + dt +
            "\",\"mac\":\"" + mc + "\"";
  }
  sendParts(req, codeParts(head + ",\"plan\":" + xhPlanJson(planNewPending ? planNew : plan) + ",\"codes\":", "}", true));
}

// Die Sicherungsdatei kann größer sein als der Arbeitsspeicher und wird deshalb im Flash abgelegt
static AsyncWebServerRequest *stageReq = nullptr;
static uint32_t stageLen = 0;
static bool stageOk = false;
static uint8_t impSeen[MAX_ID / 8 + 1];
static XhPlan impPlan;  // Zeitplan aus der Sicherung, gilt sobald alle Befehle eingelesen sind

struct StageReader {
  uint32_t at, end;
  uint8_t buf[64];
  uint32_t have = 0xFFFFFFFF;
  int read() {
    if (at >= end) return -1;
    const uint32_t b = at & ~63UL;
    if (b != have) {
      if (!ESP.flashRead(STAGE_ADDR + b, buf, sizeof(buf))) return -1;
      have = b;
    }
    return buf[at++ - b];
  }
  size_t readBytes(char *p, size_t n) {
    size_t k = 0;
    for (int c; k < n && (c = read()) >= 0; k++) p[k] = (char)c;
    return k;
  }
};

static void stageBody(AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total) {
  if (index == 0) {
    if (stageReq || importing() || !storeOk || !total || total > STAGE_SIZE || !xhAuthOk(req, auth)) return;
    stageReq = req;
    stageLen = total;
    stageOk = true;
    req->onDisconnect([req]() {
      if (stageReq == req) stageReq = nullptr;
    });
  }
  if (stageReq != req || !stageOk) return;
  for (uint32_t s = (index + SECTOR - 1) / SECTOR; s * SECTOR < index + len; s++)
    stageOk &= ESP.flashEraseSector(STAGE_ADDR / SECTOR + s);
  stageOk &= ESP.flashWrite(STAGE_ADDR + index, data, len);
}

// Sucht "codes": [ und liefert die Stelle dahinter, 0 = keine Befehle in der Datei
static uint32_t findCodes() {
  static const char key[] = "\"codes\"";
  StageReader r{0, stageLen};
  uint8_t k = 0;
  for (int c; (c = r.read()) >= 0;) {
    if (k == sizeof(key) - 1) {
      if (c == '[') return r.at;
      if (c != ':' && c != ' ' && c != '\n' && c != '\r' && c != '\t') return 0;
      continue;
    }
    k = c == key[k] ? k + 1 : c == '"' ? 1 : 0;
  }
  return 0;
}

static void applyImport(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  const bool mine = stageReq == req && stageOk;
  if (stageReq == req) stageReq = nullptr;
  if (busyChecking(req)) return;
  if (!mine || edit.on || syncDirty) return sendErr(req, 503, "busy");
  StaticJsonDocument<256> filter;
  for (const char *k : {"format", "encrypted", "salt", "iv", "data", "mac", "pass", "config", "plan"}) filter[k] = true;
  DynamicJsonDocument d(6144);
  StageReader r{0, stageLen};
  if (deserializeJson(d, r, DeserializationOption::Filter(filter)) || String(d["format"] | "") != EXPORT_FORMAT) return sendErr(req, 400, "format");
  DynamicJsonDocument pd(1536);
  JsonObjectConst root;
  if (d["encrypted"] | false) {
    const size_t cap = 1400;
    std::unique_ptr<uint8_t[]> buf(new (std::nothrow) uint8_t[cap]);
    size_t len = 0;
    if (!buf || !openConfig(d["pass"] | "", d["salt"] | "", d["iv"] | "", d["data"] | "", d["mac"] | "", buf.get(), cap, len)) return sendErr(req, 403, "pass");
    if (deserializeJson(pd, (const uint8_t *)buf.get(), len)) return sendErr(req, 400, "data");
    root = pd.as<JsonObjectConst>();
  } else {
    root = d["config"].as<JsonObjectConst>();
  }
  if (root.isNull()) return sendErr(req, 400, "data");
  // Eine ältere Sicherung kennt noch keinen Zeitplan. Ihre Befehle können unter derselben Kennung etwas anderes senden,
  // deshalb beginnt der Plan dann leer
  memset(&impPlan, 0, sizeof(impPlan));
  xhPlanCheck(impPlan, MAX_ID);
  if (d.containsKey("plan") && !xhPlanParse(d["plan"].as<JsonObjectConst>(), impPlan, MAX_ID)) return sendErr(req, 400, "plan");
  applyConfigJson(root);
  bool restart = false;
  if (root.containsKey("net")) {
    const NetCfg before = net;
    applyNetJson(root["net"].as<JsonObjectConst>());
    restart = memcmp(&before, &net, sizeof(net)) != 0;
    if (restart) saveNet();
  }
  memset(impSeen, 0, sizeof(impSeen));
  impAt = findCodes();
  req->send(200, "application/json", restart ? "{\"ok\":true,\"restart\":true}" : "{\"ok\":true,\"restart\":false}");
  if (restart) scheduleRestart();
}

// Ein Befehl je loop()-Durchlauf. Erst wenn die ganze Liste gelesen ist, verschwinden die Befehle, die nicht darin stehen
static void importTick() {
  if (!impAt) return;
  StageReader r{impAt, stageLen};
  int c;
  do c = r.read();
  while (c == ',' || c == ' ' || c == '\n' || c == '\r' || c == '\t');
  if (c != '{') {
    if (c == ']') {
      for (int i = store.cnt - 1; i >= 0; i--) {
        const uint16_t id = store.e[i].id;
        if (!((impSeen[id / 8] >> (id % 8)) & 1)) removeCode(id);
      }
      planDrop(impPlan, [](const XhSlot &s) { return !planFits(s); });
      setPlan(impPlan);
    }
    else saveFailed = true;
    impAt = 0;
    syncDirty = true;
    pubStep = 1;
    return;
  }
  r.at--;
  DynamicJsonDocument d(MAX_RAW * 6 + 640);
  if (d.capacity() == 0 || deserializeJson(d, r)) {
    saveFailed = true;
    impAt = 0;
    syncDirty = true;
    pubStep = 1;
    return;
  }
  impAt = r.at;
  Code n;
  memset(&n, 0, sizeof(n));
  n.id = d["id"] | 0;
  n.rep = constrain(d["r"] | 1, 1, 3);
  jsonName(d["d"], n.dev, sizeof(n.dev));
  jsonName(d["c"], n.cmd, sizeof(n.cmd));
  jsonName(d["room"], n.room, sizeof(n.room));
  n.proto = d["p"] | -1;
  n.bits = d["b"] | 0;
  n.setValue(strtoull(d["v"] | "0", nullptr, 16));
  std::unique_ptr<uint16_t[]> raw;
  if (n.proto < 0) {
    n.proto = -1;
    raw.reset(new (std::nothrow) uint16_t[MAX_RAW + 2]());
    if (raw) n.rawLen = parseRaw(d["raw"] | "", raw.get(), MAX_RAW);
  }
  const bool good = n.id >= 1 && n.id <= MAX_ID && n.dev[0] && n.cmd[0] && (n.proto < 0 ? n.rawLen > 0 : n.bits > 0 && n.bits <= 64);
  if (good && store.find(n.id) < 0 && store.cnt >= MAX_CODES) {
    // Voll: Platz schafft ein vorhandener Befehl, der nicht aus dieser Sicherung stammt
    for (uint8_t i = 0; i < store.cnt; i++) {
      const uint16_t id = store.e[i].id;
      if ((impSeen[id / 8] >> (id % 8)) & 1) continue;
      removeCode(id);
      break;
    }
  }
  if (good) {
    char room[ROOM_LEN];
    memcpy(room, n.room, ROOM_LEN);
    n.grp = groupFor(n.dev, n.room);
    memcpy(n.room, room, ROOM_LEN);  // hier zählt der Raum aus der Sicherung
    if (store.newest(n.grp) < 0) cfg.lastGrp = n.grp;
    cfgDirty = true;
  }
  if (good && storeCode(n, raw.get())) {
    impSeen[n.id / 8] |= 1 << (n.id % 8);
    if (n.id > cfg.lastId) cfg.lastId = n.id;
  } else {
    // Unlesbarer Eintrag: einen vorhandenen Befehl mit dieser Kennung behalten
    saveFailed = true;
    if (n.id >= 1 && n.id <= MAX_ID) impSeen[n.id / 8] |= 1 << (n.id % 8);
  }
}

// ---------------------------------------------------------------- Zeitschaltuhr
// next = [Schaltzeit, Tage ab heute], wd = heutiger Wochentag (0 = Montag)
static void sendPlan(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  const time_t now = time(nullptr);
  String head = xhPlanJson(plan);
  head.remove(head.length() - 1);
  if (now > 1700000000) {
    const int32_t lm = xhLocalMinute(now);
    uint8_t days = 0;
    const int i = xhPlanNext(plan, lm, days, planFits);
    head += ",\"time\":" + String((uint32_t)now) + ",\"wd\":" + String(xhWeekday(lm));
    if (i >= 0) head += ",\"next\":[" + String(i) + "," + String(days) + "]";
  }
  head += ",";
  auto step = std::make_shared<int>(0);
  auto id = std::make_shared<int>(-1);
  sendParts(req, [head, step, id]() -> String {
    if (*step == 0) {
      *step = 1;
      return head;
    }
    if (*step == 2) return String();
    const String s = planInfoPart(*id);
    if (s.length()) return s;
    *step = 2;
    return "}";
  });
}

// Speichern und Melden übernimmt loop()
static void applyPlan(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  if (importing()) return sendErr(req, 503, "busy");
  DynamicJsonDocument d(4096);
  XhPlan p = planNewPending ? planNew : plan;
  if (deserializeJson(d, body) || !xhPlanParse(d.as<JsonObjectConst>(), p, MAX_ID) || !planOk(p)) return sendErr(req, 400, "plan");
  planNew = p;
  planNewPending = true;
  sendOk(req);
}

// ---------------------------------------------------------------- Routen
static long argInt(AsyncWebServerRequest *req, const char *name, long def) {
  return req->hasParam(name) ? req->getParam(name)->value().toInt() : def;
}
static String argStr(AsyncWebServerRequest *req, const char *name) {
  return req->hasParam(name) ? req->getParam(name)->value() : String();
}
static void queued(AsyncWebServerRequest *req, bool ok) {
  if (ok) sendOk(req);
  else sendErr(req, 503, "busy");
}

static void setupWeb() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    xhSendUi(req, UI_PARTS, UI_PARTS_N);
  });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/config", HTTP_GET, sendConfig);
  server.on("/api/config", HTTP_POST, applyConfig, nullptr, bodyCollect);
  server.on("/api/network", HTTP_POST, applyNetwork, nullptr, bodyCollect);
  server.on("/api/password", HTTP_POST, applyPassword, nullptr, bodyCollect);
  server.on("/api/export", HTTP_POST, applyExport, nullptr, bodyCollect);
  server.on("/api/import", HTTP_POST, applyImport, nullptr, stageBody);
  server.on("/api/reboot", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    sendOk(req);
    scheduleRestart();
  });
  server.on("/api/factory", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    if (argStr(req, "ok") != "ja") return sendErr(req, 400, "confirm");
    sendOk(req);
    factoryPending = true;
    scheduleRestart();
  });
  server.on("/api/codes", HTTP_GET, sendCodes);
  server.on("/api/plan", HTTP_GET, sendPlan);
  server.on("/api/plan", HTTP_POST, applyPlan, nullptr, bodyCollect);
  server.on("/api/wifi", HTTP_GET, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    if (busyChecking(req)) return;
    xhWifiScanSend(req);
  });
  server.on("/api/selftest", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    if (busyChecking(req)) return;
    if (learn != L_IDLE) return sendErr(req, 503, "busy");
    selfTest = T_NONE;
    queued(req, queueCmd(OP_SELFTEST));
  });
  server.on("/api/device", HTTP_POST, applyDevice, nullptr, bodyCollect);
  server.on("/api/code", HTTP_POST, applyCode, nullptr, bodyCollect);
  server.on("/api/delete", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    const long id = argInt(req, "id", 0);
    if (store.find(id) < 0) return sendErr(req, 400, "id");
    if (importing()) return sendErr(req, 503, "busy");
    queued(req, queueCmd(OP_DEL, id));
  });
  // n = 1 bis 3 sendet abweichend von der Einstellung so oft
  server.on("/api/send", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    const long id = argInt(req, "id", 0);
    if (store.find(id) < 0) return sendErr(req, 400, "id");
    queued(req, queueCmd(OP_SEND, id, constrain(argInt(req, "n", 0), 0, 3)));
  });
  // a = start, stop oder test (das gelernte Signal einmal senden)
  server.on("/api/learn", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    const String a = argStr(req, "a");
    if (a == "start") queued(req, queueCmd(OP_LEARN));
    else if (a == "stop") queued(req, queueCmd(OP_LEARNSTOP));
    else if (a == "test" && learn == L_GOT) queued(req, queueCmd(OP_TEST));
    else sendErr(req, 400, "a");
  });

  server.on("/api/update/check", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    updCheckReq = true;
    sendOk(req);
  });
  server.on("/api/update/info", HTTP_GET, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    req->send(200, "application/json",
              String("{\"cur\":\"") + FW_VERSION + "\",\"latest\":\"" + updLatest + "\",\"avail\":" + (updAvail ? "true" : "false") +
                  ",\"st\":\"" + updState + "\",\"url\":\"" + updUrl + "\",\"err\":\"" + updErr + "\"}");
  });
  xhUpdateRoute(server, [](AsyncWebServerRequest *req, bool antworten) {
    const bool ok = xhAuthOk(req, auth);
    if (!ok && antworten) xhAuthChallenge(req);
    return ok;
  }, scheduleRestart);
  server.onNotFound([](AsyncWebServerRequest *req) { req->send(404, "text/plain", "Not found"); });
  server.begin();
}
