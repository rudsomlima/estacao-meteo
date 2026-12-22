# Materiais de terceiros

## Fully optional smart weather station, de PeppeBytes (peças 3D)

A pasta [adaptacao_sensores_v2](adaptacao_sensores_v2/) adapta peças desse modelo, publicado no MakerWorld, para o AS5600 e o DRV5032. A torre do sensor de ambiente (peça 10) parte do STL `sensors cover tover.stl` do mesmo modelo, com o topo trocado por um berço para o módulo AHT20 + BMP280; vale a mesma licença e o mesmo cuidado: o STL do autor e a peça gerada **não** vão para o repositório.

- O arquivo do modelo declara a licença **"MakerWorld Exclusive License"**. Leia os termos na página do modelo. O código MIT deste repositório **não** se aplica a ele.
- Por isso este repositório **não distribui** nenhum `.stl` ou `.3mf`, nem do original nem adaptado. Baixe o modelo do autor e gere as peças, para uso próprio, com `adaptacao_sensores_v2/fonte/gerar_pecas.py`. **Não republique os arquivos gerados.**
- As figuras em [docs/img/montagem](docs/img/montagem/) mostram peças do modelo apenas para explicar a montagem. Se o autor pedir, elas serão retiradas.

## Rain Gauge, de laisch (pluviômetro)

O pluviômetro usa o modelo [Rain Gauge](https://makerworld.com/pt/models/1366151-rain-gauge), publicado no MakerWorld sob a **"Standard Digital File License"**. Os arquivos dele também **não** são distribuídos aqui: baixe do autor. O script só gera um espaçador para o sensor, encaixado no rebaixo da base original. As figuras em [docs/img/montagem](docs/img/montagem/) mostram as peças apenas para explicar a montagem.

## Bibliotecas

| Parte | Biblioteca | Licença |
|---|---|---|
| Firmware | arduino-esp32, WiFiManager, Adafruit BME280, ArduinoJson | LGPL-2.1, MIT, BSD, MIT |
| Site | React, Vite, Tailwind CSS, motion, Lenis, lucide-react, MapLibre GL JS | MIT, MIT, MIT, MIT, MIT, ISC, BSD-3-Clause |
| API | wrangler, @cloudflare/workers-types | MIT / Apache-2.0 |
| Fontes | Bricolage Grotesque, Inter, Geist Mono (via Fontsource) | SIL OFL 1.1 |

Confira o `package.json` e o `platformio.ini` para as versões exatas e o arquivo de licença de cada pacote.

## Mapas

Os mapas usam dados do **OpenStreetMap** (© colaboradores do OpenStreetMap, ODbL). Por padrão o site carrega os tiles públicos do OSM, que têm [política de uso](https://operations.osmfoundation.org/policies/tiles/) própria. Para muitos acessos, use um provedor de tiles (veja [docs/implantacao.md](docs/implantacao.md#mapa)).
