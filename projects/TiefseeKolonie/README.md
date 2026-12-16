# Tiefsee-Kolonie

Incremental game for Unreal Engine 5.7. You build a colony **downward** into the deep sea. Every new depth gets darker, has new creatures, and adds a voice to the music. Built with the `game-dev-knowledge` skills (incremental-game-design, game-feel, ue5-game-dev) from this repo.

You play in **first person** as a diver: walk around the sea floor, look at things and click them. Almost everything is code: no `.umap`, no widget Blueprints, no Blueprints at all. The world uses the engine's basic shapes, lights, volumetric fog and post-processing; all sound is synthesized live. The only art assets are the diver's arms, modelled and animated by a Blender script (`Tools/Blender/make_diver_arms.py` → `Tools/Art/*.fbx`), the sea life (fish, crab, corals, anemone, sea grass, starfish from `Tools/Blender/make_sea_props.py` → `Tools/Art/Props/*.fbx`, see `Tools/Art/Props/preview_props.png`), the Atlantis building kit (masonry, fluted columns, ribbed domes, spires, towers, temple houses from `Tools/Blender/make_atlantis_kit.py`, see `Tools/Art/Props/preview_atlantis.png`), and a few materials. Missing assets fall back to the engine's basic shapes. The editor imports both by itself (`Content/Python/init_unreal.py`).

## Start

1. Copy this folder to your PC, for example `C:\Projekte\TiefseeKolonie`.
2. Right-click `TiefseeKolonie.uproject` → **Generate Visual Studio project files**.
   You need Visual Studio 2022 with "Game development with C++".
3. Double-click `TiefseeKolonie.uproject` and answer **Yes** to the rebuild prompt.
4. Wait about 10 s after the editor opens: it imports the diver arms and creates the neon material once (Output Log: `Tiefsee`). They land in `Content/Diver2` and `Content/Tiefsee`.
5. Press **Play**, then click into the viewport so it gets the mouse. The game runs on the engine's empty `Entry` map; `TKGameMode` builds everything.

Without the imported assets the game still runs: the diver then shows two simple glove spheres, and the world uses the engine's basic material (no glow). To rebuild the arms, run `blender --background --python Tools/Blender/make_diver_arms.py`, delete `Content/Diver2`, and restart the editor. Add `-- --preview <folder>` to render check images instead (see `Tools/Art/preview_*.png`).

## Controls

| Key | Action |
|---|---|
| Mouse | Look around |
| WASD / left stick | Swim (walk) · Shift = faster · Space = swim up |
| Left click / E / right trigger | Use what the crosshair points at. Hold at a terminal to keep buying. Pointing at nothing: swing the hand net (hold = keep swinging) |
| Q | Buy amount: x1 → x10 → max |
| Tab | Logbook: discoveries, lava veins, finds, sound, effects, restart (frees the mouse) |

The world: the heart jellyfish in the middle of the plaza, a ring of 8 colony stations around it (glowing terminal + hologram sign + the creatures you bought), the volcano vent to the south-east, the drift monolith to the north-west. The colony grows in the ruins of sunken Atlantis: a slab plaza with 16 rune columns around the heart, the temple of the deep to the north-east (stairs, columns, orichalcum dome), an avenue of broken columns with a gate and the sea king's statue to the south-west, and a city skyline with lit windows behind the cliffs. The runes glow brighter with every new depth. Every wreck find glows on its own pedestal inside the temple. Plankton clouds drift around you: swim through them for 2 s of production. Wrecks sink between the stations; follow the bubble column.

If the build fails, send the first error from the Output Log or the Visual Studio error list.

## How it plays

| Element | What it does |
|---|---|
| Heart jellyfish (plaza) | A moon jelly: see-through bell with a glowing rim, four pink gonads, frilly oral arms and 32 waving tentacles; it swims in strokes. Click: plankton, +10 light, bubbles, bloop |
| Catch grounds (north-west, ring of glowing posts) | Swing the hand net to catch animals. Plankton puffs from the start, jellyfish once you own a krill net (2.5 s of production each), shy lantern fish from the pressure pump (8 s, they flee: corner them), a golden jelly after "Strömungs-Netz" (= Rausch). Fast catches in a row: up to x2 |
| Catch gear (logbook) | Weiter Kescher (bigger net), Leichter Stiel (faster swing), Fangdrohne (up to 5 drones that hunt on their own), Lockstoff (more animals, faster respawn), Feines Garn (+30 % per catch), Revier erweitern (4 levels: the one catch ground grows outward and a richer species moves in per level: starfish and crabs on the floor, lantern fish, fast reef fish). Bought with plankton; kept through volcano and drift |
| 8 creature tiers | Krill net → jellyfish → pressure pump → vent driller → deep cathedral → trench garden (opens at 100 lava) → hadal forge (5000 lava) → leviathan heart (1st drift). Exponential costs, x2 at 25/50/100/... owned |
| Light | Starts with the first jellyfish. Deeper = faster loss. Below 30% production halves; at 100% it gives up to x1.25 (x2 with an upgrade). Jellyfish refill it. Clicking the heart tops it up |
| Golden swarm | After "Strömungs-Netz": swims by every 40-80 s. Click = RAUSCH x5 for 12 s |
| Volcano (prestige 1) | From 40M plankton per run. Resets the colony; lava stays. Production x(1 + sqrt(lava)). Lava = floor(sqrt(run plankton / 1e7)) |
| Continental drift (prestige 2) | From 2M lava. Resets lava, veins and colony; finds and lava milestones stay. Plates = floor(sqrt(lava / 2e6)), production and lava gain x(1 + sqrt(plates)). The first drift opens the leviathan heart |
| Lava milestones | Permanent, by the best lava ever: 1500 = lava gain x1.5, 5000 = hadal forge opens, 10000 = light always full. The goal line shows the next one |
| Research | 5 upgrades from the trench garden on (1e14 to 1e18 plankton), each all creatures x2: goals inside the long mid-game runs |
| Wreck finds | After the first volcano, one wreck crate per run sinks through the view a few minutes in. Click it before it sinks: one of 6 finds, a permanent rule change that survives every volcano (all creatures x1.5, light never below 30%, offline always 100%, heart x3, Rausch 24 s, runs start with 10 krill nets) |
| Lava veins | Spend lava on 5 permanent veins (cost 1, 2, 4, 7, 12). Spent lava still counts for the production bonus. heart beats by itself every 2 s (1 s of production), runs start with the first three upgrades, lava bonus x1.4, swarms twice as often, two wrecks per run |
| Offline | Up to 8 h at 50% (24 h at 100% with "Druckhülle"), shown in a welcome-back panel |

Pacing, checked with `Tools/balance_twin.py` (greedy idle buyer, no clicks): first volcano at ~50 min, trench garden at ~1.5 h, hadal forge at ~2 h, then a volcano every 10-80 min up to the first drift and the leviathan heart at ~5.9 h. Real players take longer (about 8 h). The game never ends: both prestige layers keep growing after that. Rerun the twin after changing numbers.

## Code

| File | Role |
|---|---|
| `TKEconomy.*` | Pure math and game data: costs, bulk buy, milestones, light, lava, number formatting |
| `TKEconomySubsystem.*` | `UGameInstanceSubsystem`: state, 10 Hz real-time tick, autosave every 15 s, offline progress |
| `TKOceanDirector.*` | Builds and animates the walkable world in one aggregated tick: stations, terminals, signs, instanced creatures, kelp, rocks, plankton clouds, snow, bubbles, volcano, monolith, wrecks, lights, fog, shake, hit stop. Answers "what is this and what does clicking do" for the diver |
| `TKDiver.*` | First-person character: Enhanced Input built in code, crosshair trace, hold-to-buy, head bob, head lamp, Blender glove arms (five jointed fingers, the right fist grips the net pole through the `grip_r` bones) with idle/walk/press/swing animations |
| `TKCatch.h` | Pure catch math without engine types (gear costs, net size, swing speed, drones, species, catch value). Tested by `Tools/Tests/catch_test.cpp` |
| `TKOceanDirectorCatch.cpp` | Catch grounds: animals, drones, net hits, and the animated heart medusa |
| `TKOceanDirectorDecor.cpp` | Scenery only: fish schools, walking crabs, reefs, swaying sea grass and anemones |
| `TKGameMode.*` | Spawns the director and the diver on the plaza |
| `TKSynth.*` | `USynthComponent`: drone per depth, pentatonic purchase plucks rising in streaks, whale ping, eruption rumble, ping-pong echo |
| `TKHUD.*` | Crosshair, floating "+N" popups and screen flashes |
| `TKPlayerController.*` | Slate UI in the "abyss glass" style (dark rounded panels, cyan outline, key caps): always-on HUD (plankton, light, lava, prompt under the crosshair, next goal, controls, buy amount) and the Tab logbook (shop, upgrades, lava veins, volcano/drift buttons, welcome back, volume slider, effects toggle, reset) |
| `TKEconomyTests.cpp` | Automation test: Session Frontend → Automation → `TiefseeKolonie` |

Catch math test without Unreal: `g++ -std=c++20 -I Source/TiefseeKolonie Tools/Tests/catch_test.cpp -o catch_test && ./catch_test`.

Tuning: economy numbers are at the top of `TKEconomy.cpp`; looks (exposure, light strength, colors, shake) are in `TKLook` at the top of `TKOceanDirector.cpp`. If the scene is too dark or too bright, change `ExposureBias` first.

Save game: `Saved/SaveGames/TiefseeKolonie.sav`. The "Neu anfangen" button (two clicks) also resets it.

## Status

Written without an Unreal install, so this version has **not been compiled or played yet**. Expect a few build errors, and colors and brightness to need tuning on the first run.

Ideas for later: Niagara and MetaSound assets once the editor is in the loop.
