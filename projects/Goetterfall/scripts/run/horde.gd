class_name Horde
extends Node2D
## All enemies as parallel arrays (no node per enemy). A uniform grid (linked lists per cell)
## answers "who is near this point" for weapons and contact damage.
## Dead enemies keep hp <= 0 until compact() at the end of the frame, so indices stay valid while weapons hit.

signal died(kind: int, at: Vector2)
signal champion_died(at: Vector2, affix: int)

const CELL := 32.0
const KNOCKBACK_DECAY := 8.0
const SEPARATION := 9.0
const MAX_RADIUS := 18.0  # largest enemy hit circle (Hel); query reach depends on it
const CHAMP_HP := 8.0
const CHAMP_DMG := 1.5
const CHAMP_SCALE := 1.5
const AFFIXES: Array[String] = ["", "Flink", "Gepanzert", "Vampirisch", "Explosiv", "Beschwörer"]  # champ value -> name tag
const SWIFT := 1.6  # Flink: speed factor
const ARMOR := 0.5  # Gepanzert: damage taken
const LEECH := 0.04  # Vampirisch: share of full life healed per second
const AURA_RADIUS := 70.0
const AURA_SPEED := 1.35  # neighbours of a champion run this much faster

var fx: Fx  # damage numbers and sparks; null in bare tests
var map: StageMap  # obstacles and walls of the stage; null in tests without an arena
var capacity := 0
var dmg_scale := 1.0  # set by the arena: later realms and long runs hit harder
var n := 0
var pos := PackedVector2Array()
var push := PackedVector2Array()   # knockback velocity
var hp := PackedFloat32Array()
var speed := PackedFloat32Array()
var dmg := PackedFloat32Array()
var radius := PackedFloat32Array()
var kind := PackedInt32Array()
var uid := PackedInt32Array()
var flash := PackedFloat32Array()
var champ := PackedByteArray()  # >0: champion elite (value = affix), bigger and tougher, speeds up its neighbours

var _full := {}  # uid -> full life of a vampiric champion
var _next := PackedInt32Array()
var _head := {}
var _uid_counter := 0
var _pools: Array[SpritePool] = []
var _pool_fill := PackedInt32Array()


func setup(cap: int) -> void:
	capacity = cap
	# Packed arrays are values in GDScript: resize each member directly, not through a loop copy.
	pos.resize(cap)
	push.resize(cap)
	hp.resize(cap)
	speed.resize(cap)
	dmg.resize(cap)
	radius.resize(cap)
	flash.resize(cap)
	champ.resize(cap)
	kind.resize(cap)
	uid.resize(cap)
	_next.resize(cap)
	_pool_fill.resize(GameData.ENEMIES.size())
	for def in GameData.ENEMIES:
		var pool := SpritePool.new()
		add_child(pool)
		pool.setup(load(String(def["tex"]).replace(".png", "_walk.png")), cap, false, 4)
		_pools.append(pool)


func spawn(k: int, at: Vector2, hp_mult: float) -> bool:
	if n >= capacity:
		return false
	var def: Dictionary = GameData.ENEMIES[k]
	pos[n] = at
	push[n] = Vector2.ZERO
	hp[n] = def["hp"] * hp_mult
	speed[n] = def["speed"] * randf_range(0.9, 1.1)
	dmg[n] = def["dmg"] * dmg_scale
	radius[n] = def["radius"]
	kind[n] = k
	_uid_counter += 1
	uid[n] = _uid_counter
	flash[n] = 0.0
	champ[n] = 0
	n += 1
	return true


## Moves everyone toward the target, applies knockback, then rebuilds the grid and pushes overlapping neighbours apart.
## targets: the living heroes; each enemy walks to the nearest one.
func step(dt: float, targets: PackedVector2Array) -> void:
	var decay := maxf(0.0, 1.0 - KNOCKBACK_DECAY * dt)
	var many := targets.size() > 1
	var auras := champions()
	for c in auras:
		if champ[c] == 3:
			hp[c] = minf(float(_full.get(uid[c], hp[c])), hp[c] + float(_full.get(uid[c], 0.0)) * LEECH * dt)
	for i in n:
		var p := pos[i]
		var to := (_nearest_target(p, targets) if many else targets[0]) - p
		var d := to.length()
		var v := push[i]
		if d > 1.0:
			v += to * (speed[i] * _aura_mult(p, auras) / d)
		pos[i] = p + v * dt if map == null else map.resolve(p + v * dt, minf(radius[i], StageMap.PAD))
		push[i] = push[i] * decay
		if flash[i] > 0.0:
			flash[i] = maxf(0.0, flash[i] - dt * 7.0)
	rebuild_grid()
	_separate()


func rebuild_grid() -> void:
	_head.clear()
	for i in n:
		var key := _key(pos[i])
		_next[i] = _head.get(key, -1)
		_head[key] = i


func _separate() -> void:
	for i in n:
		var j: int = _head.get(_key(pos[i]), -1)
		var checks := 0
		while j != -1 and checks < 6:
			if j != i:
				var off := pos[i] - pos[j]
				var d2 := off.length_squared()
				if d2 < SEPARATION * SEPARATION and d2 > 0.0001:
					pos[i] += off * ((SEPARATION - sqrt(d2)) * 0.25 / sqrt(d2))
				checks += 1
			j = _next[j]


static func _key(p: Vector2) -> int:
	return (int(floor(p.x / CELL)) + 32768) * 65536 + (int(floor(p.y / CELL)) + 32768)


## Fills `out` with living enemies whose body touches the circle. Uses the grid built this frame.
func query(center: Vector2, r: float, out: PackedInt32Array) -> PackedInt32Array:
	out.clear()
	var reach := r + MAX_RADIUS
	var x0 := int(floor((center.x - reach) / CELL))
	var x1 := int(floor((center.x + reach) / CELL))
	var y0 := int(floor((center.y - reach) / CELL))
	var y1 := int(floor((center.y + reach) / CELL))
	for cx in range(x0, x1 + 1):
		for cy in range(y0, y1 + 1):
			var j: int = _head.get((cx + 32768) * 65536 + (cy + 32768), -1)
			while j != -1:
				if hp[j] > 0.0:
					var rr := r + radius[j]
					if pos[j].distance_squared_to(center) <= rr * rr:
						out.append(j)
				j = _next[j]
	return out


## Nearest living enemy within max_dist (or -1). Linear scan: called a few times per second.
func nearest(center: Vector2, max_dist: float, skip: Dictionary = {}) -> int:
	var best := -1
	var best_d := max_dist * max_dist
	for i in n:
		if hp[i] <= 0.0 or skip.has(uid[i]):
			continue
		var d := pos[i].distance_squared_to(center)
		if d < best_d:
			best_d = d
			best = i
	return best


## Returns true when this hit killed the enemy.
func hit(i: int, amount: float, knock: Vector2) -> bool:
	if hp[i] <= 0.0:
		return false
	if champ[i] == 2:
		amount *= ARMOR
	hp[i] -= amount
	if fx != null and flash[i] < 0.5:  # one number per enemy per flash keeps the screen readable
		fx.hit(pos[i], amount, knock if knock != Vector2.ZERO else Vector2.UP)
	flash[i] = 1.0
	push[i] += knock
	if hp[i] <= 0.0:
		if champ[i] > 0:
			_full.erase(uid[i])
			champion_died.emit(pos[i], champ[i])
		died.emit(kind[i], pos[i])
		return true
	return false


## Turns enemy i into a champion: many times the life, harder hits, drawn bigger, plus an affix
## (1 Flink, 2 Gepanzert, 3 Vampirisch, 4 Explosiv, 5 Beschwörer; 0 rolls one).
func make_champion(i: int, affix := 0) -> void:
	if i < 0 or i >= n or champ[i] > 0:
		return
	champ[i] = affix if affix > 0 else randi_range(1, AFFIXES.size() - 1)
	hp[i] *= CHAMP_HP
	dmg[i] *= CHAMP_DMG
	if champ[i] == 1:
		speed[i] *= SWIFT
	elif champ[i] == 3:
		_full[uid[i]] = hp[i]


## Name tag of champion i ("" for plain enemies).
func affix_name(i: int) -> String:
	return AFFIXES[champ[i]]


## Indices of living champions.
func champions() -> PackedInt32Array:
	var out := PackedInt32Array()
	for i in n:
		if champ[i] > 0:
			out.append(i)
	return out


func _aura_mult(p: Vector2, auras: PackedInt32Array) -> float:
	for c in auras:
		if p.distance_squared_to(pos[c]) < AURA_RADIUS * AURA_RADIUS:
			return AURA_SPEED
	return 1.0


## Swap-removes the dead. Call once per frame after all weapons ran.
func compact() -> void:
	var i := 0
	while i < n:
		if hp[i] <= 0.0:
			n -= 1
			pos[i] = pos[n]
			push[i] = push[n]
			hp[i] = hp[n]
			speed[i] = speed[n]
			dmg[i] = dmg[n]
			radius[i] = radius[n]
			kind[i] = kind[n]
			uid[i] = uid[n]
			flash[i] = flash[n]
			champ[i] = champ[n]
		else:
			i += 1


static func _nearest_target(p: Vector2, targets: PackedVector2Array) -> Vector2:
	var best := targets[0]
	var best_d := p.distance_squared_to(best)
	for t in targets:
		var d := p.distance_squared_to(t)
		if d < best_d:
			best_d = d
			best = t
	return best


func render(targets: PackedVector2Array) -> void:
	_pool_fill.fill(0)
	var many := targets.size() > 1
	for i in n:
		var k := kind[i]
		var slot := _pool_fill[k]
		var tx := (_nearest_target(pos[i], targets) if many else targets[0]).x
		_pools[k].put(slot, pos[i].round(), 0.0, tx < pos[i].x, flash[i], CHAMP_SCALE if champ[i] > 0 else 1.0)
		_pool_fill[k] = slot + 1
	for k in _pools.size():
		_pools[k].finish(_pool_fill[k])
