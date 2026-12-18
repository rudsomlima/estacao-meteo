import { useCallback, useEffect, useState } from 'react'
import { ApiError } from '../../lib/api'
import { subscribeRefresh } from '../../lib/refresh'
import type { Scope } from '../../lib/admin'

export const input = 'num rounded-lg border border-line bg-bg px-3 py-2 text-sm font-normal'
export const btn = 'rounded-xl border border-line px-4 py-2 text-sm hover:bg-card-hover disabled:opacity-50'
export const btnMain = 'rounded-xl bg-blue px-4 py-2.5 text-sm font-semibold text-white disabled:opacity-50'

export const errText = (e: unknown) => (e instanceof ApiError ? (e.status === 403 ? 'Sem permissão.' : e.status === 401 ? 'Entre de novo com o Google.' : e.message) : e instanceof Error ? e.message : 'Falhou.')

/** Carrega dados da API e recarrega quando o servidor avisa que algo mudou (tempo real) ou a pedido. */
export function useLoad<T>(load: () => Promise<T>, live = true) {
  const [data, setData] = useState<T | null>(null)
  const [error, setError] = useState('')
  const reload = useCallback(() => { load().then((d) => { setData(d); setError('') }, (e: unknown) => setError(errText(e))) }, [load])
  useEffect(() => {
    reload()
    return live ? subscribeRefresh(() => reload()) : undefined
  }, [reload, live])
  return { data, error, reload }
}

/** Escolha do "Aplicar a": todas as estações ou as marcadas. */
export interface ScopeState { all: boolean; ids: Set<string> }
export const initialScope = (): ScopeState => ({ all: true, ids: new Set() })
export const toScope = (s: ScopeState): Scope => (s.all ? 'all' : [...s.ids])
export const scopeCount = (s: ScopeState, total: number) => (s.all ? total : s.ids.size)
