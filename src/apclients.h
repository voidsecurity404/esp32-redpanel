// Per-AP client extraction from 802.11 data frames.
//
// Pure, state-free helper used by the recon radar's "deep scan": decode a
// captured data frame's ToDS/FromDS bits to recover which station (client MAC)
// is talking to which BSSID. The net_raw sniffer feeds every data frame here
// while hopping channels, and tallies unique stations per BSSID.
//
// This has NO ESP/Wi-Fi dependency so it builds and unit-tests on its own.
#pragma once
#include <stdint.h>

// Extract (bssid, sta) from a single 802.11 data frame.
//  f/len : raw frame starting at the Frame Control field.
// Returns true and fills bssid[6]/sta[6] only when the frame is a non-WDS data
// frame whose station address is a real unicast MAC (not broadcast, multicast
// or all-zero) and whose BSSID is a usable unicast MAC. Returns false otherwise
// (management/control frames, 4-address WDS, too-short frames, junk addresses).
bool apStaFromFrame(const uint8_t* f, int len, uint8_t bssid[6], uint8_t sta[6]);
