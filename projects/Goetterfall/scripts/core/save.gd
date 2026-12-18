class_name Save
## Persistent meta progress in one JSON file: god ash, bought rune nodes, memories, the fallen hero.
## Static state so hub and run share it without an autoload. Tests point `path` elsewhere.

const VERSION := 1

static var path := "user://save.json"
static var ash := 0
static var runes: Array[String] = []
static var memories: Array[String] = []
static var fallen := {}  # {character, weapons, passives, time, level, ash} or empty
const DEFAULT_OPTIONS := {"music": 0.7, "sfx": 0.8, "fullscreen": false, "shake": true}
static var options := DEFAULT_OPTIONS.duplicate()
static var run := {}  # autosave of the run at its last realm entry, or empty
static var loadout := {}  # hero -> {"weapon": 0|1, "skin": int}
static var hero_stats := {}  # hero -> {stat: int} for GameData.HERO_STATS; skins and achievements
static var keys := {}  # action -> physical keycode, see PlayerInput.ACTIONS
static var tutorial_seen := false
static var mode := "normal"  # GameData.MODES key picked for the next run
static var powers := {}  # Ahnenschrein: id -> rank
static var power_spent := 0  # ash paid for powers, given back on refund
static var curse := 0  # picked curse level, <= curse_max
static var curse_max := 0  # unlocked by winning at the level below
static var daily := {}  # {"date": "YYYY-MM-DD", "best": kills} of today's best daily run
static var next_character := ""  # hub -> run hand-over, not saved
static var resume := false  # hub -> run: continue `run` instead of a new one


static func reset() -> void:
	ash = 0
	runes = []
	powers = {}
	power_spent = 0
	memories = []
	fallen = {}
	run = {}
	loadout = {}
	hero_stats = {}
	keys = {}
	tutorial_seen = false
	mode = "normal"
	curse = 0
	curse_max = 0
	daily = {}
	options = DEFAULT_OPTIONS.duplicate()


static func load_game() -> void:
	reset()
	if not FileAccess.file_exists(path):
		return
	var text := FileAccess.get_file_as_string(path)
	var data: Variant = JSON.parse_string(text)
	if typeof(data) != TYPE_DICTIONARY:
		push_error("Save: %s is not valid JSON, starting fresh" % path)
		return
	ash = maxi(0, int(data.get("ash", 0)))
	for id: Variant in data.get("runes", []):
		if GameData.RUNES.has(str(id)) and not runes.has(str(id)):
			runes.append(str(id))
	var pw: Variant = data.get("powers", {})
	if pw is Dictionary:
		for id: Variant in pw:
			if GameData.POWERS.has(str(id)):
				powers[str(id)] = clampi(int(pw[id]), 0, int(GameData.POWERS[str(id)]["max"]))
	power_spent = maxi(0, int(data.get("power_spent", 0)))
	for id: Variant in data.get("memories", []):
		if GameData.MEMORIES.has(str(id)) and not memories.has(str(id)):
			memories.append(str(id))
	var f: Variant = data.get("fallen", {})
	if typeof(f) == TYPE_DICTIONARY and GameData.CHARACTERS.has(str(f.get("character", ""))):
		fallen = f
	var o: Variant = data.get("options", {})
	if typeof(o) == TYPE_DICTIONARY:
		for k: String in DEFAULT_OPTIONS:
			if o.has(k) and typeof(o[k]) == typeof(DEFAULT_OPTIONS[k]):
				options[k] = clampf(o[k], 0.0, 1.0) if o[k] is float else o[k]
	var kb: Variant = data.get("keys", {})
	if typeof(kb) == TYPE_DICTIONARY:
		for a: String in PlayerInput.ACTIONS:
			if kb.has(a) and int(kb[a]) > 0:
				keys[a] = int(kb[a])
	tutorial_seen = bool(data.get("tutorial_seen", false))
	mode = str(data.get("mode", "normal")) if GameData.MODES.has(str(data.get("mode", ""))) else "normal"
	curse_max = clampi(int(data.get("curse_max", 0)), 0, GameData.CURSE_MAX)
	curse = clampi(int(data.get("curse", 0)), 0, curse_max)
	var dd: Variant = data.get("daily", {})
	if typeof(dd) == TYPE_DICTIONARY and dd.has("date"):
		daily = {"date": str(dd["date"]), "best": maxi(0, int(dd.get("best", 0)))}
	var lo: Variant = data.get("loadout", {})
	var hs: Variant = data.get("hero_stats", {})
	for id: String in GameData.CHARACTERS:
		if typeof(hs) == TYPE_DICTIONARY and typeof(hs.get(id)) == TYPE_DICTIONARY:
			var st := {}
			for k: String in GameData.HERO_STATS:
				st[k] = maxi(0, int(hs[id].get(k, 0)))
			hero_stats[id] = st
		if typeof(lo) == TYPE_DICTIONARY and typeof(lo.get(id)) == TYPE_DICTIONARY:
			set_loadout(id, int(lo[id].get("weapon", 0)), int(lo[id].get("skin", 0)))
	var r: Variant = data.get("run", {})
	if typeof(r) == TYPE_DICTIONARY and GameData.CHARACTERS.has(str(r.get("character", ""))):
		run = r


static func save_game() -> void:
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file == null:
		push_error("Save: cannot write %s (%s)" % [path, error_string(FileAccess.get_open_error())])
		return
	file.store_string(JSON.stringify({"version": VERSION, "ash": ash, "runes": runes, "powers": powers, "power_spent": power_spent, "memories": memories, "fallen": fallen, "run": run, "options": options,
		"loadout": loadout, "hero_stats": hero_stats, "keys": keys, "tutorial_seen": tutorial_seen,
		"mode": mode, "curse": curse, "curse_max": curse_max, "daily": daily}))


## Pushes options to the engine: "Music"/"SFX" bus volumes and the window mode.
static func apply_options() -> void:
	PlayerInput.setup()
	for bus: String in ["Music", "SFX"]:
		var i := AudioServer.get_bus_index(bus)
		if i < 0:
			AudioServer.add_bus()
			i = AudioServer.bus_count - 1
			AudioServer.set_bus_name(i, bus)
		var v := float(options["music" if bus == "Music" else "sfx"])
		AudioServer.set_bus_mute(i, v <= 0.0)
		AudioServer.set_bus_volume_db(i, linear_to_db(maxf(v, 0.001)))
	if DisplayServer.get_name() != "headless":
		var full := DisplayServer.WINDOW_MODE_FULLSCREEN if options["fullscreen"] else DisplayServer.WINDOW_MODE_WINDOWED
		if DisplayServer.window_get_mode() != full:
			DisplayServer.window_set_mode(full)


## Can this rune node be bought now? Needs its parent and enough ash.
static func can_buy(id: String) -> bool:
	var node: Dictionary = GameData.RUNES[id]
	var req: String = node.get("requires", "")
	return not runes.has(id) and ash >= int(node["cost"]) and (req == "" or runes.has(req))


static func buy(id: String) -> bool:
	if not can_buy(id):
		return false
	ash -= int(GameData.RUNES[id]["cost"])
	runes.append(id)
	save_game()
	return true


static func power_ranks() -> int:
	var n := 0
	for id: String in powers:
		n += int(powers[id])
	return n


## Ash for the next rank of a power, or -1 when maxed.
static func power_price(id: String) -> int:
	var def: Dictionary = GameData.POWERS[id]
	var rank := int(powers.get(id, 0))
	if rank >= int(def["max"]):
		return -1
	return int(round(float(def["base"]) * (rank + 1) * (1.0 + GameData.POWER_TAX * power_ranks())))


static func buy_power(id: String) -> bool:
	var price := power_price(id)
	if price < 0 or ash < price:
		return false
	ash -= price
	power_spent += price
	powers[id] = int(powers.get(id, 0)) + 1
	save_game()
	return true


## Gives back every ash spent on powers and clears them.
static func refund_powers() -> void:
	ash += power_spent
	power_spent = 0
	powers = {}
	save_game()


## Sum of stat bonuses from bought runes and powers (same keys as Player.stats).
static func rune_bonus() -> Dictionary:
	var out := {}
	for id: String in powers:
		var def: Dictionary = GameData.POWERS[id]
		out[def["stat"]] = float(out.get(def["stat"], 0.0)) + float(def["per"]) * int(powers[id])
	for id in runes:
		var bonus: Dictionary = GameData.RUNES[id].get("bonus", {})
		for k: String in bonus:
			out[k] = float(out.get(k, 0.0)) + float(bonus[k])
	return out


## Ash for a finished run: kills, levels, and a big share per god beaten.
## Same seed for everyone on the same day.
static func daily_seed(date: String) -> int:
	return hash("goetterfall-" + date) & 0x7FFFFFFF


## A finished run: unlock the next curse after a full win, keep today's best daily score.
static func record_mode(run_mode: String, level: int, full_win: bool, kills: int, date: String) -> void:
	if full_win and level >= curse_max and curse_max < GameData.CURSE_MAX:
		curse_max = level + 1
	if run_mode == "daily" and (daily.get("date", "") != date or kills > int(daily.get("best", 0))):
		daily = {"date": date, "best": kills if daily.get("date", "") != date else maxi(kills, int(daily["best"]))}


static func ash_for_run(kills: int, level: int, gods_beaten: int) -> int:
	return kills / 25 + level * 2 + 60 * gods_beaten


## Sets weapon pick and skin; a skin not yet earned falls back to the standard one.
static func set_loadout(id: String, weapon: int, skin: int) -> void:
	skin = clampi(skin, 0, GameData.SKINS.size() - 1)
	if GameData.skin_lock(id, skin, hero_stats) != "":
		skin = 0
	loadout[id] = {"weapon": clampi(weapon, 0, 1), "skin": skin}


## Rune bonus plus the hero's loadout (weapon_pick, skin): what a run and the co-op roster carry.
static func hero_meta(id: String) -> Dictionary:
	var out := rune_bonus()
	var lo: Dictionary = loadout.get(id, {})
	out["weapon_pick"] = float(lo.get("weapon", 0))
	out["skin"] = float(lo.get("skin", 0))
	return out


## Counts a finished run toward the hero's skins.
## Adds one finished run to the hero's stats. result: HERO_STATS keys; "best" keeps the maximum.
static func record_run(id: String, result: Dictionary) -> void:
	if not GameData.CHARACTERS.has(id):
		return
	var hs: Dictionary = hero_stats.get(id, {})
	for k: String in GameData.HERO_STATS:
		var v := maxi(0, int(result.get(k, 0)))
		hs[k] = maxi(int(hs.get(k, 0)), v) if k == "best" else int(hs.get(k, 0)) + v
	hero_stats[id] = hs


## Stats over all heroes; "best" is the maximum, "hero_wins" counts heroes with a win.
static func totals() -> Dictionary:
	var out := {"hero_wins": 0}
	for k: String in GameData.HERO_STATS:
		out[k] = 0
	for id: String in hero_stats:
		var hs: Dictionary = hero_stats[id]
		for k: String in GameData.HERO_STATS:
			out[k] = maxi(out[k], int(hs.get(k, 0))) if k == "best" else out[k] + int(hs.get(k, 0))
		out["hero_wins"] += int(int(hs.get("wins", 0)) > 0)
	return out


## Earned achievement names, in list order.
static func achievements() -> Array[String]:
	var t := totals()
	var out: Array[String] = []
	for a: Dictionary in GameData.ACHIEVEMENTS:
		if int(t.get(a["stat"], 0)) >= int(a["n"]):
			out.append(a["name"])
	return out
