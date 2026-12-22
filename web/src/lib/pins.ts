import type { StationConfig } from '../types'
import { PIN_MAX, SCHEMA_DEFAULTS, USABLE_PINS as SCHEMA_PINS } from './schema'

/** Sensores de ambiente que a estação sabe ler. */
export const ENV_SENSORS = [
  { id: 0, label: 'Nenhum (só o sinal de vida)', hint: 'A estação não mede o ambiente; manda bateria e sinal de Wi-Fi no intervalo configurado.' },
  { id: 1, label: 'BME280 · temperatura, umidade e pressão', hint: 'I²C, endereço 0x76 (ou 0x77).' },
  { id: 4, label: 'AHT20 + BMP280 · temperatura, umidade e pressão', hint: 'Módulo combinado, I²C: AHT20 em 0x38 (temperatura e umidade) e BMP280 em 0x76 (ou 0x77), pressão.' },
] as const

export type PinKey = 'pin_sda' | 'pin_scl' | 'pin_wind' | 'pin_rain' | 'pin_vbat' | 'pin_i2c_pwr' | 'pin_vane_pwr' | 'pin_vbat_en'

export const PIN_DEFAULTS: Record<PinKey, number> = { pin_sda: SCHEMA_DEFAULTS.pin_sda, pin_scl: SCHEMA_DEFAULTS.pin_scl, pin_wind: SCHEMA_DEFAULTS.pin_wind, pin_rain: SCHEMA_DEFAULTS.pin_rain, pin_vbat: SCHEMA_DEFAULTS.pin_vbat, pin_i2c_pwr: SCHEMA_DEFAULTS.pin_i2c_pwr, pin_vane_pwr: SCHEMA_DEFAULTS.pin_vane_pwr, pin_vbat_en: SCHEMA_DEFAULTS.pin_vbat_en }

/** Valor de um pino opcional que não está em uso. */
export const PIN_NONE = 255

export const PINS: { key: PinKey; label: string; hint: string; optional?: boolean }[] = [
  { key: 'pin_sda', label: 'SDA (I²C)', hint: 'Dados do sensor de ambiente (BME280 ou AHT20 + BMP280) e da biruta (AS5600).' },
  { key: 'pin_scl', label: 'SCL (I²C)', hint: 'Clock dos mesmos sensores.' },
  { key: 'pin_wind', label: 'Anemômetro', hint: 'Saída do DRV5032 do rotor (push-pull, sem pull-up).' },
  { key: 'pin_rain', label: 'Pluviômetro', hint: 'Precisa acordar o chip do deep sleep: GPIO0 a 5.' },
  { key: 'pin_vbat', label: 'Bateria (ADC)', hint: 'Divisor de tensão da bateria: GPIO0 a 4 (ADC1). "Não usado" se a placa é alimentada só pela USB.', optional: true },
  { key: 'pin_i2c_pwr', label: 'Alimentação I²C', hint: 'VCC dos módulos I²C (AS5600 e sensor de ambiente): ligado acordada, desligado no deep sleep. Corta ~1,5 mA do AS5600 no sono. "Não usado" se o VCC vai no 3V3.', optional: true },
  { key: 'pin_vane_pwr', label: 'Alimentação da biruta', hint: 'VCC só do AS5600: o firmware o liga por ~10 ms a cada leitura de direção e o desliga (de 1,5 mA para ~0,05 mA no modo contínuo). Ligue o VCC do chip neste GPIO, direto, sem transistor (ele puxa menos de 7 mA). "Não usado" deixa a biruta ligada o tempo todo.', optional: true },
  { key: 'pin_vbat_en', label: 'Chave do divisor da bateria', hint: 'GPIO que liga o MOSFET do divisor só na hora de medir (GPIO1 na placa impressa do projeto). "Não usado" se o divisor fica ligado direto na bateria.', optional: true },
]

/** GPIOs do ESP32-C3 oferecidos nas listas: 8 e 9 são de boot, 11 a 17 da flash, 18 e 19 da USB. */
export const USABLE_PINS = SCHEMA_PINS

export const pinValue = (c: StationConfig, k: PinKey) => c[k] ?? PIN_DEFAULTS[k]

/** Mesmas regras do servidor e do firmware. Devolve o problema ou null. */
export function pinProblem(c: StationConfig): string | null {
  const used = PINS.map((p) => ({ ...p, v: pinValue(c, p.key) })).filter((p) => !(p.optional && p.v === PIN_NONE))
  const bad = used.find((p) => !USABLE_PINS.includes(p.v))
  if (bad) return `GPIO${bad.v} não pode ser usado em "${bad.label}": 8 e 9 são de boot, 11 a 17 da flash e 18 e 19 da USB.`
  for (let i = 0; i < used.length; i++) {
    for (let j = i + 1; j < used.length; j++) {
      if (used[i].v === used[j].v) return `GPIO${used[i].v} está em "${used[i].label}" e em "${used[j].label}": cada função precisa de um pino só dela.`
    }
  }
  if (pinValue(c, 'pin_rain') > PIN_MAX.pin_rain) return `O pluviômetro precisa de um pino que acorde do deep sleep: GPIO0 a ${PIN_MAX.pin_rain}.`
  if (pinValue(c, 'pin_vbat') !== PIN_NONE && pinValue(c, 'pin_vbat') > PIN_MAX.pin_vbat) return `A bateria precisa de um pino ADC1: GPIO0 a ${PIN_MAX.pin_vbat}.`
  return null
}
