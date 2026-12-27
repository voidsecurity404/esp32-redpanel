// Phase 4 — Bluetooth LE: passive scan + beacon spam (NimBLE).
//
// FOR AUTHORIZED TESTING / LAB USE ONLY.
#pragma once
#include <Arduino.h>

void bleInit();                 // init controller (call once in setup)
void bleTick();                 // periodic work (call from loop)

void bleScanStart(uint32_t secs);
void bleScanStop();
bool bleScanRunning();
String bleScanJson();           // discovered devices

void bleSpamStart(uint32_t secs);
void bleSpamStop();
bool bleSpamRunning();
uint32_t bleSpamSent();
