extends SceneTree
## Headless checks: godot --headless --path . -s tests/test_core.gd
## Exits with the number of failed checks.

var _fails := 0


func _check(ok: bool, what: String) -> void:
	if not ok:
		_fails += 1
		printerr("FAIL: ", what)


func _initialize() -> void:
	Save.path = "user://test_save.json"
	Save.reset()
	_test_data()
	_test_query()
	await _test_run()
	for id: String in GameData.CHARACTER_ORDER:
		await _test_character(id)
	await _test_boss()
	_test_fortune()
	await _test_gamble()
	_test_hero_locks()
	await _test_loadout()
	await _test_stage_map()
	await _test_events()
	_test_input()
	await _test_modes()
	_test_save()
	await _test_fallen()
	await _test_hub()
	DirAccess.remove_absolute(ProjectSettings.globalize_path(Save.path))
	print("OK" if _fails == 0 else "FAILED", " (", _fails, " failures)")
	quit(_fails)


func _test_data() -> void:
	for id in GameData.WEAPONS:
		for lv in range(1, GameData.max_level(id) + 1):
			var s := GameData.weapon_stats(id, lv)
			_check(s["dmg"] > 0 and s["cd"] > 0, "weapon %s lv%d stats" % [id, lv])
		_check(GameData.describe(id, 1) != "", "describe " + id)
	for c in GameData.CHARACTERS.values():
		_check(GameData.is_weapon(c["weapon"]), "start weapon " + str(c["weapon"]))
		_check(ResourceLoader.exists(c["tex"]), "character art " + str(c["tex"]))
		_check(GameData.is_weapon(c["alt"]) and c["alt"] != c["weapon"], "alt weapon " + str(c["alt"]))
		var grow: Array = c["grow"]
		_check(grow.size() == 3 and signf(float(grow[1])) == signf(float(grow[2])), "grow " + str(c["name"]))
	for id: String in GameData.CHARACTERS:
		for k in GameData.SKINS.size():
			_check(ResourceLoader.exists(GameData.skin_tex(id, k)), "skin art %s %d" % [id, k])
	_check(GameData.CHARACTER_ORDER.size() == GameData.CHARACTERS.size(), "character order complete")
	_check(GameData.WEAPONS.size() + GameData.PASSIVES.size() >= 20, "20 abilities")
	var probe := Player.new()
	probe.def = {"hp": 1.0}
	probe.reset_stats()
	for id in GameData.PASSIVES:
		_check(probe.stats.has(GameData.PASSIVES[id]["stat"]), "passive stat exists: " + id)
	probe.free()
	for lv in range(1, 60):
		_check(GameData.xp_needed(lv + 1) > GameData.xp_needed(lv), "xp curve monotone at %d" % lv)


func _test_query() -> void:
	var h := Horde.new()
	root.add_child(h)
	h.setup(600)
	var rng := RandomNumberGenerator.new()
	rng.seed = 7
	for i in 500:
		h.spawn(rng.randi_range(0, 2), Vector2(rng.randf_range(-300, 300), rng.randf_range(-300, 300)), 1.0)
	h.rebuild_grid()
	var out := PackedInt32Array()
	for t in 50:
		var c := Vector2(rng.randf_range(-300, 300), rng.randf_range(-300, 300))
		var r := rng.randf_range(5, 80)
		var got := {}
		for e in h.query(c, r, out):
			got[e] = true
		for i in h.n:
			# query may return slightly more (radius slack) but must never miss a true hit
			if h.pos[i].distance_to(c) <= r:
				_check(got.has(i), "query missed enemy %d" % i)
	h.queue_free()


func _test_run() -> void:
	var arena: Node2D = load("res://scripts/run/arena.gd").new()
	arena.autopilot = true
	root.add_child(arena)
	await process_frame
	for i in 60 * 90:
		arena.step(1.0 / 60.0)
		if arena.over:
			break
	print("sim: t=%.1f kills=%d level=%d hp=%.0f alive=%d" % [arena.time, arena.kills, arena.level, arena.player.hp, arena.horde.n])
	_check(arena.kills > 20, "run kills enemies")
	_check(arena.level >= 3, "run levels up")
	_check(arena.arsenal.weapons.size() + arena.arsenal.passives.size() + arena.arsenal.blessings.size() >= 2, "offers applied")
	arena.queue_free()


## Alt weapon, skins earned by kills/wins, growing passive with level.
func _test_loadout() -> void:
	Save.reset()
	_check(GameData.skin_lock("ulf", 1, Save.hero_stats) != "", "blood skin locked at start")
	Save.set_loadout("ulf", 1, 2)
	_check(int(Save.hero_meta("ulf")["skin"]) == 0, "locked skin falls back")
	Save.record_run("ulf", {"kills": 1200, "wins": 1, "runs": 1, "best": 300})
	Save.record_run("ulf", {"kills": 5, "runs": 1, "best": 100})
	_check(int(Save.hero_stats["ulf"]["runs"]) == 2 and int(Save.hero_stats["ulf"]["best"]) == 300, "stats sum, best is max")
	_check(Save.achievements().has("Erstes Blut") and Save.achievements().has("Weltenbrecher") and not Save.achievements().has("Pantheon"), "achievements from stats")
	Save.set_loadout("ulf", 1, 2)
	_check(int(Save.hero_meta("ulf")["skin"]) == 2 and int(Save.hero_meta("ulf")["weapon_pick"]) == 1, "earned skin + alt weapon kept")
	Save.save_game()
	Save.load_game()
	_check(int(Save.hero_meta("ulf")["skin"]) == 2 and int(Save.hero_stats["ulf"]["kills"]) == 1205, "loadout saved")
	var arena: Node2D = load("res://scripts/run/arena.gd").new()
	arena.autopilot = true
	arena.start_character = "ulf"
	root.add_child(arena)
	await process_frame
	_check(arena.arsenal.weapons.has("hammer") and not arena.arsenal.weapons.has("axt"), "alt start weapon")
	var might := float(arena.player.stats["might"])
	arena._gain_xp(0, 500.0)
	_check(float(arena.player.stats["might"]) > might, "hero passive grows with level")
	arena.queue_free()
	await process_frame
	Save.reset()


## Fixed stage map: walls hold, obstacles block, hazards and landmarks work.
func _test_stage_map() -> void:
	var arena: Arena = await _new_arena("sigrun")
	var m := arena.map
	_check(m.obstacles.size() > 40 and m.hazards.size() == StageMap.HAZARD_COUNT and m.landmarks.size() == 3, "stage map built")
	_check(m.resolve(Vector2(5000, 0), 5.0).x <= StageMap.HALF, "walls hold")
	var o := m.obstacles[0]
	var out := m.resolve(Vector2(o.x, o.y) + Vector2(0.5, 0), 5.0)
	_check(out.distance_to(Vector2(o.x, o.y)) >= o.z + 4.9, "obstacle pushes out")
	var h := m.hazards[0]
	_check(not m.hazard_at(Vector2(h.x, h.y)).is_empty(), "hazard found")
	_check(m.hazard_at(Vector2(m.hazards[2].x, m.hazards[2].y)) == GameData.HAZARDS[GameData.REALMS[arena.realm]["map"]["hazard2"]], "second hazard placed")
	var well: Dictionary = m.landmarks.filter(func(l: Dictionary) -> bool: return l["kind"] == "well")[0]
	arena.player.hp = 10.0
	arena.player.position = well["pos"]
	arena._check_landmarks()
	_check(arena.player.hp > 10.0 and well["used"], "well heals once")
	_check(m.springs.size() == 7 and m.obstacles.any(func(o: Vector3) -> bool: return o.z == GameData.OBSTACLE_RADIUS["brazier"]), "springs and fire bowls placed")
	var sp := m.springs[0]
	arena.player.position = Vector2(sp.x, sp.y)
	arena.player.hp = 10.0
	arena.step(0.05)  # the autopilot walks first, so keep the step short
	_check(arena.player.hp > 10.0, "spring heals")
	var c := Critters.new()
	arena.add_child(c)
	c.setup(load("res://art/frog.png"), Vector2.ZERO)
	var frog: Sprite2D = c.get_child(0)
	var start := frog.position
	for i in 10:
		c.step(0.05, Vector2.ZERO, PackedVector2Array([start + Vector2(10, 0)]), null)
	_check(frog.position.x < start.x - 20.0, "critter flees hero")
	c.step(0.05, Vector2(5000, 0), PackedVector2Array(), null)
	_check(frog.position.distance_to(Vector2(5000, 0)) <= Critters.REACH, "critter respawns near view")
	var again := StageMap.new()
	again.build(arena.realm)
	_check(again.obstacles == m.obstacles, "map is the same on every peer")
	again.free()
	arena.queue_free()
	await process_frame


func _test_modes() -> void:
	Save.reset()
	Save.record_mode("normal", 0, true, 10, "2026-01-01")
	_check(Save.curse_max == 1, "win unlocks curse 1")
	Save.record_mode("daily", 0, false, 50, "2026-01-01")
	Save.record_mode("daily", 0, false, 20, "2026-01-01")
	_check(int(Save.daily["best"]) == 50, "daily keeps best")
	_check(Save.daily_seed("2026-01-01") == Save.daily_seed("2026-01-01") and Save.daily_seed("2026-01-01") != Save.daily_seed("2026-01-02"), "daily seed per day")
	var arena: Arena = await _new_arena("sigrun")
	arena.mode = "endless"
	arena.visited = [0, 1, 2, 3, 5]
	arena.realm = 5
	var paths := arena.next_paths()
	_check(not paths.is_empty() and not paths.has(5), "endless goes on after Kronos")
	arena.queue_free()
	await process_frame
	Save.reset()


func _test_input() -> void:
	Save.reset()
	PlayerInput.setup()
	_check(InputMap.has_action("use") and PlayerInput.key_of("use") == KEY_E, "default keys")
	PlayerInput.rebind("use", KEY_W)
	_check(PlayerInput.key_of("use") == KEY_W and PlayerInput.key_of("move_up") == KEY_E, "rebind swaps clash")
	var ev := InputEventKey.new()
	ev.physical_keycode = KEY_W
	ev.pressed = true
	_check(ev.is_action("use") and not ev.is_action("move_up"), "input map follows binding")
	Save.save_game()
	Save.load_game()
	_check(PlayerInput.key_of("use") == KEY_W, "bindings saved")
	Save.reset()
	PlayerInput.setup()


func _test_events() -> void:
	var arena: Arena = await _new_arena("sigrun")
	var h := arena.horde
	h.spawn(0, arena.player.position + Vector2(100, 0), 1.0)
	h.spawn(0, arena.player.position + Vector2(130, 0), 1.0)
	var base := h.hp[0]
	h.make_champion(0)
	_check(h.hp[0] == base * Horde.CHAMP_HP and h.champions().size() == 1, "champion made")
	_check(h._aura_mult(h.pos[1], h.champions()) == Horde.AURA_SPEED, "aura speeds neighbours")
	_check(h.affix_name(0) != "" and h.affix_name(1) == "", "champion carries an affix name")
	h.make_champion(1, 2)
	var hp1 := h.hp[1]
	h.hit(1, 10.0, Vector2.ZERO)
	_check(is_equal_approx(hp1 - h.hp[1], 10.0 * Horde.ARMOR), "Gepanzert halves damage")
	h.spawn(0, arena.player.position + Vector2(160, 0), 1.0)
	h.make_champion(2, 3)
	var full := h.hp[2]
	h.hp[2] = full * 0.5
	for k in 30:
		h.step(1.0 / 30.0, PackedVector2Array([arena.player.position]))
	_check(h.hp[2] > full * 0.5 and h.hp[2] <= full, "Vampirisch heals itself")
	h.hit(1, 1e6, Vector2.ZERO)
	h.hit(2, 1e6, Vector2.ZERO)
	h.compact()
	h.spawn(0, arena.player.position + Vector2(20, 0), 1.0)
	h.make_champion(h.n - 1, 4)
	arena.player.invuln = 0.0
	arena.player.aegis_t = 1.0
	var hp0 := arena.player.hp
	h.hit(h.n - 1, 1e6, Vector2.ZERO)
	_check(arena.player.hp < hp0, "Explosiv blasts on death")
	h.compact()
	h.spawn(0, arena.player.position + Vector2(200, 0), 1.0)
	h.make_champion(h.n - 1, 5)
	for c in h.champions():  # a naturally rolled Beschwörer would summon too
		if c != h.n - 1 and h.champ[c] == 5:
			h.champ[c] = 1
	var count := h.n
	arena._summon(1.0)
	_check(h.n == count + 1 and h.champ[h.n - 1] == 0, "Beschwörer calls a minion")
	h.hit(count - 1, 1e6, Vector2.ZERO)
	var chests := arena.gamble.spot_count("chest") + arena.gamble.spot_count("truhe")
	h.hit(0, 1e6, Vector2.ZERO)
	h.compact()
	_check(h.champions().is_empty() and arena.gamble.spot_count("chest") + arena.gamble.spot_count("truhe") > chests, "champion drops a chest")
	var before := h.n
	arena._horde_wave(1.0)
	_check(h.n - before == Arena.WAVE_SIZE, "horde wave spawns ring")
	arena.circle = {"at": arena.player.position, "hold": 0.0, "t": 0.0}
	for i in 110:
		if arena.circle.is_empty():
			break
		arena._step_circle(0.1)
	_check(arena.circle.is_empty() and arena.gamble.spot_count("chest") + arena.gamble.spot_count("truhe") > chests + 1, "cursed circle breaks")
	arena.queue_free()
	await process_frame


func _new_arena(character: String) -> Node2D:
	Save.reset()
	var arena: Node2D = load("res://scripts/run/arena.gd").new()
	arena.autopilot = true
	arena.start_character = character
	root.add_child(arena)
	await process_frame
	return arena


## Every hero with every weapon maxed and every passive taken: 30 s without script errors.
func _test_character(id: String) -> void:
	var arena: Node2D = await _new_arena(id)
	for w in GameData.WEAPONS:
		for k in GameData.max_level(w):
			arena.arsenal.apply(w)
	for p in GameData.PASSIVES:
		arena.arsenal.apply(p)
	for i in 60 * 30:
		arena.step(1.0 / 60.0)
	_check(arena.kills > 0, id + " kills with all weapons")
	_check(arena.player.max_hp >= float(GameData.CHARACTERS[id]["hp"]), id + " max hp")
	print("%s: kills=%d hp=%.0f/%.0f" % [id, arena.kills, arena.player.hp, arena.player.max_hp])
	arena.queue_free()
	await process_frame


func _test_boss() -> void:
	var arena: Node2D = await _new_arena("sigrun")
	arena.realm_time = arena.REALM_TIME
	arena.step(1.0 / 60.0)
	_check(arena.boss.active and arena.boss.kind == GameData.HEL, "Hel spawns at realm end")
	var hp_before: float = arena.player.hp
	for i in 60 * 8:
		arena.player.invuln = 0.0
		arena.player.hp = arena.player.max_hp  # keep alive, we only want to see her attacks land
		arena.step(1.0 / 60.0)
	_check(arena.boss._bolt_pos.size() > 0 or arena.player.hp < hp_before, "Hel attacks")
	_check(arena.boss.hp_frac < 1.0, "Hel takes damage")
	_check(arena.horde.champions().size() > 0, "elite boss comes at half time")
	if not Save.memories.has("hel"):
		Save.memories.append("hel")
	Save.memories.erase("hel2")
	var i: int = arena.boss._find()
	arena.horde.hp[i] = arena.boss.max_hp * 0.4
	arena.step(1.0 / 60.0)
	_check(arena.boss.phase == 2, "Hel enters her second phase")
	arena.path_plan.assign([1, 2, 3, 4, 5])
	arena.horde.hit(i, 1e9, Vector2.ZERO)
	arena.step(1.0 / 60.0)
	_check(not arena.over and arena.realm == 1 and arena.horde.n < 10, "killing Hel leads to realm 2")
	_check(Save.memories.has("hel") and Save.memories.has("hel2"), "Hel's deep memory on the second win")
	arena.realm_time = arena.REALM_TIME
	arena.step(1.0 / 60.0)
	_check(arena.boss.active and arena.boss.kind == GameData.FENRIR, "Fenrir rises in realm 2")
	var dashed := false
	for k in 60 * 6:
		arena.player.invuln = 0.0
		arena.player.hp = arena.player.max_hp
		arena.step(1.0 / 60.0)
		var fi: int = arena.boss._find()
		dashed = dashed or (fi >= 0 and arena.horde.speed[fi] > 100.0)
	_check(dashed, "Fenrir dashes")
	arena.horde.hit(arena.boss._find(), 1e9, Vector2.ZERO)
	arena.step(1.0 / 60.0)
	_check(not arena.over and arena.realm == 2, "killing Fenrir leads to realm 3")
	arena.realm_time = arena.REALM_TIME
	arena.step(1.0 / 60.0)
	_check(arena.boss.active and arena.boss.kind == GameData.ODIN, "Odin rises in realm 3")
	for k in 60 * 12:
		arena.player.invuln = 0.0
		arena.player.hp = arena.player.max_hp
		arena.step(1.0 / 60.0)
	_check(arena.boss._volleys >= 4, "Odin throws volleys and spirals")
	arena.horde.hit(arena.boss._find(), 1e9, Vector2.ZERO)
	arena.step(1.0 / 60.0)
	_check(not arena.over and arena.realm == 3, "killing Odin leads to realm 4")
	arena.realm_time = arena.REALM_TIME
	arena.step(1.0 / 60.0)
	_check(arena.boss.active and arena.boss.kind == GameData.PERSEPHONE, "Persephone rises in realm 4")
	for k in 60 * 7:
		arena.player.invuln = 0.0
		arena.player.hp = arena.player.max_hp
		arena.step(1.0 / 60.0)
	_check(arena.boss._volleys >= 2, "Persephone blooms")
	arena.horde.hit(arena.boss._find(), 1e9, Vector2.ZERO)
	arena.step(1.0 / 60.0)
	_check(not arena.over and arena.realm == 4, "killing Persephone leads to realm 5")
	arena.realm_time = arena.REALM_TIME
	arena.step(1.0 / 60.0)
	_check(arena.boss.active and arena.boss.kind == GameData.ARES, "Ares rises in realm 5")
	var bolts := 0
	for k in 60 * 6:
		arena.player.invuln = 0.0
		arena.player.hp = arena.player.max_hp
		arena.step(1.0 / 60.0)
		bolts = maxi(bolts, arena.boss._bolt_pos.size())
	_check(bolts >= 7, "Ares throws a spear wall after his charge")
	arena.horde.hit(arena.boss._find(), 1e9, Vector2.ZERO)
	arena.step(1.0 / 60.0)
	_check(not arena.over and arena.realm == 5, "killing Ares leads to Tartaros")
	arena.realm_time = arena.REALM_TIME
	arena.step(1.0 / 60.0)
	_check(arena.boss.active and arena.boss.kind == GameData.KRONOS, "Kronos rises in Tartaros")
	for phase_hp in [0.9, 0.5, 0.2]:
		arena.horde.hp[arena.boss._find()] = arena.boss.max_hp * phase_hp
		for k in 60 * 5:
			arena.player.invuln = 0.0
			arena.player.hp = arena.player.max_hp  # elite blasts must not end the run mid-test
			arena.step(1.0 / 60.0)
	_check(arena.boss._volleys > 0 and arena.boss.active, "Kronos runs all three phases")
	arena.player.invuln = 5.0  # a late hit from the horde must not end the run first
	arena.player.hp = arena.player.max_hp
	arena.horde.hit(arena.boss._find(), 1e9, Vector2.ZERO)
	arena.step(1.0 / 60.0)
	_check(arena.over and arena.won and arena.gods_beaten == 6, "Kronos ends the run in victory")
	_check(GameData.REALMS.all(func(r: Dictionary) -> bool: return Save.memories.has(r["memory"])), "all six memories collected")
	_check(GameData.MEMORIES.has("hel2") and GameData.STORY.size() == GameData.REALMS.size(), "deep memories and a scene per god")
	_check(arena.hud._end_label.text.contains("Kreis bricht"), "true ending shown")
	arena.queue_free()
	await process_frame
	await _test_paths()
	await _test_autosave()


## Autosave: a realm-entry snapshot survives JSON and rebuilds the same run.
func _test_autosave() -> void:
	var arena: Arena = await _new_arena("kassia")
	for id in ["blitz", "blitz", "hast", "kraft"]:
		arena.arsenal.apply(id)
	arena.arsenal.apply("valhall")
	arena.arsenal.blessings["valhall"] = 0
	arena.arsenal.evolved["blitz"] = true
	arena.level = 9
	arena.kills = 321
	arena.gods_beaten = 1
	arena.enter_realm(2)
	var snap: Dictionary = JSON.parse_string(JSON.stringify(arena.snapshot()))
	arena.queue_free()
	await process_frame
	var b: Arena = await _new_arena(str(snap["character"]))
	b.restore(snap)
	_check(b.player.def_id == "kassia" and b.realm == 2 and b.stage == 1 and b.visited == [0, 2], "autosave restores hero and realm")
	_check(b.arsenal.weapons["blitz"] == 3 and b.arsenal.passives.has("hast") and b.arsenal.evolved.has("blitz"), "autosave restores build")
	_check(b.arsenal.blessings["valhall"] == 0 and b.level == 9 and b.kills == 321 and b.gods_beaten == 1, "autosave restores progress")
	b.queue_free()
	await process_frame


## The route: two unvisited middle realms to choose from, Kronos after four realms.
func _test_paths() -> void:
	var arena: Arena = await _new_arena("sigrun")
	var p := arena.next_paths()
	_check(p.size() == 2 and not p.has(0) and not p.has(arena.final_realm()) and p[0] != p[1], "two fresh paths")
	arena.enter_realm(p[0])
	_check(arena.stage == 1 and arena.visited.size() == 2, "stage counts realms")
	for k in 2:
		arena.enter_realm(arena.next_paths()[0])
	_check(arena.next_paths() == [arena.final_realm()], "Kronos after four realms")
	arena.queue_free()
	await process_frame


func _test_fortune() -> void:
	var a: Array[int] = [Fortune.Sym.EYE, Fortune.Sym.EYE, Fortune.Sym.EYE]
	_check(Fortune.judge(a) == Fortune.Slot.JACKPOT, "three eyes jackpot")
	a = [Fortune.Sym.SKULL, Fortune.Sym.SKULL, Fortune.Sym.EYE]
	_check(Fortune.judge(a) == Fortune.Slot.CURSE, "two skulls curse")
	a = [Fortune.Sym.COIN, Fortune.Sym.COIN, Fortune.Sym.COIN]
	_check(Fortune.judge(a) == Fortune.Slot.REFUND, "three coins refund")
	a = [Fortune.Sym.RUNE, Fortune.Sym.RUNE, Fortune.Sym.SKULL]
	_check(Fortune.judge(a) == Fortune.Slot.BLESSING, "pair blessing")
	a = [Fortune.Sym.RUNE, Fortune.Sym.EYE, Fortune.Sym.SKULL]
	_check(Fortune.judge(a) == Fortune.Slot.NOTHING, "mixed nothing")
	var rng := RandomNumberGenerator.new()
	rng.seed = 3
	var tally := {}
	var curses := [0, 0]
	for i in 20000:
		var o := Fortune.judge(Fortune.spin(rng))
		tally[o] = tally.get(o, 0) + 1
		for d in 2:
			if Fortune.chest(rng, d == 1) < 0:
				curses[d] += 1
	print("slots odds: ", tally, " chest curses normal/double: ", curses)
	_check(tally.get(Fortune.Slot.JACKPOT, 0) > 0, "jackpot reachable")
	var good: int = tally.get(Fortune.Slot.BLESSING, 0) + tally.get(Fortune.Slot.JACKPOT, 0) + tally.get(Fortune.Slot.REFUND, 0)
	_check(good > tally.get(Fortune.Slot.CURSE, 0), "shrine pays more often than it curses")
	_check(curses[1] > curses[0], "doubling raises curse odds")
	var bet := Fortune.make_bet(rng, 100.0)
	_check(String(bet["text"]).find("%") < 0, "bet text formatted")


func _test_gamble() -> void:
	var arena: Arena = await _new_arena("nikos")
	var g := arena.gamble
	g.gold = 100
	Save.memories.erase("loki")
	var chests0 := g.spot_count("chest")
	g.add_spot("secret", arena.player.position, arena.make_spot("secret", arena.player.position), 8888)
	g.step(0.0)
	_check(Save.memories.has("loki") and g.spot_count("chest") == chests0 + 1 and g.is_used(8888), "hidden chamber wakes Loki")
	arena.player.hp = 1.0
	await g.open_merchant(0, 0)
	_check(g.gold == 100 - Gamble.MERCHANT_HEAL and arena.player.hp == arena.player.max_hp, "merchant sells healing")
	await g.open_merchant(0, 0)
	_check(g.gold == 100 - Gamble.MERCHANT_HEAL, "merchant: no heal at full hp")
	g.gold = Gamble.MERCHANT_GIFT
	var owned := arena.arsenal.weapons.size() + arena.arsenal.passives.size()
	var lv := 0
	for id in arena.arsenal.weapons:
		lv += int(arena.arsenal.weapons[id])
	for id in arena.arsenal.passives:
		lv += int(arena.arsenal.passives[id])
	lv += arena.arsenal.blessings.size()
	g.auto_answer = 1
	await g.open_merchant(0, 0)
	g.auto_answer = 0
	var lv2 := 0
	for id in arena.arsenal.weapons:
		lv2 += int(arena.arsenal.weapons[id])
	for id in arena.arsenal.passives:
		lv2 += int(arena.arsenal.passives[id])
	lv2 += arena.arsenal.blessings.size()
	_check(g.gold == 0 and lv2 == lv + 1 and owned > 0, "merchant sells a gift")
	arena.arsenal.forge.clear()  # earlier realms may have forged already
	arena.arsenal.recompute_stats()
	var might0 := float(arena.player.stats["might"])
	g.auto_answer = 0
	await g.open_forge(0, "Test")
	var one := 0
	for id in arena.arsenal.forge:
		one += int(arena.arsenal.forge[id])
	var cap := 0
	for id in GameData.FORGE:
		cap += int(GameData.FORGE[id]["max"])
	for k in cap + 2:
		await g.open_forge(0, "Test")
	var forged := 0
	for id in arena.arsenal.forge:
		forged += int(arena.arsenal.forge[id])
	_check(one == 1 and forged == cap and arena.arsenal.forge_offers(9).is_empty(), "forge grants one upgrade per visit, capped")
	_check(arena.snapshot()["forge"] == arena.arsenal.forge, "forge saved in snapshot")
	arena.arsenal.forge.clear()
	arena.arsenal.recompute_stats()
	_check(float(arena.player.stats["might"]) <= might0, "forge stats come off with the forge")
	arena.rerolls[0] = 1
	arena.skips[0] = 1
	arena._pending[0] = 1
	arena._choosing[0] = 1
	arena._offers[0] = ["kraft"]
	arena.pick(0, Arena.SKIP_ID)
	_check(arena.skips[0] == 0 and arena._pending[0] == 0, "skip spends a charge and the level-up")
	arena._pending[0] = 1
	arena._choosing[0] = 1
	arena.pick(0, Arena.SKIP_ID)
	_check(arena._pending[0] == 1, "no skip without charges")
	arena.pick(0, Arena.REROLL_ID)
	_check(arena.rerolls[0] == 0, "reroll spends a charge")
	arena._pending[0] = 0
	arena._choosing[0] = 0
	arena.set_paused(false)
	g.gold = 100
	var n0 := arena.arsenal.weapons.size() + arena.arsenal.passives.size()
	for i in 30:
		var node := Node2D.new()
		arena.add_child(node)
		g.add_spot("shrine", arena.player.position, node, 9000 + i)
		g.step(0.0)
	_check(g.gold < 100 or arena.player.hp < arena.player.max_hp, "shrines take a price")
	_check(g.is_used(9000), "shrine marked used")
	var altar_chests := g.spot_count("chest")  # the stage's landmark chest stays where it is
	for i in 10:
		g.add_spot("chest", arena.player.position, null)
		g.step(0.0)
	_check(g.spot_count("chest") == altar_chests, "chests consumed")
	await _test_evolutions(arena)
	var n1 := 0
	for id in arena.arsenal.weapons:
		n1 += arena.arsenal.weapons[id]
	for id in arena.arsenal.passives:
		n1 += arena.arsenal.passives[id]
	_check(n1 > n0, "gambling granted upgrades")
	g.curse_t = 0.0
	g.offer_bet()
	_check(not g.bet.is_empty(), "bot accepts the Norn bet")
	g.bet = {"id": "untouched", "time": 1.0, "goal": 0, "text": ""}
	g.bet_t = 1.0
	arena.player.hits_taken += 1
	g.step(0.016)
	_check(g.bet.is_empty() and g.curse_t > 0.0, "lost bet curses")
	_check(Fortune.CURSES.any(func(c: Dictionary) -> bool: return c["id"] == g.curse_kind), "curse has a kind")
	g.curse_kind = "gier"
	_check(g.gold_mult() == 0 and g.spawn_mult() == 1.0, "greed curse eats gold only")
	g.curse_kind = "schwaeche"
	g.step(0.0)
	_check(arena.arsenals[0].curse_mult < 1.0, "weakness curse lowers damage")
	g.curse_kind = "scharen"
	g.step(0.0)
	_check(arena.arsenals[0].curse_mult == 1.0 and g.spawn_mult() > 1.0, "horde curse doubles spawns")
	_check(not g.busy, "gamble not stuck busy")
	print("gamble: gold=%d level=%d curse=%.0f" % [g.gold, arena.level, g.curse_t])
	arena.queue_free()
	await process_frame


## Every weapon evolves through a paying chest, and its divine form fires without errors.
func _test_evolutions(arena: Arena) -> void:
	var a := arena.arsenal
	for id: String in GameData.WEAPONS:
		var evo: Dictionary = GameData.EVOLUTIONS[id]
		_check(GameData.PASSIVES.has(evo["passive"]), "evolution passive exists: " + id)
		var base := GameData.weapon_stats(id, 5)
		for k: String in evo["add"].keys() + evo["mult"].keys():
			_check(base.has(k), "evolution stat exists: %s.%s" % [id, k])
		_check(GameData.weapon_stats(id, 5, true) != base, "evolution changes stats: " + id)
	a.weapons = {"obolos": 4}
	a.passives = {"gier": 1}
	a.evolved = {}
	_check(a.ready_evolution() == "", "no evolution before max level")
	a.weapons["obolos"] = 5
	_check(a.ready_evolution() == "obolos", "evolution ready when maxed with passive")
	for i in 30:
		if a.evolved.has("obolos"):
			break
		arena.gamble.curse_t = 0.0
		arena.gamble.add_spot("chest", arena.player.position, null)
		arena.gamble.step(0.0)
	_check(a.evolved.has("obolos"), "paying chest evolves the weapon")
	a.weapons = {}
	for id: String in GameData.WEAPONS:
		for lv in 5:
			a.apply(id)
		a.evolved[id] = true
	for i in 120:
		arena.step(1.0 / 30.0)
	_check(a.ready_evolution() == "", "nothing left to evolve")
	for id: String in ["bogen", "kette", "beben"]:
		a.weapons = {id: 5}
		a._timers = {id: 0.0}
		arena.horde.n = 0
		var dist := 60.0
		if id == "beben":  # wave hits the outer ring only
			dist = float(GameData.weapon_stats(id, 5, false)["radius"]) * float(arena.player.stats["area"]) * 0.8
		arena.horde.spawn(0, arena.player.position + arena.player.aim * dist, 50.0)
		arena.horde.rebuild_grid()
		var hp0 := arena.horde.hp[0]
		for i in 20:
			a.step(1.0 / 30.0)
		_check(arena.horde.hp[0] < hp0, "new weapon hits: " + id)
	a.weapons = {"speer": 1}
	a._timers = {"speer": 0.0}
	arena.gamble.add_spot("choice", arena.player.position, null)
	arena.gamble.step(0.0)
	await process_frame
	_check(a.weapons.size() == 2 or int(a.weapons.get("speer", 0)) == 2, "choice altar grants a weapon")
	_test_blessings(arena)


## Blessings: stats apply, Aegis blocks, Walhall revives once, bursts run; 50+ abilities in total.
func _test_blessings(arena: Arena) -> void:
	var total := GameData.WEAPONS.size() + GameData.PASSIVES.size() + GameData.EVOLUTIONS.size() + GameData.BLESSINGS.size()
	_check(total >= 50, "50+ abilities (%d)" % total)
	var a := arena.arsenal
	var p := arena.player
	a.blessings.clear()  # earlier gifts may have handed out a blessing
	a.recompute_stats()
	var armor := float(p.stats["armor"])
	for id: String in GameData.BLESSINGS:
		a.apply(id)
	_check(a.blessings.size() == GameData.BLESSINGS.size(), "all blessings taken")
	_check(is_equal_approx(float(p.stats["armor"]), armor + 3.0), "blessing stats apply")
	p.invuln = 0.0
	var hp := p.hp
	_check(not p.hurt(10.0) and p.hp == hp and p.aegis_t > 0.0, "aegis blocks a hit")
	p.invuln = 0.0
	p.hp = 0.0
	arena.step(1.0 / 30.0)
	_check(not arena.over and p.hp > 0.0 and a.blessings["valhall"] == 0, "walhall revives once")
	for i in 90:
		arena.step(1.0 / 30.0)
	_check(a.roll_offers(3).all(func(id: String) -> bool: return not GameData.is_blessing(id)), "no blessings past the cap")


func _test_hero_locks() -> void:
	_check(GameData.CHARACTER_ORDER.size() == 9, "8 heroes + secret Loki")
	_check(GameData.hero_lock("loki", ["hel"]) != "" and GameData.hero_lock("loki", ["loki"]) == "", "Loki wakes with the secret")
	_check(GameData.hero_lock("sigrun", []) == "", "starting hero free")
	_check(GameData.hero_lock("ragna", []) != "" and GameData.hero_lock("ragna", ["hel"]) == "", "ragna wakes with Hel's memory")
	var kinds := {}
	for id in GameData.CHARACTER_ORDER:
		var k := GameData.fallen_kind(id)
		_check(GameData.ENEMIES[k]["tex"] == GameData.CHARACTERS[id]["tex"], "fallen kind matches " + id)
		kinds[k] = true
	_check(kinds.size() == GameData.CHARACTER_ORDER.size(), "fallen kinds distinct")


func _test_save() -> void:
	Save.reset()
	Save.ash = 100
	_check(not Save.buy("k2"), "rune needs its parent")
	_check(Save.buy("k1") and Save.buy("k2"), "buy rune chain")
	_check(Save.ash == 100 - 20 - 45, "rune costs paid")
	_check(not Save.buy("k1"), "no double buy")
	Save.memories.append("hel")
	Save.fallen = {"character": "ulf", "weapons": {"axt": 3}, "passives": {}, "time": 100.0, "level": 7, "ash": 40}
	Save.save_game()
	Save.reset()
	Save.load_game()
	_check(Save.ash == 35 and Save.runes.size() == 2 and Save.runes.has("k2"), "save roundtrip ash/runes")
	_check(Save.memories.has("hel") and Save.fallen.get("character") == "ulf", "save roundtrip memory/fallen")
	_check(is_equal_approx(float(Save.rune_bonus()["might"]), 0.08), "rune bonus sums")
	Save.ash = 1000
	var p1 := Save.power_price("macht")
	_check(Save.buy_power("macht") and Save.power_price("macht") > p1 * 2 - 1, "power ranks get pricier")
	_check(Save.buy_power("leben") and Save.powers["leben"] == 1, "second power bought")
	_check(is_equal_approx(float(Save.rune_bonus()["might"]), 0.13), "power adds to rune bonus")
	var paid := Save.power_spent
	Save.save_game()
	Save.reset()
	Save.load_game()
	_check(Save.powers.get("macht") == 1 and Save.power_spent == paid, "powers saved")
	var before := Save.ash
	Save.refund_powers()
	_check(Save.ash == before + paid and Save.powers.is_empty(), "powers refund")
	Save.ash = 35
	var f := FileAccess.open(Save.path, FileAccess.WRITE)
	f.store_string("{broken")
	f.close()
	Save.load_game()
	_check(Save.ash == 0 and Save.runes.is_empty(), "corrupt save starts fresh")
	Save.options["music"] = 0.25
	Save.options["shake"] = false
	Save.save_game()
	Save.reset()
	Save.load_game()
	_check(is_equal_approx(float(Save.options["music"]), 0.25) and Save.options["shake"] == false, "options roundtrip")
	f = FileAccess.open(Save.path, FileAccess.WRITE)
	f.store_string('{"options": {"music": 7.0, "sfx": "laut", "shake": 1}}')
	f.close()
	Save.load_game()
	_check(float(Save.options["music"]) == 1.0 and float(Save.options["sfx"]) == 0.8 and Save.options["shake"] == true, "bad options clamped or ignored")
	Save.apply_options()
	_check(AudioServer.get_bus_index("Music") > 0 and AudioServer.get_bus_index("SFX") > 0, "audio buses exist")
	for id in GameData.RUNES:
		var req: String = GameData.RUNES[id].get("requires", "")
		_check(req == "" or GameData.RUNES.has(req), "rune parent exists: " + id)
		var probe := Player.new()
		probe.def = {"hp": 1.0}
		probe.reset_stats()
		for k: String in GameData.RUNES[id]["bonus"]:
			_check(k == "gold" or probe.stats.has(k), "rune stat exists: %s.%s" % [id, k])
		probe.free()
	for id in GameData.CHARACTER_ORDER:
		_check(GameData.ENEMIES[GameData.fallen_kind(id)]["tex"] == GameData.CHARACTERS[id]["tex"], "fallen kind matches hero " + id)
	for r: Dictionary in GameData.REALMS:
		_check(GameData.MEMORIES.has(r["memory"]) and r["boss"] < GameData.ENEMIES.size(), "realm data " + str(r["name"]))


func _test_fallen() -> void:
	Save.reset()
	Save.runes = ["u1"]
	Save.fallen = {"character": "kassia", "weapons": {"blitz": 4, "frost": 2}, "passives": {}, "time": 50.0, "level": 9, "ash": 80}
	var arena: Arena = load("res://scripts/run/arena.gd").new()
	arena.autopilot = true
	arena.start_character = "sigrun"
	root.add_child(arena)
	await process_frame
	_check(is_equal_approx(arena.player.max_hp, 120.0), "rune max hp applied at start")
	arena.realm_time = 50.0
	arena.step(1.0 / 60.0)
	_check(arena.fallen.active, "fallen hero rises at its death minute")
	_check(arena.fallen.fan == 4, "fallen fires one bolt per old weapon + 2")
	arena.horde.hit(arena.fallen._find(), 1e9, Vector2.ZERO)
	arena.step(1.0 / 60.0)
	_check(arena.arsenal.weapons.has("blitz"), "fallen returns its first weapon")
	_check(Save.fallen.is_empty(), "fallen cleared after defeat")
	arena.player.hp = 0.0
	arena.step(1.0 / 60.0)
	_check(arena.over and not arena.won, "death ends run")
	_check(arena.ash_earned >= 40 and Save.ash == arena.ash_earned, "ash includes half the fallen's ash")
	_check(Save.fallen.get("character") == "sigrun", "death leaves a new fallen hero")
	arena.queue_free()
	await process_frame


func _test_hub() -> void:
	Save.reset()
	Save.ash = 500
	Save.fallen = {"character": "nikos", "weapons": {}, "passives": {}, "time": 30.0, "level": 2, "ash": 10}
	Save.save_game()  # the hub loads from disk
	var hub: Hub = load("res://scripts/hub/hub.gd").new()
	root.add_child(hub)
	await process_frame
	for id in ["runes", "memories", "grave", "gate"]:
		hub.use(id)
		await process_frame
		_check(hub._panel.visible, "hub station opens: " + id)
		hub.close_panel()
	hub.open_runes()
	var buttons := hub._panel.find_children("*", "Button", true, false)
	(buttons[0] as Button).pressed.emit()
	_check(Save.runes.size() == 1 and Save.ash < 500, "buy rune in hub")
	hub.queue_free()
	await process_frame
