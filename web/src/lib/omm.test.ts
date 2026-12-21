import { describe, expect, it } from 'vitest'
import { dayOfYear, extraterrestrialRa, hargreavesEto, heatIndex, mslp, qnh, RES, tendencyCode, windAt10m, windAt2m, windChill } from './omm'

describe('pressão', () => {
  it('sem altitude não reduz', () => { expect(mslp(1013.2, 0, 20)).toBe(1013.2) })
  it('a 760 m, uns 90 hPa acima da pressão da estação', () => {
    const p = mslp(925, 760, 20, 14)
    expect(p).toBeGreaterThan(1010); expect(p).toBeLessThan(1020)
  })
  it('a temperatura de 12 h atrás muda o resultado', () => { expect(mslp(925, 760, 20, 10)).toBeGreaterThan(mslp(925, 760, 20, 30)) })
  it('QNH com a atmosfera padrão devolve 1013,25 ao nível do mar e na pressão padrão da altitude', () => {
    expect(qnh(1013.25, 0)).toBeCloseTo(1013.25, 1)
    expect(qnh(954.6, 500)).toBeCloseTo(1013.2, 0) // pressão padrão a 500 m ≈ 954,6 hPa
  })
})

describe('tendência barométrica (código a)', () => {
  it.each([
    [[1010, 1010, 1010, 1010], 4],
    [[1010, 1011, 1012, 1013], 2],
    [[1010, 1009, 1008, 1007], 7],
    [[1010, 1012, 1013, 1012.5], 0],
    [[1010, 1008, 1007, 1008], 5],
    [[1010, 1012, 1012, 1012], 1],
    [[1010, 1008, 1008, 1008], 6],
    [[1010, 1010.5, 1012, 1015], 3],
    [[1010, 1009.5, 1008, 1005], 8],
  ])('%j → %i', (p, code) => { expect(tendencyCode(p as number[])).toBe(code) })
  it('faltando dado, devolve null', () => { expect(tendencyCode([1010, NaN, 1010, 1010])).toBeNull(); expect(tendencyCode([1010, 1011])).toBeNull() })
})

describe('índices de conforto', () => {
  it('índice de calor: 32 °C e 70 % dá cerca de 41 °C; abaixo dos limites não vale', () => {
    expect(heatIndex(32, 70)).toBeCloseTo(40.9, 0)
    expect(heatIndex(25, 70)).toBeNull(); expect(heatIndex(32, 30)).toBeNull()
  })
  it('vento frio: 0 °C com 20 km/h dá cerca de −5,2 °C; vento fraco ou calor não vale', () => {
    expect(windChill(0, 20 / 3.6)).toBeCloseTo(-5.2, 0)
    expect(windChill(0, 1)).toBeNull(); expect(windChill(15, 10)).toBeNull()
  })
})

describe('vento e evaporação', () => {
  it('perfil logarítmico: a 10 m não muda; mais baixo, corrige para cima', () => {
    expect(windAt10m(3, 10)).toBeCloseTo(3, 6)
    expect(windAt10m(3, 2)).toBeGreaterThan(3)
  })
  it('u2 a 10 m = 0,748 do medido (FAO-56)', () => { expect(windAt2m(1, 10) / 1).toBeCloseTo(0.748, 2) })
  it('Ra a 20°S em janeiro (dia 15) ≈ 16,5 mm/dia (FAO-56 tabela 2.6: 17,3 a 20°S)', () => {
    expect(extraterrestrialRa(-20, 15)).toBeGreaterThan(16); expect(extraterrestrialRa(-20, 15)).toBeLessThan(18)
  })
  it('Hargreaves dá alguns mm/dia no verão e é nulo sem amplitude', () => {
    const e = hargreavesEto(25, 31, 19, -23, 15)
    expect(e).toBeGreaterThan(3); expect(e).toBeLessThan(7)
    expect(hargreavesEto(25, 25, 25, -23, 15)).toBeNull()
  })
  it('dia do ano', () => { expect(dayOfYear(new Date('2026-01-01T12:00:00Z'))).toBe(1); expect(dayOfYear(new Date('2026-12-31T00:00:00Z'))).toBe(365) })
})

describe('resoluções', () => {
  it('arredonda para o degrau de registro', () => {
    expect(RES.temp(20.04)).toBeCloseTo(20, 6); expect(RES.temp(20.06)).toBeCloseTo(20.1, 6)
    expect(RES.hum(55.4)).toBe(55); expect(RES.dir(359.6)).toBe(0)
    expect(RES.rain(0.7, 0.64)).toBeCloseTo(0.64, 6); expect(RES.rain(0.3)).toBeCloseTo(0.4, 6)
  })
})
