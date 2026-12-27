# ESP32-S3 Recon Panel

A phone-controlled **Wi-Fi & BLE security-testing tool** built from scratch for the
**ESP32-S3**, written in C++ on the Arduino-ESP32 core (ESP-IDF 5). The board runs its
own Wi-Fi access point and serves a single-page web control panel: power it from a phone
over USB-C, join its Wi-Fi, open the panel in a browser, and run reconnaissance, attacks
and defensive detection entirely from the handset — no app, no cloud, no internet.

Everything — the raw 802.11 frame injection, the WPA2 crypto, the EAPOL handshake and
PMKID parsers, the evil-twin state machine and the rogue-AP detector — is hand-written
and covered by on-device unit tests.

> ### ⚠️ Authorized / lab use only
> This firmware is for **learning** and for security testing on networks and devices you
> **own or have explicit written permission to test**. Deauthentication, evil-twin
> cloning and credential capture against networks you do not control are illegal in most
> jurisdictions. You are responsible for how you use it. It ships with on-screen
> "authorized use only" warnings for a reason — keep them in mind.

---

## Table of contents

- [What it can do](#what-it-can-do)
- [How it works (architecture)](#how-it-works-architecture)
- [Hardware](#hardware)
- [Build & flash](#build--flash)
- [Using the panel](#using-the-panel)
- [Technical deep-dive](#technical-deep-dive)
- [Testing](#testing)
- [Project layout](#project-layout)
- [Honest limitations](#honest-limitations)
- [License](#license)

---

## What it can do

The panel is organised into eight tabs. The UI is in Russian (deliberately — the device
is a native-looking tool); this README documents each tab in English.

| Tab (UI) | Module | What it does |
|---|---|---|
| **РАЗВЕДКА** · Recon | `main.cpp` | Async Wi-Fi scanner: SSID, BSSID, channel, encryption, RSSI. Auto-refresh mode. Picks targets for every other tool. |
| **АТАКА** · Attack | `net_raw` | Raw 802.11 **deauthentication** (frame injection with tunable burst rate), **beacon spam** (flood of fake SSIDs), and a **sniffer** that counts management/data/control frames, beacons, probes and lists seen clients. |
| **ДВОЙНИК** · Evil Twin | `eviltwin` | One-button evil twin: deauth the real AP, capture its 4-way-handshake as a verification oracle, raise an **open clone** of the same SSID with a **captive portal** that mimics the phone's native "enter Wi-Fi password" sheet, and harvest the typed password **in plaintext** — then grade it correct/wrong against the captured handshake. |
| **PMKID** | `pmkid` | **Clientless PMKID capture**: grabs the RSN PMKID from the AP's first EAPOL frame (M1) and exports a ready-to-crack `hashcat -m 22000` line. A live M1 counter tells you whether the AP even emits a PMKID. |
| **ПОРТАЛ** · Portal | `portal` | Standalone **captive portal**: turns the AP open with a chosen SSID and serves a configurable login page; captured credentials land in the Logs tab. |
| **BLE** | `ble_ops` | Bluetooth Low-Energy **scanner** (name, MAC, RSSI) and **beacon spam**, via NimBLE. |
| **ЗАЩИТА** · Defense (WIDS) | `wids` | **Rogue-AP / evil-twin detector**: scans the air and flags one SSID advertised by several BSSIDs — raising an **ALERT** when an *open* AP impersonates a *secured* network (the captive-portal signature), and only an **INFO** for same-security duplicates (ordinary mesh). The defensive counterpart to the tool's own attacks. |
| **ЛОГИ** · Logs | `portal`/`eviltwin` | Captured credentials and harvested passwords, with CSV and `hashcat 22000` export. |

Supporting crypto/parsing modules used across the tabs:

- **`wpa_verify`** — WPA2-PSK verification: PBKDF2-HMAC-SHA1 (passphrase → PMK), PTK
  derivation, and an EAPOL-MIC check that tells a correct password from a wrong one.
- **`handshake`** — EAPOL message 1/2 capture (ANonce from M1/M3, SNonce + MIC from M2),
  with **PCAP export** for Wireshark / hashcat.

---

## How it works (architecture)

```
   phone ──USB-C (power only)──▶  ESP32-S3
   phone ──Wi-Fi──────────────▶  "recon-panel" softAP ──▶ http://192.168.4.1/panel
                                         │
                                         ├─ async web server  (ESPAsyncWebServer)
                                         ├─ promiscuous RX     (802.11 sniffing)
                                         ├─ raw TX             (deauth / beacon injection)
                                         └─ NimBLE             (BLE scan / spam)
```

- **One 2.4 GHz radio does everything.** The ESP32-S3 runs its softAP *and* promiscuous
  monitor mode at the same time, so the panel stays reachable while the device sniffs.
- **The control AP lives on channel 1.** Attacks that need another channel (deauth,
  PMKID, evil-twin, scanning) retune the radio and **restore it when they finish or time
  out**, so the panel comes back on its own.
- **Pure, hardware-free logic.** The frame parsers and crypto (`wpa_verify`, `handshake`,
  `pmkid`, `wids`) take plain byte buffers and have **no Wi-Fi/hardware includes**, which
  is what makes them unit-testable off the radio (see [Testing](#testing)).
- **Served from flash.** The entire single-page panel (`webpage.h`) is inlined — no CDN,
  no external assets — because the phone joins the ESP32 with no internet.

**Stack:** Arduino-ESP32 (IDF 5) · ESPAsyncWebServer + AsyncTCP · ArduinoJson 7 ·
NimBLE-Arduino 2 · LittleFS · built with PlatformIO.

---

## Hardware

| | |
|---|---|
| Chip | ESP32-S3 (dual-core Xtensa LX7 @ 240 MHz, Wi-Fi 2.4 GHz, Bluetooth 5 LE) |
| PSRAM | 8 MB |
| Flash | 16 MB (custom partition table: ~4 MB app + ~12 MB LittleFS) |
| USB | native USB / CH343 bridge → `/dev/ttyACM0` |
| Power | USB-C from a phone, power bank or PC |

Any ESP32-S3 dev board works; adjust `upload_port` / flash size in `platformio.ini` if
yours differs.

---

## Build & flash

Requires [PlatformIO](https://platformio.org/).

```bash
pio run                 # compile
pio run -t upload       # flash to the board
pio device monitor      # serial logs @ 115200

pio test -e esp32-s3    # run the on-device unit-test suite
```

Dependencies are pulled automatically from `platformio.ini` (ArduinoJson, NimBLE,
AsyncTCP, ESPAsyncWebServer).

---

## Using the panel

1. **Power** the board from a phone/power bank over USB-C.
2. **Join** its Wi-Fi:
   - SSID: `recon-panel`
   - Password: `redteam123`
   - (change both in `src/config.h`)
3. **Open** `http://192.168.4.1/panel` in a browser.
4. Start on **РАЗВЕДКА** → scan → the picked network auto-fills the target fields on the
   other tabs.

**Good to know**

- During a Wi-Fi scan, a deauth or a PMKID/evil-twin run, the radio leaves channel 1, so
  the panel blips for a few seconds — the phone re-joins automatically; wait ~10–15 s.
- Attacks are time-boxed and auto-stop (and deauth stops the instant a handshake/PMKID is
  caught), releasing the channel so the panel returns.

---

## Technical deep-dive

### Deauthentication (`net_raw`)
Builds raw 802.11 deauth frames and injects them with the IDF raw-TX path (an
`ieee80211_raw_frame_sanity_check` override lets the hand-built frames through). Burst
rate is tunable: an aggressive, zero-interval flood forces clients off fast; a gentler
interval keeps the operator's own link alive. 802.11w (PMF) networks ignore unprotected
deauth — that is a protocol fact, not a bug.

### WPA2 handshake & verification (`handshake` + `wpa_verify`)
The sniffer recognises the EAPOL LLC (`AA-AA-03-00-00-00-88-8E`) and classifies
EAPOL-Key frames by their key-info bits: **M1** (ACK set, MIC clear) carries the AP's
ANonce; **M2** (MIC set) carries the client's SNonce and MIC. From a passphrase guess,
`wpa_verify` derives the PMK (PBKDF2-HMAC-SHA1, 4096 iterations, SSID as salt), then the
PTK, then checks the EAPOL MIC — a match means the guess is the real key. Captured
handshakes export as **PCAP**.

### Clientless PMKID (`pmkid`)
Many APs include a **PMKID** in the first EAPOL frame of association —
`PMKID = HMAC-SHA1-128(PMK, "PMK Name" || AP_MAC || STA_MAC)` — carried as an RSN KDE
(`00-0F-AC`, data-type `0x04`). Because it comes **from the AP in a single frame**, no
client M2 and no full 4-way exchange are needed; a deauth burst just nudges clients to
re-associate so the AP re-emits M1. The capture exports as a hashcat **`WPA*01`** line
(`-m 22000`). An M1-seen counter distinguishes "this AP doesn't emit a PMKID" from "no
re-association happened".

### Evil twin (`eviltwin`)
A phase machine: **CAPTURE** (deauth the target + grab its handshake as a correctness
oracle) → **TWIN** (raise an *open* clone of the SSID + a captive portal styled like the
OS's native Wi-Fi password prompt, with continuous deauth so only the clone is usable).
The victim's typed password is harvested **in plaintext** and then **graded correct or
wrong** against the real handshake. Evidence exports as CSV and `hashcat 22000`.

### Rogue-AP detector / WIDS (`wids`)
Pure analysis over a scan. Groups APs by SSID, counts distinct BSSIDs, and classifies
each multi-BSSID group:
- **open-clone → ALERT** — an open AP sharing a secured network's name (the evil-twin /
  captive-portal signature).
- **dup-ssid → INFO** — same SSID, same security on several BSSIDs (almost always a
  legitimate mesh), so the detector doesn't cry wolf on every mesh router.

---

## Testing

Built test-first, with the pure logic exercised by **on-device Unity tests** — the whole
suite runs on the ESP32 itself:

```bash
pio test -e esp32-s3
```

**39 test cases across 6 suites:** `test_wpa_verify`, `test_handshake`, `test_eviltwin`,
`test_portal`, `test_pmkid`, `test_wids`. The crypto/parsing suites run against
**known-answer test vectors** generated by `scripts/gen_handshake.py` (`test/kat_vectors.h`):
real EAPOL frames, a real PMKID-bearing M1, and the expected PMK/MIC/PMKID values. The
same `src/` is compiled into the test build (`test_build_src = yes`); `setup()`/`loop()`
are guarded out under `PIO_UNIT_TESTING` so they don't clash with the runner.

---

## Project layout

```
src/
  main.cpp          web server, routes, tool orchestration, loop ticks
  webpage.h         single-page control panel (8 tabs, inlined, RU UI)
  config.h          AP config, firmware version, MAC helpers
  net_raw.*         raw 802.11: deauth injection, beacon spam
  wpa_verify.*      WPA2-PSK: PBKDF2 → PMK → PTK → EAPOL-MIC check
  handshake.*       EAPOL M1/M2 capture, nonces, PCAP export
  eviltwin.*        evil-twin phase machine + plaintext harvest + oracle
  pmkid.*           clientless PMKID capture + hashcat 22000 export
  wids.*            rogue-AP / evil-twin detector
  portal.* portal_pages.h   captive portal + credential capture
  ble_ops.*         BLE scan + beacon spam (NimBLE)
test/
  test_*/           Unity suites (TDD)
  kat_vectors.h     generated known-answer vectors
scripts/
  gen_handshake.py  regenerates the KAT vectors
platformio.ini      board, deps, partitions, test config
partitions.csv      16 MB layout (app + LittleFS)
```

---

## Honest limitations

A single-radio ESP32 has real, physical limits — stated plainly because a security tool
that over-promises is worse than useless:

- **The panel blips during channel changes.** Scan, deauth, PMKID and evil-twin leave
  channel 1; the phone re-joins when they finish. Unavoidable with one radio.
- **PMKID / handshake capture needs an association event.** Deauth forces clients to
  re-associate, but there must be **at least one active client**, and **not every AP
  emits a PMKID**. PMF (802.11w) networks ignore the deauth entirely.
- **You cannot hide a real AP's beacon.** Deauth disconnects a target's *clients*, but it
  cannot remove the real AP from scan lists — that's cryptographically/physically
  impossible with one radio (and jamming would kill our own clone too, and is illegal).
- **Evil-twin password capture is social-engineering-dependent** — it works only if the
  victim actually types their password into the portal.

---

## License

MIT — see [`LICENSE`](LICENSE). Built as a portfolio / learning project. Use responsibly
and legally.
