import { useEffect, useState } from 'react'
import { fetchEnergy } from '../lib/api'
import { cycle, measuredEnergy, type EnergyRow } from '../lib/energy'
import type { Station } from '../types'

/**
 * Consumo medido pelos tempos que a placa conta (firmware 0.8) ao lado da estimativa do modelo. Os tempos são reais; as correntes de cada
 * estado são as de folha de dados (lib/energy.ts), então o número vale como comparação, e não como medida de amperímetro.
 */
export default function EnergyMeasured({ station }: { station: Station }) {
  const [rows, setRows] = useState<EnergyRow[] | null>(null)
  useEffect(() => {
    let live = true
    fetchEnergy(station.id, 1).then((r) => { if (live) setRows(r) }).catch(() => { if (live) setRows([]) })
    return () => { live = false }
  }, [station.id, station.last_seen])
  if (!rows || rows.length === 0) return null
  const m = measuredEnergy(rows, station.config)
  if (!m) return null
  const est = cycle(station.config).avg
  return (
    <div className="rounded-xl border border-line bg-card px-3 py-2 text-sm">
      <p className="text-xs text-ink-3">Consumo pelos tempos que a placa contou (últimas {m.spanH.toFixed(0)} h)</p>
      <p className="num">
        <b>{m.mAhDay.toFixed(1)} mAh/dia</b> ({m.avg.toFixed(2)} mA médios) · estimativa do modelo {(est * 24).toFixed(1)} mAh/dia
        {' '}· Wi-Fi {m.wifiPct.toFixed(1)} % do tempo, acordada {m.awakePct.toFixed(1)} %, light sleep {m.lightPct.toFixed(0)} % · {m.sends} envios, {m.fails} falhas
      </p>
    </div>
  )
}
