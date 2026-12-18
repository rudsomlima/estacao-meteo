import { describe, expect, it } from 'vitest'
import type { Reading } from '../types'
import { batteryPct } from './battery'
import { beaufort, compass16, dayStats, dewPoint, feelsLike, pressureTendency, seaLevelPressure, trend, windRose } from './derive'
import { dayOffsetMinutes, dayStart } from './daily'
import { pinProblem } from './pins'
import { SCHEMA_DEFAULTS } from './schema'
import { makeFmt } from './units'
import type { StationConfig } from '../types'

const r = (ts: number, o: Partial<Reading> = {}): Reading => ({ ts, temp: 20, hum: 60, pres: 1000, wind: 2, gust: 3, dir: 90, rain: 0, vbat: 3.9, rssi: -60, ...o })

describe('ponto de orvalho', () => {
  it('confere com a tabela psicrométrica', () => {
    expect(dewPoint(20, 50)).toBeCloseTo(9.3, 1)
    expect(dewPoint(30, 70)).toBeCloseTo(23.9, 1)
  })
  it('com 100 % é a própria temperatura', () => expect(dewPoint(15, 100)).toBeCloseTo(15, 5))
})

describe('pressão ao nível do mar', () => {
  it('no nível do mar não muda', () => expect(seaLevelPressure(1013, 0, 20)).toBe(1013))
  it('a 900 m soma perto de 100 hPa', () => {
    const p = seaLevelPressure(912, 900, 20)
    expect(p).toBeGreaterThan(1010)
    expect(p).toBeLessThan(1018)
  })
  it('ar frio aumenta a correção', () => expect(seaLevelPressure(912, 900, 0)).toBeGreaterThan(seaLevelPressure(912, 900, 30)))
  it('sem temperatura usa a atmosfera padrão', () => expect(seaLevelPressure(912, 900, Number.NaN)).toBeCloseTo(seaLevelPressure(912, 900, 15), 6))
  it('sem pressão fica vazia', () => expect(seaLevelPressure(Number.NaN, 900, 20)).toBeNaN())
})

describe('tendência de 3 h', () => {
  const series = Array.from({ length: 19 }, (_, i) => r(i * 600, { pres: 1000 - i * 0.2 })) // 3 h, caindo 0,2 a cada 10 min
  it('compara com a leitura de 3 h atrás', () => expect(trend(series, (x) => x.pres, 3)).toBeCloseTo(-3.6, 5))
  it('sem 3 h de dados não inventa tendência', () => expect(trend(series.slice(-6), (x) => x.pres, 3)).toBeNaN())
  it('ignora leituras sem a medida', () => {
    const s = [...series.slice(0, -1), r(18 * 600, { pres: Number.NaN })]
    expect(trend(s, (x) => x.pres, 3)).toBeCloseTo(-3.4, 5)
  })
  it('classifica pelas faixas usuais', () => {
    expect(pressureTendency(0.3)?.word).toBe('estável')
    expect(pressureTendency(-1)?.level).toBe(-1)
    expect(pressureTendency(-2)?.level).toBe(-2)
    expect(pressureTendency(4)?.level).toBe(3)
    expect(pressureTendency(Number.NaN)).toBeNull()
  })
})

describe('vento', () => {
  it('Beaufort', () => {
    expect(beaufort(0.2).n).toBe(0)
    expect(beaufort(5).n).toBe(3)
    expect(beaufort(40).n).toBe(12)
  })
  it('rumo em 16 pontos, com N para 359°', () => {
    expect(compass16(359)).toBe('N')
    expect(compass16(225)).toBe('SO')
    expect(compass16(Number.NaN)).toBe('—')
  })
  it('a rosa ignora a calmaria', () => {
    const rose = windRose([r(0, { wind: 0.4, dir: 0 }), r(1, { wind: 3, dir: 90 })])
    expect(rose[4].freq).toBe(1)
    expect(rose[0].freq).toBe(0)
  })
  it('sensação térmica sem umidade fica vazia', () => expect(feelsLike(30, Number.NaN, 1)).toBeNaN())
})

describe('bateria, pinos e unidades', () => {
  it('curva do Li-ion', () => expect(batteryPct(3.75, 'li')).toBe(53))
  it('pinos padrão valem', () => expect(pinProblem(SCHEMA_DEFAULTS as unknown as StationConfig)).toBeNull())
  it('pino da flash é recusado', () => expect(pinProblem({ ...(SCHEMA_DEFAULTS as unknown as StationConfig), pin_wind: 12 })).toMatch(/GPIO12/))
  it('formata vazio como travessão, nunca NaN', () => {
    const f = makeFmt({ wind: 'kmh', temp: 'c', rain: 'mm', pres: 'hpa' })
    expect(f.temp(Number.NaN)).toBe('—°C')
    expect(f.wind(10)).toBe('36 km/h')
    expect(f.pres(Number.NaN)).toBe('— hPa')
  })
})

describe('início do dia', () => {
  const T = Date.UTC(2026, 11, 18, 14, 30) / 1000 // 18/12, 14h30 UTC = 11h30 em Brasília
  it('meia-noite em Brasília (UTC−3)', () => {
    expect(dayStart(T, -180)).toBe(Date.UTC(2026, 11, 18, 3) / 1000)
  })
  it('12 UTC: depois das 12 UTC o dia começou hoje, antes, ontem', () => {
    expect(dayOffsetMinutes('met')).toBe(720)
    expect(dayStart(T, 720)).toBe(Date.UTC(2026, 11, 18, 12) / 1000)
    expect(dayStart(T - 4 * 3600, 720)).toBe(Date.UTC(2026, 11, 17, 12) / 1000)
  })
  it('chuva do dia soma só o que veio depois do início', () => {
    const base = { temp: 20, hum: 50, pres: 1010, wind: 1, gust: 2, dir: 0, vbat: 4, rssi: -60 }
    const rs: Reading[] = [
      { ...base, ts: Date.UTC(2026, 11, 18, 11, 50) / 1000, rain: 5 },
      { ...base, ts: Date.UTC(2026, 11, 18, 12, 10) / 1000, rain: 1 },
      { ...base, ts: T, rain: 0.5 },
    ]
    expect(dayStats(rs, 720).rainDay).toBeCloseTo(1.5)
    expect(dayStats(rs, -180).rainDay).toBeCloseTo(6.5)
  })
})
