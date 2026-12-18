class_name Player
extends Node2D
## The diver of souls: moves, takes hits, carries the stats that passives change.

const BASE_SPEED := 70.0
const BASE_MAGNET := 55.0
const HIT_INVULN := 0.5

const AEGIS_COOLDOWN := 15.0
var def: Dictionary = {}
var _meta: Dictionary = {}
var def_id := ""
var map: StageMap  # set by the arena; null in the hub
var slow := 0.0  # share of speed lost to terrain this frame
var level := 1  # drives the hero's growing passive (def["grow"])
var stats := {}
var hp := 100.0
var max_hp := 100.0
var invuln := 0.0
var aegis_t := -1.0  # Athene's Aegis: <0 not owned, 0 ready, >0 recharging
var hits_taken := 0
var facing := 1.0
var aim := Vector2.RIGHT  # last move direction, for weapons fired "forward"
var sprite: Sprite2D
var _bob := 0.0


## meta: stat bonuses from the hub's rune tree, added like the character's own bonus.
func setup(character: Dictionary, meta: Dictionary = {}) -> void:
	def = character
	_meta = meta
	reset_stats()
	max_hp = float(def["hp"]) + float(stats["max_hp"])
	hp = max_hp
	sprite = Sprite2D.new()
	sprite.texture = load((GameData.skin_tex(def_id, int(meta.get("skin", 0))) if def_id != "" else String(def["tex"])).replace(".png", "_walk.png"))
	sprite.hframes = 4
	sprite.scale = Vector2.ONE * GameData.CREATURE_SCALE
	var shader := Shader.new()
	shader.code = SpritePool.OUTLINE_SHADER
	sprite.material = ShaderMaterial.new()
	(sprite.material as ShaderMaterial).shader = shader
	add_child(sprite)


func reset_stats() -> void:
	stats = {
		"might": 1.0, "cooldown": 1.0, "area": 1.0, "magnet": 1.0, "max_hp": 0.0, "speed": 1.0,
		"amount": 0.0, "luck": 0.0, "armor": 0.0, "regen": 0.0, "thorns": 0.0, "growth": 1.0,
	}
	for bonus: Dictionary in [def.get("bonus", {}), _meta]:
		for k: String in bonus:
			if stats.has(k):  # meta may carry non-stat keys like gold
				stats[k] += float(bonus[k])
	var grow: Array = def.get("grow", [])
	if not grow.is_empty():
		var g := float(grow[1]) * (level - 1)
		stats[grow[0]] += minf(g, float(grow[2])) if g >= 0.0 else maxf(g, float(grow[2]))


func move_speed() -> float:
	return BASE_SPEED * float(stats["speed"])


func magnet_radius() -> float:
	return BASE_MAGNET * float(stats["magnet"])


## Max HP from passives; growing max HP also heals by the same amount.
func refresh_max_hp() -> void:
	var new_max := float(def["hp"]) + float(stats["max_hp"])
	hp = minf(new_max, hp + maxf(0.0, new_max - max_hp))
	max_hp = new_max


func step(dt: float, move: Vector2) -> void:
	position += move.limit_length(1.0) * move_speed() * (1.0 - slow) * dt
	if map != null:
		position = map.resolve(position, 5.0)
	if move.length_squared() > 0.01:
		aim = move.normalized()
	if absf(move.x) > 0.1:
		facing = signf(move.x)
	sprite.flip_h = facing < 0.0
	_bob += dt * (10.0 if move.length_squared() > 0.01 else 2.0)
	sprite.position.y = -roundf(absf(sin(_bob)) * 1.5)
	sprite.frame = int(_bob * 0.6) % 4 if move.length_squared() > 0.01 else 0
	invuln = maxf(0.0, invuln - dt)
	if aegis_t > 0.0:
		aegis_t = maxf(0.0, aegis_t - dt)
	if stats["regen"] > 0.0 and hp > 0.0:
		heal(float(stats["regen"]) * dt)
	sprite.modulate = Color(1.0, 0.35, 0.35) if invuln > HIT_INVULN * 0.6 else Color.WHITE


## Returns true when the hit landed (not invulnerable).
func hurt(amount: float) -> bool:
	if invuln > 0.0 or amount <= 0.0:
		return false
	if aegis_t == 0.0:
		aegis_t = AEGIS_COOLDOWN
		invuln = HIT_INVULN
		return false
	hp = maxf(0.0, hp - maxf(1.0, amount - float(stats["armor"])))
	invuln = HIT_INVULN
	hits_taken += 1
	return true


func heal(amount: float) -> void:
	hp = minf(max_hp, hp + maxf(0.0, amount))


func is_dead() -> bool:
	return hp <= 0.0
