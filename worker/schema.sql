-- Uma linha por estação. A chave do dispositivo nunca é guardada: só o SHA-256 dela.
-- O mesmo hash serve de segredo para assinar os envios em HTTP (veja docs/api.md).
CREATE TABLE IF NOT EXISTS stations (
  id          TEXT PRIMARY KEY,           -- "serra", usado na URL /#/s/serra
  name        TEXT NOT NULL,
  city        TEXT NOT NULL DEFAULT '',
  lat         REAL NOT NULL,
  lon         REAL NOT NULL,
  alt         REAL NOT NULL DEFAULT 0,
  key_hash    TEXT NOT NULL UNIQUE,
  config      TEXT NOT NULL,              -- JSON com o que o ESP32 baixa (ver DEFAULT_CONFIG em shared.ts)
  created_at  INTEGER NOT NULL,
  nonce       TEXT NOT NULL DEFAULT '',   -- desafio do modo assinado (HTTP); muda a cada envio
  cfg_applied INTEGER NOT NULL DEFAULT 0, -- versão da configuração que a estação disse ter
  last_seen   INTEGER,                    -- último contato (segundos)
  fw_version  TEXT,                       -- versão do firmware que a estação disse ter
  vbat        REAL,                       -- bateria (V) e sinal Wi-Fi (dBm) do último contato, mesmo sem leitura de sensor
  rssi        REAL,
  owner_email TEXT,                       -- dono da estação (login Google); vazio = só o administrador mexe
  cfg_applied_at INTEGER,                 -- quando a estação confirmou a versão da configuração
  cfg_sent    INTEGER,                    -- versão da configuração entregue por último à estação (na resposta do envio)
  cfg_sent_at INTEGER,                    -- quando essa versão foi entregue pela primeira vez
  cmd         TEXT,                       -- comando pedido pelo administrador ("restart"); a estação o recebe no próximo envio
  cmd_at      INTEGER,                    -- quando foi pedido
  cmd_sent    INTEGER,                    -- quando a resposta com o comando foi entregue à estação
  cmd_done    INTEGER,                    -- quando a estação confirmou (voltou a ligar depois de receber)
  latest      TEXT,                       -- a leitura mais recente (JSON), para a lista de estações não varrer as leituras
  log_id      INTEGER,                    -- id do diário da placa (muda se a flash dela for apagada)
  sync        TEXT,                       -- JSON do último envio: {"at","late","bk"} (leituras atrasadas e envios pulados pelo recuo da placa)
  ack         INTEGER,                    -- maior seq contínuo recebido deste diário (formato 3)
  meta        TEXT                        -- JSON da ficha do local (veja src/meta.ts)
);

CREATE TABLE IF NOT EXISTS readings (
  station_id TEXT NOT NULL REFERENCES stations(id) ON DELETE CASCADE,
  ts   INTEGER NOT NULL,                 -- unix, segundos (carimbado pelo servidor)
  temp REAL, hum REAL, pres REAL,
  wind REAL, gust REAL, dir REAL,
  rain REAL,                             -- mm desde a leitura anterior
  vbat REAL, rssi REAL,
  tmin REAL, tmax REAL,                  -- °C, mínima e máxima dos valores de 1 min do período (formato 3, padrão OMM)
  dir_sd REAL,                           -- σθ da direção, graus
  gust_dir REAL, gust_at REAL,           -- direção da rajada máxima e segundos desde o início do período até ela
  rain_rate REAL,                        -- mm/h, máximo em 1 min
  n INTEGER,                             -- completude do período: % das amostras esperadas que foram válidas (0-100)
  log_id INTEGER, seq INTEGER,           -- diário e número de sequência da leitura na placa (formato 3): não gravar duas vezes
  qc TEXT,                               -- JSON {"temp":"s"}: medida suspeita (salto ou incoerência); a leitura é guardada
  PRIMARY KEY (station_id, ts)
) WITHOUT ROWID;
CREATE UNIQUE INDEX IF NOT EXISTS readings_seq ON readings (station_id, log_id, seq) WHERE seq IS NOT NULL;

-- Resumo por hora das leituras: 24 h da lista, calendário e histórico longo (veja src/hourly.ts).
CREATE TABLE IF NOT EXISTS readings_hourly (
  station_id TEXT NOT NULL,
  hour       INTEGER NOT NULL,             -- unix / 3600
  n INTEGER NOT NULL,
  temp_avg REAL, temp_min REAL, temp_max REAL,
  hum_avg REAL, hum_n INTEGER NOT NULL DEFAULT 0,
  pres_avg REAL, pres_min REAL, pres_max REAL,
  wind_avg REAL, gust_max REAL, dir REAL,
  rain REAL NOT NULL DEFAULT 0, vbat_avg REAL, rssi_avg REAL,
  expected INTEGER,                        -- leituras esperadas na hora (60 / intervalo)
  qc_s INTEGER NOT NULL DEFAULT 0,         -- leituras da hora com alguma medida suspeita
  gust_dir REAL, gust_ts INTEGER,          -- direção e hora (unix) da rajada máxima da hora
  hum_min REAL,                            -- menor umidade da hora
  rr_max REAL,                             -- mm/h, maior intensidade de chuva em 1 min
  PRIMARY KEY (station_id, hour)
) WITHOUT ROWID;
CREATE INDEX IF NOT EXISTS readings_hourly_hour ON readings_hourly (hour);

-- Eventos do firmware: reinícios, falhas de atualização, modo bancada.
CREATE TABLE IF NOT EXISTS events (
  id         INTEGER PRIMARY KEY AUTOINCREMENT,
  station_id TEXT NOT NULL,
  ts         INTEGER NOT NULL,
  kind       TEXT NOT NULL,
  data       TEXT NOT NULL DEFAULT '{}'
);
CREATE INDEX IF NOT EXISTS events_station_ts ON events (station_id, ts DESC);

-- Configurações do servidor (hoje: Telegram). O token nunca volta para o navegador.
CREATE TABLE IF NOT EXISTS settings (
  key   TEXT PRIMARY KEY,
  value TEXT NOT NULL
);

-- Estado dos alertas, para avisar só quando o nível muda.
CREATE TABLE IF NOT EXISTS alert_state (
  station_id TEXT NOT NULL,
  kind       TEXT NOT NULL,
  level      TEXT NOT NULL,
  ts         INTEGER NOT NULL,
  PRIMARY KEY (station_id, kind)
) WITHOUT ROWID;

-- Códigos de pareamento: o administrador gera, quem instala digita no portal da estação.
-- Guarda só o hash do código. Vale uma vez e expira.
CREATE TABLE IF NOT EXISTS claims (
  code_hash  TEXT PRIMARY KEY,
  station_id TEXT NOT NULL,
  expires_at INTEGER NOT NULL
) WITHOUT ROWID;

-- Firmware publicado para atualização pelo ar (OTA), em pedaços de base64.
CREATE TABLE IF NOT EXISTS firmware (
  station_id  TEXT PRIMARY KEY,
  version     TEXT NOT NULL,
  size        INTEGER NOT NULL,
  sha256      TEXT NOT NULL,
  chunks      INTEGER NOT NULL,
  uploaded_at INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS firmware_chunks (
  station_id TEXT NOT NULL,
  idx        INTEGER NOT NULL,
  data       TEXT NOT NULL,
  PRIMARY KEY (station_id, idx)
) WITHOUT ROWID;

-- Usuários que entraram com o Google. O papel "admin" vem de ADMIN_EMAILS (wrangler.toml) ou é dado por outro administrador.
CREATE TABLE IF NOT EXISTS users (
  email      TEXT PRIMARY KEY,
  name       TEXT NOT NULL DEFAULT '',
  picture    TEXT NOT NULL DEFAULT '',
  role       TEXT NOT NULL DEFAULT 'user',   -- 'user' | 'admin'
  created_at INTEGER NOT NULL,
  last_login INTEGER NOT NULL
);

-- Versões de firmware (uma cópia só, atribuída a várias estações) e a quem cada uma foi atribuída.
CREATE TABLE IF NOT EXISTS releases (
  id         INTEGER PRIMARY KEY AUTOINCREMENT,
  version    TEXT NOT NULL,
  size       INTEGER NOT NULL,
  sha256     TEXT NOT NULL,
  chunks     INTEGER NOT NULL,
  notes      TEXT NOT NULL DEFAULT '',
  created_by TEXT NOT NULL DEFAULT '',
  created_at INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS release_chunks (
  release_id INTEGER NOT NULL,
  idx        INTEGER NOT NULL,
  data       TEXT NOT NULL,
  PRIMARY KEY (release_id, idx)
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS fw_assign (
  station_id  TEXT PRIMARY KEY,
  release_id  INTEGER NOT NULL,
  assigned_at INTEGER NOT NULL
);

-- Quem fez o quê (alterações de configuração, firmware, usuários, token).
CREATE TABLE IF NOT EXISTS audit (
  id     INTEGER PRIMARY KEY AUTOINCREMENT,
  ts     INTEGER NOT NULL,
  actor  TEXT NOT NULL,
  action TEXT NOT NULL,
  target TEXT NOT NULL DEFAULT '',
  detail TEXT NOT NULL DEFAULT ''
);
CREATE INDEX IF NOT EXISTS audit_ts ON audit (ts DESC);

CREATE TABLE IF NOT EXISTS metrics (
  day TEXT NOT NULL,                    -- AAAA-MM-DD (horário de Brasília)
  k   TEXT NOT NULL,                    -- req, ingest, visit, view, ws, login, err, denied, rows, d1w
  n   INTEGER NOT NULL DEFAULT 0,
  PRIMARY KEY (day, k)
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS visitors (
  day TEXT NOT NULL,
  h   TEXT NOT NULL,                    -- hash do IP + dia (muda todo dia, não identifica ninguém)
  PRIMARY KEY (day, h)
) WITHOUT ROWID;

CREATE TABLE IF NOT EXISTS energy_log (   -- tempos por estado desde o último envio bom (campo `en` do firmware 0.8)
  station_id TEXT NOT NULL, ts INTEGER NOT NULL, span_s INTEGER NOT NULL,
  awake_ms INTEGER NOT NULL, wifi_ms INTEGER NOT NULL, light_ms INTEGER NOT NULL,
  pulse_wakes INTEGER NOT NULL, rain_wakes INTEGER NOT NULL, sends INTEGER NOT NULL, fails INTEGER NOT NULL,
  PRIMARY KEY (station_id, ts)
);
