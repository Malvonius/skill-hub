class_name Arsenal
extends Node2D
## Weapons and passives the player owns, their projectiles, and the level-up offers.

const MAX_WEAPONS := 6
const MAX_PASSIVES := 6
const MIN_COOLDOWN := 0.15
const ORBIT_HIT_COOLDOWN := 0.5
const ORB_CAP := 12
const MAX_BLESSINGS := 4
const PROJ_CAP := 400
const GRAVITY := 380.0

enum Kind { SPEAR, AXE, COIN, RAVEN, HAMMER }
const KIND_TEX := ["res://art/spear.png", "res://art/axe.png", "res://art/coin.png", "res://art/raven.png", "res://art/hammer.png"]
const RAVEN_TURN := 6.0
const HAMMER_OUT := 0.55

class Proj:
	var pos: Vector2
	var vel: Vector2
	var dmg: float
	var pierce: int
	var life: float
	var kind: int
	var gravity: float
	var rot: float
	var spin: float
	var radius: float
	var age := 0.0
	var hits := {}

var player: Player
var forge := {}  # id -> level, from GameData.FORGE
var curse_mult := 1.0  # set by Gamble while the "schwaeche" curse holds
var horde: Horde
var fx: Fx
var rng: RandomNumberGenerator
var weapons := {}   # id -> level
var passives := {}  # id -> level
var evolved := {}   # weapon id -> true once it took its divine form
var blessings := {}  # id -> 1
var _timers := {}
var _projs: Array[Proj] = []
var _pools: Array[SpritePool] = []
var _orb_pool: SpritePool
var _orb_angle := 0.0
var _orb_cool := {}  # enemy uid -> time when it can be hit again
var _time := 0.0
var _scratch := PackedInt32Array()


func setup(p: Player, h: Horde, effects: Fx, random: RandomNumberGenerator) -> void:
	player = p
	horde = h
	fx = effects
	rng = random
	for tex: String in KIND_TEX:
		var pool := SpritePool.new()
		add_child(pool)
		pool.setup(load(tex), PROJ_CAP, true)
		_pools.append(pool)
	_orb_pool = SpritePool.new()
	add_child(_orb_pool)
	_orb_pool.setup(load("res://art/skull.png"), ORB_CAP, true)


## A weapon that may evolve now: maxed, with its passive owned, not yet evolved. "" if none.
func ready_evolution() -> String:
	for id: String in weapons:
		if not evolved.has(id) and weapons[id] >= GameData.max_level(id) and passives.has(GameData.EVOLUTIONS[id]["passive"]):
			return id
	return ""


func evolve(id: String) -> void:
	if not weapons.has(id) or evolved.has(id):
		push_error("Arsenal.evolve: cannot evolve %s" % id)
		return
	evolved[id] = true


func level_of(id: String) -> int:
	return int(weapons.get(id, passives.get(id, 0)))


## Up to k distinct upgrade ids the player can take now; "heal" when nothing is left.
func roll_offers(k: int) -> Array[String]:
	var pool: Array[String] = []
	for id: String in GameData.WEAPONS:
		var lv := int(weapons.get(id, 0))
		if lv < GameData.max_level(id) and (lv > 0 or weapons.size() < MAX_WEAPONS):
			pool.append(id)
	for id: String in GameData.PASSIVES:
		var lv := int(passives.get(id, 0))
		if lv < GameData.max_level(id) and (lv > 0 or passives.size() < MAX_PASSIVES):
			pool.append(id)
	if blessings.size() < MAX_BLESSINGS:
		for id: String in GameData.BLESSINGS:
			if not blessings.has(id):
				pool.append(id)
	# Weighted draw without replacement (key = u^(1/w), highest first), run's rng = reproducible.
	var keys := {}
	for id in pool:
		keys[id] = pow(rng.randf(), 1.0 / float(GameData.RARITIES[GameData.rarity(id)]["weight"]))
	pool.sort_custom(func(a: String, b: String) -> bool: return keys[a] > keys[b])
	var out: Array[String] = pool.slice(0, k)
	if out.is_empty():
		out.append(GameData.HEAL_ID)
	return out


func apply(id: String) -> void:
	if GameData.is_weapon(id):
		weapons[id] = mini(level_of(id) + 1, GameData.max_level(id))
		if not _timers.has(id):
			_timers[id] = 0.3
	elif GameData.is_passive(id):
		passives[id] = mini(level_of(id) + 1, GameData.max_level(id))
		recompute_stats()
	elif GameData.is_blessing(id):
		blessings[id] = 1
		recompute_stats()
		if id == "aegis":
			player.aegis_t = 0.0
	elif id == GameData.HEAL_ID:
		player.heal(GameData.HEAL_AMOUNT)
	else:
		push_error("Arsenal.apply: unknown upgrade %s" % id)


## Forge offers: up to k ids not yet maxed, in random order.
func forge_offers(k: int) -> Array[String]:
	var pool: Array[String] = []
	for id: String in GameData.FORGE:
		if int(forge.get(id, 0)) < int(GameData.FORGE[id]["max"]):
			pool.append(id)
	pool.shuffle()
	return pool.slice(0, k)


func apply_forge(id: String) -> void:
	forge[id] = mini(int(forge.get(id, 0)) + 1, int(GameData.FORGE[id]["max"]))
	recompute_stats()


func recompute_stats() -> void:
	player.reset_stats()
	for id: String in passives:
		var def: Dictionary = GameData.PASSIVES[id]
		player.stats[def["stat"]] += float(def["per"]) * int(passives[id])
	for id: String in forge:
		var fdef: Dictionary = GameData.FORGE[id]
		player.stats[fdef["stat"]] += float(fdef["per"]) * int(forge[id])
	for id: String in blessings:
		var bonus: Dictionary = GameData.BLESSINGS[id].get("bonus", {})
		for k: String in bonus:
			player.stats[k] += float(bonus[k])
	player.refresh_max_hp()


func step(dt: float) -> void:
	_time += dt
	for id: String in weapons:
		var s := GameData.weapon_stats(id, weapons[id], evolved.has(id))
		if id == "kreis":
			_orbit(dt, s, mini(int(s["count"]) + int(player.stats["amount"]), ORB_CAP))
			continue
		_timers[id] -= dt
		if _timers[id] <= 0.0:
			_timers[id] = maxf(MIN_COOLDOWN, float(s["cd"]) * float(player.stats["cooldown"]))
			_fire(id, s)
	_move_projectiles(dt)
	_render()


## Damage of one hit; luck is the chance of a double-damage critical hit.
func _damage(s: Dictionary) -> float:
	var crit := 1.0
	if rng.randf() < float(player.stats["luck"]):
		crit = 3.0 if blessings.has("prometheus") else 2.0
	if blessings.has("berserker") and player.hp < player.max_hp * 0.5:
		crit *= 1.4
	return float(s["dmg"]) * maxf(0.1, float(player.stats["might"])) * crit * curse_mult


func _fire(id: String, s: Dictionary) -> void:
	var area := float(player.stats["area"])
	var count: int = int(s["count"]) + int(player.stats["amount"])
	match id:
		"speer":
			var target := horde.nearest(player.position, 400.0)
			var dir := Vector2(player.facing, 0.0) if target < 0 else (horde.pos[target] - player.position).normalized()
			for k in count:
				var a := dir.angle() + (k - (count - 1) * 0.5) * 0.14
				_spawn(Kind.SPEAR, Vector2.from_angle(a) * float(s["speed"]), _damage(s), int(s["pierce"]), 1.4, 0.0, 0.0, 6.0 * area)
		"axt":
			for k in count:
				var side := player.facing if k % 2 == 0 else -player.facing
				var v := Vector2(side * rng.randf_range(40.0, 90.0), -rng.randf_range(190.0, 230.0))
				_spawn(Kind.AXE, v, _damage(s), int(s["pierce"]), 2.2, GRAVITY, 14.0 * side, 8.0 * area)
		"blitz":
			_lightning(s)
		"obolos":
			for k in count:
				var a := player.aim.angle() + (k - (count - 1) * 0.5) * 0.22
				_spawn(Kind.COIN, Vector2.from_angle(a) * float(s["speed"]), _damage(s), int(s["pierce"]), 0.9, 0.0, 0.0, 5.0 * area)
		"frost":
			var r := float(s["radius"]) * area
			for e in horde.query(player.position, r, _scratch):
				horde.hit(e, _damage(s), (horde.pos[e] - player.position).normalized() * 150.0)
			fx.ring(player.position, r, Color(0.6, 0.85, 1.0))
		"raben":
			for k in count:
				var a := rng.randf() * TAU
				_spawn(Kind.RAVEN, Vector2.from_angle(a) * float(s["speed"]), _damage(s), int(s["pierce"]), 3.0, 0.0, 0.0, 6.0 * area)
		"dolch":
			for k in count:
				var side := 1.0 if k % 2 == 0 else -1.0
				var a := player.aim.angle() + (k / 2) * 0.12 * side
				_spawn(Kind.SPEAR, Vector2.from_angle(a) * float(s["speed"]) * side, _damage(s), int(s["pierce"]), 0.6, 0.0, 0.0, 5.0 * area)
		"feuer":
			var r := float(s["radius"]) * area
			for k in count:
				var t := horde.nearest(player.position + Vector2.from_angle(rng.randf() * TAU) * 60.0, 220.0)
				if t < 0:
					break
				var at := horde.pos[t]
				for e in horde.query(at, r, _scratch):
					horde.hit(e, _damage(s), (horde.pos[e] - at).normalized() * 50.0)
				fx.ring(at, r, Color(1.0, 0.45, 0.15))
		"sense":
			var r := float(s["radius"]) * area
			var arc := float(s["arc"])
			for e in horde.query(player.position, r, _scratch):
				if arc >= 1.0 or (horde.pos[e] - player.position).normalized().dot(player.aim) >= arc:  # arc >= 1: full circle
					horde.hit(e, _damage(s), (horde.pos[e] - player.position).normalized() * 80.0)
			fx.ring(player.position + player.aim * r * 0.5, r * 0.5, Color(0.75, 0.9, 0.7))
		"dreizack":
			for k in count:
				var a := player.aim.angle() + (k - (count - 1) * 0.5) * 0.3
				_spawn(Kind.SPEAR, Vector2.from_angle(a) * float(s["speed"]), _damage(s), int(s["pierce"]), 1.2, 0.0, 0.0, 7.0 * area)
		"bogen":
			var aimed := {}
			for k in count:  # a different target per arrow while there are enough
				var t := horde.nearest(player.position, float(s["range"]), aimed)
				var dir := Vector2.from_angle(rng.randf() * TAU) if t < 0 else (horde.pos[t] - player.position).normalized()
				if t >= 0:
					aimed[horde.uid[t]] = true
				_spawn(Kind.SPEAR, dir * float(s["speed"]), _damage(s), int(s["pierce"]), 1.0, 0.0, 0.0, 5.0 * area)
		"kette":
			var reach := float(s["range"]) * area
			var target := horde.nearest(player.position, reach)
			var aim := (horde.pos[target] - player.position).normalized() if target >= 0 else player.aim
			for k in count:
				var dir := aim * (1.0 if k % 2 == 0 else -1.0)
				var hit := {}
				for step in int(reach / 12.0):  # sample the line; each enemy once
					for e in horde.query(player.position + dir * (step + 1) * 12.0, 8.0, _scratch):
						if not hit.has(horde.uid[e]):
							hit[horde.uid[e]] = true
							horde.hit(e, _damage(s), dir * 60.0)
				fx.bolt(player.position, player.position + dir * reach)
		"beben":
			var r := float(s["radius"]) * area
			for k in count:
				var outer := r * (1.0 + 0.5 * k)
				for e in horde.query(player.position, outer, _scratch):
					if horde.pos[e].distance_to(player.position) >= outer * 0.45:  # the wave, not the eye
						horde.hit(e, _damage(s), (horde.pos[e] - player.position).normalized() * 30.0)
				fx.ring(player.position, outer, Color(0.75, 0.6, 0.35))
		"hammer":
			for k in count:
				var a := player.aim.angle() + k * PI
				_spawn(Kind.HAMMER, Vector2.from_angle(a) * float(s["speed"]), _damage(s), int(s["pierce"]), 2.2, 0.0, 12.0, 9.0 * area)


func _spawn(kind: int, vel: Vector2, dmg: float, pierce: int, life: float, gravity: float, spin: float, radius: float) -> void:
	if _projs.size() >= PROJ_CAP:
		return
	var p := Proj.new()
	p.pos = player.position
	p.vel = vel
	p.dmg = dmg
	p.pierce = pierce
	p.life = life
	p.kind = kind
	p.gravity = gravity
	p.rot = vel.angle()
	p.spin = spin
	p.radius = radius
	_projs.append(p)


func _move_projectiles(dt: float) -> void:
	var i := 0
	while i < _projs.size():
		var p := _projs[i]
		p.age += dt
		if p.kind == Kind.RAVEN:
			_steer_raven(p, dt)
		elif p.kind == Kind.HAMMER and p.age > HAMMER_OUT:
			var back := player.position - p.pos
			if back.length_squared() < 100.0:
				p.life = 0.0
			p.vel = back.normalized() * p.vel.length()
		p.vel.y += p.gravity * dt
		p.pos += p.vel * dt
		p.rot = p.rot + p.spin * dt if p.spin != 0.0 else p.vel.angle()
		p.life -= dt
		for e in horde.query(p.pos, p.radius, _scratch):
			var id := horde.uid[e]
			if p.hits.has(id):
				continue
			p.hits[id] = true
			horde.hit(e, p.dmg, p.vel.normalized() * 60.0)
			p.pierce -= 1
			if p.pierce < 0:
				break
		if p.life <= 0.0 or p.pierce < 0:
			_projs[i] = _projs[_projs.size() - 1]
			_projs.pop_back()
		else:
			i += 1


## Turn toward the closest enemy near the raven (grid query, not a full scan).
func _steer_raven(p: Proj, dt: float) -> void:
	var best := -1
	var best_d := INF
	for e in horde.query(p.pos, 110.0, _scratch):
		var d := horde.pos[e].distance_squared_to(p.pos)
		if d < best_d:
			best_d = d
			best = e
	if best < 0:
		return
	var want := (horde.pos[best] - p.pos).angle()
	var a := rotate_toward(p.vel.angle(), want, RAVEN_TURN * dt)
	p.vel = Vector2.from_angle(a) * p.vel.length()


func _lightning(s: Dictionary) -> void:
	var visited := {}
	var from := player.position
	var e := horde.nearest(from, float(s["range"]))
	var jumps := 0
	while e >= 0 and jumps <= int(s["chains"]):
		var at := horde.pos[e]
		visited[horde.uid[e]] = true
		fx.bolt(from, at)
		horde.hit(e, _damage(s), (at - from).normalized() * 40.0)
		from = at
		e = horde.nearest(from, 90.0 * float(player.stats["area"]), visited)
		jumps += 1


func _orbit(dt: float, s: Dictionary, count: int) -> void:
	_orb_angle = fmod(_orb_angle + dt * 3.2, TAU)
	var r := float(s["radius"]) * float(player.stats["area"])
	for k in count:
		var at := player.position + Vector2.from_angle(_orb_angle + TAU * k / count) * r
		for e in horde.query(at, 6.0 * float(player.stats["area"]), _scratch):
			var id := horde.uid[e]
			if _orb_cool.get(id, 0.0) > _time:
				continue
			_orb_cool[id] = _time + ORBIT_HIT_COOLDOWN
			horde.hit(e, _damage(s), (horde.pos[e] - player.position).normalized() * 90.0)
		_orb_pool.put(k, at.round(), 0.0, false)
	_orb_pool.finish(count)
	if _orb_cool.size() > 2000:  # forget long-dead enemies
		for id in _orb_cool.keys():
			if _orb_cool[id] < _time:
				_orb_cool.erase(id)


func _render() -> void:
	var fill := [0, 0, 0, 0, 0]
	for p in _projs:
		_pools[p.kind].put(fill[p.kind], p.pos.round(), p.rot, false)
		fill[p.kind] += 1
	for k in _pools.size():
		_pools[k].finish(fill[k])
