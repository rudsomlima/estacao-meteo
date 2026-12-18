import { describe, expect, it } from 'vitest'
import { checkItems, placeReading, type Stored } from '../src/quality'
import { MAX_AGE_S } from '../src/shared'

const reading = { temp: 20.5, hum: 62, pres: 1012.3, wind: 3.2, gust: 5.5, dir: 210, rain: 0.2, vbat: 3.9, rssi: -60 }

describe('checkItems', () => {
  it('guarda as medidas boas e descarta só a que está fora da faixa', () => {
    const { kept, qc } = checkItems([{ ...reading, hum: 140, age: 30 }], new Set())
    expect(kept).toHaveLength(1)
    expect(kept[0].v.hum).toBeNull()
    expect(kept[0].v.temp).toBe(20.5)
    expect(qc).toEqual([{ k: 'hum', got: 140, age: 30 }])
  })

  it('aceita medidas opcionais vazias sem registrar como problema', () => {
    const { kept, qc } = checkItems([{ ...reading, hum: null, dir: null }], new Set())
    expect(kept[0].v.hum).toBeNull()
    expect(qc).toHaveLength(0)
  })

  it('anota bateria ausente, que é obrigatória', () => {
    const { qc } = checkItems([{ ...reading, vbat: undefined }], new Set())
    expect(qc.map((q) => q.k)).toEqual(['vbat'])
  })

  it('ignora o que a placa manda para um sensor marcado como não instalado', () => {
    const { kept, qc } = checkItems([{ ...reading, wind: 999 }], new Set(['wind', 'gust']))
    expect(kept[0].v.wind).toBeNull()
    expect(kept[0].v.gust).toBeNull()
    expect(qc).toHaveLength(0)
  })

  it('descarta texto e NaN', () => {
    const { qc } = checkItems([{ ...reading, temp: 'x', pres: Number.NaN }], new Set())
    expect(qc.map((q) => q.k).sort()).toEqual(['pres', 'temp'])
  })

  it('descarta leitura com mais de 7 dias, em vez de carimbar errado', () => {
    const { kept, stale } = checkItems([{ ...reading, age: MAX_AGE_S + 1 }, { ...reading, age: 10 }], new Set())
    expect(stale).toBe(1)
    expect(kept.map((k) => k.age)).toEqual([10])
  })
})

describe('placeReading', () => {
  const v = { ...reading }
  const known: Stored[] = [{ ts: 1000, ...v }]

  it('reconhece o reenvio com o carimbo deslocado', () => {
    expect(placeReading(1002, v, known)).toEqual({ ts: 1000, dup: true })
  })

  it('o sinal diferente não impede reconhecer o reenvio', () => {
    expect(placeReading(999, { ...v, rssi: -70 }, known).dup).toBe(true)
  })

  it('valores diferentes são uma leitura nova', () => {
    expect(placeReading(1005, { ...v, rain: 0.4 }, known)).toEqual({ ts: 1005, dup: false })
  })

  it('leitura nova no mesmo segundo de outra vai para o segundo seguinte', () => {
    expect(placeReading(1000, { ...v, wind: 9 }, known)).toEqual({ ts: 1001, dup: false })
  })

  it('longe demais não é reenvio', () => {
    expect(placeReading(1100, v, known).dup).toBe(false)
  })

  it('vazio é igual a vazio', () => {
    const k: Stored[] = [{ ts: 50, ...v, hum: null }]
    expect(placeReading(51, { ...v, hum: null }, k).dup).toBe(true)
    expect(placeReading(51, { ...v, hum: 60 }, k).dup).toBe(false)
  })
})
