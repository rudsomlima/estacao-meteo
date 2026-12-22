#pragma once
#include <Arduino.h>
#include "schema_gen.h"   // limites e padrões: shared/board-schema.json (tools/gen_schema.py)

// ---------------- pinos (ESP32-C3) ----------------
// Os pinos dos sensores vêm da configuração (padrões abaixo; o site muda em Sensores e pinos). Só GPIO0-5 acordam do deep sleep.
// GPIO2, 8 e 9 são pinos de boot, 18 e 19 são da USB, 11-17 da flash.
constexpr uint8_t DEF_PIN_SDA = SCH_DEF_pin_sda;    // BME280 (0x76) e AS5600 (0x36)
constexpr uint8_t DEF_PIN_SCL = SCH_DEF_pin_scl;
constexpr uint8_t DEF_PIN_WIND = SCH_DEF_pin_wind;   // Hall DRV5032FA do anemômetro (saída push-pull, sem pull-up)
constexpr uint8_t DEF_PIN_RAIN = SCH_DEF_pin_rain;   // Hall DRV5032FA do pluviômetro, acorda do deep sleep
constexpr uint8_t DEF_PIN_VBAT = SCH_DEF_pin_vbat;   // ADC1, divisor de 2 resistores iguais e 100 nF para o GND
constexpr uint8_t DEF_PIN_VBAT_EN = SCH_DEF_pin_vbat_en;  // 255 = não usado. Gate do MOSFET que liga o divisor (nível alto = ligado)
constexpr uint32_t VBAT_SETTLE_MS = 5;   // divisor 10 k + 10 k com 100 nF: constante de 0,5 ms. Com 100 k + 100 k, use 30 ms
constexpr uint8_t DEF_PIN_VANE_PWR = SCH_DEF_pin_vane_pwr;  // 255 = não usado. VCC só do AS5600: o firmware o liga na hora de ler a direção e desliga em seguida
constexpr uint32_t VANE_START_MS = 10;   // do VCC do AS5600 ao ângulo válido (folha de dados: ~10 ms; MEDIR na bancada, ver pendencias-de-teste.md)
constexpr uint8_t DEF_PIN_I2C_PWR = SCH_DEF_pin_i2c_pwr;  // 255 = não usado (VCC no 3V3). VCC dos módulos I²C: alto acordada, baixo no deep sleep (o AS5600 não tem repouso)
constexpr int PIN_BOOT = 9;   // botão BOOT, nos 6 s depois de ligar: toque = modo calibração, segurar = portal Wi-Fi
constexpr uint32_t BOOT_WINDOW_MS = 6000;       // janela depois de ligar em que o BOOT é lido (NÃO segurá-lo ao ligar: modo de gravação)
constexpr uint32_t BOOT_HOLD_PORTAL_MS = 1500;  // apertado por mais que isto = portal; menos = modo calibração
// LED da placa, que pisca no portal (devagar) e no modo calibração (rápido). GPIO8 é o LED da SuperMini (aceso em nível baixo) e já fica
// fora dos pinos dos sensores. Outra placa: defina no platformio.ini, por exemplo build_flags = -DPIN_LED=10 -DLED_ACTIVE_LOW=0
#ifndef PIN_LED
#define PIN_LED 8
#endif
#ifndef LED_ACTIVE_LOW
#define LED_ACTIVE_LOW 1
#endif

constexpr float VBAT_DIV = 2.0f;        // relação do divisor (2 resistores iguais = 2,0)

// ---------------- sensor de ambiente (cfg.envSensor) ----------------
constexpr uint8_t ENV_NONE = 0;          // só o sinal de vida
constexpr uint8_t ENV_BME280 = 1;        // temperatura, umidade e pressão (0x76 ou 0x77)
constexpr uint8_t ENV_AHT20_BMP280 = 4;  // módulo combinado: AHT20 (0x38) mede temperatura e umidade; BMP280 (0x76 ou 0x77), a pressão
// Os valores 2 e 3 existiam até o 0.8 (outros sensores, já retirados) e valem BME280. O 4 é novo, para não confundir com eles.
constexpr uint8_t AHT20_ADDR = 0x38;

// ---------------- sensor de direção ----------------
constexpr uint8_t AS5600_ADDR = 0x36;
constexpr float DIR_SIGN = 1.0f;        // com o pino DIR da placa no GND; use -1 se a direção girar ao contrário

// ---------------- anemômetro ----------------
constexpr float CALM_MS = 0.5f;               // abaixo disso a biruta para em qualquer posição: direção não é informada
constexpr float WIND_PULSES_PER_REV = 1.0f;   // 3 ímãs em arco no rotor = 1 pulso longo por volta

// ---------------- rede ----------------
constexpr uint32_t PORTAL_TIMEOUT_S = 180;
// O HTTPS é validado com as raízes de src/roots.h (tools/make_roots.py). Se a validação falhar, os envios seguem assinados (a chave não viaja).

// Endereço do seu site embutido no firmware (assim o portal pede só a rede e o código de pareamento).
// Defina ao compilar: build_flags = -DDEFAULT_SERVER_URL=\"https://seu-site.workers.dev\"
#ifndef DEFAULT_SERVER_URL
#define DEFAULT_SERVER_URL ""
#endif

// ---------------- versão ----------------
// Mude a cada firmware que publicar pelo site: a estação só atualiza quando a versão publicada é DIFERENTE desta.
#ifndef FW_VERSION
#define FW_VERSION "0.9.1"
#endif

// ---------------- limites ----------------
constexpr uint8_t MAX_BATCH = 32;               // leituras na memória RTC ainda não gravadas no diário da flash (datalog.h)
constexpr uint8_t SEND_BLOCK = 48;              // leituras por envio (o servidor aceita até 100)
constexpr uint16_t MAX_WIND_SECONDS = 3600;     // maior janela de vento em uma medição
