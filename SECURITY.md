# Segurança

## Como avisar de um problema

Não abra uma issue pública para falhas de segurança. Use o aviso privado do GitHub (**Security → Report a vulnerability**) neste repositório. Descreva o que acontece, como reproduzir e o que pode ser afetado (placa, API ou site).

## O que está no escopo

- A API (`worker/`): autenticação de contas, chaves das estações, vínculo de placas e permissões de administrador.
- O firmware (`firmware/`): guarda da chave na NVS, OTA, porta USB e o portal de Wi-Fi.
- O site (`web/`): sessão, gravação pela USB do navegador e cabeçalhos de segurança.

## Boas práticas para quem instala

- Nunca coloque senhas, tokens, chaves ou arquivos `.env`/`.dev.vars` no repositório.
- Reconfigurar uma estação gera uma chave nova e invalida a anterior para todas as placas que a compartilhavam.
- Mantenha o firmware em dia pelo assistente da placa; ele preserva Wi-Fi e chave.
- Veja os detalhes em [docs/implantacao.md](docs/implantacao.md) e [docs/firmware.md](docs/firmware.md).
