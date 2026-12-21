import type { Reading } from '../types'

/** Cabeçalho do CSV de exportação: unidade no nome de cada coluna, hora em ISO 8601 UTC. */
export const CSV_HEADER = [
  'data_hora_utc', 'unix', 'temperatura_c', 'umidade_pct', 'pressao_estacao_hpa', 'vento_medio_ms', 'rajada_ms', 'direcao_graus',
  'chuva_mm', 'bateria_v', 'sinal_dbm', 'temp_min_c', 'temp_max_c', 'direcao_desvio_graus', 'rajada_direcao_graus',
  'rajada_apos_inicio_s', 'chuva_max_mm_h', 'completude_pct', 'qc',
].join(',')

const cell = (v: unknown) => (typeof v === 'number' ? (Number.isFinite(v) ? String(v) : '') : v == null ? '' : String(v))

/** Uma linha por leitura. Medida vazia (sensor ausente, leitura antiga) fica em branco; `qc` lista as medidas suspeitas (ex.: temp). */
export function readingsCsv(rs: Reading[]): string {
  const lines = rs.map((r) => {
    let qc = ''
    try { qc = r.qc ? Object.keys(JSON.parse(r.qc) as object).join(' ') : '' } catch { qc = '' }
    // dado vindo do histórico por hora (agg) não é uma leitura da estação: o CSV bruto não o recebe
    return [new Date(r.ts * 1000).toISOString().replace('.000Z', 'Z'), r.ts, r.temp, r.hum, r.pres, r.wind, r.gust, r.dir, r.rain, r.vbat, r.rssi,
      r.tmin, r.tmax, r.dir_sd, r.gust_dir, r.gust_at, r.rain_rate, r.n, qc].map(cell).join(',')
  })
  return [CSV_HEADER, ...lines].join('\n')
}
