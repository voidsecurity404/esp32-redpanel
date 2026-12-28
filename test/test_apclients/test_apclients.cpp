#include <Arduino.h>
#include <unity.h>
#include <string.h>
#include "apclients.h"

// Reference MACs
// first octet LSB must be 0 (unicast) for AP and STA to be accepted
static const uint8_t AP[6]    = {0xAA,0xBB,0xCC,0xDD,0xEE,0x01};
static const uint8_t STA[6]   = {0x12,0x34,0x56,0x78,0x9A,0xBC};
static const uint8_t OTHER[6] = {0x66,0x77,0x88,0x99,0xAA,0xBB};
static const uint8_t BCAST[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
static const uint8_t MCAST[6] = {0x01,0x00,0x5E,0x00,0x00,0xFB};

// Build a 24-byte 3-address data frame.
static void mkframe(uint8_t out[24], uint8_t fc0, uint8_t flags,
                    const uint8_t* a1, const uint8_t* a2, const uint8_t* a3) {
  memset(out, 0, 24);
  out[0] = fc0; out[1] = flags;
  memcpy(out + 4, a1, 6);
  memcpy(out + 10, a2, 6);
  memcpy(out + 16, a3, 6);
}

void test_to_ds_client_to_ap() {               // STA -> AP : a1=BSSID a2=STA
  uint8_t f[24]; mkframe(f, 0x08, 0x01, AP, STA, OTHER);
  uint8_t b[6], s[6];
  TEST_ASSERT_TRUE(apStaFromFrame(f, 24, b, s));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(AP, b, 6);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(STA, s, 6);
}

void test_from_ds_ap_to_client() {             // AP -> STA : a1=STA a2=BSSID
  uint8_t f[24]; mkframe(f, 0x08, 0x02, STA, AP, OTHER);
  uint8_t b[6], s[6];
  TEST_ASSERT_TRUE(apStaFromFrame(f, 24, b, s));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(AP, b, 6);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(STA, s, 6);
}

void test_ibss_no_ds() {                        // IBSS : a2=STA a3=BSSID
  uint8_t f[24]; mkframe(f, 0x08, 0x00, OTHER, STA, AP);
  uint8_t b[6], s[6];
  TEST_ASSERT_TRUE(apStaFromFrame(f, 24, b, s));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(AP, b, 6);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(STA, s, 6);
}

void test_qos_data_subtype_ok() {               // QoS data (subtype 8) still parses
  uint8_t f[24]; mkframe(f, 0x88, 0x01, AP, STA, OTHER);
  uint8_t b[6], s[6];
  TEST_ASSERT_TRUE(apStaFromFrame(f, 24, b, s));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(STA, s, 6);
}

void test_null_data_subtype_ok() {              // null func (subtype 4) = presence
  uint8_t f[24]; mkframe(f, 0x48, 0x01, AP, STA, OTHER);
  uint8_t b[6], s[6];
  TEST_ASSERT_TRUE(apStaFromFrame(f, 24, b, s));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(STA, s, 6);
}

void test_wds_rejected() {                      // 4-address WDS : ambiguous
  uint8_t f[24]; mkframe(f, 0x08, 0x03, AP, STA, OTHER);
  uint8_t b[6], s[6];
  TEST_ASSERT_FALSE(apStaFromFrame(f, 24, b, s));
}

void test_management_rejected() {               // beacon (type 0) is not a data frame
  uint8_t f[24]; mkframe(f, 0x80, 0x00, BCAST, AP, AP);
  uint8_t b[6], s[6];
  TEST_ASSERT_FALSE(apStaFromFrame(f, 24, b, s));
}

void test_broadcast_sta_rejected() {            // STA field is broadcast -> not a client
  uint8_t f[24]; mkframe(f, 0x08, 0x01, AP, BCAST, OTHER);
  uint8_t b[6], s[6];
  TEST_ASSERT_FALSE(apStaFromFrame(f, 24, b, s));
}

void test_multicast_sta_rejected() {            // multicast source is not a client
  uint8_t f[24]; mkframe(f, 0x08, 0x01, AP, MCAST, OTHER);
  uint8_t b[6], s[6];
  TEST_ASSERT_FALSE(apStaFromFrame(f, 24, b, s));
}

void test_too_short_rejected() {
  uint8_t f[24]; mkframe(f, 0x08, 0x01, AP, STA, OTHER);
  uint8_t b[6], s[6];
  TEST_ASSERT_FALSE(apStaFromFrame(f, 20, b, s));
}

void test_bssid_equals_sta_rejected() {
  uint8_t f[24]; mkframe(f, 0x08, 0x01, STA, STA, OTHER);
  uint8_t b[6], s[6];
  TEST_ASSERT_FALSE(apStaFromFrame(f, 24, b, s));
}

void setup() {
  delay(1500);
  UNITY_BEGIN();
  RUN_TEST(test_to_ds_client_to_ap);
  RUN_TEST(test_from_ds_ap_to_client);
  RUN_TEST(test_ibss_no_ds);
  RUN_TEST(test_qos_data_subtype_ok);
  RUN_TEST(test_null_data_subtype_ok);
  RUN_TEST(test_wds_rejected);
  RUN_TEST(test_management_rejected);
  RUN_TEST(test_broadcast_sta_rejected);
  RUN_TEST(test_multicast_sta_rejected);
  RUN_TEST(test_too_short_rejected);
  RUN_TEST(test_bssid_equals_sta_rejected);
  UNITY_END();
}
void loop() {}
