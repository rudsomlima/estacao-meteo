-- Formato de envio 3 (firmware 0.8): diário na flash da estação, número de sequência por leitura, confirmação (`ack`) e as
-- medidas do padrão OMM (mínima e máxima de 1 min, desvio da direção, direção e hora da rajada, intensidade da chuva, amostras).
-- Para bancos que já têm o 0006. Bancos novos já nascem com isto no schema.sql.
-- Rode uma vez:  npx wrangler d1 execute estacao-meteo --remote --file=migrations/0007_diario_e_formato_3.sql
ALTER TABLE stations ADD COLUMN sync TEXT;       -- JSON do último envio: {"at","late","bk"} (leituras atrasadas e envios pulados pelo recuo da placa)
ALTER TABLE stations ADD COLUMN log_id INTEGER;   -- id do diário da placa (muda se a flash dela for apagada)
ALTER TABLE stations ADD COLUMN ack INTEGER;      -- maior seq contínuo recebido deste diário

ALTER TABLE readings ADD COLUMN tmin REAL;        -- °C, mínima dos valores de 1 min do período
ALTER TABLE readings ADD COLUMN tmax REAL;
ALTER TABLE readings ADD COLUMN dir_sd REAL;      -- σθ da direção, graus
ALTER TABLE readings ADD COLUMN gust_dir REAL;    -- direção da rajada máxima
ALTER TABLE readings ADD COLUMN gust_at REAL;     -- segundos desde o início do período até a rajada máxima
ALTER TABLE readings ADD COLUMN rain_rate REAL;   -- mm/h, máximo em 1 min
ALTER TABLE readings ADD COLUMN n INTEGER;        -- completude do período: % das amostras esperadas que foram válidas
ALTER TABLE readings ADD COLUMN log_id INTEGER;   -- diário e número de sequência da leitura na placa: não gravar duas vezes
ALTER TABLE readings ADD COLUMN seq INTEGER;
CREATE UNIQUE INDEX IF NOT EXISTS readings_seq ON readings (station_id, log_id, seq) WHERE seq IS NOT NULL;
CREATE TABLE IF NOT EXISTS energy_log (   -- tempos por estado desde o último envio bom (campo `en` do firmware 0.8)
  station_id TEXT NOT NULL, ts INTEGER NOT NULL, span_s INTEGER NOT NULL,
  awake_ms INTEGER NOT NULL, wifi_ms INTEGER NOT NULL, light_ms INTEGER NOT NULL,
  pulse_wakes INTEGER NOT NULL, rain_wakes INTEGER NOT NULL, sends INTEGER NOT NULL, fails INTEGER NOT NULL,
  PRIMARY KEY (station_id, ts)
);
-- Controle de qualidade e resumo por hora ampliado (padrão OMM)
ALTER TABLE readings ADD COLUMN qc TEXT;                       -- JSON {"temp":"s"}: medida suspeita (salto ou incoerência); a leitura é guardada
ALTER TABLE readings_hourly ADD COLUMN expected INTEGER;       -- leituras esperadas na hora (60 / intervalo)
ALTER TABLE readings_hourly ADD COLUMN qc_s INTEGER NOT NULL DEFAULT 0;  -- leituras da hora com alguma medida suspeita
ALTER TABLE readings_hourly ADD COLUMN gust_dir REAL;          -- direção da rajada máxima da hora
ALTER TABLE readings_hourly ADD COLUMN gust_ts INTEGER;        -- unix da rajada máxima da hora
ALTER TABLE readings_hourly ADD COLUMN hum_min REAL;           -- menor umidade da hora
ALTER TABLE readings_hourly ADD COLUMN rr_max REAL;            -- mm/h, maior intensidade de chuva em 1 min
ALTER TABLE stations ADD COLUMN meta TEXT;                     -- JSON da ficha do local: alturas dos sensores, rugosidade, exposição, modelos, calibrações
