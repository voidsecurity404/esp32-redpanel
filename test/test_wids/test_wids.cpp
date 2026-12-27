#include <Arduino.h>
#include <unity.h>
#include <string.h>
#include "wids.h"

static WidsAp mk(const char* ssid, const char* bssid, uint8_t enc) {
  WidsAp a; memset(&a, 0, sizeof(a));
  strncpy(a.ssid, ssid, sizeof(a.ssid) - 1);
  strncpy(a.bssid, bssid, sizeof(a.bssid) - 1);
  a.enc = enc; a.rssi = -50; a.ch = 6;
  return a;
}
#define OPEN 0
#define WPA2 3

void test_open_clone_is_alert() {
  WidsAp aps[] = { mk("Home","AA:AA:AA:AA:AA:01",WPA2), mk("Home","AA:AA:AA:AA:AA:02",OPEN) };
  WidsAlert out[8];
  int n = widsAnalyze(aps, 2, out, 8);
  TEST_ASSERT_EQUAL(1, n);
  TEST_ASSERT_EQUAL_STRING("Home", out[0].ssid);
  TEST_ASSERT_EQUAL_STRING("open-clone", out[0].kind);
  TEST_ASSERT_EQUAL(WIDS_ALERT, out[0].sev);
  TEST_ASSERT_EQUAL(2, out[0].count);
}

void test_legit_mesh_is_info() {
  WidsAp aps[] = { mk("Mesh","BB:00:00:00:00:01",WPA2),
                   mk("Mesh","BB:00:00:00:00:02",WPA2),
                   mk("Mesh","BB:00:00:00:00:03",WPA2) };
  WidsAlert out[8];
  int n = widsAnalyze(aps, 3, out, 8);
  TEST_ASSERT_EQUAL(1, n);
  TEST_ASSERT_EQUAL_STRING("dup-ssid", out[0].kind);
  TEST_ASSERT_EQUAL(WIDS_INFO, out[0].sev);
  TEST_ASSERT_EQUAL(3, out[0].count);
}

void test_single_ap_no_alert() {
  WidsAp aps[] = { mk("Solo","CC:00:00:00:00:01",WPA2) };
  WidsAlert out[8];
  TEST_ASSERT_EQUAL(0, widsAnalyze(aps, 1, out, 8));
}

void test_same_bssid_not_duplicate() {
  // one AP seen twice (same BSSID) is not a clone
  WidsAp aps[] = { mk("Dup","DD:00:00:00:00:01",WPA2), mk("Dup","DD:00:00:00:00:01",WPA2) };
  WidsAlert out[8];
  TEST_ASSERT_EQUAL(0, widsAnalyze(aps, 2, out, 8));
}

void test_hidden_ssid_ignored() {
  WidsAp aps[] = { mk("","EE:00:00:00:00:01",OPEN), mk("","EE:00:00:00:00:02",WPA2) };
  WidsAlert out[8];
  TEST_ASSERT_EQUAL(0, widsAnalyze(aps, 2, out, 8));
}

void test_multiple_ssids_independent() {
  WidsAp aps[] = { mk("A","11:00:00:00:00:01",WPA2), mk("A","11:00:00:00:00:02",OPEN),
                   mk("B","22:00:00:00:00:01",WPA2), mk("Solo","33:00:00:00:00:01",WPA2) };
  WidsAlert out[8];
  int n = widsAnalyze(aps, 4, out, 8);
  TEST_ASSERT_EQUAL(1, n);                 // only A is an open-clone; B/Solo are single
  TEST_ASSERT_EQUAL_STRING("A", out[0].ssid);
  TEST_ASSERT_EQUAL(WIDS_ALERT, out[0].sev);
}

void setup() {
  delay(1500);
  UNITY_BEGIN();
  RUN_TEST(test_open_clone_is_alert);
  RUN_TEST(test_legit_mesh_is_info);
  RUN_TEST(test_single_ap_no_alert);
  RUN_TEST(test_same_bssid_not_duplicate);
  RUN_TEST(test_hidden_ssid_ignored);
  RUN_TEST(test_multiple_ssids_independent);
  UNITY_END();
}
void loop() {}
