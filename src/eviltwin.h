// Evil Twin mode: one-button coordinated attack with cryptographic proof.
// Phases: CAPTURE (deauth + grab the real handshake) -> TWIN (WPA2 clone with
// the SAME SSID so the victim's OS shows its native password prompt; each
// victim's 4-way handshake is captured as proof) -> FINISH. The operator joins
// the clone with ET_CLONE_PSK to reach /panel. For authorized testing only.
#pragma once
#include <Arduino.h>
#include "wpa_verify.h"

enum EtPhase { ET_IDLE, ET_CAPTURE, ET_TWIN, ET_FINISH };

// Begin targeting an AP. Validates bssid/channel; sets state to CAPTURE.
// Does NOT touch the radio itself — etTick() drives the hardware.
bool    etStart(const String& bssid, const String& ssid, uint8_t ch);
void    etStop();
void    etTick();                 // phase/radio state machine (hardware)
EtPhase etPhase();

// Record one captured victim handshake as an evidence row (deduplicated by
// the victim's MAC). Called by etTick when a handshake completes.
void    etOnHandshake(const Handshake& hs);

// Verify a candidate password against every captured handshake, updating each
// row's result to correct/wrong. Returns how many rows now verify as correct.
int     etVerify(const String& candidate);

String  etStatusJson();
String  etEvidenceJson();
size_t  etEvidenceCsv(char* out, size_t cap);  // CSV-escaped
size_t  etEvidenceHc22000(uint8_t* out, size_t cap);  // hashcat 22000, all handshakes
void    etEvidenceClear();

#ifdef PIO_UNIT_TESTING
void etSetPhaseForTest(EtPhase p);   // position the machine without the radio
#endif
