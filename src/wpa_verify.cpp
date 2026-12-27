#include "wpa_verify.h"
#include <string.h>
#include "mbedtls/md.h"   // only the one-shot mbedtls_md() hash is relied upon

// MIC field offset inside an EAPOL-Key frame (ver..keydata):
//   4 EAPOL hdr +1 desc +2 keyinfo +2 keylen +8 replay +32 nonce
//   +16 iv +8 rsc +8 keyid = 81
static const size_t WPA_MIC_OFFSET = 81;

// HMAC built from the one-shot hash (the incremental hmac API is compiled out
// of this mbedTLS build). Keys here are always <= 64 bytes, messages <= ~300.
static void hmac(mbedtls_md_type_t type, size_t outlen,
                 const uint8_t* key, size_t klen,
                 const uint8_t* msg, size_t mlen, uint8_t* out) {
  const mbedtls_md_info_t* info = mbedtls_md_info_from_type(type);
  uint8_t k0[64] = {0};
  memcpy(k0, key, klen < 64 ? klen : 64);
  uint8_t ipad[64 + 320], opad[64 + 20];
  for (int i = 0; i < 64; i++) ipad[i] = k0[i] ^ 0x36;
  memcpy(ipad + 64, msg, mlen);
  uint8_t inner[20];
  mbedtls_md(info, ipad, 64 + mlen, inner);
  for (int i = 0; i < 64; i++) opad[i] = k0[i] ^ 0x5c;
  memcpy(opad + 64, inner, outlen);
  mbedtls_md(info, opad, 64 + outlen, out);
}

// PBKDF2-HMAC-SHA1, 4096 iterations, 32-byte output.
bool wpaPmk(const char* pass, const char* ssid, uint8_t pmk[32]) {
  size_t pl = strlen(pass);
  if (pl < 8 || pl > 63) return false;
  size_t slen = strlen(ssid);
  if (slen > 32) slen = 32;
  uint8_t salt[36];
  memcpy(salt, ssid, slen);
  const uint8_t* p = (const uint8_t*)pass;

  for (int block = 1; block <= 2; block++) {      // 2*20 = 40 >= 32 bytes
    salt[slen] = 0; salt[slen + 1] = 0; salt[slen + 2] = 0; salt[slen + 3] = (uint8_t)block;
    uint8_t u[20], t[20];
    hmac(MBEDTLS_MD_SHA1, 20, p, pl, salt, slen + 4, u);
    memcpy(t, u, 20);
    for (int it = 1; it < 4096; it++) {
      hmac(MBEDTLS_MD_SHA1, 20, p, pl, u, 20, u);
      for (int k = 0; k < 20; k++) t[k] ^= u[k];
    }
    size_t off = (size_t)(block - 1) * 20;
    size_t cp = (off + 20 <= 32) ? 20 : (32 - off);
    memcpy(pmk + off, t, cp);
  }
  return true;
}

// WPA PRF: out = HMAC-SHA1(key, label || 0x00 || data || i), concatenated.
static void wpaPrf(const uint8_t* key, size_t klen,
                   const char* label, const uint8_t* data, size_t dlen,
                   uint8_t* out, size_t olen) {
  size_t llen = strlen(label);
  uint8_t buf[160], dig[20];
  uint8_t i = 0;
  size_t pos = 0;
  while (pos < olen) {
    size_t m = 0;
    memcpy(buf + m, label, llen); m += llen;
    buf[m++] = 0x00;
    memcpy(buf + m, data, dlen); m += dlen;
    buf[m++] = i;
    hmac(MBEDTLS_MD_SHA1, 20, key, klen, buf, m, dig);
    size_t cp = (olen - pos < 20) ? (olen - pos) : 20;
    memcpy(out + pos, dig, cp);
    pos += cp;
    i++;
  }
}

static void appendMin(uint8_t*& p, const uint8_t* a, const uint8_t* b, size_t n) {
  const uint8_t* lo = (memcmp(a, b, n) <= 0) ? a : b;
  memcpy(p, lo, n); p += n;
}
static void appendMax(uint8_t*& p, const uint8_t* a, const uint8_t* b, size_t n) {
  const uint8_t* hi = (memcmp(a, b, n) > 0) ? a : b;
  memcpy(p, hi, n); p += n;
}

VerifyResult wpaVerify(const char* candidate, const char* ssid, const Handshake& hs) {
  if (!hs.valid) return VERIFY_NO_HANDSHAKE;
  if (hs.eapol2Len < WPA_MIC_OFFSET + 16 || hs.eapol2Len > sizeof(hs.eapol2))
    return VERIFY_WRONG;
  // Only HMAC-MD5 (ver1) and HMAC-SHA1 (ver2) MICs are computed here. A ver3
  // (AES-128-CMAC) handshake would never match, so report it as unsupported
  // rather than silently claiming the candidate is WRONG.
  if (hs.keyVer != 1 && hs.keyVer != 2) return VERIFY_UNSUPPORTED;

  uint8_t pmk[32];
  if (!wpaPmk(candidate, ssid, pmk)) return VERIFY_WRONG;

  uint8_t data[76];
  uint8_t* p = data;
  appendMin(p, hs.apMac, hs.staMac, 6);
  appendMax(p, hs.apMac, hs.staMac, 6);
  appendMin(p, hs.aNonce, hs.sNonce, 32);
  appendMax(p, hs.aNonce, hs.sNonce, 32);

  uint8_t ptk[48];
  wpaPrf(pmk, 32, "Pairwise key expansion", data, sizeof(data), ptk, sizeof(ptk));
  // KCK = first 16 bytes of the PTK

  uint8_t eapol[256];
  memcpy(eapol, hs.eapol2, hs.eapol2Len);
  memset(eapol + WPA_MIC_OFFSET, 0, 16);   // zero MIC before recomputation

  uint8_t mic[20];
  if (hs.keyVer == 1) hmac(MBEDTLS_MD_MD5, 16, ptk, 16, eapol, hs.eapol2Len, mic);
  else                hmac(MBEDTLS_MD_SHA1, 20, ptk, 16, eapol, hs.eapol2Len, mic);

  return (memcmp(mic, hs.mic, 16) == 0) ? VERIFY_CORRECT : VERIFY_WRONG;
}
