# Datasheets e parâmetros usados

Os PDFs não ficam no repositório (são dos fabricantes). Baixe sempre a revisão atual nos links abaixo. A tabela de cada chip resume **o que o projeto usa** dele e onde isso aparece. Os valores marcados com *conferir* foram tirados de memória: confirme no PDF antes de mudar hardware ou firmware por causa deles.

## ESP32-C3 (Espressif)

- Página e datasheet: <https://www.espressif.com/en/products/socs/esp32-c3>
- Manual técnico (registradores, sono, GPIO): <https://www.espressif.com/en/support/documents/technical-documents>

| Parâmetro | Valor | Onde o projeto usa |
|---|---|---|
| Pinos que acordam do deep sleep | GPIO0 a GPIO5 | Pluviômetro (`pin_rain`, máximo 5) |
| ADC1 | GPIO0 a GPIO4 | Bateria (`pin_vbat`, máximo 4) |
| Pinos de boot | GPIO2, GPIO8, GPIO9 | Ficam fora da lista de pinos (8 e 9) |
| Flash e USB | GPIO11 a 17; GPIO18 e 19 | Ficam fora da lista de pinos |
| Deep sleep | poucos µA (*conferir* na sua placa: o regulador e o LED somam mais) | [energia.md](energia.md) |
| Corrente de um GPIO | cerca de 20 mA no padrão, até 40 mA (*conferir*) | `pin_i2c_pwr` alimenta os módulos I²C (menos de 10 mA) |

## AS5600 (ams OSRAM) · biruta

- Página e datasheet: <https://ams-osram.com/products/sensor-solutions/position-sensors/ams-as5600-position-sensor>

| Parâmetro | Valor | Onde o projeto usa |
|---|---|---|
| Endereço I²C | 0x36, fixo | `AS5600_ADDR` em `firmware/src/config.h` |
| Alimentação | 3,0 a 3,6 V com VDD5V e VDD3V3 juntos, ou 4,5 a 5,5 V | Placa ligada em 3,3 V |
| Consumo | NOM 6,5 mA; LPM1 3,4; LPM2 1,8; LPM3 1,5 mA. **Não há modo de repouso** | Firmware usa LPM3; `pin_i2c_pwr` corta tudo no deep sleep; `pin_vane_pwr` o liga só na hora de ler (~10 ms de partida, *medir*) |
| Tempo para ligar | alguns ms (*conferir*) | `i2cPower()` espera 10 ms; `vaneStart()` tenta 5 vezes |
| Registradores | CONF 0x07-0x08, STATUS 0x0B, RAW ANGLE 0x0C-0x0D | STATUS e ângulo lidos numa transação só |
| Ímã | **diametral**, recomendado Ø6 × 2,5 mm; campo **vertical (Bz)** de 30 a 90 mT no silício, num círculo de 1 mm de raio; 0,5 a 3 mm de distância, conforme o ímã | Ímã axial 6 × 3 em pé funciona (é magnetizado de lado em relação ao chip); um diametral dá ângulo mais linear |
| Pino DIR | define o sentido; **não pode ficar solto** | DIR no GND ([sensores e fiação](montagem-3d-sensores-e-fiacao.md#as5600-biruta)) |

## DRV5032 (Texas Instruments) · anemômetro e pluviômetro

- Página e datasheet: <https://www.ti.com/product/DRV5032>

| Parâmetro | Valor | Onde o projeto usa |
|---|---|---|
| Versão | **FA** (`DRV5032FADBZR`, SOT-23): omnipolar, saída push-pull | Os dois sensores |
| Alimentação | 1,65 a 5,5 V, poucos µA em média | 3V3 direto; sem pull-up |
| Amostragem | cerca de 20 Hz (pior caso ~13 Hz) | **É o que limita o vento máximo** ([por que 3 ímãs](montagem-3d-sensores-e-fiacao.md#por-que-3-ímãs-e-até-que-vento-mede)) |
| Limiar | liga entre 1,5 e 4,8 mT, conforme a unidade | `campo.py` calcula o tempo ligado na faixa toda |
| Terminais SOT-23 | 1 VCC, 2 OUT, 3 GND (*conferir* no desenho do encapsulamento) | [sensores e fiação](montagem-3d-sensores-e-fiacao.md) |

A TI vende variantes com outra amostragem e outro tipo de saída. Uma variante mais rápida subiria o vento máximo, com mais consumo. Antes de trocar, confira a tabela de comparação de versões do datasheet e recalcule com `adaptacao_sensores_v2/fonte/campo.py`.

## BME280 (Bosch) · temperatura, umidade e pressão

- Página e datasheet: <https://www.bosch-sensortec.com/products/environmental-sensors/humidity-sensors-bme280/>

| Parâmetro | Valor | Onde o projeto usa |
|---|---|---|
| Endereço I²C | 0x76 (SDO no GND) ou 0x77 | [hardware.md](hardware.md) |
| Modo | forçado: mede e volta a dormir (~0,1 µA dormindo) | `firmware/src/sensors.cpp` |
| I²C | até 3,4 MHz | Barramento a 400 kHz |

## AHT20 (Aosong) e BMP280 (Bosch) · módulo combinado

- BMP280: <https://www.bosch-sensortec.com/products/environmental-sensors/pressure-sensors/bmp280/>. AHT20: folha de dados da Aosong (ASAIR).

| Parâmetro | Valor | Onde o projeto usa |
|---|---|---|
| AHT20, endereço | 0x38 (fixo) | `firmware/src/config.h` |
| AHT20, medida | comando `0xAC 0x33 0x00`, ~80 ms, 7 bytes com CRC-8 (0x31, partida 0xFF) | `firmware/src/env_math.h` |
| AHT20, exatidão | ±0,3 °C e ±2 % de umidade relativa | temperatura e umidade do módulo |
| BMP280, endereço | 0x76 (SDO no GND) ou 0x77; ID 0x58 | `firmware/src/sensors.cpp` |
| BMP280, exatidão | ±1 hPa de pressão absoluta, ±1 °C | pressão do módulo |
| BMP280, modo | forçado, x1, sem filtro (~7 ms) | `firmware/src/sensors.cpp` |

## Velocidade do barramento

O firmware usa **400 kHz** (modo rápido; os três chips aceitam). Com cabo longo até a biruta, pull-ups fracos ou leituras falhando (`AS5600 nao respondeu`), encurte o cabo (até cerca de 1 m) ou use pull-ups de 4,7 kΩ. Se não bastar, volte a 100 kHz em `Wire.setClock` no `firmware/src/main.cpp`.
