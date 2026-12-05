# Tiefsee-Kolonie

Incremental game for Unreal Engine 5.7. You build a colony **downward** into the deep sea. Every new depth gets darker, has new creatures, and adds a voice to the music. Built with the `game-dev-knowledge` skills (incremental-game-design, game-feel, ue5-game-dev) from this repo.

Everything is code. There are no imported assets, no `.umap` and no widget Blueprints. The scene uses the engine's basic shapes, lights, volumetric fog and post-processing. All sound is synthesized live.

## Start

1. Copy this folder to your PC, for example `C:\Projekte\TiefseeKolonie`.
2. Right-click `TiefseeKolonie.uproject` → **Generate Visual Studio project files**.
   You need Visual Studio 2022 with "Game development with C++".
3. Double-click `TiefseeKolonie.uproject` and answer **Yes** to the rebuild prompt.
4. In the editor, press **Play**. The game runs on the engine's empty `Entry` map; `TKGameMode` builds everything.

If the build fails, send the first error from the Output Log or the Visual Studio error list.

## How it plays

| Element | What it does |
|---|---|
| Heart jellyfish (left) | Click: plankton, +10 light, bubbles, bloop |
| 5 creature tiers | Krill net → jellyfish → pressure pump → vent driller → deep cathedral. Exponential costs, x2 at 25/50/100/... owned |
| Light | Starts with the first jellyfish. Deeper = faster loss. Below 30% production halves; at 100% it gives up to x1.25 (x2 with an upgrade). Jellyfish refill it. Clicking the heart tops it up |
| Golden swarm | After "Strömungs-Netz": swims by every 40-80 s. Click = RAUSCH x5 for 12 s |
| Volcano (prestige) | From 40M plankton per run. Resets the colony; lava stays, +25% production each. Lava = floor(sqrt(run plankton / 1e7)) |
| Wreck finds | After the first volcano, one wreck crate per run sinks through the view a few minutes in. Click it before it sinks: one of 6 finds, a permanent rule change that survives every volcano (all creatures x1.5, light never below 30%, offline always 100%, heart x3, Rausch 24 s, runs start with 10 krill nets) |
| Lava veins | Spend lava on 5 permanent veins (cost 1, 2, 4, 7, 12). Spent lava still counts for the production bonus. heart beats by itself every 2 s (1 s of production), runs start with the first three upgrades, lava +35% each, swarms twice as often, two wrecks per run |
| Offline | Up to 8 h at 50% (24 h at 100% with "Druckhülle"), shown in a welcome-back panel |

Pacing, checked with a Python twin of the economy (greedy buyer, no clicks): a new depth every 2-8 min, first volcano at ~50 min idle-only. With finds and veins, later runs get shorter: about 18, 10, 5, 3 min. After about 10 runs (~2 h) everything is unlocked. Rerun `Tools/balance_twin.py` after changing numbers. Active play (heart clicks, swarms) is faster.

## Code

| File | Role |
|---|---|
| `TKEconomy.*` | Pure math and game data: costs, bulk buy, milestones, light, lava, number formatting |
| `TKEconomySubsystem.*` | `UGameInstanceSubsystem`: state, 10 Hz real-time tick, autosave every 15 s, offline progress |
| `TKOceanDirector.*` | Builds and animates the scene in one aggregated tick: instanced creatures, plankton snow, bubbles, lights, fog, camera, shake, hit stop |
| `TKSynth.*` | `USynthComponent`: drone per depth, pentatonic purchase plucks rising in streaks, whale ping, eruption rumble, ping-pong echo |
| `TKHUD.*` | Floating "+N" popups and screen flashes |
| `TKPlayerController.*` | Slate UI: shop, upgrades, next goal, volcano button, welcome back, effects toggle, reset |
| `TKEconomyTests.cpp` | Automation test: Session Frontend → Automation → `TiefseeKolonie` |

Tuning: economy numbers are at the top of `TKEconomy.cpp`; looks (exposure, light strength, colors, shake) are in `TKLook` at the top of `TKOceanDirector.cpp`. If the scene is too dark or too bright, change `ExposureBias` first.

Save game: `Saved/SaveGames/TiefseeKolonie.sav`. The "Neu anfangen" button (two clicks) also resets it.

## Status

Written without an Unreal install, so this version has **not been compiled or played yet**. Expect a few build errors, and colors and brightness to need tuning on the first run.

Ideas for later: a second prestige layer ("continental drift"), Niagara and MetaSound assets once the editor is in the loop.
