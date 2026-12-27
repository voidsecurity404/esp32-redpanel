// WPA2-PSK crypto: PMK derivation and single-candidate password verification
// against a captured 4-way handshake. For authorized security testing only.
#pragma once
#include <stdint.h>
#include <stddef.h>

// A captured (partial) WPA2 4-way handshake: enough to verify one candidate.
struct Handshake {
  uint8_t apMac[6];
  uint8_t staMac[6];
  uint8_t aNonce[32];     // from message 1
  uint8_t sNonce[32];     // from message 2
  uint8_t mic[16];        // MIC carried in message 2
  uint8_t eapol2[256];    // the EAPOL-Key frame of message 2 (as captured)
  size_t  eapol2Len;
  uint8_t keyVer;         // key descriptor version: 1=HMAC-MD5, 2=HMAC-SHA1
  bool    valid;          // true once both M1 and M2 are present
};

// VERIFY_UNSUPPORTED: handshake present but its key-descriptor version is not
// one this build can check (only ver1=HMAC-MD5 and ver2=HMAC-SHA1 are handled;
// ver3=AES-128-CMAC with the SHA256 KDF is not), so the candidate can be
// neither confirmed nor refuted — reported honestly instead of a false WRONG.
enum VerifyResult { VERIFY_CORRECT, VERIFY_WRONG, VERIFY_NO_HANDSHAKE, VERIFY_UNSUPPORTED };

// PBKDF2-HMAC-SHA1(passphrase, ssid, 4096, 32). Returns false if the
// passphrase length is outside the WPA PSK range (8..63).
bool wpaPmk(const char* pass, const char* ssid, uint8_t pmk[32]);

// Verify that `candidate` is the real PSK of `ssid`, using the captured
// handshake. VERIFY_NO_HANDSHAKE if hs.valid is false.
VerifyResult wpaVerify(const char* candidate, const char* ssid, const Handshake& hs);
