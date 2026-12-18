class_name Boss
extends Node2D
## A fallen god living in the horde (so every weapon hits it) plus its attack patterns and bullets.
## Hel: rings of soul bolts, summons Draugr; below half HP she attacks faster and denser.
## Fallen hero (fallen = true): aimed fans of bolts, one more bolt per weapon of its old build.

signal defeated(at: Vector2)
signal phase_two(at: Vector2)
## Every attack: big = a ring or wall (shockwave + shake), else an aimed volley (flare only).
signal cast(at: Vector2, big: bool)
## A lunge starts: from the god toward where it will land (the arena shows a warning).
signal charge(at: Vector2, to: Vector2)

const BOLT_CAP := 300
const BOLT_SPEED := 70.0
const BOLT_LIFE := 6.0
const BOLT_DMG := 12.0
const BOLT_HIT_R := 6.0
const BOLT_SCALE := 2.6  # drawn larger than the hit radius suggests, pulsing

var kind := GameData.HEL
var max_hp := 1.0
var hp_frac := 1.0
var active := false
var fallen := false
var fan := 3  # bolts per aimed volley (fallen hero)
## "rings" (Hel), "dash" (Fenrir), "spear" (Odin), "bloom" (Persephone), "war" (Ares: dash + spear wall),
## "kronos" (all three by HP phase)
var pattern := "rings"
var phase := 1  # 2 below half life: faster, plus an aimed volley on top of the god's own pattern
var _wrath_t := 0.0
var summon_kind := GameData.DRAUGR
var _dash_t := 0.0
var _volleys := 0
var _base_speed := 0.0

var _horde: Horde
var _players: Array[Player] = []
var _rng: RandomNumberGenerator
var _uid := -1
var _index := -1
var _ring_t := 2.0
var _summon_t := 5.0
var _spin := 0.0
var _bolt_pos := PackedVector2Array()
var _bolt_vel := PackedVector2Array()
var _bolt_life := PackedFloat32Array()
var _pool: SpritePool


func setup(horde: Horde, players: Array[Player], rng: RandomNumberGenerator) -> void:
	_horde = horde
	_players = players
	_rng = rng
	_pool = SpritePool.new()
	add_child(_pool)
	_pool.setup(load("res://art/helbolt.png"), BOLT_CAP, true)
	z_index = 8


func spawn(at: Vector2, hp_mult: float) -> bool:
	if not _horde.spawn(kind, at, hp_mult):
		return false
	_index = _horde.n - 1
	_uid = _horde.uid[_index]
	_base_speed = _horde.speed[_index]
	max_hp = _horde.hp[_index]
	phase = 1
	_wrath_t = 2.0
	active = true
	return true


func step(dt: float) -> void:
	_move_bolts(dt)
	if not active:
		return
	_index = _find()
	if _index < 0 or _horde.hp[_index] <= 0.0:
		active = false
		hp_frac = 0.0
		defeated.emit(_horde.pos[_index] if _index >= 0 else _players[0].position)
		return
	hp_frac = _horde.hp[_index] / max_hp
	_horde.push[_index] = Vector2.ZERO  # gods do not get knocked back
	if fallen:
		_ring_t -= dt
		if _ring_t <= 0.0:
			_ring_t = 1.4
			_aimed(_horde.pos[_index], fan)
		return
	var enraged := hp_frac < 0.5
	if enraged and phase == 1:
		phase = 2
		_base_speed *= 1.25
		_horde.speed[_index] = _base_speed
		_ring(_horde.pos[_index], 32)
		phase_two.emit(_horde.pos[_index])
	if phase == 2:
		_wrath_t -= dt
		if _wrath_t <= 0.0:
			_wrath_t = 4.0
			_aimed(_horde.pos[_index], 5)
	_ring_t -= dt
	if pattern == "dash" or pattern == "war":
		_step_dash(dt, enraged, pattern == "war")
	elif pattern == "kronos":
		_step_kronos(dt)
	elif pattern == "spear":
		_step_spear(enraged)
	elif pattern == "bloom":
		_step_bloom(enraged)
	elif _ring_t <= 0.0:
		_ring_t = 1.8 if enraged else 3.0
		_ring(_horde.pos[_index], 24 if enraged else 16)
	_summon_t -= dt
	if _summon_t <= 0.0:
		_summon_t = 6.0
		for k in 6:
			_horde.spawn(summon_kind, _horde.pos[_index] + Vector2.from_angle(TAU * k / 6.0) * 30.0, 2.0)


## Fenrir: lunges at the player (speed x6 for 0.6 s), then howls a ring of bolts where he lands.
## Kronos wears the gods he ate: Hel's rings, then Odin's spears, then Ares' charge.
func _step_kronos(dt: float) -> void:
	if hp_frac > 0.66:
		if _ring_t <= 0.0:
			_ring_t = 2.4
			_ring(_horde.pos[_index], 20)
	elif hp_frac > 0.33:
		_step_spear(true)
	else:
		_step_dash(dt, true, true)


func _step_dash(dt: float, enraged: bool, wall: bool) -> void:
	if _dash_t > 0.0:
		_dash_t -= dt
		if _dash_t <= 0.0:
			_horde.speed[_index] = _base_speed
			if wall:  # Ares (and Kronos) land and throw a wall of spears at you
				_aimed(_horde.pos[_index], 9 if enraged else 7, 2.0)
			else:
				_ring(_horde.pos[_index], 14 if enraged else 10)
	elif _ring_t <= 0.0:
		_ring_t = 2.2 if enraged else 3.5
		_dash_t = 0.6
		_horde.speed[_index] = _base_speed * 6.0
		var from := _horde.pos[_index]
		var to := _target(from).position
		charge.emit(from, from + (to - from).limit_length(_base_speed * 6.0 * 0.6))


## Clears the boss and its bolts (realm change). The horde entry is removed by the caller.
func reset() -> void:
	active = false
	max_hp = 1.0
	hp_frac = 1.0
	_dash_t = 0.0
	_volleys = 0
	_ring_t = 2.0
	_summon_t = 5.0
	_bolt_pos.resize(0)
	_bolt_vel.resize(0)
	_bolt_life.resize(0)
	_pool.finish(0)


## The nearest living hero (co-op); the first one when all are down.
func _target(at: Vector2) -> Player:
	var best := _players[0]
	var best_d := INF
	for p in _players:
		var d := at.distance_squared_to(p.position)
		if not p.is_dead() and d < best_d:
			best_d = d
			best = p
	return best


## Index of the boss in the horde; the horde compacts, so look it up by uid each frame.
func _find() -> int:
	if _index >= 0 and _index < _horde.n and _horde.uid[_index] == _uid:
		return _index
	for i in _horde.n:
		if _horde.uid[i] == _uid:
			return i
	return -1


func _ring(at: Vector2, count: int) -> void:
	cast.emit(at, true)
	_spin += 0.2
	for k in count:
		if _bolt_pos.size() >= BOLT_CAP:
			return
		_bolt_pos.append(at)
		_bolt_vel.append(Vector2.from_angle(_spin + TAU * k / count) * BOLT_SPEED)
		_bolt_life.append(BOLT_LIFE)


## Odin: fast Gungnir volleys at the player; every 4th volley is a spiral ring instead.
func _step_spear(enraged: bool) -> void:
	if _ring_t > 0.0:
		return
	_ring_t = 1.5 if enraged else 2.5
	_volleys += 1
	if _volleys % 4 == 0:
		_ring(_horde.pos[_index], 28 if enraged else 20)
	else:
		_aimed(_horde.pos[_index], 3 if enraged else 1, 3.0)


## Persephone: a flower of bolts, petals alternating fast and slow so two rings open up;
## below half HP she also throws a fan of thorns at the player.
func _step_bloom(enraged: bool) -> void:
	if _ring_t > 0.0:
		return
	_ring_t = 3.0
	_volleys += 1
	var at := _horde.pos[_index]
	for k in 12:
		if _bolt_pos.size() >= BOLT_CAP:
			break
		_bolt_pos.append(at)
		if k == 0:
			cast.emit(at, true)
		_bolt_vel.append(Vector2.from_angle(_volleys * 0.26 + TAU * k / 12.0) * BOLT_SPEED * (1.6 if k % 2 == 0 else 0.8))
		_bolt_life.append(BOLT_LIFE)
	if enraged:
		_aimed(at, 5)


func _aimed(at: Vector2, count: int, speed_mult: float = 1.4) -> void:
	cast.emit(at, count >= 7)
	var dir := (_target(at).position - at).angle()
	for k in count:
		if _bolt_pos.size() >= BOLT_CAP:
			return
		_bolt_pos.append(at)
		_bolt_vel.append(Vector2.from_angle(dir + (k - (count - 1) * 0.5) * 0.25) * BOLT_SPEED * speed_mult)
		_bolt_life.append(BOLT_LIFE)


func _move_bolts(dt: float) -> void:
	var i := 0
	while i < _bolt_pos.size():
		_bolt_pos[i] += _bolt_vel[i] * dt
		_bolt_life[i] -= dt
		var hit := false
		for p in _players:
			if not p.is_dead() and _bolt_pos[i].distance_squared_to(p.position) < BOLT_HIT_R * BOLT_HIT_R:
				p.hurt(BOLT_DMG)
				hit = true
				break
		if hit or _bolt_life[i] <= 0.0:
			var last := _bolt_pos.size() - 1
			_bolt_pos[i] = _bolt_pos[last]
			_bolt_vel[i] = _bolt_vel[last]
			_bolt_life[i] = _bolt_life[last]
			_bolt_pos.resize(last)
			_bolt_vel.resize(last)
			_bolt_life.resize(last)
		else:
			var pulse := BOLT_SCALE * (1.0 + 0.15 * sin(_bolt_life[i] * 14.0 + i))
			_pool.put(i, _bolt_pos[i].round(), _bolt_vel[i].angle(), false, 0.0, pulse)
			i += 1
	_pool.finish(_bolt_pos.size())
