#include <Arduino.h>
#include <unity.h>
#include <string.h>
#include "eviltwin.h"
#include "handshake.h"
#include "../kat_vectors.h"

#define KAT_BSSID "02:AA:BB:CC:DD:EE"
#define VIC_MAC   "11:22:33:44:55:66"

// Build the real AP's captured handshake (ANonce from M1, SNonce+MIC from M2).
static const Handshake& seedHandshake() {
  hsReset();
  hsFeed(M1_FRAME, M1_LEN);
  hsFeed(M2_FRAME, M2_LEN);
  return hsGet();
}

void test_harvest_plaintext_logged() {
  etEvidenceClear();
  TEST_ASSERT_TRUE(etStart(KAT_BSSID, KAT_SSID, 9));
  etHarvest(VIC_MAC, "hunter2pass");
  String j = etEvidenceJson();
  TEST_ASSERT_TRUE(j.indexOf("\"count\":1") >= 0);
  TEST_ASSERT_TRUE(j.indexOf("hunter2pass") >= 0);   // plaintext is visible
  TEST_ASSERT_TRUE(j.indexOf("captured") >= 0);      // no oracle yet -> unverified
}

void test_harvest_verified_correct_against_handshake() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etOnHandshake(seedHandshake());                    // oracle present
  etSetPhaseForTest(ET_TWIN);
  etHarvest(VIC_MAC, KAT_PASS);                       // the real password
  TEST_ASSERT_TRUE(etEvidenceJson().indexOf("correct") >= 0);
  TEST_ASSERT_EQUAL(ET_FINISH, etPhase());           // goal reached
}

void test_harvest_wrong_against_handshake() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etOnHandshake(seedHandshake());
  etSetPhaseForTest(ET_TWIN);
  etHarvest(VIC_MAC, "notthepassword");
  TEST_ASSERT_TRUE(etEvidenceJson().indexOf("wrong") >= 0);
  TEST_ASSERT_EQUAL(ET_TWIN, etPhase());             // keep running
}

void test_handshake_revalidates_earlier_harvest() {
  // Password typed before the handshake is captured must be verified once the
  // handshake (oracle) arrives.
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etSetPhaseForTest(ET_TWIN);
  etHarvest(VIC_MAC, KAT_PASS);                       // captured, not yet verified
  TEST_ASSERT_TRUE(etEvidenceJson().indexOf("captured") >= 0);
  etOnHandshake(seedHandshake());                     // oracle arrives
  TEST_ASSERT_TRUE(etEvidenceJson().indexOf("correct") >= 0);
}

void test_dedup_same_victim_mac() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etHarvest(VIC_MAC, "first");
  etHarvest(VIC_MAC, "second");                       // same MAC -> one row, latest pass
  String j = etEvidenceJson();
  TEST_ASSERT_TRUE(j.indexOf("\"count\":1") >= 0);
  TEST_ASSERT_TRUE(j.indexOf("second") >= 0);
}

void test_verify_candidate_against_oracle() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etOnHandshake(seedHandshake());
  TEST_ASSERT_TRUE(etHasHandshake());
  TEST_ASSERT_EQUAL(1, etVerify(KAT_PASS));           // the real password
  TEST_ASSERT_EQUAL(0, etVerify("wrongwrong"));
}

void test_csv_has_password_and_header() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etHarvest(VIC_MAC, "plainpw");
  char buf[512];
  etEvidenceCsv(buf, sizeof(buf));
  TEST_ASSERT_NOT_NULL(strstr(buf, "time_ms,sta_mac,password,result"));
  TEST_ASSERT_NOT_NULL(strstr(buf, "plainpw"));
}

void test_hc22000_export_from_oracle() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  etOnHandshake(seedHandshake());
  uint8_t buf[1024];
  size_t n = etEvidenceHc22000(buf, sizeof(buf));
  TEST_ASSERT_GREATER_THAN(10, n);
  TEST_ASSERT_NOT_NULL(strstr((char*)buf, "WPA*02*"));
  // MIC must appear once (leading field), zeroed inside the EAPOL frame.
  char mic[33]; static const char* H = "0123456789abcdef";
  for (int i = 0; i < 16; i++) { mic[2*i] = H[KAT_MIC[i] >> 4]; mic[2*i+1] = H[KAT_MIC[i] & 0xf]; }
  mic[32] = 0;
  int count = 0;
  for (char* p = strstr((char*)buf, mic); p; p = strstr(p + 1, mic)) count++;
  TEST_ASSERT_EQUAL(1, count);
}

void test_start_rejects_bad_mac() { TEST_ASSERT_FALSE(etStart("ZZ", "X", 6)); }
void test_start_rejects_ch0()     { TEST_ASSERT_FALSE(etStart(KAT_BSSID, "X", 0)); }

void setup() {
  delay(1500);
  UNITY_BEGIN();
  RUN_TEST(test_harvest_plaintext_logged);
  RUN_TEST(test_harvest_verified_correct_against_handshake);
  RUN_TEST(test_harvest_wrong_against_handshake);
  RUN_TEST(test_handshake_revalidates_earlier_harvest);
  RUN_TEST(test_dedup_same_victim_mac);
  RUN_TEST(test_verify_candidate_against_oracle);
  RUN_TEST(test_csv_has_password_and_header);
  RUN_TEST(test_hc22000_export_from_oracle);
  RUN_TEST(test_start_rejects_bad_mac);
  RUN_TEST(test_start_rejects_ch0);
  UNITY_END();
}
void loop() {}
