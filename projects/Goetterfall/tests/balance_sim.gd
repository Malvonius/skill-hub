extends SceneTree
## Bot plays full runs and prints progress: godot --headless --path . -s tests/balance_sim.gd [-- hero ...]

func _initialize() -> void:
	Save.path = "user://balance_save.json"
	var heroes := OS.get_cmdline_user_args()
	if heroes.is_empty():
		heroes = PackedStringArray(["sigrun", "kassia"])
	for id in heroes:
		Save.reset()
		var arena: Arena = load("res://scripts/run/arena.gd").new()
		arena.autopilot = true
		arena.start_character = id
		root.add_child(arena)
		await process_frame
		var realm := -1
		var boss_seen := false
		var boss_t := 0.0
		while not arena.over and arena.time < 3600.0:
			arena.step(1.0 / 30.0)
			if arena.realm != realm:
				realm = arena.realm
				boss_seen = false
				print("%s realm %d at %s  lv=%d hp=%.0f/%.0f" % [id, realm + 1, _t(arena.time), arena.level, arena.player.hp, arena.player.max_hp])
			if arena.boss.active and not boss_seen:
				boss_seen = true
				boss_t = arena.time
			if arena.boss.active and int(arena.time) % 30 == 0 and absf(arena.time - roundf(arena.time)) < 0.02 and int(arena.time) % 60 == 0:
				print("   boss %.0f%%  t+%ds alive=%d" % [arena.boss.hp_frac * 100.0, int(arena.time - boss_t), arena.horde.n])
		print("%s END %s won=%s gods=%d lv=%d kills=%d hp=%.0f\n  w=%s\n  p=%s\n  evo=%s" % [id, _t(arena.time), arena.won, arena.gods_beaten, arena.level, arena.kills, arena.player.hp, arena.arsenal.weapons, arena.arsenal.passives, arena.arsenal.evolved.keys()])
		arena.queue_free()
		await process_frame
	DirAccess.remove_absolute(ProjectSettings.globalize_path(Save.path))
	quit()


func _t(s: float) -> String:
	return "%02d:%02d" % [int(s) / 60, int(s) % 60]
