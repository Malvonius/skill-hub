class_name Arena
extends Node2D
## One run in realm 1 (Niflheim): builds the dark world in code and drives player, horde,
## weapons, souls, boss and HUD. step(dt) is public so tests can simulate a run without rendering.

const SPAWN_RING := 450.0  # just past the corner of the zoomed-out view
const CAM_ZOOM := 0.85  # 64 px figures: step back so the horde still fits
const HORDE_CAP := 1500
const BOSS_RESERVE := 64  # slots kept free so the god and her summons always fit
const ELITE_HP := 4.0
const BLAST_RADIUS := 56.0  # Explosiv champion: death blast
const BLAST_DMG := 22.0  # times the horde damage scale
const SUMMON_EVERY := 4  # seconds between Beschwörer minions
const REALM_TIME := 480.0  # Hel rises after 8 minutes; 6 realms -> 45-55 min runs (GDD)
const PATH_REALMS := 4  # realms before Kronos; one of the middle four is skipped each run
const REALM_STEP := 220.0  # each later realm starts as hard as ~3.7 minutes more of the last
const PROP_CHUNK := 256.0
## Drifting ground fog in world space (fbm value noise), tinted per realm, ignores the darkness.
const FOG_SHADER := """
shader_type canvas_item;
render_mode unshaded;
uniform vec4 tint : source_color = vec4(0.6, 0.7, 0.9, 0.16);
varying vec2 world;
void vertex() { world = (MODEL_MATRIX * vec4(VERTEX, 0.0, 1.0)).xy; }
float h(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float n(vec2 p) {
	vec2 i = floor(p); vec2 f = fract(p); f = f * f * (3.0 - 2.0 * f);
	return mix(mix(h(i), h(i + vec2(1, 0)), f.x), mix(h(i + vec2(0, 1)), h(i + vec2(1, 1)), f.x), f.y);
}
void fragment() {
	vec2 p = world / 140.0 + vec2(TIME * 0.05, TIME * 0.02);
	float v = n(p) * 0.55 + n(p * 2.1 - TIME * 0.03) * 0.3 + n(p * 4.3) * 0.15;
	COLOR = vec4(tint.rgb, tint.a * smoothstep(0.35, 0.85, v));
}
"""
const ALTAR_KEY := -2  # gamble spot key of the landmark chest, removed on realm change
const PROP_REACH := 2  # chunks kept around the player in each direction
const SHAKE_TIME := 0.15
const CURSE_TINT := Color(0.42, 0.16, 0.2)
const CHEST_CHANCE := 0.12  # per troll
const COIN_CHANCE := 0.02  # per small enemy
const CHAMP_CHANCE := 0.006  # per spawn after CHAMP_AFTER seconds
const CHAMP_AFTER := 60.0
const CHAMP_MAX := 3
const CURSED_CHAMP_CHANCE := 0.25
const EVENT_EVERY := 150.0
const WAVE_SIZE := 36
const WAVE_RING := 260.0
const CIRCLE_RADIUS := 70.0
const CIRCLE_HOLD := 10.0  # seconds inside to break the curse
const CIRCLE_TIME := 40.0
const GOLD := Color(1.0, 0.8, 0.3)
## First run only: [realm second, hint]. %s are filled with the bound keys.
const TUTORIAL := [
	[4.0, "Bewege dich mit %s%s%s%s oder dem Stick"],
	[10.0, "Deine Waffen feuern von selbst – weiche der Horde aus"],
	[17.0, "Sammle blaue Seelen: jede Stufe bringt eine neue Gabe"],
	[25.0, "Lauf zu Truhen und Schreinen – Glück oder Fluch, wähle mit 1–3 / %s"],
	[33.0, "Gift, Lava und Eis schaden dir – Altäre und Brunnen helfen"],
	[42.0, "Nach 8 Minuten erhebt sich der Gott des Reiches"],
]
const CURSE := Color(0.8, 0.2, 0.9)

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
var mode := "normal"
var curse := 0
var champs := 0  # champions beaten this run
var levels := PackedInt32Array([1])  # per hero: co-op heroes level on their own
var xps := PackedFloat32Array([0.0])
var level: int:  # this machine's hero
	get:
		return levels[local_slot]
	set(v):
		levels[local_slot] = v
var xp: float:
	get:
		return xps[local_slot]
	set(v):
		xps[local_slot] = v
var over := false
var won := false
var started := false

var player: Player  # this machine's hero (HUD, camera); players[local_slot]
var players: Array[Player] = []  # one per hero; co-op has 2-4
var horde: Horde
var arsenal: Arsenal  # arsenals[local_slot]
var arsenals: Array[Arsenal] = []
var local_slot := 0
var coop: Coop  # online co-op, null when playing alone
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
var minimap: Minimap
var map: StageMap
var _decal_tex: Array[Texture2D] = []
var _fog: ColorRect
var _weather: CPUParticles2D
var critters: Critters
var _amb_t := 6.0
var _dark: CanvasModulate
var _ground: Sprite2D
var _spawn_acc := 0.0
var _event_t := EVENT_EVERY
var _event_n := 0
var _elite_done := false  # the realm's elite boss came at half time
var _aura_t := 0.0
var _summon_tick := 0  # aura seconds, for Beschwörer champions
var _tut_i := 0
var circle := {}  # cursed circle event: at, hold (0..1), t; empty when none
var _pending := PackedInt32Array([0])  # level-ups waiting, per hero
var _choosing := PackedByteArray([0])  # hero has an open level-up choice
var _offers: Array = [[]]  # last offers per hero, a pick must be one of them
var rerolls := PackedInt32Array([0])  # per hero, from the Ahnenschrein: "@reroll" picks left
var skips := PackedInt32Array([0])  # per hero: "@skip" picks left
const REROLL_ID := "@reroll"
const SKIP_ID := "@skip"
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
var _altar_tex: Texture2D
var _chest_tex: Texture2D
var _light_tex: GradientTexture2D


func _ready() -> void:
	sound = Sound.new()
	add_child(sound)
	var net := NetSession.get_net()
	if net != null and net.active():
		coop = Coop.new()
		coop.name = "Coop"  # same node path on every peer for its RPCs
		add_child(coop)
		coop.setup(self)
	if autopilot:
		rng.seed = 1
	else:
		rng.randomize()
	_dark = CanvasModulate.new()
	add_child(_dark)
	_light_tex = _make_light_texture()
	_rune_tex = load("res://art/runestone.png")
	_shrine_tex = load("res://art/shrine.png")
	_altar_tex = load("res://art/altar.png")
	_chest_tex = load("res://art/chest.png")

	_ground = Sprite2D.new()
	_ground.texture = load("res://art/ground.png")
	_ground.texture_repeat = CanvasItem.TEXTURE_REPEAT_ENABLED
	_ground.region_enabled = true
	_ground.region_rect = Rect2(0, 0, 2048, 2048)
	_ground.scale = Vector2.ONE * GameData.ART_SCALE
	_ground.z_index = -10
	add_child(_ground)
	_fog = ColorRect.new()
	_fog.size = Vector2(820, 500)
	_fog.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_fog.z_index = 15
	var fog_mat := ShaderMaterial.new()
	fog_mat.shader = Shader.new()
	fog_mat.shader.code = FOG_SHADER
	_fog.material = fog_mat
	add_child(_fog)
	_weather = CPUParticles2D.new()
	_weather.local_coords = false  # drops stay in the world while the camera moves
	_weather.emission_shape = CPUParticles2D.EMISSION_SHAPE_RECTANGLE
	_weather.emission_rect_extents = Vector2(440, 260)
	_weather.lifetime = 8.0
	_weather.preprocess = 8.0
	_weather.z_index = 14
	var unlit := CanvasItemMaterial.new()
	unlit.light_mode = CanvasItemMaterial.LIGHT_MODE_UNSHADED  # weather stays visible in the dark
	_weather.material = unlit
	add_child(_weather)
	critters = Critters.new()
	add_child(critters)

	souls = Souls.new()
	add_child(souls)
	souls.setup()
	coins = Souls.new()
	add_child(coins)
	coins.setup("res://art/coin.png", 300)
	gamble = Gamble.new()
	add_child(gamble)
	gamble.setup(self)
	map = StageMap.new()
	add_child(map)
	_apply_realm()
	horde = Horde.new()
	horde.map = map
	add_child(horde)
	horde.setup(HORDE_CAP)
	horde.died.connect(_on_enemy_died)
	horde.champion_died.connect(_on_champion_died)
	var heroes := 1 if coop == null else coop.peers.size()
	for i in heroes:
		var p := Player.new()
		p.z_index = 5
		add_child(p)
		players.append(p)
	fx = Fx.new()
	add_child(fx)
	horde.fx = fx
	for i in heroes:
		var a := Arsenal.new()
		a.z_index = 10
		add_child(a)
		arsenals.append(a)
	local_slot = 0 if coop == null else coop.local_slot()
	player = players[local_slot]
	arsenal = arsenals[local_slot]
	levels.resize(heroes)
	levels.fill(1)
	xps.resize(heroes)
	xps.fill(0.0)
	gamble.golds.resize(heroes)
	gamble.golds.fill(0)
	_pending.resize(heroes)
	_pending.fill(0)
	_choosing.resize(heroes)
	_choosing.fill(0)
	_offers.resize(heroes)
	rerolls.resize(heroes)
	skips.resize(heroes)
	boss = Boss.new()
	add_child(boss)
	boss.defeated.connect(_on_boss_defeated)
	boss.phase_two.connect(_on_boss_phase_two)
	boss.cast.connect(_on_boss_cast)
	boss.charge.connect(func(at: Vector2, to: Vector2) -> void: fx.warn(at, to))
	fallen = Boss.new()
	fallen.fallen = true
	add_child(fallen)
	fallen.defeated.connect(_on_fallen_defeated)
	if not autopilot:
		Save.load_game()
	if start_character == "":
		start_character = Save.next_character
	if not autopilot:
		mode = Save.mode
		curse = Save.curse

	options = OptionsMenu.new()
	add_child(options)
	options.closed.connect(func() -> void:
		if coop == null:
			get_tree().paused = false)
	options.give_up.connect(_give_up)
	hud = Hud.new()
	add_child(hud)
	minimap = Minimap.new(self)
	hud.add_child(minimap)
	hud.picked.connect(_on_pick)
	hud.restart.connect(_on_restart)
	hud.chosen.connect(start)
	if coop != null:
		start("")
		coop.begin()
	elif Save.resume and not Save.run.is_empty():
		Save.resume = false
		start(str(Save.run["character"]))
		restore(Save.run)
	elif autopilot or start_character != "":
		start(start_character if start_character != "" else "sigrun")
	else:
		hud.show_select()


## Builds the chosen hero (co-op: every hero of the roster); the run clock starts now.
func start(character_id: String) -> void:
	for i in players.size():
		var p := players[i]
		var hero := character_id if coop == null else coop.hero(i)
		var meta := Save.hero_meta(hero) if coop == null else coop.meta(i)
		p.def_id = hero
		p.map = map
		p.setup(GameData.CHARACTERS[hero], meta)
		rerolls[i] = int(meta.get("reroll", 0.0))
		skips[i] = int(meta.get("skip", 0.0))
		p.position = Vector2(i * 24 - (players.size() - 1) * 12, 0)
		arsenals[i].setup(p, horde, fx, rng)
		arsenals[i].apply(GameData.start_weapon(hero, int(meta.get("weapon_pick", 0))))
		p.add_child(_make_light(Color(1.0, 0.86, 0.66), 2.4, 1.1))
	for i in players.size():
		gamble.golds[i] = int((Save.hero_meta(character_id) if coop == null else coop.meta(i)).get("gold", 0.0))
	if mode == "daily" and coop == null:
		rng.seed = Save.daily_seed(Time.get_date_string_from_system())
	boss.setup(horde, players, rng)
	fallen.setup(horde, players, rng)
	if coop == null or coop.is_host:
		_fallen_def = Save.fallen.duplicate(true)
	_apply_realm()
	_cam = Camera2D.new()
	_cam.zoom = Vector2.ONE * CAM_ZOOM
	_cam.position_smoothing_enabled = true
	_cam.position_smoothing_speed = 8.0
	_cam.limit_left = int(-StageMap.HALF - 48)
	_cam.limit_top = int(-StageMap.HALF - 48)
	_cam.limit_right = int(StageMap.HALF + 48)
	_cam.limit_bottom = int(StageMap.HALF + 48)
	player.add_child(_cam)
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


func _exit_tree() -> void:
	Engine.time_scale = 1.0  # a hitstop cut short by a scene change


func _process(delta: float) -> void:
	if not autopilot:
		step(minf(delta, 1.0 / 20.0))


func step(dt: float) -> void:
	if over or not started:
		return
	if coop != null and not coop.is_host:
		coop.client_step(dt)
		return
	if coop != null and not coop.pre_step():
		return  # waiting for every peer to load
	time += dt
	realm_time += dt
	for i in players.size():
		var p := players[i]
		var move := Vector2.ZERO
		if i == local_slot and not p.is_dead():
			move = _autopilot_move() if autopilot else PlayerInput.move_vector()
		var hz := map.hazard_at(p.position)
		p.slow = float(hz.get("slow", 0.0))
		p.step(dt, move)  # remote heroes: position comes from their peer, the rest runs here
		if not p.is_dead() and not hz.is_empty():
			p.hp = maxf(0.0, p.hp - float(hz["dps"]) * dt)
		if not p.is_dead() and map.spring_at(p.position):
			p.heal(GameData.SPRING_HEAL * dt)
	_spawn(dt)
	var targets := _targets()
	horde.step(dt, targets)
	for i in arsenals.size():
		if not players[i].is_dead():
			arsenals[i].step(dt)
	boss.step(dt)
	fallen.step(dt)
	if over:  # boss died this frame
		return
	_contact_damage()
	horde.compact()
	horde.render(targets)
	var gained := false
	for i in players.size():
		var p := players[i]
		var got := souls.step(dt, p.position, p.magnet_radius(), i + 1)
		if got > 0:
			gained = true
			_gain_xp(i, got * float(p.stats["growth"]))
		var coin := coins.step(dt, p.position, p.magnet_radius(), i + 1)
		if coin > 0:
			sound.play("coin")
		gamble.golds[i] += coin * (2 if arsenals[i].blessings.has("goldrausch") else 1) * gamble.gold_mult()
	souls.render()
	coins.render()
	gamble.step(dt)
	_check_landmarks()
	_tutorial()
	tint_realm()
	follow(dt)
	if gained:
		sound.play("soul")
	_burst_souls()
	for i in players.size():
		var p := players[i]
		if p.is_dead() and arsenals[i].blessings.get("valhall", 0) == 1:
			arsenals[i].blessings["valhall"] = 0  # spent, and never offered again
			p.hp = p.max_hp * 0.5
			p.invuln = 2.0
			if i == local_slot:
				hud.banner("Walhall ruft dich zurück!")
	if coop != null:
		coop.post_step(dt)
	if players.all(func(p: Player) -> bool: return p.is_dead()):
		_finish(false)
		return
	hud.refresh(time, level, int(xp), GameData.xp_needed(level), player.hp, player.max_hp, kills)
	if boss.active:
		hud.boss_hp(boss.hp_frac)
	elif fallen.active:
		hud.boss_hp(fallen.hp_frac)


## Positions of the living heroes (the first hero when all are down).
func _targets() -> PackedVector2Array:
	var out := PackedVector2Array()
	for p in players:
		if not p.is_dead():
			out.append(p.position)
	if out.is_empty():
		out.append(player.position)
	return out


## A living hero to spawn around (co-op: a random one, so every hero meets the horde).
func _anchor() -> Vector2:
	if players.size() == 1:
		return player.position
	var t := _targets()
	return t[rng.randi_range(0, t.size() - 1)]


## Hurt sound and shake, effects, ground, camera and nearby props: what every peer runs itself.
func follow(dt: float) -> void:
	if player.hp < _last_hp - 0.5:
		sound.play("hurt")
		_shake = maxf(_shake, SHAKE_TIME)
	_last_hp = player.hp
	fx.aura_at = minimap._boss_pos() if minimap != null else null
	if coop == null or coop.is_host:  # clients get the tags from snapshots
		fx.tags.clear()
		for c in horde.champions():
			fx.tags.append([horde.pos[c] - Vector2(0, horde.radius[c] * Horde.CHAMP_SCALE + 12.0), horde.affix_name(c)])
	fx.aura_color = GameData.REALMS[realm]["light"]
	fx.step(dt)
	_ground.position = (player.position / 32.0).floor() * 32.0
	_fog.position = _cam.get_screen_center_position() - _fog.size * 0.5
	_weather.position = _cam.get_screen_center_position()
	critters.step(dt, _weather.position, _targets(), map)
	_amb_t -= dt
	if _amb_t <= 0.0:  # realm voice now and then: frogs, howls, wind ...
		_amb_t = randf_range(6.0, 12.0)  # not rng: the seeded run stays the same
		sound.play(GameData.REALMS[realm]["map"]["ambience"], 0.15)
	_update_camera(dt)
	_prop_t -= dt
	if _prop_t <= 0.0:
		_prop_t = 0.25
		_update_props()


func tint_realm() -> void:
	var dark: Color = GameData.REALMS[realm]["dark"]
	_dark.color = dark.lerp(CURSE_TINT, 0.6) if gamble.curse_t > 0.0 else dark


## Spawn rate and toughness grow with realm time (later realms start harder). The realm's god at REALM_TIME.
func _spawn(dt: float) -> void:
	_spawn_fallen()
	var def: Dictionary = GameData.REALMS[realm]
	if realm_time >= REALM_TIME and not boss.active and boss.max_hp <= 1.0:
		boss.kind = def["boss"]
		boss.summon_kind = def["summon"]
		boss.pattern = def["pattern"]
		if boss.spawn(_anchor() + Vector2(0, -200), 1.0):
			show_boss(GameData.ENEMIES[boss.kind]["name"], true)
			sound.play("roar", 0.0)
			_story(def["memory"])
	# Difficulty stops growing once the god is due, so a long boss fight never drowns in tougher fodder.
	var t := minf(realm_time, REALM_TIME) + stage * REALM_STEP
	var rate := (1.0 + t * 0.03) * gamble.spawn_mult() * (1.0 + curse * GameData.CURSE_STEP["rate"])
	if boss.active:
		rate *= 0.3
	_spawn_acc += dt * rate
	horde.dmg_scale = 1.0 + 0.12 * stage + time / 3600.0  # each realm and every hour hit harder
	var hp_mult := (1.0 + t / 240.0) * (1.0 + time / 2400.0) * gamble.hp_mult() * (1.0 + curse * GameData.CURSE_STEP["hp"])
	var waves: Array = def["waves"]
	if not _elite_done and realm_time >= REALM_TIME * 0.5:
		_elite_done = true
		_spawn_elite(waves, hp_mult)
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
		if horde.spawn(k, map.resolve(_anchor() + Vector2.from_angle(rng.randf() * TAU) * SPAWN_RING, 8.0), hp_mult) \
				and realm_time > CHAMP_AFTER and rng.randf() < CHAMP_CHANCE and horde.champions().size() < CHAMP_MAX:
			horde.make_champion(horde.n - 1)
	_events(dt, hp_mult)


## Arena events between the waves: a sudden ring of enemies or a cursed circle to hold.
func _events(dt: float, hp_mult: float) -> void:
	_aura_t -= dt
	if _aura_t <= 0.0:
		_aura_t = 1.0
		_summon_tick += 1
		if _summon_tick % SUMMON_EVERY == 0:
			_summon(hp_mult)
		for c in horde.champions():
			fx.ring(horde.pos[c], Horde.AURA_RADIUS, GOLD)
	if not circle.is_empty():
		_step_circle(dt)
	if boss.active or realm_time >= REALM_TIME - 30.0:
		return
	_event_t -= dt
	if _event_t > 0.0:
		return
	_event_t = EVENT_EVERY
	_event_n += 1
	if _event_n % 2 == 1:
		_horde_wave(hp_mult)
	elif circle.is_empty():
		circle = {"at": map.resolve(_anchor() + Vector2.from_angle(rng.randf() * TAU) * 160.0, CIRCLE_RADIUS * 0.5), "hold": 0.0, "t": 0.0}
		_banner_all("Verfluchter Kreis! Halte stand darin")


func _horde_wave(hp_mult: float) -> void:
	var waves: Array = GameData.REALMS[realm]["waves"]
	var center := _anchor()
	for j in WAVE_SIZE:
		if horde.n >= HORDE_CAP - BOSS_RESERVE:
			break
		var w: Array = waves[j % waves.size()]
		var k: int = w[1] if realm_time >= float(w[0]) else waves[0][1]
		horde.spawn(k, map.resolve(center + Vector2.from_angle(TAU * j / WAVE_SIZE) * WAVE_RING, 8.0), hp_mult)
	_shake = 0.3
	sound.play("roar", 0.0)
	_banner_all("Hordenwelle!")


## Progress grows while a hero stands inside and slowly fades outside. Holding it draws more enemies.
func _step_circle(dt: float) -> void:
	var at: Vector2 = circle["at"]
	var inside := false
	for p in players:
		if not p.is_dead() and p.position.distance_squared_to(at) < CIRCLE_RADIUS * CIRCLE_RADIUS:
			inside = true
	circle["t"] = float(circle["t"]) + dt
	circle["hold"] = clampf(float(circle["hold"]) + (dt / CIRCLE_HOLD if inside else -dt * 0.03), 0.0, 1.0)
	if inside:
		_spawn_acc += dt * 2.0
	var hold: float = circle["hold"]
	if fmod(float(circle["t"]), 0.5) < dt:
		fx.ring(at, CIRCLE_RADIUS, CURSE)
		if hold > 0.0:
			fx.ring(at, CIRCLE_RADIUS * hold, GOLD)
	if hold >= 1.0:
		circle = {}
		gamble.add_spot("chest", at, make_spot("chest", at))
		coins.drop(at, 8)
		fx.puff(at, GOLD)
		_banner_all("Der Fluch ist gebrochen!")
	elif float(circle["t"]) >= CIRCLE_TIME:
		circle = {}
		_banner_all("Der Kreis erlischt")


func _tutorial() -> void:
	if autopilot or Save.tutorial_seen or stage > 0 or _tut_i >= TUTORIAL.size() or realm_time < float(TUTORIAL[_tut_i][0]):
		return
	var text: String = TUTORIAL[_tut_i][1]
	if _tut_i == 0:
		text = text % ["/".join(["move_up", "move_left", "move_down", "move_right"].map(PlayerInput.key_name)), "", "", ""]
	elif _tut_i == 3:
		text = text % PlayerInput.key_name("use")
	hud.banner(text)
	_tut_i += 1
	if _tut_i == TUTORIAL.size():
		Save.tutorial_seen = true
		Save.save_game()


func _banner_all(text: String) -> void:
	hud.banner(text)
	if coop != null and coop.is_host:
		coop.event_all("banner", [text])


## Mid-realm elite boss: the realm's toughest beast as a champion with ELITE_HP times the life.
func _spawn_elite(waves: Array, hp_mult: float) -> void:
	var k: int = waves[-1][1]
	for w: Array in waves:
		if GameData.ENEMIES[w[1]].get("elite", false):
			k = w[1]
	if not horde.spawn(k, map.resolve(_anchor() + Vector2(0, -SPAWN_RING), 8.0), hp_mult * ELITE_HP):
		return
	horde.make_champion(horde.n - 1)
	_shake = 0.4
	sound.play("roar", 0.0)
	_banner_all("Elite-Boss: %s (%s)!" % [String(GameData.ENEMIES[k]["name"]).get_slice(",", 0), horde.affix_name(horde.n - 1)])


## First meeting with a god: a short scene before the fight (solo play only).
func _story(memory: String) -> void:
	if autopilot or coop != null or Save.memories.has(memory) or not GameData.STORY.has(memory):
		return
	get_tree().paused = true
	hud.show_prompt(String(GameData.ENEMIES[boss.kind]["name"]).get_slice(",", 0), GameData.STORY[memory], ["Kämpfen"] as Array[String])
	await hud.answered
	hud.hide_prompt()
	get_tree().paused = false


func _on_boss_cast(at: Vector2, big: bool) -> void:
	var col: Color = GameData.REALMS[realm]["light"]
	fx.shock(at, 70.0 if big else 34.0, col)
	if big:
		_shake = maxf(_shake, 0.18)


func _on_boss_phase_two(at: Vector2) -> void:
	fx.ring(at, 90.0, Color(1.0, 0.3, 0.2))
	_shake = 0.5
	hitstop(0.2)
	sound.play("roar", 0.0)
	_banner_all("%s erwacht in Zorn!" % String(GameData.ENEMIES[boss.kind]["name"]).get_slice(",", 0))


func _on_champion_died(at: Vector2, affix: int) -> void:
	if affix == 4:
		_blast(at)
	champs += 1
	coins.drop(at + Vector2(-4, 0), 6)
	var kind := "chest" if rng.randf() < CURSED_CHAMP_CHANCE else "truhe"  # cursed chests stay rare
	gamble.add_spot(kind, at, make_spot(kind, at))
	fx.ring(at, 40.0, GOLD)
	_shake = 0.3
	_banner_all("Champion besiegt!")


## Explosiv champion's last act: a shock wave that hurts heroes close by.
func _blast(at: Vector2) -> void:
	fx.shock(at, BLAST_RADIUS, Color(1.0, 0.55, 0.2))
	sound.play("roar")
	for p in players:
		if not p.is_dead() and p.position.distance_to(at) <= BLAST_RADIUS:
			p.hurt(BLAST_DMG * horde.dmg_scale)


## Beschwörer champions call one plain beast of their own kind each.
func _summon(hp_mult: float) -> void:
	for c in horde.champions():
		if horde.champ[c] == 5:
			var at := horde.pos[c] + Vector2.from_angle(rng.randf() * TAU) * 24.0
			if horde.spawn(horde.kind[c], map.resolve(at, 8.0), hp_mult):
				fx.puff(at, Color(0.6, 0.3, 0.9))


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
	for p in players:
		if p.is_dead():
			continue
		var worst := 0.0
		var touching := horde.query(p.position, 5.0, _contact)
		for e in touching:
			worst = maxf(worst, horde.dmg[e] * (1.0 + curse * GameData.CURSE_STEP["dmg"]))
		if p.hurt(worst):
			if p == player:
				hitstop(0.05)
			var thorns := float(p.stats["thorns"])
			if thorns > 0.0:
				for e in touching:
					horde.hit(e, thorns, (horde.pos[e] - p.position).normalized() * 80.0)


func _update_camera(dt: float) -> void:
	_shake = maxf(0.0, _shake - dt)
	_cam.offset = Vector2(rng.randf_range(-2, 2), rng.randf_range(-2, 2)).round() if _shake > 0.0 and Save.options["shake"] else Vector2.ZERO


## Rune stones with a cold glow, placed per chunk from a hash so the moor looks the same when you return.
## Co-op clients place only rune stones; shrines and chests come from the host.
func _update_props() -> void:
	var keep := {}
	var mirror := coop != null and not coop.is_host
	for hero in players:
		var c := (hero.position / PROP_CHUNK).floor()
		for dx in range(-PROP_REACH, PROP_REACH + 1):
			for dy in range(-PROP_REACH, PROP_REACH + 1):
				var cx := int(c.x) + dx
				var cy := int(c.y) + dy
				var key := (cx + 32768) * 65536 + (cy + 32768)
				keep[key] = true
				if not _props.has(key):
					_props[key] = _make_chunk(key, cx, cy, mirror)
	for key in _props.keys():
		if not keep.has(key):
			gamble.remove_chunk(key)
			if _props[key] != null:
				_props[key].queue_free()
			_props.erase(key)


func _make_chunk(key: int, cx: int, cy: int, mirror: bool) -> Node2D:
	var h := hash(key)
	var at := Vector2(cx, cy) * PROP_CHUNK + Vector2(h % 200 + 28, (h / 200) % 200 + 28)
	var holder := Node2D.new()
	add_child(holder)
	var tint: Color = GameData.REALMS[realm]["ground"] * 0.75
	for k in 7:  # ground decals: grass, bones, pebbles, skulls
		var dh := hash(key * 31 + k)
		var d := Sprite2D.new()
		d.texture = _decal_tex[dh % _decal_tex.size()]
		d.position = Vector2(cx, cy) * PROP_CHUNK + Vector2(dh % 251, (dh / 251) % 251)
		d.scale = Vector2.ONE * GameData.ART_SCALE
		d.flip_h = dh % 2 == 0
		d.modulate = Color(tint, 1.0)
		d.z_index = -9
		holder.add_child(d)
	if map.blocked(at, 14.0) or (mirror and (h % 17 == 3 or h % 23 == 5 or h % 53 == 17)):
		return holder  # outside the walls, inside rubble, or a shrine the host owns
	var prop: Node2D = null
	if h % 17 == 3 and not gamble.is_used(key) and (cx != 0 or cy != 0):
		prop = make_spot("shrine", at)
		gamble.add_spot("shrine", at, prop, key)
	elif h % 23 == 5 and not gamble.is_used(key) and (cx != 0 or cy != 0):
		prop = make_spot("choice", at)
		gamble.add_spot("choice", at, prop, key)
	elif h % 53 == 17 and not gamble.is_used(key) and absi(cx) + absi(cy) >= 3:
		prop = make_spot("secret", at)
		gamble.add_spot("secret", at, prop, key)
	elif h % 3 == 0:
		prop = _make_prop(_rune_tex, at, GameData.REALMS[realm]["light"], 0.7)
	if prop != null:
		prop.reparent(holder)
	return holder


## kind: one of Gamble.SPOT_KINDS (choice: weapon altar in gold light; secret: a faint rune on the floor).
func make_spot(kind: String, at: Vector2) -> Sprite2D:
	match kind:
		"truhe":  # plain chest: warm light, no purple curse glow
			var t := _make_prop(_chest_tex, at, Color(1.0, 0.75, 0.4), 0.5)
			t.modulate = Color(1.0, 0.8, 0.55)
			return t
		"secret":
			var r := _make_prop(_rune_tex, at, Color(0.4, 1.0, 0.5), 0.25)
			r.modulate = Color(0.6, 1.0, 0.7, 0.35)
			r.z_index = -8
			return r
		"chest":
			return _make_prop(_chest_tex, at, Color(0.7, 0.4, 1.0), 0.6)
		"choice":
			var s := _make_prop(_altar_tex, at, Color(1.0, 0.8, 0.3), 0.9)
			s.modulate = Color(1.3, 1.15, 0.8)
			return s
	return _make_prop(_shrine_tex, at, Color(1.0, 0.3, 0.25), 0.9)


func _make_prop(tex: Texture2D, at: Vector2, light: Color, light_scale: float) -> Sprite2D:
	var s := Sprite2D.new()
	s.texture = tex
	s.position = at
	s.scale = Vector2.ONE * GameData.ART_SCALE
	s.z_index = -5
	s.add_child(_make_light(light, light_scale / GameData.ART_SCALE, 0.8))
	add_child(s)
	return s


## A hidden chamber opens under a hero: treasure, and the first one ever wakes Loki.
func reveal_secret(at: Vector2) -> void:
	coins.drop(at, 25)
	gamble.add_spot("chest", at + Vector2(0, -20), make_spot("chest", at + Vector2(0, -20)))
	fx.ring(at, 70.0, Color(0.4, 1.0, 0.5))
	fx.puff(at, GOLD)
	sound.play("win", 0.0)
	_shake = 0.3
	if Save.memories.has("loki"):
		_banner_all("Geheime Kammer entdeckt!")
		return
	Save.memories.append("loki")
	if coop != null:
		coop.event_all("memory", ["loki"])
	_banner_all("Geheime Kammer! Lokis Rune – ein Geheim-Held erwacht")


func _on_enemy_died(k: int, at: Vector2) -> void:
	kills += 1
	sound.play("kill", 0.2)
	for i in arsenals.size():
		var a := arsenals[i]
		if a.blessings.has("blutdurst") and kills % 20 == 0:
			players[i].heal(4.0)
		if a.blessings.has("seelenbrand") and _bursts.size() < 64 and rng.randf() < 0.15:
			_bursts.append(at)  # exploded next frame: hitting inside this signal would recurse
	souls.drop(at, int(GameData.ENEMIES[k]["xp"]))
	if GameData.ENEMIES[k].get("elite", false):
		coins.drop(at + Vector2(4, 0), 3)
		if rng.randf() < CHEST_CHANCE:
			gamble.add_spot("truhe", at, make_spot("truhe", at))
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
		show_boss(GameData.ENEMIES[fallen.kind]["name"], false)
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
	hitstop(0.3)
	var memory: String = GameData.REALMS[realm]["memory"]
	if Save.memories.has(memory):
		memory += "2"  # beaten before: the deep memory
	if not Save.memories.has(memory):
		Save.memories.append(memory)
	if coop != null:
		coop.event_all("memory", [memory])
	if realm == final_realm() and mode != "endless":
		_finish(true)
		return
	for slot in players.size():
		if players[slot].hp > 0.0:
			await gamble.open_merchant(slot, gods_beaten)
	var paths := next_paths()
	if not paths.is_empty():
		for slot in players.size():
			if players[slot].hp > 0.0:
				await gamble.open_forge(slot, "Die nächste Welt")
	var options: Array[String] = []
	for r in paths:
		options.append("%s – %s" % [GameData.REALMS[r]["name"], String(GameData.ENEMIES[GameData.REALMS[r]["boss"]]["name"]).get_slice(",", 0)])
	options.append("Heimkehren")
	var choice := 0
	var title := "%s ist gefallen" % GameData.ENEMIES[boss.kind]["name"]
	var body := "Wähle deinen Weg: härtere Feinde, mehr Asche.\nHeimkehren: Asche sicher, Lauf endet."
	if coop != null:  # the host chooses for the party
		set_paused(true)
		choice = await coop.ask(local_slot, title, body + "\n(Der Host wählt.)", options)
		coop.event_all("hide_prompt", [])
		hud.hide_prompt()
		set_paused(false)
	elif not autopilot:
		get_tree().paused = true
		hud.show_prompt(title, body, options)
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
	if mode == "endless" and visited.has(final_realm()):
		open = []  # after Kronos: any realm again, ever harder
		for r in GameData.REALMS.size():
			if r != realm:
				open.append(r)
	elif visited.size() >= PATH_REALMS or open.is_empty():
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
	_elite_done = false
	_spawn_acc = 0.0
	_event_t = EVENT_EVERY
	circle = {}
	horde.n = 0
	boss.reset()
	fallen.reset()
	souls.vacuum()
	for key in _props.keys():
		gamble.remove_chunk(key)
		if _props[key] != null:
			_props[key].queue_free()
	_props.clear()
	for i in players.size():
		players[i].position = Vector2(i * 24 - (players.size() - 1) * 12, 0)
	_apply_realm()
	if not autopilot and coop == null:  # co-op runs are not saved halfway
		Save.run = snapshot()
		Save.save_game()


## Co-op client: the host went to another realm.
func show_realm(index: int, at_stage: int) -> void:
	realm = index
	stage = at_stage
	for key in _props.keys():
		if _props[key] != null:
			_props[key].queue_free()
	_props.clear()
	_apply_realm()


## The run at a realm entry: hero, build and progress. JSON-safe (ints come back as floats).
func snapshot() -> Dictionary:
	return {"character": player.def_id, "weapons": arsenal.weapons.duplicate(), "passives": arsenal.passives.duplicate(),
		"evolved": arsenal.evolved.keys(), "blessings": arsenal.blessings.duplicate(), "level": level, "xp": xp,
		"time": time, "kills": kills, "gods": gods_beaten, "gold": gamble.gold, "hp": player.hp,
		"visited": visited.duplicate(), "forge": arsenal.forge.duplicate(), "ash_bonus": _ash_bonus, "mode": mode, "curse": curse}


## Continue a snapshot after start(): rebuild the build, then enter its realm afresh.
func restore(d: Dictionary) -> void:
	arsenal.weapons.clear()
	arsenal.passives.clear()
	arsenal.blessings.clear()
	arsenal.forge.clear()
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
	var fg: Dictionary = d.get("forge", {})
	for id: String in fg:
		if GameData.FORGE.has(id):
			arsenal.forge[id] = int(fg[id])
	arsenal.recompute_stats()
	for id: Variant in d.get("evolved", []):
		if arsenal.weapons.has(str(id)):
			arsenal.evolved[str(id)] = true
	level = int(d.get("level", 1))
	player.level = level
	arsenal.recompute_stats()
	xp = float(d.get("xp", 0.0))
	time = float(d.get("time", 0.0))
	kills = int(d.get("kills", 0))
	gods_beaten = int(d.get("gods", 0))
	gamble.gold = int(d.get("gold", 0))
	_ash_bonus = int(d.get("ash_bonus", 0))
	mode = str(d.get("mode", "normal")) if GameData.MODES.has(str(d.get("mode", ""))) else "normal"
	curse = clampi(int(d.get("curse", 0)), 0, GameData.CURSE_MAX)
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
	gamble.remove_chunk(ALTAR_KEY)
	map.build(realm)
	if coop == null or coop.is_host:  # clients get the chest from the host's spot sync
		var altar: Vector2 = map.landmarks.filter(func(l: Dictionary) -> bool: return l["kind"] == "altar")[0]["pos"]
		var chest := make_spot("chest", altar + Vector2(0, 14))
		chest.reparent(map)
		gamble.add_spot("chest", altar + Vector2(0, 14), chest, ALTAR_KEY)
	_dark.color = def["dark"]
	_decal_tex.clear()
	for n: String in def["map"]["decals"]:
		_decal_tex.append(load("res://art/%s.png" % n))
	_set_weather(GameData.WEATHER[def["map"]["weather"]])
	if critters != null:
		critters.setup(load("res://art/%s.png" % def["map"]["critter"]), player.position if player != null else Vector2.ZERO)
	if _fog != null:
		(_fog.material as ShaderMaterial).set_shader_parameter("tint", Color(def["light"], 0.16))
	_ground.self_modulate = def["ground"]
	if hud != null:
		hud.banner("Reich %d: %s" % [stage + 1, def["name"]])


func _set_weather(w: Dictionary) -> void:
	if _weather == null:
		return
	_weather.amount = int(w["amount"])
	_weather.color = w["color"]
	var dir: Vector2 = w["dir"]
	_weather.direction = dir.normalized()
	_weather.spread = 25.0
	_weather.gravity = Vector2.ZERO
	_weather.initial_velocity_min = float(w["speed"]) * 0.6
	_weather.initial_velocity_max = float(w["speed"])
	_weather.texture = _light_tex if w["soft"] else null
	_weather.scale_amount_min = float(w["size"]) * (1.0 if w["soft"] else 0.7)
	_weather.scale_amount_max = float(w["size"]) * (1.6 if w["soft"] else 1.0)
	_weather.restart()


## Well heals, hoard pays the hero who touches it; the altar's chest is a normal gamble spot.
func _check_landmarks() -> void:
	for i in players.size():
		var p := players[i]
		if p.is_dead():
			continue
		var l := map.landmark_at(p.position)
		if l.is_empty():
			continue
		var def: Dictionary = GameData.LANDMARKS[l["kind"]]
		map.use_landmark(l)
		if coop != null:
			coop.event_all("landmark", [map.landmarks.find(l), i])
		if def.has("heal"):
			p.heal(p.max_hp * float(def["heal"]))
			sound.play("levelup", 0.0)
		elif def.has("gold"):
			gamble.golds[i] += int(def["gold"]) + 15 * stage
			sound.play("coin", 0.0)
		if i == local_slot and hud != null:
			hud.banner(def["name"])


## Free level-up choices from gambling for one hero (slot), queued like normal level-ups.
## Also flushes level-ups that waited while a gambling dialog was open (count 0).
func grant_levelups(count: int, slot: int = 0) -> void:
	_pending[slot] += count
	_flush_offers()


## Each hero collects its own souls and levels on its own.
func _gain_xp(slot: int, amount: float) -> void:
	xps[slot] += amount
	while xps[slot] >= GameData.xp_needed(levels[slot]):
		xps[slot] -= GameData.xp_needed(levels[slot])
		levels[slot] += 1
		_pending[slot] += 1
		players[slot].level = levels[slot]
		arsenals[slot].recompute_stats()
	_flush_offers()


func _flush_offers() -> void:
	if gamble.busy or over:
		return
	for i in _pending.size():
		if _pending[i] > 0 and _choosing[i] == 0 and not (coop != null and coop.is_gone(i)):
			_offer(i)


## Seelenbrand: queued death bursts hurt enemies around them.
func _burst_souls() -> void:
	var pending := _bursts
	_bursts = PackedVector2Array()
	for at in pending:
		for e in horde.query(at, 28.0, _contact):
			horde.hit(e, 15.0 * float(player.stats["might"]) * (1.0 + stage), Vector2.ZERO)
		fx.ring(at, 28.0, Color(0.5, 0.9, 1.0))


func _offer(slot: int) -> void:
	var a := arsenals[slot]
	var offers := a.roll_offers(3)
	_offers[slot] = offers
	_choosing[slot] = 1
	if slot != local_slot:  # online the world keeps running while a hero chooses
		coop.send_offers(slot, offers, _offer_info(slot))
		return
	sound.play("levelup", 0.0)
	if autopilot:
		pick(slot, _bot_pick(offers))
		return
	if coop == null:
		set_paused(true)
	hud.show_offers(offers, _offer_info(slot))


## Owned levels for the offer labels, plus reroll/skip charges under their pick ids.
func _offer_info(slot: int) -> Dictionary:
	var a := arsenals[slot]
	var info := a.weapons.merged(a.passives)
	info[REROLL_ID] = rerolls[slot]
	info[SKIP_ID] = skips[slot]
	return info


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
	hud.hide_offers()
	if coop != null and not coop.is_host:
		coop.send_pick(id)
	else:
		pick(local_slot, id)


## A hero takes one of its offers (co-op picks arrive here over the network, so check them).
func pick(slot: int, id: String) -> void:
	if _choosing[slot] == 0:
		return
	if id == REROLL_ID and rerolls[slot] > 0:
		rerolls[slot] -= 1
		_choosing[slot] = 0
		_offer(slot)
		return
	if id == SKIP_ID and skips[slot] > 0:
		skips[slot] -= 1
		players[slot].heal(10.0)
	elif not (_offers[slot] as Array).has(id):
		return
	else:
		arsenals[slot].apply(id)
	_pending[slot] -= 1
	_choosing[slot] = 0
	if _pending[slot] > 0:
		_offer(slot)
	elif _choosing.count(1) == 0 and coop == null:
		set_paused(false)


## Drops a hero who left the game: no more choices, the others go on.
func drop_hero(slot: int) -> void:
	players[slot].hp = 0.0
	players[slot].visible = false
	_pending[slot] = 0
	if _choosing[slot] == 1:
		_choosing[slot] = 0
		if _choosing.count(1) == 0 and not gamble.busy and coop == null:
			set_paused(false)


## Pauses the run (co-op: on every peer). The test bot never pauses.
func set_paused(on: bool) -> void:
	if autopilot:
		return
	get_tree().paused = on
	if coop != null and coop.is_host:
		coop.event_all("pause", [on])


## Freezes the action for a beat so a hit lands. Solo only: online the world keeps going.
func hitstop(sec: float) -> void:
	if coop != null or autopilot or not is_inside_tree():
		return
	Engine.time_scale = 0.05
	await get_tree().create_timer(sec, true, false, true).timeout
	Engine.time_scale = 1.0


## Solo: the world holds while the camera glides to the god and back, the name in big letters.
func _boss_intro(_boss_name: String) -> void:
	if coop != null or autopilot or not boss.active:
		return
	get_tree().paused = true
	_cam.process_mode = Node.PROCESS_MODE_ALWAYS
	var tw := create_tween()
	tw.set_pause_mode(Tween.TWEEN_PAUSE_PROCESS)
	var to := horde.pos[boss._index] - player.position
	tw.tween_method(_set_pan, Vector2.ZERO, to, 0.7).set_trans(Tween.TRANS_SINE)
	tw.tween_interval(0.9)
	tw.tween_method(_set_pan, to, Vector2.ZERO, 0.5).set_trans(Tween.TRANS_SINE)
	await tw.finished
	_cam.process_mode = Node.PROCESS_MODE_INHERIT
	if not gamble.busy and not hud.choosing:
		get_tree().paused = false


## Camera pan while paused: follow() is not running, so the fog moves along here.
func _set_pan(v: Vector2) -> void:
	_cam.offset = v
	_fog.position = player.position + v - _fog.size * 0.5


func show_boss(boss_name: String, music: bool) -> void:
	hud.show_boss(boss_name, music)
	if music:
		_boss_intro(boss_name)
	_shake = 0.6 if music else 0.4
	if music:
		sound.music("boss")
	if coop != null and coop.is_host:
		coop.event_all("boss", [boss_name, music])


func _give_up() -> void:
	if coop != null and not coop.is_host:
		coop.net.leave()  # the host drops this hero; the others play on
	_finish(false)


func _finish(victory: bool) -> void:
	if over:
		return
	sound.play("win" if victory else "curse", 0.0)
	over = true
	Engine.time_scale = 1.0
	if coop != null and coop.is_host:
		coop.send_finish(victory)
	won = victory
	hud.hide_offers()
	get_tree().paused = false
	ash_earned = int((Save.ash_for_run(kills, level, gods_beaten) + _ash_bonus) * (1.0 + curse * GameData.CURSE_STEP["ash"]))
	Save.record_mode(mode, curse, victory and visited.has(final_realm()), kills, Time.get_date_string_from_system())
	Save.ash += ash_earned
	Save.run = {}
	var earned := Save.achievements()
	Save.record_run(player.def_id, {"kills": kills, "wins": int(victory), "runs": 1, "gods": gods_beaten, "champs": champs, "best": int(time)})
	var now := Save.achievements()
	for a in now:
		if not earned.has(a):
			hud.banner("Erfolg: " + a)
	var platform := get_node_or_null(^"/root/Platform")  # autoload; absent in script-run tests
	if platform != null and not autopilot:
		platform.sync_achievements(now)
		if mode == "daily":
			platform.submit_daily(Time.get_date_string_from_system(), kills)
	if not victory:
		Save.fallen = {"character": player.def_id, "weapons": arsenal.weapons.duplicate(),
			"passives": arsenal.passives.duplicate(), "time": time, "level": level, "ash": ash_earned}
	if not autopilot:
		Save.save_game()
	var title := ""
	if victory and gods_beaten == GameData.REALMS.size():
		title = GameData.TRUE_ENDING if GameData.REALMS.all(func(r: Dictionary) -> bool: return Save.memories.has(r["memory"])) else GameData.ENDING
	hud.show_end(victory, time, level, kills, ash_earned, title)


## Esc pauses the run with the options menu, unless a choice or dialog is already open.
func _unhandled_input(event: InputEvent) -> void:
	if event.is_action_pressed("map") and started and not over:
		minimap.shown = not minimap.shown
		get_viewport().set_input_as_handled()
		return
	if not event.is_action_pressed("menu"):
		return
	if started and not over and not hud.choosing and not gamble.busy and not get_tree().paused and not options.is_open():
		if coop == null:  # online the world does not stop for one player
			get_tree().paused = true
		options.open(true)
		get_viewport().set_input_as_handled()


func _on_restart() -> void:
	get_tree().paused = false
	get_tree().change_scene_to_file("res://scenes/hub.tscn")
