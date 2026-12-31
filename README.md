# xtreme house IR Bridge

**English** · [Deutsch](README.de.md)

![xtreme house](brand/logo.png)

Custom firmware for a Wemos D1 mini (ESP8266) with an IR receiver and an IR LED: learn commands from remote controls, store them and send them from Home Assistant. The other way round, stored buttons of the real remote can control lights, dimmers and shutters.
Web interface, update and backup come from [xtreme-house-core](https://github.com/dr-apple/xtreme-house-core) and look the same on all xtreme house modules.

> **Status 0.2.0.** Learning, receiving, sending, timer, backup and the registration in Home Assistant are tested on the device. Raw signals (e.g. air conditioners) have only been checked on a computer so far. For the IR proxy (from 0.2.0), receiving is tested on the device, sending from Home Assistant not yet with a target device.

## Features

- **Up to 64 commands**, each with a device name and a command name, e.g. “Christmas candles” and “Power”
- **Learn, test, rename, learn again and delete** in the web interface
- **Send 1×, 2× or 3×**, set per command
- **IR proxy for Home Assistant** (from 0.2.0): the bridge is also an IR transmitter and receiver of the `infrared` platform, which other integrations can use. Needs Home Assistant 2026.6 or later and the [xtreme house](https://github.com/dr-apple/xtreme-house-integration) integration 0.1.61 or later
- **Always listening:** stored buttons of the remote report to Home Assistant, short and long
- Common protocols (NEC, Samsung, Sony, RC5, RC6, LG, JVC, Panasonic, Denon, Sharp) are recognised, everything else is stored as a raw signal
- **Grouped by device:** every device has its room and appears that way in Home Assistant too. From two devices on they can be folded
- **Timer:** up to 16 switching times send a command, even without Home Assistant, see [Timer](#timer)
- **Wi-Fi search** in the network settings
- Web interface in German and English, light and dark, optional password
- Reachable in the network by its device name, e.g. `http://kitchen-light.local`, without a name at `http://xhir-<id>.local` (from 0.1.3)
- Backup including all commands, credentials encrypted

## Screenshots

![Commands](docs/images/web-befehle.jpg)

![Schedule](docs/images/web-zeitplan.jpg)

![Wi-Fi search](docs/images/web-wlan-suche.jpg)

![Status](docs/images/web-status.jpg)

## Wiring

![Wiring](docs/images/wiring.svg)

| Part | Connection |
|---|---|
| Wemos D1 mini, 4 MB flash | |
| KY-022 (IR receiver) | `S` to D2, `+` to **3V3**, `−` to GND |
| IR LED 940 nm | through 47 Ω to 5V, other side to the collector |
| NPN transistor, e.g. 2N2222 or BC337 | base through 470 Ω to D1, emitter to GND |

The transistor pinout depends on the type (flat side towards you, legs down, left to right):

| Type | Left | Middle | Right |
|---|---|---|---|
| BC337, P2N2222A | C | B | E |
| PN2222A, KSP2222A | E | B | C |

With C and E swapped the LED still sends, but only with a very short range.

**Without a transistor** it also works for a first try: D1 → 220 Ω → long leg of the LED, short leg to GND. The range is then only about one metre. Never connect the LED without a resistor.

The receiver does not listen while sending, so both may sit next to each other.

## Installation

Flash in the browser with the [web installer](https://dr-apple.github.io/xtreme-house-ir-bridge/) (Chrome or Edge) or on the command line:

```bash
esptool --chip esp8266 write_flash 0x0 xhir.bin
```

1. Without Wi-Fi the device opens the open setup network `XHIR-Setup` (no password) after 30 s.
2. Open `http://192.168.4.1` and choose your network with *Search Wi-Fi* under *Settings → Network*, then enter password and MQTT.

Later updates run through the web interface or in Home Assistant with the [xtreme house](https://github.com/dr-apple/xtreme-house-integration) integration from 0.1.48. Stored commands are kept.

**Reset Wi-Fi:** Switch the power off and on five times in a row (each under 10 s). Only the Wi-Fi data is deleted.

**Wi-Fi not found again:** if the module has not found its way back to the Wi-Fi for 10 minutes, it restarts by itself. It waits while someone is connected to the setup network (from 0.1.1).

**LED:** off = everything is fine, fast blinking = no Wi-Fi, slow blinking = no MQTT, permanently on = waiting while learning, short flash = signal received or sent.

## Learning commands

1. *Commands → Learn new command*.
2. Point the remote at the receiver from 5 to 20 cm away and press the button briefly.
3. Check with *Test*, choose an existing device or create a new one with name and room, name the command, *Save*.

Name and room can be changed for all commands of a device under *Edit device*. Devices without their own room get the room of the IR Bridge.

For buttons that toggle (one button for on and off) choose 1×. Some devices otherwise read 2× as on and off again.

Air conditioners send all settings at once with every button press. A learned command therefore always sets exactly that state.

**Sending does not work?** *Status → Check transmitter LED* sends a test signal and listens with its own receiver. This shows whether LED and transistor work.

## Timer

From 0.1.2 there is a *Schedule* tab with up to 16 switching times. Each one has a time, weekdays and a learned command. Single times or the whole timer can be paused.

- The plan is stored in the device and runs without Home Assistant, MQTT and Wi-Fi. Daylight saving time is handled automatically
- The time comes from the network. After a power cut the plan only continues once the device has fetched it. Missed times are not made up for
- If you delete a command, its switching times are deleted too
- IR has no feedback: the bridge does not know whether the device received the signal. If a button toggles on and off, separate commands for on and off are safer
- In Home Assistant: switch *Zeitschaltuhr* and sensor *Nächste Schaltung*. The plan can be edited there with the [xtreme house integration](https://github.com/dr-apple/xtreme-house-integration) from 0.1.54: open the device → *Visit*

## Home Assistant

The IR Bridge registers through MQTT discovery. Every learned device, e.g. “Christmas candles”, appears as its own device with its room and is connected to the bridge. Each command has:

| Entity | Purpose |
|---|---|
| Button “Christmas candles Power” | sends the command |
| Sensor “Power Empfang” | on while the button on the remote is held |
| Events “Power Einzel” and “Power Lang” | short press, long press (from 0.8 s) |

With the [xtreme house](https://github.com/dr-apple/xtreme-house-integration) integration from 0.1.48 every stored button can be assigned to a relay, dimmer or shutter like a wall button. The other way round, a button on the input module can send an IR command. So far the assignment has only been checked with automated tests, not on the device.

| Topic | Content |
|---|---|
| `xhir_<id>/ch01/set` | `PRESS` sends as configured, `1` to `3` exactly that often |
| `xhir_<id>/ch01/state` | `ON` while the button is held |
| `xhir_<id>/ch01/event/<gesture>` | `single`, `long` |
| `xhir_<id>/event` | all gestures as JSON |
| `xhir_<id>/availability` | `online` or `offline` |

The number of a command stays the same when renaming. Deleted numbers are only reused after all 99 have been assigned.

## Backup

The backup contains the settings, all commands and the schedule. An import restores exactly that state: commands that are not in the file are deleted. A backup made before 0.1.2 has no schedule, so the schedule is empty afterwards.

## HTTP API

| Endpoint | Method | Purpose |
|---|---|---|
| `/api/state` | GET | state, learning, last received |
| `/api/codes` | GET | all commands |
| `/api/plan` | GET, POST | schedule |
| `/api/send?id=1` | POST | send, optional `n=1…3` |
| `/api/learn?a=start` | POST | `start`, `stop`, `test` |
| `/api/code` | POST | save: `{"id":0,"d":"Device","room":"Room","c":"Command","r":1,"got":true}` |
| `/api/device` | POST | name and room of a device: `{"g":1,"d":"Device","room":"Room"}` |
| `/api/delete?id=1` | POST | delete |
| `/api/config`, `/api/network` | GET / POST, POST | name and room, Wi-Fi and MQTT |
| `/api/export`, `/api/import` | POST | backup |
| `/api/update?md5=…` | POST | upload firmware, the checksum is optional |
| `/api/reboot`, `/api/factory?ok=ja` | POST | restart, factory reset |

## Development

- `pio run -e release` builds the firmware for distribution, it never contains credentials.
- `pio run -e local` takes initial values from `src/secrets.h` (template: `src/secrets.h.example`). Do not pass this build on.
- Check the logic on a computer: `c++ -std=c++17 test/test_logic.cpp -o t && ./t`, same for `test/test_wifi.cpp`.

## License

Free for private use, commercial use only with permission. See [LICENSE](LICENSE). The logo is excluded.
