// Phase 3 — captive (evil) portal + credential capture.
//
// FOR AUTHORIZED PHISHING-AWARENESS EXERCISES ONLY, on people who have
// consented to the test. Capturing credentials otherwise is illegal.
#pragma once
#include <Arduino.h>

void portalInit();                                   // mount LittleFS
void portalTick();                                   // process DNS requests
bool portalStart(const String& ssid, const String& tmpl, uint8_t channel = 0);  // tmpl: "router"|"wifi"; channel 0 = default (loop-task only)
bool portalRequestStart(const String& ssid, const String& tmpl, uint8_t channel = 0);  // AsyncTCP-safe: defers portalStart to portalTick()
void portalStop();
bool portalRunning();

const char* portalPageHtml();                        // current fake page (raw template)
String portalPageRendered();                          // page with the cloned SSID injected
String portalRenderWifi(const String& ssid);          // Wi-Fi join prompt for an SSID
const char* portalDoneHtml();
void   portalCapture(const String& ip, const String& user,
                     const String& pass, const String& ua);
String portalCredsJson();                            // captured list + count
void   portalClearCreds();
