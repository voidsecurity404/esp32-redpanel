# Evil Twin — live hardware test report

**Date:** 2026-12-27 · **FW:** 0.6.0 · **Target:** Mostbyte_IoT (user's own IoT
network), BSSID 9A:25:4A:56:82:C2, ch9 (2.4GHz). Internet/Dota ran on the
separate 5GHz "Mostbyte" (ch48) throughout and was never touched (verified
`ip route get 8.8.8.8` via wlo1 stayed constant across the whole test).

## What was verified live (on the ESP32-S3)

| Step | Result |
|------|--------|
| `fw` reports 0.6.0, `/api/eviltwin/status` idle | ✓ |
| `start` → CAPTURE (radio→ch9, deauth + promiscuous EAPOL sniff) | ✓ |
| CAPTURE → TWIN transition; clone **open** "Mostbyte_IoT" raised on **ch9** | ✓ (channel override correct) |
| Client can associate to the clone while deauth runs | ✓ **after the throttle fix** (see below) |
| Captive portal serves "Wi-Fi Access" page at `/` on the clone | ✓ |
| `POST /portal/submit` → `etHarvest` logs evidence | ✓ |
| Victim **MAC captured** via `esp_wifi_ap_get_sta_list_with_ip` | ✓ (90:91:64:30:52:8C) |
| Password **masked** in panel (`Fac**********24`), **full** in CSV | ✓ |
| `/api/eviltwin/evidence.csv` full + escaped | ✓ |
| `stop` → deauth/portal stopped, control AP restored, phase idle | ✓ |
| Internet on wlo1 (5GHz) untouched the entire test | ✓ |

## Bug found & fixed during live test

**Deauth saturation blocked the clone.** Firing a deauth burst every loop tick
(~3200 frames/s) saturated ch9 so the same-channel clone AP could not complete
associations — the victim (and operator) could not join it. Evidence: the same
USB adapter associated to an identical open AP fine with deauth off, and failed
with it on. Fix: `deauthSetInterval()` — bursts are now rate-limited; the
evil-twin uses an **aggressive** rate during CAPTURE (no clone yet, maximise
reconnects for handshake capture) and a **gentle** ~120 ms rate during TWIN
(leave the clone airtime to accept associations). After the fix the clone was
joinable on the first attempt.

## Known limitation (not a code bug)

**Handshake capture is probabilistic and did not trigger in this environment.**
`handshake:false` in both runs → harvested passwords were logged as
`unverified`. Capturing a WPA2 M1/M2 requires a real client to re-associate to
the target during the window and the single ESP32 radio to catch the EAPOL
frames; the target's IoT clients did not produce a captured handshake (possible
causes: slow/again-absent reconnects, 802.11w/PMF on the devices, mesh clients
roaming to other BSSIDs, or missed frames). The **verification crypto itself is
proven** by the on-device known-answer tests (`pio test` → PMK matches the IEEE
802.11i vector, MIC → CORRECT for the right PSK, WRONG for a wrong one,
UNVERIFIED with no handshake). So the CORRECT/WRONG paths are exercised and
passing in the test suite; live, only the UNVERIFIED path was reachable because
no live handshake was captured.

## Possible follow-ups

- Improve capture odds: deauth all mesh BSSIDs of the target SSID (not only the
  selected one); lengthen/retry the capture window; add a PMF/handshake-not-seen
  hint in the UI.
- Operator UX: the panel moves onto the clone SSID during TWIN (by design,
  single radio) — document the "reconnect to the clone to watch evidence" step
  in the UI (currently only in the tab warning).
