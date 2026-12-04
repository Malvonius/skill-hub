# UE5 performance

Sources: Epic Unreal Fest "Optimizing UE5: Advanced Rendering, Graphics Performance, and Memory Management"; Dallas Drapeau "UE5 Optimization Made Easy"; Smart Poly "Optimized UE5 base project"; Epic "Myth-busting best practices".

## 1. Decide the target first

| Target | Typical choices |
|---|---|
| 120 fps (competitive) | Baked or simple lighting, few dynamic shadows, no Lumen |
| 60 fps | Lumen possible with budget (~4 ms GI+reflections), VSM, Nanite where it helps |
| 30 fps | Full Lumen, Nanite, high detail; still budget every ms (33.3 ms frame) |

Test Lumen/Nanite/VSM on the real target hardware early, not after content is built.

## 2. Measure

- `stat fps`, `stat unit` (Frame, Game, Draw, GPU, RHIT). The largest one bounds you.
- `stat gpu`, `ProfileGPU` (Ctrl+Shift+,), Unreal Insights (`-trace=default,gpu`) for CPU and GPU timing.
- `stat game`, `stat anim`, `stat particles` for subsystems. `memreport -full` and `stat streaming` for memory.

## 3. View modes and fixes

| View mode | Bad sign | Fix |
|---|---|---|
| Light Complexity | Red/white overlap | Shrink attenuation radius, fewer movable lights, turn off shadows on small lights |
| Shader Complexity | Red/white areas | Fewer layers/params, avoid big translucent surfaces, merge texture lookups (channel packing) |
| Quad Overdraw / Nanite Overdraw | Bright stacking | Merge tiny meshes, avoid masked foliage on Nanite, fewer overlapping clusters |
| Required Texture Resolution | Textures far above needed | Lower max size, mip bias by camera distance |
| LOD Coloration | Foliage stuck at LOD0 | Set LODs/screen sizes; HLODs for distance |
| Nanite visualizations (Programmable Raster) | Lots of programmable raster | WPO and masked materials are the slow path; set WPO Disable Distance |
| VSM cache / `r.Shadow.Virtual.ShowStats 1` | Many invalidated pages | WPO, moving lights and long dawn shadows invalidate cache; limit WPO distance |

## 4. Rendering specifics

- **Nanite**: great for dense static meshes. Not for translucency; masked foliage overdraws. Use `NaniteStats`. Nanite tessellation exists (`r.Nanite.Tessellation 1`).
- **Lumen**: check Surface Cache view (pink = missing). Lower reflection cost: `r.Lumen.Reflections.MaxRoughnessToTrace`; foliage "Affect Dynamic Indirect Lighting" off. Splotches: raise Final Gather Quality.
- **Virtual textures**: Streaming VT saves memory at a small GPU cost (sampler type must be Virtual). Runtime VT for landscape blending; keep upload count low. Tune `r.Streaming.PoolSize` and VT pool sizes once VT is in use.
- **Materials**: group assets by shared material (fewer draw calls); material instances over unique materials; pack masks into channels.
- **Stylized / small game**: disable Lumen (GI + reflections None), use Shadow Maps + baked lighting, turn off ray tracing, SMAA or TSR. Big editor and runtime FPS win.

## 5. CPU / gameplay

- Disable tick on actors and components that don't need it; use timers; set tick intervals; aggregate ticks in a manager (Sea of Thieves approach).
- Avoid `GetAllActorsOfClass` every frame; cache or register actors in a subsystem.
- Pool frequently spawned actors (projectiles, damage numbers).
- Move hot BP loops to C++ after profiling.
- Use Significance Manager / tick LOD for many AI.

## 6. Memory and loading

- Hard reference chains (BP casts, typed BP variables) load whole asset graphs. Check Size Map. Use soft references + async loading.
- Primary Asset types + Asset Manager decide what gets cooked and loaded.
