import { useEffect, useState } from 'react'
import { useToken } from '../hooks/useToken'
import { store } from '../lib/api'
import type { DeviceInfo, Link, WifiNet } from '../lib/usb'
import { loadManifest } from './manifest'
import { resolveServer } from './server'

const SSID_KEY = 'meteo.lastSsid'

/** Wi-Fi, senha, endereço do site e token: o que a placa precisa para falar com o servidor. Compartilhado pela placa nova e pela antiga. */
export function useNetworkForm(link: Link, info: DeviceInfo) {
  const [token, setToken] = useToken()
  const [nets, setNets] = useState<WifiNet[] | null>(null)
  const [ssid, setSsid] = useState(() => info.ssid || store.get(SSID_KEY))
  const [pass, setPass] = useState('')
  const [server, setServer] = useState('')

  // o endereço certo para a placa: em desenvolvimento "localhost" não serve, então usa o que a imagem já traz
  useEffect(() => {
    void loadManifest().then((m) => resolveServer([info.server, m[0]?.server]).then(setServer))
  }, [info.server])

  // redes Wi-Fi por perto, lidas pela própria placa
  useEffect(() => { void link.scan().then((n) => { setNets(n); setSsid((cur) => cur || n[0]?.s || '') }) }, [link])

  return { token, setToken, nets, ssid, setSsid, pass, setPass, server, setServer, remember: () => store.set(SSID_KEY, ssid.trim()) }
}
export type NetworkForm = ReturnType<typeof useNetworkForm>
