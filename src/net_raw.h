// Phase 2 — active 802.11: beacon spam, deauth, passive sniffer.
//
// FOR AUTHORIZED SECURITY TESTING / LAB USE ONLY.
// Sending beacon/deauth frames at networks you do not own or have written
// permission to test is illegal in most jurisdictions.
#pragma once
#include <Arduino.h>

void rawInit();                 // call once in setup(), after WiFi is up
void rawTick();                 // call frequently from loop() (handles timers)

// ---- Beacon spam ----
// ssids: newline/comma separated list. secs = 0 means "until stopped".
void beaconStart(const String& ssids, uint32_t secs);
void beaconStop();
bool beaconRunning();
int  beaconCount();             // how many fake SSIDs are being broadcast

// ---- Deauth ----
// Targets the AP with the given BSSID on the given channel. client may be
// "" (defaults to broadcast = all clients) or a specific station MAC.
bool deauthStart(const String& bssid, uint8_t channel, const String& client, uint32_t secs);
void deauthStop();
void deauthSetInterval(uint32_t ms);   // ms between bursts; 0 = every tick
bool deauthRunning();
uint32_t deauthSent();

// ---- Passive sniffer / packet monitor ----
void snifferStart(uint8_t channel, uint32_t secs);   // channel 0 = hop 1..13
void snifferStop();
bool snifferRunning();
String snifferStatsJson();      // frame counts + probe-request SSIDs + clients

// ---- Recon radar: per-BSSID client count ----
// Deep scan: hops channels 1..13 sniffing data frames and tallies the unique
// station MACs seen talking to each BSSID. Counts are approximate (only clients
// the ESP32 hears during the short dwell are seen). Drives the radar's client
// dots. Uses the same promiscuous radio, so the control AP drops during the run.
void   apClientsStart(uint32_t secs);   // reset table + start the hopping sniff
String apClientsJson();                 // {done, aps:[{bssid,count}]}
