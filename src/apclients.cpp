#include "apclients.h"
#include <string.h>

static bool macBroadcast(const uint8_t* m) {
  return (m[0]&m[1]&m[2]&m[3]&m[4]&m[5]) == 0xff;
}
static bool macZero(const uint8_t* m) {
  return (m[0]|m[1]|m[2]|m[3]|m[4]|m[5]) == 0x00;
}
static bool macMulticast(const uint8_t* m) { return (m[0] & 0x01) != 0; }

// A usable station: unicast, not all-zero, not broadcast.
static bool goodSta(const uint8_t* m) {
  return !macMulticast(m) && !macZero(m) && !macBroadcast(m);
}
// A usable BSSID: same rules (an AP MAC is unicast).
static bool goodBssid(const uint8_t* m) {
  return !macMulticast(m) && !macZero(m) && !macBroadcast(m);
}

bool apStaFromFrame(const uint8_t* f, int len, uint8_t bssid[6], uint8_t sta[6]) {
  if (!f || len < 24) return false;              // 3-address data header is 24 bytes
  uint8_t fc = f[0];
  uint8_t ftype = (fc >> 2) & 0x3;
  if (ftype != 2) return false;                  // data frames only
  uint8_t flags = f[1];
  bool toDS   = flags & 0x01;
  bool fromDS = flags & 0x02;

  const uint8_t* a1 = f + 4;
  const uint8_t* a2 = f + 10;
  const uint8_t* a3 = f + 16;
  const uint8_t* b;   // bssid
  const uint8_t* s;   // station

  if (!toDS && !fromDS)      { b = a3; s = a2; }  // IBSS: a3=BSSID, a2=SA
  else if (toDS && !fromDS)  { b = a1; s = a2; }  // to AP: a1=BSSID, a2=STA
  else if (!toDS && fromDS)  { b = a2; s = a1; }  // from AP: a2=BSSID, a1=STA
  else                        return false;       // 4-address WDS — ambiguous

  if (!goodSta(s) || !goodBssid(b)) return false;
  if (memcmp(b, s, 6) == 0) return false;         // BSSID == STA makes no sense

  memcpy(bssid, b, 6);
  memcpy(sta, s, 6);
  return true;
}
