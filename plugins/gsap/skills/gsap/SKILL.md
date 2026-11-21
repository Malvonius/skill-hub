---
name: gsap
description: Use when writing or reviewing JavaScript/TypeScript animation code with GSAP (GreenSock) — gsap.to/from/fromTo, timelines, ScrollTrigger, SplitText, Flip, MorphSVG, Draggable, useGSAP in React, gsap.matchMedia, or when the user asks for scroll-driven, staggered, or sequenced web animation.
---

# GSAP 3

GSAP 3.15 is fully free, including every former "bonus" plugin (SplitText, MorphSVG, DrawSVG, ScrollSmoother, Inertia...). Install them from the public `gsap` npm package. Never tell users they need Club GSAP or a private registry.

## Install & register

```bash
npm install gsap          # React: npm install gsap @gsap/react
```
```js
import gsap from "gsap";
import { ScrollTrigger } from "gsap/ScrollTrigger";
import { SplitText } from "gsap/SplitText";
gsap.registerPlugin(ScrollTrigger, SplitText); // once, at module top level
```
CDN: `https://cdn.jsdelivr.net/npm/gsap@3.15/dist/gsap.min.js` (and `.../dist/ScrollTrigger.min.js`, etc.).

## Core API

| Call | Use |
|---|---|
| `gsap.to(target, vars)` | animate from current state to `vars` |
| `gsap.from(target, vars)` | animate from `vars` to current state |
| `gsap.fromTo(target, from, to)` | explicit both ends |
| `gsap.set(target, vars)` | apply instantly (duration 0) |
| `gsap.timeline(vars)` | sequence; child tweens inherit `defaults` |
| `gsap.quickTo(target, prop, vars)` | high-frequency updates (cursor followers) without new tweens |
| `gsap.context(fn, scope)` / `ctx.revert()` | collect and revert everything created inside |
| `gsap.matchMedia()` | responsive + `prefers-reduced-motion` branches, auto-reverted |

Common vars: `duration` (s, default 0.5), `delay`, `ease` (`"power2.out"`, `"expo.inOut"`, `"back.out(1.7)"`, `"none"`), `stagger` (number or `{each, from:"center", grid:"auto"}`), `repeat` (-1 = infinite), `yoyo`, `overwrite: "auto"`, `immediateRender`, `onComplete`/`onUpdate`.

Transforms: use the shorthand `x, y, xPercent, yPercent, rotation, scale, skewX`, plus `autoAlpha` (opacity together with visibility). Prefer these over `left/top/width` because they stay on the compositor.

## Timeline positioning

```js
const tl = gsap.timeline({ defaults: { duration: 0.6, ease: "power3.out" } });
tl.from(".title", { y: 40, autoAlpha: 0 })
  .from(".sub", { y: 20, autoAlpha: 0 }, "-=0.3")   // overlap 0.3s
  .from(".card", { y: 30, autoAlpha: 0, stagger: 0.08 }, "<0.1") // 0.1s after previous start
  .addLabel("end")
  .to(".cta", { scale: 1.05, yoyo: true, repeat: 1 }, "end");
```
Position param: absolute `2`, relative `"+=0.5"`/`"-=0.5"`, `"<"` (start of previous), `">"` (end of previous), label names.

## ScrollTrigger

```js
gsap.to(".panel", {
  xPercent: -100 * (panels.length - 1),
  ease: "none",
  scrollTrigger: {
    trigger: ".container",
    start: "top top",        // "[trigger pos] [viewport pos]"
    end: () => "+=" + container.offsetWidth,
    scrub: 1,                // tie progress to scroll (number = smoothing s)
    pin: true,
    snap: 1 / (panels.length - 1),
    invalidateOnRefresh: true,
    // markers: true,         // dev only
  },
});
```
- `toggleActions: "play none none reverse"` (onEnter onLeave onEnterBack onLeaveBack) when not scrubbing.
- Use `ease: "none"` on scrubbed tweens.
- Call `ScrollTrigger.refresh()` after layout changes (images, fonts, async content).
- `ScrollTrigger.batch(".item", { onEnter: els => gsap.to(els, {...}) })` for many list items.
- Smooth scroll: either ScrollSmoother (GSAP) or Lenis. For Lenis, drive it from `gsap.ticker` (see the lenis skill).

## React (`@gsap/react`)

```tsx
import { useRef } from "react";
import gsap from "gsap";
import { useGSAP } from "@gsap/react";
gsap.registerPlugin(useGSAP);

export function Hero() {
  const root = useRef<HTMLDivElement>(null);
  const { contextSafe } = useGSAP(() => {
    gsap.from(".word", { y: 40, autoAlpha: 0, stagger: 0.05 }); // selector scoped to root
  }, { scope: root, dependencies: [] });

  const onClick = contextSafe(() => gsap.to(".word", { rotation: 360 })); // handlers created later must be contextSafe
  return <div ref={root} onClick={onClick}>…</div>;
}
```
`useGSAP` reverts every tween and ScrollTrigger on unmount, which also makes Strict Mode double-invocation safe. In Next.js, add `"use client"` to the file.

## SplitText (3.13+)

```js
const split = SplitText.create(".headline", { type: "words,chars", mask: "words", autoSplit: true,
  onSplit: (self) => gsap.from(self.chars, { yPercent: 100, stagger: 0.02 }) });
```
With `autoSplit` plus `onSplit` returning the animation, the text re-splits on resize and font load. Call `split.revert()` on teardown.

## Accessibility & responsive

```js
const mm = gsap.matchMedia();
mm.add({ reduce: "(prefers-reduced-motion: reduce)", desktop: "(min-width: 800px)" }, (ctx) => {
  const { reduce, desktop } = ctx.conditions;
  gsap.from(".hero", { y: reduce ? 0 : 60, autoAlpha: 0, duration: reduce ? 0 : 1 });
  if (desktop) { /* desktop-only ScrollTriggers */ }
});
```

## Pitfalls checklist

- Register plugins before use. Missing registration means ScrollTrigger silently does nothing.
- Never create tweens in render bodies or bare `useEffect` without cleanup. Use `useGSAP` or `gsap.context`.
- `from()` combined with `immediateRender` can flash the end state. Set `autoAlpha: 0` in CSS, or use `fromTo`.
- Don't animate the same property from two tweens at once without `overwrite: "auto"`.
- Pinning inside flex/grid parents: set `pinSpacing` deliberately and check for layout jumps.
- Kill debug `markers` before shipping.

Docs: https://gsap.com/docs/v3/
