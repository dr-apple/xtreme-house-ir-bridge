// Speicherplätze, Wiedererkennen und Tastendruck. Ohne Arduino-Abhängigkeit, damit es am Rechner testbar ist
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const uint16_t MAX_RAW = 800;   // Zeiten je Signal, reicht auch für lange Klimaanlagen-Signale
static const uint8_t MAX_CODES = 64;   // gespeicherte Befehle
static const uint8_t MAX_ID = 99;      // Kennung ch01 … ch99
static const uint8_t NAME_LEN = 33;    // 32 Byte Text
static const uint8_t ROOM_LEN = 25;
static const uint8_t MAX_GRP = 99;     // Kennung der Geräte g01 … g99
static const uint32_t CODE_MAGIC = 0x49523032;  // "IR02"

// Ein gespeicherter Befehl. Befehle mit derselben grp gehören zu einem Gerät (z. B. Fernseher), dessen Name und
// Raum in jedem davon stehen. Es gilt der zuletzt geschriebene, syncNext() gleicht die anderen an. Im Flash folgen danach rawLen Zeiten in µs (nur bei unbekanntem Protokoll)
struct Code {
  uint32_t magic, crc, seq;
  uint16_t id, rawLen;
  int16_t proto;  // decode_type_t der IR-Bibliothek, < 0 = Rohsignal
  uint16_t bits;
  uint32_t val[2];
  char dev[NAME_LEN], cmd[NAME_LEN], room[ROOM_LEN];
  uint8_t rep, grp, reserved[3];
  uint64_t value() const { return ((uint64_t)val[1] << 32) | val[0]; }
  void setValue(uint64_t v) {
    val[0] = (uint32_t)v;
    val[1] = (uint32_t)(v >> 32);
  }
};
static_assert(sizeof(Code) == 124, "Code muss 124 Byte haben");

static uint32_t crc32(uint32_t crc, const void *data, size_t n) {
  const uint8_t *p = (const uint8_t *)data;
  crc = ~crc;
  while (n--) {
    crc ^= *p++;
    for (uint8_t k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
  }
  return ~crc;
}

// Zwei Zeiten gelten als gleich, wenn sie höchstens 25 % (mindestens 120 µs) auseinanderliegen
static bool sameTime(uint16_t a, uint16_t b) {
  const uint16_t hi = a > b ? a : b, d = a > b ? a - b : b - a;
  return d <= (hi / 4 > 120 ? hi / 4 : 120);
}

// Je Befehl ein eigener Flash-Sektor. Eine Änderung schreibt immer zuerst einen neuen Sektor und macht erst danach
// den alten ungültig: fällt dazwischen der Strom aus, ist der Befehl noch da
struct Store {
  static const uint32_t SECTOR = 4096;
  static const uint16_t SECTORS = 130;
  struct Entry {
    uint16_t id, rawLen;
    uint8_t sector, grp;
    int16_t proto;
    uint16_t bits;
    uint32_t val[2];
    uint32_t seq;
  };

  // off zählt ab dem Beginn des Speicherbereichs
  bool (*read)(uint32_t off, void *buf, size_t n) = nullptr;
  bool (*write)(uint32_t off, const void *buf, size_t n) = nullptr;
  bool (*erase)(uint16_t sector) = nullptr;

  Entry e[MAX_CODES];
  uint8_t cnt = 0;
  uint32_t seq = 0, rev = 0;
  uint16_t next = 0;  // reihum schreiben, damit sich alle Sektoren gleich abnutzen
  bool used[SECTORS];

  int find(uint16_t id) const {
    for (uint8_t i = 0; i < cnt; i++)
      if (e[i].id == id) return i;
    return -1;
  }
  bool readHead(uint16_t sector, Code &c) const { return read(sector * SECTOR, &c, sizeof(c)); }
  bool readRaw(uint16_t sector, uint16_t from, uint16_t *raw, uint16_t n) const {
    return read(sector * SECTOR + sizeof(Code) + from * 2, raw, n * 2);
  }

  bool valid(uint16_t sector, Code &c) const {
    if (!readHead(sector, c) || c.magic != CODE_MAGIC) return false;
    if (!c.id || c.id > MAX_ID || c.rawLen > MAX_RAW || c.dev[NAME_LEN - 1] || c.cmd[NAME_LEN - 1] ||
        c.room[ROOM_LEN - 1] || !c.grp || c.grp > MAX_GRP)
      return false;
    uint32_t crc = headCrc(c);
    uint16_t buf[64];
    for (uint16_t k = 0; k < c.rawLen; k += 64) {
      const uint16_t n = c.rawLen - k < 64 ? c.rawLen - k : 64;
      if (!readRaw(sector, k, buf, n)) return false;
      crc = crc32(crc, buf, n * 2);
    }
    return crc == c.crc;
  }
  static uint32_t headCrc(const Code &c) { return crc32(0, &c.seq, sizeof(c) - offsetof(Code, seq)); }

  void load() {
    cnt = 0;
    seq = 0;
    memset(used, 0, sizeof(used));
    Code c;
    for (uint16_t s = 0; s < SECTORS; s++) {
      if (!valid(s, c)) continue;
      const int old = find(c.id);
      if (old >= 0) {
        if ((int32_t)(c.seq - e[old].seq) < 0) {
          drop(s);
          continue;
        }
        drop(e[old].sector);
        used[e[old].sector] = false;
      } else if (cnt == MAX_CODES) {
        continue;
      }
      set(old >= 0 ? old : cnt++, s, c);
      if (c.seq >= seq) {
        seq = c.seq;
        next = s + 1;
      }
    }
    sort();
    rev++;
  }

  // raw wird nur bei rawLen > 0 gebraucht. c.id muss gesetzt sein, magic, crc und seq setzt diese Funktion
  bool save(Code &c, const uint16_t *raw) {
    const int old = find(c.id);
    if (!c.id || c.id > MAX_ID || !c.grp || c.grp > MAX_GRP || c.rawLen > MAX_RAW || (old < 0 && cnt >= MAX_CODES)) return false;
    uint16_t s = 0;
    for (uint16_t k = 0; k <= SECTORS; k++) {
      if (k == SECTORS) return false;
      s = (next + k) % SECTORS;
      if (!used[s]) break;
    }
    next = s + 1;
    c.magic = CODE_MAGIC;
    c.seq = ++seq;
    c.crc = crc32(headCrc(c), raw, c.rawLen * 2);
    if (!erase(s)) return false;
    // Kopf zuletzt: erst mit ihm ist der Eintrag gültig
    if (c.rawLen && !write(s * SECTOR + sizeof(Code), raw, ((c.rawLen + 1) & ~1) * 2)) return false;
    Code check;
    if (!write(s * SECTOR, &c, sizeof(c)) || !valid(s, check)) return false;
    if (old >= 0) {
      drop(e[old].sector);
      used[e[old].sector] = false;
    }
    set(old >= 0 ? old : cnt++, s, c);
    sort();
    rev++;
    return true;
  }

  bool remove(uint16_t id) {
    const int i = find(id);
    if (i < 0) return false;
    drop(e[i].sector);
    used[e[i].sector] = false;
    memmove(&e[i], &e[i + 1], (cnt - i - 1) * sizeof(Entry));
    cnt--;
    rev++;
    return true;
  }

  // Nächste freie Kennung. Gelöschte werden erst nach einem ganzen Umlauf wieder vergeben, damit eine alte
  // Zuordnung in Home Assistant nicht plötzlich einen anderen Befehl meint
  uint16_t freeId(uint16_t last) const {
    for (uint16_t k = 1; k <= MAX_ID; k++) {
      const uint16_t id = (last + k - 1) % MAX_ID + 1;
      if (find(id) < 0) return id;
    }
    return 0;
  }

  // ---- Geräte
  // Der zuletzt geschriebene Befehl eines Geräts, -1 = Gerät gibt es nicht
  int newest(uint8_t grp) const {
    int n = -1;
    for (uint8_t i = 0; i < cnt; i++)
      if (e[i].grp == grp && (n < 0 || (int32_t)(e[i].seq - e[n].seq) > 0)) n = i;
    return n;
  }
  // Gerät mit diesem Namen, 0 = keins
  uint8_t findDev(const char *name) const {
    Code c;
    for (uint8_t i = 0; i < cnt; i++)
      if (newest(e[i].grp) == i && readHead(e[i].sector, c) && !strcasecmp(c.dev, name)) return c.grp;
    return 0;
  }
  uint8_t freeGrp(uint8_t last) const {
    for (uint16_t k = 1; k <= MAX_GRP; k++) {
      const uint8_t g = (last + k - 1) % MAX_GRP + 1;
      if (newest(g) < 0) return g;
    }
    return 0;
  }
  // Nächster Befehl, dessen Gerätename oder Raum veraltet ist. c enthält ihn mit den neuen Angaben, -1 = alles gleich
  int syncNext(Code &c) const {
    Code n;
    for (uint8_t i = 0; i < cnt; i++) {
      const int k = newest(e[i].grp);
      if (k == i || !readHead(e[i].sector, c) || !readHead(e[k].sector, n)) continue;
      if (!memcmp(c.dev, n.dev, NAME_LEN) && !memcmp(c.room, n.room, ROOM_LEN)) continue;
      memcpy(c.dev, n.dev, NAME_LEN);
      memcpy(c.room, n.room, ROOM_LEN);
      return i;
    }
    return -1;
  }

  // Empfangenes Signal suchen. alt: derselbe Wert mit umgeschaltetem Toggle-Bit (RC5, RC6), sonst gleich value
  int match(int16_t proto, uint16_t bits, uint64_t value, uint64_t alt, const uint16_t *raw, uint16_t rawLen) const {
    for (uint8_t i = 0; i < cnt; i++) {
      const uint64_t v = ((uint64_t)e[i].val[1] << 32) | e[i].val[0];
      if (proto >= 0) {
        if (e[i].proto == proto && e[i].bits == bits && (v == value || v == alt)) return i;
      } else if (e[i].proto < 0 && e[i].rawLen == rawLen && rawLen && sameRaw(e[i].sector, raw, rawLen)) {
        return i;
      }
    }
    return -1;
  }

 private:
  void drop(uint16_t sector) const {
    const uint32_t zero = 0;  // Bits löschen geht im Flash ohne den Sektor zu löschen
    write(sector * SECTOR, &zero, 4);
  }
  void set(uint8_t i, uint16_t s, const Code &c) {
    used[s] = true;
    e[i].id = c.id;
    e[i].rawLen = c.rawLen;
    e[i].sector = (uint8_t)s;
    e[i].grp = c.grp;
    e[i].proto = c.proto;
    e[i].bits = c.bits;
    e[i].val[0] = c.val[0];
    e[i].val[1] = c.val[1];
    e[i].seq = c.seq;
  }
  void sort() {
    for (uint8_t i = 1; i < cnt; i++)
      for (uint8_t k = i; k && e[k - 1].id > e[k].id; k--) {
        const Entry t = e[k];
        e[k] = e[k - 1];
        e[k - 1] = t;
      }
  }
  bool sameRaw(uint16_t sector, const uint16_t *raw, uint16_t n) const {
    uint16_t buf[64];
    for (uint16_t k = 0; k < n; k += 64) {
      const uint16_t m = n - k < 64 ? n - k : 64;
      if (!readRaw(sector, k, buf, m)) return false;
      for (uint16_t j = 0; j < m; j++)
        if (!sameTime(buf[j], raw[k + j])) return false;
    }
    return true;
  }
};

// Eine gehaltene Fernbedienungstaste kommt als viele Signale hintereinander. Daraus wird ein einziger Druck
struct Press {
  static const uint16_t RELEASE_MS = 250;  // so lange nichts empfangen: losgelassen
  static const uint16_t LONG_MS = 800;
  uint16_t id = 0;  // 0 = nichts gedrückt
  uint32_t start = 0, last = 0;
  bool isLong = false;
  void (*edge)(uint16_t id, bool on) = nullptr;
  void (*gesture)(uint16_t id, bool isLong) = nullptr;

  void frame(uint16_t n, uint32_t now) {
    tick(now);
    if (id && n != id) release();
    last = now;
    if (id) return;
    id = n;
    start = now;
    isLong = false;
    edge(id, true);
  }
  // Kurzes Wiederholsignal ohne eigenen Inhalt (NEC): verlängert nur einen laufenden Druck
  void repeat(uint32_t now) {
    tick(now);
    if (id) last = now;
  }
  void tick(uint32_t now) {
    if (!id) return;
    if (now - last > RELEASE_MS) return release();
    if (!isLong && now - start >= LONG_MS && last - start >= LONG_MS - RELEASE_MS) {
      isLong = true;
      gesture(id, true);
    }
  }
  void release() {
    const uint16_t n = id;
    id = 0;
    edge(n, false);
    if (!isLong) gesture(n, false);
  }
};

// "9000 4500 560" -> Zeiten. Rückgabe: Anzahl, 0 bei Fehler
static uint16_t parseRaw(const char *s, uint16_t *raw, uint16_t max) {
  uint16_t n = 0;
  while (*s) {
    if (*s == ' ') {
      s++;
      continue;
    }
    if (*s < '0' || *s > '9' || n >= max) return 0;
    uint32_t v = 0;
    while (*s >= '0' && *s <= '9') {
      v = v * 10 + (*s++ - '0');
      if (v > 65535) return 0;
    }
    raw[n++] = (uint16_t)v;
  }
  return n;
}
