---
name: incremental-game-design
description: Use when designing, balancing, building or reviewing an incremental, idle or clicker game (Cookie Clicker, AdVenture Capitalist, Antimatter Dimensions, Universal Paperclips, Clicker Heroes, "A Game About Feeding a Black Hole" style) — core loop, generators, exponential cost curves, walls, prestige/reset layers, offline progress, unlock pacing, novelty, UI, big-number handling, monetization, Steam pricing, and why players find these games attractive. Includes Unreal Engine 5 implementation notes.
---

# Incremental / idle game design

Sources: Anthony Pecorella's GDC talk "Idle Games: The Mechanics and Monetization of Self-Playing Games" and his "Math of Idle Games" articles (Kongregate), Hevipelle (Antimatter Dimensions), Aarimous (A Game About Feeding a Black Hole, ~200k sold), Nameshift, "Get a Little Gold" dev, Game Design Library, market data. Full list: `references/sources.md`.

## What it is

The number goes up. The player buys things that make it go up faster. Costs outrun income, so a **wall** appears. The fun is finding ways over the wall: a new generator, an upgrade, a new mechanic, a prestige reset. Clicker = active input drives growth. Idle = the game plays itself, offline too. Most good games mix both.

## Why players love it (sell these)

- **Constant positive feedback, no lose condition.** Low pressure. You might go slower than others, but you never go backwards.
- **Returning is rewarded.** Offline progress: the longer you're away, the bigger the payout. Unlike appointment games, you get ahead, not behind. The "welcome back, you earned X" screen is a celebration moment.
- **Power fantasy of scale.** 10x growth per session is normal. Numbers go to absurd sizes; that's part of the joke and the thrill.
- **Ladder climbing.** Prestige resets with a permanent bonus. Each run goes a rung higher, faster. Pecorella calls it one of the greatest rushes in the genre.
- **Clear goals and constant unlocks.** AdVenture Capitalist has 500+ unlocks. Every unlock is a small moment of joy.
- **Meaningful optimization.** Min-max players love the math under the hood (surface formulas!) and allocation choices.
- **Fits life.** Plays in a tab, second monitor or phone while doing other things; quick check-ins pay off.
- **Fair-feeling limits.** "Out of money, can't buy" makes sense, unlike energy timers, so even core gamers accept waiting.
- **Humor and theme.** The genre began as parody (Cookie Clicker spoofed Candy Box, Cow Clicker spoofed FarmVille). Silly names, managers and upgrade texts drive word of mouth.
- Motivation profiles (Quantic Foundry): strongest for **Completion** and **Power** players.

Market note (third-party estimates, 2026): idle/incremental is one of Steam's fastest-growing segments. Hits are hybrids (idle + tactics, cozy, physical toys). The median small incremental sells a few thousand copies. A tight 1-2 hour game at $4-5 can sell very well.

## Core loop and math

```
cost(n)       = base_cost * rate^n            # rate ~1.07-1.15 (exponential)
production(n) = base_prod * n * multipliers    # linear per generator
bulk cost(k)  = base_cost * rate^n * (rate^k - 1) / (rate - 1)
max affordable k = floor( log( cash*(rate-1)/(base_cost*rate^n) + 1 ) / log(rate) )
```

Example (rate 1.10, cost 10, +2/s each): the 10th costs ~24 and takes 2 s. 99→100 takes >10 min. The 200th costs ~2e9 and takes ~50 days: the wall.

Wall-breakers, cheapest first:
1. **Next generator tier**: costs ~100x, produces ~50x. Two tier-2 units beat 100 tier-1 units.
2. **Multiplier upgrades / milestones**: x2 at 25/50/100 owned (AdVenture Capitalist), global multipliers, synergies between generators.
3. **New mechanic layer** (see pacing).
4. **Prestige**: reset for a permanent boost (below).

Expect rapid-acceleration stretches and slow stretches. That variety is good. Plot progress on a **log scale** when balancing. Simulate: write a tiny script that buys greedily and logs time to each unlock (`references/math.md`).

## Prestige (reset layers)

- Track **lifetime earnings** of the run. Prestige currency grows *sublinearly*, e.g. `prestige = floor(k * (lifetime / 1e6)^0.5)` or triangular steps (+100% at 1M, 3M, 6M...). Pecorella: doubling prestige currency should need roughly 3-4x more lifetime earnings.
- The player picks when to reset. Show "reset now for +N" live so they learn the trade-off.
- The boost must make the next run reach the old wall clearly faster, and go a bit past it. The first prestige should feel huge.
- **Introduce prestige only when the player hits the first real wall**, with a contextual tutorial. Too early confuses; too late bores.
- Layer it: prestige 1 (angels / relics / souls), later prestige 2 that resets prestige 1 (Antimatter Dimensions: Dimension Boost → Galaxy → Infinity → Eternity).

## Pacing, goals and novelty

- **Always show the next goal.** "New tab unlocks at 1M". Players work toward a known unlock; hidden content found via wikis is wasted motivation.
- **Unlock UI gradually.** Start with one number and one button. A cluttered first screen kills the game.
- **Novelty every ~15-30 minutes**: a new resource, a crit chance, a floating power-up, electric asteroids. Every hour or two, a bigger twist that "breaks the contract" (new layer, new view, new rule).
- **Do it once, then delegate.** Clicking is fun early. Then automation clearly outperforms clicks (show a DPS chart). Don't make players upgrade clicking forever; give them a *new* thing to do by hand, then automate that too.
- **Automate mastered tasks** to avoid repetitive micromanagement.
- **Balance active vs idle**: active play earns more, idle still progresses. Never make clicking so strong that it needs an autoclicker or hurts hands. Prefer timed active abilities with cooldowns.
- **Rev the power engine**: let the player feel overpowered, then a new zone with exponentially tougher enemies pulls them back (damage-vs-health archetype).
- **Interesting decisions** keep idle games engaging: one currency spent three ways (Exoplanet), two currencies feeding one skill tree (Incredicer), risk/reward fight choice with a visible timeline (How Many Dudes), money vs targeted XP (Magic Archery).
- Playtest question: "Was there a moment you wanted to stop?" Add novelty there.
- An ending is OK (Paperclips, the duck game's 1B goal invites speedruns). Games completable in a few hours get replayed and recommended. Call the game done when the mechanics are explored.

## Anti-patterns (how to fail)

- A tedious core loop that only exists to be automated. Make the base action fun on its own.
- Numbers so big so fast that they mean nothing. Keep growth comprehensible early.
- Upgrades that are only "+1%". Prefer upgrades that change how you play and fit the theme.
- No theme (just colored bars). Theme and humor sell the game.
- Prestige as padding for a game without substance.
- "Idle" that stops when the tab loses focus. Real idle progresses offline.
- Clutter, hidden goals, ad-watching simulators, pay-or-wait walls.

## Making it feel like a game, not a spreadsheet

- Turn jobs into **clickable world objects** (Nameshift: three bar types — progress, health/break, buildup/keep-above-threshold).
- Show automation as characters doing the work.
- Juice everything: count-up numbers, "+N" popups, purchase particles and sounds, rising-pitch streaks (see game-feel skill).
- Theme + humor + a signature sound (the quack) give identity. Steam pages sell when the trailer shows the whole loop in 5 seconds.

## Offline progress

- Save `UtcNow` at quit/pause; on load, `elapsed = now - saved`. Grant `production * elapsed * offline_rate`.
- Cap it (e.g. 8-24 h, or upgradable "storage") so returning stays rewarding but daily play still matters. Pecorella suggests scaling the cap with math rather than a hard flat cap.
- Clamp negative/huge deltas (clock changes): never award for negative time; consider a sanity max.
- Show a "While you were away" summary; offer a 2x boost (rewarded ad on mobile, or an upgrade on PC).

## Big numbers and display

- `double` reaches ~1.8e308. Enough for many games; plan display suffixes early.
- Beyond that, use mantissa + exponent (break_infinity style, ~1e9e15) or break_eternity. Known bug: renormalizing with log/pow every operation causes float drift and affordability errors. Store plain doubles below ~1e300 and switch representation above.
- Formatting: K, M, B, T, then aa, ab, ... or scientific/engineering. Let players choose. Keep 3 significant digits, consistent everywhere.
- Compare with a small epsilon on "can afford" checks, or compute affordability in log space.

## UI checklist

- [ ] One number + one button at start; tabs unlock with visible milestones
- [ ] Production per second always visible; time-to-afford on buttons
- [ ] Buy x1 / x10 / x100 / Max
- [ ] Next unlock and prestige gain previews
- [ ] Number notation setting, autosave + export/import save (web games)
- [ ] Offline summary screen
- [ ] Tooltips that surface the formulas

## Monetization and live ops

- **Premium Steam/PC**: $3-10, no ads, no pay-to-skip. Players punish cash grabs. Ship a free **browser build on itch.io** early for feedback and wishlists (Tower Wizard's path to Steam), then a demo + Next Fest. Incrementals are an ideal first game: only variables, functions and signals, and they scale with your art skills.
- **F2P (mobile/web)**, keep monetization off center stage:
  - Opt-in rewarded ads: 2x/3x offline earnings (top placement), temporary boosts, skip a slow stretch. Limit frequency to avoid fatigue. No forced interstitials mid-play (only at big transitions, if ever).
  - IAP: time warps (instant N hours of earnings + cooldowns), permanent multipliers (x3, x12... AdVenture Capitalist sold up to x501 for whales), premium currency, starter packs.
  - Kongregate benchmarks: 0.5% payers OK, 1-2% good, 3%+ great; lifetime ARPPU about $12-25. Revenue skews to a few big spenders.
  - Anti-patterns: "watch an ad to remove 30 min" every minute (turns it into an ad-watching sim), pay-or-wait upgrades, losing progress unless you pay.
- **Live ops**: the best idlers update every few days early on. Updates = endgame content + UI/UX fixes. Revenue flattens without support.

## Unreal Engine 5 implementation

See `references/ue5-implementation.md`: data assets for generators, a `UGameInstanceSubsystem` economy that ticks on a timer, `USaveGame` with `FDateTime::UtcNow()`, async saves, double-based numbers with formatting, UMG binding via delegates (not per-frame bindings).

## Design review questions

1. Can a stranger understand the loop from a 5-second clip?
2. When is the first wall, and what breaks it?
3. When does the first prestige come, and does run 2 feel much faster?
4. Is the next goal always visible?
5. What new thing happens every 15-30 minutes?
6. Does idle still progress? Does active feel better without hurting?
7. Does returning after a day feel like a reward?
8. Is monetization optional and fair?
