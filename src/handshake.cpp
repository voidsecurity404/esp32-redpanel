#include "handshake.h"
#include <string.h>

static Handshake s_hs;

// The AP (incl. the ESP32's own softAP) retransmits message 1 and may run
// several handshake rounds, each with its own ANonce and replay counter. An
// ack-bearing frame (M1 or M3) carries the ANonce; message 2 carries the
// SNonce + MIC. ANonce and SNonce must come from the SAME round, or the derived
// PTK/MIC will never match. We key each captured ANonce by its replay counter
// and pair it with the M2 whose counter matches (M1: equal; M3: M2's + 1).
struct Ack {
  uint8_t  rc[8];
  uint8_t  ap[6];
  uint8_t  anonce[32];
  uint8_t  raw[256];
  uint16_t rawLen;
  bool     used;
};
static Ack s_acks[4];
static uint8_t s_ackNext = 0;

// optional capture filter: when set, only frames of this AP (BSSID) are parsed,
// so another AP's handshake on a busy channel never becomes our evidence.
static uint8_t s_target[6] = {0};
static bool    s_hasTarget = false;
void hsSetTarget(const uint8_t bssid[6]) {
  s_hasTarget = false;
  if (!bssid) return;
  for (int i = 0; i < 6; i++) if (bssid[i]) { s_hasTarget = true; break; }
  if (s_hasTarget) memcpy(s_target, bssid, 6);
}

// raw captured frames of the matched pair, kept for PCAP export
static uint8_t  s_m1raw[256]; static uint16_t s_m1rawLen = 0;
static uint8_t  s_m2raw[256]; static uint16_t s_m2rawLen = 0;

void hsReset() {
  memset(&s_hs, 0, sizeof(s_hs));
  memset(s_acks, 0, sizeof(s_acks));
  s_ackNext = 0;
  s_m1rawLen = s_m2rawLen = 0;
}

// Store an ANonce keyed by replay counter: update the slot if this counter is
// already known, else take the next ring slot (overwriting the oldest).
static void ackStore(const uint8_t rc[8], const uint8_t ap[6], const uint8_t anonce[32],
                     const uint8_t* frame, uint16_t len) {
  int slot = -1;
  for (int i = 0; i < 4; i++)
    if (s_acks[i].used && memcmp(s_acks[i].rc, rc, 8) == 0 &&
        memcmp(s_acks[i].ap, ap, 6) == 0) { slot = i; break; }
  if (slot < 0) { slot = s_ackNext; s_ackNext = (s_ackNext + 1) & 3; }
  Ack& a = s_acks[slot];
  memcpy(a.rc, rc, 8);
  memcpy(a.ap, ap, 6);
  memcpy(a.anonce, anonce, 32);
  a.rawLen = len > 256 ? 256 : len;
  memcpy(a.raw, frame, a.rawLen);
  a.used = true;
}

static void rcInc(const uint8_t in[8], uint8_t out[8]) {   // out = in + 1 (big-endian)
  uint16_t carry = 1;
  for (int i = 7; i >= 0; i--) { uint16_t v = in[i] + carry; out[i] = (uint8_t)v; carry = v >> 8; }
}

// Index of the ack whose ANonce pairs with an M2 addressed to AP m2ap with
// replay counter m2rc: an M1 shares the counter; an M3 is one higher. The ack's
// AP must match, or a different AP sharing the counter would be mis-paired.
// -1 if none captured yet.
static int ackFind(const uint8_t m2rc[8], const uint8_t m2ap[6]) {
  for (int i = 0; i < 4; i++)
    if (s_acks[i].used && memcmp(s_acks[i].ap, m2ap, 6) == 0 &&
        memcmp(s_acks[i].rc, m2rc, 8) == 0) return i;
  uint8_t p1[8]; rcInc(m2rc, p1);
  for (int i = 0; i < 4; i++)
    if (s_acks[i].used && memcmp(s_acks[i].ap, m2ap, 6) == 0 &&
        memcmp(s_acks[i].rc, p1, 8) == 0) return i;
  return -1;
}

void hsFeed(const uint8_t* frame, uint16_t len) {
  if (s_hs.valid) return;                             // freeze once a pair is captured
  if (len < 4) return;
  uint8_t fc0 = frame[0];
  uint8_t type = (fc0 >> 2) & 0x3;
  if (type != 2) return;                              // data frames only
  uint8_t fc1 = frame[1];
  bool toDS = fc1 & 0x01, fromDS = fc1 & 0x02;
  uint8_t subtype = (fc0 >> 4) & 0xf;
  uint16_t hdr = (subtype & 0x08) ? 26 : 24;          // QoS data has +2
  if (toDS && fromDS) hdr += 6;                        // 4-address (WDS/mesh) frame
  // need the full EAPOL-Key up to and including the 16-byte MIC at offset 81
  if (len < hdr + 8 + 97) return;                     // header + LLC + EAPOL thru MIC

  const uint8_t* llc = frame + hdr;
  static const uint8_t EAPOL_LLC[8] = {0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00, 0x88, 0x8E};
  if (memcmp(llc, EAPOL_LLC, 8) != 0) return;

  const uint8_t* e = frame + hdr + 8;
  uint16_t eAvail = len - (hdr + 8);
  if (e[1] != 3) return;                              // EAPOL packet type = Key
  uint16_t keyInfo = ((uint16_t)e[5] << 8) | e[6];
  bool ack = keyInfo & 0x0080, mic = keyInfo & 0x0100, secure = keyInfo & 0x0200;
  const uint8_t* rc    = e + 9;                       // 8-byte replay counter
  const uint8_t* nonce = e + 17;

  const uint8_t* a1 = frame + 4;
  const uint8_t* a2 = frame + 10;
  const uint8_t* ap  = toDS ? a1 : a2;                // BSSID
  const uint8_t* sta = toDS ? a2 : a1;

  if (s_hasTarget && memcmp(ap, s_target, 6) != 0) return;   // only the target AP

  if (ack) {                                          // message 1 or 3 (AP->STA): ANonce
    ackStore(rc, ap, nonce, frame, len);
  } else if (mic && !ack && !secure) {                // message 2: SNonce + MIC, from STA
    int ai = ackFind(rc, ap);
    if (ai < 0) return;                               // no matching ANonce round yet
    memcpy(s_hs.aNonce, s_acks[ai].anonce, 32);
    memcpy(s_hs.sNonce, nonce, 32);
    memcpy(s_hs.mic, e + 81, 16);
    memcpy(s_hs.staMac, sta, 6);
    memcpy(s_hs.apMac, ap, 6);
    uint16_t bodyLen = ((uint16_t)e[2] << 8) | e[3];
    uint16_t eTotal = 4 + bodyLen;
    if (eTotal > eAvail) eTotal = eAvail;
    if (eTotal > sizeof(s_hs.eapol2)) eTotal = sizeof(s_hs.eapol2);
    memcpy(s_hs.eapol2, e, eTotal);
    s_hs.eapol2Len = eTotal;
    s_hs.keyVer = keyInfo & 0x7;
    // keep the matched M1 and this M2 for PCAP export
    s_m1rawLen = s_acks[ai].rawLen;
    memcpy(s_m1raw, s_acks[ai].raw, s_m1rawLen);
    s_m2rawLen = len > 256 ? 256 : len;
    memcpy(s_m2raw, frame, s_m2rawLen);
    __sync_synchronize();        // publish all fields before the valid flag (dual-core)
    s_hs.valid = true;
  }
}

bool hsHave() { return s_hs.valid; }
const Handshake& hsGet() { return s_hs; }

static void put32be(uint8_t*& p, uint32_t v) {
  *p++ = v >> 24; *p++ = v >> 16; *p++ = v >> 8; *p++ = v;
}

size_t hsPcap(uint8_t* out, size_t cap) {
  if (cap < 24) return 0;
  uint8_t* p = out;
  put32be(p, 0xa1b2c3d4);        // magic (big-endian variant)
  *p++ = 0x00; *p++ = 0x02;      // version major 2
  *p++ = 0x00; *p++ = 0x04;      // version minor 4
  put32be(p, 0);                 // thiszone
  put32be(p, 0);                 // sigfigs
  put32be(p, 65535);             // snaplen
  put32be(p, 105);               // LINKTYPE_IEEE802_11
  const uint8_t* raws[2] = {s_m1raw, s_m2raw};
  uint16_t lens[2] = {s_m1rawLen, s_m2rawLen};
  for (int i = 0; i < 2; i++) {
    if (lens[i] == 0) continue;
    if ((size_t)(p - out) + 16 + lens[i] > cap) break;
    put32be(p, 0);               // ts_sec
    put32be(p, 0);               // ts_usec
    put32be(p, lens[i]);         // incl_len
    put32be(p, lens[i]);         // orig_len
    memcpy(p, raws[i], lens[i]);
    p += lens[i];
  }
  return p - out;
}
