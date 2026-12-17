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
static var next_character := ""  # hub -> run hand-over, not saved
static var resume := false  # hub -> run: continue `run` instead of a new one


static func reset() -> void:
	ash = 0
	runes = []
	memories = []
	fallen = {}
	run = {}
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
	var r: Variant = data.get("run", {})
	if typeof(r) == TYPE_DICTIONARY and GameData.CHARACTERS.has(str(r.get("character", ""))):
		run = r


static func save_game() -> void:
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file == null:
		push_error("Save: cannot write %s (%s)" % [path, error_string(FileAccess.get_open_error())])
		return
	file.store_string(JSON.stringify({"version": VERSION, "ash": ash, "runes": runes, "memories": memories, "fallen": fallen, "run": run, "options": options}))


## Pushes options to the engine: "Music"/"SFX" bus volumes and the window mode.
static func apply_options() -> void:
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


## Sum of stat bonuses from bought runes (same keys as Player.stats).
static func rune_bonus() -> Dictionary:
	var out := {}
	for id in runes:
		var bonus: Dictionary = GameData.RUNES[id].get("bonus", {})
		for k: String in bonus:
			out[k] = float(out.get(k, 0.0)) + float(bonus[k])
	return out


## Ash for a finished run: kills, levels, and a big share per god beaten.
static func ash_for_run(kills: int, level: int, gods_beaten: int) -> int:
	return kills / 25 + level * 2 + 60 * gods_beaten
