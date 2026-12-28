# Design — Recon Radar (РАЗВЕДКА tab)

**Date:** 2026-12-28
**Status:** approved look (prototype), implementing
**Firmware:** v0.8.x, branch TBD (feature/recon-radar)

## Intent / why
Turn the first (РАЗВЕДКА) tab from a plain Wi-Fi scan table into a **circular
radar** with a hacker aesthetic. Portfolio/demo value (see memory
`user-career-cybersec`). The user saw and approved a throwaway HTML prototype
(`scratchpad/radar-proto.html`) and asked to realize it in the real panel.

## Goals
- Circular radar on the РАЗВЕДКА tab, fed by the **real** scan API.
- Each discovered AP = a blip:
  - **radial distance = signal strength** (RSSI): strong → center, weak → edge.
    dB rings at −40/−60/−80/−95.
  - **angle = stable hash of BSSID** (NOT physical direction — a single antenna
    cannot direction-find; placement is stable/decorative, stated honestly).
  - **color = encryption**: OPEN red, WEP yellow, WPA2/WPA3 green.
  - size/brightness ≈ signal.
- Rotating **sweep** line; blips pulse when the sweep passes.
- **Client count per AP** shown as orbiting blue dots + a number.
- Live counters: КОНТАКТЫ / ОТКРЫТЫЕ / КЛИЕНТЫ.
- Terminal-style discovery log.
- Tap a blip → **TARGET LOCK** → sets the shared target used by other tabs
  (reuses the existing one-target mechanism) + shows detail (BSSID/ch/rssi/enc/clients).
- CRT scanline vibe.
- Keep a compact text list/table below the radar (accessibility + exact reading).

## Non-goals
- Real physical direction finding (impossible with one antenna — angle is by hash).
- Continuous real-time client tracking; a per-sweep snapshot is enough.
- Replacing the other tabs' logic.

## Constraints / honest tradeoffs
- The passive scan (`/api/scan/results`) returns only ssid/bssid/rssi/ch/enc —
  **no client counts**. Counting clients per AP needs promiscuous sniffing per
  channel, which means **channel-hopping off ch1**, so the control AP / panel
  **drops for a few seconds** during the client sweep (same accepted behavior as
  the existing sniffer and deauth). Client sweep is therefore **opt-in** (a
  button), not automatic on every refresh.
- Client counts are **approximate** — only clients the ESP32 actually hears
  during the short per-channel dwell are counted; quiet clients may be missed.
- Memory: cap tracked APs (~32) and stations-per-AP (~16) in fixed arrays
  (no heap churn), consistent with existing net_raw tables.

## Approaches considered
1. **Scan-only radar, no real clients** (fake/omit counts). Rejected: user
   explicitly wants client counts.
2. **Radar + per-BSSID client sniff sweep** (chosen). Extend the existing
   sniffer to tally unique stations per BSSID from data frames while it hops
   channels; expose counts via API; merge into the radar. Honest about the
   brief control-link drop. Reuses existing promiscuous infra.
3. **Full continuous monitor mode.** Rejected: keeps the radio off ch1
   permanently, kills the panel; overkill for a recon snapshot.

## How it's built
### Backend (`net_raw.cpp` / `net_raw.h`)
- New per-BSSID client tracker populated in the promiscuous callback from
  **data/QoS-data frames**: decode ToDS/FromDS to pick (BSSID, station) from
  addr1/addr2/addr3; `addUnique` the station under its BSSID row.
- Pure, testable helper: `bool apStaFromFrame(const uint8_t* f, int len, uint8_t bssid[6], uint8_t sta[6])`
  → TDD with KAT frames (ToDS, FromDS, no-DS, non-data rejected), like
  existing `test_handshake`/`test_pmkid`.
- `String apClientsJson()` → `[{bssid,count}]`.
- Reuse `snifferStart(0,secs)` (channel 0 = hop 1..13) to drive the sweep;
  add a mode flag so the sweep records per-BSSID stations.
- New route `GET /api/recon/clients` (start sweep + poll results), or fold into
  existing sniffer start + a new `/api/recon/clients` getter.

### Frontend (`webpage.h`)
- Replace the РАЗВЕДКА "СКАНЕР WI-FI" card body with the radar `<canvas>` +
  counters + terminal + legend + target card (port from prototype).
- Wire blips to `/api/scan/results`; "ГЛУБОКИЙ СКАН" (deep) button runs the
  client sweep and merges counts.
- Tap blip → call existing target-select path (same as the current table row
  click) so ДВОЙНИК/attack tabs get the target.
- Russian UI, existing palette (--bg #0a0e14, --accent #2ee6a6).

## Left to the builder
- Exact deep-sweep dwell per channel (start ~250–350ms) and total sweep time.
- Blip de-overlap when two APs hash to near-identical angle+radius (small jitter).
- Whether to keep the old table or make it collapsible.
