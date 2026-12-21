import type { StationConfig } from '../types'

/**
 * Modelo de consumo por ciclo. Os números são estimativas de folha de dados e
 * precisam ser trocados pelo que você medir com um multímetro de µA.
 */
export const HW = {
  sleep_mA: 0.012, // ESP32-C3 em deep sleep + regulador + divisor da bateria
  light_mA: 0.15, // ESP32-C3 em light sleep
  pulse_mA: 0.1, // média extra das acordadas a cada pulso do anemômetro (~6 pulsos/s)
  vane_mA: 1.5, // AS5600 em LPM3: ligado o tempo todo, a menos que o VCC dos módulos I²C venha do pino pin_i2c_pwr
  vane_pulse_mA: 0.07, // AS5600 com o VCC num pino (pin_vane_pwr): 6,5 mA por ~10 ms a cada leitura de direção, 1 por segundo
  cpu_mA: 25, // ESP32-C3 acordada a 80 a 160 MHz, sem Wi-Fi
  boot_s: 0.4, boot_mA: 35,
  sample_s: 0.04, sample_mA: 6, // BME280 por amostra
  wifi_tx_save: 0.9, // com a potência de transmissão reduzida (sinal bom) a média do Wi-Fi cai ~10 %: estimativa, meça no seu local
  wifi_s: 2.6, wifi_mA: 110, // conectar com BSSID/canal salvos + POST
  tls_s: 0.7, // o aperto de mão TLS que o HTTP assinado (http_plain) dispensa: estimativa de 0,5 a 1 s, meça no seu local
  rain_wake_s: 0.06, rain_wake_mA: 30, rain_tips_per_day: 20,
  derate: 0.8, // só 80 % da capacidade nominal é aproveitável
}

export interface Phase { key: string; label: string; seconds: number; mA: number; color: string }

type CycleCfg = Pick<StationConfig, 'interval_min' | 'wind_window_s' | 'samples' | 'battery_mah' | 'send_every' | 'continuous_wind'> & { wifi_tx_save?: number; http_plain?: number; has_vane?: number; pin_i2c_pwr?: number; pin_vane_pwr?: number }

/** Corrente da biruta (AS5600) acordada e no deep sleep, conforme o corte da alimentação. */
function vaneCurrents(cfg: CycleCfg) {
  const hasVane = (cfg.has_vane ?? 1) === 1
  // com o VCC da biruta num pino próprio, o firmware a liga só na hora de ler (10 ms por leitura; 4 leituras por segundo em janelas de até 30 s)
  const pinned = hasVane && (cfg.pin_vane_pwr ?? 255) !== 255
  const vaneMA = !hasVane ? 0 : pinned ? HW.vane_pulse_mA * (!cfg.continuous_wind && cfg.wind_window_s <= 30 ? 4 : 1) : HW.vane_mA
  // com a alimentação I²C num pino (255 = não usado), o AS5600 desliga no deep sleep
  const sleepMA = pinned || (cfg.pin_i2c_pwr ?? 255) !== 255 ? 0 : vaneMA
  return { pinned, vaneMA, sleepMA }
}

export function cycle(cfg: CycleCfg) {
  const total = cfg.interval_min * 60
  const { pinned: vanePinned, vaneMA, sleepMA: vaneSleepMA } = vaneCurrents(cfg)
  const windMA = HW.light_mA + HW.pulse_mA + vaneMA
  const continuous = cfg.continuous_wind === 1
  const send = Math.max(1, cfg.send_every)
  const phases: Phase[] = []

  if (!continuous) phases.push({ key: 'boot', label: 'boot', seconds: HW.boot_s, mA: HW.boot_mA, color: '#fbbf24' })
  phases.push({ key: 'sample', label: 'sensores', seconds: HW.sample_s * cfg.samples, mA: HW.sample_mA, color: '#4ade80' })
  // o Wi-Fi só liga a cada `send` ciclos: o tempo médio por ciclo é a fração
  phases.push({ key: 'wifi', label: send > 1 ? `Wi-Fi (1 a cada ${send})` : 'Wi-Fi', seconds: (HW.wifi_s - (cfg.http_plain === 1 ? HW.tls_s : 0)) / send, mA: HW.wifi_mA * (cfg.wifi_tx_save === 1 ? HW.wifi_tx_save : 1), color: '#fb923c' })

  const fixed = phases.reduce((s, p) => s + p.seconds, 0)
  if (continuous) {
    phases.push({ key: 'lsleep', label: 'light sleep contando vento', seconds: Math.max(0, total - fixed), mA: windMA, color: '#38bdf8' })
  } else {
    phases.push({ key: 'wind', label: 'janela de vento (light sleep)', seconds: cfg.wind_window_s, mA: windMA, color: '#38bdf8' })
    const active = fixed + cfg.wind_window_s
    phases.push({ key: 'sleep', label: 'deep sleep', seconds: Math.max(0, total - active), mA: HW.sleep_mA + vaneSleepMA, color: '#2b353a' })
  }

  const mAs = phases.reduce((s, p) => s + p.seconds * p.mA, 0) / total
  const rainMA = continuous ? 0 : (HW.rain_tips_per_day * HW.rain_wake_s * HW.rain_wake_mA) / 86400
  // boot, sensores e Wi-Fi também acontecem com o AS5600 ligado em repouso
  const awakeVane = vanePinned ? 0 : (fixed / total) * vaneMA
  const avg = mAs + rainMA + awakeVane
  const days = (cfg.battery_mah * HW.derate) / avg / 24
  return { phases, total, avg, days, continuous }
}

/** Uma linha de /api/stations/:id/energy: o que a placa somou de tempo em cada estado entre dois envios bons (firmware 0.8). */
export interface EnergyRow { ts: number; span_s: number; awake_ms: number; wifi_ms: number; light_ms: number; pulse_wakes: number; rain_wakes: number; sends: number; fails: number }

/**
 * Consumo médio medido pelos tempos que a placa conta, com as correntes de HW (estimativas de folha de dados, não medidas com amperímetro):
 * a conta é tão boa quanto elas, mas os TEMPOS são reais, e é aí que a estimativa do `cycle()` costuma errar (Wi-Fi mais longo, falhas, recuo).
 */
export function measuredEnergy(rows: EnergyRow[], cfg: CycleCfg) {
  const span = rows.reduce((s, r) => s + r.span_s, 0)
  if (span <= 0) return null
  const awake = rows.reduce((s, r) => s + r.awake_ms, 0) / 1000
  const wifi = Math.min(awake, rows.reduce((s, r) => s + r.wifi_ms, 0) / 1000)
  const light = rows.reduce((s, r) => s + r.light_ms, 0) / 1000
  const deep = Math.max(0, span - awake - light)
  const { vaneMA, sleepMA } = vaneCurrents(cfg)
  const mAs = (awake - wifi) * (HW.cpu_mA + vaneMA) + wifi * HW.wifi_mA * (cfg.wifi_tx_save === 1 ? HW.wifi_tx_save : 1) + light * (HW.light_mA + HW.pulse_mA + vaneMA) + deep * (HW.sleep_mA + sleepMA)
  const avg = mAs / span
  return {
    avg, mAhDay: avg * 24, spanH: span / 3600,
    awakePct: (awake / span) * 100, wifiPct: (wifi / span) * 100, lightPct: (light / span) * 100,
    sends: rows.reduce((s, r) => s + r.sends, 0), fails: rows.reduce((s, r) => s + r.fails, 0),
    days: (cfg.battery_mah * HW.derate) / avg / 24,
  }
}
