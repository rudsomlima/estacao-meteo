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

(preenchido ao fim de cada fase)
