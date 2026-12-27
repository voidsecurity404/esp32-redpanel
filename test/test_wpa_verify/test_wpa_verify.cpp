#include <Arduino.h>
#include <unity.h>
#include <string.h>
#include "wpa_verify.h"
#include "../kat_vectors.h"

static Handshake makeKatHs() {
  Handshake hs = {};
  memcpy(hs.apMac, KAT_APMAC, 6);
  memcpy(hs.staMac, KAT_STAMAC, 6);
  memcpy(hs.aNonce, KAT_ANONCE, 32);
  memcpy(hs.sNonce, KAT_SNONCE, 32);
  memcpy(hs.mic, KAT_MIC, 16);
  memcpy(hs.eapol2, KAT_EAPOL2, KAT_EAPOL2_LEN);
  hs.eapol2Len = KAT_EAPOL2_LEN;
  hs.keyVer = KAT_KEYVER;
  hs.valid = true;
  return hs;
}

void test_pmk_known_vector() {
  uint8_t pmk[32];
  TEST_ASSERT_TRUE(wpaPmk("password", "IEEE", pmk));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(EXP_PMK, pmk, 32);
}

void test_verify_correct() {
  Handshake hs = makeKatHs();
  TEST_ASSERT_EQUAL(VERIFY_CORRECT, wpaVerify(KAT_PASS, KAT_SSID, hs));
}

void test_verify_wrong() {
  Handshake hs = makeKatHs();
  TEST_ASSERT_EQUAL(VERIFY_WRONG, wpaVerify("wrongpass", KAT_SSID, hs));
}

void test_verify_short_pass_rejected() {
  uint8_t pmk[32];
  TEST_ASSERT_FALSE(wpaPmk("short", "IEEE", pmk));
}

void test_verify_no_handshake() {
  Handshake hs = makeKatHs();
  hs.valid = false;
  TEST_ASSERT_EQUAL(VERIFY_NO_HANDSHAKE, wpaVerify(KAT_PASS, KAT_SSID, hs));
}

void setup() {
  delay(1500);
  UNITY_BEGIN();
  RUN_TEST(test_pmk_known_vector);
  RUN_TEST(test_verify_correct);
  RUN_TEST(test_verify_wrong);
  RUN_TEST(test_verify_short_pass_rejected);
  RUN_TEST(test_verify_no_handshake);
  UNITY_END();
}

void loop() {}
