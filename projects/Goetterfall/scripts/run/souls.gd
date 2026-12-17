class_name Souls
extends Node2D
## Pickups dropped by the dead (souls = XP, coins = gold). Pulled in once inside the magnet radius;
## merged when there are too many.

const CAP := 900
const PICKUP := 8.0
const FLY_SPEED := 240.0

var n := 0
var capacity := 0
var pos := PackedVector2Array()
var value := PackedInt32Array()
var flying := PackedByteArray()
var _pool: SpritePool
var _t := 0.0


func setup(tex: String = "res://art/soul.png", cap: int = CAP) -> void:
	capacity = cap
	pos.resize(cap)
	value.resize(cap)
	flying.resize(cap)
	_pool = SpritePool.new()
	add_child(_pool)
	_pool.setup(load(tex), cap, true)


func drop(at: Vector2, v: int) -> void:
	if n >= capacity:
		value[n - 1] += v  # full: fold into the newest soul instead of losing XP
		return
	pos[n] = at
	value[n] = v
	flying[n] = 0
	n += 1


## Moves souls toward the target; returns the XP collected this frame.
## claim: 1-based hero slot. A soul flies to the first hero whose magnet catches it, nobody else.
func step(dt: float, target: Vector2, magnet: float, claim: int = 1) -> int:
	_t += dt
	var gained := 0
	var m2 := magnet * magnet
	var i := n - 1
	while i >= 0:
		var to := target - pos[i]
		var d2 := to.length_squared()
		if d2 <= PICKUP * PICKUP:
			gained += value[i]
			n -= 1
			pos[i] = pos[n]
			value[i] = value[n]
			flying[i] = flying[n]
		else:
			if flying[i] == claim or (flying[i] == 0 and d2 < m2):
				flying[i] = claim
				pos[i] += to / sqrt(d2) * minf(FLY_SPEED * dt, sqrt(d2))
		i -= 1
	return gained


## Pulls every soul on the map (boss reward later).
func vacuum() -> void:
	for i in n:
		flying[i] = 1


func render() -> void:
	for i in n:
		var bob := roundf(sin(_t * 4.0 + i) * 1.0)
		_pool.put(i, pos[i].round() + Vector2(0, bob), 0.0, false)
	_pool.finish(n)
