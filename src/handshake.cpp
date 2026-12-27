#include "handshake.h"
#include <string.h>

static Handshake s_hs;
static bool s_gotAnonce = false;
static bool s_gotM2 = false;

// raw captured frames, kept for PCAP export
static uint8_t s_raw[2][256];
static uint16_t s_rawLen[2];
static uint8_t s_rawN = 0;

void hsReset() {
  memset(&s_hs, 0, sizeof(s_hs));
  s_gotAnonce = s_gotM2 = false;
  s_rawN = 0;
}

static void storeRaw(const uint8_t* f, uint16_t len) {
  if (s_rawN >= 2) return;
  uint16_t n = len > 256 ? 256 : len;
  memcpy(s_raw[s_rawN], f, n);
  s_rawLen[s_rawN] = n;
  s_rawN++;
}

void hsFeed(const uint8_t* frame, uint16_t len) {
  if (len < 4) return;
  uint8_t fc0 = frame[0];
  uint8_t type = (fc0 >> 2) & 0x3;
  uint8_t subtype = (fc0 >> 4) & 0xf;
  if (type != 2) return;                              // data frames only
  uint8_t fc1 = frame[1];
  bool toDS = fc1 & 0x01, fromDS = fc1 & 0x02;
  uint16_t hdr = (subtype & 0x08) ? 26 : 24;          // QoS data has +2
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
  const uint8_t* nonce = e + 17;

  const uint8_t* a1 = frame + 4;
  const uint8_t* a2 = frame + 10;
  const uint8_t* ap  = toDS ? a1 : a2;                // BSSID
  const uint8_t* sta = toDS ? a2 : a1;

  if (ack) {                                          // message 1 or 3 (AP->STA): ANonce
    memcpy(s_hs.aNonce, nonce, 32);
    memcpy(s_hs.apMac, ap, 6);
    s_gotAnonce = true;
    storeRaw(frame, len);
  } else if (mic && !ack && !secure) {                // message 2: SNonce + MIC, from STA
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
    s_gotM2 = true;
    storeRaw(frame, len);
  }
  s_hs.valid = s_gotAnonce && s_gotM2;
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
  for (uint8_t i = 0; i < s_rawN; i++) {
    if ((size_t)(p - out) + 16 + s_rawLen[i] > cap) break;
    put32be(p, 0);               // ts_sec
    put32be(p, 0);               // ts_usec
    put32be(p, s_rawLen[i]);     // incl_len
    put32be(p, s_rawLen[i]);     // orig_len
    memcpy(p, s_raw[i], s_rawLen[i]);
    p += s_rawLen[i];
  }
  return p - out;
}
