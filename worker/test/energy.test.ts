import { describe, expect, it } from 'vitest'
import { parseEnergy, sumEnergy } from '../src/energy'

const ok = { s: 600, a: 12000, w: 3000, l: 580000, p: 4000, r: 3, o: 2, f: 0 }

describe('contabilidade de energia (en)', () => {
  it('aceita um período coerente', () => expect(parseEnergy(ok)).toEqual({ span_s: 600, awake_ms: 12000, wifi_ms: 3000, light_ms: 580000, pulse_wakes: 4000, rain_wakes: 3, sends: 2, fails: 0 }))
  it('recusa o que não é objeto', () => { expect(parseEnergy(null)).toBeNull(); expect(parseEnergy('x')).toBeNull(); expect(parseEnergy([])).toBeNull() })
  it('recusa campo faltando, negativo ou não numérico', () => {
    expect(parseEnergy({ ...ok, a: undefined })).toBeNull()
    expect(parseEnergy({ ...ok, w: -1 })).toBeNull()
    expect(parseEnergy({ ...ok, l: '1' })).toBeNull()
    expect(parseEnergy({ ...ok, s: 0 })).toBeNull()
  })
  it('recusa acordada mais light sleep maior que o período', () => expect(parseEnergy({ ...ok, a: 400000, l: 400000 })).toBeNull())
  it('recusa Wi-Fi maior que o tempo acordado', () => expect(parseEnergy({ ...ok, w: 20000 })).toBeNull())
  it('soma as linhas', () => {
    const a = parseEnergy(ok)!, b = parseEnergy({ ...ok, f: 1 })!
    const t = sumEnergy([a, b])
    expect(t.span_s).toBe(1200); expect(t.fails).toBe(1); expect(t.light_ms).toBe(1_160_000)
  })
})
