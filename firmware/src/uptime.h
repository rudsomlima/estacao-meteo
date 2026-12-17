#pragma once
#include <Arduino.h>
#include <soc/esp32c3/rtc.h>

/**
 * Segundos pelo contador do RTC: segue no deep sleep e no reinício por software e NÃO salta quando o NTP acerta a hora.
 * É o relógio das idades de leituras e eventos. Com time(), o que era anotado antes do NTP chegava ao site com dias de atraso.
 */
inline uint32_t uptimeS() { return (uint32_t)(esp_rtc_get_time_us() / 1000000ULL); }
