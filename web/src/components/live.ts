// Dados ao vivo das figuras da estação (animada, foto e diorama) e os pontos de legenda de cada medidor.
import { CHEMS, batteryPct } from '../lib/battery'
import { compass16, dayStats, dewPoint, kmh, trend } from '../lib/derive'
import { dayOffsetMinutes } from '../lib/daily'
import { getPrefs } from '../lib/prefs'
import { makeFmt, type Fmt } from '../lib/units'
import type { Reading, Station } from '../types'

/** Dados ao vivo que a figura mostra. Tudo vem das leituras reais da estação. */
export interface Live {
  ws: number; gust: number; wd: number; rain: number; temp: number; hum: number; pres: number
  pct: number; vbat: number; chem: Station['config']['battery_chem']; mah: number
  dayRain: number; dv: number; ts: number; intervalS: number; name: string
  f: Fmt
}

// pontos de ligação em coordenadas locais da estação (y negativo = para cima)
export const CO = [
  { id: 'anemo', a: [-85, -446], t: 'Anemômetro', s: 'Velocidade do vento', v: (L: Live) => (Number.isFinite(L.ws) ? L.f.wind(L.ws / 3.6) : '—'), x: (L: Live) => (Number.isFinite(L.gust) ? `rajada ${L.f.wind(L.gust / 3.6)}` : 'não instalado') },
  { id: 'vane', a: [85, -450], t: 'Biruta', s: 'Direção do vento (°)', v: (L: Live) => (Number.isFinite(L.wd) ? `${compass16(L.wd)} ${Math.round(L.wd)}°` : '—'), x: (L: Live) => (Number.isFinite(L.wd) ? 'de onde o vento vem' : 'sem leitura da biruta') },
  { id: 'shield', a: [-84, -300], t: 'Sensor de temperatura e umidade do ar', s: 'Temperatura, umidade e pressão', v: (L: Live) => `${L.f.temp(L.temp)}${Number.isFinite(L.hum) ? ` · ${Math.round(L.hum)}%` : ''}`, x: (L: Live) => [Number.isFinite(L.pres) ? L.f.pres(L.pres) : '', Number.isFinite(L.hum) ? `orvalho ${L.f.temp(dewPoint(L.temp, L.hum))}` : 'sem umidade neste sensor'].filter(Boolean).join(' · ') },
  { id: 'rain', a: [84, -292], t: 'Pluviômetro', s: 'Precipitação', v: (L: Live) => (Number.isFinite(L.rain) ? L.f.rainRate(L.rain) : '—'), x: (L: Live) => (Number.isFinite(L.dayRain) ? `hoje ${L.f.rain(L.dayRain)}` : 'não instalado') },
  { id: 'solar', a: [-88, -158], t: 'Painel solar', s: 'Alimentação do sistema',
    v: (L: Live) => (!Number.isFinite(L.dv) ? 'menos de 3 h de dados' : L.dv > 0.02 ? 'carregando' : L.dv < -0.02 ? 'descarregando' : 'estável'),
    x: (L: Live) => (Number.isFinite(L.dv) ? `${L.dv >= 0 ? '+' : ''}${L.dv.toFixed(2)} V em 3 h` : 'a tendência aparece depois de 3 h de leituras') },
  { id: 'logger', a: [52, -153], t: 'Datalogger / Transmissor', s: 'Armazenamento e envio dos dados', v: (L: Live) => `bateria ${L.pct}%`,
    x: (L: Live) => {
      const left = Math.max(0, Math.round(L.ts + L.intervalS - Date.now() / 1000))
      return `${CHEMS[L.chem].label} · ${L.vbat.toFixed(2)} V · próxima leitura em ${Math.floor(left / 60)}:${String(left % 60).padStart(2, '0')}`
    } },
] as const

/** Os dados ao vivo que as duas versões da figura (animada e foto) mostram. */
export function buildLive(station: Station, readings: Reading[]): Live {
  const now = readings[readings.length - 1]
  const st = dayStats(readings, dayOffsetMinutes(getPrefs().day))
  return {
    ws: kmh(now.wind), gust: kmh(now.gust), wd: now.dir, rain: st.rainHour, temp: now.temp, hum: now.hum, pres: now.pres,
    pct: batteryPct(now.vbat, station.config.battery_chem), vbat: now.vbat, chem: station.config.battery_chem, mah: station.config.battery_mah,
    dayRain: st.rainDay, dv: trend(readings, (r) => r.vbat, 3), ts: now.ts, intervalS: station.config.interval_min * 60, name: station.name, f: makeFmt(getPrefs()),
  }
}

