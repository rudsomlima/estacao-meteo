// GERADO por tools/gen_schema.py a partir de shared/board-schema.json. Não edite à mão.

export const LIMITS: Record<string, [number, number]> = {
  interval_min: [1, 60],
  wind_window_s: [2, 30],
  gust_window_s: [1, 10],
  samples: [1, 32],
  wifi_timeout_s: [4, 30],
  mm_per_tip: [0.01, 2],
  k_wind: [0.05, 3],
  wind_offset: [0, 2],
  dir_offset: [0, 359.99],
  temp_offset: [-10, 10],
  hum_offset: [-20, 20],
  pres_offset: [-20, 20],
  slow_below_v: [0, 4.2],
  slow_factor: [1, 12],
  critical_v: [0, 4.0],
  charge_above_v: [0, 5],
  charge_interval_min: [1, 60],
  send_every: [1, 12],
  continuous_wind: [0, 1],
  urgent_gust_kmh: [0, 200],
  bench_min: [0, 30],
  wifi_tx_save: [0, 1],
  http_plain: [0, 1],
  idle_every: [1, 12],
  env_sensor: [0, 4],
  has_wind: [0, 1],
  has_vane: [0, 1],
  has_rain: [0, 1],
  rain_both_edges: [0, 1],
  battery_mah: [100, 100000],
  pin_sda: [0, 21],
  pin_scl: [0, 21],
  pin_wind: [0, 21],
  pin_rain: [0, 21],
  pin_vbat: [0, 255],
  pin_i2c_pwr: [0, 255],
  pin_vane_pwr: [0, 255],
  pin_vbat_en: [0, 255],
}
export const INTEGER_FIELDS = ['interval_min', 'wind_window_s', 'gust_window_s', 'samples', 'wifi_timeout_s', 'slow_factor', 'charge_interval_min', 'send_every', 'continuous_wind', 'urgent_gust_kmh', 'bench_min', 'wifi_tx_save', 'http_plain', 'idle_every', 'env_sensor', 'has_wind', 'has_vane', 'has_rain', 'rain_both_edges', 'pin_sda', 'pin_scl', 'pin_wind', 'pin_rain', 'pin_vbat', 'pin_i2c_pwr', 'pin_vane_pwr', 'pin_vbat_en']
export const SCHEMA_DEFAULTS = {
  interval_min: 10,
  wind_window_s: 8,
  gust_window_s: 3,
  samples: 8,
  wifi_timeout_s: 10,
  mm_per_tip: 0.64,
  k_wind: 1.4,
  wind_offset: 0,
  dir_offset: 0,
  temp_offset: 0,
  hum_offset: 0,
  pres_offset: 0,
  slow_below_v: 3.55,
  slow_factor: 3,
  critical_v: 3.2,
  charge_above_v: 0,
  charge_interval_min: 5,
  send_every: 3,
  continuous_wind: 1,
  urgent_gust_kmh: 0,
  bench_min: 2,
  wifi_tx_save: 0,
  http_plain: 0,
  idle_every: 1,
  env_sensor: 1,
  has_wind: 1,
  has_vane: 1,
  has_rain: 1,
  rain_both_edges: 1,
  battery_mah: 3000,
  pin_sda: 6,
  pin_scl: 7,
  pin_wind: 4,
  pin_rain: 3,
  pin_vbat: 0,
  pin_i2c_pwr: 255,
  pin_vane_pwr: 255,
  pin_vbat_en: 255,
}
export const USABLE_PINS = [0, 1, 2, 3, 4, 5, 6, 7, 10, 20, 21]
/** Maior GPIO aceito por função: a chuva precisa acordar do deep sleep, a bateria ser ADC1. */
export const PIN_MAX: Record<string, number> = {
  pin_rain: 5,
  pin_vbat: 4,
}
export const BATTERY_CHEMS = ['li', 'lfp', 'lipo', 'aa']
/** Tensão em repouso (V) -> carga (%), por química. */
export const BATTERY_CURVES: Record<string, [number, number][]> = {
  li: [[3.0, 0], [3.3, 5], [3.5, 15], [3.6, 28], [3.7, 45], [3.8, 60], [3.9, 72], [4.0, 85], [4.1, 94], [4.2, 100]],
  lfp: [[2.8, 0], [3.0, 5], [3.2, 20], [3.25, 40], [3.3, 70], [3.35, 90], [3.45, 97], [3.6, 100]],
  lipo: [[3.3, 0], [3.5, 15], [3.6, 28], [3.7, 45], [3.8, 60], [3.9, 72], [4.0, 85], [4.1, 94], [4.2, 100]],
  aa: [[2.0, 0], [2.2, 10], [2.4, 25], [2.6, 45], [2.8, 65], [3.0, 85], [3.2, 100]],
}
/** Faixa física aceita por medida, nas unidades do envio. */
export const READING_RANGES: Record<string, [number, number]> = {
  temp: [-60, 90],
  hum: [0, 100],
  pres: [300, 1100],
  wind: [0, 120],
  gust: [0, 150],
  dir: [0, 360],
  rain: [0, 200],
  vbat: [0, 5],
  rssi: [-120, 0],
}

/** Carga (%) pela tensão em repouso, interpolando a curva da química (Li-ion se a química for desconhecida). */
export function batteryPct(v: number, chem: string): number {
  const c = BATTERY_CURVES[chem] ?? BATTERY_CURVES.li
  if (!(v > c[0][0])) return 0
  for (let i = 1; i < c.length; i++) {
    if (v <= c[i][0]) {
      const [v0, p0] = c[i - 1], [v1, p1] = c[i]
      return Math.round(p0 + ((v - v0) / (v1 - v0)) * (p1 - p0))
    }
  }
  return 100
}
