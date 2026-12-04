---
name: ue5-game-dev
description: Use when building, structuring, reviewing or optimizing a game in Unreal Engine 5 (UE5) — where to put gameplay code and data (GameInstance, GameMode, GameState, PlayerController, PlayerState, Pawn, Subsystems), C++ vs Blueprint split, Gameplay Ability System (GAS), Tick/cast/hard-reference myths, performance (Nanite, Lumen, VSM, view modes, Insights), project setup and beginner mistakes. Not for engine-agnostic juice/feedback (use game-feel) or idle-game economy (use incremental-game-design).
---

# Unreal Engine 5 game development

Distilled from 19 YouTube talk transcripts and tutorials (Epic's own Unreal Fest talks, Alex Forsythe, Ali Elzoheiry, Unreal University and others); see `references/sources.md`. Prefer what Epic engineers measured over forum folklore.

## Golden rules

1. **Scope tiny, finish it.** Pong, a one-mechanic prototype or a game jam game before the dream game. Cut features to ship. Finishing teaches scope, polish and debugging.
2. **Version control on day 1.** Git + LFS, Perforce or Diversion. Never let the only copy sit on one disk.
3. **Find the fun cheap.** Prototype the core loop on paper or in a graybox level. Playtest early with strangers and watch them silently. Their confusion is data.
4. **Data lives in the right framework class** (table below). Most "my value resets" bugs are data in the wrong class.
5. **C++ for systems, Blueprint for content.** Base classes, core logic and heavy loops go in C++. Assets, FX, tuning and level scripting go in Blueprint children. Use both.
6. **Measure before optimizing.** Pick a target FPS first. Profile with `stat unit`, `stat gpu` and Unreal Insights, then use view modes. Don't rewrite Blueprints to C++ on a hunch.
7. **Avoid hard references.** Casting to a Blueprint class, or holding a typed BP variable, loads that asset and everything it references. Use C++ base classes, interfaces, gameplay tags, soft references (`TSoftObjectPtr`/`TSoftClassPtr`). Check Size Map and Reference Viewer.

## Where does this data or logic go?

| Class | Lifetime / visibility | Put here |
|---|---|---|
| `UGameInstance` (+ `UGameInstanceSubsystem`) | Whole app, survives map loads | Save/load, total gold across levels, settings, online session, meta progression |
| `AGameModeBase` / `AGameMode` | Per level, **server only** | Rules, spawning, win/lose, which classes to use. `AGameMode` adds MatchState |
| `AGameStateBase` | Per level, replicated to all | Public match state: score, timer, phase; event dispatchers others bind to |
| `APlayerController` | Per player, survives pawn death, owning client + server | Input mapping, UI/menus, camera decisions, "the soul" |
| `APlayerState` | Per player, replicated to all, survives respawn | Name, team, score, ability system for respawning heroes |
| `APawn` / `ACharacter` | The body, dies and respawns | Mesh, movement, health, hit reactions. **Never** long-term data |
| `UWorldSubsystem`, `ULocalPlayerSubsystem` | World / local player | Managers (spawning pools, tick aggregation, UI routing) without subclassing |

Prefer **Subsystems** over subclassing GameInstance: they compose, and two plugins can each add one. Boot order and details: `references/framework.md`.

## C++ and Blueprint split

- C++ base class owns behavior: `AWeapon::Fire()`, damage, replication, state machines.
- BP child owns assets and cosmetics. C++ calls `UFUNCTION(BlueprintImplementableEvent) void PlayFireEffects();` and the BP plays FX and sound.
- Don't hardcode asset paths in C++. Expose `UPROPERTY(EditDefaultsOnly) TSubclassOf<...>` / `TSoftObjectPtr<...>` and set them in BP or Data Assets.
- Keep dependencies one-way. A projectile fires `OnExploded` (delegate / event dispatcher) instead of calling back into its owner.
- Reuse: master BP + children (`BP_WeaponBase` → pistol, rifle), functions and macros instead of copy-pasted nodes.
- BP cost is per-node VM overhead. It matters in big loops and math, not in event glue.

Details and examples: `references/cpp-blueprint.md`.

## Myths, busted (Epic, Unreal Fest)

| Myth | Truth |
|---|---|
| "Never use Tick" | Tick overhead is small; the work inside costs. Disable tick where unused (`PrimaryActorTick.bCanEverTick=false`), raise `TickInterval`, use timers/events for periodic work, aggregate many actors in one manager tick. |
| "Blueprints are slow" | Only per-node overhead. Move hot loops to C++; a bad algorithm stays slow in C++. |
| "Never cast" | Casting to a C++ class is cheap and safe. Casting to a BP class makes a hard reference (memory/load time). |
| "Everything should be Nanite" | No translucency; masked/WPO foliage takes the slow programmable path and overdraws; skeletal is new. Check Nanite overdraw. |
| "GetAllActorsOfClass is evil" | It uses class hash buckets now. Fine at BeginPlay, not every frame over thousands of actors. |
| "Never use Child Actor Component" | OK for simple visual attachments; avoid for logic-heavy actors. |

## Gameplay Ability System (GAS) in one page

Use GAS for RPG/action games with many abilities, buffs, cooldowns, stats or multiplayer. Skip it for small single-player games; plain components are faster to build.

- Setup: enable **GameplayAbilities** plugin; in `Build.cs` add `GameplayAbilities`, `GameplayTasks`, `GameplayTags`.
- One C++ base character implements `IAbilitySystemInterface` and owns `UAbilitySystemComponent` (or put the ASC on PlayerState so it survives respawn). Player and enemies are BP children.
- Replication mode: **Mixed** for players, **Minimal** for AI.
- Call `InitAbilityActorInfo(Owner, Avatar)` in `PossessedBy` (server) and `OnRep_PlayerState` (client).
- Building blocks: **Attributes** (numbers in an AttributeSet), **Gameplay Tags** (state like `State.Frozen`), **Gameplay Effects** (change attributes/tags; can grant abilities), **Abilities** (activate on input, anim notify or `SendGameplayEventToActor`).
- Patterns: montage notify → gameplay event → ability applies a **reusable damage GE** with SetByCaller magnitude. Passive talents are auto-activating abilities that wait for events. A debuff GE can grant a reactive ability to the target (e.g. "frozen" + physical hit → shatter); it is removed with the effect. Scale with ability level.
- Invest early in small BP utility functions so designers build abilities without code.

More: `references/gas.md`.

## Performance workflow

1. Choose the target: 30 / 60 / 120 FPS and platform. This decides Lumen vs baked lighting, Nanite, VSM.
2. Stylized, small or low-end game: start from an **optimized base project**. GI and reflections None, classic Shadow Maps + baked lighting, ray tracing off, DX11/SM5 or DX12, SMAA/TSR. Save it as a project template, then re-check settings that revert.
3. Measure: `stat fps`, `stat unit` (Game / Draw / GPU bound?), `stat gpu`, `ProfileGPU`, Unreal Insights for CPU.
4. View modes: Light Complexity (shrink attenuation radii), Shader Complexity (translucency and layers), Nanite Overdraw, Required Texture Resolution, LOD Coloration (foliage needs LODs), Shadow cache / VSM stats.
5. Fix the biggest bar first. Details and budgets (Lumen ~4 ms at 60 fps, virtual textures, VSM cache invalidation): `references/performance.md`.

## Workflow and editor speed

- Asset dump project: import huge marketplace packs there and **Migrate** only what you use.
- Folder structure + naming conventions (`BP_`, `SM_`, `M_`, `MI_`, `T_`, `WBP_`, `ABP_`, `GA_`, `GE_`) from the start. Comment BP graphs (C key).
- Editor slow? `t.MaxFPS 30` while building content; lower Engine Scalability. Bulk-cap texture sizes (Property Matrix → Max Texture Size 2048); check the map's Size Map; Migrate finished levels into a clean project.
- Light mobility cost: Static (baked) < Stationary < Movable. Bake what doesn't move.
- Lock exposure (min = max) or disable auto exposure while lighting. If Lumen splotches, raise Final Gather Quality.
- Keys: Shift-drag moves the camera with the actor, Alt-drag duplicates, End snaps to floor, Ctrl+0-9 bookmarks, G game view, H hide / Ctrl+H unhide, F focus, Ctrl+B find in Content Browser.
- Keybinds: default to standard keys (I = inventory), support AZERTY/QWERTZ via Enhanced Input remapping.
- Fix up redirectors in batches, not on every move. Define Primary Asset types so cooking includes what you load at runtime.
- Daily small progress beats crunch. Track features as small tasks.

## Checklist before shipping a feature

- [ ] Data in the right framework class; no long-term data on the Pawn
- [ ] No BP-to-BP hard-reference chains (Size Map sane)
- [ ] Tick disabled where unused; periodic work on timers
- [ ] Events unbound in `EndPlay`
- [ ] Game feel pass done (see game-feel skill)
- [ ] Profiled on the target hardware
- [ ] Playtested by someone who did not build it
