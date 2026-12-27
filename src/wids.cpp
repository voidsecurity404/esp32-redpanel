// Rogue-AP / Evil-Twin detector — pure analysis, no WiFi/hardware calls, so the
// logic is unit-testable off-device. See wids.h for the detection model.
#include "wids.h"
#include <string.h>

static void emit(WidsAlert* a, const char* ssid, const char* kind, uint8_t sev, uint8_t count) {
  memset(a, 0, sizeof(*a));
  strncpy(a->ssid, ssid, sizeof(a->ssid) - 1);
  strncpy(a->kind, kind, sizeof(a->kind) - 1);
  a->sev = sev;
  a->count = count;
}

int widsAnalyze(const WidsAp* aps, int n, WidsAlert* out, int cap) {
  int alerts = 0;
  for (int i = 0; i < n && alerts < cap; i++) {
    if (aps[i].ssid[0] == '\0') continue;                 // hidden / broadcast-null SSID

    // Emit one alert per SSID: skip if this SSID already appeared earlier.
    bool seen = false;
    for (int j = 0; j < i; j++)
      if (strcmp(aps[j].ssid, aps[i].ssid) == 0) { seen = true; break; }
    if (seen) continue;

    // Walk the whole list for this SSID: count DISTINCT BSSIDs and note whether
    // the group mixes an open AP with a secured one (the evil-twin signature).
    uint8_t distinct = 0;
    bool hasOpen = false, hasSecured = false;
    for (int k = i; k < n; k++) {
      if (strcmp(aps[k].ssid, aps[i].ssid) != 0) continue;
      bool dup = false;
      for (int m = i; m < k; m++)
        if (strcmp(aps[m].ssid, aps[i].ssid) == 0 &&
            strcmp(aps[m].bssid, aps[k].bssid) == 0) { dup = true; break; }
      if (dup) continue;
      distinct++;
      if (aps[k].enc == 0) hasOpen = true; else hasSecured = true;
    }

    if (distinct < 2) continue;                           // single AP is not a clone

    if (hasOpen && hasSecured)
      emit(&out[alerts++], aps[i].ssid, "open-clone", WIDS_ALERT, distinct);
    else
      emit(&out[alerts++], aps[i].ssid, "dup-ssid", WIDS_INFO, distinct);
  }
  return alerts;
}
