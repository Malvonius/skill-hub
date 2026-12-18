class_name Coop
extends Node
## Online co-op inside a run. The host simulates everything. Each client moves its own hero,
## sends where it stands and draws what the host drew (sprite pools, effects, sounds) from
## compact snapshots. Dialogs (level-ups, shrines, chests, path) travel as reliable events.

signal answered(index: int)

const SNAP_EVERY := 3  # host frames per snapshot (about 20 per second)
const READY_WAIT := 15.0  # seconds the host waits for every peer to load the arena
const REVIVE_RANGE := 26.0
const REVIVE_TIME := 3.0
const DOWN_TINT := Color(0.45, 0.45, 0.6, 0.6)
const HDR := 10  # time, kills, realm, stage, curse, boss hp (-1 none), origin x, y, boss x, y
const HERO_FLOATS := 12  # x, y, hp, max hp, facing, speed, invuln, revive 0..1, gone, level, xp, gold
const MAX_SNAP := 1 << 22  # bytes; a full horde is far below
const SLOT_COLORS := [Color(1.0, 0.85, 0.5), Color(0.55, 0.8, 1.0), Color(0.6, 1.0, 0.6), Color(1.0, 0.6, 0.85)]

var arena: Arena
var net: NetSession
var is_host := false
var peers: Array[int] = []  # slot -> peer id; slot 0 is the host
var _roster := {}
var _gone := {}  # slot -> true once its player left
var _wait := READY_WAIT
var _frame := 0
var _pools: Array[SpritePool] = []
var _revive := PackedFloat32Array()
var _tags: Array[Label] = []
var _qid := 0  # host: the open question, so a late answer cannot answer the next one
var _ask_slot := -1
var _ask_n := 0
var _snap := PackedByteArray()  # client: newest snapshot, applied once per frame
var _snap_size := 0
var _goal := PackedVector2Array()  # client: where the other heroes are
var _spots := {}  # client: "kind:x:y" -> shrine or chest sprite
var _boss_frac := -1.0
## Client copy of the god's position for the minimap arrow; null while no god is out.
var boss_at: Variant = null
var snapshot_bytes := 0  # host: size of the last snapshot on the wire (diagnostics, tests)


func setup(a: Arena) -> void:
	arena = a
	net = NetSession.get_net()
	is_host = net.is_host()
	_roster = net.roster.duplicate(true)
	for id: Variant in net.ids():
		peers.append(int(id))
	assert(not peers.is_empty(), "co-op run without a roster")
	_revive.resize(peers.size())
	_goal.resize(peers.size())
	net.closed.connect(_on_closed)
	multiplayer.peer_disconnected.connect(_on_peer_left)


func _exit_tree() -> void:
	SpritePool.record = false


func local_slot() -> int:
	return maxi(peers.find(multiplayer.get_unique_id()), 0)


func hero(slot: int) -> String:
	return str(_roster[peers[slot]]["hero"])


func meta(slot: int) -> Dictionary:
	return NetSession.clean_meta(_roster[peers[slot]]["meta"])


func is_gone(slot: int) -> bool:
	return _gone.has(slot)


## After Arena.start(): every peer built the same nodes, so the pools line up by tree order.
func begin() -> void:
	for n in arena.find_children("*", "SpritePool", true, false):
		_pools.append(n as SpritePool)
	var mat := CanvasItemMaterial.new()
	mat.light_mode = CanvasItemMaterial.LIGHT_MODE_UNSHADED
	for i in peers.size():
		var tag := Label.new()
		tag.material = mat
		tag.add_theme_font_size_override("font_size", 8)
		tag.add_theme_color_override("font_color", SLOT_COLORS[i % SLOT_COLORS.size()])
		tag.position = Vector2(-20, -26)
		tag.size = Vector2(40, 10)
		tag.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		tag.text = "P%d" % (i + 1)
		arena.players[i].add_child(tag)
		_tags.append(tag)
	if is_host:
		arena.fx.log_events = true
		arena.sound.log_events = true
	else:
		net.report_loaded()


func _live(slot: int) -> bool:
	return slot == 0 or (not _gone.has(slot) and net.loaded.has(peers[slot]))


func _sender_slot() -> int:
	var s := peers.find(multiplayer.get_remote_sender_id())
	return s if s > 0 and not _gone.has(s) else -1


# --- host ---------------------------------------------------------------------------------

## Before the simulation: wait for loading peers, then switch pool recording on for snapshot frames.
func pre_step() -> bool:
	for i in range(1, peers.size()):
		if _live(i) or _gone.has(i):
			continue
		_wait -= arena.get_process_delta_time()
		if _wait > 0.0:
			return false
		_on_peer_left(peers[i])  # never loaded: play on without it
		multiplayer.multiplayer_peer.disconnect_peer(peers[i])
	_frame += 1
	SpritePool.record = _frame % SNAP_EVERY == 0
	if SpritePool.record:
		SpritePool.origin = _centroid().round()
		for p in _pools:
			p.rec.clear()
	return true


func post_step(dt: float) -> void:
	_update_downed(dt)
	if SpritePool.record:
		SpritePool.record = false
		_send_snapshot()


func _centroid() -> Vector2:
	var sum := Vector2.ZERO
	var count := 0
	for i in peers.size():
		if not _gone.has(i):
			sum += arena.players[i].position
			count += 1
	return sum / maxi(count, 1)


## Downed heroes get back up with half HP after a living friend stood next to them long enough.
func _update_downed(dt: float) -> void:
	for i in peers.size():
		var p := arena.players[i]
		if _gone.has(i) or not p.is_dead():
			_revive[i] = 0.0
			continue
		var helped := false
		for j in peers.size():
			var q := arena.players[j]
			if j != i and not _gone.has(j) and not q.is_dead() and q.position.distance_squared_to(p.position) < REVIVE_RANGE * REVIVE_RANGE:
				helped = true
		_revive[i] = clampf(_revive[i] + (dt if helped else -dt), 0.0, REVIVE_TIME)
		if _revive[i] >= REVIVE_TIME:
			_revive[i] = 0.0
			p.hp = p.max_hp * 0.5
			p.invuln = 2.0
			arena.fx.ring(p.position, 20.0, Color(1.0, 0.9, 0.5))
	for i in peers.size():
		_show_hero(i, _revive[i] / REVIVE_TIME)


func _send_snapshot() -> void:
	var recs: Array = []
	for p in _pools:
		recs.append(p.rec)
	var heroes := PackedFloat32Array()
	for i in peers.size():
		var p := arena.players[i]
		heroes.append_array([p.position.x, p.position.y, p.hp, p.max_hp, p.facing, float(p.stats["speed"]),
			p.invuln, _revive[i] / REVIVE_TIME, 1.0 if _gone.has(i) else 0.0, arena.levels[i], arena.xps[i], arena.gamble.golds[i]])
	var frac := -1.0
	var bi := arena.boss._find() if arena.boss.active else -1
	var bpos := arena.horde.pos[bi] if bi >= 0 else Vector2(NAN, NAN)
	if arena.boss.active:
		frac = arena.boss.hp_frac
	elif arena.fallen.active:
		frac = arena.fallen.hp_frac
	var hdr := PackedFloat32Array([arena.time, arena.kills, arena.realm, arena.stage,
		arena.gamble.curse_t, frac, SpritePool.origin.x, SpritePool.origin.y, bpos.x, bpos.y])
	var tags := PackedFloat32Array()  # x, y, affix per living champion
	for c in arena.horde.champions():
		tags.append_array([arena.horde.pos[c].x, arena.horde.pos[c].y - arena.horde.radius[c] * Horde.CHAMP_SCALE - 12.0, arena.horde.champ[c]])
	var data: Array = [hdr, heroes, recs, arena.gamble.spot_data(), arena.fx.events, arena.sound.events, arena.gamble.status, tags]
	arena.fx.events = []
	arena.sound.events = PackedStringArray()
	var raw := var_to_bytes(data)
	var bytes := raw.compress(FileAccess.COMPRESSION_ZSTD)
	snapshot_bytes = bytes.size()
	for i in range(1, peers.size()):
		if _live(i):
			_snapshot.rpc_id(peers[i], bytes, raw.size())


func event_all(kind: String, args: Array) -> void:
	for i in range(1, peers.size()):
		if _live(i):
			_event.rpc_id(peers[i], kind, args)


## A dialog for the hero in slot, on its own screen; every other peer watches it. Returns the answer.
func ask(slot: int, title: String, body: String, options: Array[String]) -> int:
	_qid += 1
	for i in range(1, peers.size()):
		if _live(i):
			_event.rpc_id(peers[i], "prompt", [title, body, options if i == slot else [], _qid])
	if slot == arena.local_slot:
		arena.hud.show_prompt(title, body, options)
		if arena.autopilot:
			return 0
		var k: int = await arena.hud.answered
		return k
	arena.hud.show_prompt(title, body, [])
	if not _live(slot):
		return maxi(options.size() - 1, 0)  # the last option is always the safe one
	_ask_slot = slot
	_ask_n = options.size()
	var i: int = await answered
	return i


## Dialog text without choices for everyone (slot reels spinning).
func show_all(title: String, body: String) -> void:
	arena.hud.show_prompt(title, body, [])
	event_all("prompt", [title, body, [], 0])


func send_offers(slot: int, offers: Array[String], owned: Dictionary) -> void:
	_event.rpc_id(peers[slot], "offers", [offers, owned])


func send_finish(victory: bool) -> void:
	SpritePool.record = false
	for i in range(1, peers.size()):
		if _live(i):
			var a := arena.arsenals[i]
			_event.rpc_id(peers[i], "finish", [victory, arena.time, arena.levels[i], arena.kills, arena.gods_beaten,
				a.weapons.duplicate(), a.passives.duplicate()])


func _on_peer_left(id: int) -> void:
	var slot := peers.find(id)
	if not is_host or slot <= 0 or _gone.has(slot):
		return
	_gone[slot] = true
	arena.drop_hero(slot)
	arena.hud.banner("P%d hat das Spiel verlassen" % (slot + 1))
	if _ask_slot == slot:
		_ask_slot = -1
		answered.emit(maxi(_ask_n - 1, 0))


@rpc("any_peer", "call_remote", "unreliable_ordered", 2)
func _hero_at(at: Vector2, aim: Vector2, facing: float) -> void:
	var slot := _sender_slot()
	if slot < 0 or not at.is_finite() or not aim.is_finite():
		return
	var p := arena.players[slot]
	if p.is_dead():
		return  # downed heroes stay where they fell
	p.position = at
	if aim.length_squared() > 0.01:
		p.aim = aim.normalized()
	if facing != 0.0:
		p.facing = signf(facing)
		p.sprite.flip_h = p.facing < 0.0


@rpc("any_peer", "reliable")
func _pick(id: String) -> void:
	var slot := _sender_slot()
	if slot > 0:
		arena.pick(slot, id)


@rpc("any_peer", "reliable")
func _answer(q: int, i: int) -> void:
	if q == _qid and _ask_slot >= 0 and _sender_slot() == _ask_slot:
		_ask_slot = -1
		answered.emit(clampi(i, 0, maxi(_ask_n - 1, 0)))


# --- client -------------------------------------------------------------------------------

func client_step(dt: float) -> void:
	var me := arena.player
	var move := Vector2.ZERO
	if not me.is_dead():
		move = arena._autopilot_move() if arena.autopilot else PlayerInput.move_vector()
	me.step(dt, move)
	_hero_at.rpc_id(1, me.position, me.aim, me.facing)
	if not _snap.is_empty():
		_apply(_snap)
		_snap = PackedByteArray()
	for i in peers.size():
		if i != arena.local_slot:
			var p := arena.players[i]
			p.position = p.position.lerp(_goal[i], minf(1.0, dt * 12.0))
	arena.follow(dt)
	arena.hud.refresh(arena.time, arena.level, int(arena.xp), GameData.xp_needed(arena.level), me.hp, me.max_hp, arena.kills)


func send_pick(id: String) -> void:
	_pick.rpc_id(1, id)


@rpc("authority", "call_remote", "unreliable_ordered", 1)
func _snapshot(bytes: PackedByteArray, size: int) -> void:
	if size > 0 and size <= MAX_SNAP:
		_snap = bytes
		_snap_size = size


## Draws one host snapshot. The bytes come from the network: check every shape before use.
func _apply(bytes: PackedByteArray) -> void:
	var data: Variant = bytes_to_var(bytes.decompress(_snap_size, FileAccess.COMPRESSION_ZSTD))
	if not (data is Array and data.size() == 8 and data[0] is PackedFloat32Array and data[0].size() == HDR
			and data[1] is PackedFloat32Array and data[1].size() == peers.size() * HERO_FLOATS
			and data[2] is Array and data[2].size() == _pools.size()):
		return
	var hdr: PackedFloat32Array = data[0]
	arena.time = hdr[0]
	arena.kills = int(hdr[1])
	var realm := clampi(int(hdr[2]), 0, GameData.REALMS.size() - 1)
	if realm != arena.realm or int(hdr[3]) != arena.stage:
		arena.show_realm(realm, int(hdr[3]))
	arena.gamble.curse_t = hdr[4]
	if hdr[5] >= 0.0:
		arena.hud.boss_hp(maxf(hdr[5], 0.001))
	elif _boss_frac >= 0.0:
		arena.hud.boss_hp(0.0)
	_boss_frac = hdr[5]
	boss_at = null if is_nan(hdr[8]) else Vector2(hdr[8], hdr[9])
	var h: PackedFloat32Array = data[1]
	for i in peers.size():
		var o := i * HERO_FLOATS
		var p := arena.players[i]
		p.hp = h[o + 2]
		p.max_hp = h[o + 3]
		p.invuln = h[o + 6]
		p.visible = h[o + 8] == 0.0
		if i == arena.local_slot:
			p.stats["speed"] = h[o + 5]
			arena.level = int(h[o + 9])
			arena.xp = h[o + 10]
			arena.gamble.golds[i] = int(h[o + 11])
		else:
			_goal[i] = Vector2(h[o], h[o + 1])
			p.facing = h[o + 4]
			p.sprite.flip_h = p.facing < 0.0
		_show_hero(i, h[o + 7])
	var origin := Vector2(hdr[6], hdr[7])
	for k in _pools.size():
		if data[2][k] is PackedInt32Array:
			_pools[k].put_packed(data[2][k], origin)
	_sync_spots(data[3])
	if data[4] is Array:
		arena.fx.replay(data[4])
	if data[5] is PackedStringArray:
		for id in data[5]:
			if Sound.SFX.has(id):
				arena.sound.play(id)
	arena.gamble.status = str(data[6])
	arena.fx.tags.clear()
	if data[7] is PackedFloat32Array and data[7].size() % 3 == 0:
		var t: PackedFloat32Array = data[7]
		for o in range(0, t.size(), 3):
			var a := int(t[o + 2])
			if a > 0 and a < Horde.AFFIXES.size():
				arena.fx.tags.append([Vector2(t[o], t[o + 1]), Horde.AFFIXES[a]])
	arena.hud.set_status(arena.gamble.status_for(arena.gamble.golds[arena.local_slot]))
	arena.tint_realm()


func _show_hero(slot: int, revive: float) -> void:
	var p := arena.players[slot]
	p.modulate = DOWN_TINT if p.is_dead() else Color.WHITE
	_tags[slot].text = "P%d" % (slot + 1) if not p.is_dead() else "P%d %d%%" % [slot + 1, roundi(revive * 100.0)]


func _sync_spots(list: Variant) -> void:
	if not list is PackedFloat32Array:
		return
	var keep := {}
	for j in range(0, list.size() - 2, 3):
		var at := Vector2(list[j + 1], list[j + 2]).round()
		var kind: String = Gamble.SPOT_KINDS[clampi(int(list[j]), 0, Gamble.SPOT_KINDS.size() - 1)]
		var key := "%s:%d:%d" % [kind, at.x, at.y]
		keep[key] = true
		if not _spots.has(key):
			_spots[key] = arena.make_spot(kind, at)
	for key: String in _spots.keys():
		if not keep.has(key):
			_spots[key].queue_free()
			_spots.erase(key)


@rpc("authority", "reliable")
func _event(kind: String, args: Array) -> void:
	match kind:
		"pause":
			get_tree().paused = bool(args[0])
		"boss":
			arena.hud.show_boss(str(args[0]), bool(args[1]))
			if args[1]:
				arena.sound.music("boss")
		"landmark":
			var li := int(args[0])
			if li >= 0 and li < arena.map.landmarks.size():
				arena.map.use_landmark(arena.map.landmarks[li])
				if int(args[1]) == arena.local_slot:
					arena.hud.banner(GameData.LANDMARKS[arena.map.landmarks[li]["kind"]]["name"])
		"memory":
			var m := str(args[0])
			if GameData.MEMORIES.has(m) and not Save.memories.has(m):
				Save.memories.append(m)
		"prompt":
			_show_prompt(args)
		"hide_prompt":
			arena.hud.hide_prompt()
		"banner":
			arena.hud.banner(str(args[0]))
		"offers":
			_show_offers(args)
		"finish":
			_finish(args)


func _show_prompt(args: Array) -> void:
	var opts: Array[String] = []
	for o: Variant in args[2]:
		opts.append(str(o))
	arena.hud.show_prompt(str(args[0]), str(args[1]), opts)
	if opts.is_empty():
		return
	var q := int(args[3])
	var i: int = 0
	if not arena.autopilot:
		i = await arena.hud.answered
	_answer.rpc_id(1, q, i)


func _show_offers(args: Array) -> void:
	var offers: Array[String] = []
	for o: Variant in args[0]:
		offers.append(str(o))
	if offers.is_empty():
		return
	arena.sound.play("levelup", 0.0)
	if arena.autopilot:
		send_pick(arena._bot_pick(offers))
	else:
		arena.hud.show_offers(offers, args[1] if args[1] is Dictionary else {})


func _finish(args: Array) -> void:
	arena.time = float(args[1])
	arena.level = int(args[2])
	arena.kills = int(args[3])
	arena.gods_beaten = int(args[4])
	if args[5] is Dictionary and args[6] is Dictionary:
		arena.arsenal.weapons = args[5]
		arena.arsenal.passives = args[6]
	arena._finish(bool(args[0]))


func _on_closed(reason: String) -> void:
	if not arena.over:
		arena.hud.banner(reason)
		arena._finish(false)
