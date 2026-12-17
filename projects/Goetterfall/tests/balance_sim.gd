extends SceneTree
## Bot plays full runs and prints progress: godot --headless --path . -s tests/balance_sim.gd
func _initialize() -> void:
	for id in ["sigrun", "ulf"]:
		var arena: Node2D = load("res://scripts/run/arena.gd").new()
		arena.autopilot = true
		arena.start_character = id
		root.add_child(arena)
		await process_frame
		var t0 := Time.get_ticks_msec()
		var i := 0
		while not arena.over and arena.time < 1100.0:
			arena.step(1.0 / 30.0)
			i += 1
			if i % 1800 == 0:
				print("%s r=%d t=%d lv=%d hp=%.0f alive=%d boss=%.2f ms/step=%.2f" % [id, arena.realm, arena.time, arena.level, arena.player.hp, arena.horde.n, arena.boss.hp_frac, float(Time.get_ticks_msec() - t0) / i])
		print("%s END t=%.0f won=%s lv=%d kills=%d w=%s p=%s" % [id, arena.time, arena.won, arena.level, arena.kills, arena.arsenal.weapons, arena.arsenal.passives])
		arena.queue_free()
		await process_frame
	quit()
