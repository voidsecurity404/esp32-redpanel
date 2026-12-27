// Rogue-AP / Evil-Twin detector (WIDS-lite). Pure analysis over a Wi-Fi scan:
// the classic evil-twin signature is one SSID advertised by several BSSIDs, and
// the high-confidence case is an OPEN access point impersonating a SECURED SSID
// (exactly what an evil-twin captive-portal clone looks like). Same-security
// duplicates are usually a legitimate mesh, so they are only informational.
// This is the defensive counterpart to the panel's own attacks.
#pragma once
#include <Arduino.h>

struct WidsAp {
  char    ssid[33];
  char    bssid[18];
  uint8_t enc;       // wifi_auth_mode_t; 0 = OPEN
  int8_t  rssi;
  uint8_t ch;
};

enum WidsSev { WIDS_INFO = 0, WIDS_WARN = 1, WIDS_ALERT = 2 };

struct WidsAlert {
  char    ssid[33];
  char    kind[16];  // "open-clone" | "dup-ssid"
  uint8_t sev;
  uint8_t count;     // distinct BSSIDs advertising this SSID
};

// Analyze n scanned APs, writing up to cap alerts. Returns the alert count.
int widsAnalyze(const WidsAp* aps, int n, WidsAlert* out, int cap);
