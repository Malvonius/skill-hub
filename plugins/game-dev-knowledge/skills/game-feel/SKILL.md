---
name: game-feel
description: Use when a game's controls, combat, hits, jumps, shooting, clicks or UI feedback feel flat, floaty or unresponsive, or when adding "juice" — hit stop, screen shake, knockback, hit flash, particles, sound variation, squash and stretch, recoil, impact effects, animated health bars, number popups. Engine-agnostic with Unreal Engine 5 implementation notes.
---

# Game feel ("juice")

Same mechanics, different feel. Feedback turns "a number changed" into "I hit that". Sources: Design Diary, IndividualKex (Valheim breakdown), Ali Elzoheiry (UE5 combat), Unreal University, O. and Co. Games; reference demo: Sébastien Bénard's (Deepnight) game-feel platformer.

## Rules

1. **Every player action gets an immediate response** within one frame: sound, animation pose, or visual. Silence and stillness read as "didn't work".
2. **Sound first.** The cheapest big win, and the one place to buy quality assets. Randomize pitch (e.g. 0.9-1.1) and pick from 3+ variations so repeats don't grate.
3. **Scale feedback to importance.** Light hit = small effect; third combo hit or kill = longer hit stop, more shake, bigger particles. If everything is loud, nothing is.
4. **Keep VFX readable and in style.** Flashy hi-fi effects on flat mechanics feel worse than simple ones on good timing.
5. **Every intense effect gets an option**: screen shake, flashes, motion blur, chromatic effects (motion sickness, photosensitivity).
6. **Tune with toggles.** Put each effect behind a flag and compare on/off in play, not in theory.

## Anatomy of an attack

| Phase | Purpose | Tools |
|---|---|---|
| Anticipation | Weight, telegraph | Wind-up pose or animation; fast games: one pose for ~0.1 s; smear/trail |
| Hit (≈0.1 s) | Impact | Hit stop, flash, knockback, stagger anim, impact VFX + SFX, shake, damage number |
| Follow-through / recovery | Weight, commitment | Longest phase; slow games seconds, fast games tenths with animation canceling |

0.1 s reads as instant but smooth: use it for hit reactions and knockback.

## Juice catalog

**Hits and combat**
- Hit stop / freeze frame: 1-3 frames (≈20-60 ms) normal, more for heavy or final hits. Increase per combo step.
- Hit flash: render target white (or red) for 2-3 frames.
- Hit reaction animation + knockback (impulse away from attacker).
- Impact VFX at the exact contact point (sparks, blood, debris) + impact sound (random pitch).
- Weapon trail during swings.
- Animated health bar: chunk removed, then a delayed "ghost" bar drains, so the player reads the damage.
- Damage numbers (classic floating text; crit = bigger, different color).
- Death: never just delete. Corpse/ragdoll that flies back, or a burst of particles.
- Finisher: camera cut + slow motion + VFX for ultimate moves.

**Shooting**
- Recoil: kick the camera/character back; muzzle flash light; bullet tracers; shell casings.
- Spread that grows with sustained fire (unless it's a laser).
- Bullets hitting walls spawn impact flash + debris + decal. Often the most underrated effect.

**Movement**
- Squash and stretch on jump and land. Landing dust; shake on big falls (heavy characters).
- Dash: trail/afterimages, FOV kick, whoosh sound.
- Coyote time and jump buffering (~0.1 s) so controls feel fair.

**Camera and screen**
- Screen shake: strength by event power; short decay; sparingly; option to disable.
- Brief screen flash or light pulse on big shots.

**UI / incremental / clicker**
- Buttons squash on press, numbers tick up (count-up animation) instead of jumping, "+N" popups at the cursor, particles when buying, a sound per purchase with rising pitch in a streak, progress bars that fill smoothly. Big milestone = bigger celebration.

## Unreal Engine 5 notes

| Effect | UE5 tool |
|---|---|
| Hit stop | `UGameplayStatics::SetGlobalTimeDilation` for a few frames, or per-actor `CustomTimeDilation` on attacker and target; restore with a timer that ignores dilation (or real-time timer) |
| Hit flash | Dynamic material instance scalar param `HitFlash` driven by a short Timeline / Curve |
| Knockback | `ACharacter::LaunchCharacter` or `AddImpulse` on physics bodies |
| Hit reaction | Montage section chosen by hit direction |
| Camera shake | `UCameraShakeBase` (Perlin/Wave pattern) via `PlayerController->ClientStartCameraShake`, scale by hit strength |
| Trails / impacts | Niagara: anim notify state trail; spawn system at hit location + normal |
| Sound variation | MetaSound or Sound Cue random + modulator (pitch range) |
| Health bar ghost | Two progress bars in UMG; the back one interpolates (FInterpTo) after a delay |
| Slow-mo finisher | Time dilation + camera blend (`SetViewTargetWithBlend`) + post-process |

## Workflow

1. Build the mechanic plain. 2. Add effects one at a time behind toggles. 3. Playtest; ask "which hit felt best?". 4. Cut what obscures readability. 5. Add accessibility toggles.
