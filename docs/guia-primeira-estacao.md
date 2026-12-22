# Guia: colocar uma estação nova no ar

Passo a passo para quem tem um **ESP32-C3 novo** e quer vê-lo enviando dados no site. Não precisa instalar nada no computador além do navegador. Se você já montou a parte física (sensores, bateria), este guia leva da placa "em branco" até a primeira leitura no mapa.

> As telas abaixo são do site rodando em modo de desenvolvimento, com as estações de exemplo e a conta de administrador de desenvolvimento (**Entrar sem senha**). As telas do aviso de placa USB (passo 3) foram tiradas com uma placa simulada no navegador; o texto e os botões são os do site.

**Tempo estimado:** 10 a 15 minutos, mais o tempo de gravar o firmware.

---

## 0. Antes de começar

Separe estas coisas. A maioria dos problemas vem de faltar uma delas.

| O que | Por quê |
|---|---|
| **Navegador Chrome, Edge ou Opera** no computador | Só eles falam com a placa pela USB (Web Serial). Firefox e Safari não servem. |
| **Cabo USB de dados** | Muitos cabos só carregam e não transmitem dados. Se o computador não "enxerga" a placa, troque o cabo. |
| **Rede Wi-Fi de 2,4 GHz**, o nome e a senha | O ESP32-C3 **não conecta em 5 GHz**. Se o seu roteador junta as duas redes no mesmo nome, crie uma rede 2,4 GHz separada para teste. |
| **Conta de administrador** | Só o administrador cadastra estações, grava placas e publica firmware. Em produção é o login com o Google de um e-mail listado em `ADMIN_EMAILS`. No seu computador, em desenvolvimento, é o botão **Entrar sem senha**. Veja a seção abaixo. |
| **O site no ar** e **alcançável pela placa** | A placa precisa conseguir abrir o endereço do site pela rede Wi-Fi dela. Veja a seção "Que endereço a placa vai usar?". |

### Como entrar como administrador

| Onde o site está rodando | Como entrar |
|---|---|
| **No seu computador** (`npm run dev` na raiz) | Botão **Entrar** (canto superior direito) → **Entrar como administrador**. Só existe em `localhost`, com `DEV_LOGIN` ligado no `worker/.dev.vars`. |
| **Publicado na Cloudflare** | Botão **Entrar** → conta Google cujo e-mail está em `ADMIN_EMAILS` (`worker/wrangler.toml`). Outros administradores podem ser promovidos depois, em **Administração → Usuários**. |

Quem entrou vê o ícone de escudo e o menu **Painel do administrador**. Usuário comum só altera as estações das quais é dono.

![Painel do administrador: visão geral](img/guia/14-painel-do-administrador.png)

O **token de administrador** (`ADMIN_TOKEN`, segredo do Worker) é o jeito antigo, usado por scripts e pela API. O site só o pede quando **não há login com Google** configurado. Ele nunca é enviado: serve para assinar os pedidos. Em desenvolvimento está em `worker/.dev.vars`; publicado, defina com `npx wrangler secret put ADMIN_TOKEN` (não dá para lê-lo de volta).

### Que endereço a placa vai usar?

A placa guarda o endereço do site e envia as leituras para ele. O endereço certo depende de onde o site está:

| Situação | Endereço | Observação |
|---|---|---|
| Site publicado | `https://estacao-meteo.SEU-USUARIO.workers.dev` | O caso normal. Funciona de qualquer rede. |
| Teste no seu computador | `http://IP-DO-COMPUTADOR:8787`, por exemplo `http://192.168.1.2:8787` | O computador e a placa precisam estar **na mesma rede**. **`localhost` não serve**: para a placa, `localhost` é ela mesma. |

Para o teste local, suba a API aberta para a rede (`npm run dev:lan` na pasta `worker`). Na primeira vez o **firewall do Windows** pergunta se o Node/workerd pode usar a rede privada: **permita**. Para descobrir o IP do computador, rode `ipconfig` e olhe o "Endereço IPv4" do Wi-Fi.

Com `http://` a placa **assina** os envios e a chave não viaja, mas o conteúdo das leituras fica legível na rede. Para uso de verdade, prefira `https://`.

---

## 1. Conheça o site

Abra o site. A primeira tela é o **mapa da rede**: cada ponto é uma estação, com a leitura do momento. Estações que não enviam há um tempo aparecem como **sem sinal**.

![Mapa da rede de estações](img/guia/01-mapa.png)

Ao abrir, o mapa vai para a **sua localização** (o navegador pede permissão; se negar, ele mostra as estações). O botão de camadas, no canto direito, troca o mapa de fundo entre **Escuro, Ruas, Satélite e Relevo**, e o botão de alvo, embaixo, volta para onde você está.

![Opções de camadas do mapa](img/guia/13-camadas-do-mapa.png)

Os botões do topo (**Vento, Temperatura, Pressão, Chuva 24 h, Bateria, Sinal Wi-Fi, Última vez visto**) podem ser ligados **todos ao mesmo tempo**: cada estação mostra uma linha por camada ligada. Estação sem sensor de pressão mostra "—".

As camadas que abrem ligadas, as unidades (km/h, °C, hPa…), o mapa de fundo padrão e o início do dia da chuva (meia-noite ou 12 UTC, como o INMET) se escolhem em **Preferências**:

![Preferências do site](img/guia/15-ajustes-do-site.png)

![Todas as camadas ligadas](img/guia/20-camadas-todas.png)

Para **editar ou remover** uma estação, clique no pino dela e depois em **Editar ou remover estação**. Remover apaga a estação, a chave e todas as leituras.

Os quatro lugares que você vai usar:

| Onde | Quem vê | Para quê |
|---|---|---|
| **Adicionar estação** (botão no mapa) | administrador | Cria a estação e gera um código de pareamento. |
| **Preferências** (no topo do mapa) | todos | Unidades, mapa, estações favoritas e alertas no Telegram. |
| **Administração** (menu da conta → *Painel do administrador*) | administrador | Visão geral, configuração em massa, firmware, **Site e placas** (preparação USB, gravação avançada, atualização dos dados, exportação e backup), usuários e segurança. |
| **Configurações** (página de cada estação) | dono e administrador | Placa, sensores e pinos, bateria, energia, intervalo de envio, calibração. |

---

## 2. Escolha o caminho

Há três jeitos de configurar a placa. Use o **Caminho A** se for a primeira vez: é o mais curto e o que dá menos erro.

| Caminho | Quando usar | Precisa de |
|---|---|---|
| **A. Pela USB** (recomendado) | A placa está ao lado do computador. | Cabo USB, Chrome/Edge/Opera, firmware com USB. |
| **B. Código de pareamento** | A placa vai para outra pessoa instalar em outro lugar. | Site em `https://`, placa já gravada. |
| **C. Portal do celular** | Nada acima funcionou. | Celular. |

---

## 3. Caminho A: pela USB (recomendado, só administrador)

Entre como administrador (veja acima) e plugue a placa. O **assistente da placa** aparece no canto da tela, em qualquer página. Na primeira vez com essa placa, autorize-a em **Administração → Site e placas → Abrir o assistente da placa** (o navegador pede a porta serial uma vez):

![Administração: Preparar placa (USB)](img/guia/04-ajustes-placa-usb.png)

O passo a passo, com as ações para uma placa que já existe, está em dois guias curtos:

- [Placa nova](placa-nova.md): grava o firmware, cria ou escolhe a estação, define sensores e pinos, configura o Wi-Fi e confirma a primeira leitura.
- [Placa já cadastrada](placa-existente.md): atualizar o firmware, trocar a rede, mudar sensores e pinos.

Reconfigurar uma estação que já existe gera uma chave nova. A anterior deixa de valer, inclusive em outras placas vinculadas à mesma estação. Se a placa estiver dormindo, o site pede para apertar RESET e continua sozinho. Usuários comuns não veem o assistente.

O que você vê durante o processo (aviso no canto da tela, em qualquer página do site):

| | |
|---|---|
| **Placa nova, sem firmware.** O aviso oferece gravar.<br>![Placa sem firmware](img/guia/06-placa-sem-firmware.png) | **Placa detectada.** Escolha a estação e a rede Wi-Fi.<br>![Placa detectada](img/guia/07-placa-detectada.png) |
| **Configurando.** O site entrega Wi-Fi, endereço e chave.<br>![Configurar a placa](img/guia/08-configurar-placa.png) | **Aguardando a primeira leitura.**<br>![Aguardando a primeira leitura](img/guia/09-aguardando-primeira-leitura.png) |

E, quando a primeira leitura chega:

![Estação no ar](img/guia/10-estacao-no-ar.png)

## 4. Caminho B: código de pareamento

Serve para mandar a placa a outra pessoa instalar, sem ela precisar de computador, token ou chave. **Só funciona com o site em `https://`**, porque a chave viaja na resposta.

1. **Você**, uma vez, grava o firmware na placa por cabo, com o endereço do seu site já embutido (veja [Gravar o firmware pelo navegador](firmware.md#gravar-o-firmware-pelo-navegador)), e a envia.
2. **Você** clica em **Adicionar estação** no mapa:

   ![Formulário Adicionar estação](img/guia/02-adicionar-estacao.png)

   Preencha nome, cidade, local (ou **No mapa**), altitude, bateria (tipo e capacidade em mAh) e, se quiser, o e-mail do dono. Se o site não tiver login com Google, o formulário pede também o token de administrador. Clique em **Criar estação**.
3. O site mostra o **código de pareamento**:

   ![Código de pareamento](img/guia/03-codigo-pareamento.png)

   O código vale **24 horas** e **uma vez só**, e gerar outro cancela o anterior. **Copiar instruções** copia um texto pronto para mandar a quem instala.
4. **Quem instala**: liga a placa, abre o Wi-Fi **EstacaoMeteo-XXXX** no celular, escolhe a rede do local, digita o código e salva.
5. A placa troca o código pela chave, e a estação aparece no site.

Para gerar outro código numa estação que já existe: página da estação → **Configurações → Instalação → Gerar código de pareamento**.

---

## 5. Caminho C: portal do celular

Use se a USB não funcionou.

1. Ligue a placa **com bateria ou carregador, sem o cabo num computador** (com o cabo, ela espera a configuração pelo site). Sem Wi-Fi salvo, ela cria a rede **EstacaoMeteo-XXXX**. Se já tinha Wi-Fi salvo, **ligue a placa e, nos primeiros 6 segundos, segure o botão BOOT** (GPIO9) por 2 segundos (um toque rápido abre o modo calibração, não o portal). Não o segure ao ligar: com BOOT apertado no reset o ESP32-C3 entra em modo de gravação e não executa o firmware.
2. No celular, conecte nessa rede. Uma página de configuração abre sozinha (se não abrir, vá a `192.168.4.1`).
3. Escolha o Wi-Fi e a senha, informe o **endereço do site** e o **código de pareamento** (ou, à mão, o **ID** e a **chave do dispositivo**).
4. Salve. A placa mede, envia a primeira leitura e passa a seguir a rotina.

---

## 6. Depois que está no ar

A página da estação mostra a figura com os valores ao vivo:

![Página da estação](img/guia/11-pagina-da-estacao.png)

O botão **Configurações** (no topo; no celular, o ícone de engrenagem) abre as **Configurações da estação**, em abas:

| Aba | O que tem |
|---|---|
| **Visão geral** | Se a última configuração já chegou à estação (com o progresso), sensores, tensão, sinal e gráficos de bateria e Wi-Fi. |
| **Placa e sensores** | Mostra o sensor e os pinos em uso (para mudá-los, use o assistente da placa), a ficha do local e a calibração (chuva por basculada, fator do anemômetro, norte da biruta, correções). |
| **Medição, envio e energia** | Intervalo, janelas, lote de envio, Wi-Fi, bateria e economia, com a estimativa de autonomia mudando enquanto você edita. |
| **Diagnóstico e firmware** | Reinícios e eventos, firmware instalado e o que está publicado. |
| **Instalação** | Nome e local, modo calibração, portal Wi-Fi, chave e código de pareamento. |

O que você muda em qualquer aba fica pendente numa barra no rodapé, com **Salvar configuração** e **Descartar**.

![Configurações da estação](img/guia/12-configuracoes-da-estacao.png)

![Placa, sensores e pinos](img/guia/16-sensores-e-pinos.png)

A **placa** mostrada é a que o firmware suporta (ESP32-C3). Essa aba só mostra: o **sensor de ambiente** (BME280, AHT20 + BMP280 ou nenhum) e os **pinos** se trocam no [assistente da placa](placa-existente.md#sensores-e-pinos), com a placa no cabo. Além de SDA, SCL, vento, chuva e bateria, há três pinos opcionais: alimentação dos módulos I²C, alimentação da biruta e chave do divisor da bateria (na [placa impressa](../pcb/README.md), GPIO1). A fiação precisa ficar igual ao que o site mostra. Veja a pinagem em [hardware.md](hardware.md#pinagem-do-esp32-c3) e o [esquema elétrico](hardware.md#esquema-elétrico).

O que vale ajustar logo no começo:

| Ajuste | Para quê |
|---|---|
| **Sensor de ambiente** | Escolha o módulo que você ligou (BME280 é o padrão; o módulo combinado é o **AHT20 + BMP280**). Com o errado, a placa não mede e só manda o sinal de vida. |
| **Enviar a cada** = 1 | Só durante os testes: a estação envia a cada leitura, e as mudanças feitas no site chegam mais rápido. Depois volte ao padrão (3) para economizar bateria. |
| **Tipo e capacidade da bateria** | Define a curva de % da bateria e a autonomia estimada. |
| **Chuva por basculada** | Medido no seu pluviômetro. Veja [calibracao.md](calibracao.md). |
| **Ajuste do norte** | Para a direção do vento. Veja [calibracao.md](calibracao.md). |
| **Modo calibração ao ligar** | Só em teste. Em campo, ponha 0 (o BOOT e o pedido pelo site continuam funcionando). |

As mudanças ficam **pendentes** até a estação enviar de novo e confirmar. Não é erro, é só esperar.

---

## 7. Problemas comuns

Resumo do que mais acontece. A lista completa está em [solucao-de-problemas.md](solucao-de-problemas.md).

### "Token de administrador incorreto."

Só aparece quando o site **não tem login com Google** e usa o token (veja acima). Tem 3 causas:

1. **Token digitado diferente do segredo do servidor.** Em desenvolvimento, confira `worker/.dev.vars`. Publicado, redefina com `npx wrangler secret put ADMIN_TOKEN`.
2. **O servidor não foi reiniciado** depois de mudar o `.dev.vars`. Ele só lê o arquivo ao iniciar.
3. **O relógio do computador está errado.** O pedido é assinado com a hora e é recusado se a diferença passar de 2 minutos. Sincronize a hora do Windows.

Se um token errado ficou guardado no navegador, abra **Avançado → trocar o token de administrador** no aviso da placa e digite de novo.

### O aviso da placa não aparece

- O navegador é Chrome, Edge ou Opera? Em Firefox/Safari não funciona.
- O site está em `https://` ou `localhost`? A Web Serial não funciona em `http://` com IP. Para o teste local, abra o site por `http://localhost:5173`.
- A placa foi autorizada pelo assistente da placa (**Administração → Site e placas**)?
- Você entrou como **administrador**? Usuário comum não vê o aviso.
- O cabo é de dados? Tente outro.
- Outro programa está usando a porta (monitor serial do PlatformIO, Arduino IDE)? Feche.

### A gravação falha ao conectar

Troque o cabo, feche programas que usam a porta e tente de novo. Em placas com ponte CH340/CP210x: segure **BOOT**, aperte **RESET**, solte o RESET e depois o BOOT. A USB nativa do ESP32-C3 entra em modo de gravação sozinha.

### A placa foi configurada mas nunca chega a leitura

| Sintoma | Causa mais provável |
|---|---|
| Passa de 2 minutos em "Quase pronto" | Senha do Wi-Fi errada, ou rede de **5 GHz**. |
| Conecta mas não envia | A placa **não alcança o endereço do site**. Em teste local, confira o IP, se o `dev:lan` está rodando e se o firewall do Windows liberou o Node/workerd. |
| Estação aparece como "atrasada" | Já passou de 2,5 intervalos sem leitura. Com envio em lote, o intervalo efetivo é `intervalo × enviar a cada`. |

### O endereço do site gravado na placa está errado

Em **Avançado → Endereço do site**, corrija e configure a placa de novo (o aviso tem o botão **Configurar de novo**). Para mudar o endereço embutido nas imagens de fábrica, gere-as de novo com `python tools/make_factory.py --server https://seu-site` (veja [firmware.md](firmware.md)).

### Perdi a chave / quero recomeçar a placa

Para trocar a chave, configure de novo pelo aviso USB ou gere um código de pareamento para instalar pelo portal. Reconfigurar uma estação existente **gera uma chave nova** e invalida a anterior para todas as placas vinculadas a ela. Para apenas atualizar o firmware de uma placa já configurada, grave o `.bin` do aplicativo em `0x10000` na seção avançada; a imagem completa pode redefinir os dados salvos. Se a placa já recebeu uma atualização pelo ar, veja [este aviso](firmware.md#gravar-só-o-aplicativo-em-placa-atualizada-pelo-ar). Marque **Apagar toda a flash antes** só para remover Wi-Fi, chave, calibração e configuração locais.

---

## 8. Próximos passos

- [hardware.md](hardware.md): ligações e montagem física
- [calibracao.md](calibracao.md): direção, velocidade, chuva
- [energia.md](energia.md): consumo e autonomia
- [firmware.md](firmware.md): como a placa funciona por dentro
- [implantacao.md](implantacao.md): publicar o site na Cloudflare
