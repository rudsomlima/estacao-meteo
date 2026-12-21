import { describe, expect, it } from 'vitest'
import { HW, cycle, measuredEnergy, type EnergyRow } from './energy'
import { SCHEMA_DEFAULTS } from './schema'
import type { StationConfig } from '../types'

const base = { ...(SCHEMA_DEFAULTS as unknown as StationConfig), continuous_wind: 1, has_vane: 1 }

describe('energia', () => {
  it('a biruta com pino próprio consome bem menos no modo contínuo', () => {
    const on = cycle({ ...base, pin_vane_pwr: 255 }).avg
    const cut = cycle({ ...base, pin_vane_pwr: 5 }).avg
    expect(on - cut).toBeGreaterThan(1.3)   // ~1,5 mA a menos
    expect(cut).toBeLessThan(0.5)
  })
  it('a energia medida usa os tempos contados pela placa', () => {
    // 10 min: 5 s acordada (2 s de Wi-Fi), 590 s em light sleep, 5 s em deep sleep
    const row: EnergyRow = { ts: 1, span_s: 600, awake_ms: 5000, wifi_ms: 2000, light_ms: 590000, pulse_wakes: 100, rain_wakes: 0, sends: 1, fails: 0 }
    const m = measuredEnergy([row], { ...base, pin_vane_pwr: 5 })!
    const expected = (3 * (HW.cpu_mA + HW.vane_pulse_mA) + 2 * HW.wifi_mA + 590 * (HW.light_mA + HW.pulse_mA + HW.vane_pulse_mA) + 5 * HW.sleep_mA) / 600
    expect(m.avg).toBeCloseTo(expected, 6)
    expect(m.mAhDay).toBeCloseTo(expected * 24, 6)
    expect(m.sends).toBe(1)
  })
  it('sem tempo contado não há medida', () => expect(measuredEnergy([], base)).toBeNull())
})
