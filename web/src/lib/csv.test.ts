import { describe, expect, it } from 'vitest'
import { CSV_HEADER, readingsCsv } from './csv'
import type { Reading } from '../types'

const base: Reading = { ts: 1766232000, temp: 24.5, hum: 60, pres: 1008.2, wind: 2.1, gust: 4.4, dir: 180, rain: 0, vbat: 3.9, rssi: -61 }

describe('exportação CSV', () => {
  it('hora em ISO 8601 UTC e unidades no cabeçalho', () => {
    const [head, line] = readingsCsv([base]).split('\n')
    expect(head).toBe(CSV_HEADER)
    expect(head).toContain('temperatura_c'); expect(head).toContain('chuva_max_mm_h')
    expect(line.startsWith('2025-12-20T12:00:00Z,1766232000,24.5,')).toBe(true)
  })
  it('medidas vazias ficam em branco, com o mesmo número de colunas', () => {
    const line = readingsCsv([{ ...base, hum: NaN, tmin: null }]).split('\n')[1]
    expect(line.split(',')).toHaveLength(CSV_HEADER.split(',').length)
    expect(line).toContain(',,')
  })
  it('qc lista as medidas suspeitas', () => {
    expect(readingsCsv([{ ...base, qc: '{"temp":"s","gust":"s"}' }]).split('\n')[1].endsWith(',temp gust')).toBe(true)
  })
})
