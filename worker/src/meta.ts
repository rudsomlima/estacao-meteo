/**
 * Ficha do local da estação (padrão OMM): alturas dos sensores, rugosidade do terreno, classe de exposição, modelos dos
 * sensores e datas de calibração. É texto livre e números, sem relação com a configuração da placa (por isso fica fora do
 * shared/board-schema.json): a placa nunca a recebe. Funções puras, testadas em test/meta.test.ts.
 */

export interface SiteMeta {
  h_wind: number | null      // m acima do solo (OMM: 10 m em terreno aberto)
  h_temp: number | null      // m (OMM: 1,25 a 2 m)
  h_rain: number | null      // m
  z0: number | null          // m, rugosidade do terreno (padrão 0,03 = grama baixa)
  exposure: number | null    // classe de exposição OMM/Davis, 1 (melhor) a 5 (pior)
  model_wind: string; model_temp: string; model_rain: string; model_pres: string
  cal_wind: string; cal_temp: string; cal_rain: string // data da última calibração, AAAA-MM-DD ou vazio
}

export const META_EMPTY: SiteMeta = {
  h_wind: null, h_temp: null, h_rain: null, z0: null, exposure: null,
  model_wind: '', model_temp: '', model_rain: '', model_pres: '', cal_wind: '', cal_temp: '', cal_rain: '',
}

export const META_LIMITS = { h_wind: [0.5, 100], h_temp: [0.2, 20], h_rain: [0, 20], z0: [0.0001, 5], exposure: [1, 5] } as const

const num = (v: unknown, [lo, hi]: readonly [number, number]) => (typeof v === 'number' && Number.isFinite(v) && v >= lo && v <= hi ? v : null)
const txt = (v: unknown, max: number) => (typeof v === 'string' ? v.trim().slice(0, max) : '')
const date = (v: unknown) => (typeof v === 'string' && /^\d{4}-\d{2}-\d{2}$/.test(v) && !Number.isNaN(Date.parse(v)) ? v : '')

/** Aceita qualquer entrada: o que não valida vira vazio. */
export function cleanMeta(input: unknown): SiteMeta {
  const o = (input && typeof input === 'object' ? input : {}) as Record<string, unknown>
  const exp = num(o.exposure, META_LIMITS.exposure)
  return {
    h_wind: num(o.h_wind, META_LIMITS.h_wind), h_temp: num(o.h_temp, META_LIMITS.h_temp), h_rain: num(o.h_rain, META_LIMITS.h_rain),
    z0: num(o.z0, META_LIMITS.z0), exposure: exp === null ? null : Math.round(exp),
    model_wind: txt(o.model_wind, 60), model_temp: txt(o.model_temp, 60), model_rain: txt(o.model_rain, 60), model_pres: txt(o.model_pres, 60),
    cal_wind: date(o.cal_wind), cal_temp: date(o.cal_temp), cal_rain: date(o.cal_rain),
  }
}

export const parseMeta = (s: string | null): SiteMeta => { try { return cleanMeta(s ? JSON.parse(s) : null) } catch { return { ...META_EMPTY } } }
