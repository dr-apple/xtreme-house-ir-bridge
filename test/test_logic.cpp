// c++ -std=c++17 -fsanitize=address,undefined test/test_logic.cpp -o t && ./t
#include "../src/logic.h"
#include <cstdio>
#include <string>
#include <vector>
static uint8_t flash_[Store::SECTORS * 4096];
static int writesLeft = -1, fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FEHLER Zeile %d: %s\n", __LINE__, #x); fails++; } } while (0)
static bool rd(uint32_t o, void *b, size_t n) { if (o + n > sizeof(flash_)) abort(); memcpy(b, flash_ + o, n); return true; }
static bool wr(uint32_t o, const void *b, size_t n) {
  if (o % 4 || n % 4 || o + n > sizeof(flash_)) abort();
  for (size_t i = 0; i < n; i += 4) {
    if (!writesLeft) return false;
    if (writesLeft > 0) writesLeft--;
    for (int k = 0; k < 4; k++) flash_[o + i + k] &= ((const uint8_t *)b)[i + k];
  }
  return true;
}
static bool er(uint16_t s) { if (!writesLeft) return false; if (writesLeft > 0) writesLeft--; memset(flash_ + s * 4096, 0xFF, 4096); return true; }
static Store mk() { static Store s; s = Store(); s.read = rd; s.write = wr; s.erase = er; s.load(); return s; }
static Code code(uint16_t id, const char *d, const char *c, uint64_t v) {
  Code x; memset(&x, 0, sizeof(x)); x.id = id; strcpy(x.dev, d); strcpy(x.cmd, c); x.proto = 3; x.bits = 32; x.setValue(v); x.rep = 1; x.grp = 1; return x;
}
static std::string log_;
int main() {
  memset(flash_, 0xFF, sizeof(flash_));
  Store s = mk();
  CHECK(s.cnt == 0);
  Code a = code(1, "Weihnachtsbaumkerzen", "Power", 0x1234567890ULL);
  CHECK(s.save(a, nullptr));
  uint16_t raw[MAX_RAW + 1]; for (int i = 0; i <= MAX_RAW; i++) raw[i] = 500 + (i * 37) % 1500;
  Code b = code(2, "Klima", "Aus", 0); b.proto = -1; b.rawLen = 799;
  CHECK(s.save(b, raw));
  s = mk(); CHECK(s.cnt == 2);
  Code c; CHECK(s.readHead(s.e[0].sector, c) && !strcmp(c.dev, "Weihnachtsbaumkerzen") && c.value() == 0x1234567890ULL);
  CHECK(s.match(3, 32, 0x1234567890ULL, 0x1234567890ULL, nullptr, 0) == 0);
  CHECK(s.match(3, 32, 5, 0x1234567890ULL, nullptr, 0) == 0);  // Toggle-Bit
  CHECK(s.match(3, 32, 5, 5, nullptr, 0) == -1);
  uint16_t r2[MAX_RAW]; for (int i = 0; i < 799; i++) r2[i] = raw[i] + (i % 2 ? 90 : -90);
  CHECK(s.match(-1, 0, 0, 0, r2, 799) == 1);
  r2[500] = raw[500] > 1100 ? 560 : 1690; CHECK(s.match(-1, 0, 0, 0, r2, 799) == -1);
  CHECK(s.match(-1, 0, 0, 0, raw, 797) == -1);
  // Umbenennen behält Kennung und Signal
  s.readHead(s.e[1].sector, c); strcpy(c.cmd, "Ein"); CHECK(s.save(c, raw)); s = mk();
  CHECK(s.cnt == 2 && s.readHead(s.e[1].sector, c) && !strcmp(c.cmd, "Ein") && c.id == 2 && s.match(-1, 0, 0, 0, raw, 799) == 1);
  // Stromausfall an jeder Stelle einer Änderung: alter oder neuer Stand, nie weg, der andere Befehl unberührt
  static uint8_t snap[sizeof(flash_)]; memcpy(snap, flash_, sizeof(snap));
  int alt = 0, neu = 0;
  for (int k = 0; k < 440; k++) {
    memcpy(flash_, snap, sizeof(snap)); s = mk(); s.readHead(s.e[1].sector, c); strcpy(c.cmd, "Neu");
    writesLeft = k; s.save(c, raw); writesLeft = -1; s = mk();
    CHECK(s.cnt == 2); s.readHead(s.e[1].sector, c);
    if (!strcmp(c.cmd, "Ein")) alt++; else if (!strcmp(c.cmd, "Neu")) neu++; else CHECK(false);
    CHECK(s.match(-1, 0, 0, 0, raw, 799) == 1);
    Store t = mk(); CHECK(t.cnt == 2);
  }
  CHECK(alt > 0 && neu > 0);
  // Voll, löschen, Kennungen
  memset(flash_, 0xFF, sizeof(flash_)); s = mk(); uint16_t last = 0;
  for (int i = 0; i < MAX_CODES; i++) { last = s.freeId(last); Code x = code(last, "G", "B", i); CHECK(last == i + 1 && s.save(x, nullptr)); }
  Code x = code(s.freeId(last), "G", "voll", 1); CHECK(!s.save(x, nullptr));
  for (int r = 0; r < 300; r++) { Code y = code(1 + r % 64, "G", "neu", r); CHECK(s.save(y, nullptr)); }  // Abnutzung verteilt
  s = mk(); CHECK(s.cnt == 64);
  CHECK(s.remove(64) && !s.remove(64) && s.freeId(64) == 65 && s.freeId(99) == 64);
  s = mk(); CHECK(s.cnt == 63 && s.find(64) < 0);
  flash_[s.e[0].sector * 4096 + 40] ^= 1; s = mk(); CHECK(s.cnt == 62);  // beschädigter Eintrag zählt nicht
  // Geräte: Name und Raum gelten für alle Befehle, auch nach Stromausfall mitten im Umbenennen
  memset(flash_, 0xFF, sizeof(flash_)); s = mk(); CHECK(s.freeGrp(0) == 1 && !s.findDev("TV"));
  for (int i = 1; i <= 5; i++) { Code y = code(i, i < 4 ? "TV" : "Lampe", ("B" + std::to_string(i)).c_str(), i); y.grp = i < 4 ? 1 : 2; if (i == 2) { y.proto = -1; y.rawLen = 99; } CHECK(s.save(y, raw)); }
  CHECK(s.findDev("tv") == 1 && s.findDev("Lampe") == 2 && s.freeGrp(2) == 3 && s.freeGrp(99) == 3 && s.syncNext(c) < 0);
  auto rawOf = [&](Store &t, int i) { static uint16_t b[MAX_RAW]; t.readRaw(t.e[i].sector, 0, b, t.e[i].rawLen); return b; };
  auto sync = [&](Store &t) { int n = 0; for (int i; n < 20 && (i = t.syncNext(c)) >= 0; n++) if (!t.save(c, rawOf(t, i))) break; return n; };
  memcpy(snap, flash_, sizeof(snap)); int teils = 0;
  for (int k = 0; k < 220; k++) {
    memcpy(flash_, snap, sizeof(snap)); s = mk(); s.readHead(s.e[s.newest(1)].sector, c); strcpy(c.dev, "Fernseher"); strcpy(c.room, "Bad");
    writesLeft = k; if (s.save(c, rawOf(s, s.newest(1)))) sync(s); writesLeft = -1;
    s = mk(); CHECK(s.cnt == 5); if (sync(s)) teils++;
    CHECK(s.syncNext(c) < 0); const bool neuer = s.findDev("Fernseher") == 1; CHECK(neuer != (s.findDev("TV") == 1));
    int n = 0; for (int i = 0; i < s.cnt; i++) { s.readHead(s.e[i].sector, c); CHECK(c.cmd == "B" + std::to_string(c.id)); if (c.grp == 1) { n++; CHECK(!strcmp(c.room, neuer ? "Bad" : "")); } else CHECK(!strcmp(c.dev, "Lampe") && !c.room[0]); }
    CHECK(n == 3 && s.match(-1, 0, 0, 0, raw, 99) == 1); if (k == 219) CHECK(neuer);
  }
  CHECK(teils > 0);
  // Tastendruck
  Press p; p.edge = [](uint16_t id, bool on) { log_ += (on ? "+" : "-") + std::to_string(id); };
  p.gesture = [](uint16_t, bool l) { log_ += l ? "L" : "S"; };
  auto run = [&](std::vector<std::pair<uint32_t, int>> f, uint32_t end) {
    log_ = ""; p.id = 0; size_t k = 0;
    for (uint32_t t = 0; t < end; t += 2) { while (k < f.size() && f[k].first == t) { f[k].second ? p.frame(f[k].second, t) : p.repeat(t); k++; } p.tick(t); }
    return log_;
  };
  CHECK(run({{10, 1}}, 2000) == "+1-1S");
  CHECK(run({{10, 1}, {120, 0}, {230, 0}}, 2000) == "+1-1S");
  std::vector<std::pair<uint32_t, int>> h{{10, 1}}; for (int t = 120; t < 1500; t += 110) h.push_back({t, 0});
  CHECK(run(h, 3000) == "+1L-1");
  CHECK(run({{10, 1}, {500, 1}}, 2000) == "+1-1S+1-1S");
  CHECK(run({{10, 1}, {100, 2}}, 2000) == "+1-1S+2-2S");
  CHECK(run({{10, 0}}, 1000) == "");
  CHECK(run({{10, 1}, {600, 0}}, 2000) == "+1-1S");
  // Rohdaten-Text
  uint16_t q[4]; CHECK(parseRaw("9000 4500 560", q, 4) == 3 && q[0] == 9000 && q[2] == 560);
  CHECK(!parseRaw("70000", q, 4) && !parseRaw("1 x", q, 4) && !parseRaw("1 2 3 4 5", q, 4) && !parseRaw("", q, 4));
  puts(fails ? "FEHLGESCHLAGEN" : "alle Tests bestanden");
  return fails != 0;
}
