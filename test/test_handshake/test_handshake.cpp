#include <Arduino.h>
#include <unity.h>
#include "handshake.h"
#include "wpa_verify.h"
#include "../kat_vectors.h"

void test_capture_from_m1_m2() {
  hsReset();
  hsFeed(M1_FRAME, M1_LEN);
  TEST_ASSERT_FALSE(hsHave());          // only M1 so far
  hsFeed(M2_FRAME, M2_LEN);
  TEST_ASSERT_TRUE(hsHave());           // M1 + M2 => complete
  TEST_ASSERT_EQUAL(VERIFY_CORRECT, wpaVerify(KAT_PASS, KAT_SSID, hsGet()));
}

void test_capture_from_m3_m2() {
  // A client often misses M1 but the retransmitted M3 (also AP->STA, carrying
  // the same ANonce) arrives; ANonce must be captured from M3 too, not only M1.
  hsReset();
  hsFeed(M3_FRAME, M3_LEN);
  TEST_ASSERT_FALSE(hsHave());          // ANonce from M3, still need SNonce
  hsFeed(M2_FRAME, M2_LEN);
  TEST_ASSERT_TRUE(hsHave());           // M3 + M2 => complete
  TEST_ASSERT_EQUAL(VERIFY_CORRECT, wpaVerify(KAT_PASS, KAT_SSID, hsGet()));
}

void test_non_eapol_ignored() {
  hsReset();
  hsFeed(BEACON_FRAME, BEACON_LEN);
  TEST_ASSERT_FALSE(hsHave());
}

void test_truncated_m2_not_captured() {
  // An M2 truncated before its full MIC field must be rejected (no over-read,
  // no bogus capture). M2_LEN-3 leaves the EAPOL body one byte short of the MIC.
  hsReset();
  hsFeed(M1_FRAME, M1_LEN);
  hsFeed(M2_FRAME, M2_LEN - 3);
  TEST_ASSERT_FALSE(hsHave());
}

void test_pcap_has_header() {
  hsReset();
  hsFeed(M1_FRAME, M1_LEN);
  hsFeed(M2_FRAME, M2_LEN);
  uint8_t buf[600];
  size_t n = hsPcap(buf, sizeof(buf));
  TEST_ASSERT_GREATER_THAN(24, n);      // global header + at least one record
  TEST_ASSERT_EQUAL_HEX8(0xa1, buf[0]);
  TEST_ASSERT_EQUAL_HEX8(0xb2, buf[1]);
}

void setup() {
  delay(1500);
  UNITY_BEGIN();
  RUN_TEST(test_capture_from_m1_m2);
  RUN_TEST(test_capture_from_m3_m2);
  RUN_TEST(test_non_eapol_ignored);
  RUN_TEST(test_truncated_m2_not_captured);
  RUN_TEST(test_pcap_has_header);
  UNITY_END();
}
void loop() {}
