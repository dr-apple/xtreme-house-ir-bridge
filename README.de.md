# xtreme house IR Bridge

[English](README.md) · **Deutsch**

![xtreme house](brand/logo.png)

Eigene Firmware für einen Wemos D1 mini (ESP8266) mit IR-Empfänger und IR-Sendediode: Befehle von Fernbedienungen lernen, speichern und aus Home Assistant senden. Gespeicherte Tasten der echten Fernbedienung können umgekehrt Licht, Dimmer und Rollläden steuern.
Weboberfläche, Update und Sicherung stammen aus [xtreme-house-core](https://github.com/dr-apple/xtreme-house-core) und sehen aus wie bei allen xtreme-house-Modulen.

> **Stand 0.2.0.** Anlernen, Empfangen, Senden, Zeitschaltuhr, Sicherung und die Anmeldung in Home Assistant sind am Gerät getestet. Rohsignale (z. B. Klimaanlagen) sind bisher nur am Rechner geprüft. Beim IR-Proxy (ab 0.2.0) ist der Empfang am Gerät getestet, das Senden aus Home Assistant noch nicht mit einem Zielgerät.

## Funktionen

- **IR-Proxy für Home Assistant** (ab 0.2.0): Die Bridge ist zusätzlich IR-Sender und IR-Empfänger der Plattform `infrared`, die andere Integrationen nutzen können. Nötig sind Home Assistant ab 2026.6 und die Integration [xtreme house](https://github.com/dr-apple/xtreme-house-integration) ab 0.1.61
- **Bis zu 64 Befehle**, jeder mit Gerätename und Befehlsname, z. B. „Weihnachtsbaumkerzen“ und „Power“
- **Anlernen, Testen, Umbenennen, Neu anlernen und Löschen** in der Weboberfläche
- **1×, 2× oder 3× senden**, je Befehl einstellbar
- **Dauerempfang:** Gespeicherte Tasten der Fernbedienung melden sich bei Home Assistant, kurz und lang
- Verbreitete Protokolle (NEC, Samsung, Sony, RC5, RC6, LG, JVC, Panasonic, Denon, Sharp) werden erkannt, alles andere wird als Rohsignal gespeichert
- **Nach Geräten gruppiert:** Jedes Gerät hat seinen Raum und erscheint so auch in Home Assistant. Ab zwei Geräten sind sie aufklappbar
- **Zeitschaltuhr:** bis zu 16 Schaltzeiten senden einen Befehl, auch ohne Home Assistant, siehe [Zeitschaltuhr](#zeitschaltuhr)
- **WLAN-Suche** in den Netzwerk-Einstellungen
- Weboberfläche auf Deutsch und Englisch, hell und dunkel, optional mit Passwort
- Im Netzwerk unter dem Gerätenamen erreichbar, z. B. `http://kueche-licht.local`, ohne Namen unter `http://xhir-<id>.local` (ab 0.1.3)
- Sicherung mit allen Befehlen, Zugangsdaten verschlüsselt

## Bilder

![Befehle](docs/images/web-befehle.jpg)

![Zeitplan](docs/images/web-zeitplan.jpg)

![WLAN-Suche](docs/images/web-wlan-suche.jpg)

![Status](docs/images/web-status.jpg)

## Aufbau

![Schaltplan](docs/images/schaltplan.svg)

| Bauteil | Anschluss |
|---|---|
| Wemos D1 mini, 4 MB Flash | |
| KY-022 (IR-Empfänger) | `S` an D2, `+` an **3V3**, `−` an GND |
| IR-Sendediode 940 nm | über 47 Ω an 5V, andere Seite an den Kollektor |
| NPN-Transistor, z. B. 2N2222 oder BC337 | Basis über 470 Ω an D1, Emitter an GND |

Die Beine des Transistors liegen je nach Typ verschieden (flache Seite zu dir, Beine nach unten, von links nach rechts):

| Typ | Links | Mitte | Rechts |
|---|---|---|---|
| BC337, P2N2222A | C | B | E |
| PN2222A, KSP2222A | E | B | C |

Sind C und E vertauscht, sendet die Diode auch, aber nur mit sehr kurzer Reichweite.

**Ohne Transistor** geht es zum Ausprobieren auch: D1 → 220 Ω → langes Bein der Diode, kurzes Bein an GND. Die Reichweite liegt dann nur bei etwa einem Meter. Die Diode nie ohne Widerstand anschließen.

Der Empfänger hört während des Sendens nicht mit, deshalb dürfen beide nebeneinander sitzen.

## Installation

Flashen im Browser mit dem [Webinstaller](https://dr-apple.github.io/xtreme-house-ir-bridge/) (Chrome oder Edge) oder auf der Kommandozeile:

```bash
esptool --chip esp8266 write_flash 0x0 xhir.bin
```

1. Ohne WLAN öffnet das Gerät nach 30 s das offene Setup-Netz `XHIR-Setup` (ohne Passwort).
2. `http://192.168.4.1` öffnen und unter *Einstellungen → Netzwerk* mit *WLAN suchen* dein Netz auswählen, Passwort und MQTT eintragen.

Spätere Updates laufen über die Weboberfläche oder in Home Assistant mit der Integration [xtreme house](https://github.com/dr-apple/xtreme-house-integration) ab 0.1.48. Gespeicherte Befehle bleiben dabei erhalten.

**WLAN zurücksetzen:** Fünfmal kurz hintereinander den Strom aus- und einschalten (jeweils unter 10 s). Nur die WLAN-Daten werden gelöscht.

**WLAN nicht wiedergefunden:** Findet das Modul 10 Minuten lang nicht ins WLAN zurück, startet es von selbst neu. Ist jemand mit dem Setup-Netz verbunden, wartet es (ab 0.1.1).

**LED:** aus = alles in Ordnung, schnelles Blinken = kein WLAN, langsames Blinken = kein MQTT, dauerhaft an = wartet beim Anlernen, kurzes Aufblitzen = Signal empfangen oder gesendet.

## Befehle anlernen

1. *Befehle → Neuen Befehl anlernen*.
2. Fernbedienung aus 5 bis 20 cm Abstand auf den Empfänger richten und die Taste kurz drücken.
3. Mit *Testen* prüfen, ein vorhandenes Gerät auswählen oder ein neues mit Name und Raum anlegen, den Befehl benennen, *Speichern*.

Name und Raum lassen sich unter *Gerät bearbeiten* für alle Befehle des Geräts ändern. Geräte ohne eigenen Raum bekommen den Raum der IR Bridge.

Bei Tasten, die umschalten (ein Knopf für An und Aus), die Einstellung 1× wählen. Manche Geräte werten 2× sonst als An und gleich wieder Aus.

Klimaanlagen schicken mit jedem Tastendruck alle Einstellungen auf einmal. Ein gelernter Befehl stellt deshalb immer genau diesen Zustand her.

**Senden klappt nicht?** Unter *Status → Sendediode prüfen* sendet die IR Bridge ein Testsignal und hört mit dem eigenen Empfänger mit. So zeigt sich, ob Diode und Transistor arbeiten.

## Zeitschaltuhr

Ab 0.1.2 gibt es den Reiter *Zeitplan* mit bis zu 16 Schaltzeiten. Jede hat eine Uhrzeit, Wochentage und einen angelernten Befehl. Einzelne Zeiten oder die ganze Zeitschaltuhr lassen sich pausieren.

- Der Plan liegt im Gerät und läuft auch ohne Home Assistant, MQTT und WLAN. Sommer- und Winterzeit stellt es selbst um
- Die Uhrzeit kommt aus dem Netz. Nach einem Stromausfall läuft der Plan erst weiter, wenn das Gerät sie einmal geholt hat. Verpasstes holt es nicht nach
- Löschst du einen Befehl, verschwinden auch seine Schaltzeiten
- IR hat keine Rückmeldung: Die Bridge weiß nicht, ob das Signal angekommen ist. Schaltet eine Taste abwechselnd an und aus, sind getrennte Befehle für An und Aus sicherer
- In Home Assistant: Schalter *Zeitschaltuhr* und Sensor *Nächste Schaltung*. Bearbeiten lässt sich der Plan dort mit der [xtreme-house-Integration](https://github.com/dr-apple/xtreme-house-integration) ab 0.1.54: Gerät öffnen → *Besuchen*

## Home Assistant

Die IR Bridge meldet sich über MQTT-Discovery an. Jedes angelernte Gerät, z. B. „Weihnachtsbaumkerzen“, erscheint als eigenes Gerät mit seinem Raum und ist mit der Bridge verbunden. Je Befehl gibt es:

| Entität | Zweck |
|---|---|
| Knopf „Weihnachtsbaumkerzen Power“ | sendet den Befehl |
| Sensor „Power Empfang“ | an, solange die Taste der Fernbedienung gehalten wird |
| Ereignisse „Power Einzel“ und „Power Lang“ | kurzer Druck, langer Druck (ab 0,8 s) |

Mit der Integration [xtreme house](https://github.com/dr-apple/xtreme-house-integration) ab 0.1.48 lässt sich jede gespeicherte Taste wie ein Taster einem Relais, Dimmer oder Rollladen zuordnen. Umgekehrt kann ein Taster am Eingangsmodul einen IR-Befehl senden. Die Zuordnung ist bisher nur mit automatischen Tests geprüft, nicht am Gerät.

| Topic | Inhalt |
|---|---|
| `xhir_<id>/ch01/set` | `PRESS` sendet wie eingestellt, `1` bis `3` genau so oft |
| `xhir_<id>/ch01/state` | `ON`, solange die Taste gehalten wird |
| `xhir_<id>/ch01/event/<geste>` | `single`, `long` |
| `xhir_<id>/event` | alle Gesten als JSON |
| `xhir_<id>/availability` | `online` oder `offline` |

Die Nummer eines Befehls bleibt beim Umbenennen gleich. Gelöschte Nummern werden erst wieder vergeben, wenn alle 99 durch sind.

## Sicherung

Die Sicherung enthält die Einstellungen, alle Befehle und den Zeitplan. Ein Import stellt genau diesen Stand her: Befehle, die nicht in der Datei stehen, werden gelöscht. Eine Sicherung von vor 0.1.2 enthält keinen Zeitplan, er ist danach leer.

## HTTP-API

| Endpunkt | Methode | Zweck |
|---|---|---|
| `/api/state` | GET | Zustand, Anlernen, zuletzt empfangen |
| `/api/codes` | GET | alle Befehle |
| `/api/plan` | GET, POST | Zeitplan |
| `/api/send?id=1` | POST | senden, optional `n=1…3` |
| `/api/learn?a=start` | POST | `start`, `stop`, `test` |
| `/api/code` | POST | speichern: `{"id":0,"d":"Gerät","room":"Raum","c":"Befehl","r":1,"got":true}` |
| `/api/device` | POST | Name und Raum eines Geräts: `{"g":1,"d":"Gerät","room":"Raum"}` |
| `/api/delete?id=1` | POST | löschen |
| `/api/config`, `/api/network` | GET / POST, POST | Name und Raum, WLAN und MQTT |
| `/api/export`, `/api/import` | POST | Sicherung |
| `/api/update?md5=…` | POST | Firmware hochladen, die Prüfsumme ist optional |
| `/api/reboot`, `/api/factory?ok=ja` | POST | Neustart, Werkseinstellungen |

## Entwicklung

- `pio run -e release` baut die Firmware zum Verteilen, sie enthält nie Zugangsdaten.
- `pio run -e local` übernimmt Startwerte aus `src/secrets.h` (Vorlage: `src/secrets.h.example`). Diesen Bau nicht weitergeben.
- Logik am Rechner prüfen: `c++ -std=c++17 test/test_logic.cpp -o t && ./t`, ebenso `test/test_wifi.cpp`.

## Lizenz

Privat frei nutzbar, kommerzielle Nutzung nur mit Zustimmung. Siehe [LICENSE](LICENSE). Das Logo ist davon ausgenommen.
