#include <Arduino.h>
#include <unity.h>
#include "portal.h"

// The evil-twin / Wi-Fi portal must look like a native "join this network"
// password prompt: it names the cloned SSID and asks for the network password
// only — no account-style "Email" / "Verify your account" framing that would
// tip off a victim.
void test_wifi_page_shows_ssid() {
  String p = portalRenderWifi("Mostbyte_IoT");
  TEST_ASSERT_NOT_EQUAL(-1, p.indexOf("Mostbyte_IoT"));
}

void test_wifi_page_is_password_prompt_not_account() {
  String p = portalRenderWifi("Mostbyte_IoT");
  TEST_ASSERT_EQUAL(-1, p.indexOf("Email"));
  TEST_ASSERT_EQUAL(-1, p.indexOf("Verify your account"));
  TEST_ASSERT_EQUAL(-1, p.indexOf("Free Wi-Fi"));
  TEST_ASSERT_NOT_EQUAL(-1, p.indexOf("name=p"));   // still posts the password
}

void test_wifi_page_escapes_ssid() {
  String p = portalRenderWifi("a<b&\"c");
  TEST_ASSERT_NOT_EQUAL(-1, p.indexOf("a&lt;b&amp;&quot;c"));
  TEST_ASSERT_EQUAL(-1, p.indexOf("a<b&\"c"));       // never the raw, unescaped form
}

void setup() {
  delay(1500);
  UNITY_BEGIN();
  RUN_TEST(test_wifi_page_shows_ssid);
  RUN_TEST(test_wifi_page_is_password_prompt_not_account);
  RUN_TEST(test_wifi_page_escapes_ssid);
  UNITY_END();
}
void loop() {}
