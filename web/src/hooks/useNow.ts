import { useSyncExternalStore } from 'react'

/** Um relógio de 1 s compartilhado: quem o usa redesenha a cada segundo (para "há 2min10s" andar sozinho). */
let now = Date.now()
const subs = new Set<() => void>()
let timer = 0

function subscribe(cb: () => void) {
  subs.add(cb)
  if (!timer) timer = window.setInterval(() => { now = Date.now(); subs.forEach((f) => f()) }, 1000)
  return () => {
    subs.delete(cb)
    if (!subs.size) { clearInterval(timer); timer = 0 }
  }
}

/**
 * A hora atual em ms. Com `stepMs`, o valor só muda a cada passo (arredondado para baixo), e o componente só redesenha
 * quando ele muda: use 60 000 em telas pesadas que só precisam saber o minuto ou o dia.
 */
export const useNow = (stepMs = 1000) => useSyncExternalStore(subscribe, () => Math.floor(now / stepMs) * stepMs)
