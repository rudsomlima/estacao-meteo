/**
 * Controle de qualidade e carimbo de tempo das leituras recebidas. Funções puras (testadas em test/quality.test.ts), menos
 * `existingStamps`, que consulta o banco.
 */
import { EXTRA_RANGES, type Env, MAX_AGE_ABS_S, MAX_AGE_S, OPTIONAL_READINGS, READING_RANGES } from './shared'

export type Values = Record<string, number | null>
/** `seq` e `x` (medidas novas do formato 3) só existem nos envios do formato 3. */
export interface Kept { age: number; v: Values; seq: number | null; x: Values }
/** Medida descartada: campo, valor recebido e idade da leitura (para achar o ciclo no log da estação). */
export interface Discard { k: string; got: unknown; age: number }

/**
 * Confere cada medida contra a faixa física (shared/board-schema.json). Medida fora da faixa, não numérica ou ausente vira
 * null e entra em `qc`; as outras medidas da leitura são guardadas. Leitura com mais de 7 dias é descartada inteira (`stale`):
 * o carimbo dela seria um chute. Com hora UTC (`abs`, formato 3) vale até a retenção; com a hora adiantada (`bad`), é descartada.
 */
export function checkItems(items: unknown[], forcedNull: Set<string>): { kept: Kept[]; qc: Discard[]; stale: number } {
  const kept: Kept[] = []
  const qc: Discard[] = []
  let stale = 0
  for (const rawItem of items) {
    const item = (rawItem ?? {}) as Record<string, unknown>
    const age = typeof item.age === 'number' && Number.isFinite(item.age) ? Math.max(0, Math.round(item.age)) : 0
    if (item.bad === true || age > (item.abs === true ? MAX_AGE_ABS_S : MAX_AGE_S)) { stale++; continue }
    const v: Values = {}
    for (const [k, [lo, hi]] of Object.entries(READING_RANGES)) {
      const n = item[k]
      v[k] = null
      if (forcedNull.has(k)) continue // sensor marcado como não instalado: ignora o que a placa mandar
      if (n == null && OPTIONAL_READINGS.includes(k)) continue // umidade sem o sensor, direção sem a biruta, sensor sem resposta
      if (typeof n !== 'number' || !Number.isFinite(n) || n < lo || n > hi) { qc.push({ k, got: n ?? null, age }); continue }
      v[k] = n
    }
    const x: Values = {}
    for (const [k, [lo, hi]] of Object.entries(EXTRA_RANGES)) {
      const n = item[k]
      x[k] = null
      if (n == null) continue // as medidas do padrão OMM são todas opcionais
      if (typeof n !== 'number' || !Number.isFinite(n) || n < lo || n > hi) { qc.push({ k, got: n, age }); continue }
      x[k] = n
    }
    const seq = typeof item.seq === 'number' && Number.isInteger(item.seq) ? item.seq : null
    kept.push({ age, v, seq, x })
  }
  return { kept, qc, stale }
}

/** Distância máxima (s) entre o carimbo de uma leitura reenviada e o da original. */
export const RESEND_TOLERANCE_S = 20

const FIELDS = Object.keys(READING_RANGES)
// o sinal (rssi) vai uma vez por lote e é medido na hora do envio: num reenvio ele muda, as medidas não
const COMPARED = FIELDS.filter((k) => k !== 'rssi')
const sameValues = (a: Values, b: Values) => COMPARED.every((k) => (a[k] ?? null) === null ? (b[k] ?? null) === null : b[k] != null && Math.abs((a[k] as number) - (b[k] as number)) < 1e-6)

/**
 * Onde guardar a leitura. Um reenvio (a resposta anterior se perdeu) chega com o carimbo deslocado de 1 ou 2 s, porque a idade
 * e o relógio do servidor andam juntos: se já existe, perto, uma leitura com os mesmos valores, é ela (`dup`) e nada se grava
 * (a chuva contaria em dobro). Uma leitura diferente no mesmo segundo de outra vai para o segundo livre seguinte.
 */
export function placeReading(ts: number, v: Values, known: Stored[], tol = RESEND_TOLERANCE_S): { ts: number; dup: boolean } {
  for (const k of known) if (Math.abs(k.ts - ts) <= tol && sameValues(k, v)) return { ts: k.ts, dup: true }
  let t = ts
  while (known.some((k) => k.ts === t)) t++
  return { ts: t, dup: false }
}

export type Stored = Values & { ts: number }

/** Leituras já guardadas perto das do lote (uma consulta só, do carimbo mais antigo ao mais novo). */
export async function existingNear(env: Env, id: string, stamps: number[], tol = RESEND_TOLERANCE_S): Promise<Stored[]> {
  const lo = Math.min(...stamps) - tol, hi = Math.max(...stamps) + tol
  const { results } = await env.DB.prepare(`SELECT ts,${FIELDS.join(',')} FROM readings WHERE station_id = ? AND ts BETWEEN ? AND ?`).bind(id, lo, hi).all<Stored>()
  return results
}

/** Saltos máximos aceitos entre duas leituras com até 10 min de diferença (acima disso a medida é marcada "suspeita"). */
export const JUMP_LIMITS = { temp: 5, hum: 25, pres: 2 } as const
const JUMP_WINDOW_S = 660

export interface QcPoint { ts: number; v: Values; x?: Values }

/**
 * Marca medidas suspeitas (não descarta: o dado é guardado e o site mostra o aviso). Devolve `{"temp":"s"}` ou null.
 *  - salto: variação maior que `JUMP_LIMITS` em até 10 min em relação à leitura anterior;
 *  - incoerência: rajada menor que o vento médio; mínima acima da média ou máxima abaixo dela no mesmo período.
 */
export function qcFlags(cur: QcPoint, prev: QcPoint | null): string | null {
  const f: Record<string, 's'> = {}
  const { v, x } = cur
  if (prev && Math.abs(cur.ts - prev.ts) <= JUMP_WINDOW_S) {
    for (const [k, lim] of Object.entries(JUMP_LIMITS)) {
      const a = v[k], b = prev.v[k]
      if (typeof a === 'number' && typeof b === 'number' && Math.abs(a - b) > lim) f[k] = 's'
    }
  }
  if (typeof v.wind === 'number' && typeof v.gust === 'number' && v.gust + 0.05 < v.wind) f.gust = 's'
  if (typeof v.temp === 'number' && x) {
    if (typeof x.tmin === 'number' && x.tmin > v.temp + 0.05) f.temp = 's'
    if (typeof x.tmax === 'number' && x.tmax < v.temp - 0.05) f.temp = 's'
  }
  return Object.keys(f).length ? JSON.stringify(f) : null
}

/** Variável "travada": mínimo de leituras e todas iguais num trecho de 60 min (sensor congelado). Não vale para vento nem chuva. */
export function isStuck(values: (number | null)[], minCount = 6): boolean {
  const a = values.filter((n): n is number => typeof n === 'number')
  return a.length >= minCount && a.every((n) => n === a[0])
}
