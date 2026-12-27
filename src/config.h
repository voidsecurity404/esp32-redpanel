// Shared configuration and small helpers used across modules.
#pragma once
#include <Arduino.h>

// ---- Access point (control panel) ----
#define AP_SSID_DEFAULT "recon-panel"
#define AP_PASS_DEFAULT "redteam123"   // WPA2 needs >= 8 chars; "" = open
#define AP_CHANNEL      1              // panel stays on this channel

// ---- Firmware ----
#define FW_NAME    "ESP32-S3 Recon Panel"
#define FW_VERSION "0.8.1"

// ---- LittleFS paths ----
#define CREDS_FILE "/creds.log"

// Parse "AA:BB:CC:DD:EE:FF" into 6 bytes. Returns true on success. Each octet
// must be a valid 0..255 hex value, so a malformed field (e.g. "1FF") is
// rejected instead of being silently truncated to a byte.
static inline bool parseMac(const String& s, uint8_t out[6]) {
  if (s.length() < 17) return false;
  int v[6];
  if (sscanf(s.c_str(), "%x:%x:%x:%x:%x:%x",
             &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) {
    if (v[i] < 0 || v[i] > 0xFF) return false;
    out[i] = (uint8_t)v[i];
  }
  return true;
}

static inline String macToStr(const uint8_t m[6]) {
  char b[18];
  snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X",
           m[0], m[1], m[2], m[3], m[4], m[5]);
  return String(b);
}
