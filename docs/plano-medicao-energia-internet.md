# Plano: medições no padrão OMM, consumo e internet ruim

Plano aprovado para execução em etapas. Aberto em 2026-12-20, no branch `revisao-geral` (firmware 0.7.0). Objetivos:

1. Medir, calcular e apresentar os dados como uma estação profissional (padrões da OMM).
2. Reduzir o consumo ao mínimo e documentar circuitos e opções de hardware.
3. Funcionar bem num local com internet ruim: não perder dados e não gastar a bateria tentando enviar.

O andamento de cada tarefa fica na tabela [Andamento](#andamento), no fim deste arquivo.

---

## Como executar este plano (leia antes de começar)

Este documento é a fonte para quem for executar, pessoa ou modelo de IA, sem o histórico da conversa em que foi feito.

1. **Leia primeiro** o [`CLAUDE.md`](../CLAUDE.md) da raiz e o [`docs/README.md`](README.md). As regras de lá valem aqui, principalmente:
   - interface e manuais em português do Brasil;
   - campos de configuração só em [`shared/board-schema.json`](../shared/board-schema.json), seguidos de `python tools/gen_schema.py` e `python tools/check_contract.py`;
   - **nada de commit, push ou deploy sem pedido explícito do usuário**;
   - os arquivos `adaptacao_sensores_v2/fonte/placas_bambu.py`, `docs/opcoes-ligacao-fios.html` e `result.json` são do usuário: nunca entram em commit.
2. **Siga a ordem** da seção [Ordem de execução](#ordem-de-execução). Faça **uma fase por sessão** e rode as verificações da fase antes de passar à seguinte.
3. **Decisões pendentes:** uma tarefa marcada com **[depende de Dx]** só é executada se a decisão Dx estiver respondida na seção [Decisões pendentes](#decisões-pendentes). Sem resposta, pule a tarefa, marque "aguarda Dx" na tabela de andamento e avise o usuário no fim da sessão.
4. **Compatibilidade:** placas já instaladas rodam o firmware 0.7.0, que envia no formato `fmt:2`. **O servidor precisa continuar aceitando o formato antigo.** Nunca mude a tabela de partições: isso obrigaria a gravar a imagem completa e apagaria Wi-Fi e chave das placas em campo.
5. **Hardware:** quase nada deste plano pôde ser testado em placa real. Registre em [`pendencias-de-teste.md`](pendencias-de-teste.md) cada coisa que depender de bancada (consumo, tempo de partida do AS5600, gravação na flash, deriva do relógio).
6. **Ao fim de cada fase:**
   - atualize a tabela de andamento;
   - escreva um resumo curto na seção [Resultado](#resultado);
   - rode `git diff --check` e `python docs/tools/check_links.py`.
7. **Quando o plano errar:** se um detalhe técnico daqui estiver errado no código real (nome de função, linha, API do core Arduino), siga o código, corrija o plano e anote a correção no Resultado.

### Verificações (rodar conforme a parte tocada)

| Parte | Comandos |
|---|---|
| Firmware | `cd firmware && pio run` e `pio test -e native` (o `pio run` falha às vezes dentro do OneDrive: rode de novo) |
| Imagens de fábrica | `python firmware/tools/make_factory.py`, depois de mudar o firmware |
| Esquema | `python tools/gen_schema.py --check` e `python tools/check_contract.py` |
| API | `cd worker && npm run check && npm test` (o `npm run smoke` precisa do Worker local num banco limpo) |
| Site | `cd web && npm run build && npm test` |
| Manuais | `python docs/tools/check_links.py` e `git diff --check` |

---

## 0. Diagnóstico (2026-12-20)

| Área | Como está | O que a OMM pede | Gravidade |
|---|---|---|---|
| Vento, modo janela (padrão) | uma amostra de 8 s a cada 10 min ([`cycle.cpp`](../firmware/src/cycle.cpp), `windowCycle`) | média de 10 min e rajada de 3 s em todo o período | **alta**: não é média |
| Vento, modo contínuo | média, rajada e direção do período inteiro ([`wind.cpp`](../firmware/src/wind.cpp), `windMeasure`) | ok, mas faltam σθ, hora e direção da rajada | média |
| Temperatura | uma leitura (rajada de `samples` amostras) por ciclo de 10 min ([`sensors.cpp`](../firmware/src/sensors.cpp), `readEnv`); máx./mín. do dia vem dessas leituras | valores de 1 min; máx./mín. tiradas deles | **alta**: perde os extremos |
| Pressão ao nível do mar | [`derive.ts`](../web/src/lib/derive.ts), `seaLevelPressure`, usa a temperatura do momento | média das últimas 12 h, mais o QNH (OACI) à parte | média (dá um falso ciclo diário) |
| Chuva | total por intervalo | também a intensidade máxima (mm/h) e o dia fechando às 12 UTC | média |
| Relógio | NTP **uma vez só** por energização ([`net.cpp`](../firmware/src/net.cpp), `ensureTimeSynced`, flag `rtcTimeSynced`); depois o oscilador RC interno, que deriva. As leituras vão com "idade" calculada por `uptimeS()` | carimbo em UTC, no fim do período e no horário cheio (:00, :10…) | **alta** quando o envio atrasa |
| Controle de qualidade | só faixa física ([`quality.ts`](../worker/src/quality.ts), `checkItems`); a medida reprovada vira null | faixa, salto, valor travado, coerência entre medidas, com marcação (bom/suspeito/ruim) | média |
| Guarda sem internet | **12 leituras na RAM RTC** (`MAX_BATCH` em [`config.h`](../firmware/src/config.h), `rtcBuf` em [`state.h`](../firmware/src/state.h)), ~2 h; perdidas num reinício ou queda de tensão; o servidor descarta leituras com mais de 7 dias (`MAX_AGE_S`) | guardar e reenviar por dias | **alta** com internet ruim |
| Falha de Wi-Fi | cada tentativa gasta até `wifi_timeout_s` (10 s) × ~100 mA ≈ 1000 mA·s, 3,5 vezes um envio bom, e repete a cada envio devido ([`uplink.cpp`](../firmware/src/uplink.cpp), `sendIfDue`) | recuo progressivo | **alta** com internet ruim |
| AS5600 no modo contínuo | 1,5 mA o tempo todo (LPM3), ~80 % do consumo desse modo | — | **alta** |

**Partição livre.** A tabela de partições compilada (`.pio/build/esp32c3/partitions.bin`, padrão do core) tem:

| Nome | Tipo/subtipo | Início | Tamanho |
|---|---|---|---|
| nvs | data/nvs | 0x9000 | 20 KB |
| otadata | data/ota | 0xE000 | 8 KB |
| app0 | app/ota_0 | 0x10000 | 1280 KB |
| app1 | app/ota_1 | 0x150000 | 1280 KB |
| **spiffs** | data/spiffs (0x82) | **0x290000** | **1408 KB, sem uso** |
| coredump | data/coredump | 0x3F0000 | 64 KB |

A partição `spiffs` está vazia e serve para o diário de leituras sem nenhum hardware novo. A gravação só do aplicativo (`0x10000`) não a toca. A imagem completa (`0x0`) também não, porque só cobre o aplicativo, mas **apagar toda a flash a zera**: avise disso nos manuais.

---

## Decisões pendentes

O usuário responde aqui antes da execução das tarefas que dependem de cada decisão. Formato: troque "**Resposta:** —" pela escolha e pela data.

### D1. Perfil padrão das estações novas
Tornar o **"contínuo OMM"** (Fase 1) o padrão? O modo janela continua como opção econômica, rotulado "amostra, fora do padrão OMM".
- **Opção A (recomendada):** sim, o contínuo OMM vira o padrão (`continuous_wind` = 1 no `board-schema.json`), e as estações existentes não mudam.
- **Opção B:** manter o modo janela como padrão; o contínuo OMM fica como opção.
- Afeta: F1.1, F4.7 (textos de energia), manuais.
- **Resposta:** A (o contínuo OMM vira o padrão das estações novas; as existentes não mudam), 2026-12-20.

### D2. Onde guardar as leituras sem internet
- **Opção A (recomendada):** só a partição interna `spiffs` (sem hardware, ~250 dias a cada 10 min).
- **Opção B:** partição interna e também suporte a FRAM I²C (MB85RC256V) como diário opcional.
- **Opção C:** partição interna e também suporte a cartão microSD (com alimentação cortada por GPIO).
- Afeta: F3.1 (só A é obrigatória), F5.2.
- **Resposta:** A (só a partição interna), 2026-12-20.

### D3. Que tipo de internet ruim
- **Opção A:** o Wi-Fi chega **fraco no local da estação** (longe do roteador).
- **Opção B:** o Wi-Fi é bom, mas **a internet do roteador cai** ou é lenta (rádio, satélite, 4G fraco).
- **Opção C:** as duas coisas.
- Com A ou C, recomenda-se acrescentar o **gateway ESP-NOW** (F5.4) como projeto próprio, num plano à parte. Com B, a Fase 3 resolve; o gateway é opcional.
- Afeta: prioridade de F5.4; textos de F3 nos manuais.
- **Resposta:** —

### D4. Mudanças de hardware
- **Opção A (recomendada):** planejar o AS5600 num **pino de alimentação próprio** (campo novo `pin_vane_pwr`) e recomendar nos manuais LiFePO4 direto no 3V3, sem LED de energia e sem regulador.
- **Opção B:** ficar só no software, com o hardware de hoje. O AS5600 continua ligado o tempo todo no modo contínuo, e os ganhos de F4.1 não acontecem.
- Afeta: F4.1, F4.4, manuais de hardware.
- **Resposta:** A (pino próprio `pin_vane_pwr`), e as recomendações de hardware entram nos manuais, 2026-12-20. O usuário perguntou se era para usar um MOSFET de sucata: não precisa (o AS5600 puxa 6,5 mA; o GPIO fornece ~20 mA).

### D5. Opção "HTTP assinado sem TLS"
O corpo do envio já vai assinado com HMAC e nonce. Sem TLS, os dados meteorológicos trafegam legíveis, mas não podem ser forjados nem repetidos. Economiza ~0,5–1 s de Wi-Fi por envio.
- **Opção A:** incluir como opção por estação, desligada por padrão.
- **Opção B (conservadora):** manter só HTTPS.
- Antes de implementar a opção A, confirme se o endereço `*.workers.dev` aceita HTTP sem redirecionar para HTTPS. Se não aceitar, a opção só funciona com domínio próprio e "Always Use HTTPS" desligado.
- Afeta: F4.2c.
- **Resposta:** A (opção por estação, desligada por padrão), 2026-12-20. Conferido: o endereço `*.workers.dev` publicado responde `200` por HTTP, sem redirecionar para HTTPS.

### D6. Retomada da sessão TLS (aparece durante a execução)
Se, em F4.2a, o core Arduino 2.0.17 (`platform = espressif32@6.9.0`) não oferecer um caminho viável para reaproveitar a sessão TLS, decidir entre:
- **A:** pular a tarefa;
- **B:** subir para o core 3.x, o que já estava pendente por causa da flash em 88,7 %, num plano à parte.
- **Resposta:** —

---

## Fase 1: medições no padrão OMM (firmware)

Referências: OMM-Nº 8 (Guia de Instrumentos e Métodos de Observação, o "Guia CIMO"), OMM-Nº 100 (Guia de Práticas Climatológicas), OMM-Nº 306 (Manual de Códigos).

### F1.1 Perfil "Padrão OMM" [o padrão depende de D1]
- Perfil = modo contínuo (`continuous_wind` = 1), intervalo de 10 min, rajada de 3 s (`gust_window_s` = 3).
- No site, em Configurações da estação, um seletor de perfil: "Padrão OMM (contínuo)" ou "Econômico (amostra)". Ele só preenche os campos existentes, sem campo novo no esquema.
- Com o modo janela, o painel de dados mostra o aviso "vento por amostra de N s, fora do padrão OMM".
- Arquivos: [`web/src/components/StationSettings.tsx`](../web/src/components/StationSettings.tsx), [`web/src/lib/configFields.ts`](../web/src/lib/configFields.ts) e, só se D1 = A, [`shared/board-schema.json`](../shared/board-schema.json).

### F1.2 Vento ([`wind.cpp`](../firmware/src/wind.cpp), [`types.h`](../firmware/src/types.h))
1. **Média escalar** do período (já existe: `avgHz` pelo período entre pulsos).
2. **Direção média por vetores unitários, sem as amostras de calmaria.** Uma amostra de direção só entra se a velocidade instantânea (`instantHz` convertida em m/s) for ≥ `CALM_MS` (0,5 m/s). Hoje a soma é ponderada pela velocidade (`sx`, `sy`, `sw`). Trocar pela média de vetores unitários das amostras válidas (`su`, `sv` filtradas). Manter a regra "sem anemômetro: todas as amostras".
3. **σθ pelo método de Yamartino**, sobre as mesmas amostras válidas:
   `sa = média(sin θ)`, `ca = média(cos θ)`, `ε = sqrt(1 − (sa² + ca²))`, `σθ = asin(ε) · (1 + 0,1547 · ε³)`, em graus.
   Novo campo `dirSd` (graus) em `WindResult` e em `Sample`.
4. **Hora e direção da rajada:**
   - `gustAt`: segundos desde o início do período em que a janela da rajada máxima terminou. Em `pulseAt`, guardar `t` quando `gustHz` aumentar.
   - `gustDir`: média vetorial das amostras de direção dentro dessa janela de 3 s. Exige um pequeno anel (≥ 16 posições) de amostras de direção com carimbo de tempo, de onde se tira a média na hora em que a rajada máxima é atualizada.
   - Frequência da biruta: hoje 4 Hz em janelas ≤ 30 s e 1 Hz nas longas (`dirPeriod`). No modo contínuo, com a biruta de alimentação cortada (F4.1), fica em 1 Hz, o que basta para a média de 10 min pelo Guia CIMO; a direção da rajada sai então das ~3 amostras da janela. Sem corte de alimentação, usar 4 Hz também no modo contínuo.
5. **Amostras válidas:** `windN` (segundos com medida) e `dirN` (amostras de direção válidas), para a completude.
6. Extrair as contas puras (Yamartino, média de vetores, rajada por anel de pulsos) para [`logic.h`](../firmware/src/logic.h) ou um novo `windmath.h` sem Arduino, para os testes nativos.

### F1.3 Temperatura e umidade a cada 60 s ([`sensors.cpp`](../firmware/src/sensors.cpp), [`wind.cpp`](../firmware/src/wind.cpp))
- **Só no modo contínuo:** dentro do laço de `windMeasure`, um tique de 60 s lê o sensor de ambiente uma vez.
- Nova função `readEnvQuick()`, que não chama `bme.begin()` a cada leitura: inicializa uma vez por ciclo (ou depois de religar a alimentação I²C) e faz só `takeForcedMeasurement()`. No MS5611, uma conversão OSR 4096.
- **Valor de 1 min:** com a leitura a cada 60 s, cada leitura é o valor do minuto. Acumular no período: média, mínimo e máximo de T; média de UR; média de P.
- O ponto de orvalho é calculado par a par (T e UR do mesmo minuto) e o período guarda a média e o mínimo dele (para a geada). Opcional: pode ficar só no servidor, a partir de T e UR médios. Prefira par a par no firmware se couber no registro.
- **Modo janela:** como hoje (uma leitura). `tmin` e `tmax` vão vazios (NaN) e o servidor usa `temp`.
- Novos campos em `Sample`: `tmin`, `tmax` (°C) e `envN` (leituras válidas).
- Custo: BME280 forçado ×1 ≈ 8 ms a ~0,7 mA por minuto, menos de 5 µA de média.

### F1.4 Chuva ([`wind.cpp`](../firmware/src/wind.cpp), [`main.cpp`](../firmware/src/main.cpp))
- **Intensidade máxima em 1 min:** na RAM RTC, um contador por minuto (`rtcRainMin`, índice do minuto em UTC) e o máximo de basculadas num minuto dentro do período (`rtcRainMaxPerMin`). Atualizado em `rainEdge` (interrupção: usar só `esp_timer_get_time()` mais um deslocamento guardado para obter o minuto, sem `time()` dentro da ISR) e em `rainWoke` (deep sleep). Funciona nos dois modos.
- `rainRate` (mm/h) = `maxPerMin × mm_per_tip × 60`. Com `rain_both_edges`, cada virada já é uma basculada.
- As basculadas acumuladas passam a ir para o diário na flash junto com a leitura (F3.1), sem se perder num reinício depois de gravadas.

### F1.5 Relógio ([`net.cpp`](../firmware/src/net.cpp), [`cycle.cpp`](../firmware/src/cycle.cpp), [`power.cpp`](../firmware/src/power.cpp), [`worker/src/index.ts`](../worker/src/index.ts))
1. **Hora pelo servidor:** a resposta do envio ganha `"now": <epoch UTC em s>`. Depois de cada envio bem-sucedido por HTTPS validado, a placa ajusta o relógio (`settimeofday`) se a diferença passar de 1 s. O NTP continua no boot a frio, porque o certificado só valida com o relógio certo.
2. **Deriva do oscilador:** a cada acerto, `ppm = (erro acumulado) / (tempo desde o acerto anterior)`, guardado na RTC (e na NVS no máximo 1 vez por dia), limitado a ±50 000 ppm (±5 %). Aplicar a correção no tempo de sono (`sleepFor`) e ao avançar o relógio depois do deep sleep. Função pura em `logic.h`, com teste.
3. **Ciclos alinhados ao relógio:** com o relógio acertado, o próximo despertar mira o próximo múltiplo de `interval_min` em UTC (:00, :10, :20…). No modo contínuo, o período de medição termina exatamente nessa fronteira. Sem relógio acertado (primeiro boot sem internet), segue como hoje.
4. **Carimbo absoluto:** cada leitura passa a ter `ts` em UTC (fim do período). Antes do primeiro acerto, `ts` = 0 mais o `uptimeS()` e o número da energização. No primeiro acerto, converter as pendentes da mesma energização: `ts = agora − (uptime_agora − uptime_leitura)`. As de energizações anteriores sem acerto vão com `ts` = 0, e o servidor usa a ordem e a idade como hoje.

### F1.6 Testes nativos
Em `firmware/test/test_logic/test_main.cpp` (ou num arquivo novo na mesma pasta), com trens de pulsos e ângulos sintéticos:
- média e rajada de 3 s (vento constante, rajada isolada, aceleração dentro da janela);
- Yamartino: direção fixa dá σθ ≈ 0; direções espalhadas por igual dão σθ alto; a média atravessa o norte (350° e 10° → 0°);
- intensidade de chuva por minuto;
- correção de deriva e alinhamento ao relógio.

---

## Fase 2: qualidade, agregação e apresentação (API e site)

### F2.1 Controle de qualidade com marcação ([`quality.ts`](../worker/src/quality.ts), [`index.ts`](../worker/src/index.ts), migração `worker/migrations/0007_*.sql`)
- Nova coluna `qc TEXT` em `readings`: JSON curto com só as medidas marcadas, por exemplo `{"temp":"s","hum":"b"}`, onde `s` = suspeito e `b` = ruim. Ausente = bom.
- **Ruim (`b`):** fora da faixa física (o que já existe). O valor continua null; a marcação registra o motivo.
- **Suspeito (`s`):** o valor é guardado e marcado.
  - **Salto** em relação à leitura anterior da estação (`stations.latest` ou a última do lote), proporcional ao tempo entre as leituras. Limiares da OMM para estação automática, por minuto: T 3 °C, UR 10 %, P 0,5 hPa, vento 20 m/s. Para 10 min, usar um limite fixo um pouco maior: T 5 °C, UR 25 %, P 2 hPa.
  - **Travado:** T, UR ou P sem nenhuma mudança por 60 min (variação menor que 0,1 °C, 1 % ou 0,1 hPa), conferido no cron sobre a última hora. Vento médio 0 por 6 h com rajada também 0 marca suspeita no anemômetro.
  - **Coerência:** rajada < média, orvalho > T + 0,5, direção presente com vento < 0,5 m/s.
- Os resumos horários ignoram `b` (já null) e contam `s` à parte (`qc_s` por hora). O site mostra a medida suspeita com um traço ou ícone e uma dica.
- Testes em [`worker/test/quality.test.ts`](../worker/test/quality.test.ts).

### F2.2 Completude ([`hourly.ts`](../worker/src/hourly.ts))
- Hora válida = ≥ 75 % das leituras esperadas (`60 / interval_min`), por medida. Regra adotada pelo projeto, comum em redes de estações automáticas.
- Dia válido = 24 horas válidas, para a média. A máx./mín. e a chuva valem com aviso "dia incompleto".
- Guardar `n` esperado e `n` recebido por hora (`readings_hourly` já tem `n`; acrescentar o esperado ou calcular pela configuração) e expor na API para o site pintar as horas incompletas.

### F2.3 Resumo diário climatológico ([`hourly.ts`](../worker/src/hourly.ts), [`index.ts`](../worker/src/index.ts), [`web/src/components/Analyses.tsx`](../web/src/components/Analyses.tsx))
- **Tmáx/Tmín** do dia tiradas de `tmax`/`tmin` das leituras (valores de 1 min). Sem elas (modo janela), de `temp`.
- **Tméd** = média das 24 médias horárias (OMM). Opcional: a média compensada do INMET, `(T12 + 2·T00 + Tmáx + Tmín) / 5`, com T12 e T00 em UTC.
- **Chuva do dia 12 UTC → 12 UTC** (INMET/OMM) calculada também no servidor, como opção. Hoje existe só no site (`dayOffsetMinutes('met')` em [`daily.ts`](../web/src/lib/daily.ts)).
- **Rajada máxima** com hora e direção (de `gust_at` e `gust_dir`), **vento médio**, **UR média e mínima**, **pressão média ao nível do mar**, **intensidade máxima de chuva**.
- Tabela diária na página Análises, com a marcação de dia incompleto.

### F2.4 Pressão ([`derive.ts`](../web/src/lib/derive.ts))
- **QFE:** pressão na estação, a que o firmware envia.
- **Nível do mar (QFF/MSLP):** `seaLevelPressure(p, alt, tNow, t12hAtrás)` usa `Tm = (tNow + t12)/2 + 0,0065·alt/2` na fórmula hipsométrica. Sem a leitura de 12 h atrás (com tolerância de ±30 min), usa `tNow` e marca "aproximada". Avisar no site que acima de ~750 m a redução fica imprecisa (OMM).
- **QNH (OACI, atmosfera padrão, independe da temperatura):** `QNH = (QFE^0,190263 + 8,417286·10⁻⁵ · alt)^(1/0,190263)`, com hPa e metros.
- **Tendência de 3 h:** manter a palavra atual e acrescentar a característica (código 0–8 da tabela 0200 da OMM), pela forma da curva em 3 h (leituras em −3 h, −1,5 h e agora): subindo e depois caindo, estável, subindo sem parar etc.
- Testes em [`derive.test.ts`](../web/src/lib/derive.test.ts).

### F2.5 Índices ([`derive.ts`](../web/src/lib/derive.ts))
- **Sensação térmica pelo padrão NWS:**
  - Heat Index (Rothfusz, com os ajustes do NWS) quando T ≥ 27 °C e UR ≥ 40 %;
  - Wind Chill (JAG/TI 2001: `13,12 + 0,6215·T − 11,37·V^0,16 + 0,3965·T·V^0,16`, V em km/h) quando T ≤ 10 °C e V > 4,8 km/h;
  - nos outros casos, a própria temperatura.
  - Substitui o `feelsLike` (Steadman), que pode continuar como "temperatura aparente" se for útil.
- **Vento a 2 m (FAO-56):** `u2 = uz · 4,87 / ln(67,8·z − 5,42)`, com z = altura do anemômetro.
- **Vento a 10 m estimado** (perfil logarítmico): `u10 = uz · ln(10/z0) / ln(z/z0)`, com z0 pela exposição (padrão 0,03 m, campo aberto). Sempre rotulado "estimado".
- **ETo de Hargreaves (FAO-56)**, opcional: `ETo = 0,0023 · 0,408·Ra · (Tméd + 17,8) · √(Tmáx − Tmín)`, com Ra (radiação no topo da atmosfera) pela latitude e o dia do ano (FAO-56, eq. 21). Diário, na tabela de F2.3.
- Precisa da altura do anemômetro e do z0 (F2.7).

### F2.6 Resolução e unidades de exibição ([`web/src/lib/units.ts`](../web/src/lib/units.ts) e componentes)
- T 0,1 °C, UR 1 %, P 0,1 hPa, vento 0,1 m/s, direção 1° (com o rumo em 16 pontos), chuva 0,2 mm (ou a resolução do pluviômetro, `mm_per_tip`, se for maior).
- Unidade SI primeiro; km/h e nós como opção nas Preferências (conferir o que `units.ts` já faz).
- Na API e no CSV, não arredondar além da resolução do sensor (hoje `r2` = 2 casas, o que está bom).

### F2.7 Metadados da estação ([`index.ts`](../worker/src/index.ts), migração 0007, [`StationSettings.tsx`](../web/src/components/StationSettings.tsx))
- Novos campos da **estação**, fora do `board-schema.json`, porque não vão para a placa:
  - alturas (m) do anemômetro, do sensor de temperatura e da borda do pluviômetro;
  - z0 ou classe de rugosidade;
  - classe de exposição (classificação de sítio da OMM, 1 a 5) para temperatura, vento e chuva;
  - modelos dos sensores;
  - datas da última calibração.
- `alt` (altitude) já existe. Exibir os metadados numa ficha da estação.

### F2.8 Exportação ([`index.ts`](../worker/src/index.ts) `res=raw`, [`DataPanel.tsx`](../web/src/components/DataPanel.tsx))
- CSV com carimbo UTC em ISO 8601 (`2026-12-20T13:10:00Z`), unidades no cabeçalho (`temp_C`, `pres_hPa`…), colunas novas (`tmin`, `tmax`, `dir_sd`, `gust_dir`, `gust_at`, `rain_rate`) e a marcação `qc`.
- Opcional, num plano à parte: envio para o Met Office WOW ou o CWOP.

---

## Fase 3: internet ruim, com guarda e reenvio

### F3.1 Diário na flash (novo `firmware/src/datalog.cpp/.h`)
- Usa a partição `spiffs` existente como **memória bruta**, pela API `esp_partition_*`, sem formatar SPIFFS nem LittleFS:
  `esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, NULL)`.
- **Buffer circular por setores de 4 KB.** Cada setor tem um cabeçalho com marca mágica, `log_id` e o `seq` do primeiro registro.
- **Registro compacto de tamanho fixo** (≤ 40 bytes) com CRC-8 ou CRC-16:
  - `seq` (u32), `ts` (u32, UTC; ou uptime com a marca "sem relógio");
  - T, Tmín, Tmáx (i16, ×10); UR (u16, ×10); P (u16, ×10);
  - vento, rajada (u16, ×10); direção, direção da rajada (u16; 0xFFFF = vazio); σθ (u8); `gust_at` (u16);
  - basculadas (u16); intensidade (u16, ×10); bateria (u16, mV);
  - amostras válidas (u8); bits de estado (u8).
  - Valor vazio = sentinela (0x7FFF / 0xFFFF).
- **Capacidade:** 1408 KB ÷ 40 B ≈ 36 000 registros ≈ **250 dias a cada 10 min**. Quando enche, sobrescreve o mais antigo (apaga o setor mais velho).
- **Desgaste:** a RAM RTC junta as leituras e grava na flash a cada **32 leituras**, antes de OTA ou reinício pedido, e quando a bateria entra em economia. Assim, uma queda de energia perde no máximo as leituras ainda não gravadas. Um setor recebe ~3 rodadas de 32 registros; com ~350 setores e 100 mil ciclos por setor, o desgaste é desprezível.
- **No boot a frio:** varrer os cabeçalhos (≤ 352 leituras de 16 bytes) para achar a cabeça (maior `seq`) e a cauda. `log_id` aleatório (u32) criado quando a partição está vazia ou corrompida, e guardado no cabeçalho.
- O lote na RAM RTC (`rtcBuf`) continua para as leituras ainda não gravadas. `MAX_BATCH` pode subir de 12 para 32, se couber na RTC (8 KB; conferir o uso atual).
- **Testes nativos** do formato (empacotar e desempacotar, CRC, achar a cabeça com volta no anel) com a lógica separada de `esp_partition`, numa interface simulada.
- [depende de D2] Suporte opcional a FRAM ou microSD pela mesma interface.

### F3.2 Número de sequência e confirmação (firmware [`net.cpp`](../firmware/src/net.cpp) e [`uplink.cpp`](../firmware/src/uplink.cpp); API [`index.ts`](../worker/src/index.ts), [`quality.ts`](../worker/src/quality.ts))
- **Formato novo `fmt:3`**, negociado como o `fmt:2`: o servidor anuncia `fmt: 3` na resposta, a placa guarda na NVS e passa a usar. Colunas: `log` (log_id), `seq[]`, `ts[]` (UTC, 0 = sem relógio), `t[]` (idade, só para `ts` = 0), mais as medidas antigas e as novas (`tmin`, `tmax`, `dsd`, `gdir`, `gat`, `rr`, `n`).
- **O servidor:**
  - guarda `log_id` e `seq` por leitura (colunas novas em `readings`, com índice único `(station_id, log_id, seq)`) e ignora as repetidas;
  - responde `ack: <maior seq contínuo recebido deste log_id>`;
  - guarda por estação o `log_id` atual e o `ack`;
  - sem `seq` (`fmt:2`), continua com `placeReading` como hoje.
- **A placa** avança o ponteiro "enviado até" para o `ack`. O ponteiro fica na RTC e é regravado na NVS no máximo a cada 6 h ou 100 registros. Num boot a frio, a primeira resposta do servidor traz o `ack` e acerta o ponteiro: o que for reenviado em dobro é descartado pelo índice único.
- **`MAX_AGE_S`** ([`shared.ts`](../worker/src/shared.ts)) passa a valer só para leituras sem `ts` absoluto. Com `ts`, aceitar até a retenção (`RETENTION.readingsDays` = 400) e recusar `ts` no futuro (> agora + 10 min).
- Os resumos horários das horas antigas são recalculados pelo `rebuildTouched` existente.
- Testes: API (dedup por `seq`, `ack` com buracos, `fmt:2` intacto) e contrato.

### F3.3 Envio em partes
- Cada conexão envia **primeiro a leitura mais nova** (o site fica ao vivo) e depois **blocos de até 100** leituras do atraso, do mais antigo para o mais novo.
- O orçamento de blocos por conexão depende da bateria e do sinal:
  - bateria normal ou carregando, RSSI > −75 dBm: até 10 blocos;
  - economia ou sinal fraco: 1 bloco;
  - crítico: nenhum.
- Corpo de cada POST ≤ ~8 KB. Números escalados como inteiros nas colunas (F4.2b) reduzem o tamanho.

### F3.4 Recuo progressivo e falha rápida ([`uplink.cpp`](../firmware/src/uplink.cpp), [`net.cpp`](../firmware/src/net.cpp), [`blackbox.cpp`](../firmware/src/blackbox.cpp))
- **Recuo:** depois de `k` falhas seguidas (`rtcFails`), pular `2^(k−1)` envios devidos, até o equivalente a 60 min entre tentativas. A estação continua medindo e guardando no diário. Um envio bom zera o recuo. A rajada urgente (`urgent_gust_kmh`) fura o recuo no máximo 1 vez por hora. O portal depois de falhas (`portalDue`) continua como está.
- **Falha rápida:** em `wifiConnect`, abortar assim que o driver informar `WL_NO_SSID_AVAIL` ou `WL_CONNECT_FAILED`, sem esperar o `wifi_timeout_s` inteiro. Com canal e BSSID guardados, dar ~1,5 s para a associação antes de desistir ou tentar uma varredura.
- **Prazos separados:** conexão TCP (3 s), TLS (5 s), resposta HTTP (`wifi_timeout_s`). Uma nova tentativa só se a falha foi de rede, com espera aleatória curta.
- **Caixa-preta e eventos** distinguem: "sem roteador", "sem IP", "sem internet" (DNS ou TCP falhou), "servidor lento" (prazo da resposta) e "servidor recusou" (HTTP 4xx/5xx).
- O envio informa o estado do recuo (`bk`: envios pulados), para o servidor e o site ajustarem a regra de "atrasada".

### F3.5 Atualização pelo ar com retomada ([`ota.cpp`](../firmware/src/ota.cpp))
- Baixar com HTTP `Range` em blocos, guardando o deslocamento e o SHA-256 esperado na NVS, para continuar numa conexão seguinte.
- Só começa ou continua com RSSI > −75 dBm, os 3 últimos envios bons e a bateria normal ou carregando (somar à regra atual de bateria).
- Confirmar se o servidor do firmware atende `Range`. Arquivos estáticos do Worker (assets) normalmente atendem; se for uma rota própria, implementar.

### F3.6 Site ([`StationPanel.tsx`](../web/src/components/StationPanel.tsx), [`Trends.tsx`](../web/src/components/Trends.tsx), [`derive.ts`](../web/src/lib/derive.ts), [`alerts.ts`](../worker/src/alerts.ts))
- Completude por hora e dia nos gráficos e no calendário (F2.2).
- Aviso "dados atrasados chegando" quando um envio traz leituras antigas. O aviso pelo WebSocket já leva o dado novo; acrescentar a quantidade de atrasadas.
- Estado "online, com atraso" quando a estação fala, mas o diário ainda tem pendências, e "em recuo" quando `bk` > 0.
- O alerta de offline ([`alerts.ts`](../worker/src/alerts.ts)) e `lateAfterS` consideram o recuo informado.

### F3.7 Coleta local ([`bench.cpp`](../firmware/src/bench.cpp))
- A página do modo calibração ganha o botão **"Baixar CSV do diário"**: um endpoint `/diario.csv` que lê a flash e envia em partes (cabeçalho com unidades, UTC em ISO 8601).
- Serve quando a internet some por muito tempo: o usuário vai até a estação com o celular.
- Opcional: `/diario.csv?desde=<seq>`.

---

## Fase 4: consumo

Estimativas de folha de dados para bateria de 3000 mAh, sem sol, envio a cada 3 leituras, pelo modelo de [`energy.ts`](../web/src/lib/energy.ts). As medidas reais vêm de F4.6.

| Configuração | Hoje | Depois |
|---|---|---|
| Contínuo (OMM) com biruta | 1,91 mA, ~52 dias | **~0,45 mA, ~220 dias** |
| Janela com corte I²C | 0,22 mA | ~0,20 mA (não é OMM) |
| Contínuo com gateway ESP-NOW (F5.4) | — | ~0,30 mA |
| Contínuo com coprocessador (F5.6) | — | **~0,08 mA** |

A troca de regulador e LED (F4.4) ainda não entra nessas contas: ela baixa o piso.

### F4.1 AS5600 ligado só na hora da leitura [depende de D4]
- Campo novo `pin_vane_pwr` no [`board-schema.json`](../shared/board-schema.json): opcional, 255 = não usado, mesmas regras de `pin_i2c_pwr` (pino livre, sem repetir). Depois rodar `gen_schema.py` e `check_contract.py`, e acrescentar o campo em [`settings.cpp`](../firmware/src/settings.cpp), [`logic.h`](../firmware/src/logic.h) (`pinsValid`), [`shared.ts`](../worker/src/shared.ts), [`web/src/types.ts`](../web/src/types.ts) e no assistente da placa ([`web/src/board/`](../web/src/board/)).
- **No firmware:** a cada amostra de direção, ligar o pino, esperar a partida, ler o ângulo (`vaneVector`) e desligar. O ciclo fica em ~12 ms a cada 1 s (F1.2). Com o pino desligado, deixar SDA e SCL do AS5600 sem alimentar o chip por eles: o AS5600 continua no barramento I²C comum, então confirmar com o multímetro que não há corrente de fuga pelos pull-ups.
- **Tempo de partida:** o datasheet dá ~10 ms até o ângulo ficar válido (conferir em [`datasheets.md`](datasheets.md)); o AGC pode precisar de mais. Tornar o tempo uma constante em [`config.h`](../firmware/src/config.h) e **medir na bancada**. Se a primeira leitura depois de ligar vier instável, descartá-la.
- **Ganho estimado:** de 1,5 mA para ~0,05 mA no modo contínuo.
- Sem D4 = A: manter a biruta ligada (LPM3) e só registrar a limitação.

### F4.2 Menos tempo de Wi-Fi ([`net.cpp`](../firmware/src/net.cpp))
- **a) Retomada da sessão TLS:** guardar a sessão do mbedTLS (`mbedtls_ssl_get_session` / `mbedtls_ssl_set_session`) na RAM RTC e reaproveitá-la no envio seguinte. O `WiFiClientSecure` do core 2.0.17 não expõe isso diretamente; investigar se dá sem reescrever o cliente. Sem caminho viável: parar e registrar (D6). A Cloudflare aceita retomada (TLS 1.3 PSK / tickets): confirmar no log do handshake o tempo ganho.
- **b) Corpo menor:** números escalados como inteiros nas colunas do `fmt:3` (T×10, P×10, vento×10, bateria em mV), declarados num campo `scale`.
- **c) [depende de D5] HTTP assinado sem TLS**, por estação (campo novo no esquema, `http_plain`, padrão 0).
- **Sem NTP por envio:** a hora já vem da resposta (F1.5).

### F4.3 Recuo progressivo
Implementado em F3.4. Registrar no manual de energia que, com internet ruim, é a maior economia.

### F4.4 Piso do hardware (só manuais: [`hardware.md`](hardware.md), [`energia.md`](energia.md)) [as recomendações de troca dependem de D4]
- A SuperMini tem LED de energia (~1 mA) e regulador ME6211 (~40 µA em repouso). Recomendar tirar o LED e trocar o regulador por um de baixa corrente em repouso e pico ≥ 500 mA (RT9080, HT7833), ou usar um conversor buck de corrente quiescente baixíssima (TPS62840 e parecidos).
- **LiFePO4 direto no 3V3, sem regulador:** a faixa de 3,0–3,6 V serve ao ESP32-C3 (3,0–3,6 V), ao BME280, ao MS5611, ao AS5600 (modo 3,3 V) e ao DRV5032. A célula aguenta melhor calor, frio e ciclos e é mais segura ao ar livre. Cuidados:
  - carregador próprio de LiFePO4 com corte em 3,6 V;
  - nunca carregar abaixo de 0 °C;
  - `critical_v` em torno de 3,0 V;
  - capacitor de 470 µF a 1000 µF perto do ESP32 para os picos do Wi-Fi.
- Medir o piso de deep sleep depois de cada mudança (alvo ≤ 20 µA).

### F4.5 Dimensionamento solar ([`energia.md`](energia.md))
Tabela de painel e bateria por consumo médio (0,1 / 0,5 / 2 mA) e dias de autonomia sem sol (5 / 10 / 15), com a insolação do inverno e o rendimento do carregador (~70 %). Mostrar que, com o consumo do perfil OMM otimizado, um painel de 1 W sobra, e que o limite real passa a ser frio e sombra.

### F4.6 Contabilidade de energia pelo firmware
- Contadores na RAM RTC, zerados a cada envio:
  - ms acordada com a CPU ativa;
  - ms de Wi-Fi ligado;
  - ms em light sleep;
  - quantas vezes acordou por pulso e por chuva;
  - quantos envios e falhas.
- Vão no envio (`fmt:3`, campo `en`). O servidor guarda por envio (tabela de métricas existente, migração 0006, ou uma nova). O site calcula os **mAh/dia reais** com as correntes de [`energy.ts`](../web/src/lib/energy.ts) e mostra a estimativa ao lado da medida.
- Atualizar [`energy.ts`](../web/src/lib/energy.ts) com o corte da biruta (F4.1) e o recuo.

### F4.7 Manual de energia
Reescrever [`energia.md`](energia.md) com os perfis novos, a tabela acima, o corte da biruta, o recuo, os circuitos de F5 e o roteiro de medida (PPK2 ou INA219 em série com a bateria).

---

## Fase 5: circuitos opcionais (manuais; suporte no firmware só onde indicado)

Documentar num manual novo, `docs/circuitos-opcionais.md`, linkado em [`docs/README.md`](README.md) e em [`hardware.md`](hardware.md). Cada item com: para que serve, consumo, ligação (pinos livres: só GPIO0–5 acordam do deep sleep; 8 e 9 são de boot), custo aproximado e se o firmware já atende.

### F5.1 Relógio externo
- **RV-3028-C7** (45 nA, ±1 ppm), com o INT acordando a placa no horário exato. Alternativa comum: **DS3231** (±2 ppm, consome mais).
- Suporte no firmware: opcional, só se o usuário pedir depois. A Fase 1 já corrige a deriva por software.

### F5.2 Mais memória [depende de D2]
- **FRAM MB85RC256V** (32 KB, gravações ilimitadas, I²C).
- **Cartão microSD** com alimentação cortada por GPIO: tem a maior capacidade, mas gasta 50–100 mA na gravação.

### F5.3 Medida de energia
- **MAX17048:** % real de uma célula Li-ion (3 µA em hibernação).
- **INA219 ou INA226:** corrente do painel e da carga.

### F5.4 Gateway ESP-NOW [prioridade depende de D3]
- Um ESP32 ligado na tomada, perto do roteador, recebe pelo ESP-NOW (com o modo de longo alcance 802.11 LR) e repassa ao servidor. A estação gasta ~3 mA·s por envio em vez de ~290 mA·s.
- O gateway guarda e reenvia sem limite de bateria e pode servir um painel local na rede da casa quando a internet cai.
- Com o Wi-Fi fraco no local da estação, é a melhor solução. Implementação = plano à parte (firmware do gateway, emparelhamento, segurança).

### F5.5 Outros enlaces
- **LoRa (SX1262):** ~0,2 µA dormindo, ~120 mA por ~100 ms por envio; ponto a ponto com um gateway próprio ou por LoRaWAN.
- **Celular NB-IoT/LTE-M (SIM7080G):** ~3 µA em PSM; onde não há Wi-Fi.

### F5.6 Coprocessador de baixo consumo
- Um **ATtiny1616** (ou parecido) conta os pulsos do vento e da chuva, liga a biruta e lê a saída analógica do AS5600. Calcula média, rajada de 3 s e direção sozinho, a ~10 µA, e entrega pelo I²C.
- O ESP32-C3 não tem contador de pulsos que funcione dormindo (não tem PCNT nem núcleo de baixo consumo). Com o coprocessador, ele fica em deep sleep e acorda só para ler e enviar, com medida contínua no padrão OMM.
- Alternativa: trocar a placa por um **ESP32-C6** (núcleo LP), o que exige ESP-IDF e revisão do projeto.

### F5.7 Proteção
TVS e filtro RC (por exemplo 1 kΩ + 10 nF) nas linhas dos sensores com cabo longo, ponto único de terra e cuidado com descargas atmosféricas na cerca.

### F5.8 Sensores melhores
- **SHT45** no lugar do BME280 para umidade (±1 % UR, com aquecedor contra condensação). Exigiria um tipo novo em `env_sensor`, num plano à parte.
- Sensor de radiação solar para a ETo de Penman-Monteith.

### F5.9 Limite do anemômetro
O DRV5032FA amostra a 20 Hz, o que limita o anemômetro a ~14 m/s (veja [`montagem-3d-sensores-e-fiacao.md`](montagem-3d-sensores-e-fiacao.md)). Registrar como limitação de faixa (a OMM pede medir até 50–75 m/s). Alternativa sem consumo: chave reed. **O usuário decidiu manter o DRV5032 em todos os sensores**: não mudar a peça nem o firmware por isso, só documentar.

---

## Fase 6: validação e manuais

- **Automática:** todas as verificações da tabela do início, mais testes novos em cada fase.
- **Bancada** (com [`firmware/tools/hwtest/`](../firmware/tools/hwtest/)): diário na flash com reinício no meio, envio com a internet cortada e retomada, recuo, coleta do CSV local, corte da biruta, deriva do relógio em 24 h.
- **Consumo:** roteiro com PPK2 ou INA219 em série. Medir deep sleep, light sleep com o rotor parado e girando, um envio completo e uma falha de Wi-Fi. Atualizar [`energy.ts`](../web/src/lib/energy.ts) com os números.
- **Campo:** comparar uma semana de dados com a estação automática do INMET mais próxima (temperatura, umidade, pressão ao nível do mar, chuva diária e vento, este último lembrando da diferença de altura).
- **Manuais a atualizar:**
  - [`energia.md`](energia.md), [`calibracao.md`](calibracao.md), [`hardware.md`](hardware.md), [`firmware.md`](firmware.md), [`api.md`](api.md);
  - [`solucao-de-problemas.md`](solucao-de-problemas.md): internet ruim, recuo, CSV local;
  - um manual novo, `docs/padroes-de-medicao.md`: o que cada medida significa, período, método, resolução e convenções de dia;
  - `docs/circuitos-opcionais.md` (F5);
  - links em [`docs/README.md`](README.md); o `CHANGELOG.md` e o `README.en.md`, se mudarem recursos visíveis.
- O que não puder ser testado vai para [`pendencias-de-teste.md`](pendencias-de-teste.md).

---

## Ordem de execução

| Sessão | Fase | Por quê |
|---|---|---|
| 1 | **F3.1, F3.2** (diário e sequência, `fmt:3` com os campos novos já previstos) | muda o formato do envio; as medidas novas entram nele |
| 2 | **F1.2 a F1.6** (medições e relógio) | precisa do registro novo |
| 3 | **F3.3 a F3.7** (envio em partes, recuo, OTA, site, CSV local) | |
| 4 | **F4.1 a F4.3, F4.6** (consumo no firmware) | F4.1 só com D4 respondida |
| 5 | **F1.1, F2.1 a F2.8** (perfil, API e site) | precisa dos dados novos chegando |
| 6 | **F4.4, F4.5, F4.7, F5, F6** (manuais e validação) | |

Cada sessão termina com as verificações, a tabela de andamento atualizada e um resumo para o usuário. A versão do firmware sobe (`FW_VERSION` em [`config.h`](../firmware/src/config.h), por exemplo 0.8.0) na primeira sessão que mudar o envio. Depois rode `make_factory.py`.

---

## Andamento

| Tarefa | Estado | Observação |
|---|---|---|
| F1.1 Perfil OMM | feito (sessão 5) | D1 = A: `continuous_wind` padrão 1; seletor "Padrão OMM / Econômico" em Configurações; aviso "fora do padrão OMM" no cartão técnico |
| F1.2 Vento | feito (sessão 2) | `windmath.h`; falta testar com anemômetro e biruta |
| F1.3 Temperatura 60 s | feito (sessão 2) | só modo contínuo; ponto de orvalho fica no servidor; falta testar na placa com sensor |
| F1.4 Chuva | feito (sessão 2) | máximo de basculadas por minuto (minuto do uptime); falta testar com água |
| F1.5 Relógio | feito (sessão 2) | `now` na resposta, deriva, alinhamento; falta medir a deriva em 24 h |
| F1.6 Testes nativos | feito (sessão 2) | `test_windmath`, 20 casos |
| F2.1 Controle de qualidade | feito (sessão 5) | `qc` na leitura, saltos e incoerências no ingest, sensor travado e `qc_s` por hora; aviso no cartão técnico |
| F2.2 Completude | feito (sessão 5) | `expected`/`hours_ok`/`complete` (hora válida = 75 %); falta o gráfico por hora |
| F2.3 Resumo diário | feito (sessão 5) | `daySummaryFromHours` e tabela em Análises; falta Tméd pela convenção de 24 leituras fixas (usa as médias horárias) |
| F2.4 Pressão | feito (sessão 5) | `mslp` com T de 12 h, `qnh`, `tendencyCode` em `omm.ts`; Hero usa `mslp`; o código a ainda não aparece na tela |
| F2.5 Índices | feito (sessão 5) | calor, vento frio, u10, u2, ETo em `omm.ts` (funções e testes); só calor/frio entram na sensação do Hero; u2 e ETo ainda sem tela |
| F2.6 Resolução | feito (sessão 5) | degraus em `RES` (omm.ts) usados só como funções; o firmware já grava com a precisão do sensor |
| F2.7 Metadados | feito (sessão 5) | `worker/src/meta.ts`, coluna `stations.meta`, formulário "Ficha do local" em Configurações |
| F2.8 Exportação | feito (sessão 5) | `lib/csv.ts`: ISO 8601 UTC, unidades no cabeçalho, colunas OMM e `qc` |
| F3.1 Diário na flash | feito (sessão 1) | só a partição interna (D2 sem resposta: FRAM/SD ficam para depois); falta testar na placa |
| F3.2 Sequência e confirmação | feito (sessão 1) | `fmt:3`, `ack`, migração 0007; falta testar na placa |
| F3.3 Envio em partes | feito (sessão 3) | orçamento por bateria e sinal; mais nova primeiro; falta testar na placa |
| F3.4 Recuo e falha rápida | feito em parte (sessão 3) | recuo, falha rápida e `bk` feitos; faltam prazos separados TCP/TLS/HTTP e a taxonomia de falhas na caixa-preta |
| F3.5 OTA com retomada | feito em parte (sessão 3) | `Range` e retomada na mesma acordada; retomar em outra acordada não foi feito |
| F3.6 Site | feito em parte (sessão 3) | "em recuo", "dados atrasados chegando", alerta de offline; completude por hora/dia fica com a sessão 5 (F2.2) |
| F3.7 Coleta local | feito (sessão 3) | `/diario.csv` no modo calibração; falta testar na placa |
| F4.1 Corte da biruta | feito (sessão 4) | D4 = A; `pin_vane_pwr`; falta medir partida, fuga e consumo na bancada |
| F4.2 Menos Wi-Fi | feito em parte | (a) sem caminho viável no core 2.0.17 (D6, sem resposta); (b) não feita; (c) feita: `http_plain`, `apiBase()` em `net.cpp`, volta ao HTTPS se houver redirecionamento; falta medir o ganho na bancada |
| F4.3 Recuo (manual) | feito (sessão 4 e 6) | seção "Internet ruim gasta menos" em `energia.md` |
| F4.4 Piso do hardware | feito (sessão 6) | LED, regulador, divisor, LiFePO4 direto no 3V3 em `energia.md`; recomendações autorizadas pelo usuário |
| F4.5 Dimensionamento solar | feito (sessão 6) | tabelas de bateria e de painel por consumo, em `energia.md` |
| F4.6 Contabilidade de energia | feito (sessão 4) | `account.cpp`, campo `en`, `energy_log`, painel no diagnóstico; falta calibrar as correntes com medida |
| F4.7 Manual de energia | feito (sessão 6) | `energia.md` reescrito: perfis, tabela de autonomia (contas do modelo `energy.ts`), cortes, solar e roteiro de medida |
| F5 Circuitos opcionais | feito (sessão 6) | `docs/circuitos-opcionais.md`; D2 = só flash interna e D3 sem resposta: ESP-NOW fica como ideia, sem plano |
| F6 Validação e manuais | feito em parte (sessão 6) | manuais e links prontos; faltam bancada, medição de consumo e comparação de campo com o INMET (ficam com o usuário, em `pendencias-de-teste.md`) |

## Resultado

(Preencher ao fim de cada sessão: o que foi feito, verificações rodadas e resultado, o que ficou para a bancada, correções feitas neste plano.)

### Sessão 1: F3.1 e F3.2 (2026-12-20, firmware 0.8.0)

**Feito.**
- Diário na partição `spiffs`: [`datalog_core.h`](../firmware/src/datalog_core.h) (anel de setores de 4 KB, 102 registros de 40 bytes com CRC-16, cabeçalho com marca, `log_id` e primeiro `seq`; sem Arduino, testado com uma flash simulada) e [`datalog.cpp`](../firmware/src/datalog.cpp) (`esp_partition_*`, lote da RTC, ponto de envio). O lote da RTC subiu de 12 para 32 leituras e é gravado na flash a cada 32, antes dos reinícios (OTA, mudança de modo, comando de reinício, USB) e a cada leitura com a bateria em economia.
- `Sample` ganhou `seq`, `ts`, `pid` e os campos do padrão OMM (vazios até a sessão 2). `cycle.cpp` usa `logAdd`; `uplink.cpp` envia as mais antigas sem confirmação (blocos de 48) e esvazia o atraso em até 4 blocos a mais por conexão, se a bateria estiver normal ou carregando.
- `fmt:3` em [`net.cpp`](../firmware/src/net.cpp), com descida automática para o 2 e o de objetos se o servidor responder `422` (e trava em RTC para não oscilar). Servidor: [`diary.ts`](../worker/src/diary.ts), mudanças em `index.ts`, `quality.ts` e `shared.ts`, migração `0007`, `schema.sql`. Deduplicação por `(station_id, log_id, seq)`, `ack` contínuo, `MAX_AGE_S` só para leituras sem `ts`, até 100 leituras por envio.
- Documentação: `api.md`, `firmware.md` (seção "Diário de leituras"), `pendencias-de-teste.md`, `CHANGELOG.md`. `FW_VERSION` = 0.8.0 e `make_factory.py` rodado.

**Verificações.** `pio test -e native` 24/24 (12 novos do diário); `pio run` ok (RAM 19,2 %, flash 90,5 %, era 88,7 %); `npm run check` e `npm test` na API (47 testes, 19 novos); `npm run smoke` com Worker local e banco novo: 186 checagens ok e 1 falha (o evento `tls`, que **já falhava antes** desta sessão: confirmei no código do HEAD; o teste lê só os 5 eventos mais novos); `gen_schema.py --check` e `check_contract.py` ok; `check_links.py` ok.

**Correções ao plano.**
- `n` (amostras válidas) não cabe em 1 byte se for contado em segundos (600 por período). Passou a ser a **completude do período em %** (0 a 100; 255 = não informado) no firmware, na API e no banco. A sessão 2 deve preenchê-lo assim (`windN`/`dirN` viram percentuais).
- A gravação de cada leitura na flash não desgasta nada (só o apagamento de setor, uma vez por volta do anel). Por isso o diário pode ser gravado a cada leitura quando a bateria está em economia, sem se preocupar com o limite de ciclos.
- `lo` no envio é o `seq` mais antigo que **a placa ainda guarda** (não o primeiro do bloco), senão enviar primeiro a leitura mais nova (F3.3) faria o servidor pular o atraso.
- O ponteiro "enviado até" segue o `ack` do servidor nos dois sentidos (a placa acata o que o servidor diz); nos formatos antigos, avança pelo que foi no corpo quando recebe `200`.
- A RTC do ESP32-C3 só sobrevive ao deep sleep (um `ESP.restart()` a zera): por isso todos os reinícios chamam `logFlush()` antes, e o boot a frio sempre retoma do diário na flash.

**Para a sessão 3 (F3.3 a F3.7).**
- O envio já é em blocos, do mais antigo para o mais novo: falta o "primeiro a mais nova", o orçamento por sinal (RSSI) e o recuo. O servidor já lida com `ack` de leitura mais nova isolada.
- O mesmo `postBatch` serve ao CSV local: `logPeek`/`ring.read` já leem o diário; falta um `read` por faixa de `seq` fora do ponteiro de envio, para `/diario.csv`.
- A quantidade de blocos extras (`MAX_EXTRA_BLOCKS`) e o tamanho do bloco (`SEND_BLOCK`) estão em `config.h`.

**Para a bancada.** Ver a seção "Diário na flash e formato 3" em [`pendencias-de-teste.md`](pendencias-de-teste.md).

**D2:** sem resposta; só a partição interna foi feita, como a opção A recomenda.

### Sessão 2: F1.2 a F1.6 (2026-12-20, firmware 0.8.0)

**Decisões do usuário nesta sessão.** D2 = opção A (só a partição interna). Só há **uma estação**, então não se mantém compatibilidade com firmware antigo: o firmware 0.8 só envia no formato 3 (saíram os formatos 2 e de objetos, a descida automática por `422` e o `fmt` do comando USB `body`). O servidor continua aceitando os formatos antigos (o smoke ainda os usa), sem custo para a placa.

**Feito.**
- [`windmath.h`](../firmware/src/windmath.h): contas puras (média de vetores, σθ de Yamartino, rajada por anel de pulsos com hora, anel de direção para a direção da rajada, chuva por minuto, acumulador do ambiente, completude). [`wind.cpp`](../firmware/src/wind.cpp) as usa: direção por vetores unitários sem amostras de calmaria, `dirSd`, `gustAt`, `gustDir`, leitura do ambiente a cada minuto no modo contínuo e `takeRainRate()`.
- [`sensors.cpp`](../firmware/src/sensors.cpp): `readEnvQuick()` (inicia o sensor uma vez por período e depois só dispara a medição) e `envQuickReset()`. [`cycle.cpp`](../firmware/src/cycle.cpp): média, `tmin`/`tmax`, `rr`, `n` (completude em %) e o alinhamento à fronteira do intervalo.
- [`clock.cpp`](../firmware/src/clock.cpp): hora do servidor (`now` na resposta, +metade do tempo do pedido), deriva do oscilador em ppm (mínimo de 1 h entre acertos, mistura 50/50, ±5 %), correção do tempo de sono em `sleepFor`, NVS no máximo uma vez por dia. Funções puras em [`logic.h`](../firmware/src/logic.h).
- Servidor: a resposta do envio ganhou `now`; o smoke confere.
- Documentação: `api.md`, `firmware.md`, `CHANGELOG.md`, `pendencias-de-teste.md`.

**Verificações.** `pio test -e native` 44/44 (12 do diário, 12 de lógica, 20 novos de `test_windmath`); `pio run` ok (RAM 19,3 %, flash 90,9 %); `make_factory.py` ok; `npm run check` e `npm test` na API (47); `npm run smoke` com Worker local e banco novo: só falha o evento `tls` (já falhava antes); `check_links.py` e `git diff --check` ok. **Na placa de bancada** (ESP32-C3 na COM8, sem sensores): gravado o aplicativo (`pio run -t upload`, preserva Wi-Fi e chave), `tools/hwtest/checks.py` 8/8, o log mostra medição, envio `POST 200` e o diário andando.

**Correções ao plano.**
- F1.5.1: a hora do servidor **não** depende de o HTTPS estar validado: a resposta já vem assinada (HMAC com nonce), então `now` é autêntico mesmo com `tlsFallback`. Isso também conserta o relógio quando o NTP falha.
- F1.4: o minuto da chuva é o do **uptime da RTC**, não o UTC (não precisa de `time()` dentro da interrupção, e o máximo por minuto não depende do alinhamento).
- F1.3: ponto de orvalho fica no servidor (T e UR médios); `envN` não virou campo, só entra na completude `n`. As leituras de 1 min caem no **meio** de cada minuto (30 s, 90 s...), 10 por período de 10 min.
- F1.5.3: com um intervalo curto (por exemplo 1 min de bancada), o período medido sai menor que o intervalo, porque o envio ocorre entre períodos; com 10 min a diferença é de ~1 %. O mínimo do primeiro período é `min(60 s, intervalo/2)`.
- Drift: o servidor só dá a hora em segundos inteiros, por isso a estimativa exige pelo menos 1 h entre dois acertos (precisão de ~300 ppm em 1 h, ~12 ppm em 24 h).

**Para a sessão 3 (F3.3 a F3.7).** Nada novo além do que a sessão 1 deixou. O relógio já fica certo depois de cada envio, então a ordem "mais nova primeiro" do F3.3 pode usar `ts` com segurança.

**Para a bancada.** Ver "Medidas do padrão OMM e relógio" em [`pendencias-de-teste.md`](pendencias-de-teste.md).

### Sessão 3: F3.3 a F3.7 (2026-12-20, firmware 0.8.0)

**Feito.**
- F3.3: `blockBudget` ([`logic.h`](../firmware/src/logic.h)): 10 blocos com bateria normal ou carregando e RSSI > −75 dBm; 1 na economia, no crítico ou com sinal fraco. Com atraso > 48 e orçamento ≥ 2, o primeiro envio leva só a leitura mais nova (`logPeekNewest`); depois, blocos do mais antigo para o mais novo. O ponteiro "enviado até" só anda pelo `ack` do servidor.
- F3.4: `backoffSkips` (recuo 1, 2, 4... envios devidos, até 60 min), estado na RTC (`rtcBackoff`, `rtcBkSkipped`, `rtcUrgentAt`); boot a frio, USB e urgente (1 vez por hora) furam o recuo. `waitConnected` desiste na hora com `WL_NO_SSID_AVAIL` ou `WL_CONNECT_FAILED`, e roteador ausente pula a segunda varredura e a potência baixa. O envio leva `bk`.
- F3.5: servidor atende `Range` (`206`/`416`); firmware retoma o download na mesma acordada (até 6 tentativas) e só atualiza com RSSI > −75 dBm, bateria normal ou carregando e 3 envios bons seguidos (`rtcSendStreak`).
- F3.6: `stations.sync` (`{at, late, bk}`, na migração 0007), `sync` na API pública e no aviso ao vivo, "em recuo" e "dados atrasados chegando" no diagnóstico do site, `lateAfterS` e `evaluateOffline` esperam 90 min com `bk` > 0.
- F3.7: `/diario.csv[?desde=]` no modo calibração, com botão na página; UTC em ISO 8601.

**Verificações.** `pio test -e native` 46/46; `pio run` ok (RAM 19,3 %, flash 91,4 %); `make_factory.py` ok; `npm run check` e `npm test` na API (47); `npm run smoke` com banco novo: só falha o evento `tls` de antes (e os novos de `Range` e `bk` passam); `npm run build` e `npm test` no site (22); `check_links.py` ok. Na placa (COM8): gravada, `checks.py` 8/8, envios normais.

**O que ficou de fora do plano.**
- F3.4: prazos separados de TCP (3 s), TLS (5 s) e resposta; classificação das falhas na caixa-preta (sem roteador, sem IP, sem internet, servidor lento, servidor recusou). Hoje só se separa "sem roteador" (a espera termina na hora). Corpo do POST ≤ 8 KB: 48 leituras ficam bem abaixo disso, então não precisou do F4.2b.
- F3.5: retomada **entre acordadas**. O `Update` do core Arduino perde a gravação ao dormir; fazê-la exigiria gravar direto na partição OTA com `esp_partition_write` e conferir o SHA-256 relendo-a, com a flash a 91,4 %. Fica como decisão: ou aceita-se a retomada só na mesma acordada, ou faz-se isso depois.
- F3.6: completude por hora e dia nos gráficos e no calendário pertence à F2.2 (sessão 5).

**Correções ao plano.**
- F3.3: com orçamento de 1 (economia ou sinal fraco) o primeiro envio **não** é a leitura mais nova, e sim o bloco mais antigo; senão o atraso nunca esvaziaria com bateria fraca por dias.
- F3.2/F3.3: o ponteiro só anda pelo `ack` (removi o recurso "avança pelo que foi no corpo", que ficaria errado com a leitura mais nova isolada).
- A ligação com servidor sem a migração 0007: a placa nunca recebe `ack` e reenvia sempre as mesmas leituras. Publicar o servidor antes (ver pendências).

**Para a sessão 4 (F4.1 a F4.3, F4.6).** F4.1 (corte da biruta) depende de D4, sem resposta: pular e avisar. F4.3 (recuo manual) já está parcialmente coberto pelo recuo desta sessão: conferir o que sobra.

### Sessão 4: F4.1, F4.2, F4.3, F4.6 (2026-12-20, firmware 0.8.0)

**Decisões do usuário.** D4 = A (pino próprio para o AS5600) e recomendações de hardware nos manuais (F4.4, sessão 6). Não precisa de MOSFET: o AS5600 puxa 6,5 mA e um GPIO entrega ~20 mA.

**Feito.**
- F4.1: campo `pin_vane_pwr` em `board-schema.json` (opcional, 255 = não usado), `gen_schema.py`, `settings.cpp` (chave NVS `pvpwr`), `logic.h` (`pinsValid` com 7 pinos), API (`config.ts`, `index.ts`, `shared.ts`), site (`pins.ts`, `types.ts`, painel de configuração e assistente). `sensors.cpp`: `vanePower`, `vaneSample` (liga, espera `VANE_START_MS` = 10 ms, lê, repete uma vez depois de 5 ms se falhar, desliga) e `vanePowerHold` antes do deep sleep. `wind.cpp` usa `vaneSample`. O modelo de energia (`energy.ts`) conta ~0,07 mA em vez de 1,5 mA.
- F4.6: [`account.cpp`](../firmware/src/account.cpp) (RTC): acordada, Wi-Fi, light sleep, despertos por pulso e por chuva, envios e falhas; campo `en` no envio; tabela `energy_log` (migração 0007, 60 dias) e `GET /api/stations/:id/energy`; `measuredEnergy()` em `energy.ts` e o painel "consumo pelos tempos que a placa contou" no diagnóstico.
- F4.3: nada a implementar (feito em F3.4); frase no `energia.md`.

**Verificações.** `gen_schema.py` e `check_contract.py` (36 campos) ok; `pio test -e native` 47/47; `pio run` ok (RAM 19,9 %, flash 91,6 %); `make_factory.py` ok; API `npm run check`, `npm test` 55/55; smoke com banco novo: só falha o evento `tls` de antes; site `npm run build` e `npm test` 25/25; `check_links.py` e `git diff --check` ok. Placa (COM8): gravada, `checks.py` 8/8.

**F4.2: o que ficou de fora.**
- (a) **Retomada da sessão TLS: sem caminho viável no core 2.0.17.** O `WiFiClientSecure` guarda o contexto TLS num membro `protected` (`sslclient`), mas a biblioteca monta o contexto e faz o aperto de mão **dentro de uma só função** (`start_ssl_client`), sem ponto para chamar `mbedtls_ssl_set_session` no meio; e a sessão do mbedTLS 2.x tem ponteiros que não atravessam o deep sleep sem serialização. Fazer isso exige copiar e alterar a biblioteca, ou o core 3.x. É a decisão **D6** (A: pular; B: subir para o core 3.x num plano à parte). Sem resposta: nada feito.
- (b) Colunas inteiras com `scale`: não feita. O corpo típico (1 a 3 leituras) tem 300 a 600 bytes, e o de 48 leituras fica bem abaixo de 8 KB: o ganho é pequeno.
- (c) HTTP assinado sem TLS: aguarda **D5**.

**Correções ao plano.**
- F4.1: com o pino ligado, o AS5600 volta ao modo normal (6,5 mA) a cada partida, então o firmware **não escreve o modo LPM3** nesse caso: só liga, lê e desliga. O custo médio é 6,5 mA × 10 ms por leitura (~0,07 mA a 1 leitura por segundo).
- O `delay` de 10 ms por leitura bloqueia a leitura do pino do anemômetro (lido por varredura): a conferir na bancada com o rotor girando a ~10 m/s (pendências).
- F4.6: o Wi-Fi é um subconjunto do tempo acordado, e a corrente "CPU" (`cpu_mA` = 25) é nova em `energy.ts`.

### Sessão 5: F1.1, F2.1 a F2.8 (2026-12-20)

**Decisão do usuário.** D1 = A: o modo contínuo OMM é o padrão das estações novas (as existentes não mudam).

**Feito.**
- F1.1: `continuous_wind` com padrão 1 em `board-schema.json`; seletor de perfil em Configurações (Padrão OMM preenche intervalo 10 min e rajada 3 s; Econômico = vento por amostra) e aviso "vento por amostra de N s, fora do padrão OMM" no cartão técnico. `reset.sql` ganhou as tabelas que faltavam (`readings_hourly`, `energy_log`, `metrics`, `visitors`).
- F2.1/F2.2: `qcFlags` e `isStuck` em [`quality.ts`](../worker/src/quality.ts); coluna `readings.qc`; no resumo por hora, `expected`, `qc_s`, `gust_dir`, `gust_ts`, `rr_max`, `hum_min` (as mínima e máxima da hora usam `tmin`/`tmax` de 1 min). Hora válida = 75 % das leituras esperadas.
- F2.3: `daySummaryFromHours` (dia por fuso, 12 UTC com `tz=720`) devolve também os campos antigos; tabela "Resumo diário" em Análises com "incompleto" quando faltam horas válidas.
- F2.4/F2.5/F2.6: [`omm.ts`](../web/src/lib/omm.ts) com `mslp` (T de 12 h), `qnh`, `tendencyCode`, índice de calor, vento frio, `windAt10m`, `windAt2m`, ETo de Hargreaves e degraus de resolução; 22 testes.
- F2.7: [`meta.ts`](../worker/src/meta.ts), coluna `stations.meta`, `PUT /api/stations/:id` com `site`, formulário "Ficha do local".
- F2.8: [`csv.ts`](../web/src/lib/csv.ts) (ISO 8601 UTC, unidades no nome da coluna, colunas OMM, `qc`).
- Migração 0007 ampliada (ainda não aplicada ao D1 remoto).

**Verificações.** `gen_schema.py --check` e `check_contract.py` ok; API `npm run check` e `npm test` (66); smoke em banco novo só com a falha antiga do `tls` (checks novos da ficha e do resumo diário passam); site `npm run build` e `npm test` (50) ok; `oxlint` sem avisos (corrigi o `Date.now()` do diagnóstico).

**O que ficou de fora.** Código "a" da tendência, u2/ETo e a completude por hora nos gráficos existem como função, mas não têm tela. Resolução de registro (`RES`) não é aplicada a leituras já gravadas. Tméd pela regra de 24 leituras fixas não foi feita (usa as médias horárias).

**Para a sessão 6.** F4.4, F4.5, F4.7, F5 e F6 (manuais). F4.2c (`http_plain`, D5 = A) segue pendente.

### Sessão 6: F4.4, F4.5, F4.7, F5 e F6 (2026-12-20), e F4.2c

**Feito.**
- F4.2c: campo `http_plain` (D5 = A): `apiBase()` troca `https://` por `http://` nos envios e na atualização, só com a estação vinculada; um redirecionamento 3xx faz a placa voltar ao HTTPS (flag na RTC até faltar energia). Toggle em Configurações e no lote de administração; o modelo de energia desconta 0,7 s de TLS.
- [`energia.md`](energia.md) reescrito (perfis OMM e econômico, tabela de autonomia recalculada com o modelo do site, piso do hardware, LiFePO4, tabelas de bateria e painel, roteiro com PPK2/INA219).
- Manuais novos: [`padroes-de-medicao.md`](padroes-de-medicao.md) e [`circuitos-opcionais.md`](circuitos-opcionais.md). Links em `docs/README.md`, `README.md`, `README.en.md` e `hardware.md`. Seções novas em `solucao-de-problemas.md` e `calibracao.md`; `api.md` e `firmware.md` já traziam o resto.

**Verificações.** `gen_schema.py --check` e `check_contract.py` (37 campos); `pio test -e native` e `pio run` (flash 91,6 %); API `check` e `test`; site `build` e `test`; `check_links.py` e `git diff --check`.

**Não feito (depende de bancada ou de decisão).** Medir consumo (PPK2/INA219) e atualizar `energy.ts`; comparar uma semana com o INMET; ESP-NOW (D3 sem resposta); D6 (retomada TLS, inviável no core 2.0.17); atualização OTA retomada entre acordadas; prazos TCP/TLS/HTTP separados.

### Publicação (2026-12-20)

- Backup do D1 remoto antes da migração (11 MB, fora do repositório), migração `0007_diario_e_formato_3.sql` aplicada ao D1 remoto (3 886 leituras existentes preservadas) e Worker publicado com `npm run deploy`: versão `ff021bbc-ac0f-4a3a-9c6a-afeae14aa3b4`, https://estacao-meteo.rudsomlima.workers.dev (site e `/api/layout` respondem 200).
- Conferido no ar: a estação `usina` (firmware 0.8.0, placa da COM8) passou a receber `ack` (78 leituras com `seq` guardadas, sem atraso nem recuo).
- Commit `c89cc31` no branch `revisao-geral`, enviado ao GitHub. Não houve merge em `main`.
