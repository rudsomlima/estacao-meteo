/**
 * Controle de qualidade e carimbo de tempo das leituras recebidas. Funções puras (testadas em test/quality.test.ts), menos
 * `existingStamps`, que consulta o banco.
 */
import { type Env, MAX_AGE_S, OPTIONAL_READINGS, READING_RANGES } from './shared'

export type Values = Record<string, number | null>
export interface Kept { age: number; v: Values }
/** Medida descartada: campo, valor recebido e idade da leitura (para achar o ciclo no log da estação). */
export interface Discard { k: string; got: unknown; age: number }

/**
 * Confere cada medida contra a faixa física (shared/board-schema.json). Medida fora da faixa, não numérica ou ausente vira
 * null e entra em `qc`; as outras medidas da leitura são guardadas. Leitura com mais de 7 dias é descartada inteira (`stale`):
 * o carimbo dela seria um chute.
 */
export function checkItems(items: unknown[], forcedNull: Set<string>): { kept: Kept[]; qc: Discard[]; stale: number } {
  const kept: Kept[] = []
  const qc: Discard[] = []
  let stale = 0
  for (const rawItem of items) {
    const item = (rawItem ?? {}) as Record<string, unknown>
    const age = typeof item.age === 'number' && Number.isFinite(item.age) ? Math.max(0, Math.round(item.age)) : 0
    if (age > MAX_AGE_S) { stale++; continue }
    const v: Values = {}
    for (const [k, [lo, hi]] of Object.entries(READING_RANGES)) {
      const n = item[k]
      v[k] = null
      if (forcedNull.has(k)) continue // sensor marcado como não instalado: ignora o que a placa mandar
      if (n == null && OPTIONAL_READINGS.includes(k)) continue // umidade sem o sensor, direção sem a biruta, sensor sem resposta
      if (typeof n !== 'number' || !Number.isFinite(n) || n < lo || n > hi) { qc.push({ k, got: n ?? null, age }); continue }
      v[k] = n
    }
    kept.push({ age, v })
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
