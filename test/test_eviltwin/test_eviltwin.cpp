#include <Arduino.h>
#include <unity.h>
#include <string.h>
#include "eviltwin.h"
#include "handshake.h"
#include "../kat_vectors.h"

#define KAT_BSSID "02:AA:BB:CC:DD:EE"
#define KAT_STA   "06:11:22:33:44:55"

static void seedHandshake() {
  hsReset();
  hsFeed(M1_FRAME, M1_LEN);
  hsFeed(M2_FRAME, M2_LEN);
}

void test_harvest_correct_sets_finish() {
  etEvidenceClear();
  TEST_ASSERT_TRUE(etStart(KAT_BSSID, KAT_SSID, 9));
  seedHandshake();
  etSetPhaseForTest(ET_TWIN);
  etHarvest(KAT_STA, KAT_PASS);
  TEST_ASSERT_EQUAL(ET_FINISH, etPhase());
}

void test_harvest_wrong_keeps_running() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  seedHandshake();
  etSetPhaseForTest(ET_TWIN);
  etHarvest(KAT_STA, "wrongpass123");
  TEST_ASSERT_EQUAL(ET_TWIN, etPhase());
}

void test_harvest_no_handshake_unverified() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  hsReset();                       // no handshake captured
  etSetPhaseForTest(ET_TWIN);
  etHarvest(KAT_STA, "whatever1");
  TEST_ASSERT_TRUE(etEvidenceJson().indexOf("unverified") >= 0);
}

void test_csv_escapes_comma_quote() {
  etEvidenceClear();
  etStart(KAT_BSSID, KAT_SSID, 9);
  seedHandshake();
  etSetPhaseForTest(ET_TWIN);
  etHarvest(KAT_STA, "a,b\"c12345");
  char buf[512];
  etEvidenceCsv(buf, sizeof(buf));
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"a,b\"\"c12345\""));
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
  RUN_TEST(test_harvest_correct_sets_finish);
  RUN_TEST(test_harvest_wrong_keeps_running);
  RUN_TEST(test_harvest_no_handshake_unverified);
  RUN_TEST(test_csv_escapes_comma_quote);
  RUN_TEST(test_start_rejects_bad_mac);
  RUN_TEST(test_start_rejects_ch0);
  UNITY_END();
}
void loop() {}
