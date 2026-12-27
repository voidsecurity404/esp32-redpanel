// Evil Twin mode: one-button coordinated attack with cryptographic proof.
// Phases: CAPTURE (deauth + handshake) -> TWIN (clone AP + portal) ->
// FINISH (password verified, attack stopped). For authorized testing only.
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

// Record one captured credential attempt: verify against the handshake,
// append to the evidence log; a correct password moves to FINISH.
void    etHarvest(const String& staMac, const String& pass);

String  etStatusJson();
String  etEvidenceJson();         // passwords masked
size_t  etEvidenceCsv(char* out, size_t cap);  // passwords full, CSV-escaped
void    etEvidenceClear();

#ifdef PIO_UNIT_TESTING
void etSetPhaseForTest(EtPhase p);   // position the machine without the radio
#endif
