import { serverNow } from './clock'
import type { Reading } from '../types'
import { dayStart, localTzMinutes } from './daily'

const DIRS = ['N', 'NNE', 'NE', 'ENE', 'L', 'ESE', 'SE', 'SSE', 'S', 'SSO', 'SO', 'OSO', 'O', 'ONO', 'NO', 'NNO']
/** Rumo em 16 pontos; "—" quando não há direção (estação sem biruta). */
export const compass16 = (deg: number) => (Number.isFinite(deg) ? DIRS[Math.round((((deg % 360) + 360) % 360) / 22.5) % 16] : '—')

export const kmh = (ms: number) => ms * 3.6

/** Abaixo disto é calmaria: a biruta para em qualquer posição e a estação não informa direção (o mesmo do firmware). */
export const CALM_MS = 0.5

const BEAUFORT = [0.3, 1.6, 3.4, 5.5, 8, 10.8, 13.9, 17.2, 20.8, 24.5, 28.5, 32.7]
const BEAUFORT_NAME = [
  'Calmaria', 'Aragem', 'Brisa leve', 'Brisa fraca', 'Brisa moderada', 'Brisa forte',
  'Vento fresco', 'Vento forte', 'Ventania', 'Ventania forte', 'Tempestade', 'Tempestade violenta', 'Furacão',
]
export function beaufort(ms: number) {
  const n = BEAUFORT.findIndex((limit) => ms < limit)
  const f = n === -1 ? 12 : n
  return { n: f, name: BEAUFORT_NAME[f] }
}

/** Ponto de orvalho (Magnus). */
export function dewPoint(t: number, rh: number) {
  const a = 17.62, b = 243.12
  const g = Math.log(Math.max(rh, 1) / 100) + (a * t) / (b + t)
  return (b * g) / (a - g)
}

/** Temperatura aparente (Steadman, com vento). Sem vento (estação sem anemômetro) considera calmaria; sem umidade, não dá para calcular. */
export function feelsLike(t: number, rh: number, windMs: number) {
  if (!Number.isFinite(rh)) return NaN
  const e = (rh / 100) * 6.105 * Math.exp((17.27 * t) / (237.7 + t))
  return t + 0.33 * e - 0.7 * (Number.isFinite(windMs) ? windMs : 0) - 4
}

/**
 * Pressão reduzida ao nível do mar (hPa): fórmula hipsométrica com a temperatura da estação e o gradiente padrão de
 * 0,0065 K/m. É a pressão que se compara entre estações em altitudes diferentes (a 900 m a pressão da estação fica ~100 hPa
 * abaixo da do litoral). Sem temperatura, usa 15 °C (atmosfera padrão).
 */
export function seaLevelPressure(p: number, altM: number, tC: number) {
  if (!Number.isFinite(p)) return NaN
  if (!Number.isFinite(altM) || altM === 0) return p
  const t = Number.isFinite(tC) ? tC : 15
  return p * Math.pow(1 - (0.0065 * altM) / (t + 0.0065 * altM + 273.15), -5.257)
}

/**
 * Variação de uma medida nas últimas `hours` horas (a tendência barométrica da OMM usa 3 h). Precisa de uma leitura de
 * referência a até 30 min do início da janela: sem ela devolve NaN, em vez de comparar com o que houver.
 */
export function trend(readings: Reading[], pick: (r: Reading) => number, hours = 3) {
  const valid = readings.filter((r) => Number.isFinite(pick(r)))
  if (valid.length < 2) return NaN
  const last = valid[valid.length - 1]
  const target = last.ts - hours * 3600
  let ref: Reading | null = null
  for (const r of valid) if (r.ts <= target + 1800 && (!ref || Math.abs(r.ts - target) < Math.abs(ref.ts - target))) ref = r
  return ref && ref !== last ? pick(last) - pick(ref) : NaN
}

/** Características da tendência barométrica em 3 h (faixas do Met Office, usadas nos boletins sinóticos). */
export function pressureTendency(d3h: number): { word: string; level: -3 | -2 | -1 | 0 | 1 | 2 | 3 } | null {
  if (!Number.isFinite(d3h)) return null
  const a = Math.abs(d3h)
  const s = d3h < 0 ? -1 : 1
  if (a < 0.5) return { word: 'estável', level: 0 }
  if (a < 1.6) return { word: s < 0 ? 'caindo devagar' : 'subindo devagar', level: (s * 1) as -1 | 1 }
  if (a < 3.6) return { word: s < 0 ? 'caindo' : 'subindo', level: (s * 2) as -2 | 2 }
  return { word: s < 0 ? 'caindo rápido' : 'subindo rápido', level: (s * 3) as -3 | 3 }
}

export interface DayStats {
  tMin: number; tMax: number; gustMax: number; rainDay: number; rainHour: number; windAvg: number
}
const finite = (a: number[]) => a.filter((v) => Number.isFinite(v))
const sum = (a: number[]) => a.reduce((s, v) => s + v, 0)
/** Sensor desligado (vento, rajada, chuva) manda NaN (veja fixNulls em lib/api.ts): soma e média ignoram, sem virar NaN. */
export function dayStats(readings: Reading[], offsetMin = localTzMinutes()): DayStats {
  const now = readings[readings.length - 1]
  const start = dayStart(now.ts, offsetMin)
  const today = readings.filter((r) => r.ts >= start)
  const set = today.length ? today : [now]
  const hour = readings.filter((r) => r.ts > now.ts - 3600)
  const gusts = finite(set.map((r) => r.gust)), winds = finite(set.map((r) => r.wind))
  const temps = finite(set.map((r) => r.temp))
  return {
    tMin: temps.length ? Math.min(...temps) : NaN,
    tMax: temps.length ? Math.max(...temps) : NaN,
    gustMax: gusts.length ? Math.max(...gusts) : 0,
    rainDay: sum(finite(set.map((r) => r.rain))),
    rainHour: sum(finite(hour.map((r) => r.rain))),
    windAvg: winds.length ? sum(winds) / winds.length : 0,
  }
}

/** Frequência por setor (16) e velocidade média, para a rosa dos ventos. */
export function windRose(readings: Reading[]) {
  const bins = Array.from({ length: 16 }, () => ({ n: 0, sum: 0 }))
  for (const r of readings) {
    if (!Number.isFinite(r.wind) || r.wind < CALM_MS || !Number.isFinite(r.dir)) continue
    const i = Math.round((((r.dir % 360) + 360) % 360) / 22.5) % 16
    bins[i].n++
    bins[i].sum += r.wind
  }
  const total = bins.reduce((s, b) => s + b.n, 0) || 1
  return bins.map((b) => ({ freq: b.n / total, avg: b.n ? b.sum / b.n : 0 }))
}

/** Idade até o segundo: "há 45s", "há 2min10s", "há 3h12min08s", "há 2d4h10min05s". */
export function ago(ts: number, now = serverNow()) {
  let s = Math.max(0, Math.floor(now - ts))
  const d = Math.floor(s / 86400); s -= d * 86400
  const h = Math.floor(s / 3600); s -= h * 3600
  const m = Math.floor(s / 60); s -= m * 60
  const parts: string[] = []
  if (d) parts.push(`${d}d`)
  if (d || h) parts.push(`${h}h`)
  if (d || h || m) parts.push(`${d || h ? String(m).padStart(2, '0') : m}min`)
  parts.push(`${d || h || m ? String(s).padStart(2, '0') : s}s`)
  return `há ${parts.join('')}`
}

/** Visto há pouco: a placa falou com o servidor, mesmo sem leitura de sensor (por exemplo, sem BME280). */
/** Tempo esperado entre dois contatos da estação: intervalo × leituras por envio (ela junta N leituras antes de mandar). */
export const contactS = (c: { interval_min: number; send_every?: number; idle_every?: number; env_sensor?: number }) =>
  c.interval_min * 60 * Math.max(1, c.env_sensor === 0 ? (c.idle_every ?? 1) : (c.send_every ?? 1))
/** Passou disto sem contato: atrasada. 2,5 contatos + 1 min de folga, a mesma regra do alerta de offline do servidor. */
export const lateAfterS = (c: { interval_min: number; send_every?: number; idle_every?: number; env_sensor?: number }, bk = 0) =>
  Math.max(contactS(c) * 2.5 + 60, bk > 0 ? 5400 : 0) // em recuo (internet ruim) a placa só tenta de hora em hora

/** A estação falou com o servidor dentro do esperado (o envio pode ser só o sinal de vida, sem leitura de sensor). */
export function isSeen(s: { last_seen: number | null; sync?: { bk: number } | null; config: { interval_min: number; send_every?: number } }, now = serverNow()) {
  return !!s.last_seen && now - s.last_seen < lateAfterS(s.config, s.sync?.bk)
}

/** Qualidade do sinal Wi-Fi a partir do RSSI (dBm). */
export const wifiLabel = (rssi: number) => (rssi >= -60 ? 'ótimo' : rssi >= -70 ? 'bom' : rssi >= -80 ? 'fraco' : 'muito fraco')
export const wifiColor = (rssi: number) => (rssi >= -60 ? '#4ade80' : rssi >= -70 ? '#a3e635' : rssi >= -80 ? '#fbbf24' : '#f87171')

/** Online: o último contato (envio ou sinal de vida) ou, sem ele, a última leitura está dentro do esperado. */
export function isOnline(s: { last_seen?: number | null; sync?: { bk: number } | null; latest: { ts: number } | null; config: { interval_min: number; send_every?: number } }, now = serverNow()) {
  const t = Math.max(s.last_seen ?? 0, s.latest?.ts ?? 0)
  return t > 0 && now - t < lateAfterS(s.config, s.sync?.bk)
}

/** A última leitura de sensor ainda vale (para desenhar vento e temperatura no mapa). */
export function hasFreshReading(s: { latest: { ts: number } | null; config: { interval_min: number; send_every?: number } }, now = serverNow()) {
  return !!s.latest && now - s.latest.ts < lateAfterS(s.config)
}
