class_name Arena
extends Node2D
## One run in realm 1 (Niflheim): builds the dark world in code and drives player, horde,
## weapons, souls, boss and HUD. step(dt) is public so tests can simulate a run without rendering.

const SPAWN_RING := 390.0
const HORDE_CAP := 1500
const BOSS_RESERVE := 64  # slots kept free so the god and her summons always fit
const REALM_TIME := 480.0  # Hel rises after 8 minutes; 6 realms -> 45-55 min runs (GDD)
const PATH_REALMS := 4  # realms before Kronos; one of the middle four is skipped each run
const REALM_STEP := 160.0  # each later realm starts as hard as ~2.7 minutes more of the last
const PROP_CHUNK := 256.0
const PROP_REACH := 2  # chunks kept around the player in each direction
const SHAKE_TIME := 0.15
const CURSE_TINT := Color(0.42, 0.16, 0.2)
const CHEST_CHANCE := 0.12  # per troll
const COIN_CHANCE := 0.04  # per small enemy

## Tests set these before adding the arena: fixed seed, bot movement, first offer taken.
var autopilot := false
var start_character := ""
var rng := RandomNumberGenerator.new()
var time := 0.0
var realm := 0
var stage := 0  # realms entered before this one; drives difficulty, not the realm index
var visited: Array[int] = [0]
var path_plan: Array[int] = []  # tests: a fixed route instead of the choice
var realm_time := 0.0
var gods_beaten := 0
var kills := 0
var level := 1
var xp := 0.0
var over := false
var won := false
var started := false

var player: Player
var horde: Horde
var arsenal: Arsenal
var souls: Souls
var coins: Souls
var gamble: Gamble
var boss: Boss
var fallen: Boss  # last run's dead hero, back as a mini-boss with its build
var ash_earned := 0
var _ash_bonus := 0
var _fallen_def := {}
var fx: Fx
var hud: Hud
var _cam: Camera2D
var _dark: CanvasModulate
var _ground: Sprite2D
var _spawn_acc := 0.0
var _pending := 0
var _contact := PackedInt32Array()
var _bursts := PackedVector2Array()
var sound: Sound
var options: OptionsMenu
var _last_hp := 0.0
var _shake := 0.0
var _props := {}  # chunk key -> Node2D
var _prop_t := 0.0
var _rune_tex: Texture2D
var _shrine_tex: Texture2D
var _chest_tex: Texture2D
var _light_tex: GradientTexture2D


func _ready() -> void:
	sound = Sound.new()
	add_child(sound)
	if autopilot:
		rng.seed = 1
	else:
		rng.randomize()
	_dark = CanvasModulate.new()
	add_child(_dark)
	_light_tex = _make_light_texture()
	_rune_tex = load("res://art/runestone.png")
	_shrine_tex = load("res://art/shrine.png")
	_chest_tex = load("res://art/chest.png")

	_ground = Sprite2D.new()
	_ground.texture = load("res://art/ground.png")
	_ground.texture_repeat = CanvasItem.TEXTURE_REPEAT_ENABLED
	_ground.region_enabled = true
	_ground.region_rect = Rect2(0, 0, 1024, 1024)
	_ground.z_index = -10
	add_child(_ground)
	_apply_realm()

	souls = Souls.new()
	add_child(souls)
	souls.setup()
	coins = Souls.new()
	add_child(coins)
	coins.setup("res://art/coin.png", 300)
	gamble = Gamble.new()
	add_child(gamble)
	gamble.setup(self)
	horde = Horde.new()
	add_child(horde)
	horde.setup(HORDE_CAP)
	horde.died.connect(_on_enemy_died)
	player = Player.new()
	player.z_index = 5
	add_child(player)
	fx = Fx.new()
	add_child(fx)
	arsenal = Arsenal.new()
	arsenal.z_index = 10
	add_child(arsenal)
	boss = Boss.new()
	add_child(boss)
	boss.defeated.connect(_on_boss_defeated)
	fallen = Boss.new()
	fallen.fallen = true
	add_child(fallen)
	fallen.defeated.connect(_on_fallen_defeated)
	if not autopilot:
		Save.load_game()
	if start_character == "":
		start_character = Save.next_character

	options = OptionsMenu.new()
	add_child(options)
	options.closed.connect(func() -> void: get_tree().paused = false)
	options.give_up.connect(func() -> void: _finish(false))
	hud = Hud.new()
	add_child(hud)
	hud.picked.connect(_on_pick)
	hud.restart.connect(_on_restart)
	hud.chosen.connect(start)
	if Save.resume and not Save.run.is_empty():
		Save.resume = false
		start(str(Save.run["character"]))
		restore(Save.run)
	elif autopilot or start_character != "":
		start(start_character if start_character != "" else "sigrun")
	else:
		hud.show_select()


## Builds the chosen hero; the run clock starts now.
func start(character_id: String) -> void:
	var meta := Save.rune_bonus()
	player.setup(GameData.CHARACTERS[character_id], meta)
	player.def_id = character_id
	arsenal.setup(player, horde, fx, rng)
	arsenal.apply(player.def["weapon"])
	gamble.gold = int(meta.get("gold", 0.0))
	boss.setup(horde, player, rng)
	fallen.setup(horde, player, rng)
	_fallen_def = Save.fallen.duplicate(true)
	_apply_realm()
	_cam = Camera2D.new()
	_cam.position_smoothing_enabled = true
	_cam.position_smoothing_speed = 8.0
	player.add_child(_cam)
	player.add_child(_make_light(Color(1.0, 0.86, 0.66), 2.4, 1.1))
	started = true


func _make_light_texture() -> GradientTexture2D:
	var grad := Gradient.new()
	grad.set_color(0, Color(1, 1, 1, 1))
	grad.set_color(1, Color(1, 1, 1, 0))
	var tex := GradientTexture2D.new()
	tex.gradient = grad
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.5)
	tex.fill_to = Vector2(1.0, 0.5)
	tex.width = 256
	tex.height = 256
	return tex


func _make_light(color: Color, scale_f: float, energy: float) -> PointLight2D:
	var light := PointLight2D.new()
	light.texture = _light_tex
	light.texture_scale = scale_f
	light.energy = energy
	light.color = color
	return light


func _process(delta: float) -> void:
	if not autopilot:
		step(minf(delta, 1.0 / 20.0))


func step(dt: float) -> void:
	if over or not started:
		return
	time += dt
	realm_time += dt
	var move := _autopilot_move() if autopilot else PlayerInput.move_vector()
	player.step(dt, move)
	_spawn(dt)
	horde.step(dt, player.position)
	arsenal.step(dt)
	boss.step(dt)
	fallen.step(dt)
	if over:  # boss died this frame
		return
	_contact_damage()
	horde.compact()
	horde.render(player.position)
	var gained := souls.step(dt, player.position, player.magnet_radius())
	souls.render()
	var coin := coins.step(dt, player.position, player.magnet_radius())
	if coin > 0:
		sound.play("coin")
	gamble.gold += coin * (2 if arsenal.blessings.has("goldrausch") else 1)
	if player.hp < _last_hp - 0.5:
		sound.play("hurt")
	_last_hp = player.hp
	coins.render()
	gamble.step(dt)
	var dark: Color = GameData.REALMS[realm]["dark"]
	_dark.color = dark.lerp(CURSE_TINT, 0.6) if gamble.curse_t > 0.0 else dark
	fx.step(dt)
	_ground.position = (player.position / 32.0).floor() * 32.0
	_update_camera(dt)
	_prop_t -= dt
	if _prop_t <= 0.0:
		_prop_t = 0.25
		_update_props()
	if gained > 0:
		sound.play("soul")
		_gain_xp(gained * float(player.stats["growth"]))
	_burst_souls()
	if player.is_dead() and arsenal.blessings.get("valhall", 0) == 1:
		arsenal.blessings["valhall"] = 0  # spent, and never offered again
		player.hp = player.max_hp * 0.5
		player.invuln = 2.0
		hud.banner("Walhall ruft dich zurück!")
	if player.is_dead():
		_finish(false)
	hud.refresh(time, level, int(xp), GameData.xp_needed(level), player.hp, player.max_hp, kills)
	if boss.active:
		hud.boss_hp(boss.hp_frac)
	elif fallen.active:
		hud.boss_hp(fallen.hp_frac)


## Spawn rate and toughness grow with realm time (later realms start harder). The realm's god at REALM_TIME.
func _spawn(dt: float) -> void:
	_spawn_fallen()
	var def: Dictionary = GameData.REALMS[realm]
	if realm_time >= REALM_TIME and not boss.active and boss.max_hp <= 1.0:
		boss.kind = def["boss"]
		boss.summon_kind = def["summon"]
		boss.pattern = def["pattern"]
		if boss.spawn(player.position + Vector2(0, -200), 1.0):
			hud.show_boss(GameData.ENEMIES[boss.kind]["name"])
			_shake = 0.6
			sound.play("roar", 0.0)
			sound.music("boss")
	# Difficulty stops growing once the god is due, so a long boss fight never drowns in tougher fodder.
	var t := minf(realm_time, REALM_TIME) + stage * REALM_STEP
	var rate := (1.0 + t * 0.03) * gamble.spawn_mult()
	if boss.active:
		rate *= 0.3
	_spawn_acc += dt * rate
	var hp_mult := (1.0 + t / 240.0) * gamble.hp_mult()
	var waves: Array = def["waves"]
	var total := 0.0
	for w: Array in waves:
		if realm_time >= float(w[0]):
			total += float(w[2])
	while _spawn_acc >= 1.0:
		_spawn_acc -= 1.0
		if horde.n >= HORDE_CAP - BOSS_RESERVE:
			_spawn_acc = 0.0
			break
		var roll := rng.randf() * total
		var k: int = waves[0][1]
		for w: Array in waves:
			if realm_time >= float(w[0]):
				roll -= float(w[2])
				if roll < 0.0:
					k = w[1]
					break
		horde.spawn(k, player.position + Vector2.from_angle(rng.randf() * TAU) * SPAWN_RING, hp_mult)


## Test bot: a fair stand-in for a player. Pushed away from close enemies and boss bolts,
## pulled toward nearby souls, otherwise wanders in a wide circle.
func _autopilot_move() -> Vector2:
	var p := player.position
	var steer := Vector2.ZERO
	for e in horde.query(p, 60.0, _contact):
		var d := p - horde.pos[e]
		steer += d.normalized() * (1.0 - d.length() / 70.0) * 3.0
	for b: Boss in [boss, fallen]:
		for q in b._bolt_pos:
			var d := p - q
			if d.length_squared() < 40.0 * 40.0:
				steer += d.normalized() * 4.0
	var best := Vector2.ZERO
	var best_d := 220.0 * 220.0
	for i in souls.n:
		var d := souls.pos[i].distance_squared_to(p)
		if d < best_d:
			best_d = d
			best = souls.pos[i] - p
	if best != Vector2.ZERO:
		steer += best.normalized()
	if boss.active:  # keep the god in weapon range, but not in contact
		var to := horde.pos[boss._index] - p
		steer += to.normalized() * clampf((to.length() - 110.0) / 60.0, -1.5, 1.5)
	if steer.length_squared() < 0.04:
		return Vector2.from_angle(time * 0.3)
	return steer.normalized()


func _contact_damage() -> void:
	var worst := 0.0
	var touching := horde.query(player.position, 5.0, _contact)
	for e in touching:
		worst = maxf(worst, horde.dmg[e])
	if player.hurt(worst):
		_shake = SHAKE_TIME
		var thorns := float(player.stats["thorns"])
		if thorns > 0.0:
			for e in touching:
				horde.hit(e, thorns, (horde.pos[e] - player.position).normalized() * 80.0)


func _update_camera(dt: float) -> void:
	_shake = maxf(0.0, _shake - dt)
	_cam.offset = Vector2(rng.randf_range(-2, 2), rng.randf_range(-2, 2)).round() if _shake > 0.0 and Save.options["shake"] else Vector2.ZERO


## Rune stones with a cold glow, placed per chunk from a hash so the moor looks the same when you return.
func _update_props() -> void:
	var c := (player.position / PROP_CHUNK).floor()
	var keep := {}
	for dx in range(-PROP_REACH, PROP_REACH + 1):
		for dy in range(-PROP_REACH, PROP_REACH + 1):
			var cx := int(c.x) + dx
			var cy := int(c.y) + dy
			var key := (cx + 32768) * 65536 + (cy + 32768)
			keep[key] = true
			if _props.has(key):
				continue
			var h := hash(key)
			var at := Vector2(cx, cy) * PROP_CHUNK + Vector2(h % 200 + 28, (h / 200) % 200 + 28)
			var prop: Node2D = null
			if h % 7 == 3 and not gamble.is_used(key) and (cx != 0 or cy != 0):
				prop = _make_prop(_shrine_tex, at, Color(1.0, 0.3, 0.25), 0.9)
				gamble.add_spot("shrine", at, prop, key)
			elif h % 3 == 0:
				prop = _make_prop(_rune_tex, at, GameData.REALMS[realm]["light"], 0.7)
			_props[key] = prop
	for key in _props.keys():
		if not keep.has(key):
			gamble.remove_chunk(key)
			if _props[key] != null:
				_props[key].queue_free()
			_props.erase(key)


func _make_prop(tex: Texture2D, at: Vector2, light: Color, light_scale: float) -> Sprite2D:
	var s := Sprite2D.new()
	s.texture = tex
	s.position = at
	s.z_index = -5
	s.add_child(_make_light(light, light_scale, 0.8))
	add_child(s)
	return s


func _on_enemy_died(k: int, at: Vector2) -> void:
	kills += 1
	sound.play("kill", 0.2)
	if arsenal.blessings.has("blutdurst") and kills % 20 == 0:
		player.heal(4.0)
	if arsenal.blessings.has("seelenbrand") and _bursts.size() < 64 and rng.randf() < 0.15:
		_bursts.append(at)  # exploded next frame: hitting inside this signal would recurse
	souls.drop(at, int(GameData.ENEMIES[k]["xp"]))
	if GameData.ENEMIES[k].get("elite", false):
		coins.drop(at + Vector2(4, 0), 5)
		if rng.randf() < CHEST_CHANCE:
			gamble.add_spot("chest", at, _make_prop(_chest_tex, at, Color(0.7, 0.4, 1.0), 0.6))
	elif rng.randf() < COIN_CHANCE:
		coins.drop(at, 1)
	fx.puff(at, Color(0.5, 0.8, 1.0))


## The fallen hero rises at the minute it died last run (clamped into the realm).
func _spawn_fallen() -> void:
	if _fallen_def.is_empty() or fallen.max_hp > 1.0:
		return
	if realm_time < clampf(float(_fallen_def.get("time", 60.0)), 45.0, REALM_TIME - 60.0):
		return
	var id: String = _fallen_def["character"]
	fallen.kind = GameData.fallen_kind(id)
	fallen.fan = 2 + (_fallen_def.get("weapons", {}) as Dictionary).size()
	var lv := int(_fallen_def.get("level", 1))
	if fallen.spawn(player.position + Vector2(-220, 0), 1.0 + lv * 0.15):
		hud.show_boss(GameData.ENEMIES[fallen.kind]["name"])
		_shake = 0.4
		sound.play("roar")


## Beating your old self returns its first weapon and half of the ash it carried.
func _on_fallen_defeated(at: Vector2) -> void:
	fx.ring(at, 50.0, Color(1.0, 0.8, 0.4))
	var weapons: Dictionary = _fallen_def.get("weapons", {})
	if not weapons.is_empty():
		arsenal.apply(str(weapons.keys()[0]))
	_ash_bonus += int(_fallen_def.get("ash", 0)) / 2
	_fallen_def = {}
	Save.fallen = {}
	if not boss.active:
		hud.boss_hp(0.0)
	gamble._say("Dein altes Ich ruht. Beute zurück!")


## A god falls: keep its memory, then go deeper or go home with the ash (last realm ends the run).
func _on_boss_defeated(at: Vector2) -> void:
	sound.play("godfall", 0.0)
	fx.ring(at, 80.0, Color(0.8, 0.6, 1.0))
	hud.boss_hp(0.0)
	gods_beaten += 1
	var memory: String = GameData.REALMS[realm]["memory"]
	if not Save.memories.has(memory):
		Save.memories.append(memory)
	if realm == final_realm():
		_finish(true)
		return
	var paths := next_paths()
	var options: Array[String] = []
	for r in paths:
		options.append("%s – %s" % [GameData.REALMS[r]["name"], String(GameData.ENEMIES[GameData.REALMS[r]["boss"]]["name"]).get_slice(",", 0)])
	options.append("Heimkehren")
	var choice := 0
	if not autopilot:
		get_tree().paused = true
		hud.show_prompt("%s ist gefallen" % GameData.ENEMIES[boss.kind]["name"],
			"Wähle deinen Weg: härtere Feinde, mehr Asche.\nHeimkehren: Asche sicher, Lauf endet.", options)
		choice = await hud.answered
		hud.hide_prompt()
		get_tree().paused = false
	if choice >= paths.size():
		_finish(true)
	else:
		enter_realm(paths[choice])


## Kronos waits in the last realm; a run takes PATH_REALMS realms before him.
func final_realm() -> int:
	return GameData.REALMS.size() - 1


## One or two unvisited realms to choose from; only the final realm once the path is long enough.
func next_paths() -> Array[int]:
	if not path_plan.is_empty():
		return [path_plan.pop_front()]
	var open: Array[int] = []
	for r in range(1, final_realm()):
		if not visited.has(r):
			open.append(r)
	if visited.size() >= PATH_REALMS or open.is_empty():
		return [final_realm()]
	for i in range(open.size() - 1, 0, -1):
		var j := rng.randi_range(0, i)
		var t := open[i]
		open[i] = open[j]
		open[j] = t
	return open.slice(0, 2)


## Next realm: clear the field, keep hero and build; the fallen hero follows you down.
func enter_realm(index: int) -> void:
	realm = index
	stage = visited.size()
	visited.append(index)
	realm_time = 0.0
	_spawn_acc = 0.0
	horde.n = 0
	boss.reset()
	fallen.reset()
	souls.vacuum()
	for key in _props.keys():
		gamble.remove_chunk(key)
		if _props[key] != null:
			_props[key].queue_free()
	_props.clear()
	_apply_realm()
	if not autopilot:
		Save.run = snapshot()
		Save.save_game()


## The run at a realm entry: hero, build and progress. JSON-safe (ints come back as floats).
func snapshot() -> Dictionary:
	return {"character": player.def_id, "weapons": arsenal.weapons.duplicate(), "passives": arsenal.passives.duplicate(),
		"evolved": arsenal.evolved.keys(), "blessings": arsenal.blessings.duplicate(), "level": level, "xp": xp,
		"time": time, "kills": kills, "gods": gods_beaten, "gold": gamble.gold, "hp": player.hp,
		"visited": visited.duplicate(), "ash_bonus": _ash_bonus}


## Continue a snapshot after start(): rebuild the build, then enter its realm afresh.
func restore(d: Dictionary) -> void:
	arsenal.weapons.clear()
	arsenal.passives.clear()
	arsenal.blessings.clear()
	arsenal.evolved.clear()
	for group: String in ["weapons", "passives"]:
		var levels: Dictionary = d.get(group, {})
		for id: String in levels:
			if GameData.is_weapon(id) or GameData.is_passive(id):
				for k in int(levels[id]):
					arsenal.apply(id)
	var bl: Dictionary = d.get("blessings", {})
	for id: String in bl:
		if GameData.is_blessing(id):
			arsenal.apply(id)
			arsenal.blessings[id] = int(bl[id])  # keeps a spent Walhall spent
	for id: Variant in d.get("evolved", []):
		if arsenal.weapons.has(str(id)):
			arsenal.evolved[str(id)] = true
	level = int(d.get("level", 1))
	xp = float(d.get("xp", 0.0))
	time = float(d.get("time", 0.0))
	kills = int(d.get("kills", 0))
	gods_beaten = int(d.get("gods", 0))
	gamble.gold = int(d.get("gold", 0))
	_ash_bonus = int(d.get("ash_bonus", 0))
	visited.clear()
	for r: Variant in d.get("visited", [0]):
		visited.append(int(r))
	var here: int = visited.pop_back() if visited.size() > 1 else 0
	if here == 0:
		visited = [0]
	else:
		enter_realm(here)
	player.hp = clampf(float(d.get("hp", player.max_hp)), 1.0, player.max_hp)


func _apply_realm() -> void:
	sound.music("norse" if realm < 3 else "greek")
	var def: Dictionary = GameData.REALMS[realm]
	_dark.color = def["dark"]
	_ground.self_modulate = def["ground"]
	if hud != null:
		hud.banner("Reich %d: %s" % [stage + 1, def["name"]])


## Free level-up choices from gambling; queued like normal level-ups.
## Also flushes level-ups that waited while a gambling dialog was open (count 0).
func grant_levelups(count: int) -> void:
	_pending += count
	if _pending > 0 and not hud.choosing and not gamble.busy:
		_offer()


func _gain_xp(amount: float) -> void:
	xp += amount
	while xp >= GameData.xp_needed(level):
		xp -= GameData.xp_needed(level)
		level += 1
		_pending += 1
	if _pending > 0 and not hud.choosing and not gamble.busy:
		_offer()


## Seelenbrand: queued death bursts hurt enemies around them.
func _burst_souls() -> void:
	var pending := _bursts
	_bursts = PackedVector2Array()
	for at in pending:
		for e in horde.query(at, 28.0, _contact):
			horde.hit(e, 15.0 * float(player.stats["might"]) * (1.0 + stage), Vector2.ZERO)
		fx.ring(at, 28.0, Color(0.5, 0.9, 1.0))


func _offer() -> void:
	sound.play("levelup", 0.0)
	var offers := arsenal.roll_offers(3)
	if autopilot:
		_on_pick(_bot_pick(offers))
		return
	get_tree().paused = true
	hud.show_offers(offers, arsenal.weapons.merged(arsenal.passives))


## Test bot taste: level owned weapons first, then new weapons, then passives.
func _bot_pick(offers: Array[String]) -> String:
	var best := offers[0]
	var best_score := -1
	for id in offers:
		var score := 0
		if GameData.is_weapon(id):
			score = 3 if arsenal.weapons.has(id) else (2 if arsenal.weapons.size() < 3 else 0)
		elif GameData.is_passive(id):
			score = 1
		elif GameData.is_blessing(id):
			score = 2
		if score > best_score:
			best_score = score
			best = id
	return best


func _on_pick(id: String) -> void:
	arsenal.apply(id)
	_pending -= 1
	hud.hide_offers()
	if _pending > 0:
		_offer()
	else:
		get_tree().paused = false


func _finish(victory: bool) -> void:
	sound.play("win" if victory else "curse", 0.0)
	over = true
	won = victory
	hud.hide_offers()
	get_tree().paused = false
	ash_earned = Save.ash_for_run(kills, level, gods_beaten) + _ash_bonus
	Save.ash += ash_earned
	Save.run = {}
	if not victory:
		Save.fallen = {"character": player.def_id, "weapons": arsenal.weapons.duplicate(),
			"passives": arsenal.passives.duplicate(), "time": time, "level": level, "ash": ash_earned}
	if not autopilot:
		Save.save_game()
	var title := ""
	if victory and gods_beaten == GameData.REALMS.size():
		title = GameData.TRUE_ENDING if Save.memories.size() >= GameData.MEMORIES.size() else GameData.ENDING
	hud.show_end(victory, time, level, kills, ash_earned, title)


## Esc pauses the run with the options menu, unless a choice or dialog is already open.
func _unhandled_input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key == null or not key.pressed or key.echo or key.keycode != KEY_ESCAPE:
		return
	if started and not over and not hud.choosing and not gamble.busy and not get_tree().paused and not options.is_open():
		get_tree().paused = true
		options.open(true)
		get_viewport().set_input_as_handled()


func _on_restart() -> void:
	get_tree().paused = false
	get_tree().change_scene_to_file("res://scenes/hub.tscn")
