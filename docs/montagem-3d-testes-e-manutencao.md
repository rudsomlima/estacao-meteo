# Montagem 3D: testes e manutenção

Guias da montagem: [1. peças](montagem-3d-pecas-e-materiais.md) · [2. impressão](montagem-3d-impressao.md) · [3. montagem](montagem-3d-passo-a-passo.md) · [4. sensores e fiação](montagem-3d-sensores-e-fiacao.md) · [5. testes e manutenção](montagem-3d-testes-e-manutencao.md) · [desenhos](montagem-3d-desenhos.md)

Testes de bancada antes de subir no mastro, falhas comuns e manutenção.

> **Status:** os procedimentos descrevem o que se espera do projeto. **Nada foi medido em hardware até agora**; registre os resultados e ajuste. O que falta testar da estação está em [pendencias-de-teste.md](pendencias-de-teste.md).

## Testes de bancada

Use o **modo calibração e teste** (página local que a estação abre pelo botão BOOT, ao ligar ou por pedido do site; veja [calibracao.md](calibracao.md)).

| # | Teste | Esperado |
|---|---|---|
| 1 | Gire a biruta e o rotor com o dedo | Giram livres, sem raspar |
| 2 | Veja o campo *Ímã da biruta* | "ima ok" em toda a volta |
| 3 | Gire a biruta 360° | O ângulo varia por toda a volta, sem saltos, crescendo no sentido horário |
| 4 | Gire o rotor devagar, 10 voltas | 10 pulsos (no monitor serial, a linha de vento mostra a contagem) |
| 5 | Pare o rotor em várias posições | Nenhum pulso com o rotor parado |
| 6 | Com **Contar as duas viradas** ligado, vire a báscula 20 vezes | 20 basculadas |
| 7 | Torre: baixe a placa do módulo no berço e tire de novo 5 vezes | Entra sem força, a lingueta estala, a placa não balança e sai ao empurrar a lingueta |
| 8 | Torre: varredura I²C do modo calibração, com o módulo ligado | Aparecem o AHT20 (0x38) e o BMP280 (0x76 ou 0x77). Com o sensor 4 escolhido, temperatura, umidade e pressão aparecem no modo calibração e no site |

## Falhas comuns

| Sintoma | Causa provável | O que fazer |
|---|---|---|
| AS5600 não responde | Fios, endereço ou alimentação | Confira SDA/SCL (0x36) e a ligação VDD5V com VDD3V3 |
| "sem ima" ou "ima fraco" | Ímã longe, ou posto do jeito errado | Ímã comum vai **em pé** (arquivo 01); diametral vai deitado (01b). Peças geradas com a folga antiga de 1,8 mm: ponha um calço não magnético de 0,8 mm no fundo do bolso, sob o ímã, e cole |
| "ima forte" | Ímã perto demais | Ajuste `GAP` no script e reimprima o cabeçote |
| Ângulo quase não varia | Ímã comum colado **deitado**, ou fora do centro | Veja [os ímãs](montagem-3d-passo-a-passo.md#os-ímãs) |
| Direção invertida (L aparece como O) | DIR ligado em VCC, ou placa virada | Ligue DIR ao GND; se persistir, `DIR_SIGN = -1` em [config.h](../firmware/src/config.h) |
| Nenhum pulso | Fio solto, solda em curto ou sensor fora do lugar | Meça OUT com um ímã perto; confira o suporte |
| Pulsos a mais (mais de 1 por volta) | Um ímã invertido, ou sensor perto demais | Todos com o mesmo polo para cima; use o suporte impresso |
| Vento forte aparece fraco | Limite do DRV5032 | Veja [o limite](montagem-3d-sensores-e-fiacao.md#por-que-3-ímãs-e-até-que-vento-mede) |
| Conta metade das basculadas | Opção das duas viradas desligada | Ligue **Contar as duas viradas do pluviômetro** |
| Conta o dobro ou não conta | Espaçador fora do rebaixo ou sensor colado direto na parede | Use o espaçador 09 com o pino no rebaixo |
| Torre: a placa não entra no berço | Placa mais espessa que 1,6 mm, ou solda saindo atrás | Meça a espessura e ajuste `PLACA_E`; corte as sobras de solda atrás |
| Torre: a placa fica solta | Placa mais fina que o suposto | Ajuste `PLACA_E` (o bolso tem 0,3 mm de folga) e gere a peça de novo |
| Torre: a lingueta trincou | PLA, ou poucas paredes | Imprima em PETG com 3 paredes |

## Uso externo

- Imprima em PETG ou ASA, em cor clara.
- Proteja placa, sensores e soldas com verniz isolante ou epóxi (sem cobrir o rolamento).
- Faça um laço nos cabos antes de cada entrada (*drip loop*) e vede as passagens com silicone.
- Em ambiente com pó ou maresia, prefira rolamentos 2RS, mas saiba que as vedações de borracha seguram o rotor: ele passa a partir com mais vento. Onde der, mantenha o 608ZZ sem graxa e com óleo fino, e repita a gota de óleo a cada poucos meses.

## Manutenção

| Quando | O que fazer |
|---|---|
| A cada 3 a 6 meses | Gire à mão: deve girar livre. Limpe poeira e teias. |
| Depois de chuva forte | Procure água no cabeçote da biruta e no cilindro do anemômetro; limpe o funil e a tela |
| Giro áspero | Troque o rolamento |

## O que anotar no primeiro protótipo

Se você montar, registre numa *issue* do GitHub: como o rolamento entrou no gabarito, quantos pulsos saem em 10 voltas, o vento mínimo que faz o rotor partir, e a água necessária por basculada.

Voltar ao [índice](README.md#montagem-3d).
