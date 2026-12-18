#include "led.h"
#include <driver/gpio.h>
#include <esp_timer.h>
#include "config.h"

static esp_timer_handle_t timer = nullptr;
static LedMode current = LED_OFF;

static void drive(bool on) { gpio_set_level((gpio_num_t)PIN_LED, ((on ? 1 : 0) ^ LED_ACTIVE_LOW) ? 1 : 0); }

static void ledToggle(void *) {
  static bool on = false;
  on = !on;
  drive(on);
}

void ledMode(LedMode m) {
  if (m == current) return;
  current = m;
  if (!timer) {
    const esp_timer_create_args_t a = {.callback = ledToggle, .arg = nullptr, .dispatch_method = ESP_TIMER_TASK, .name = "led", .skip_unhandled_events = true};
    esp_timer_create(&a, &timer);
  }
  esp_timer_stop(timer);  // erro se não estava rodando: sem importância
  if (m == LED_OFF) {
    pinMode(PIN_LED, INPUT);  // solto: o LED apaga e não gasta no deep sleep
    return;
  }
  pinMode(PIN_LED, OUTPUT);
  drive(true);
  esp_timer_start_periodic(timer, m == LED_PORTAL ? 500000 : 125000);
}

void ledAck() {
  const LedMode keep = current;
  ledMode(LED_OFF);
  pinMode(PIN_LED, OUTPUT);
  for (int i = 0; i < 3; i++) { drive(true); delay(100); drive(false); delay(100); }
  pinMode(PIN_LED, INPUT);
  current = LED_OFF;
  if (keep != LED_OFF) ledMode(keep);
}
