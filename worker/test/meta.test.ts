import { describe, expect, it } from 'vitest'
import { cleanMeta, META_EMPTY, parseMeta } from '../src/meta'

describe('ficha do local', () => {
  it('aceita valores válidos e arredonda a classe de exposição', () => {
    const m = cleanMeta({ h_wind: 10, h_temp: 1.5, z0: 0.03, exposure: 2.4, model_wind: ' Windicator ', cal_wind: '2026-12-01' })
    expect(m).toMatchObject({ h_wind: 10, h_temp: 1.5, z0: 0.03, exposure: 2, model_wind: 'Windicator', cal_wind: '2026-12-01' })
  })
  it('valor fora da faixa, texto no lugar de número e data inválida viram vazio', () => {
    const m = cleanMeta({ h_wind: 500, h_temp: '2', exposure: 9, cal_rain: '01/12/2026', model_temp: 42 })
    expect(m).toEqual(META_EMPTY)
  })
  it('JSON ilegível no banco não derruba', () => {
    expect(parseMeta('{')).toEqual(META_EMPTY)
    expect(parseMeta(null)).toEqual(META_EMPTY)
  })
})
