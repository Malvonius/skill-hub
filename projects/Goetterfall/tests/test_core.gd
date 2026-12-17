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
