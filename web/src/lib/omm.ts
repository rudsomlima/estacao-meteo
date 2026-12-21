/**
 * Grandezas derivadas e resoluções do padrão da OMM (Guia WMO-No. 8 / WMO-No. 306). Funções puras, testadas em omm.test.ts.
 * Tudo entra em °C, m/s, hPa, mm, m e graus; a formatação por unidade fica em units.ts.
 */

import type { Reading } from '../types'

const G_R = 9.80665 / 287.05 // g / R, K/m

/**
 * Pressão reduzida ao nível do mar (QFF) pela fórmula hipsométrica com a temperatura média da coluna fictícia:
 * Tm = (T agora + T de 12 h atrás) / 2 + 0,0065·altitude / 2. Sem a de 12 h atrás usa só a de agora.
 */
export function mslp(qfe: number, altM: number, tNow: number, t12?: number): number {
  if (!Number.isFinite(qfe)) return NaN
  if (!Number.isFinite(altM) || altM === 0) return qfe
  const t0 = Number.isFinite(tNow) ? tNow : 15
  const tm = (Number.isFinite(t12 ?? NaN) ? (t0 + (t12 as number)) / 2 : t0) + (0.0065 * altM) / 2 + 273.15
  return qfe * Math.exp((G_R * altM) / tm)
}

/** QNH: pressão que, reduzida pela atmosfera padrão, dá a altitude do aeródromo (a usada em aviação). */
export function qnh(qfe: number, altM: number): number {
  if (!Number.isFinite(qfe)) return NaN
  const e = 0.190263
  return Math.pow(Math.pow(qfe, e) + 8.417286e-5 * (Number.isFinite(altM) ? altM : 0), 1 / e)
}

/**
 * Característica da tendência barométrica (código "a" do FM 12 SYNOP, 0 a 8) a partir da pressão nas últimas 3 h
 * (`p`: 4 valores, de 3 h atrás a agora, um por hora). Devolve null com dados faltando. A tolerância de 0,1 hPa
 * separa "estável" de variação.
 */
export function tendencyCode(p: number[], eps = 0.1): number | null {
  if (p.length !== 4 || p.some((v) => !Number.isFinite(v))) return null
  const d = [p[1] - p[0], p[2] - p[1], p[3] - p[2]]
  const total = p[3] - p[0]
  const up = (x: number) => x > eps, down = (x: number) => x < -eps
  if (Math.abs(total) <= eps) {
    // igual à de 3 h atrás
    if (d.every((x) => Math.abs(x) <= eps)) return 4
    if (up(d[0]) || up(d[1])) return 0 // subiu e depois caiu
    return 5 // caiu e depois subiu
  }
  if (total > 0) {
    if (down(d[2]) || (down(d[1]) && !up(d[2]))) return 0 // subiu e depois caiu, ainda acima da de 3 h atrás
    if (d.every((x) => x >= -eps) && Math.abs(d[2]) <= eps) return 1 // subiu e depois ficou estável
    if (d[2] > d[0] + eps && d.every((x) => x > 0)) return 3 // subindo e acelerando
    if (down(d[0]) && up(d[2])) return 3 // caiu ou ficou estável e depois subiu
    return 2 // subindo, firme ou irregular
  }
  if (up(d[2]) || (up(d[1]) && !down(d[2]))) return 5 // caiu e depois subiu, ainda abaixo da de 3 h atrás
  if (d.every((x) => x <= eps) && Math.abs(d[2]) <= eps) return 6 // caiu e depois ficou estável
  if (d[2] < d[0] - eps && d.every((x) => x < 0)) return 8 // caindo e acelerando
  if (up(d[0]) && down(d[2])) return 8 // subiu ou ficou estável e depois caiu
  return 7 // caindo, firme ou irregular
}

/** Índice de calor (NWS, Rothfusz), em °C. Só vale com T ≥ 27 °C e UR ≥ 40 %; fora disso devolve null. */
export function heatIndex(tC: number, rh: number): number | null {
  if (!Number.isFinite(tC) || !Number.isFinite(rh) || tC < 27 || rh < 40) return null
  const T = (tC * 9) / 5 + 32
  const hi = -42.379 + 2.04901523 * T + 10.14333127 * rh - 0.22475541 * T * rh - 0.00683783 * T * T - 0.05481717 * rh * rh +
    0.00122874 * T * T * rh + 0.00085282 * T * rh * rh - 0.00000199 * T * T * rh * rh
  return ((hi - 32) * 5) / 9
}

/** Sensação térmica pelo vento (Environment Canada/NWS), em °C. Só vale com T ≤ 10 °C e vento > 4,8 km/h; fora disso, null. */
export function windChill(tC: number, windMs: number): number | null {
  const v = windMs * 3.6
  if (!Number.isFinite(tC) || !Number.isFinite(v) || tC > 10 || v <= 4.8) return null
  const k = Math.pow(v, 0.16)
  return 13.12 + 0.6215 * tC - 11.37 * k + 0.3965 * tC * k
}

/** Vento medido a `zm` metros reduzido a 10 m pelo perfil logarítmico com rugosidade z0 (padrão 0,03 m: grama baixa). */
export function windAt10m(u: number, zm: number, z0 = 0.03): number {
  if (!Number.isFinite(u) || !(zm > z0) || !(z0 > 0)) return NaN
  return (u * Math.log(10 / z0)) / Math.log(zm / z0)
}

/** Vento a 2 m (FAO-56, eq. 47) a partir do medido a `zm` metros. */
export function windAt2m(u: number, zm: number): number {
  if (!Number.isFinite(u) || !(zm > 0.1)) return NaN
  return (u * 4.87) / Math.log(67.8 * zm - 5.42)
}

/** Radiação extraterrestre diária (mm/dia de evaporação equivalente), FAO-56 eq. 21. `doy` = dia do ano; `latDeg` positivo ao norte. */
export function extraterrestrialRa(latDeg: number, doy: number): number {
  const phi = (latDeg * Math.PI) / 180
  const dr = 1 + 0.033 * Math.cos((2 * Math.PI * doy) / 365)
  const dec = 0.409 * Math.sin((2 * Math.PI * doy) / 365 - 1.39)
  const x = Math.min(1, Math.max(-1, -Math.tan(phi) * Math.tan(dec)))
  const ws = Math.acos(x)
  const ra = ((24 * 60) / Math.PI) * 0.082 * dr * (ws * Math.sin(phi) * Math.sin(dec) + Math.cos(phi) * Math.cos(dec) * Math.sin(ws)) // MJ/m²/dia
  return 0.408 * ra
}

/** Evapotranspiração de referência por Hargreaves-Samani (mm/dia), só com a temperatura. Precisa de máxima > mínima. */
export function hargreavesEto(tMean: number, tMax: number, tMin: number, latDeg: number, doy: number): number | null {
  if (![tMean, tMax, tMin, latDeg].every(Number.isFinite) || tMax <= tMin) return null
  return Math.max(0, 0.0023 * (tMean + 17.8) * Math.sqrt(tMax - tMin) * extraterrestrialRa(latDeg, doy))
}

export const dayOfYear = (d: Date) => Math.floor((Date.UTC(d.getUTCFullYear(), d.getUTCMonth(), d.getUTCDate()) - Date.UTC(d.getUTCFullYear(), 0, 0)) / 86400000)

// ---------------- resoluções de registro (OMM) ----------------
const step = (v: number, s: number) => (Number.isFinite(v) ? Math.round(v / s + 1e-9) * s : NaN)
/** Resoluções: temperatura 0,1 °C; umidade 1 %; pressão 0,1 hPa; vento 0,1 m/s; direção 1°; chuva = degrau do pluviômetro (ou 0,2 mm). */
export const RES = {
  temp: (v: number) => step(v, 0.1),
  hum: (v: number) => step(v, 1),
  pres: (v: number) => step(v, 0.1),
  wind: (v: number) => step(v, 0.1),
  dir: (v: number) => (Number.isFinite(v) ? ((Math.round(v) % 360) + 360) % 360 : NaN),
  rain: (v: number, mmPerTip = 0.2) => step(v, mmPerTip > 0 ? mmPerTip : 0.2),
}

/** Valor de uma medida `hours` horas antes da última leitura (a leitura mais próxima, a até 1 h do alvo). NaN se não houver. */
export function valueAgo(readings: Reading[], pick: (r: Reading) => number, hours: number): number {
  if (readings.length < 2) return NaN
  const target = readings[readings.length - 1].ts - hours * 3600
  let best = NaN, bestD = 3600
  for (const r of readings) {
    const v = pick(r)
    const d = Math.abs(r.ts - target)
    if (Number.isFinite(v) && d <= bestD) { best = v; bestD = d }
  }
  return best
}

/** Sensação térmica: índice de calor no calor úmido, sensação pelo vento no frio ventoso, senão a de Steadman já usada. */
export function apparentTemp(tC: number, rh: number, windMs: number, steadman: number): number {
  return heatIndex(tC, rh) ?? windChill(tC, windMs) ?? steadman
}
