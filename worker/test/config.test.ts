import { describe, expect, it } from 'vitest'
import { cleanConfig, pinProblem } from '../src/config'
import { summarize, type Raw } from '../src/hourly'
import { batteryPct, DEFAULT_CONFIG, parseConfig } from '../src/shared'

describe('cleanConfig', () => {
  it('prende nos limites do esquema e arredonda os inteiros', () => {
    const c = cleanConfig({ interval_min: 999, k_wind: -1, send_every: 2.6 }, DEFAULT_CONFIG)
    expect(c.interval_min).toBe(60)
    expect(c.k_wind).toBe(0.05)
    expect(c.send_every).toBe(3)
  })

  it('ignora o que não é número e química desconhecida', () => {
    const c = cleanConfig({ interval_min: '5', battery_chem: 'nuclear' }, DEFAULT_CONFIG)
    expect(c.interval_min).toBe(DEFAULT_CONFIG.interval_min)
    expect(c.battery_chem).toBe(DEFAULT_CONFIG.battery_chem)
  })

  it('completa campos que uma configuração antiga não tinha', () => {
    const old = { ...DEFAULT_CONFIG } as Record<string, unknown>
    delete old.has_rain
    expect(cleanConfig({}, old as typeof DEFAULT_CONFIG).has_rain).toBe(1)
  })
})

describe('pinProblem', () => {
  it('aceita o padrão', () => expect(pinProblem(DEFAULT_CONFIG)).toBeNull())
  it('recusa pino repetido', () => expect(pinProblem({ ...DEFAULT_CONFIG, pin_rain: DEFAULT_CONFIG.pin_wind })).toMatch(/GPIO4/))
  it('recusa pino de boot', () => expect(pinProblem({ ...DEFAULT_CONFIG, pin_wind: 9 })).toMatch(/GPIO9/))
  it('recusa chuva que não acorda do deep sleep', () => expect(pinProblem({ ...DEFAULT_CONFIG, pin_rain: 10 })).toMatch(/deep sleep/))
  it('bateria e alimentação I²C podem ficar sem uso', () => expect(pinProblem({ ...DEFAULT_CONFIG, pin_vbat: 255, pin_i2c_pwr: 255, pin_vane_pwr: 255 })).toBeNull())
  it('a alimentação da biruta não repete outro pino', () => expect(pinProblem({ ...DEFAULT_CONFIG, pin_vane_pwr: DEFAULT_CONFIG.pin_wind })).toMatch(/GPIO/))
  it('a alimentação da biruta num pino livre vale', () => expect(pinProblem({ ...DEFAULT_CONFIG, pin_vane_pwr: 5 })).toBeNull())
  it('os pinos da placa impressa valem', () => expect(pinProblem({ ...DEFAULT_CONFIG, pin_i2c_pwr: 10, pin_vane_pwr: 5, pin_vbat_en: 1 })).toBeNull())
  it('a chave do divisor não repete outro pino', () => expect(pinProblem({ ...DEFAULT_CONFIG, pin_vbat_en: DEFAULT_CONFIG.pin_vbat })).toMatch(/GPIO0/))
})

describe('parseConfig', () => {
  it('sensor de ambiente de uma opção que deixou de existir vira BME280', () => {
    expect(parseConfig(JSON.stringify({ env_sensor: 2 })).env_sensor).toBe(1)
    expect(parseConfig(JSON.stringify({ env_sensor: 3 })).env_sensor).toBe(1)
    expect(parseConfig(JSON.stringify({ env_sensor: 0 })).env_sensor).toBe(0)
    expect(parseConfig(JSON.stringify({ env_sensor: 1 })).env_sensor).toBe(1)
  })
  it('o módulo AHT20 + BMP280 é o sensor 4, e valores acima dele são limitados a 4', () => {
    expect(parseConfig(JSON.stringify({ env_sensor: 4 })).env_sensor).toBe(4)
    expect(parseConfig(JSON.stringify({ env_sensor: 9 })).env_sensor).toBe(4)
  })
})

describe('batteryPct', () => {
  it('interpola a curva', () => expect(batteryPct(3.75, 'li')).toBe(53))
  it('fica entre 0 e 100', () => {
    expect(batteryPct(2, 'li')).toBe(0)
    expect(batteryPct(5, 'li')).toBe(100)
  })
  it('NaN é zero', () => expect(batteryPct(Number.NaN, 'li')).toBe(0))
  it('química desconhecida usa Li-ion', () => expect(batteryPct(3.75, 'x')).toBe(53))
})

describe('summarize (resumo por hora)', () => {
  const row = (o: Partial<Raw>): Raw => ({ ts: 0, temp: null, hum: null, pres: null, wind: null, gust: null, dir: null, rain: null, vbat: null, rssi: null, ...o })

  it('soma a chuva e pega extremos', () => {
    const s = summarize(1, [row({ temp: 10, rain: 0.2, gust: 3 }), row({ temp: 14, rain: 0.4, gust: 7 })])
    expect(s.rain).toBe(0.6)
    expect(s.temp_min).toBe(10)
    expect(s.temp_max).toBe(14)
    expect(s.temp_avg).toBe(12)
    expect(s.gust_max).toBe(7)
  })

  it('direção é média vetorial: 350° e 10° dão norte, não sul', () => {
    const s = summarize(1, [row({ dir: 350, wind: 2 }), row({ dir: 10, wind: 2 })])
    expect(s.dir === 0 || s.dir === 360).toBe(true)
  })

  it('a direção pesa o vento', () => {
    const s = summarize(1, [row({ dir: 90, wind: 10 }), row({ dir: 180, wind: 0.5 })])
    expect(s.dir).toBeLessThan(100)
  })

  it('sem direção nenhuma fica vazia', () => expect(summarize(1, [row({ wind: 0 })]).dir).toBeNull())
})
