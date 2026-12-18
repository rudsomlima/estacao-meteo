# Mudanças

O formato segue o [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/). As versões do firmware seguem o [SemVer](https://semver.org/lang/pt-BR/).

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
