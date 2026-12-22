# Calibração

Cada estação precisa de quatro ajustes. Faça nesta ordem. No site, os valores ficam em *Configurações → Placa e sensores → Calibração*.

## 1. Direção da biruta

O AS5600 mede o ângulo direto, então **não há calibração de campo**: falta só dizer onde fica o norte.

**Sem cabo:** abra o **modo calibração e teste** ([como abrir e acessar](firmware.md#modo-calibração-e-teste-sem-cabo-serial)): aperte RESET e dê um toque no botão BOOT nos primeiros 6 s (o LED pisca rápido quando a página abre). Ela abre no Wi-Fi que a estação já conhece (o site mostra o link); sem Wi-Fi, conecte o celular na rede aberta `EstacaoCalib-XXXX` e abra `http://192.168.4.1`. Também abre ao ligar (`bench_min` maior que 0) ou pelo site, em *Diagnóstico*.

1. Confira se o campo *Ímã da biruta* mostra "ima ok".
2. Aponte a biruta para o **norte geográfico** e toque em **Calibrar o norte agora**. A placa lê por 3 s e já salva o valor, na placa e no site. Para refazer, toque outra vez. O link para a página local também aparece no site, nas configurações da estação.
3. Gire a biruta para L, S e O e confira no site. Se estiver **espelhado** (L aparece como O), confira se o pino DIR está no GND; se estiver, troque `DIR_SIGN` para `-1` em [config.h](../firmware/src/config.h).

**Pela porta serial:** abra o monitor (`pio device monitor`), reinicie a placa e, nos 10 s seguintes (60 s se ela ainda não está configurada), envie **`n`** com a biruta apontada para o norte.

## 2. Velocidade do vento

O fator vale para a média, a rajada e o que o site converte para 10 m e 2 m. A **altura do anemômetro** e a rugosidade do terreno ficam na *Ficha do local* (veja [padroes-de-medicao.md](padroes-de-medicao.md#ficha-do-local)); a OMM compara o vento a 10 m em terreno aberto.

A velocidade é `vento de partida + k_wind × (voltas por segundo)`, e o rotor dá 1 pulso por volta. Com o rotor parado, a velocidade é 0. O firmware mede o **tempo entre os pulsos**, então mesmo a brisa e a rajada saem sem degraus.

O `k_wind` padrão (1,4) é uma estimativa para os copos Ø50 do projeto (centro a 83 mm), com o vento de partida em 0. Estações criadas antes do firmware 0.7.0 podem ter o valor antigo, 0,42, de um rotor muito menor: confira em Configurações. **Calibre.**

**Com um anemômetro de referência, pelo assistente (o jeito fácil):** abra o modo calibração (seção 1) e use o cartão **2. Anemômetro**. Não precisa de conta nem de fórmula.

1. Ponha o anemômetro de referência ao lado do rotor, na mesma altura e no mesmo vento.
2. Toque em **Medir por 20 s** e mantenha o vento firme até o fim da contagem.
3. Digite o que o portátil marcou. Escolha a unidade (m/s, km/h, nós ou mph) e toque em **Guardar este ponto**.
4. Se o vento tiver outra velocidade, toque em **Medir outra velocidade** e repita. Com 2 ou 3 pontos de velocidades bem diferentes, a página acerta o **fator** e o **vento de partida**; com uma medida só, acerta o fator e deixa a partida como está.
5. Confira o novo fator e o erro atual da estação na tela e toque em **Usar fator…**: o valor é salvo na placa e no site. Meça de novo para conferir.

**Ventilador.** Serve, e é até melhor que o vento natural: dá para escolher a velocidade. Use um ventilador grande, com o rotor e o portátil na **mesma distância** do ventilador e na mesma altura, de preferência um de cada vez (o fluxo é irregular), e faça os 3 pontos (fraca, média, forte). O portátil precisa ficar no jato, não ao lado. Evite chegar tão perto que o jato não cubra os quatro copos.

**Com um anemômetro de referência, à mão:**

1. Coloque os dois lado a lado, em área aberta, num dia com vento moderado.
2. Anote por 10 a 30 min a média dos dois.
3. Novo `k_wind` = antigo × (média da referência ÷ média da estação).
4. **Vento de partida (opcional):** anote também um trecho de brisa fraca. Se nele a estação marca sistematicamente menos que a referência, coloque a diferença em *Vento de partida* (`wind_offset`, de 0 a 2 m/s) e refaça o passo 3 num trecho de vento moderado. Todo anemômetro de copos tem esse valor; costuma ficar entre 0,2 e 0,8 m/s.

**Sem referência (aproximação):** um carro em velocidade constante e baixa (cerca de 15 km/h), em dia sem vento e em reta, com o anemômetro estendido para fora, longe do fluxo da lataria. Compare com o velocímetro.

Se aparecer velocidade com o vento calmo, há pulso falso: confira a distância entre o sensor e os ímãs.

## 3. Chuva por basculada

No pluviômetro do projeto (*Rain Gauge*: funil de 109 cm², 7 mL por basculada) os padrões já são **0,64 mm** por basculada e **Contar as duas viradas do pluviômetro** ligado (em *Medição, envio e energia*). Estações criadas antes do firmware 0.7.0 tinham 0,2 mm e a opção desligada: confira. Para acertar o ponto de virada, ponha 7 mL com uma seringa em cada lado e ajuste o parafuso de calibração até a báscula virar. Depois confira pelo volume:

1. Despeje devagar um volume conhecido de água no funil (por exemplo, 100 mL) e conte as basculadas até esvaziar.
2. `mm por basculada = (volume em mL ÷ área do funil em cm²) × 10 ÷ basculadas`.

   Exemplo: funil de 100 cm² e 200 mL → 20 mm. Se deu 100 basculadas, cada uma vale 0,2 mm.
3. Digite em *Chuva por basculada do tanque*.

Repita com o dobro do volume para conferir. O funil e o tanque entopem com folhas e insetos, então limpe de tempos em tempos.

## 4. Temperatura e umidade

O BME280 sai de fábrica calibrado, mas o **abrigo** é o que mais importa: sol direto no sensor, ou calor da caixa de eletrônica, dá erro de vários °C. Antes de corrigir, resolva o abrigo. Depois, se ainda houver diferença:

1. Ponha um termômetro e um higrômetro de referência **dentro do mesmo abrigo**, perto do sensor, por pelo menos um dia inteiro (dia e noite).
2. Calcule a diferença média (referência − estação) da temperatura e da umidade. Use a média, não uma leitura só: o erro de radiação muda ao longo do dia.
3. Informe em *Configurações → Placa e sensores → Calibração*: **Correção da temperatura** (°C) e **Correção da umidade** (pontos). A estação aplica no próximo envio.

**Pressão.** Compare com a pressão de uma estação oficial próxima (aeroporto ou INMET), que publica a pressão ao nível do mar. O site mostra a da sua estação reduzida ao nível do mar com a altitude cadastrada, por isso **confira primeiro a altitude** (1 m de erro dá ~0,12 hPa). Se a diferença for constante, informe em **Correção da pressão** (hPa).

As correções valem a partir do envio seguinte; as leituras antigas ficam como foram medidas.

A placa envia a pressão do nível da estação; o site calcula a do nível do mar com a altitude cadastrada (veja [medidas derivadas](padroes-de-medicao.md#medidas-derivadas)).
