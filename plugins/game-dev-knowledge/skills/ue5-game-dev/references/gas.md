# Gameplay Ability System (GAS)

Sources: Ali Elzoheiry (GAS series, "Should you use GAS?"), Epic Unreal Fest "Gameplay Ability System: Game Designer Examples".

## When to use

Yes: action RPGs, MOBAs, shooters with many abilities, buffs/debuffs, cooldowns, stat math, talent trees, multiplayer prediction.
No: small single-player games, puzzle games, prototypes. The setup cost is real; plain actor components are enough.

## Setup checklist

1. Plugins: Gameplay Abilities. `Build.cs`: `GameplayAbilities`, `GameplayTasks`, `GameplayTags`.
2. `ANexusCharacterBase : ACharacter, IAbilitySystemInterface` with `UAbilitySystemComponent* AbilitySystemComponent` created in the constructor; `GetAbilitySystemComponent()` returns it.
3. Expose `EGameplayEffectReplicationMode AscReplicationMode` (default Mixed); the AI child sets Minimal.
4. `PossessedBy()` (server) and `OnRep_PlayerState()` (client): call `InitAbilityActorInfo(Owner, Avatar)`. With ASC on PlayerState: owner = PlayerState, avatar = Pawn (abilities survive respawn).
5. AttributeSet in C++ (Health, MaxHealth, Mana, MoveSpeedMultiplier...) with `ATTRIBUTE_ACCESSORS`, clamp in `PreAttributeChange`/`PostGameplayEffectExecute`.
6. Player and enemy are BP children of the C++ base.

## Concepts

| Piece | Role |
|---|---|
| Gameplay Tag | Hierarchical label: `State.Frozen`, `Damage.Type.Lightning`, `Ability.Dash` |
| Attribute | A float on an AttributeSet (base + current value) |
| Gameplay Effect (GE) | Data asset that modifies attributes, adds tags, grants abilities; instant, duration or infinite; stacks |
| Gameplay Ability (GA) | Logic that activates (input, event, passive), commits cost/cooldown, runs ability tasks |
| Ability Task | Async node inside an ability: PlayMontageAndWait, WaitGameplayEvent, WaitTargetData |
| Gameplay Cue | Cosmetic FX/SFX triggered by tag, replicated cheaply |

## Designer patterns (Epic talent-tree demo)

- **Melee hit**: montage AnimNotify → `SendGameplayEventToActor(Owner, Event.Hit)` → ability waiting with `WaitGameplayEvent` → build target data → apply damage GE.
- **Reusable damage GE**: one GE whose magnitude is SetByCaller with tag `Data.Damage`; abilities set the number. Use ability level to scale.
- **Passive talents**: abilities with auto-activate on grant that wait for events (on hit, on kill).
- **Status combos**: Freeze GE adds `State.Frozen` and sets a MoveSpeedMultiplier attribute to 0. A shatter talent checks the tag on physical hit. A GE can *grant an ability to the target* for its duration (reaction listener); removing the GE removes the ability.
- **Chain lightning**: ability finds the next nearest target that is not the previous one, applies GE after a delay, decrements a counter.
- Write a handful of BP-callable C++ helpers (get stack count, has tag, apply damage with type) so designers can build talents fast.

## Debugging

`showdebug abilitysystem` in console; Gameplay Debugger (apostrophe key) GAS category.
