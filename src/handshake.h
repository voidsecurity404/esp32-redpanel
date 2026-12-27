// Captures a WPA2 4-way handshake (messages 1 & 2) from raw 802.11 frames
// seen in promiscuous mode, and exports the captured frames as PCAP.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "wpa_verify.h"

void hsReset();
// Feed one raw 802.11 frame (as delivered by the promiscuous RX callback).
void hsFeed(const uint8_t* frame, uint16_t len);
bool hsHave();                 // true once M1 (ANonce) and M2 (SNonce+MIC) seen
const Handshake& hsGet();
// Write a minimal PCAP (LINKTYPE_IEEE802_11) of the captured frames; returns bytes written.
size_t hsPcap(uint8_t* out, size_t cap);
