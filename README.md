# ESP32-S3 Recon Panel

A phone-controlled Wi-Fi security-testing tool built from scratch for the
**ESP32-S3**, written in C++ (Arduino-ESP32). The board runs its own Wi-Fi
access point and serves a web control panel — plug it into a phone over
USB-C for power, join its Wi-Fi, open the panel in a browser, and work.

> ⚠️ **Authorized / lab use only.** This tool is for learning and for
> security testing on networks and devices you own or have explicit written
> permission to test. Unauthorized use against networks you do not control is
> illegal in most jurisdictions.

## How it works

```
  phone ──USB-C (power)──▶ ESP32-S3
  phone ──Wi-Fi──────────▶ "recon-panel" AP ──▶ http://192.168.4.1 (web panel)
```

## Hardware

| | |
|---|---|
| Chip | ESP32-S3 (dual-core 240 MHz, Wi-Fi 2.4 GHz, BT 5 LE) |
| PSRAM | 8 MB |
| Flash | 16 MB |
| USB | CH343 bridge → `/dev/ttyACM0` |

## Features

- [x] **Phase 1 — Passive recon:** SoftAP, async web panel, device info, Wi-Fi scanner
- [x] **Phase 2 — Active:** beacon spam, deauth (raw 802.11 injection), sniffer / packet monitor
- [x] **Phase 3 — Captive portal:** evil-portal credential capture (authorized phishing-awareness)
- [x] **Phase 4 — BLE:** BLE scan & beacon spam (NimBLE)
- [x] **Phase 5 — Polish:** multi-tab UI, LittleFS credential logging, versioning, license

The panel is organised into five tabs: **Recon · Attack · Portal · BLE · Logs**.

### Notes on behaviour
- The control AP stays on channel 1 so the phone keeps its connection.
- **Deauth** retunes the radio to the target's channel; if that is not channel 1,
  the panel briefly drops until the attack's timer expires (set a duration).
- **Sniffer** in hop mode cycles channels, which also drops the panel until it stops —
  pin it to channel 1 to keep the panel live while monitoring.
- **Portal** switches the AP to an open network with the chosen SSID; reconnect to it
  and manage the device at `http://192.168.4.1/panel`.

## Build & flash

```bash
pio run              # compile
pio run -t upload    # flash to the board
pio device monitor   # serial logs @115200
```

## Default access point

| | |
|---|---|
| SSID | `recon-panel` |
| Password | `redteam123` |
| Panel | http://192.168.4.1 |

## License

MIT — see `LICENSE`.
