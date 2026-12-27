#include <Arduino.h>
#include <unity.h>
#include <string.h>
#include "pmkid.h"
#include "../kat_vectors.h"

void test_parse_pmkid_from_m1() {
  pmkidReset();
  pmkidFeed(PMKID_M1_FRAME, PMKID_M1_LEN);
  TEST_ASSERT_TRUE(pmkidHave());
  TEST_ASSERT_EQUAL_UINT8_ARRAY(KAT_PMKID, pmkidGet().pmkid, 16);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(KAT_APMAC, pmkidGet().apMac, 6);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(KAT_STAMAC, pmkidGet().staMac, 6);
}

void test_m1_without_pmkid_ignored() {
  pmkidReset();
  pmkidFeed(M1_FRAME, M1_LEN);           // real M1 but empty key data -> no PMKID
  TEST_ASSERT_FALSE(pmkidHave());
}

void test_beacon_ignored() {
  pmkidReset();
  pmkidFeed(BEACON_FRAME, BEACON_LEN);
  TEST_ASSERT_FALSE(pmkidHave());
}

void test_m2_ignored() {
  pmkidReset();
  pmkidFeed(M2_FRAME, M2_LEN);           // STA->AP message 2 carries no PMKID
  TEST_ASSERT_FALSE(pmkidHave());
}

void test_target_filter() {
  uint8_t other[6] = {0x02, 0xff, 0xff, 0xff, 0xff, 0xff};
  pmkidReset();
  pmkidSetTarget(other);                 // not the KAT AP
  pmkidFeed(PMKID_M1_FRAME, PMKID_M1_LEN);
  TEST_ASSERT_FALSE(pmkidHave());
  pmkidSetTarget(KAT_APMAC);             // now the right AP
  pmkidFeed(PMKID_M1_FRAME, PMKID_M1_LEN);
  TEST_ASSERT_TRUE(pmkidHave());
}

void test_hc22000_format() {
  pmkidReset();
  pmkidSetTarget(nullptr);
  pmkidFeed(PMKID_M1_FRAME, PMKID_M1_LEN);
  uint8_t buf[256];
  size_t n = pmkidHc22000(KAT_SSID, buf, sizeof(buf));
  TEST_ASSERT_GREATER_THAN(10, n);
  TEST_ASSERT_NOT_NULL(strstr((char*)buf, "WPA*01*"));
  // the pmkid hex must be present
  TEST_ASSERT_NOT_NULL(strstr((char*)buf, "808182838485868788898a8b8c8d8e8f"));
  // essid "TestNet" hex, then three trailing empty fields
  TEST_ASSERT_NOT_NULL(strstr((char*)buf, "54657374" "4e6574" "***"));
}

void setup() {
  delay(1500);
  UNITY_BEGIN();
  RUN_TEST(test_parse_pmkid_from_m1);
  RUN_TEST(test_m1_without_pmkid_ignored);
  RUN_TEST(test_beacon_ignored);
  RUN_TEST(test_m2_ignored);
  RUN_TEST(test_target_filter);
  RUN_TEST(test_hc22000_format);
  UNITY_END();
}
void loop() {}
