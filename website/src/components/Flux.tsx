import { useEffect, useRef, useState } from 'react'
import { Pause, Play, Shuffle } from 'lucide-react'
import { useLocale } from '../lib/public-content'

const tau = Math.PI * 2
const motionQuery = '(prefers-reduced-motion: reduce)'

export default function Flux() {
  const zh = useLocale() === 'zh'
  const canvas = useRef<HTMLCanvasElement>(null)
  const shape = useRef(0)
  const [mode, setMode] = useState(0)
  const [paused, setPaused] = useState(() => matchMedia(motionQuery).matches)
  const clock = useRef(0)
  const labels = zh ? ['环结', '波阵', '星轨'] : ['Knot', 'Wave', 'Orbit']

  useEffect(() => {
    const preference = matchMedia(motionQuery)
    const update = () => setPaused(preference.matches)
    preference.addEventListener('change', update)
    return () => preference.removeEventListener('change', update)
  }, [])

  useEffect(() => {
    const surface = canvas.current!
    const ctx = surface.getContext('2d')!
    let frame = 0
    let previous = 0
    let visible = false
    let x = 0, y = 0, targetX = 0, targetY = 0
    const draw = (now: number) => {
      if (!paused && now - previous < 30) {
        frame = requestAnimationFrame(draw)
        return
      }
      const delta = paused ? 0 : Math.min(50, now - previous)
      previous = now
      clock.current += delta / 1000
      const time = clock.current
      const ease = paused ? 1 : 1 - Math.exp(-delta / 160)
      shape.current += (mode - shape.current) * ease
      x += (targetX - x) * ease
      y += (targetY - y) * ease
      const wave = Math.max(0, 1 - Math.abs(shape.current - 1))
      const orbit = Math.max(0, shape.current - 1)
      const knot = 1 - wave - orbit
      const angle = time * .12 + x * .52
      const tilt = .5 + Math.sin(time * .34) * .35 + y * .7
      const ca = Math.cos(angle), sa = Math.sin(angle)
      const ct = Math.cos(tilt), st = Math.sin(tilt)
      const size = surface.width
      ctx.clearRect(0, 0, size, size)
      ctx.save()
      ctx.translate(size / 2, size / 2)
      ctx.scale(size / 8.6, size / 8.6)
      const spectrum = ctx.createLinearGradient(-2.5, -2, 2.5, 2)
      spectrum.addColorStop(0, '#56ffe1')
      spectrum.addColorStop(.38, '#36baff')
      spectrum.addColorStop(.66, '#765bff')
      spectrum.addColorStop(1, '#ff8ad6')
      ctx.strokeStyle = spectrum
      ctx.globalCompositeOperation = 'lighter'
      for (let i = 0; i < 54; i++) {
        const phi = tau * i / 54
        const phase = phi + time * .48
        const head = Math.floor(((time * .076 + i * .382) % 1) * 240)
        ctx.beginPath()
        let px = 0, py = 0
        for (let j = 0; j <= 240; j++) {
          const a = tau * j / 240
          const twist = a * 3 + phase
          const radius = 2.05 + .91 * Math.cos(3 * a + time * .21) + .52 * Math.cos(twist)
          const u = radius * Math.cos(2 * a) * knot + 3 * Math.cos(a) * wave + 3.1 * Math.cos(a) * orbit
          const v = radius * Math.sin(2 * a) * knot + (1.25 * Math.sin(3 * a + time) + 1.2 * Math.cos(phi)) * wave + 2.65 * Math.sin(a) * Math.cos(phase) * orbit
          const w = (1.34 * Math.sin(3 * a + time * .21) + .55 * Math.sin(twist)) * knot + 1.3 * Math.sin(a + phi) * wave + 2.65 * Math.sin(a) * Math.sin(phase) * orbit
          const depth = v * st + w * ct
          const scale = 10 / (10 - depth)
          const horizontal = (u * ca - (v * ct - w * st) * sa) * scale
          const vertical = (u * sa + (v * ct - w * st) * ca) * scale
          ctx.lineTo(horizontal, vertical)
          if (j === head) { px = horizontal; py = vertical }
        }
        ctx.globalAlpha = .35 + .18 * Math.cos(phi * 4)
        ctx.lineWidth = i % 9 ? .012 : .026
        ctx.stroke()
        ctx.globalAlpha = .92
        ctx.fillStyle = '#baffff'
        ctx.beginPath()
        ctx.arc(px, py, i % 5 ? .016 : .039, 0, tau)
        ctx.fill()
      }
      ctx.restore()
      if (!paused && visible) frame = requestAnimationFrame(draw)
    }
    const refresh = () => {
      cancelAnimationFrame(frame)
      if (visible) frame = requestAnimationFrame(draw)
    }
    const observer = new IntersectionObserver(([entry]) => {
      visible = entry.isIntersecting
      refresh()
    })
    observer.observe(surface)
    const resize = new ResizeObserver(() => {
      const size = Math.round(surface.clientWidth * Math.min(devicePixelRatio, 2))
      surface.width = surface.height = size
      refresh()
    })
    resize.observe(surface)
    const move = (event: PointerEvent) => {
      targetX = event.offsetX / surface.clientWidth * 2 - 1
      targetY = event.offsetY / surface.clientHeight * 2 - 1
    }
    const reset = () => { targetX = targetY = 0 }
    surface.addEventListener('pointermove', move)
    surface.addEventListener('pointerleave', reset)
    return () => {
      cancelAnimationFrame(frame)
      observer.disconnect()
      resize.disconnect()
      surface.removeEventListener('pointermove', move)
      surface.removeEventListener('pointerleave', reset)
    }
  }, [mode, paused])

  const pauseLabel = paused ? (zh ? '播放动画' : 'Play animation') : (zh ? '暂停动画' : 'Pause animation')
  return <div className="flux">
    <canvas ref={canvas} aria-hidden="true" />
    <div className="flux-controls">
      <button type="button" onClick={() => setMode((mode + 1) % labels.length)}
        aria-label={zh ? '切换形态' : 'Change shape'}>
        <Shuffle size={15} /> <span aria-live="polite">0{mode + 1} / {labels[mode]}</span>
      </button>
      <button type="button" aria-label={pauseLabel} onClick={() => setPaused(!paused)}>
        {paused ? <Play size={15} /> : <Pause size={15} />}
      </button>
    </div>
  </div>
}
