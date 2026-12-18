class_name GameData
## All content as data: characters, enemies, weapons, passives and the XP curve.
## Pure static lookups so tests and future co-op code can use them without a scene.

## bonus: Player.stats deltas applied on top of passives (the character's innate ability).
## Art is drawn at 2x detail and shown at half size, so world sizes stay in old pixels.
const ART_SCALE := 0.5
const CREATURE_SCALE := 0.8  # heroes and enemies drawn larger than props, so they read at a glance

## weapon / alt: the two start weapons (picked in the hub's hero hall). grow: [stat, per level, cap],
## the hero's passive that grows with every level. bonus: innate stat spread.
const CHARACTERS := {
	"sigrun": {
		"name": "Walküre Sigrun", "tex": "res://art/sigrun.png", "hp": 100.0, "weapon": "speer", "alt": "raben",
		"bonus": {"speed": 0.10, "luck": 0.05, "armor": 0.5}, "grow": ["speed", 0.01, 0.25],
		"perk": "+10 % Tempo, +5 % Glück, +0,5 Rüstung · Flügelschlag: +1 % Tempo je Stufe",
	},
	"ulf": {
		"name": "Berserker Ulf", "tex": "res://art/ulf.png", "hp": 140.0, "weapon": "axt", "alt": "hammer",
		"bonus": {"might": 0.10, "speed": -0.05, "armor": 1.0, "thorns": 2.0}, "grow": ["might", 0.015, 0.4],
		"perk": "+10 % Schaden, +1 Rüstung, Dornen, langsamer · Raserei: +1,5 % Schaden je Stufe",
	},
	"kassia": {
		"name": "Seherin Kassia", "tex": "res://art/kassia.png", "hp": 80.0, "weapon": "blitz", "alt": "frost",
		"bonus": {"cooldown": -0.10, "area": 0.10, "growth": 0.05}, "grow": ["cooldown", -0.008, -0.25],
		"perk": "-10 % Abklingzeit, +10 % Fläche, +5 % Seelen · Weitsicht: -0,8 % Abklingzeit je Stufe",
	},
	"nikos": {
		"name": "Fährmannssohn Nikos", "tex": "res://art/nikos.png", "hp": 100.0, "weapon": "obolos", "alt": "kreis",
		"bonus": {"luck": 0.10, "magnet": 0.30, "regen": 0.2}, "grow": ["luck", 0.01, 0.3],
		"perk": "+10 % Glück, +30 % Sammelradius, +0,2 Leben/s · Fährgeld: +1 % Glück je Stufe",
	},
	# Heroes 5-8 wake when the hub holds the memory of the named god.
	"ragna": {
		"name": "Diebin Ragna", "tex": "res://art/ragna.png", "hp": 90.0, "weapon": "dolch", "alt": "raben", "unlock": "hel",
		"bonus": {"speed": 0.15, "luck": 0.05, "amount": 1.0, "max_hp": -10.0}, "grow": ["magnet", 0.03, 0.8],
		"perk": "+15 % Tempo, +5 % Glück, +1 Geschoss, -10 Leben · Langfinger: +3 % Sammelradius je Stufe",
	},
	"brokk": {
		"name": "Schmied Brokk", "tex": "res://art/brokk.png", "hp": 120.0, "weapon": "feuer", "alt": "hammer", "unlock": "fenrir",
		"bonus": {"area": 0.15, "armor": 1.0, "speed": -0.05}, "grow": ["armor", 0.1, 3.0],
		"perk": "+15 % Fläche, +1 Rüstung, langsamer · Esse: +0,1 Rüstung je Stufe",
	},
	"mara": {
		"name": "Totengräberin Mara", "tex": "res://art/mara.png", "hp": 100.0, "weapon": "sense", "alt": "kreis", "unlock": "odin",
		"bonus": {"regen": 0.5, "growth": 0.10, "might": 0.05}, "grow": ["regen", 0.04, 1.5],
		"perk": "+0,5 Leben/s, +10 % Seelen, +5 % Schaden · Grabruhe: +0,04 Leben/s je Stufe",
	},
	"theron": {
		"name": "Fischer Theron", "tex": "res://art/theron.png", "hp": 110.0, "weapon": "dreizack", "alt": "frost", "unlock": "persephone",
		"bonus": {"might": 0.10, "magnet": 0.20, "area": 0.05}, "grow": ["area", 0.012, 0.35],
		"perk": "+10 % Schaden, +20 % Sammelradius, +5 % Fläche · Flut: +1,2 % Fläche je Stufe",
	},
	# Secret hero: wakes when a hidden chamber is found (memory "loki").
	"loki": {
		"name": "Trickster Loki", "tex": "res://art/loki.png", "hp": 85.0, "weapon": "kette", "alt": "dolch", "unlock": "loki",
		"bonus": {"luck": 0.20, "cooldown": -0.08, "speed": 0.10, "max_hp": -5.0}, "grow": ["luck", 0.01, 0.4],
		"perk": "+20 % Glück, -8 % Abklingzeit, +10 % Tempo, -5 Leben · Listig: +1 % Glück je Stufe",
	},
}

## Skins per hero, earned with that hero. need: Save.hero_stats key and amount ("" = always).
const SKINS := [
	{"name": "Standard", "suffix": "", "need": "", "n": 0},
	{"name": "Blutmond", "suffix": "_blut", "need": "kills", "n": 1000},
	{"name": "Götterglanz", "suffix": "_gold", "need": "wins", "n": 1},
	{"name": "Aschegrau", "suffix": "_asche", "need": "runs", "n": 10},
	{"name": "Nachtschatten", "suffix": "_nacht", "need": "gods", "n": 10},
]
const SKIN_NEED := {"kills": "%d/%d Feinde mit diesem Helden", "wins": "%d/%d Siege mit diesem Helden",
	"runs": "%d/%d Läufe mit diesem Helden", "gods": "%d/%d Götter mit diesem Helden besiegt"}
const HERO_STATS := ["kills", "wins", "runs", "gods", "champs", "best"]  # best: longest run in seconds
## Achievements are read from the summed hero stats, so they need no own save data.
const ACHIEVEMENTS := [
	{"name": "Erstes Blut", "desc": "Besiege 100 Feinde", "stat": "kills", "n": 100},
	{"name": "Schlächter", "desc": "Besiege 10000 Feinde", "stat": "kills", "n": 10000},
	{"name": "Seelenernte", "desc": "Besiege 100000 Feinde", "stat": "kills", "n": 100000},
	{"name": "Abstieg", "desc": "Beginne 5 Läufe", "stat": "runs", "n": 5},
	{"name": "Unermüdlich", "desc": "Beginne 50 Läufe", "stat": "runs", "n": 50},
	{"name": "Götterfall", "desc": "Besiege einen Gott", "stat": "gods", "n": 1},
	{"name": "Götterdämmerung", "desc": "Besiege 25 Götter", "stat": "gods", "n": 25},
	{"name": "Champion-Jäger", "desc": "Besiege 10 Champions", "stat": "champs", "n": 10},
	{"name": "Ausdauer", "desc": "Überlebe 20 Minuten in einem Lauf", "stat": "best", "n": 1200},
	{"name": "Weltenbrecher", "desc": "Gewinne einen Lauf", "stat": "wins", "n": 1},
	{"name": "Unsterblich", "desc": "Gewinne 10 Läufe", "stat": "wins", "n": 10},
	{"name": "Pantheon", "desc": "Gewinne mit 4 verschiedenen Helden", "stat": "hero_wins", "n": 4},
]


static func skin_tex(id: String, skin: int) -> String:
	return "res://art/%s%s.png" % [id, SKINS[clampi(skin, 0, SKINS.size() - 1)]["suffix"]]


## "" when the skin is earned, else what is still missing.
static func skin_lock(id: String, skin: int, hero_stats: Dictionary) -> String:
	var s: Dictionary = SKINS[skin]
	if s["need"] == "":
		return ""
	var have := int(hero_stats.get(id, {}).get(s["need"], 0))
	if have >= int(s["n"]):
		return ""
	return SKIN_NEED[s["need"]] % [have, int(s["n"])]


## The start weapon for a hero and pick (0 main, 1 alt).
static func start_weapon(id: String, pick: int) -> String:
	var c: Dictionary = CHARACTERS[id]
	return c["alt"] if pick == 1 else c["weapon"]


const CHARACTER_ORDER: Array[String] = ["sigrun", "ulf", "kassia", "nikos", "ragna", "brokk", "mara", "theron", "loki"]


## "" when the hero is free to pick, else the lock text.
static func hero_lock(id: String, memories: Array) -> String:
	var need: String = CHARACTERS[id].get("unlock", "")
	if need == "" or memories.has(need):
		return ""
	if need == "loki":
		return "Geheim: Irgendwo liegt eine verborgene Kammer …"
	for r: Dictionary in REALMS:
		if r["memory"] == need:
			return "Erwacht mit der Erinnerung an %s" % String(ENEMIES[r["boss"]]["name"]).get_slice(",", 0)
	push_error("GameData.hero_lock: unknown memory %s" % need)
	return "?"

## Enemy kinds by index (the horde stores ints). radius = hit circle in pixels.
const ENEMIES := [
	{"name": "Draugr", "tex": "res://art/draugr.png", "hp": 14.0, "speed": 30.0, "dmg": 8.0, "xp": 1, "radius": 6.0},
	{"name": "Grabwolf", "tex": "res://art/grabwolf.png", "hp": 9.0, "speed": 56.0, "dmg": 6.0, "xp": 1, "radius": 6.0},
	{"name": "Moortroll", "tex": "res://art/troll.png", "hp": 70.0, "speed": 22.0, "dmg": 16.0, "xp": 6, "radius": 11.0, "elite": true},
	{"name": "Hel, die Verlassene", "tex": "res://art/hel.png", "hp": 18000.0, "speed": 18.0, "dmg": 25.0, "xp": 50, "radius": 18.0},
	# Fallen heroes, one per character in CHARACTER_ORDER (index FALLEN_BASE + order index).
	{"name": "Gefallene Sigrun", "tex": "res://art/sigrun.png", "hp": 500.0, "speed": 48.0, "dmg": 18.0, "xp": 30, "radius": 7.0},
	{"name": "Gefallener Ulf", "tex": "res://art/ulf.png", "hp": 500.0, "speed": 48.0, "dmg": 18.0, "xp": 30, "radius": 7.0},
	{"name": "Gefallene Kassia", "tex": "res://art/kassia.png", "hp": 500.0, "speed": 48.0, "dmg": 18.0, "xp": 30, "radius": 7.0},
	{"name": "Gefallener Nikos", "tex": "res://art/nikos.png", "hp": 500.0, "speed": 48.0, "dmg": 18.0, "xp": 30, "radius": 7.0},
	# Realm 2: Járnviðr
	{"name": "Wolfsbrut", "tex": "res://art/wolfsbrut.png", "hp": 16.0, "speed": 62.0, "dmg": 9.0, "xp": 2, "radius": 6.0},
	{"name": "Aschetroll", "tex": "res://art/aschetroll.png", "hp": 140.0, "speed": 24.0, "dmg": 22.0, "xp": 10, "radius": 11.0, "elite": true},
	{"name": "Fenrirs Schatten", "tex": "res://art/fenrir.png", "hp": 24000.0, "speed": 30.0, "dmg": 30.0, "xp": 80, "radius": 16.0},
	# Realm 3: Asgard
	{"name": "Einherjar-Hülle", "tex": "res://art/einherjar.png", "hp": 60.0, "speed": 26.0, "dmg": 14.0, "xp": 3, "radius": 6.0},
	{"name": "Totenrabe", "tex": "res://art/raven.png", "hp": 10.0, "speed": 78.0, "dmg": 7.0, "xp": 1, "radius": 4.0},
	{"name": "Odin, der Einäugige Hohle", "tex": "res://art/odin.png", "hp": 20000.0, "speed": 20.0, "dmg": 30.0, "xp": 100, "radius": 18.0},
	# Realm 4: Asphodelos
	{"name": "Schatten", "tex": "res://art/schatten.png", "hp": 40.0, "speed": 40.0, "dmg": 12.0, "xp": 2, "radius": 6.0},
	{"name": "Harpyie", "tex": "res://art/harpyie.png", "hp": 28.0, "speed": 70.0, "dmg": 12.0, "xp": 2, "radius": 7.0},
	{"name": "Persephone, die Welke", "tex": "res://art/persephone.png", "hp": 16000.0, "speed": 16.0, "dmg": 32.0, "xp": 120, "radius": 18.0},
	# Realm 5: Olympus
	{"name": "Minotaurus", "tex": "res://art/minotaur.png", "hp": 260.0, "speed": 40.0, "dmg": 26.0, "xp": 12, "radius": 11.0, "elite": true},
	{"name": "Gorgonen-Statue", "tex": "res://art/gorgone.png", "hp": 110.0, "speed": 14.0, "dmg": 20.0, "xp": 4, "radius": 6.0},
	{"name": "Ares, Zerbrochener Krieg", "tex": "res://art/ares.png", "hp": 30000.0, "speed": 26.0, "dmg": 36.0, "xp": 140, "radius": 18.0},
	# Realm 6: Tartaros
	{"name": "Titanenbrut", "tex": "res://art/titanenbrut.png", "hp": 420.0, "speed": 30.0, "dmg": 30.0, "xp": 16, "radius": 11.0, "elite": true},
	{"name": "Furie", "tex": "res://art/furie.png", "hp": 50.0, "speed": 84.0, "dmg": 16.0, "xp": 3, "radius": 7.0},
	{"name": "Kronos, der alle verschlang", "tex": "res://art/kronos.png", "hp": 40000.0, "speed": 22.0, "dmg": 40.0, "xp": 200, "radius": 18.0},
	# Fallen heroes 5-8 (FALLEN_BASE_2 + order index - 4).
	{"name": "Gefallene Ragna", "tex": "res://art/ragna.png", "hp": 500.0, "speed": 48.0, "dmg": 18.0, "xp": 30, "radius": 7.0},
	{"name": "Gefallener Brokk", "tex": "res://art/brokk.png", "hp": 500.0, "speed": 48.0, "dmg": 18.0, "xp": 30, "radius": 7.0},
	{"name": "Gefallene Mara", "tex": "res://art/mara.png", "hp": 500.0, "speed": 48.0, "dmg": 18.0, "xp": 30, "radius": 7.0},
	{"name": "Gefallener Theron", "tex": "res://art/theron.png", "hp": 500.0, "speed": 48.0, "dmg": 18.0, "xp": 30, "radius": 7.0},
	# One more kind per realm (MOORGHOST + realm index).
	{"name": "Moorgeist", "tex": "res://art/moorgeist.png", "hp": 20.0, "speed": 50.0, "dmg": 8.0, "xp": 2, "radius": 6.0},
	{"name": "Glutwolf", "tex": "res://art/glutwolf.png", "hp": 30.0, "speed": 70.0, "dmg": 11.0, "xp": 2, "radius": 6.0},
	{"name": "Frostriese", "tex": "res://art/frostriese.png", "hp": 220.0, "speed": 20.0, "dmg": 24.0, "xp": 10, "radius": 11.0, "elite": true},
	{"name": "Seelenfresser", "tex": "res://art/seelenfresser.png", "hp": 36.0, "speed": 76.0, "dmg": 12.0, "xp": 2, "radius": 5.0},
	{"name": "Zyklop", "tex": "res://art/zyklop.png", "hp": 380.0, "speed": 28.0, "dmg": 30.0, "xp": 14, "radius": 11.0, "elite": true},
	{"name": "Lavageist", "tex": "res://art/lavageist.png", "hp": 90.0, "speed": 46.0, "dmg": 20.0, "xp": 3, "radius": 6.0},
	{"name": "Gefallener Loki", "tex": "res://art/loki.png", "hp": 500.0, "speed": 48.0, "dmg": 18.0, "xp": 30, "radius": 7.0},
	# Bestiary 2 (index BESTIARY + n): two new kinds per realm.
	{"name": "Knochenkrieger", "tex": "res://art/skelett.png", "hp": 22.0, "speed": 34.0, "dmg": 9.0, "xp": 1, "radius": 6.0},
	{"name": "Grabspinne", "tex": "res://art/grabspinne.png", "hp": 10.0, "speed": 64.0, "dmg": 6.0, "xp": 1, "radius": 6.0},
	{"name": "Aschefledermaus", "tex": "res://art/fledermaus.png", "hp": 12.0, "speed": 86.0, "dmg": 7.0, "xp": 1, "radius": 5.0},
	{"name": "Glutspinne", "tex": "res://art/glutspinne.png", "hp": 26.0, "speed": 66.0, "dmg": 10.0, "xp": 2, "radius": 6.0},
	{"name": "Frostskelett", "tex": "res://art/frostskelett.png", "hp": 50.0, "speed": 30.0, "dmg": 13.0, "xp": 2, "radius": 6.0},
	{"name": "Eisfledermaus", "tex": "res://art/eisfledermaus.png", "hp": 18.0, "speed": 90.0, "dmg": 9.0, "xp": 1, "radius": 5.0},
	{"name": "Ghul", "tex": "res://art/ghul.png", "hp": 70.0, "speed": 36.0, "dmg": 15.0, "xp": 3, "radius": 7.0},
	{"name": "Seelenspinne", "tex": "res://art/seelenspinne.png", "hp": 34.0, "speed": 72.0, "dmg": 12.0, "xp": 2, "radius": 6.0},
	{"name": "Bronzekrieger", "tex": "res://art/bronzekrieger.png", "hp": 120.0, "speed": 32.0, "dmg": 20.0, "xp": 4, "radius": 6.0},
	{"name": "Steinghul", "tex": "res://art/steinghul.png", "hp": 150.0, "speed": 30.0, "dmg": 22.0, "xp": 4, "radius": 7.0},
	{"name": "Höllenspinne", "tex": "res://art/hoellenspinne.png", "hp": 70.0, "speed": 80.0, "dmg": 16.0, "xp": 3, "radius": 6.0},
	{"name": "Tartarosghul", "tex": "res://art/tartarosghul.png", "hp": 200.0, "speed": 38.0, "dmg": 26.0, "xp": 5, "radius": 7.0},
]
const DRAUGR := 0
const WOLF := 1
const TROLL := 2
const HEL := 3
const FALLEN_BASE := 4
const FALLEN_BASE_2 := 23
const FALLEN_LOKI := 33
const WOLFBROOD := 8
const ASHTROLL := 9
const FENRIR := 10
const EINHERJAR := 11
const DEAD_RAVEN := 12
const ODIN := 13
const SHADE := 14
const HARPY := 15
const PERSEPHONE := 16
const MINOTAUR := 17
const GORGON := 18
const ARES := 19
const TITANSPAWN := 20
const FURY := 21
const KRONOS := 22
const MOORGHOST := 27  # +1 per realm, see the end of ENEMIES
const BESTIARY := 34  # two new kinds per realm: BESTIARY + 2 * realm (+1)

## Realms in run order. waves: [unlock seconds, enemy kind, weight]. pattern: boss attack style.
## Stage maps (StageMap): obstacle art -> collision radius in world px, hazards, landmarks.
const OBSTACLE_RADIUS := {"pillar": 9.0, "deadtree": 7.0, "ashtree": 7.0, "rock": 14.0, "graverock": 14.0,
	"obsidian": 14.0, "column": 9.0, "crystal": 11.0, "brazier": 6.0}
## Ambient particles per realm: color, fall direction, speed, count, pixel size, soft (big blurred puffs).
const WEATHER := {
	"mist": {"color": Color(0.7, 0.8, 0.9, 0.12), "dir": Vector2(1, 0.1), "speed": 8.0, "amount": 24, "size": 1.6, "soft": true},
	"embers": {"color": Color(1.0, 0.5, 0.15, 0.9), "dir": Vector2(0.2, -1), "speed": 22.0, "amount": 80, "size": 2.0, "soft": false},
	"snow": {"color": Color(0.95, 0.97, 1.0, 0.85), "dir": Vector2(-0.3, 1), "speed": 26.0, "amount": 160, "size": 3.0, "soft": false},
	"motes": {"color": Color(0.8, 1.0, 0.7, 0.7), "dir": Vector2(0.1, -0.4), "speed": 6.0, "amount": 60, "size": 2.0, "soft": false},
	"dust": {"color": Color(0.95, 0.85, 0.65, 0.35), "dir": Vector2(1, 0.15), "speed": 30.0, "amount": 90, "size": 2.0, "soft": false},
	"ash": {"color": Color(0.6, 0.55, 0.6, 0.7), "dir": Vector2(0.15, 1), "speed": 14.0, "amount": 110, "size": 2.5, "soft": false},
}
const MODES := {"normal": "Normal", "endless": "Endlos", "daily": "Tageslauf"}
const CURSE_MAX := 10
## Per curse level: enemy life, spawn rate, contact damage, ash.
const CURSE_STEP := {"hp": 0.15, "rate": 0.06, "dmg": 0.1, "ash": 0.1}
const SPRING_HEAL := 4.0  # hp per second in a healing spring
## dps: damage per second to heroes standing in it; slow: share of move speed lost.
const HAZARDS := {
	"poison": {"name": "Giftsumpf", "color": Color(0.35, 0.8, 0.3, 0.35), "dps": 5.0, "slow": 0.15},
	"lava": {"name": "Glut", "color": Color(1.0, 0.4, 0.1, 0.45), "dps": 9.0, "slow": 0.0},
	"ice": {"name": "Glatteis", "color": Color(0.6, 0.85, 1.0, 0.35), "dps": 0.0, "slow": 0.45},
	"mist": {"name": "Lethe-Nebel", "color": Color(0.75, 0.75, 0.9, 0.3), "dps": 2.0, "slow": 0.3},
	"fire": {"name": "Heiliges Feuer", "color": Color(1.0, 0.75, 0.3, 0.4), "dps": 7.0, "slow": 0.0},
	"bog": {"name": "Moorloch", "color": Color(0.3, 0.25, 0.18, 0.55), "dps": 0.0, "slow": 0.4},
	"smoke": {"name": "Rauchfeld", "color": Color(0.25, 0.22, 0.22, 0.5), "dps": 3.0, "slow": 0.2},
	"frost": {"name": "Frosthauch", "color": Color(0.85, 0.95, 1.0, 0.3), "dps": 3.0, "slow": 0.25},
	"styx": {"name": "Seelenfluss", "color": Color(0.3, 0.55, 0.5, 0.45), "dps": 4.0, "slow": 0.2},
	"rubble": {"name": "Geröll", "color": Color(0.6, 0.52, 0.42, 0.45), "dps": 0.0, "slow": 0.35},
	"void": {"name": "Leere", "color": Color(0.15, 0.05, 0.25, 0.6), "dps": 5.0, "slow": 0.3},
}
## Landmarks, one of each per stage. altar: a cursed chest; well: heal; hoard: gold.
const LANDMARKS := {
	"altar": {"name": "Opferaltar", "tex": "res://art/altar.png", "light": Color(1.0, 0.5, 0.2)},
	"well": {"name": "Mimirs Brunnen", "tex": "res://art/well.png", "light": Color(0.5, 0.8, 1.0), "heal": 0.5},
	"hoard": {"name": "Drachenhort", "tex": "res://art/hoard.png", "light": Color(1.0, 0.85, 0.4), "gold": 30},
}

const REALMS := [
	{
		"name": "Nebelmoor von Niflheim", "dark": Color(0.3, 0.25, 0.38), "ground": Color(1, 1, 1), "light": Color(0.45, 0.65, 1.0),
		"waves": [[0.0, DRAUGR, 0.65], [60.0, WOLF, 0.28], [120.0, TROLL, 0.07], [45.0, MOORGHOST + 0, 0.25], [90.0, BESTIARY + 0, 0.3], [180.0, BESTIARY + 1, 0.25]],
		"boss": HEL, "summon": DRAUGR, "pattern": "rings", "memory": "hel",
		"map": {"obstacles": ["pillar", "deadtree"], "hazard2": "bog", "hazard": "poison", "decals": ["mushroom", "reeds", "grass", "bones"], "weather": "mist", "critter": "frog", "ambience": "frog"},
	},
	{
		"name": "Aschewald von Járnviðr", "dark": Color(0.4, 0.25, 0.2), "ground": Color(1.0, 0.72, 0.6), "light": Color(1.0, 0.55, 0.3),
		"waves": [[0.0, WOLFBROOD, 0.6], [0.0, WOLF, 0.3], [90.0, ASHTROLL, 0.1], [60.0, MOORGHOST + 1, 0.25], [60.0, BESTIARY + 2, 0.3], [150.0, BESTIARY + 3, 0.25]],
		"boss": FENRIR, "summon": WOLFBROOD, "pattern": "dash", "memory": "fenrir",
		"map": {"obstacles": ["ashtree", "rock"], "hazard2": "smoke", "hazard": "lava", "decals": ["embers", "embers", "pebbles", "bones"], "weather": "embers", "critter": "crow", "ambience": "howl"},
	},
	{
		"name": "Gefrorenes Asgard", "dark": Color(0.24, 0.3, 0.44), "ground": Color(0.8, 0.9, 1.0), "light": Color(0.7, 0.9, 1.0),
		"waves": [[0.0, EINHERJAR, 0.45], [0.0, DEAD_RAVEN, 0.45], [120.0, TROLL, 0.1], [80.0, MOORGHOST + 2, 0.08], [60.0, BESTIARY + 4, 0.3], [150.0, BESTIARY + 5, 0.3]],
		"boss": ODIN, "summon": DEAD_RAVEN, "pattern": "spear", "memory": "odin",
		"map": {"obstacles": ["crystal", "pillar"], "hazard2": "frost", "hazard": "ice", "decals": ["snowdrift", "snowdrift", "pebbles", "skulls"], "weather": "snow", "critter": "hare", "ambience": "wind"},
	},
	{
		"name": "Asphodeloswiese", "dark": Color(0.3, 0.32, 0.26), "ground": Color(0.85, 0.95, 0.8), "light": Color(0.85, 1.0, 0.7),
		"waves": [[0.0, SHADE, 0.6], [45.0, HARPY, 0.3], [150.0, EINHERJAR, 0.1], [30.0, MOORGHOST + 3, 0.25], [90.0, BESTIARY + 6, 0.2], [150.0, BESTIARY + 7, 0.3]],
		"boss": PERSEPHONE, "summon": SHADE, "pattern": "bloom", "memory": "persephone",
		"map": {"obstacles": ["graverock", "deadtree"], "hazard2": "styx", "hazard": "mist", "decals": ["asphodel", "asphodel", "grass", "skulls"], "weather": "motes", "critter": "moth", "ambience": "whisper"},
	},
	{
		"name": "Ruinen des Olymp", "dark": Color(0.36, 0.3, 0.26), "ground": Color(1.0, 0.92, 0.8), "light": Color(1.0, 0.85, 0.5),
		"waves": [[0.0, GORGON, 0.5], [0.0, HARPY, 0.35], [60.0, MINOTAUR, 0.15], [90.0, MOORGHOST + 4, 0.1], [60.0, BESTIARY + 8, 0.25], [180.0, BESTIARY + 9, 0.2]],
		"boss": ARES, "summon": MINOTAUR, "pattern": "war", "memory": "ares",
		"map": {"obstacles": ["column", "rock"], "hazard2": "rubble", "hazard": "fire", "decals": ["shards", "pebbles", "grass", "bones"], "weather": "dust", "critter": "lizard", "ambience": "eagle"},
	},
	{
		"name": "Tartaros", "dark": Color(0.26, 0.18, 0.3), "ground": Color(0.75, 0.6, 0.85), "light": Color(1.0, 0.75, 0.3),
		"waves": [[0.0, FURY, 0.45], [0.0, SHADE, 0.35], [30.0, TITANSPAWN, 0.12], [120.0, DRAUGR, 0.08], [60.0, MOORGHOST + 5, 0.25], [60.0, BESTIARY + 10, 0.3], [150.0, BESTIARY + 11, 0.2]],
		"boss": KRONOS, "summon": TITANSPAWN, "pattern": "kronos", "memory": "kronos",
		"map": {"obstacles": ["obsidian", "column"], "hazard2": "void", "hazard": "lava", "decals": ["chains", "brimstone", "skulls", "bones"], "weather": "ash", "critter": "rat", "ambience": "rumble"},
	},
]

## Shown when Kronos falls; the true ending needs every god's memory.
const ENDING := "Kronos fällt. Die Götter bleiben tot – aber ihr Hunger endet mit ihm."
const TRUE_ENDING := "Kronos fällt, und die sechs Erinnerungen fügen sich: Du warst sein erstes Opfer. Die Nornen schickten dich, damit der Verschlungene sich selbst verschlingt. Der Kreis bricht."


static func fallen_kind(character_id: String) -> int:
	var i := CHARACTER_ORDER.find(character_id)
	if i < 4:
		return FALLEN_BASE + i
	return FALLEN_BASE_2 + i - 4 if i < 8 else FALLEN_LOKI

const WEAPONS := {
	"speer": {"name": "Seelenspeer", "desc": "Wirft Speere auf den nächsten Feind. Durchbohrt.", "max": 5},
	"axt": {"name": "Wurfaxt", "desc": "Äxte fliegen im Bogen und treffen alles auf dem Weg.", "max": 5},
	"blitz": {"name": "Runenblitz", "desc": "Blitz springt von Feind zu Feind.", "max": 5},
	"kreis": {"name": "Seelenkreis", "desc": "Schädel kreisen um dich.", "max": 5},
	"obolos": {"name": "Obolos", "desc": "Fächer aus Fährmünzen in Laufrichtung.", "max": 5},
	"frost": {"name": "Niflheims Atem", "desc": "Eiswelle um dich, stößt Feinde weg.", "max": 5},
	"raben": {"name": "Huginn & Muninn", "desc": "Raben suchen sich ihr Ziel.", "max": 5},
	"hammer": {"name": "Donnerhammer", "desc": "Hammer fliegt hinaus und kehrt zurück.", "max": 5},
	"dolch": {"name": "Lokis Dolche", "desc": "Schnelle Dolche nach vorn und hinten.", "max": 5},
	"feuer": {"name": "Muspelfeuer", "desc": "Feuer bricht unter einem Feind aus.", "max": 5},
	"sense": {"name": "Hels Sense", "desc": "Weiter Hieb in Laufrichtung.", "max": 5},
	"dreizack": {"name": "Poseidons Dreizack", "desc": "Drei Zacken, die alles durchbohren.", "max": 5},
	"bogen": {"name": "Artemis' Bogen", "desc": "Pfeile auf verschiedene Feinde in Reichweite.", "max": 5},
	"kette": {"name": "Gleipnir", "desc": "Die Fessel schlägt weit nach dem nächsten Feind.", "max": 5},
	"beben": {"name": "Gaias Beben", "desc": "Eine Bebenwelle trifft den Ring um dich.", "max": 5},
}

## One-time divine blessings in the level-up pool. bonus: stats; the rest are hooks in the run.
const BLESSINGS := {
	"valhall": {"name": "Ruf Walhalls", "desc": "Einmal: Tod abwenden, halbes Leben."},
	"blutdurst": {"name": "Blutdurst", "desc": "+4 Leben je 20 Seelen."},
	"seelenbrand": {"name": "Seelenbrand", "desc": "Feinde platzen oft beim Tod."},
	"goldrausch": {"name": "Goldrausch", "desc": "Doppeltes Gold."},
	"berserker": {"name": "Berserkergang", "desc": "+40 % Schaden unter halbem Leben."},
	"aegis": {"name": "Athenes Aegis", "desc": "Blockt alle 15 s einen Treffer."},
	"prometheus": {"name": "Prometheus' Funke", "desc": "Kritische Treffer x3 statt x2."},
	"midas": {"name": "Midas' Hand", "desc": "Truhen geben +1 Gabe."},
	"fluchbrecher": {"name": "Fluchbrecher", "desc": "Flüche halten nur halb so lang."},
	"hermes": {"name": "Hermes' Sandalen", "desc": "+25 % Tempo, +25 % Sammelradius", "bonus": {"speed": 0.25, "magnet": 0.25}},
	"kerberos": {"name": "Kerberos", "desc": "+1 Geschoss, -10 % Schaden", "bonus": {"amount": 1.0, "might": -0.1}},
	"athene": {"name": "Athenes Eule", "desc": "+25 % Seelen, +5 % Glück", "bonus": {"growth": 0.25, "luck": 0.05}},
	"fenrirfell": {"name": "Fenrirs Fell", "desc": "+3 Rüstung, -10 % Tempo", "bonus": {"armor": 3.0, "speed": -0.1}},
	"idun": {"name": "Iduns Garten", "desc": "+30 max. Leben, +0,5 Leben/s", "bonus": {"max_hp": 30.0, "regen": 0.5}},
}

## stat: key in Player.stats; per: added per level (multipliers are fractions).
## World forge: picked once per realm crossing, outside the passive cap; enemies grow to match.
const FORGE := {
	"wucht": {"name": "Weltenwucht", "desc": "+20 % Schaden", "max": 6, "stat": "might", "per": 0.20},
	"raserei": {"name": "Weltenraserei", "desc": "-8 % Abklingzeit", "max": 5, "stat": "cooldown", "per": -0.08},
	"schaerfe": {"name": "Weltenschärfe", "desc": "+8 % kritische Treffer", "max": 5, "stat": "luck", "per": 0.08},
	"flut": {"name": "Weltenflut", "desc": "+1 Geschoss", "max": 2, "stat": "amount", "per": 1.0},
	"weite": {"name": "Weltenweite", "desc": "+15 % Fläche", "max": 5, "stat": "area", "per": 0.15},
}

const PASSIVES := {
	"kraft": {"name": "Kraft", "desc": "+12 % Schaden", "max": 5, "stat": "might", "per": 0.12},
	"hast": {"name": "Hast", "desc": "-8 % Abklingzeit", "max": 5, "stat": "cooldown", "per": -0.08},
	"weite": {"name": "Weite", "desc": "+12 % Fläche", "max": 5, "stat": "area", "per": 0.12},
	"gier": {"name": "Seelengier", "desc": "+35 % Sammelradius", "max": 5, "stat": "magnet", "per": 0.35},
	"leben": {"name": "Herz des Jötunn", "desc": "+20 max. Leben", "max": 5, "stat": "max_hp", "per": 20.0},
	"tempo": {"name": "Sleipnirs Huf", "desc": "+8 % Tempo", "max": 5, "stat": "speed", "per": 0.08},
	"menge": {"name": "Hydras Köpfe", "desc": "+1 Geschoss", "max": 2, "stat": "amount", "per": 1.0},
	"glueck": {"name": "Faden der Nornen", "desc": "+8 % Glück (kritische Treffer)", "max": 5, "stat": "luck", "per": 0.08},
	"panzer": {"name": "Schuppenpanzer", "desc": "-1 Schaden pro Treffer", "max": 5, "stat": "armor", "per": 1.0},
	"apfel": {"name": "Iduns Apfel", "desc": "+0,4 Leben pro Sekunde", "max": 5, "stat": "regen", "per": 0.4},
	"dornen": {"name": "Dornenhaut", "desc": "Angreifer erleiden 15 Schaden", "max": 5, "stat": "thorns", "per": 15.0},
	"rausch": {"name": "Seelenrausch", "desc": "+10 % Seelen", "max": 5, "stat": "growth", "per": 0.10},
}

## Rune tree in the hub, bought with god ash. Three branches; each node needs the one above it.
const RUNES := {
	"k1": {"branch": 0, "name": "Tyrs Rune", "desc": "+8 % Schaden", "cost": 20, "bonus": {"might": 0.08}},
	"k2": {"branch": 0, "name": "Kriegsrune", "desc": "-6 % Abklingzeit", "cost": 45, "requires": "k1", "bonus": {"cooldown": -0.06}},
	"k3": {"branch": 0, "name": "Ares' Zorn", "desc": "+10 % Fläche", "cost": 90, "requires": "k2", "bonus": {"area": 0.10}},
	"k4": {"branch": 0, "name": "Hydras Blut", "desc": "+1 Geschoss", "cost": 200, "requires": "k3", "bonus": {"amount": 1.0}},
	"g1": {"branch": 1, "name": "Nornenfaden", "desc": "+5 % Glück", "cost": 20, "bonus": {"luck": 0.05}},
	"g2": {"branch": 1, "name": "Gier des Fafnir", "desc": "+25 % Sammelradius", "cost": 45, "requires": "g1", "bonus": {"magnet": 0.25}},
	"g3": {"branch": 1, "name": "Mimirs Brunnen", "desc": "+10 % Seelen", "cost": 90, "requires": "g2", "bonus": {"growth": 0.10}},
	"g4": {"branch": 1, "name": "Goldener Obolos", "desc": "Start mit 40 Gold", "cost": 160, "requires": "g3", "bonus": {"gold": 40.0}},
	"u1": {"branch": 2, "name": "Eschenrinde", "desc": "+20 max. Leben", "cost": 20, "bonus": {"max_hp": 20.0}},
	"u2": {"branch": 2, "name": "Iduns Kern", "desc": "+0,3 Leben pro Sekunde", "cost": 45, "requires": "u1", "bonus": {"regen": 0.3}},
	"u3": {"branch": 2, "name": "Schildmaid", "desc": "+1 Rüstung", "cost": 90, "requires": "u2", "bonus": {"armor": 1.0}},
	"u4": {"branch": 2, "name": "Sleipnirs Erbe", "desc": "+10 % Tempo", "cost": 160, "requires": "u3", "bonus": {"speed": 0.10}},
}
const RUNE_BRANCHES: Array[String] = ["Kraft", "Glück", "Überleben"]

## Ahnenschrein: ranked power-ups bought with ash (Vampire Survivors style). Price of the next rank:
## base * (rank + 1) * (1 + POWER_TAX * all ranks bought). Fully refundable.
const POWER_TAX := 0.1
const POWERS := {
	"macht": {"name": "Macht", "desc": "+5 % Schaden", "max": 5, "base": 40, "stat": "might", "per": 0.05},
	"panzer": {"name": "Panzer", "desc": "+1 Rüstung", "max": 3, "base": 60, "stat": "armor", "per": 1.0},
	"leben": {"name": "Lebenskraft", "desc": "+10 max. Leben", "max": 3, "base": 40, "stat": "max_hp", "per": 10.0},
	"erholung": {"name": "Erholung", "desc": "+0,1 Leben pro Sekunde", "max": 5, "base": 40, "stat": "regen", "per": 0.1},
	"hast": {"name": "Eile", "desc": "-2,5 % Abklingzeit", "max": 2, "base": 220, "stat": "cooldown", "per": -0.025},
	"weite": {"name": "Weite", "desc": "+5 % Fläche", "max": 2, "base": 90, "stat": "area", "per": 0.05},
	"tempo": {"name": "Schritt", "desc": "+5 % Tempo", "max": 2, "base": 70, "stat": "speed", "per": 0.05},
	"menge": {"name": "Vielzahl", "desc": "+1 Geschoss", "max": 1, "base": 1200, "stat": "amount", "per": 1.0},
	"magnet": {"name": "Anziehung", "desc": "+25 % Sammelradius", "max": 2, "base": 40, "stat": "magnet", "per": 0.25},
	"glueck": {"name": "Glück", "desc": "+3 % kritische Treffer", "max": 3, "base": 90, "stat": "luck", "per": 0.03},
	"wachstum": {"name": "Wachstum", "desc": "+3 % Seelen", "max": 5, "base": 60, "stat": "growth", "per": 0.03},
	"dornen": {"name": "Dornen", "desc": "Angreifer erleiden 5 Schaden", "max": 3, "base": 50, "stat": "thorns", "per": 5.0},
	"wuerfel": {"name": "Nornenwürfel", "desc": "+1 Neu würfeln pro Lauf", "max": 5, "base": 80, "stat": "reroll", "per": 1.0},
	"verzicht": {"name": "Verzicht", "desc": "+1 Überspringen pro Lauf", "max": 3, "base": 60, "stat": "skip", "per": 1.0},
}

## A memory per defeated god, shown on the steles in the hub (story in small pieces).
const MEMORIES := {
	"persephone": "Persephone: »Sechs Kerne aß ich, sechs Monde blieb ich. Kronos aß die Jahreszeiten selbst. Seitdem blüht hier nur noch, was schon tot ist.«",
	"ares": "Ares: »Ich war der Krieg, den niemand gewinnt. Kronos hat ihn gewonnen. Wer siegt, frisst – merk dir das, wenn du vor ihm stehst.«",
	"kronos": "Kronos: »Ich aß meine Kinder, damit keines mich stürzt. Ich aß die Götter, damit keiner mich richtet. Nur dich vergaß ich zu essen.«",
	"odin": "Odin: »Ich gab ein Auge für Weisheit und Kronos nahm mir den Rest. Nur eines weiß ich noch: Die Nornen lügen nie – sie verschweigen.«",
	"fenrir": "Fenrir: »Sie banden mich mit Lügen, dann fraß Kronos die Kette und mich. Ich jage noch immer – nur weiß ich nicht mehr, wen.«",
	"hel": "Hel: »Ich hütete die Toten, bis Kronos mir die Hälfte meines Gesichts nahm. Die andere Hälfte erinnert sich an dich.«",
	"loki": "Loki: »Eine Kammer, die keiner baute, ein Gott, den keiner aß. Kronos fand mich nie – ich war zu beschäftigt, ihn zu bestehlen.«",
	# Deep memories: a god beaten a second time remembers more.
	"hel2": "Hel, tiefer: »Du standest schon einmal an meinem Tor. Damals warst du kein Held – du warst ein Kind in Kronos' Hand.«",
	"fenrir2": "Fenrir, tiefer: »In Kronos' Bauch roch ich dich. Du warst vor mir dort. Du bist der Grund, warum er Hunger bekam.«",
	"odin2": "Odin, tiefer: »Die Nornen webten dich aus dem Faden, den Kronos verschluckte. Du bist sein Ende, gesponnen aus seinem Anfang.«",
	"persephone2": "Persephone, tiefer: »Der siebte Kern war für dich bestimmt. Ich aß ihn nicht. Darum kannst du zurückkehren, wo andere bleiben.«",
	"ares2": "Ares, tiefer: »Jeder Krieg braucht einen, der sich erinnert. Du vergisst und kehrst wieder – das ist deine Waffe, nicht dein Fluch.«",
	"kronos2": "Kronos, tiefer: »Fällst du mich noch einmal, beginnt die Zeit von vorn. Und wieder werde ich hungrig sein. Und wieder wirst du kommen.«",
}

## The god speaks when it rises for the first time (until its memory is won).
const STORY := {
	"hel": "Der Boden reißt. Halb Leben, halb Fäulnis steigt Hel herauf.\n»Noch einer, der glaubt, die Toten gehörten ihm. Komm – ich zeige dir, wem sie gehören.«",
	"fenrir": "Ketten klirren im Dunkel, dann nur noch Atem.\n»Ich rieche den Gott, der mich fraß, an deinen Händen. Lauf, kleiner Bissen.«",
	"odin": "Raben kreisen, ein einzelnes Auge öffnet sich über dir.\n»Ich sah dein Ende an der Esche hängen. Beweise mir, dass ich falsch sah.«",
	"persephone": "Blüten öffnen sich und welken im selben Atemzug.\n»Sechs Monde im Dunkel, sechs im Licht. Für dich, Sterblicher, bleibt nur der Winter.«",
	"ares": "Schilde schlagen im Takt, Staub wird zu Blut.\n»Endlich einer, der nicht flieht. Zeig mir, ob dein Krieg größer ist als meiner.«",
	"kronos": "Die Zeit stockt. Sterne fallen nach oben.\n»Ich habe Götter gegessen. Was bist du – Nachtisch?«",
}

const HEAL_ID := "heal"
const HEAL_AMOUNT := 30.0


## Divine forms. A maxed weapon plus its passive evolves when a cursed chest pays out.
## add: added to the level-5 stats; mult: multiplies them.
const EVOLUTIONS := {
	"speer": {"passive": "kraft", "name": "Gungnir", "desc": "Odins Speer. Mehr Speere, durchbohrt alles.", "add": {"count": 2, "pierce": 6}, "mult": {"dmg": 1.5}},
	"axt": {"passive": "rausch", "name": "Blutaxt", "desc": "Mehr Äxte, viel mehr Schaden.", "add": {"count": 2}, "mult": {"dmg": 1.6}},
	"blitz": {"passive": "hast", "name": "Thors Zorn", "desc": "Blitze springen viel weiter und öfter.", "add": {"chains": 5}, "mult": {"cd": 0.6, "range": 1.3}},
	"kreis": {"passive": "leben", "name": "Totenreigen", "desc": "Mehr Schädel, weiter Kreis.", "add": {"count": 2, "radius": 14.0}, "mult": {"dmg": 1.6}},
	"obolos": {"passive": "gier", "name": "Charons Lohn", "desc": "Ein Regen aus Münzen, der durchschlägt.", "add": {"count": 4, "pierce": 2}, "mult": {"dmg": 1.3}},
	"frost": {"passive": "panzer", "name": "Fimbulwinter", "desc": "Der ewige Winter. Riesige, starke Eiswelle.", "add": {}, "mult": {"radius": 1.5, "dmg": 1.7, "cd": 0.8}},
	"raben": {"passive": "glueck", "name": "Odins Augen", "desc": "Ein Schwarm Raben jagt alles.", "add": {"count": 3}, "mult": {"dmg": 1.4, "speed": 1.3}},
	"hammer": {"passive": "weite", "name": "Mjölnir", "desc": "Zwei Hämmer, schneller, Donnerschlag.", "add": {"count": 1}, "mult": {"dmg": 1.6, "speed": 1.3}},
	"dolch": {"passive": "tempo", "name": "Lokis Verrat", "desc": "Ein Sturm aus Dolchen, der durchbohrt.", "add": {"count": 3, "pierce": 3}, "mult": {"dmg": 1.4}},
	"feuer": {"passive": "dornen", "name": "Surtrs Flamme", "desc": "Mehr und größere Feuer.", "add": {"count": 2}, "mult": {"radius": 1.4, "dmg": 1.5}},
	"sense": {"passive": "apfel", "name": "Ernte der Toten", "desc": "Die Sense mäht rundum.", "add": {"arc": 1.0}, "mult": {"radius": 1.3, "dmg": 1.5}},
	"bogen": {"passive": "hast", "name": "Silberregen", "desc": "Ein Pfeilregen, der durchschlägt.", "add": {"count": 3, "pierce": 2}, "mult": {"dmg": 1.4}},
	"kette": {"passive": "weite", "name": "Fesseln der Götter", "desc": "Die Fessel schlägt nach vorn und hinten, viel weiter.", "add": {"count": 1}, "mult": {"range": 1.5, "dmg": 1.5}},
	"beben": {"passive": "dornen", "name": "Titanenschritt", "desc": "Zwei Wellen, größer und härter.", "add": {"count": 1}, "mult": {"radius": 1.3, "dmg": 1.6}},
	"dreizack": {"passive": "menge", "name": "Zorn des Meeres", "desc": "Fünf Zacken, schneller, härter.", "add": {"count": 2}, "mult": {"dmg": 1.5, "cd": 0.75}},
}


## Weapon numbers for a level (1..max), boosted when evolved. Keys: dmg, cd, count, pierce, speed, range, chains, radius.
static func weapon_stats(id: String, level: int, evolved: bool = false) -> Dictionary:
	var s := _base_stats(id, level)
	if evolved and not s.is_empty():
		var evo: Dictionary = EVOLUTIONS[id]
		for k: String in evo["add"]:
			s[k] += evo["add"][k]
		for k: String in evo["mult"]:
			s[k] *= evo["mult"][k]
	return s


static func _base_stats(id: String, level: int) -> Dictionary:
	var lv := clampi(level, 1, int(WEAPONS[id]["max"]))
	match id:
		"speer":
			return {"dmg": 10.0 + 4.0 * lv, "cd": 1.1 - 0.08 * lv, "count": 1 + int(lv >= 3) + int(lv >= 5), "pierce": 1 + lv, "speed": 260.0}
		"axt":
			return {"dmg": 16.0 + 6.0 * lv, "cd": 1.5 - 0.08 * lv, "count": 1 + lv / 2, "pierce": 99, "speed": 0.0}
		"blitz":
			return {"dmg": 9.0 + 4.0 * lv, "cd": 1.4 - 0.1 * lv, "count": 1, "chains": 1 + lv, "range": 170.0}
		"kreis":
			return {"dmg": 5.0 + 3.0 * lv, "cd": 0.5, "count": mini(1 + lv, 5), "radius": 34.0 + 3.0 * lv}
		"obolos":
			return {"dmg": 7.0 + 3.0 * lv, "cd": 0.9 - 0.05 * lv, "count": 2 + lv, "pierce": 0, "speed": 230.0}
		"frost":
			return {"dmg": 6.0 + 4.0 * lv, "cd": 2.6 - 0.2 * lv, "count": 1, "radius": 52.0 + 6.0 * lv}
		"raben":
			return {"dmg": 8.0 + 4.0 * lv, "cd": 1.6 - 0.1 * lv, "count": 1 + lv / 2, "pierce": 0, "speed": 150.0}
		"hammer":
			return {"dmg": 20.0 + 7.0 * lv, "cd": 2.0 - 0.12 * lv, "count": 1 + int(lv >= 4), "pierce": 99, "speed": 220.0}
		"dolch":
			return {"dmg": 6.0 + 3.0 * lv, "cd": 0.7 - 0.05 * lv, "count": 1 + lv / 2, "pierce": 0, "speed": 380.0}
		"feuer":
			return {"dmg": 14.0 + 6.0 * lv, "cd": 1.8 - 0.12 * lv, "count": 1 + int(lv >= 3) + int(lv >= 5), "radius": 26.0 + 3.0 * lv}
		"sense":
			return {"dmg": 12.0 + 5.0 * lv, "cd": 1.3 - 0.08 * lv, "count": 1, "radius": 46.0 + 4.0 * lv, "arc": 0.2}
		"dreizack":
			return {"dmg": 11.0 + 5.0 * lv, "cd": 1.6 - 0.1 * lv, "count": 3, "pierce": 99, "speed": 240.0}
		"bogen":
			return {"dmg": 8.0 + 4.0 * lv, "cd": 1.2 - 0.07 * lv, "count": 1 + (lv + 1) / 2, "pierce": 1, "speed": 330.0, "range": 260.0}
		"kette":
			return {"dmg": 14.0 + 5.0 * lv, "cd": 1.7 - 0.1 * lv, "count": 1, "range": 110.0 + 10.0 * lv}
		"beben":
			return {"dmg": 18.0 + 7.0 * lv, "cd": 3.0 - 0.2 * lv, "count": 1, "radius": 70.0 + 8.0 * lv}
	push_error("GameData.weapon_stats: unknown weapon %s" % id)
	return {}


static func is_weapon(id: String) -> bool:
	return WEAPONS.has(id)


static func is_passive(id: String) -> bool:
	return PASSIVES.has(id)


static func is_blessing(id: String) -> bool:
	return BLESSINGS.has(id)


static func max_level(id: String) -> int:
	if is_weapon(id):
		return int(WEAPONS[id]["max"])
	if is_passive(id):
		return int(PASSIVES[id]["max"])
	return 1


## Rarity tiers: rarer upgrades are offered less often and drawn in their colour.
const RARITIES := [
	{"name": "Gewöhnlich", "color": Color(0.85, 0.85, 0.85), "weight": 1.0},
	{"name": "Selten", "color": Color(0.4, 0.7, 1.0), "weight": 0.6},
	{"name": "Episch", "color": Color(0.8, 0.45, 1.0), "weight": 0.35},
	{"name": "Legendär", "color": Color(1.0, 0.6, 0.15), "weight": 0.18},
]
const RARITY := {
	"blitz": 1, "frost": 1, "kreis": 1, "raben": 1, "hammer": 1, "bogen": 1,
	"hast": 1, "weite": 1, "panzer": 1, "menge": 1, "dornen": 1, "rausch": 1,
	"feuer": 2, "sense": 2, "dreizack": 2, "kette": 2, "beben": 2,
	"valhall": 3, "prometheus": 3, "kerberos": 3, "idun": 3,
}


## Rarity tier of an upgrade (index into RARITIES); blessings are at least epic.
static func rarity(id: String) -> int:
	return int(RARITY.get(id, 2 if is_blessing(id) else 0))


static func display_name(id: String) -> String:
	if is_weapon(id):
		return WEAPONS[id]["name"]
	if is_passive(id):
		return PASSIVES[id]["name"]
	if is_blessing(id):
		return BLESSINGS[id]["name"]
	return "Met des Lebens"


static func describe(id: String, next_level: int) -> String:
	if id == HEAL_ID:
		return "+%d Leben" % int(HEAL_AMOUNT)
	if is_passive(id):
		return PASSIVES[id]["desc"]
	if is_blessing(id):
		return "Segen: " + BLESSINGS[id]["desc"]
	if next_level <= 1:
		return "%s Max + %s → %s" % [WEAPONS[id]["desc"], PASSIVES[EVOLUTIONS[id]["passive"]]["name"], EVOLUTIONS[id]["name"]]
	var a := weapon_stats(id, next_level - 1)
	var b := weapon_stats(id, next_level)
	var parts: PackedStringArray = []
	if b["dmg"] > a["dmg"]:
		parts.append("Schaden %d → %d" % [int(a["dmg"]), int(b["dmg"])])
	if b["count"] > a["count"]:
		parts.append("Anzahl +%d" % (b["count"] - a["count"]))
	if b.get("chains", 0) > a.get("chains", 0):
		parts.append("Sprünge +1")
	if b["cd"] < a["cd"]:
		parts.append("schneller")
	return ", ".join(parts)


## Souls needed to go from `level` to level + 1.
static func xp_needed(level: int) -> int:
	var l := maxi(level, 1) - 1
	return 5 + l * 6 + int(pow(l, 1.5))
