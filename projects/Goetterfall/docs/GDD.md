# Götterfall – Game Design (Arbeitstitel)

Pixel-Horror-Roguelite. Horde-Shooter, Glücksspiel, Dark Fantasy mit gefallenen Göttern.
Engine: **Godot 4.8** (GDScript, typed). Preisziel: ~5 €.

## Kernloop
1. **Hub** (Halle der Gefallenen): Meta-Upgrades mit *Götterasche*, Figur wählen, später Lobby hosten.
2. **Run** (30–60 Min): 6 Reiche, nach jedem Reich Wahl zwischen 2 Wegen. Nach jedem Reich wird automatisch gespeichert.
3. Gegner töten → Seelen (XP) → Level-up → **1 von 3** Upgrades wählen.
4. Am Ende jedes Reichs kommt ein **gefallener Gott** als Boss.
5. Tod oder Sieg → Götterasche → Hub.

## Welten (Reiche)
| # | Reich | Mythos | Gegner | Boss (gefallener Gott) |
|---|---|---|---|---|
| 1 | Nebelmoor von Niflheim | nordisch | Draugr, Grabwölfe | Hel, die Verlassene |
| 2 | Aschewald von Járnviðr | nordisch | Wolfsbrut, Trolle | Fenrirs Schatten |
| 3 | Gefrorenes Asgard | nordisch | Einherjar-Hüllen, Raben | Odin, der Einäugige Hohle |
| 4 | Asphodeloswiese | griechisch | Schatten, Harpyien | Persephone, die Welke |
| 5 | Ruinen des Olymp | griechisch | Minotauren, Gorgonen-Statuen | Ares, Zerbrochener Krieg |
| 6 | Tartaros | beide | Titanenbrut, Furien | Kronos (die Götter, die alle verschlang) |

Wege: Nach Reich 1/2/4/5 wählt man ein Nachbar-Reich. Das Ziel ist immer Tartaros, so ist jeder Run anders.

## Story (klein, in Häppchen)
Die Götter beider Welten sind gefallen. Kronos hat ihre Göttlichkeit verschlungen, nun verrotten sie als Monster.
Du bist ein Toter, den die Nornen zurückschicken. Jeder besiegte Gott schenkt eine Erinnerung (2–3 Sätze im Hub).
Hast du alle 6 Erinnerungen gesammelt, öffnet sich das wahre Ende.

## Figuren (4 zum Start, 8 später)
| Figur | Startwaffe | Eigene Fähigkeit |
|---|---|---|
| Walküre Sigrun | Seelenspeer (durchbohrt) | +10 % Tempo, Dash mit kurzer Unverwundbarkeit |
| Draugr-Jäger Ulf | Wurfaxt (Bogen) | Mehr Schaden gegen Untote |
| Orakel Kassia | Runenblitz (springt über) | Sieht Schrein-Ergebnisse 1 Sek. voraus |
| Grabräuber Nikos | Obolos-Münzen (Fächer) | Glück +25 %, Truhen billiger |

## Fähigkeiten (Ziel: 50+)
- **Waffen** (20): je 5 Stufen. **Evolution** = Waffe auf Max-Stufe + passendes Relikt → Gottwaffe.
- **Relikte/Passive** (20): Kraft, Hast, Weite, Gier, Leben, Glück, Rüstung, Tempo …
- **Göttersegen** (10+): seltene Upgrades von Schreinen und Bossen, z. B. „Mjölnirs Echo: jeder 10. Treffer ruft Blitz“.
- Seltenheiten: gewöhnlich / selten / episch / göttlich (mit Glück-Gewichtung).

## Glücksspiel
- **Opferschrein-Slots:** Du opferst Leben oder Gold, 3 Walzen drehen, dann gibt es Segen, Fluch oder Jackpot.
- **Verfluchte Truhen:** Ein Roulette entscheidet über 1, 3 oder 5 Items oder einen Fluch. Den Einsatz kannst du verdoppeln.
- **Nornen-Wette:** Vor einer Welle wettest du auf eine Bedingung (z. B. 60 s ohne Treffer). Gewinnst du, gibt es einen großen Bonus. Verlierst du, wird die Welle härter.

## Gimmick: „Gefallener Held“
Stirbt deine Figur, wird sie gespeichert (Figur, Waffen, Stufen, Reich).
Im nächsten Run taucht sie im selben Reich als **Mini-Boss** mit genau diesem Build auf.
Besiegst du sie, wählst du **1 Waffe oder Relikt** aus ihrem Build und bekommst es sofort.
Im späteren Koop jagen dich auch die gefallenen Helden deiner Mitspieler.

## Was den Spieler hält (Recherche)
- Kein Run ist umsonst: Götterasche gibt es immer, auch nach einer Niederlage.
- Es gibt immer ein sichtbares nächstes Ziel: Freischaltungen und Erinnerungen.
- Upgrades steigen stufenweise und kommen oft, dazu große Momente durch Evolutionen.
- Versteckte Kombis (Evolutionen) wollen entdeckt werden.
- Neues Material alle 15–30 Min: neues Reich, Boss, Schrein, Gefallener Held.
- „Knapp verloren“ führt zu „noch einmal“.

## Grafik
- Auflösung 640×360, ganzzahlig skaliert, Nearest-Filter.
- Dunkle Welt (CanvasModulate). Licht geht vom Spieler aus, Seelen und Geschosse leuchten.
- Pro Sprite höchstens 16 Farben, dunkle Umrisse, Licht an den Kanten.
- Später kommen gekaufte Dark-Fantasy-Pixel-Packs (itch.io). Bis dahin baut ein Skript Platzhalter (`tools/make_art.py`).

## Technik
- Gegner, Geschosse und Seelen sind **Daten-Arrays** und werden per MultiMesh gezeichnet. Treffer prüft ein Raster (Spatial Hash). Ziel: über 1.000 Gegner bei 60 FPS.
- Alle Inhalte (Fähigkeiten, Gegner, Figuren) liegen als Daten in `scripts/core/data.gd`.
- Koop später: Die Run-Logik ist pro Spieler-ID aufgebaut, Eingaben laufen über eine Schicht.
- Tests laufen headless: `godot --headless --path . -s tests/test_core.gd`.

## Meilensteine
1. **M1 Kernloop:** Bewegung, 1 Figur, Horde, Seelen, Level-up 1 aus 3, 8 Fähigkeiten, Timer, Tod.
2. **M2 Inhalt:** 4 Figuren, 20 Fähigkeiten, Boss Hel, Licht und Effekte.
3. **M3 Glücksspiel:** Schrein, Truhe, Nornen-Wette.
4. **M4 Meta:** Hub, Götterasche, Speichern, Gefallener Held.
5. **M5 Reiche:** 6 Reiche, Wege, Story, 50+ Fähigkeiten, Evolutionen.
6. **M6 Koop:** Online-Lobby (Steam).
