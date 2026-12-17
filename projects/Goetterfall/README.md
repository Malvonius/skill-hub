# Götterfall

Dark-fantasy pixel roguelite: horde shooter with gambling, fallen Norse and Greek gods as bosses.
Design: [docs/GDD.md](docs/GDD.md).

![M1](docs/screenshot_m1.png)

## Run

1. Install Godot 4.8 (standard, not .NET).
2. Open `project.godot`, press F5.

Controls: WASD / arrows / gamepad stick to move. Weapons fire on their own. Level-up: click or press 1–3. Enter restarts after death.

## Tests

```bash
godot --headless --path . -s tests/test_core.gd
```

Checks data, the spatial grid against brute force, and simulates 90 s of a run with a bot.

## Art

Placeholder sprites come from `tools/make_art.py` (Pillow). Run `python3 tools/make_art.py` to rebuild `art/`.

## Status

M1 done: movement, Sigrun, 3 enemy types, souls/XP, level-up 1 of 3, 4 weapons + 6 passives, 10-minute timer, death screen.
