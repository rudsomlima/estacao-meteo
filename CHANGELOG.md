# Mudanças

O formato segue o [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/). As versões do firmware seguem o [SemVer](https://semver.org/lang/pt-BR/).

## Firmware, API e site (2026-12-20, calibração guiada)

### Novo

- Firmware: o modo calibração tem um assistente do anemômetro. Mede 20 s, pede o valor do anemômetro portátil (m/s, km/h, nós ou mph), aceita vários pontos (também com ventilador) e calcula o fator e o vento de partida. O resultado é salvo na placa e no site.
- API: evento `wind_cal` (`k`, `offset`) atualiza `k_wind` e `wind_offset` da estação, dentro dos limites.

### Mudou

- Firmware: o norte da biruta se calibra num toque só (**Calibrar o norte agora**): a placa lê e já salva.

## Firmware e site (2026-12-18, modo calibração pelo cabo)

### Novo

- Firmware: comando USB `bench`, que abre o modo calibração na hora e responde com o endereço da página.
- Site: botão **Modo calibração e teste agora** no assistente da placa. Abre a página da placa numa aba nova sozinho.

### Mudou

- Firmware: com o cabo no computador, o toque no BOOT abre a calibração direto, sem esperar a janela da USB, a medição e o primeiro envio.
- Firmware: o modo calibração liga todos os sensores, mesmo os desligados na configuração (anemômetro e sensor de ambiente).

## Site (2026-12-18, segunda rodada)

### Novo

- Preferência **Início do dia**: meia-noite ou 12 UTC, como o INMET soma a chuva diária.

### Mudou

- O arquivo principal do site caiu de 176 kB para 133 kB comprimido, e o MapLibre ficou em arquivo próprio.
- As animações de entrada passam a ser CSS e respeitam o movimento reduzido.
- O lint fica sem avisos, e o CI falha com qualquer aviso novo.

## Firmware 0.7.0, API e site (2026-12-18)

### Novo

- Firmware: vigia da acordada. Se um ciclo travar sem USB, a placa dorme 60 s e volta registrando o evento `vigia`.
- Firmware: volta automática do OTA. Depois de 3 reinícios com falha ou 6 envios sem sucesso, a placa volta à versão anterior e recusa a versão ruim.
- Calibração por offset de temperatura, umidade e pressão, configurável no painel.
- API: controle de qualidade. Uma leitura fora da faixa física vira nula e gera o evento `qc`.
- API: um reenvio com os mesmos valores em até 20 s não duplica a leitura.
- Site: pressão ao nível do mar e tendência de 3 h pelas faixas do Met Office.
- Testes automáticos: 12 nativos no firmware, 28 na API e 19 no site, e `tools/check_contract.py`.

### Mudou

- Padrões da configuração iguais ao hardware do projeto: 0,64 mm por basculada, k do vento 1,4 e contagem nas duas bordas do pluviômetro.
- Calmaria abaixo de 0,5 m/s (OMM) na rosa dos ventos.
- A limpeza de dados antigos roda uma vez por dia no cron.
- Os campos de sensores e pinos só podem ser alterados por administrador.
- O texto secundário foi clareado para atingir contraste AA.
- O site e a API enviam cabeçalhos de segurança.
- CI: Node 24, testes do site, da API e do firmware, e imagens do firmware como artefato.
