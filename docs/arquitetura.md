# Arquitetura

![Arquitetura](img/arquitetura.svg)

## Visão geral

| Parte | Tecnologia | Papel |
|---|---|---|
| **Estação** | ESP32-C3, PlatformIO (Arduino) | Mede, guarda cada leitura num diário na flash, envia por HTTPS, recebe a configuração, dorme. |
| **API + site** | Cloudflare Worker + D1 (SQLite) | Recebe leituras, guarda, entrega dados, serve o site, guarda a configuração, firmware, usuários e registro de atividades. |
| **Tempo real** | Durable Object `Hub` (WebSocket em `/api/live`) | Avisa os navegadores abertos quando uma estação envia, sem eles ficarem consultando. |
| **Alertas** | Cron de 5 min + Telegram | Estação sem dados, bateria, rajada e chuva. Avisa uma vez por mudança de estado. |
| **Site** | React, Vite, Tailwind v4, motion, Lenis, MapLibre | Mapa da rede, página da estação, gráficos, energia, configuração, ajustes e painel do administrador. |
| **Login** | Google Identity Services | Entra com o Google; o Worker confere o ID token e emite um cookie de sessão. Papéis: visitante, usuário e administrador. |
| **Cabo USB** | Web Serial (Chrome, Edge, Opera) | O administrador grava o firmware, entrega Wi-Fi, endereço e chave e aplica a configuração direto na placa. |

Tudo o que o site mostra vem das leituras: não há valores inventados em produção. O **modo demonstração** (sem API) existe só para desenvolvimento e é sinalizado na barra superior.

## Fluxo de uma leitura

```mermaid
sequenceDiagram
    participant S as Estação (ESP32-C3)
    participant W as Worker
    participant D as D1
    participant B as Navegador

    Note over S: acorda, mede e grava no diário (seq, hora UTC)
    S->>W: POST /api/ingest (X-Device-Key, cfg, log, seq[], ts[], medidas[])
    W->>D: busca a estação pelo SHA-256 da chave
    W->>D: grava cada seq uma vez, a mais recente na estação e o resumo das horas tocadas
    W-->>S: { stored, ack, now, config: nova ou null }
    Note over S: avança o "enviado até" para o ack e acerta o relógio por now
    W-)B: WebSocket: aviso com a leitura nova e o último contato
    B->>W: GET /api/stations/serra/readings?since=… (só o que falta)
    Note over B: ao abrir a página: /api/stations (sem varrer as leituras) e /readings?hours=168 (24 h brutas + horas resumidas)
```

## Fluxo de configuração

```mermaid
sequenceDiagram
    participant U as Administrador
    participant B as Navegador
    participant W as Worker
    participant S as Estação

    U->>B: muda o intervalo e clica em Salvar
    B->>W: PUT /api/stations/serra (assinado com ADMIN_TOKEN)
    W->>W: valida limites e sobe a versão
    Note over S: no próximo envio
    S->>W: POST /api/ingest (cfg = versão que tem)
    W-->>S: config nova (versão diferente)
    S->>S: salva na flash e aplica
    S->>W: próximo envio (cfg = versão nova)
    W->>W: marca a configuração como aplicada
```

## Decisões

- **A hora vem do servidor.** Cada resposta traz `now` (UTC); a placa acerta o relógio por ela, corrige a deriva do oscilador e carimba as leituras. O NTP só é usado no boot a frio. Leituras feitas antes de saber a hora vão com a idade, e o servidor calcula.
- **Nada se perde quando a internet cai.** Cada leitura tem um número de sequência e fica num diário na flash (cerca de 250 dias a cada 10 min). O servidor confirma (`ack`) até onde recebeu, e a placa reenvia o resto. Exceções em [problemas conhecidos](pendencias-de-teste.md#problemas-conhecidos).
- **Lote para economizar.** O Wi-Fi é o maior gasto de energia. Enviar a cada 3 leituras em vez de a cada uma corta a maior parte desse gasto (números em [energia.md](energia.md)).
- **Configuração baixada, não empurrada.** A estação dorme, então ela pergunta a cada envio se há versão nova. Não precisa de conexão aberta. Quando a placa está no cabo, o site a entrega direto pela USB.
- **Papéis em vez de uma senha só.** Quem não entrou só vê; o dono altera as estações dele; o administrador cadastra estações e placas. O `ADMIN_TOKEN` ficou para scripts e é assinado, nunca enviado.
- **Sensor e pinos são configuração.** Ligar, desligar ou trocar o sensor de ambiente (BME280 ou AHT20 + BMP280) ou trocar um GPIO não exige regravar o firmware; as regras do ESP32-C3 são conferidas no site, no servidor e na placa.
- **Chave por estação, guardada como hash.** Vazou uma? Gera outra sem mexer nas demais. O banco nunca tem chaves em claro.
- **Um Worker só.** O mesmo Worker serve o site (`web/dist`) e a API, sem CORS e com um único deploy.
- **Resumo por hora.** `readings_hourly` guarda médias, mínimas, máximas, chuva e rajada de cada hora. A lista de estações, o calendário e o histórico longo leem as horas (e a última leitura guardada na própria estação), não as leituras brutas: no plano gratuito o banco cobra por linha lida.
- **Banco simples.** O essencial são `stations` e `readings`; o resto (`events`, `users`, `releases`, `settings`, `claims`, `audit`...) guarda diagnóstico, contas, firmware e configurações. O vento fica em m/s e a pressão em hPa, e o site converte para as unidades escolhidas.
- **Controle de qualidade no servidor.** Medida fora da faixa física vira vazia e gera o evento `qc`; o resto da leitura fica. Reenvio é reconhecido pelo número de sequência (nos formatos antigos, pelos valores) e não duplica a chuva (veja [api.md](api.md)).
- **Pressão da estação no banco, nível do mar na tela.** A estação manda a pressão que mede; o site a reduz ao nível do mar com a altitude cadastrada, que é a pressão comparável entre estações e com os boletins.
- **A placa se recupera sozinha.** Um vigia põe a placa para dormir se a acordada travar, e uma versão nova de firmware que falha volta à anterior (veja [firmware.md](firmware.md)).
- **Campo de vento do mapa.** As partículas usam ponderação inversa da distância entre as estações online. É uma **estimativa visual**, e não um modelo meteorológico.

## Mapa do código

```
estacao-meteo/
├── firmware/            ESP32-C3 (PlatformIO)
│   ├── src/             main (setup/loop), cycle, power, uplink, state, diag, wind, sensors, datalog (diário), clock, account (tempos), net, auth,
│   │                    ota, guard, usblink, bench, events, settings, config, logic.h e windmath.h (regras puras), schema_gen.h (gerado)
│   └── test/            testes da lógica pura (pio test -e native)
├── worker/              Cloudflare Worker + D1
│   ├── src/             index (API), diary (formato 3 e confirmação), quality (controle de qualidade e reenvio), energy, admin, auth, alerts,
│   │                    hub (WebSocket), config, crypto, hourly, schema.ts (gerado)
│   ├── test/            testes de unidade (Vitest)
│   ├── schema.sql       tabelas (e migrations/ para bancos antigos)
│   └── scripts/         seed.mjs (dados de exemplo) e smoke.mjs (testes)
├── web/                 Site (React)
│   └── src/
│       ├── board/       assistente da placa: BoardAssistant, NewBoard, KnownBoard, SensorsForm, steps, useBoardSession
│       ├── components/  MapView, MapPage, StationFigure, StationSettings, ConfigPanel, AdminPage...
│       ├── hooks/       useNetwork, useRoute, useLenis
│       └── lib/         api, derive (cálculos), energy (modelo de consumo), battery, usb, flash, pins, prefs, schema (gerado)
├── pcb/                 placa impressa e esquema elétrico, gerados por script
├── shared/              board-schema.json: fonte única dos campos de configuração (tools/gen_schema.py gera site, API e firmware)
├── adaptacao_sensores_v2/   CAD do anemômetro e da biruta
└── docs/                documentação, figuras e as ferramentas que as geram
```
