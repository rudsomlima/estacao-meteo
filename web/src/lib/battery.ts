import type { BatteryChem } from '../types'
import { BATTERY_CURVES, batteryPct as pct } from './schema'

export interface Chem {
  label: string
  min: number // tensão vazia
  max: number // tensão cheia
  color: string
  slow_below_v: number // sugestão: espaçar envios abaixo disso
  critical_v: number // sugestão: hibernar abaixo disso
  curve: [number, number][] // tensão em repouso -> % de carga (shared/board-schema.json)
}


export const CHEMS: Record<BatteryChem, Chem> = {
  li: { label: 'Li-ion 18650', min: 3.0, max: 4.2, color: '#4ade80', slow_below_v: 3.55, critical_v: 3.2, curve: BATTERY_CURVES.li },
  lfp: {
    label: 'LiFePO4', min: 2.8, max: 3.6, color: '#60a5fa', slow_below_v: 3.1, critical_v: 2.9,
    curve: BATTERY_CURVES.lfp,
  },
  lipo: { label: 'LiPo 1S', min: 3.3, max: 4.2, color: '#c084fc', slow_below_v: 3.6, critical_v: 3.35, curve: BATTERY_CURVES.lipo },
  aa: {
    label: '2× AA alcalina', min: 2.0, max: 3.2, color: '#fbbf24', slow_below_v: 2.3, critical_v: 2.1,
    curve: BATTERY_CURVES.aa,
  },
}

export const CHEM_KEYS = Object.keys(CHEMS) as BatteryChem[]

/** Carga (%) pela tensão em repouso: curva de shared/board-schema.json, a mesma da API. */
export const batteryPct = (v: number, chem: BatteryChem) => pct(v, chem)

/** Abaixo disto não há célula ligada (placa na USB ou pino solto): o firmware usa o mesmo limite. */
export const NO_BATTERY_V = 2
export const hasBattery = (v: number | null | undefined) => v != null && v >= NO_BATTERY_V
