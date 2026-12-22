/** Uma leitura enviada pelo ESP32 a cada ciclo. Vento em m/s, chuva em mm desde a leitura anterior. */
export interface Reading {
  ts: number // unix, segundos
  temp: number // °C
  hum: number // % (NaN quando a leitura veio sem umidade)
  pres: number // hPa (nível da estação)
  wind: number // m/s, média da janela
  gust: number // m/s, maior média curta dentro da janela
  dir: number // graus, de onde o vento vem (0 = N, horário)
  rain: number // mm acumulados desde a leitura anterior
  vbat: number // V
  rssi: number // dBm
  /** "h": média de uma hora (histórico longo); sem isso é uma leitura da estação */
  agg?: 'h'
  // padrão OMM (formato 3): vazios em leituras antigas e no histórico por hora
  tmin?: number | null; tmax?: number | null; dir_sd?: number | null; gust_dir?: number | null; gust_at?: number | null
  rain_rate?: number | null; n?: number | null
  /** medidas suspeitas, por exemplo {"temp":"s"} */
  qc?: string | null
}

export type BatteryChem = 'li' | 'lfp' | 'lipo' | 'aa'

/** Configuração que o ESP32 baixa a cada ciclo. As duas últimas linhas só servem ao site. */
export interface StationConfig {
  interval_min: number
  wind_window_s: number
  gust_window_s: number
  samples: number
  wifi_timeout_s: number
  mm_per_tip: number
  k_wind: number
  wind_offset?: number // m/s somados quando o rotor gira (vento de partida): v = a + k·f
  dir_offset: number
  temp_offset?: number // °C somados à temperatura medida (calibração)
  hum_offset?: number // pontos de umidade somados
  pres_offset?: number // hPa somados à pressão da estação
  slow_below_v: number
  slow_factor: number
  critical_v: number
  charge_above_v: number // 0 = desligado; acima disso a estação considera que está carregando
  charge_interval_min: number // intervalo enquanto carrega
  send_every: number // envia a cada N leituras (lote)
  rain_both_edges: number // 1 = conta as duas viradas do sinal (ímã para sobre o sensor num dos lados)
  continuous_wind: number // 1 = conta o vento o ciclo todo em light sleep
  urgent_gust_kmh: number // 0 = desligado; acima disso envia na hora
  bench_min: number // minutos do modo bancada ao ligar (0 = desligado)
  idle_every?: number // sem leitura de sensor: sinal de vida a cada N leituras
  env_sensor?: number // 0 nenhum, 1 BME280, 4 AHT20 + BMP280
  has_wind?: number // 0 = sem anemômetro: vento e rajada não existem (e o servidor ignora o que a placa mandar)
  has_vane?: number // 0 = sem biruta: direção do vento não existe
  has_rain?: number // 0 = sem pluviômetro: chuva não existe
  pin_sda?: number // pinos do ESP32-C3 (GPIO)
  pin_scl?: number
  pin_wind?: number
  pin_rain?: number
  pin_vbat?: number
  pin_i2c_pwr?: number // VCC dos módulos I²C, desligado no deep sleep
  pin_vane_pwr?: number // VCC só do AS5600 (biruta): ligado na hora de ler a direção; 255 = ligado sempre
  pin_vbat_en?: number // MOSFET que liga o divisor da bateria só na hora de medir; 255 = divisor sempre ligado
  http_plain?: number // 1 = envia por HTTP assinado, sem TLS (gasta menos; o conteúdo fica legível na rede)
  wifi_tx_save?: number // 1 = a estação reduz sozinha a potência de transmissão do Wi-Fi quando o sinal é bom
  battery_chem: BatteryChem
  battery_mah: number
  version: number
}

export interface DaySummary {
  rain: number
  tmin: number
  tmax: number
  gust: number
}

export interface Station {
  id: string
  name: string
  city: string
  lat: number
  lon: number
  alt: number
  config: StationConfig
  /** ficha do local (alturas dos sensores, rugosidade, exposição, modelos e calibrações) */
  site?: SiteMeta
  /** versão da configuração que a estação disse ter na última vez que enviou */
  cfg_applied: number
  last_seen: number | null
  /** estado do último envio: leituras atrasadas que chegaram e envios que a placa pulou por causa do recuo */
  sync?: { at: number; late: number; bk: number } | null
  fw_version: string | null
  /** bateria (V) e sinal Wi-Fi (dBm) do último contato, mesmo quando a placa não mediu nada */
  vbat: number | null
  rssi: number | null
  latest: Reading | null
  day: DaySummary | null
  /** o usuário logado pode alterar esta estação (é o dono, ou administrador) */
  can_edit?: boolean
  /** só vem para o administrador */
  owner_email?: string | null
  /** quando a estação confirmou a versão atual da configuração */
  cfg_applied_at?: number | null
  /** versão da configuração entregue por último à estação e quando foi entregue pela primeira vez */
  cfg_sent?: number | null
  cfg_sent_at?: number | null
  /** comando pedido pelo administrador (reinício) e as etapas: pedido, entregue à estação, confirmado por ela */
  command?: StationCommand | null
}

export interface StationCommand { name: string; at: number | null; sent: number | null; done: number | null }

/** Um dia local resumido (do endpoint /daily). */
export interface DailyRow {
  day: string // AAAA-MM-DD
  tmin: number; tmax: number; tavg: number
  rain: number; gust: number; wind: number
  pmin: number; pmax: number; n: number
  // resumo climatológico (API com o resumo por hora ampliado); ausentes na demonstração
  tmean?: number | null; hum_avg?: number | null; hum_min?: number | null; pres_avg?: number | null
  gust_dir?: number | null; gust_ts?: number | null; rr_max?: number | null
  hours?: number; hours_ok?: number; qc_s?: number; complete?: boolean
}

/** Ficha do local da estação (padrão OMM). Fica fora da configuração da placa. */
export interface SiteMeta {
  h_wind: number | null; h_temp: number | null; h_rain: number | null
  z0: number | null; exposure: number | null
  model_wind: string; model_temp: string; model_rain: string; model_pres: string
  cal_wind: string; cal_temp: string; cal_rain: string
}

export interface StationEvent {
  ts: number
  kind: 'boot' | 'ota_fail' | 'ota_ok' | 'bench' | 'tls' | 'north' | 'wind_cal' | 'info' | 'qc'
  [k: string]: unknown
}

export interface FirmwareInfo {
  published: { version: string; size: number; sha256: string; uploaded_at: number } | null
  installed: string | null
}

export type Source = 'api' | 'demo'
