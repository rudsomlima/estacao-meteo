/**
 * Formato de envio 3 (firmware 0.8): a placa guarda as leituras num diário na flash e numera cada uma (`seq`). O servidor
 * grava cada `seq` uma vez só e confirma (`ack`) o maior número contínuo que já recebeu, para a placa saber o que reenviar.
 * Funções puras (testadas em test/diary.test.ts).
 *
 *   { "v":3, "log":<id do diário>, "lo":<seq mais antigo que a placa ainda guarda>,
 *     "seq":[...], "ts":[UTC em s, 0 = placa sem hora], "t":[idade em s, só vale com ts 0; null = não se sabe],
 *     "temp":[...], "hum":[...], ..., "tmin":[...], "tmax":[...], "dsd":[...], "gdir":[...], "gat":[...], "rr":[...], "n":[...] }
 */
import { FUTURE_TOLERANCE_S, MAX_BATCH_V3 } from './shared'

const u32 = (x: unknown): number | null => (typeof x === 'number' && Number.isInteger(x) && x >= 1 && x <= 4294967295 ? x : null)

export interface DiaryHead { log: number; lo: number }

/** Cabeçalho do diário (`log` e `lo`), ou null se o envio não é do formato 3. */
export function diaryHead(body: Record<string, unknown>): DiaryHead | null {
  if (body.v !== 3 || !Array.isArray(body.seq) || !Array.isArray(body.ts)) return null
  const log = u32(body.log)
  if (log === null) return null
  return { log, lo: u32(body.lo) ?? 1 }
}

/**
 * Colunas do formato 3 viram uma lista de leituras no formato que `checkItems` entende. A hora da leitura sai, nesta ordem, de:
 *  - `ts` (UTC): vale até a retenção; adiantada mais que 10 min é marcada `bad` (relógio errado);
 *  - `t` (idade em segundos), para a placa que ainda não sabia a hora;
 *  - nenhuma das duas (leitura de uma energização anterior sem NTP): estimada, contando para trás do envio, um intervalo por posição.
 */
export function fromColumnsV3(body: Record<string, unknown>, now: number, intervalS: number): Record<string, unknown>[] {
  const seq = (body.seq as unknown[]).slice(0, MAX_BATCH_V3 + 1)
  const col = (k: string) => (Array.isArray(body[k]) ? (body[k] as unknown[]) : [])
  const ts = col('ts'), t = col('t')
  const cols = ['temp', 'hum', 'pres', 'wind', 'gust', 'dir', 'rain', 'tmin', 'tmax', 'dsd', 'gdir', 'gat', 'rr', 'n'].map((k) => [k, col(k)] as const)
  const vb = col('vb')
  return seq.map((s, i) => {
    const item: Record<string, unknown> = { seq: u32(s), rssi: body.rssi, vbat: vb[i] }
    for (const [k, list] of cols) item[k] = list[i]
    const abs = ts[i]
    if (typeof abs === 'number' && Number.isFinite(abs) && abs > 0) {
      item.abs = true
      item.age = Math.round(now - abs)
      if ((item.age as number) < -FUTURE_TOLERANCE_S) item.bad = true
      else item.age = Math.max(0, item.age as number)
    } else if (typeof t[i] === 'number' && Number.isFinite(t[i] as number) && (t[i] as number) >= 0) {
      item.age = t[i]
    } else {
      item.age = (seq.length - i) * intervalS
      item.est = true
    }
    return item
  })
}

/** Primeiro seq depois de `base` que ainda não foi visto: o `ack` é o seq anterior a ele. */
export function nextAck(base: number, seen: Set<number>): number {
  let a = base
  while (seen.has(a + 1)) a++
  return a
}

/**
 * De onde o `ack` parte. Com o mesmo diário, do que o servidor já tinha confirmado. Um diário novo (flash apagada) ou o que a
 * placa já apagou do anel (`lo`) não volta: parte do anterior ao mais antigo que ela ainda guarda.
 */
export function ackBase(storedLog: number | null, storedAck: number | null, log: number, lo: number): number {
  const floor = Math.max(0, lo - 1)
  return storedLog === log ? Math.max(storedAck ?? 0, floor) : floor
}
