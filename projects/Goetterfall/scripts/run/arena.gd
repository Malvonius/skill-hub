extends Node2D
## One run: builds the dark world in code and drives player, horde, weapons, souls and HUD.
## step(dt) is public so tests can simulate a run frame by frame without rendering.

const SPAWN_RING := 390.0
const HORDE_CAP := 1500
const WIN_TIME := 600.0  # M1 goal: survive 10 minutes
const DARKNESS := Color(0.3, 0.25, 0.38)

## Tests set this before adding the arena: fixed seed, moves in a circle, takes the first offer.
var autopilot := false
var rng := RandomNumberGenerator.new()
var time := 0.0
var kills := 0
var level := 1
var xp := 0
var over := false
var won := false

var player: Player
var horde: Horde
var arsenal: Arsenal
var souls: Souls
var fx: Fx
var hud: Hud
var _ground: Sprite2D
var _spawn_acc := 0.0
var _pending := 0
var _contact := PackedInt32Array()


func _ready() -> void:
	if autopilot:
		rng.seed = 1
	else:
		rng.randomize()
	var dark := CanvasModulate.new()
	dark.color = DARKNESS
	add_child(dark)

	_ground = Sprite2D.new()
	_ground.texture = load("res://art/ground.png")
	_ground.texture_repeat = CanvasItem.TEXTURE_REPEAT_ENABLED
	_ground.region_enabled = true
	_ground.region_rect = Rect2(0, 0, 1024, 1024)
	_ground.z_index = -10
	add_child(_ground)

	souls = Souls.new()
	add_child(souls)
	souls.setup()
	horde = Horde.new()
	add_child(horde)
	horde.setup(HORDE_CAP)
	horde.died.connect(_on_enemy_died)
	player = Player.new()
	add_child(player)
	player.setup(GameData.CHARACTERS["sigrun"])
	player.z_index = 5
	fx = Fx.new()
	add_child(fx)
	arsenal = Arsenal.new()
	add_child(arsenal)
	arsenal.z_index = 10
	arsenal.setup(player, horde, fx, rng)
	arsenal.apply(player.def["weapon"])

	var cam := Camera2D.new()
	player.add_child(cam)
	cam.position_smoothing_enabled = true
	cam.position_smoothing_speed = 8.0
	player.add_child(_make_light())

	hud = Hud.new()
	add_child(hud)
	hud.picked.connect(_on_pick)
	hud.restart.connect(_on_restart)


func _make_light() -> PointLight2D:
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
	var light := PointLight2D.new()
	light.texture = tex
	light.texture_scale = 2.4
	light.energy = 1.1
	light.color = Color(1.0, 0.86, 0.66)
	return light


func _process(delta: float) -> void:
	if not autopilot:
		step(minf(delta, 1.0 / 20.0))


func step(dt: float) -> void:
	if over:
		return
	time += dt
	var move := _autopilot_move() if autopilot else PlayerInput.move_vector()
	player.step(dt, move)
	_spawn(dt)
	horde.step(dt, player.position)
	arsenal.step(dt)
	_contact_damage()
	horde.compact()
	horde.render(player.position)
	var gained := souls.step(dt, player.position, player.magnet_radius())
	souls.render()
	fx.step(dt)
	_ground.position = (player.position / 32.0).floor() * 32.0
	if gained > 0:
		_gain_xp(gained)
	if player.is_dead():
		_finish(false)
	elif time >= WIN_TIME:
		_finish(true)
	hud.refresh(time, level, xp, GameData.xp_needed(level), player.hp, player.max_hp, kills)


## Spawn rate and toughness grow with time; wolves from 1 min, trolls from 2 min.
func _spawn(dt: float) -> void:
	_spawn_acc += dt * (1.0 + time * 0.03)
	var hp_mult := 1.0 + time / 120.0
	while _spawn_acc >= 1.0:
		_spawn_acc -= 1.0
		var roll := rng.randf()
		var k := GameData.DRAUGR
		if time > 120.0 and roll < 0.07:
			k = GameData.TROLL
		elif time > 60.0 and roll < 0.35:
			k = GameData.WOLF
		var at := player.position + Vector2.from_angle(rng.randf() * TAU) * SPAWN_RING
		if not horde.spawn(k, at, hp_mult):
			_spawn_acc = 0.0
			break


## Test bot: flee from nearby enemies, otherwise wander in a wide circle.
func _autopilot_move() -> Vector2:
	var away := Vector2.ZERO
	for e in horde.query(player.position, 70.0, _contact):
		away += (player.position - horde.pos[e]).normalized()
	if away.length_squared() > 0.01:
		return (away.normalized() + Vector2.from_angle(time * 0.3) * 0.5).normalized()
	return Vector2.from_angle(time * 0.3)


func _contact_damage() -> void:
	var worst := 0.0
	for e in horde.query(player.position, 5.0, _contact):
		worst = maxf(worst, horde.dmg[e])
	player.hurt(worst)


func _on_enemy_died(k: int, at: Vector2) -> void:
	kills += 1
	souls.drop(at, int(GameData.ENEMIES[k]["xp"]))
	fx.puff(at, Color(0.5, 0.8, 1.0))


func _gain_xp(amount: int) -> void:
	xp += amount
	while xp >= GameData.xp_needed(level):
		xp -= GameData.xp_needed(level)
		level += 1
		_pending += 1
	if _pending > 0 and not hud.choosing:
		_offer()


func _offer() -> void:
	var offers := arsenal.roll_offers(3)
	if autopilot:
		_on_pick(offers[0])
		return
	get_tree().paused = true
	hud.show_offers(offers, arsenal.weapons.merged(arsenal.passives))


func _on_pick(id: String) -> void:
	arsenal.apply(id)
	_pending -= 1
	hud.hide_offers()
	if _pending > 0:
		_offer()
	else:
		get_tree().paused = false


func _finish(victory: bool) -> void:
	over = true
	won = victory
	hud.hide_offers()
	hud.show_end(victory, time, level, kills)


func _on_restart() -> void:
	get_tree().paused = false
	get_tree().reload_current_scene()
