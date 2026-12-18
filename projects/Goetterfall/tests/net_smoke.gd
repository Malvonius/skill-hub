extends SceneTree
## Online co-op smoke test: two headless processes on this machine.
##   godot --headless --path . -s tests/net_smoke.gd -- host
##   godot --headless --path . -s tests/net_smoke.gd -- client
## The host waits for the client, both play a short bot run, the host forces a level-up,
## a shrine and a revive for the client's hero, then wins. Exits with the number of failures.

const PORT := 7790
const TIMEOUT := 60.0

var _fails := 0
var _host := false


func _check(ok: bool, what: String) -> void:
	print(("ok   " if ok else "FAIL ") + what)
	if not ok:
		_fails += 1


func _initialize() -> void:
	_host = "host" in OS.get_cmdline_user_args()
	Save.path = "user://net_%s.json" % ("host" if _host else "client")
	Save.reset()
	Save.next_character = "sigrun" if _host else "kassia"
	var net := NetSession.get_net()
	if net == null:  # older engines skip autoloads for -s scripts
		net = NetSession.new()
		net.name = "Net"
		root.add_child(net)
	await process_frame
	if _host:
		_check(net.host(PORT) == OK, "host listens")
		_check(await _until(func() -> bool: return net.roster.size() == 2), "client joined")
		net.start_run()
	else:
		var tries := 0
		net.join("127.0.0.1", PORT)
		while not net.in_run and tries < 600:
			await process_frame
			tries += 1
		_check(net.in_run, "run started")
	_check(await _until(func() -> bool: return root.get_node_or_null(^"Arena") != null), "arena loaded")
	var arena := root.get_node(^"Arena") as Arena
	arena.autopilot = true
	if _host:
		await _host_run(arena)
	else:
		await _client_run(arena)
	DirAccess.remove_absolute(ProjectSettings.globalize_path(Save.path))
	net.leave()
	print("OK" if _fails == 0 else "FAILED", " (", _fails, " failures)")
	quit(_fails)


func _until(cond: Callable, limit: float = TIMEOUT) -> bool:
	var t := 0.0
	while not cond.call() and t < limit:
		await process_frame
		t += 1.0 / 60.0
	return cond.call()


## Steps the arena once per real frame so the network keeps flowing.
func _play(arena: Arena, frames: int) -> void:
	for f in frames:
		arena.step(1.0 / 30.0)
		await process_frame


func _host_run(arena: Arena) -> void:
	_check(arena.players.size() == 2 and arena.coop != null and arena.coop.is_host, "two heroes on the host")
	var client := arena.players[1]
	_check(client.def_id == "kassia", "client hero from its lobby choice")
	var start := client.position
	await _play(arena, 240)
	_check(arena.time > 1.0, "host simulates")
	_check(client.position.distance_to(start) > 5.0, "client hero moves")
	for k in 300:  # a crowd: 300 more enemies around the party
		arena.horde.spawn(GameData.DRAUGR, arena.player.position + Vector2.from_angle(k) * (60.0 + k), 1.0)
	await _play(arena, 6)
	print("snapshot: %d enemies, %d bytes" % [arena.horde.n, arena.coop.snapshot_bytes])
	_check(arena.coop.snapshot_bytes > 0 and arena.coop.snapshot_bytes < 20000, "snapshot stays small")
	var owned := _levels(arena.arsenals[1])
	var host_level := arena.levels[0]
	var client_level := arena.levels[1]
	arena._gain_xp(1, float(GameData.xp_needed(client_level)) + 0.5)  # exactly one level, client only
	_check(arena.levels[1] == client_level + 1 and arena.levels[0] == host_level, "client levels on its own")
	arena.grant_levelups(1, 1)
	await _play(arena, 120)
	_check(_levels(arena.arsenals[1]) >= owned + 2, "client picked its level-ups")
	arena.gamble.golds[1] = 200
	while arena.gamble.busy:  # the bot may stand at a real shrine already
		await _play(arena, 1)
	arena.gamble.add_spot("shrine", client.position, null)
	var ours: Dictionary = arena.gamble._spots.back()
	await _play(arena, 240)
	_check(not arena.gamble._spots.has(ours), "client used a shrine")  # world shrines come and go with chunks
	client.hp = 0.0
	arena.player.position = client.position
	arena.player.hp = arena.player.max_hp
	await _play(arena, 20)
	_check(client.is_dead() or client.hp > 0.0, "client hero down")
	for f in 150:
		arena.player.position = client.position  # stand by the fallen friend
		arena.player.hp = arena.player.max_hp
		arena.step(1.0 / 30.0)
		await process_frame
	_check(not client.is_dead(), "friend revives the client hero")
	arena.horde.spawn(0, arena.player.position + Vector2(140, 0), 1.0)
	arena.horde.make_champion(arena.horde.n - 1, 2)
	await _play(arena, 15)
	arena.realm_time = Arena.REALM_TIME  # summon the god so the client gets its position
	await _play(arena, 30)
	_check(arena.boss.active, "god summoned")
	arena._finish(true)
	await _play(arena, 60)
	_check(arena.over and arena.won, "host won")


func _client_run(arena: Arena) -> void:
	_check(arena.players.size() == 2 and arena.coop != null and not arena.coop.is_host, "two heroes on the client")
	_check(arena.local_slot == 1 and arena.player.def_id == "kassia", "client plays its own hero")
	var numbers := [0, 0, 0]
	await _until(func() -> bool:
		arena.step(1.0 / 30.0)
		numbers[0] = maxi(numbers[0], arena.fx._numbers.size())
		if arena.coop.boss_at != null:
			numbers[1] = 1
		for t in arena.fx.tags:
			if t[1] == "Gepanzert":
				numbers[2] = 1
		return arena.over)
	_check(arena.time > 5.0, "time from snapshots")
	_check(numbers[0] > 0, "client sees damage numbers")
	_check(numbers[1] == 1, "client knows where the god is")
	_check(numbers[2] == 1, "client sees elite names")
	var drawn := 0
	for p in arena.coop._pools:
		drawn += p.multimesh.visible_instance_count
	_check(drawn > 0 or arena.kills > 0, "host sprites drawn")
	_check(arena.won, "client sees the win")
	_check(Save.ash > 0, "client earned ash")


func _levels(a: Arsenal) -> int:
	var n := 0
	for id in a.weapons:
		n += a.weapons[id]
	for id in a.passives:
		n += a.passives[id]
	return n + a.blessings.size()
