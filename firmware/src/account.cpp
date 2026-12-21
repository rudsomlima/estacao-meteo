#include "account.h"
#include <soc/esp32c3/rtc.h>

static uint32_t nowMs() { return (uint32_t)(esp_rtc_get_time_us() / 1000ULL); }

RTC_DATA_ATTR static uint32_t rtcSpanStart = 0;
RTC_DATA_ATTR static uint32_t rtcAwake = 0, rtcWifi = 0, rtcLight = 0;
RTC_DATA_ATTR static uint16_t rtcAcctPulse = 0, rtcAcctRain = 0, rtcAcctSends = 0, rtcAcctFails = 0;
static uint32_t markMs = 0, markLight = 0;   // da acordada atual (não precisam atravessar o sono)

static void sat16(uint16_t &v) { if (v < 65535) v++; }

void acctReset() {
  rtcSpanStart = nowMs();
  rtcAwake = rtcWifi = rtcLight = 0;
  rtcAcctPulse = rtcAcctRain = rtcAcctSends = rtcAcctFails = 0;
  markMs = rtcSpanStart;
  markLight = 0;
}

void acctBoot(bool cold) {
  if (cold) acctReset();
  markMs = nowMs();
  markLight = rtcLight;
}

void acctTick() {
  const uint32_t t = nowMs();
  const uint32_t elapsed = t - markMs;
  const uint32_t light = rtcLight - markLight;
  rtcAwake += elapsed > light ? elapsed - light : 0;
  markMs = t;
  markLight = rtcLight;
}

void acctLight(uint32_t ms) { rtcLight += ms; }
void acctPulseWake(bool rain) { sat16(rain ? rtcAcctRain : rtcAcctPulse); }
void acctRainWake() { sat16(rtcAcctRain); }
void acctWifi(uint32_t ms) { rtcWifi += ms; }
void acctSend(bool ok) { sat16(ok ? rtcAcctSends : rtcAcctFails); }

AcctSnap acctSnapshot() {
  acctTick();
  return AcctSnap{(nowMs() - rtcSpanStart) / 1000, rtcAwake, rtcWifi, rtcLight, rtcAcctPulse, rtcAcctRain, rtcAcctSends, rtcAcctFails};
}
