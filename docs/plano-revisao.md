# Plano da revisão geral

Revisão de lógica e design de todo o projeto (firmware, API, site, peças 3D, manuais e organização), voltada para uma estação meteorológica de campo. Branch `revisao-geral`, aberto em 2026-12-18. O resultado de cada fase fica na seção **Resultado** no fim deste arquivo.

## Linha de base (2026-12-18)

| Verificação | Resultado |
|---|---|
| `python tools/gen_schema.py --check` | em dia |
| `cd web && npm run build` | ok; pedaço do mapa com 1 MB |
| `npx oxlint` (web) | 5 avisos (refs lidas na renderização, exports misturados) |
| `cd worker && npm run check` | ok |
| `python docs/tools/check_links.py` | ok |
| `cd firmware && pio run` | ok; flash 88,4 %, RAM 16,5 % |

Achados iniciais: nenhum teste de unidade; firmware sem watchdog nem confirmação de OTA; sem controle de qualidade das leituras; sem ajuste de offset de temperatura; CI com Node 22 e actions v4, sem Dependabot; arquivos soltos (`worker/smoke.out` no git, logs na raiz).

## Critérios

- **Meteorologia:** Guia nº 8 da OMM — vento médio de 10 min, rajada de 3 s, direção por média vetorial, calmaria abaixo de 0,5 m/s; temperatura em abrigo a 1,25–2 m; pluviômetro nivelado com borda livre.
- **Robustez de campo:** falta de energia, Wi-Fi instável, OTA ruim, flash corrompida, lote perdido ou repetido.
- **Segurança:** OWASP API Top 10 (2023), cookies, CSRF, limite de taxa, CSP, segredos.
- **Software:** TypeScript estrito, validação na borda, erros padronizados, testes em pirâmide, CI com atualização de dependências.
- **Interface:** WCAG 2.2 AA, Core Web Vitals, celular, tema escuro, pt-BR consistente.

## Fases

1. **Coerência firmware ↔ site ↔ API.** Esquema único contra `config.h`, `settings.cpp`, `types.ts`, `shared.ts`; teste de contrato do envio (`fmt:2`) e da configuração.
2. **Firmware.** Ciclo e energia (deep sleep, lote RTC, bateria, brownout, watchdog, desgaste de NVS); sensores (BME280, MS5611, AS5600, DRV5032, pluviômetro); rede (Wi-Fi, TLS, `roots.h`, novas tentativas, idempotência); OTA (confirmação, rollback, espaço); testes nativos da lógica pura.
3. **API.** Ingestão e carimbo por `age`, duplicatas, controle de qualidade; autenticação, papéis, CSRF, limite de taxa; D1 (índices, linhas lidas, `schema.sql` × `migrations/`, retenção); resumo horário (média vetorial, chuva); alertas; erros e cabeçalhos; testes.
4. **Site — lógica.** Cálculos (ponto de orvalho, pressão ao nível do mar, sensação térmica, tendência de 3 h, unidades, fuso); estado e tempo real; assistente da placa; testes de `lib/`.
5. **Site — design.** Hierarquia, tokens, estados vazio/carregando/erro, acessibilidade, celular, desempenho (mapa sob demanda, avisos do lint).
6. **Peças 3D.** `conferir.py`, `figuras.py`; tolerâncias FDM, drenagem, UV, marcação do norte; pluviômetro; abrigo de radiação; licença.
7. **Manuais.** Coerência com o código, termos, instalação conforme a OMM, avisos sobre a chave, capturas, `README.en.md`, links.
8. **Organização e CI.** Raiz e `.gitignore`, `SECURITY.md`, `CHANGELOG.md`, Node 24, actions atuais, Dependabot, testes no CI, artefato do firmware.

## Fora do escopo

Deploy, migrações no D1 remoto, push e merge. Testes em hardware ficam listados em [pendencias-de-teste.md](pendencias-de-teste.md).

## Resultado

| Fase | Commit | O que mudou |
|---|---|---|
| 1. Contrato | `8c6c804` | Curvas de bateria e faixas de leitura no esquema único; offsets de temperatura, umidade e pressão; `tools/check_contract.py` confere firmware, NVS, API e site. |
| 2. Firmware | `e11a98b` | Versão 0.7.0: vigia da acordada (dorme 60 s se travar), volta automática do OTA depois de falhas, calibração por offset, regras puras em `logic.h` com 12 testes nativos. |
| 3. API | `9d1206e` | Controle de qualidade (fora da faixa vira nulo e gera evento `qc`), reenvio sem duplicar, retenção diária no cron, campos de placa só para administrador, 28 testes Vitest; smoke com 167 verificações. |
| 4–5. Site | `80c181d` | Pressão ao nível do mar, tendência de 3 h (faixas do Met Office), calmaria a 0,5 m/s (OMM), calibração no painel, diagnóstico dos eventos novos, contraste AA, cabeçalhos de segurança, 19 testes. |
| 6. Peças e padrões | `9ea6d9c` | Padrões iguais ao hardware do projeto: 0,64 mm por basculada, k do vento 1,4 e contagem nas duas bordas. |
| 7. Manuais | este branch | API, firmware, calibração, arquitetura, pendências e instruções de contribuição em dia com o código. |
| 8. Organização e CI | este branch | CI com Node 24, testes e artefato do firmware; Dependabot; `SECURITY.md` e `CHANGELOG.md`; `.gitignore` revisado. |

### Segunda rodada (pendências da primeira)

| Item | Commit | O que mudou |
|---|---|---|
| Chuva diária do INMET | `906c54e` | Preferência **Início do dia**: meia-noite (padrão) ou 12 UTC. Vale para a chuva, a mínima e a máxima do dia, o calendário e o resumo do mês (`tz=720` na API). |
| Peso do site | `c9a8af4` | O MapLibre fica num arquivo próprio, guardado em cache entre versões. As animações passam a ser CSS, sem a biblioteca `motion`. O arquivo principal caiu de 176 kB para 133 kB comprimido. |
| Avisos de lint | `941084f` | De 28 para 0: relógio compartilhado (`useNow` com passo), estado derivado na renderização e hooks e constantes em módulos próprios. O CI passa a falhar com qualquer aviso. |

### Fica para depois

- Core Arduino 3.x e tabela de partições maior: ver a nota em [firmware.md](firmware.md#limites-conhecidos). Mudar a tabela só vale para placas gravadas do zero pela USB, porque as já instaladas mantêm a tabela antiga nas atualizações do aplicativo.
- Testes em hardware: listados em [pendencias-de-teste.md](pendencias-de-teste.md).
- Nenhuma migração de D1 foi necessária; nada foi publicado.
