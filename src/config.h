// Shared configuration and small helpers used across modules.
#pragma once
#include <Arduino.h>

// ---- Access point (control panel) ----
#define AP_SSID_DEFAULT "recon-panel"
#define AP_PASS_DEFAULT "redteam123"   // WPA2 needs >= 8 chars; "" = open
#define AP_CHANNEL      1              // panel stays on this channel

// ---- Firmware ----
#define FW_NAME    "ESP32-S3 Recon Panel"
#define FW_VERSION "0.8.0"

// Evil-twin clone is a WPA2 AP with the SAME SSID so the phone shows its
// native "enter password" prompt and merges it with the (deauthed) real AP.
// The operator joins the clone with this PSK to reach /panel; victims type
// the real password (wrong for the clone) and their 4-way handshake is
// captured. Any 8+ char value works.
#define ET_CLONE_PSK "redpanel-op"

// ---- LittleFS paths ----
#define CREDS_FILE "/creds.log"
#define EVENT_FILE "/events.log"

// Parse "AA:BB:CC:DD:EE:FF" into 6 bytes. Returns true on success.
static inline bool parseMac(const String& s, uint8_t out[6]) {
  if (s.length() < 17) return false;
  int v[6];
  if (sscanf(s.c_str(), "%x:%x:%x:%x:%x:%x",
             &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) out[i] = (uint8_t)v[i];
  return true;
}

static inline String macToStr(const uint8_t m[6]) {
  char b[18];
  snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X",
           m[0], m[1], m[2], m[3], m[4], m[5]);
  return String(b);
}
