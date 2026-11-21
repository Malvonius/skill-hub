---
name: lenis
description: Use when adding or debugging smooth scrolling with Lenis (darkroomengineering) — vanilla, React (lenis/react), Vue, syncing with GSAP ScrollTrigger or WebGL, scrollTo/anchors, nested scroll containers, snap, or reduced-motion handling.
---

# Lenis smooth scroll

Lenis wraps the browser's **native** scroll, so `position: sticky`, anchors and accessibility keep working. Package: `lenis` (the old `@studio-freight/lenis` name is deprecated; migrate imports).

## Install

```bash
npm i lenis
```
```js
import Lenis from 'lenis'
import 'lenis/dist/lenis.css'   // required: sets html.lenis rules, handles data-lenis-prevent, iframes
```

## Setup: pick ONE raf driver

```js
// A) self-driven
const lenis = new Lenis({ autoRaf: true })

// B) your own loop
const lenis = new Lenis()
function raf(t) { lenis.raf(t); requestAnimationFrame(raf) }
requestAnimationFrame(raf)

// C) GSAP ScrollTrigger sync (recommended with GSAP)
const lenis = new Lenis()
lenis.on('scroll', ScrollTrigger.update)
gsap.ticker.add((time) => lenis.raf(time * 1000)) // ticker is seconds, raf wants ms
gsap.ticker.lagSmoothing(0)
```
Never combine `autoRaf: true` with a manual `raf` loop: the double update makes scrolling jittery.

## Key options (defaults)

| Option | Default | Notes |
|---|---|---|
| `lerp` | `0.1` | 0–1 smoothing. Overrides `duration`/`easing` when set |
| `duration` / `easing` | `1.2` / expo-out | used only when `lerp` is unset |
| `smoothWheel` | `true` | |
| `syncTouch` | `false` | mimic touch inertia; can be buggy on old iOS |
| `wheelMultiplier` / `touchMultiplier` | `1` / `1` | |
| `orientation` / `gestureOrientation` | `vertical` | `horizontal`, `both` for gestures |
| `wrapper` / `content` | `window` / `documentElement` | custom scroll container |
| `infinite` | `false` | needs `syncTouch: true` on touch |
| `anchors` | `false` | `true` or ScrollToOptions to smooth-scroll `#hash` links |
| `allowNestedScroll` | `false` | let nested scrollables scroll natively |
| `autoResize` | `true` | ResizeObserver; else call `lenis.resize()` |
| `respectReducedMotion` | `true` | honors `prefers-reduced-motion` |
| `prevent(node)` | — | return true to skip smoothing for a node |

## API

- `lenis.scrollTo(target, { offset, duration, easing, immediate, lock, onComplete })`. `target` can be a number, a selector, `'top'`/`'bottom'`, or an element.
- `lenis.stop()` / `lenis.start()`: use these for modals and menus instead of `overflow: hidden`.
- `lenis.on('scroll', ({ scroll, velocity, direction, progress }) => …)`
- `lenis.destroy()` on teardown (SPA route change / unmount).

## Nested scroll

Put an attribute on the inner scrollable: `data-lenis-prevent` (all), `-wheel`, `-touch`, `-vertical`, `-horizontal`. Or set `allowNestedScroll: true`.

## React

```tsx
'use client'
import { ReactLenis, useLenis } from 'lenis/react'
import 'lenis/dist/lenis.css'

export default function Providers({ children }) {
  return <ReactLenis root options={{ lerp: 0.1 }}>{children}</ReactLenis>
}
// anywhere:
const lenis = useLenis(({ scroll }) => { /* per-scroll callback */ })
```
To sync with GSAP in React, pass `options={{ autoRaf: false }}` and a `ref`. Drive `ref.current?.lenis?.raf(time * 1000)` from `gsap.ticker.add` inside a `useEffect`, and remove it in cleanup.

## Pitfalls

- Forgetting `lenis.css` breaks `data-lenis-prevent` and iframes.
- `scroll-behavior: smooth` in CSS fights Lenis. Remove it.
- Changes to page height (lazy images, accordions) are handled by `autoResize`. Call `lenis.resize()` only if you disabled it.
- Next.js app router: reset on navigation with `lenis.scrollTo(0, { immediate: true })`.

Docs: https://github.com/darkroomengineering/lenis
