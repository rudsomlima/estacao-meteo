#include "guard.h"
#include <esp_sleep.h>
#include <esp_timer.h>
#include "settings.h"
#include "usblink.h"

constexpr uint32_t GUARD_MAGIC = 0x47524431;  // "GRD1"
constexpr uint32_t GUARD_SLEEP_S = 60;

// NOINIT: o deep sleep do vigia preserva a memória RTC e o boot seguinte precisa saber que veio dele
RTC_NOINIT_ATTR static uint32_t rtcGuardMark;
static bool firedBefore = false;
static bool checked = false;
static esp_timer_handle_t timer = nullptr;
static uint32_t armedFor = 0;

static void onExpire(void *) {
  // com um computador no cabo alguém está olhando: não derruba a porta USB, só volta a vigiar
  if (usbPlugged()) { esp_timer_start_once(timer, (uint64_t)armedFor * 1000000ULL); return; }
  rtcGuardMark = GUARD_MAGIC;
  esp_sleep_enable_timer_wakeup((uint64_t)GUARD_SLEEP_S * 1000000ULL);
  esp_deep_sleep_start();
}

static void check() {
  if (checked) return;
  checked = true;
  firedBefore = rtcGuardMark == GUARD_MAGIC;
  rtcGuardMark = 0;
}

bool guardFiredBefore() { check(); return firedBefore; }

void guardArm(uint32_t seconds) {
  check();
  if (!timer) {
    const esp_timer_create_args_t args = {.callback = onExpire, .arg = nullptr, .dispatch_method = ESP_TIMER_TASK, .name = "vigia", .skip_unhandled_events = true};
    if (esp_timer_create(&args, &timer) != ESP_OK) return;
  }
  esp_timer_stop(timer);  // erro se não estava armado: tudo bem
  armedFor = max<uint32_t>(seconds, 30);
  esp_timer_start_once(timer, (uint64_t)armedFor * 1000000ULL);
}

uint32_t guardBudgetS() {
  // vento + até ~6 tentativas de Wi-Fi/HTTPS no pior caso + folga para sensores, NTP e a confirmação da configuração
  return 240 + cfg.windWindowS + cfg.wifiTimeoutS * 6u;
}

void guardStop() {
  if (timer) esp_timer_stop(timer);
}
