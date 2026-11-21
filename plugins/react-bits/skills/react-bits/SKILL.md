---
name: react-bits
description: Use when a React/Next.js UI needs an animated component, text effect, cursor effect, or animated/shader background and React Bits (reactbits.dev) fits — choosing a component, installing it via the shadcn or jsrepo CLI in the right JS/TS + CSS/Tailwind variant, and wiring its props.
---

# React Bits

215+ free animated React components. Each one comes in 4 variants: `JS-CSS`, `JS-TW`, `TS-CSS`, `TS-TW`. Installing copies the component source into your project (shadcn-style), so you own the code and can edit it. License: MIT + Commons Clause, which means you can't resell the components themselves.

## Install a component

1. Detect the variant: TypeScript? (`tsconfig.json`) Tailwind? (`tailwind.config.*` or `@import "tailwindcss"`).
2. Run one of:
```bash
npx shadcn@latest add @react-bits/<Name>-<TS|JS>-<TW|CSS>
npx shadcn@latest add https://reactbits.dev/r/<Name>-TS-TW.json   # explicit URL fallback
npx jsrepo@latest add https://reactbits.dev/r/<Name>-TS-TW
```
3. Install any peer deps the CLI reports. Many need `gsap`, `motion`, `three`/`@react-three/fiber`/`@react-three/drei`, or `ogl`. Shader and WebGL backgrounds must render client-side, so in Next.js add `"use client"` or use `dynamic(() => import(...), { ssr: false })`.
4. Open the copied file and use its exported props. Its live demo with prop controls is on reactbits.dev.

MCP: `npx shadcn@latest mcp init --client claude` lets the agent browse and install registry items directly.

## Catalog

**Text animations:** ASCIIText BlurText CircularText CountUp CurvedLoop DecryptedText DepthText EchoText FallingText FoldText FuzzyText GlitchText GradientText MaskedHeading ParticleText RotatingText ScrambledText ScrollFloat ScrollReveal ScrollVelocity ShinyText Shuffle SplitFlapText SplitText StrokeText TechText TextCursor TextLoop TextPressure TextType TrueFocus VariableProximity WarpText

**Animations (cursor/hover/reveal):** AnimatedContent BlobCursor ClickSpark Crosshair CrystalizedBall Cubes CursorGrid DitherVeil ElasticMesh ElectricBorder ElectricLogo FadeContent GhostCursor GlareHover GlowCursor GradualBlur HalftoneReveal ImageTrail LaserFlow LogoLoop Magnet MetaBalls MetallicPaint Noise OrbitImages PixelSwap PixelTrail PixelTransition Ribbons RippleDistortion ScrollExpand ShapeBlur SplashCursor StarBorder StickerPeel Strands SwarmCursor TargetCursor

**Components:** AccordionGallery AnimatedList BorderGlow BounceCards BubbleMenu CardNav CardSwap Carousel ChromaGrid CircularCarousel CircularGallery Counter CurvedInput DecayCard DepthCarousel Dock DomeGallery DriftWall ElasticSlider FlexCarousel FlowingMenu FluidGlass FlyingPosters Folder GlassIcons GlassSurface GooeyNav HoloCard InfiniteMenu InfiniteSpiral Lanyard LineSidebar MagicBento Masonry ModelViewer MorphSlider OptionWheel PillNav PixelCard ProfileCard ReflectiveCard ScrollStack SpecularButton SpotlightCard Stack StaggeredMenu Stepper TiltedCard

**Micro:** BellToggle BranchedMenu CallChip CodeSlots CometDial DodgeField FlipCard FlyingButton FolderFloat FuseButton GlideSelect HoldButton JellyRadio LatticeLoader PaperCrumple PeekRating PromptBar PulseHeart RefineFrame RubberSegment ScrubField Shredder SlideCommit SlingButton SloshGauge SpringCheck SquishSwitch StatusMark SwipeRow SwipeToast TearTicket ThoughtLine VoicePill WakeSlider WarmTooltip

**Backgrounds:** AcidSquares AeroShards Antigravity Aurora Balatro Ballpit Beams CRTWarp ColorBends DarkVeil Dither DotField DotGrid EvilEye FaultyTerminal Ferrofluid FloatingLines FluxLines Galaxy GhostFibers GradientASCII GradientBlinds GradientWaves Grainient GridDistortion GridMotion GridScan HoloMosaic Hyperspeed Iridescence LetterGlitch LightPillar LightRays LightTunnel Lightfall Lightning LineWaves LiquidChrome LiquidEther MagicRings MagnetLines MicroSlats MoltenMetal Orb Particles PatternWaves PixelBlast PixelSnow Plasma PlasmaWave Prism PrismaticBurst Radar RippleGrid Scanner ShapeGrid ShapeWaves SideRays Silk SlicedWaves SoftAurora Threads Topography Waves WebThreads

## Usage rules

- Use one hero-grade effect per viewport. Stacking a WebGL background, a cursor effect and text animation tanks performance and taste.
- Backgrounds need a sized parent (`position: relative; height: …`). Most render a full-size canvas.
- Respect `prefers-reduced-motion`: gate heavy effects, or render a static fallback.
- Lazy-load WebGL components below the fold.
