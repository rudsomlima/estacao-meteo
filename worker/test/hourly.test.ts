import { describe, expect, it } from 'vitest'
import { daySummaryFromHours, hourValid, summarize, type HourRow, type Raw } from '../src/hourly'
import { isStuck, qcFlags } from '../src/quality'

const raw = (ts: number, o: Partial<Raw> = {}): Raw => ({ ts, temp: 20, hum: 50, pres: 1010, wind: 2, gust: 4, dir: 90, rain: 0, vbat: 3.9, rssi: -60, ...o })
const hour = (h: number, o: Partial<HourRow> = {}): HourRow => ({ ...summarize(h, [raw(h * 3600), raw(h * 3600 + 600)], 6), ...o })

describe('controle de qualidade', () => {
  it('marca salto de temperatura em até 10 min', () => {
    expect(qcFlags({ ts: 600, v: { temp: 26, hum: 50, pres: 1010 } }, { ts: 0, v: { temp: 20, hum: 50, pres: 1010 } })).toBe('{"temp":"s"}')
    expect(qcFlags({ ts: 600, v: { temp: 24, hum: 50, pres: 1010 } }, { ts: 0, v: { temp: 20, hum: 50, pres: 1010 } })).toBeNull()
  })
  it('não compara leituras distantes mais de 10 min', () => {
    expect(qcFlags({ ts: 7200, v: { temp: 30 } }, { ts: 0, v: { temp: 20 } })).toBeNull()
  })
  it('marca rajada abaixo do vento e mínima acima da média', () => {
    expect(qcFlags({ ts: 1, v: { wind: 5, gust: 3 } }, null)).toBe('{"gust":"s"}')
    expect(qcFlags({ ts: 1, v: { temp: 20 }, x: { tmin: 22, tmax: 25 } }, null)).toBe('{"temp":"s"}')
  })
  it('detecta variável travada', () => {
    expect(isStuck([20, 20, 20, 20, 20, 20])).toBe(true)
    expect(isStuck([20, 20, 20, 21, 20, 20])).toBe(false)
    expect(isStuck([20, 20])).toBe(false)
  })
})

describe('resumo por hora e por dia', () => {
  it('usa tmin/tmax de 1 min e guarda a rajada máxima com direção', () => {
    const s = summarize(1, [raw(3600, { tmin: 17, tmax: 23, gust: 9, gust_dir: 200, rain_rate: 3 }), raw(4200, { gust: 5 })], 6)
    expect(s.temp_min).toBe(17); expect(s.temp_max).toBe(23)
    expect(s.gust_max).toBe(9); expect(s.gust_dir).toBe(200); expect(s.gust_ts).toBe(3600); expect(s.rr_max).toBe(3)
  })
  it('hora válida exige 75 % das leituras esperadas', () => {
    expect(hourValid({ n: 5, expected: 6 })).toBe(true)
    expect(hourValid({ n: 4, expected: 6 })).toBe(false)
    expect(hourValid({ n: 4, expected: null })).toBe(false)
  })
  it('dia só é completo com 24 horas válidas e a média é a das médias horárias', () => {
    const full = Array.from({ length: 24 }, (_, i) => hour(i, { n: 6, temp_avg: i < 12 ? 10 : 20 }))
    const d = daySummaryFromHours(full, 0)
    expect(d).toHaveLength(1)
    expect(d[0].complete).toBe(true); expect(d[0].hours_ok).toBe(24); expect(d[0].tmean).toBe(15)
    const part = daySummaryFromHours(full.slice(0, 20), 0)
    expect(part[0].complete).toBe(false)
  })
  it('o deslocamento de 12 UTC soma a chuva de 12 UTC a 12 UTC', () => {
    const hs = [hour(11, { rain: 1 }), hour(12, { rain: 2 }), hour(35, { rain: 4 }), hour(36, { rain: 8 })]
    const d = daySummaryFromHours(hs, 720)
    expect(d.map((x) => x.rain)).toEqual([1, 6, 8])
  })
})
