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

void test_pairing_decoy_between_m1_and_m2() {
  // The AP retransmits M1 across rounds; a stray M1 from another round (different
  // ANonce, different replay counter) arrives between the real M1 and M2. The
  // ANonce paired with the real M2 must be the one whose replay counter matches,
  // not simply the most recent M1 seen.
  hsReset();
  hsFeed(M1_FRAME, M1_LEN);              // real ANonce, replay 1
  hsFeed(DECOY_M1_FRAME, DECOY_M1_LEN);  // stray ANonce, replay 9
  hsFeed(M2_FRAME, M2_LEN);              // SNonce+MIC, replay 1
  TEST_ASSERT_TRUE(hsHave());
  TEST_ASSERT_EQUAL(VERIFY_CORRECT, wpaVerify(KAT_PASS, KAT_SSID, hsGet()));
}

void test_pairing_decoy_after_valid_pair() {
  // Once a matching M1/M2 pair is captured, a later stray M1 must not overwrite
  // the already-captured ANonce and corrupt the handshake.
  hsReset();
  hsFeed(M1_FRAME, M1_LEN);
  hsFeed(M2_FRAME, M2_LEN);
  TEST_ASSERT_TRUE(hsHave());
  hsFeed(DECOY_M1_FRAME, DECOY_M1_LEN);  // must be ignored
  TEST_ASSERT_EQUAL(VERIFY_CORRECT, wpaVerify(KAT_PASS, KAT_SSID, hsGet()));
}

void test_pairing_rejects_other_ap_same_replay() {
  // A busy channel carries many APs' handshakes; several use the same low replay
  // counter. An ANonce from a DIFFERENT AP that happens to share the M2's replay
  // counter must not be paired — the ANonce's AP must match the AP the M2 is
  // addressed to.
  hsReset();
  hsFeed(DECOY_OTHER_AP_FRAME, DECOY_OTHER_AP_LEN);  // other AP, replay 1, stray ANonce
  hsFeed(M1_FRAME, M1_LEN);                          // target AP, replay 1, real ANonce
  hsFeed(M2_FRAME, M2_LEN);                          // M2 to target AP, replay 1
  TEST_ASSERT_TRUE(hsHave());
  TEST_ASSERT_EQUAL(VERIFY_CORRECT, wpaVerify(KAT_PASS, KAT_SSID, hsGet()));
}

void test_target_filter_ignores_nontarget_ap() {
  // With a target BSSID set, frames of any other AP are dropped, so another AP's
  // handshake on the same channel never becomes our evidence.
  const uint8_t other_ap[6] = {0x02, 0xff, 0xff, 0xff, 0xff, 0xff};
  hsReset();
  hsSetTarget(other_ap);
  hsFeed(M1_FRAME, M1_LEN);              // KAT AP (not the target) -> ignored
  hsFeed(M2_FRAME, M2_LEN);             // KAT AP M2 -> ignored
  TEST_ASSERT_FALSE(hsHave());
  hsSetTarget(nullptr);                 // clear for other tests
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
  RUN_TEST(test_pairing_decoy_between_m1_and_m2);
  RUN_TEST(test_pairing_decoy_after_valid_pair);
  RUN_TEST(test_pairing_rejects_other_ap_same_replay);
  RUN_TEST(test_target_filter_ignores_nontarget_ap);
  RUN_TEST(test_non_eapol_ignored);
  RUN_TEST(test_truncated_m2_not_captured);
  RUN_TEST(test_pcap_has_header);
  UNITY_END();
}
void loop() {}
