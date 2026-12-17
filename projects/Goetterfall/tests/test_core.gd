extends SceneTree
## Headless checks: godot --headless --path . -s tests/test_core.gd
## Exits with the number of failed checks.

var _fails := 0


func _check(ok: bool, what: String) -> void:
	if not ok:
		_fails += 1
		printerr("FAIL: ", what)


func _initialize() -> void:
	_test_data()
	_test_query()
	await _test_run()
	for id: String in GameData.CHARACTER_ORDER:
		await _test_character(id)
	await _test_boss()
	_test_fortune()
	await _test_gamble()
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
	_check(arena.arsenal.weapons.size() + arena.arsenal.passives.size() >= 2, "offers applied")
	arena.queue_free()


func _new_arena(character: String) -> Node2D:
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
	arena.time = arena.REALM_TIME
	arena.step(1.0 / 60.0)
	_check(arena.boss.active, "Hel spawns at realm end")
	var hp_before: float = arena.player.hp
	for i in 60 * 8:
		arena.player.invuln = 0.0
		arena.player.hp = maxf(arena.player.hp, 50.0)  # keep alive, we only want to see her attacks land
		arena.step(1.0 / 60.0)
	_check(arena.boss._bolt_pos.size() > 0 or arena.player.hp < hp_before, "Hel attacks")
	_check(arena.boss.hp_frac < 1.0, "Hel takes damage")
	var i: int = arena.boss._find()
	arena.horde.hit(i, 1e9, Vector2.ZERO)
	arena.step(1.0 / 60.0)
	_check(arena.over and arena.won, "killing Hel wins the realm")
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
	var n0 := arena.arsenal.weapons.size() + arena.arsenal.passives.size()
	for i in 30:
		var node := Node2D.new()
		arena.add_child(node)
		g.add_spot("shrine", arena.player.position, node, 9000 + i)
		g.step(0.0)
	_check(g.gold < 100 or arena.player.hp < arena.player.max_hp, "shrines take a price")
	_check(g.is_used(9000), "shrine marked used")
	for i in 10:
		g.add_spot("chest", arena.player.position, null)
		g.step(0.0)
	_check(g.spot_count("chest") == 0, "chests consumed")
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
	_check(not g.busy, "gamble not stuck busy")
	print("gamble: gold=%d level=%d curse=%.0f" % [g.gold, arena.level, g.curse_t])
	arena.queue_free()
	await process_frame
