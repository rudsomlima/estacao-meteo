import { BATTERY_CHEMS, INTEGER_FIELDS, LIMITS, READING_RANGES, SCHEMA_DEFAULTS, batteryPct } from './schema'

export interface Env {
  DB: D1Database
  ASSETS: Fetcher
  /** ponto de encontro do tempo real (WebSocket), veja hub.ts */
  HUB: DurableObjectNamespace
  /** Client ID do Google (público) e e-mails dos administradores, separados por vírgula: veja wrangler.toml */
  GOOGLE_CLIENT_ID?: string
  ADMIN_EMAILS?: string
  /** só em desenvolvimento (.dev.vars): "1" liga a entrada sem senha em localhost. Nunca defina em produção. */
  DEV_LOGIN?: string
  /** só para testes: aponta as chaves do Google para um servidor local */
  GOOGLE_JWKS_URL?: string
  ADMIN_TOKEN: string
  /** só para testes: aponta o Telegram para um servidor local */
  TELEGRAM_API?: string
}

type Num = number

export interface Config {
  interval_min: Num; wind_window_s: Num; gust_window_s: Num; samples: Num; wifi_timeout_s: Num
  mm_per_tip: Num; k_wind: Num; wind_offset: Num; dir_offset: Num; temp_offset: Num; hum_offset: Num; pres_offset: Num
  slow_below_v: Num; slow_factor: Num; critical_v: Num
  charge_above_v: Num; charge_interval_min: Num
  send_every: Num; continuous_wind: Num; rain_both_edges: Num; urgent_gust_kmh: Num; bench_min: Num; wifi_tx_save: Num; http_plain: Num
  idle_every: Num; env_sensor: Num; has_wind: Num; has_vane: Num; has_rain: Num; pin_sda: Num; pin_scl: Num; pin_wind: Num; pin_rain: Num; pin_vbat: Num; pin_i2c_pwr: Num; pin_vane_pwr: Num; pin_vbat_en: Num
  battery_chem: 'li' | 'lfp' | 'lipo' | 'aa'; battery_mah: Num
  version: Num
}

export const DEFAULT_CONFIG: Config = { ...SCHEMA_DEFAULTS, battery_chem: 'li', version: 1 }

/**
 * Lê a configuração guardada e completa os campos que ela ainda não tem (estações gravadas antes de o campo existir). Um sensor de
 * ambiente de uma opção que deixou de existir (2 e 3, até o firmware 0.8) vira o BME280; o 4 é o módulo AHT20 + BMP280.
 */
export const parseConfig = (raw: string): Config => {
  const c: Config = { ...DEFAULT_CONFIG, ...(JSON.parse(raw) as Partial<Config>) }
  if (c.env_sensor === 2 || c.env_sensor === 3) c.env_sensor = 1
  c.env_sensor = Math.min(c.env_sensor, LIMITS.env_sensor[1])
  return c
}

export const CHEMS = BATTERY_CHEMS
export const MAX_BATCH = 24 // leituras por envio nos formatos antigos (objetos e colunas)
export const MAX_BATCH_V3 = 100 // leituras por envio no formato 3 (diário na placa)
export const MAX_AGE_S = 7 * 86400 // leitura mais velha que isso, sem hora absoluta, é descartada
export const READINGS_DAYS = 400 // quanto tempo as leituras brutas ficam guardadas
export const MAX_AGE_ABS_S = READINGS_DAYS * 86400 // leitura com hora UTC vale até a retenção: a placa guarda ~250 dias
export const FUTURE_TOLERANCE_S = 600 // hora UTC adiantada mais que isso (relógio errado) é recusada

// limites, campos inteiros e padrões vêm de shared/board-schema.json (schema.ts, gerado)
export { INTEGER_FIELDS, LIMITS }

/** Medidas que podem faltar numa leitura: sensor não instalado ou sem resposta no ciclo. Bateria e sinal são obrigatórios. */
export const OPTIONAL_READINGS = ['temp', 'hum', 'pres', 'dir', 'wind', 'gust', 'rain']

/** Faixa física aceita por medida: shared/board-schema.json */
export { READING_RANGES }

/** Medidas novas do formato 3 e a faixa de cada uma (nome na API → faixa). Vazias são aceitas; fora da faixa viram vazias. */
export const EXTRA_RANGES: Record<string, [number, number]> = {
  tmin: READING_RANGES.temp, tmax: READING_RANGES.temp, dsd: [0, 180], gdir: [0, 360], gat: [0, 3600], rr: [0, 2000], n: [0, 100],
}

/** Abaixo disto não há célula ligada (placa na USB ou pino solto): o mesmo limite do firmware e do site. */
export const NO_BATTERY_V = 2

/** Eventos que a estação pode mandar. O servidor também grava "qc" (medidas descartadas pelo controle de qualidade). */
export const EVENT_KINDS = ['boot', 'ota_fail', 'ota_ok', 'bench', 'tls', 'north', 'wind_cal', 'info']

export const json = (body: unknown, status = 200, headers: Record<string, string> = {}) =>
  new Response(JSON.stringify(body), { status, headers: { 'content-type': 'application/json', 'cache-control': 'no-store', 'x-content-type-options': 'nosniff', ...headers } })

/** Curvas de bateria: shared/board-schema.json (as mesmas do site) */
export { batteryPct }

const CARD = ['N', 'NNE', 'NE', 'ENE', 'L', 'ESE', 'SE', 'SSE', 'S', 'SSO', 'SO', 'OSO', 'O', 'ONO', 'NO', 'NNO']
export const compass16 = (deg: number) => CARD[Math.round((((deg % 360) + 360) % 360) / 22.5) % 16]
