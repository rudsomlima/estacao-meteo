import { useEffect, useRef, useState, type CSSProperties, type ReactNode } from 'react'

/** Bloco que sobe e aparece quando entra na tela (uma vez). Só CSS e IntersectionObserver; respeita o movimento reduzido. */
export default function Reveal({ children, delay = 0, className = '' }: { children: ReactNode; delay?: number; className?: string }) {
  const ref = useRef<HTMLDivElement>(null)
  const [shown, setShown] = useState(() => typeof IntersectionObserver === 'undefined')
  useEffect(() => {
    const el = ref.current
    if (!el || shown) return
    const io = new IntersectionObserver((es) => {
      if (es.some((e) => e.isIntersecting)) { setShown(true); io.disconnect() }
    }, { rootMargin: '0px 0px -8% 0px' })
    io.observe(el)
    return () => io.disconnect()
  }, [shown])
  return (
    <div ref={ref} className={`${shown ? 'rise' : 'rise-wait'} ${className}`} style={{ '--rise-delay': `${delay}s` } as CSSProperties}>
      {children}
    </div>
  )
}

export function SectionHead({ id, kicker, title, children }: { id: string; kicker: string; title: string; children?: ReactNode }) {
  return (
    <div id={id} className="scroll-mt-20">
      <p className="num text-xs uppercase tracking-[0.16em] text-cyan">{kicker}</p>
      <h2 className="mt-2 font-display text-3xl font-bold tracking-tight text-balance sm:text-4xl">{title}</h2>
      {children && <p className="mt-2 max-w-2xl text-ink-2">{children}</p>}
    </div>
  )
}
