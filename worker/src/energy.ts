// Contabilidade de energia da placa (campo `en` do envio, firmware 0.8): tempos por estado desde o último envio bom.
// O site os combina com as correntes de web/src/lib/energy.ts para calcular os mAh/dia reais.

export interface EnergyRow {
  span_s: number; awake_ms: number; wifi_ms: number; light_ms: number
  pulse_wakes: number; rain_wakes: number; sends: number; fails: number
}

const MAX_SPAN_S = 7 * 86400   // um período maior que isto é lixo (a placa ficou dias sem enviar: o contador ainda vale, mas não passa disto)

/** Valida o objeto `en` do envio. null se faltar ou se for incoerente (acordada maior que o período, por exemplo). */
export function parseEnergy(raw: unknown): EnergyRow | null {
  if (!raw || typeof raw !== 'object') return null
  const o = raw as Record<string, unknown>
  const n = (k: string, max: number): number | null => {
    const v = o[k]
    return typeof v === 'number' && Number.isFinite(v) && v >= 0 && v <= max ? Math.round(v) : null
  }
  const span_s = n('s', MAX_SPAN_S * 4)
  const awake_ms = n('a', 4_294_967_295), wifi_ms = n('w', 4_294_967_295), light_ms = n('l', 4_294_967_295)
  const pulse_wakes = n('p', 65535), rain_wakes = n('r', 65535), sends = n('o', 65535), fails = n('f', 65535)
  if (span_s === null || span_s < 1 || awake_ms === null || wifi_ms === null || light_ms === null || pulse_wakes === null || rain_wakes === null || sends === null || fails === null) return null
  // o tempo acordado mais o de light sleep não passa do período (folga de 2 s por arredondamento); o Wi-Fi cabe no acordado
  if (awake_ms + light_ms > (span_s + 2) * 1000 || wifi_ms > awake_ms + 2000) return null
  return { span_s, awake_ms, wifi_ms, light_ms, pulse_wakes, rain_wakes, sends, fails }
}

/** Soma as linhas de energia de um dia (ou de qualquer intervalo). */
export function sumEnergy(rows: EnergyRow[]): EnergyRow {
  const z: EnergyRow = { span_s: 0, awake_ms: 0, wifi_ms: 0, light_ms: 0, pulse_wakes: 0, rain_wakes: 0, sends: 0, fails: 0 }
  for (const r of rows) for (const k of Object.keys(z) as (keyof EnergyRow)[]) z[k] += r[k]
  return z
}
