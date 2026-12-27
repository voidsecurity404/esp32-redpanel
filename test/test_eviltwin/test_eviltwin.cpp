#include <Arduino.h>
#include <unity.h>
#include <string.h>
#include "eviltwin.h"
#include "handshake.h"
#include "../kat_vectors.h"

#define KAT_BSSID "02:AA:BB:CC:DD:EE"

// Build a real captured handshake (ANonce from M1, SNonce+MIC from M2).
static const Handshake& seedHandshake() {
  hsReset();
  hsFeed(M1_FRAME, M1_LEN);
  hsFeed(M2_FRAME, M2_LEN);
  return hsGet();
}

void test_handshake_logged_as_captured() {
  etEvidenceClear();
  TEST_ASSERT_TRUE(etStart(KAT_BSSID, KAT_SSID, 9));
  etOnHandshake(seedHandshake());
  String j = etEvidenceJson();
  TEST_ASSERT_TRUE(j.indexOf("\"count\":1") >= 0);
  TEST_ASSERT_TRUE(j.indexOf("captured") >= 0);
  TEST_ASSERT_TRUE(j.indexOf("\"handshake\":true") >= 0);
}

void test_verify_correct_marks_row_and_finishes() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etOnHandshake(seedHandshake());
  etSetPhaseForTest(ET_TWIN);
  int n = etVerify(KAT_PASS);
  TEST_ASSERT_EQUAL(1, n);
  TEST_ASSERT_TRUE(etEvidenceJson().indexOf("correct") >= 0);
  TEST_ASSERT_EQUAL(ET_FINISH, etPhase());
}

void test_verify_wrong_marks_row_keeps_running() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etOnHandshake(seedHandshake());
  etSetPhaseForTest(ET_TWIN);
  int n = etVerify("wrongpass123");
  TEST_ASSERT_EQUAL(0, n);
  TEST_ASSERT_TRUE(etEvidenceJson().indexOf("wrong") >= 0);
  TEST_ASSERT_EQUAL(ET_TWIN, etPhase());
}

void test_dedup_same_victim_mac() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etOnHandshake(seedHandshake());
  etOnHandshake(seedHandshake());          // same STA MAC -> one row
  TEST_ASSERT_TRUE(etEvidenceJson().indexOf("\"count\":1") >= 0);
}

void test_csv_has_mac_and_header() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etOnHandshake(seedHandshake());
  char buf[512];
  etEvidenceCsv(buf, sizeof(buf));
  TEST_ASSERT_NOT_NULL(strstr(buf, "time_ms,sta_mac,handshake,result"));
  TEST_ASSERT_NOT_NULL(strstr(buf, ",yes,"));
}

void test_hc22000_export() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etOnHandshake(seedHandshake());
  uint8_t buf[1024];
  size_t n = etEvidenceHc22000(buf, sizeof(buf));
  TEST_ASSERT_GREATER_THAN(10, n);
  TEST_ASSERT_NOT_NULL(strstr((char*)buf, "WPA*02*"));
  // hashcat 22000 requires the MIC field ZEROED inside the EAPOL frame. The MIC
  // hex must therefore appear exactly once (the leading MIC field), not a second
  // time embedded in the EAPOL field.
  char mic[33]; static const char* H = "0123456789abcdef";
  for (int i = 0; i < 16; i++) { mic[2*i] = H[KAT_MIC[i] >> 4]; mic[2*i+1] = H[KAT_MIC[i] & 0xf]; }
  mic[32] = 0;
  int count = 0;
  for (char* p = strstr((char*)buf, mic); p; p = strstr(p + 1, mic)) count++;
  TEST_ASSERT_EQUAL(1, count);
}

void test_start_rejects_bad_mac() {
  TEST_ASSERT_FALSE(etStart("ZZ", "X", 6));
}

void test_start_rejects_ch0() {
  TEST_ASSERT_FALSE(etStart(KAT_BSSID, "X", 0));
}

void setup() {
  delay(1500);
  UNITY_BEGIN();
  RUN_TEST(test_handshake_logged_as_captured);
  RUN_TEST(test_verify_correct_marks_row_and_finishes);
  RUN_TEST(test_verify_wrong_marks_row_keeps_running);
  RUN_TEST(test_dedup_same_victim_mac);
  RUN_TEST(test_csv_has_mac_and_header);
  RUN_TEST(test_hc22000_export);
  RUN_TEST(test_start_rejects_bad_mac);
  RUN_TEST(test_start_rejects_ch0);
  UNITY_END();
}
void loop() {}
