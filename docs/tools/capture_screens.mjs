#!/usr/bin/env node
// Refaz as telas de docs/img (captura-*.png e guia/*.png) a partir do site rodando no computador.
//
// Use um banco local separado, só com as estações de exemplo: assim nenhuma estação real aparece nas capturas.
//
//   1. npm --prefix web run build
//   2. cd worker && npx wrangler d1 execute estacao-meteo --local --persist-to ../.capturas --file=schema.sql
//      node scripts/seed.mjs && npx wrangler d1 execute estacao-meteo --local --persist-to ../.capturas --file=seed.sql
//      npx wrangler dev --port 8797 --persist-to ../.capturas        (deixe rodando; o .dev.vars precisa de DEV_LOGIN=1)
//   3. na raiz: npm i --no-save playwright-core                      (usa o Chrome que já está instalado)
//      BASE=http://localhost:8797 node docs/tools/capture_screens.mjs
//   4. apague a pasta .capturas (o script cadastra estações: cada rodada precisa de um banco novo)
//
// Variáveis: BASE (padrão http://localhost:8797) e CHROME (caminho do chrome.exe/chrome).
// As telas do assistente da placa (guia/06 a 10) usam uma placa simulada, no lugar da porta USB do navegador.
import { chromium } from 'playwright-core'
import { existsSync, mkdirSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'

const IMG = join(dirname(fileURLToPath(import.meta.url)), '..', 'img')
const BASE = process.env.BASE ?? 'http://localhost:8797'
const CHROME = process.env.CHROME ?? [
  'C:/Program Files/Google/Chrome/Application/chrome.exe',
  'C:/Program Files (x86)/Google/Chrome/Application/chrome.exe',
  '/usr/bin/google-chrome',
  '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
].find(existsSync)
if (!CHROME) throw new Error('Chrome não encontrado: defina CHROME')
mkdirSync(join(IMG, 'guia'), { recursive: true })

/** Uma leitura de agora em cada estação de exemplo (menos a Mantiqueira, que fica fora do ar de propósito). */
async function tick() {
  for (const [i, id] of ['serra', 'costao', 'praia', 'capital', 'planalto'].entries()) {
    const wind = [9, 6, 7, 4, 6][i]
    const batch = [{ age: 0, temp: [18, 26, 25, 21, 23][i], hum: 54 + i * 3, pres: 1013 - i * 4, wind, gust: +(wind * 1.4).toFixed(1), dir: 175 + i * 30, rain: 0, vbat: 3.9, rssi: -55 - i * 4 }]
    const r = await fetch(`${BASE}/api/ingest`, { method: 'POST', headers: { 'content-type': 'application/json', 'x-device-key': `dev-key-${id}` }, body: JSON.stringify({ cfg: 1, fw: '0.9.0', vbat: 3.9, rssi: -55 - i * 4, batch }) })
    if (!r.ok) console.warn(`estação de exemplo ${id}: ${r.status} (o banco foi preparado com o seed?)`)
  }
}

/** Placa de mentira, no lugar da Web Serial: responde como o firmware. silent = placa sem o firmware da estação. */
function fakeBoard({ silent }) {
  const enc = new TextEncoder(), dec = new TextDecoder()
  const port = {
    getInfo: () => ({ usbVendorId: 0x303a, usbProductId: 0x1001 }),
    setSignals: async () => undefined,
    close: async () => undefined,
    async open() {
      let out, buf = ''
      this.readable = new ReadableStream({ start: (c) => { out = c } })
      // como a placa de verdade, responde um pouco depois: antes disso o site ainda não está esperando
      const reply = (o) => setTimeout(() => out.enqueue(enc.encode(JSON.stringify(o) + '\n')), 40)
      this.writable = new WritableStream({
        write(chunk) {
          buf += dec.decode(chunk)
          let i
          while ((i = buf.indexOf('\n')) >= 0) {
            const m = JSON.parse(buf.slice(0, i))
            buf = buf.slice(i + 1)
            if (silent) continue
            if (m.cmd === 'hello') reply({ ok: true, app: 'estacao-meteo', fw: '0.9.0', chip: 'ESP32-C3', mac: 'a1b2c3', id: '', server: '', ssid: '', hasKey: false, provisioned: false, vbat: 0 })
            else if (m.cmd === 'scan') reply({ ok: true, networks: [{ s: 'Sitio-2.4G', r: -55, open: false }, { s: 'Galpao', r: -74, open: false }] })
            else if (m.cmd === 'provision') { window.__prov = m; reply({ ok: true, restarting: true }) }
            else reply({ ok: false, error: 'comando' })
          }
        },
      })
    },
  }
  const serial = new EventTarget()
  serial.getPorts = async () => [port]
  serial.requestPort = async () => port
  Object.defineProperty(navigator, 'serial', { value: serial, configurable: true })
}

await tick()

const browser = await chromium.launch({ executablePath: CHROME, headless: true })

async function session(opts, fn) {
  const { board, ...context } = opts
  const ctx = await browser.newContext({ colorScheme: 'dark', locale: 'pt-BR', ...context })
  if (board) await ctx.addInitScript(fakeBoard, board)
  const p = await ctx.newPage()
  const open = async (hash, wait = 4500) => { await p.goto(`${BASE}/#/${hash}`); await p.waitForTimeout(wait) }
  // rola até o texto e deixa-o logo abaixo da barra do topo
  const top = async (text) => {
    await p.getByText(text, { exact: true }).first().evaluate((e) => e.scrollIntoView({ block: 'start' }))
    await p.evaluate(() => window.scrollBy(0, -90))
  }
  const shot = async (file) => { await p.waitForTimeout(800); await p.screenshot({ path: join(IMG, file) }); console.log('ok', file) }
  await fn({ p, open, top, shot })
  await ctx.close()
}

// ---- como visitante, 1440x1000 (as capturas do README)
const D = { viewport: { width: 1440, height: 1000 } }
await session(D, async ({ open, shot }) => { await open(''); await shot('captura-mapa.png') })
await session({ ...D, timezoneId: 'Asia/Tokyo' }, async ({ open, shot }) => { await open('s/serra'); await shot('captura-estacao.png') }) // fuso que cai de dia
await session({ ...D, timezoneId: 'America/Sao_Paulo' }, async ({ open, shot }) => { await open('s/serra'); await shot('captura-estacao-noite.png') }) // ajuste se a hora local não for de noite
await session(D, async ({ open, shot }) => { await open('s/serra/config/envio'); await shot('captura-energia.png') })
await session({ viewport: { width: 390, height: 844 }, deviceScaleFactor: 2, isMobile: true, hasTouch: true, timezoneId: 'Asia/Tokyo' }, async ({ open, shot }) => { await open('s/serra'); await shot('captura-celular.png') })

// ---- como administrador de desenvolvimento ("Entrar sem senha"), 1280x800 (os guias)
await session({ viewport: { width: 1280, height: 800 } }, async ({ p, open, top, shot }) => {
  await open('', 1500)
  await p.evaluate(() => fetch('/api/auth/dev', { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ role: 'admin' }) }))
  await p.reload(); await p.waitForTimeout(3500)

  await shot('guia/01-mapa.png')
  await p.getByRole('button', { name: 'Camadas do mapa' }).click(); await shot('guia/13-camadas-do-mapa.png')
  await p.keyboard.press('Escape'); await p.getByRole('button', { name: 'Camadas do mapa' }).click().catch(() => {})
  for (const n of ['Temperatura', 'Pressão', 'Chuva 24 h', 'Bateria', 'Sinal Wi-Fi', 'Última vez visto']) await p.getByRole('button', { name: n, exact: true }).click().catch(() => {})
  await shot('guia/20-camadas-todas.png')

  await open('admin', 2500)
  await p.getByText('Visão geral', { exact: true }).first().click(); await p.waitForTimeout(1500); await shot('guia/14-painel-do-administrador.png')
  await p.getByText('Site e placas', { exact: true }).first().click(); await p.waitForTimeout(800)
  await top('Preparar placa (USB)'); await shot('guia/04-ajustes-placa-usb.png')

  await open('config', 2500); await shot('guia/15-ajustes-do-site.png')
  await open('s/serra', 4000); await shot('guia/11-pagina-da-estacao.png')
  await open('s/serra/config', 4000); await shot('guia/12-configuracoes-da-estacao.png')
  await open('s/serra/config/sensores', 3000); await shot('guia/16-sensores-e-pinos.png')
  await open('s/serra/config/envio', 3000); await shot('captura-configuracao.png')

  // cadastrar uma estação à mão: o formulário e o código de pareamento
  await open('', 3000)
  await p.getByRole('button', { name: 'Adicionar estação' }).first().click()
  const dialog = p.getByRole('dialog')
  await dialog.getByLabel('Nome', { exact: true }).fill('Pomar')
  await dialog.getByLabel('Cidade', { exact: true }).fill('Atibaia')
  await dialog.getByLabel('Latitude', { exact: true }).fill('-23.11720')
  await dialog.getByLabel('Longitude', { exact: true }).fill('-46.55640')
  await shot('guia/02-adicionar-estacao.png')
  await dialog.getByRole('button', { name: 'Criar estação' }).click()
  await p.getByText('Código de pareamento').first().waitFor({ timeout: 15000 })
  await shot('guia/03-codigo-pareamento.png')
})

// ---- assistente da placa, com a placa simulada
const BOARD = { viewport: { width: 1280, height: 800 }, permissions: ['geolocation'], geolocation: { latitude: -23.1172, longitude: -46.5564 } }
async function login(p, open) {
  await open('', 1500)
  await p.evaluate(() => fetch('/api/auth/dev', { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ role: 'admin' }) }))
  await p.reload()
}
await session({ ...BOARD, board: { silent: true } }, async ({ p, open, shot }) => {
  await login(p, open)
  await p.getByRole('button', { name: 'Gravar o firmware agora' }).waitFor({ timeout: 60000 })
  await shot('guia/06-placa-sem-firmware.png')
})
await session({ ...BOARD, board: { silent: false } }, async ({ p, open, shot }) => {
  await login(p, open)
  const panel = p.getByRole('dialog', { name: 'Placa USB detectada' })
  await panel.getByRole('button', { name: 'Configurar esta placa' }).waitFor({ timeout: 40000 })
  await p.waitForTimeout(2500) // a lista de redes chega da placa
  await shot('guia/07-placa-detectada.png')
  await panel.getByLabel('Estação').selectOption({ label: 'Nova estação…' })
  await panel.getByPlaceholder('Nome (ex.: Sítio)').fill('Sítio')
  await panel.getByLabel('Senha do Wi-Fi').fill('senha-de-exemplo')
  await p.waitForTimeout(1500)
  await shot('guia/08-configurar-placa.png')
  await panel.getByRole('button', { name: 'Criar a estação e configurar a placa' }).click()
  await p.getByText('Quase pronto').waitFor({ timeout: 20000 })
  await shot('guia/09-aguardando-primeira-leitura.png')
  await p.evaluate(() => fetch('/api/ingest', { method: 'POST', headers: { 'content-type': 'application/json', 'x-device-key': window.__prov.key }, body: JSON.stringify({ cfg: 1, fw: '0.9.0', batch: [{ age: 0, temp: 22.4, hum: 61, pres: 921.5, wind: 3, gust: 5, dir: 180, rain: 0, vbat: 0, rssi: -55 }] }) }))
  await p.getByText('Estação no ar').waitFor({ timeout: 20000 })
  await p.waitForTimeout(1500)
  await shot('guia/10-estacao-no-ar.png')
})

await browser.close()
