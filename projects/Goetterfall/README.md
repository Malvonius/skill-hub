# Götterfall

Dark-fantasy pixel roguelite: horde shooter with gambling, fallen Norse and Greek gods as bosses.
Design: [docs/GDD.md](docs/GDD.md).

![M1](docs/screenshot_m1.png)

## Run

1. Install Godot 4.8 (standard, not .NET).
2. Open `project.godot`, press F5. You start in the hub; walk to the gate and press E.

Controls: pick a hero (click or 1–4). WASD / arrows / gamepad stick to move. Weapons fire on their own. Level-up: click or press 1–3. Enter restarts after the run.

## Tests

```bash
godot --headless --path . -s tests/test_core.gd
```

Checks data, the spatial grid against brute force, a 90 s bot run, all 4 heroes with every ability, and the Hel fight.
Balance: `godot --headless --path . -s tests/balance_sim.gd` (bot plays full runs).
Online co-op (two processes): `godot --headless --path . -s tests/net_smoke.gd -- host` and, in a second shell, the same with `-- client`.

## Art

Placeholder sprites come from `tools/make_art.py` (Pillow). Run `python3 tools/make_art.py` to rebuild `art/`.

## Status

- M1: movement, horde, souls/XP, level-up 1 of 3, death screen.
- M2: 4 heroes (Sigrun, Ulf, Kassia, Nikos), 20 abilities (8 weapons, 12 passives), Hel boss after 8 min (bolt rings, summons, enrage at 50 %), rune stones with light, screen shake.
- M3: gambling. Sacrifice shrines in the world (slots: pay HP or gold), cursed chests from trolls (roulette, double or nothing), Norn bets every 100 s (win: 3 gifts + gold, lose: curse = more and tougher enemies for 60 s). Gold drops.
- M4: walkable hub (Halle der Gefallenen) with rune tree (12 nodes, 3 branches, god ash), memory stele, grave and gate. Save file `user://save.json`. Fallen hero: your last dead hero returns at its death minute with its build; beat it for its first weapon and half its ash.
- M5 (part 1): realms are data (`GameData.REALMS`). Realm 2 Aschewald von Járnviðr: Wolfsbrut, Aschetroll, boss Fenrirs Schatten (lunges, then a ring of bolts). After a god falls: go deeper or go home with the ash. Each god gives 60 ash and a memory.
- M5 (part 2): realm 3 Gefrorenes Asgard: Einherjar-Hüllen, Totenraben, boss Odin, der Einäugige Hohle (fast Gungnir volleys, every 4th a spiral ring).
- M5 (part 3): realm 4 Asphodeloswiese: Schatten, Harpyien, boss Persephone, die Welke (flower rings of fast and slow petals; thorn fans below 50 %).
- M5 (part 4): realm 5 Ruinen des Olymp: Gorgonen-Statuen, Harpyien, Minotauren (elite), boss Ares, Zerbrochener Krieg (charges, then a wall of 7–9 spears).
- M5 (part 5): realm 6 Tartaros: Furien, Schatten, Titanenbrut (elite), final boss Kronos, der alle verschlang (3 phases: Hel rings, Odin spears, Ares charge). Ending text; the true ending needs all 6 memories.
- Balance pass: difficulty stops growing once a god is due; boss HP Hel 18k, Fenrir 24k, Odin 20k, Persephone 16k, Ares 30k, Kronos 40k; later realms start gentler (REALM_STEP 160). `tests/balance_sim.gd [-- hero ...]` plays full bot runs and prints realm times, levels and boss HP.
- Evolutions: a maxed weapon plus its passive takes a divine form when a cursed chest pays out (curse = no evolution). Gungnir (Speer+Kraft), Blutaxt (Axt+Rausch), Thors Zorn (Blitz+Hast), Totenreigen (Kreis+Leben), Charons Lohn (Obolos+Gier), Fimbulwinter (Frost+Panzer), Odins Augen (Raben+Glück), Mjölnir (Hammer+Weite). The weapon offer names its partner.
- Abilities 50: 4 more weapons (Lokis Dolche, Muspelfeuer, Hels Sense, Poseidons Dreizack) with forms (Lokis Verrat, Surtrs Flamme, Ernte der Toten, Zorn des Meeres) and 14 one-time blessings in the level-up pool (max 4): Walhall revive, Blutdurst, Seelenbrand, Goldrausch, Berserkergang, Aegis, Prometheus, Midas, Fluchbrecher, Hermes, Kerberos, Athenes Eule, Fenrirs Fell, Iduns Garten.
- Heroes 5–8 wake with god memories: Diebin Ragna (Lokis Dolche, Hel), Schmied Brokk (Muspelfeuer, Fenrir), Totengräberin Mara (Hels Sense, Odin), Fischer Theron (Poseidons Dreizack, Persephone). Each has a fallen form.
- Path choice: after each god pick one of two unvisited realms (or go home). A run takes 4 realms, then Tartaros/Kronos; difficulty follows the stage, not the realm. The true ending needs all 6 memories across runs.
- Autosave: each realm entry saves the run (build, level, progress, route). The hub gate offers "Lauf fortsetzen"; a new run, death or victory clears it. Long panels scroll.
- Sound: `tools/make_sound.py` synthesizes 11 effects (WAV) and 4 music loops (OGG via ffmpeg: hub, Norse, Greek, boss). `Sound` node: rate-limited voice pool, crossfading music; hooks for kills, souls, coins, hurt, level-up, gods, slots, chests, curses, end.
- Options (Esc in hub and run): music and effect volume (audio buses), fullscreen, screen shake, controls list; in a run also pause and "Lauf aufgeben". Saved in `Save.options`.
- Online co-op (2–4 players, ENet, port 7777 UDP): hub gate → "Koop online: Spiel hosten/beitreten", lobby with hero choice. The host simulates; clients move their own hero and draw the host's sprite pools, effects and sounds from ZSTD snapshots (20/s, ~1.3 KB at 300 enemies). Each hero collects its own souls (XP), levels, gold and items; level-ups pause only alone, online the run keeps going; shrines and chests ask the hero who touched them, the others watch; the host picks the path. Downed heroes get up with half HP when a friend stands next to them for 3 s; the run ends when all are down. Co-op runs are not autosaved.
- Art and sound v2: `tools/make_art.py` renders every char-map sprite at 2x detail (Scale2x edges, top-left rim light, core shadow, grain, glowing eyes) and 64 px flagstone ground; the game shows it at half size (`GameData.ART_SCALE`), stretch mode `canvas_items` so the detail reaches the screen. `tools/make_sound.py` (32 kHz) layers effects (bells, horns, bone crunch) with convolution reverb; music loops have chord pads (i–VI–VII–v), bass, a varied motif and drums, with reverb folded around the loop seam. Enemies waddle and bob in the pool shader (phase per instance).
- Heroes v2: each hero has a wider stat spread, a passive that grows each level (`grow`: stat, per level, cap) and a second start weapon (`alt`). Hub gate → hero → hero hall: pick weapon and skin. Skins (Blutmond: 1000 kills with the hero, Götterglanz: a won run) are tracked in `Save.hero_stats`; loadout travels in the run meta, so co-op peers see each other's skins.
- Stage maps (`scripts/run/stage_map.gd`): every realm is a fixed walled arena (2400×2400) built from the realm index, so all co-op peers share it. 30 groves/rubble fields and 7 broken walls of the realm's obstacles (`GameData.OBSTACLE_RADIUS`) block heroes and enemies (grid lookup); 10 hazard pools (`GameData.HAZARDS`: poison, lava, ice, mist, fire) hurt or slow heroes; three landmarks (`GameData.LANDMARKS`): sacrifice altar with a cursed chest, Mimir's well (heals half once), dragon hoard (gold once).
- Graphics pass 2: 4-frame walk strips (`*_walk.png`, legs step in turn) for heroes, skins and every enemy (pool shader picks the frame per instance); ground decals per chunk (grass, bones, pebbles, skulls, tinted per realm); drifting world-space fog shader tinted by the realm light; death puffs with flung shards, glowing bolts, double rings; shared UI theme (`Hud.make_theme`: gold-framed panels, lit buttons, outlined text).
- Game feel: damage numbers and hit sparks (one per enemy flash, local only), hitstop when the hero is hit and when a god falls (solo), boss intro (solo): world pauses, camera glides to the god with the name in big letters.
- Inhalt: 6 neue Feinde (je Reich einer), Champion-Elites mit Goldaura (Nachbarn schneller, Truhe beim Tod), Arena-Events alle 75 s: Hordenwelle und verfluchter Kreis.
- Meta: Halle der Taten im Hub (12 Erfolge aus Heldenstatistik, Statistik-Seite), Skins Aschegrau (10 Läufe) und Nachtschatten (10 Götter).
- Komfort: Tasten neu belegen (Optionen, gespeichert, Konflikte tauschen), volle Controller-Steuerung per InputMap + Hinweise, Tutorial-Hinweise beim ersten Lauf.
- Welten: eigenes Wetter je Reich (Nebel, Glut, Schnee, Seelenlichter, Staub, Asche), eigene Bodendeko, flackernde Feuerschalen, 3 Heilquellen je Karte.
- Tiere + Geräusche: je Reich harmlose Tiere (Frosch, Krähe, Hase, Motte, Echse, Ratte), fliehen vor Helden; Reichsstimme alle 6–12 s (Quaken, Heulen, Wind, Flüstern, Adler, Grollen).
- Zweite Gefahr je Reich (jedes 3. Becken): Moorloch, Rauchfeld, Frosthauch, Seelenfluss, Geröll, Leere.
- Modi: Endlos (nach Kronos weiter), Tageslauf (fester Seed je Tag, Bestwert), Fluchstufen 0–10 (Sieg schaltet nächste frei, mehr Asche).
- Waffen: Artemis' Bogen, Gleipnir, Gaias Beben (+3 Entwicklungen), Altar der Wahl (Waffe A oder B).
- Händler: Charon zwischen den Reichen – Gold gegen volle Heilung oder Gaben.
- Bosse: zweite Phase je Gott unter halber Kraft (schneller, Zornsalven), Elite-Boss zur Hälfte jedes Reichs.
- Geschichte: Szene beim ersten Auftritt jedes Gottes, tiefe Erinnerungen beim zweiten Sieg (12 an der Stele).
- Geheimnisse: verborgene Kammern (schwache Rune am Boden) mit Schatz, die erste weckt Geheim-Held Loki (Gleipnir/Dolch).
- Koop: Schadenszahlen und Funken bei Mitspielern, Wahrzeichen-Zustand synchron (Quellen heilen schon vom Host).
- Steam setup: put the GodotSteam GDExtension in `addons/`, set `steam/app_id` in `project.godot`, create achievements `ACH_00`… (order of `GameData.ACHIEVEMENTS`) in Steamworks. Cloud save: Steam Auto-Cloud, root `LinuxHome`/`WinAppDataRoaming`, path `godot/app_userdata/Götterfall/save.json`. Without the addon, `Platform` does nothing.
- Steam (optional): Erfolge, Tages-Bestenliste, Cloud-Speicher über Auto-Cloud – aktiv mit GodotSteam + steam/app_id.
- Fix: Gleipnir zielt auf den nächsten Feind statt in Laufrichtung; Loki 80 Leben. Tests für Händler-Gabe und tiefe Erinnerung.
- Linux (Mint 21+): `GODOT=... tools/package_linux.sh` baut `build/Goetterfall-linux.tar.gz`; entpacken, `linux/install.sh` ausführen, Spiel im Menü.
- Gefühl: kein Pixel-Snap mehr (flüssige Bewegung), Tab/M: Karte, Pfeil zum Gott am Bildrand, Welt 1,5× größer, normale Truhen (1 Gabe) statt meist verfluchter, Seltenheiten (Gewöhnlich/Selten/Episch/Legendär) mit Farben und Gewicht.
- - Lesbarkeit: Helden und Gegner 1,6x groesser, mit hellem Umriss (Gegner warm, Held kalt).
- - Grafik: Draugr, Grabwolf, Sigrun (und ihre Varianten) neu in 32 px mit mehr Details.
- - Grafik: Ulf, Kassia, Nikos (und Brokk, Mara, Theron) neu in 32 px.
- - Koop: Boss-Pfeil und Karten-Punkt fuer den Gott jetzt auch beim Mitspieler.
- - Grafik: Troll-Elites (Troll, Aschetroll, Minotaurus, Titanenbrut, Frostriese, Zyklop) doppelt so detailliert.
- - Grafik: Rabe, Harpyie, Furie, Seelenfresser als echte Vogelform neu gezeichnet.
- - Grafik: Gorgonen-Statue mit Schlangenhaar und Sockel statt grauem Draugr.
- - Balance: 5 Flueche (Scharen, Eisen, Schwaeche, Gier, Blut), Verfluchte Truhe 37 % Fluch, halb so viele Events/Schreine, weniger Gold.
- - Weltenschmiede: nach jedem Gott 1 von 3 Schadens-Upgrades (Wucht, Raserei, Schaerfe, Flut, Weite); Gegner pro Welt und mit Spielzeit staerker.
- - Bestiarium: 12 neue Gegner (Skelette, Spinnen, Fledermaeuse, Ghule), je Welt 2 neue Arten.
- - Boss-Angriffe: Schockwellen, Bildschirmbeben, rote Warnspur vor Sprung-Angriffen, Runenkreis unter dem Gott, groessere pulsierende Geschosse.
- - Ahnenschrein (Halle): 12 Kraefte mit Stufen, Preis steigt mit jedem Kauf, volle Rueckerstattung.
- - Ahnenschrein: Nornenwuerfel (Neu wuerfeln) und Verzicht (Ueberspringen) fuer Level-Ups.
- - Startmenue: Titelbild mit Gold-Pixelschrift, Sternhimmel, Mond, Ruinen und Fackel-Tor.
- - God bosses redrawn: Hel is a native 48 px sprite (living queen / corpse halves, soul staff, crown); Odin and Kronos recolor it. Fenrir, Ares and Persephone now scale up the detailed 32 px hero/wolf art instead of the old 16 px base.
- - Fenrir, Ares and Persephone have their own 48 px figures (wolf with broken chain and rune scar; crested bronze war god with shield and spear; branch-crowned queen with pomegranate and vine), drawn with a shared Canvas helper in make_art.py.
- - Odin (winged helm, eyepatch, ravens, rune spear) and Kronos (clock ring halo, scythe, hourglass) have their own 48 px figures; no god boss is a recolor any more.
- - Boss name banner: a red, gold-framed ribbon shows the boss name in capitals with "Gott dieser Welt" or "Gefallener Held" for about 3 s (also in co-op); the bar label under the boss HP is red-gold with an outline.
- - Tests: the forge test fills every forge rank (no luck needed) and the Kronos finale keeps the hero alive for the killing blow, so test_core no longer fails at random.
- - Elite affixes: every champion rolls Flink (faster), Gepanzert (half damage taken) or Vampirisch (heals 4 %/s) and shows the name in gold above it; the mid-realm elite boss banner names its affix.
- - Co-op: elite affix names reach the other players (champion positions and affixes ride along in each host snapshot).
- - Two more elite affixes: Explosiv (death blast hurts heroes within 56 px, scales with realm damage) and Beschwörer (calls one plain beast of its kind every 4 s).
- - Figuren: Vektor-Rig (tools/rig.py) im Dungeon-Crawler-Stil, echte 4-Frame-Laufposen für Helden und Gegner
- - Lobby: Dungeon-Halle mit Ziegelwand, flackernden Fackeln, Teppich zum Tor, Feuerschalen, Gold-Schilder
- - Figuren: 64 px, 3/4-Ansicht nach den Vorlagen (Kettenhemd, Metall, Innenkonturen), Kamera 0.85
- Export: `export_presets.cfg` has Windows and Linux (x86_64, pck embedded). Builds: `godot --headless --path . --export-release Windows build/windows/Goetterfall.exe` (needs the 4.8 export templates).
