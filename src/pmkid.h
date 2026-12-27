// Clientless PMKID capture. An AP that caches pairwise keys hands out a PMKID
// inside EAPOL message 1 the moment a station associates, so a SINGLE frame FROM
// THE AP yields a crackable hash — no client M2, no ANonce/SNonce pairing. This
// is far more reliable than full-handshake capture, because the ESP32 hears the
// AP's M1 easily (vs a distant client's M2). The PMKID is cracked offline with
// hashcat 22000 (WPA*01). For authorized testing only.
#pragma once
#include <Arduino.h>

struct PmkidCap {
  uint8_t pmkid[16];
  uint8_t apMac[6];
  uint8_t staMac[6];
  bool    valid;
};

void pmkidReset();
void pmkidSetTarget(const uint8_t bssid[6]);   // nullptr/all-zero = any AP
void pmkidFeed(const uint8_t* frame, uint16_t len);  // feed sniffed 802.11 frames
bool pmkidHave();
const PmkidCap& pmkidGet();
uint32_t pmkidM1Seen();   // EAPOL M1 frames observed (with or without a PMKID) — a
                          // non-zero count with no capture means the AP omits PMKID

// hashcat 22000 PMKID line: WPA*01*<pmkid>*<apmac>*<stamac>*<essid_hex>***
size_t pmkidHc22000(const char* essid, uint8_t* out, size_t cap);
