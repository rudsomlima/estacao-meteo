import { describe, expect, it } from 'vitest'
import { ackBase, diaryHead, fromColumnsV3, nextAck } from '../src/diary'
import { checkItems } from '../src/quality'
import { FUTURE_TOLERANCE_S, MAX_AGE_ABS_S, MAX_AGE_S } from '../src/shared'

const NOW = 1_800_000_000
const body = (over: Record<string, unknown> = {}) => ({
  v: 3, log: 4242, lo: 10, rssi: -60, vbat: 3.9,
  seq: [10, 11, 12], ts: [NOW - 1200, NOW - 600, 0], t: [0, 0, 45],
  temp: [20.1, 20.3, 20.4], hum: [60, 61, null], pres: [835.1, 835.2, 835.2], wind: [3.1, 3.2, 3.3], gust: [5, 5.1, 5.2], dir: [200, 201, null],
  rain: [0, 0.28, 0], vb: [3.9, 3.9, 3.88],
  tmin: [19.8, 20, 20.2], tmax: [20.4, 20.6, 20.5], dsd: [12, 13, 14], gdir: [190, 195, 200], gat: [120, 300, 450], rr: [0, 1.2, 0], n: [100, 100, 99],
  ...over,
})

describe('diaryHead', () => {
  it('reconhece o formato 3', () => expect(diaryHead(body())).toEqual({ log: 4242, lo: 10 }))
  it('recusa o que não é do formato 3', () => {
    expect(diaryHead({ v: 2, t: [1], temp: [1] })).toBeNull()
    expect(diaryHead(body({ v: 2 }))).toBeNull()
    expect(diaryHead(body({ log: 0 }))).toBeNull()
    expect(diaryHead(body({ log: 'x' }))).toBeNull()
    expect(diaryHead(body({ seq: 'x' }))).toBeNull()
  })
  it('lo ausente vale 1', () => expect(diaryHead(body({ lo: undefined }))?.lo).toBe(1))
})

describe('fromColumnsV3', () => {
  it('a hora UTC vira idade e vale até a retenção', () => {
    const items = fromColumnsV3(body(), NOW, 600)
    expect(items.map((i) => i.age)).toEqual([1200, 600, 45])
    expect(items[0].abs).toBe(true)
    expect(items[2].abs).toBeUndefined() // sem hora: vale a idade
    expect(items[0].seq).toBe(10)
    expect(items[0].tmax).toBe(20.4)
    expect(items[1].vbat).toBe(3.9)
  })

  it('hora adiantada é marcada como ruim', () => {
    const items = fromColumnsV3(body({ ts: [NOW + FUTURE_TOLERANCE_S + 60, NOW + 5, 0] }), NOW, 600)
    expect(items[0].bad).toBe(true)
    expect(items[1].bad).toBeUndefined() // dentro da tolerância
    expect(items[1].age).toBe(0)
  })

  it('sem hora nem idade, estima contando para trás, um intervalo por posição', () => {
    const items = fromColumnsV3(body({ ts: [0, 0, 0], t: [null, null, null] }), NOW, 600)
    expect(items.map((i) => i.age)).toEqual([1800, 1200, 600])
    expect(items.every((i) => i.est)).toBe(true)
  })

  it('colunas faltando viram valores vazios, sem quebrar', () => {
    const items = fromColumnsV3(body({ tmin: undefined, n: undefined }), NOW, 600)
    expect(items[0].tmin).toBeUndefined()
    expect(items[0].n).toBeUndefined()
  })

  it('no máximo 101 posições (o servidor recusa o lote grande)', () => {
    const seq = Array.from({ length: 300 }, (_, i) => i + 1)
    expect(fromColumnsV3(body({ seq, ts: seq.map(() => NOW) }), NOW, 600)).toHaveLength(101)
  })
})

describe('checkItems com o formato 3', () => {
  it('guarda as medidas novas, o seq e aceita a hora absoluta mais velha que 7 dias', () => {
    const items = fromColumnsV3(body({ ts: [NOW - 30 * 86400, NOW - 600, 0] }), NOW, 600)
    const { kept, stale } = checkItems(items, new Set())
    expect(stale).toBe(0)
    expect(kept.map((k) => k.seq)).toEqual([10, 11, 12])
    expect(kept[1].x).toMatchObject({ tmin: 20, tmax: 20.6, dsd: 13, gdir: 195, gat: 300, rr: 1.2, n: 100 })
  })

  it('a hora absoluta vale só até a retenção; a idade, até 7 dias', () => {
    const velho = fromColumnsV3(body({ ts: [NOW - MAX_AGE_ABS_S - 10, NOW, 0], t: [0, 0, MAX_AGE_S + 5] }), NOW, 600)
    const { kept, stale } = checkItems(velho, new Set())
    expect(stale).toBe(2)
    expect(kept.map((k) => k.seq)).toEqual([11])
  })

  it('hora no futuro é descartada', () => {
    const { kept, stale } = checkItems(fromColumnsV3(body({ ts: [NOW + 7200, NOW, NOW] }), NOW, 600), new Set())
    expect(stale).toBe(1)
    expect(kept).toHaveLength(2)
  })

  it('medida nova fora da faixa vira vazia e entra no controle de qualidade', () => {
    const items = fromColumnsV3(body({ dsd: [500, 13, 14], rr: [0, -3, 0] }), NOW, 600)
    const { kept, qc } = checkItems(items, new Set())
    expect(kept[0].x.dsd).toBeNull()
    expect(kept[1].x.rr).toBeNull()
    expect(qc.map((q) => q.k).sort()).toEqual(['dsd', 'rr'])
  })

  it('o envio antigo (fmt 2) continua sem seq nem medidas novas', () => {
    const { kept } = checkItems([{ age: 5, temp: 20, hum: 50, pres: 900, wind: 1, gust: 2, dir: 90, rain: 0, vbat: 3.9, rssi: -60 }], new Set())
    expect(kept[0].seq).toBeNull()
    expect(Object.values(kept[0].x).every((v) => v === null)).toBe(true)
  })
})

describe('ack', () => {
  it('avança pelo que é contínuo e para no primeiro buraco', () => {
    expect(nextAck(9, new Set([10, 11, 12]))).toBe(12)
    expect(nextAck(9, new Set([10, 11, 13]))).toBe(11)
    expect(nextAck(9, new Set([11, 12]))).toBe(9)
  })

  it('sem nada novo, mantém a base', () => expect(nextAck(30, new Set())).toBe(30))

  it('a leitura mais nova sozinha não puxa o ack (envio da mais nova primeiro)', () => {
    expect(nextAck(30, new Set([60]))).toBe(30)
    expect(nextAck(30, new Set([60, 31, 32]))).toBe(32)
  })

  it('o buraco fecha quando o atraso chega e o servidor já tinha a mais nova', () => {
    const have = new Set([60, 33, 34])
    expect(nextAck(30, new Set([...have, 31, 32]))).toBe(34)
  })

  it('a base parte do que o servidor já confirmou, no mesmo diário', () => {
    expect(ackBase(4242, 100, 4242, 10)).toBe(100)
    expect(ackBase(4242, 5, 4242, 10)).toBe(9) // a placa já apagou até o 9: o que falta antes não volta
  })

  it('um diário novo (flash apagada) recomeça do que a placa guarda', () => {
    expect(ackBase(1111, 5000, 4242, 1)).toBe(0)
    expect(ackBase(null, null, 4242, 25)).toBe(24)
  })
})
