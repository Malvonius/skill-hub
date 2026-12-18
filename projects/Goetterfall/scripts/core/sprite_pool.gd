class_name SpritePool
extends MultiMeshInstance2D
## Draws many copies of one texture in a single draw call (enemies, projectiles, souls).
## Per instance: position, rotation, horizontal flip and a white hit-flash (custom data .x).

const FLASH_SHADER := """
shader_type canvas_item;
uniform float frames = 1.0;
uniform vec4 outline : source_color = vec4(1.0, 0.82, 0.6, 1.0);
varying float flash;
void vertex() {
	flash = INSTANCE_CUSTOM.x;
	// walk cycle: strip frame, waddle and bob, phase per instance so the horde is not in step
	float ph = TIME * 9.0 + float(INSTANCE_ID) * 1.7;
	UV.x = (UV.x + floor(mod(ph * 0.45, frames))) / frames;
	VERTEX.x -= sin(ph) * 0.1 * VERTEX.y;
	VERTEX.y -= abs(cos(ph)) * 1.2;
}
void fragment() {
	vec4 c = texture(TEXTURE, UV) * COLOR;
	if (c.a < 0.5) {  // bright rim around the creature so it stands out from the ground
		vec2 px = TEXTURE_PIXEL_SIZE;
		float a = texture(TEXTURE, UV + vec2(px.x, 0.0)).a + texture(TEXTURE, UV - vec2(px.x, 0.0)).a
			+ texture(TEXTURE, UV + vec2(0.0, px.y)).a + texture(TEXTURE, UV - vec2(0.0, px.y)).a;
		c = a > 0.5 ? outline : c;
	}
	c.rgb = mix(c.rgb, vec3(1.0), flash);
	COLOR = c;
}
"""
## Heroes: the same rim, in the hero's colour.
const OUTLINE_SHADER := """
shader_type canvas_item;
uniform vec4 outline : source_color = vec4(0.5, 0.95, 1.0, 1.0);
void fragment() {
	vec4 c = texture(TEXTURE, UV) * COLOR;
	if (c.a < 0.5) {
		vec2 px = TEXTURE_PIXEL_SIZE;
		float a = texture(TEXTURE, UV + vec2(px.x, 0.0)).a + texture(TEXTURE, UV - vec2(px.x, 0.0)).a
			+ texture(TEXTURE, UV + vec2(0.0, px.y)).a + texture(TEXTURE, UV - vec2(0.0, px.y)).a;
		c = a > 0.5 ? outline * vec4(1.0, 1.0, 1.0, COLOR.a) : c;
	}
	COLOR = c;
}
"""
const GLOW_SHADER := """
shader_type canvas_item;
render_mode unshaded;
"""

## Online co-op: while record is on, every put() is also packed into rec (2 ints per instance,
## positions relative to origin) so the host can send what it drew. See Coop.
static var record := false
static var origin := Vector2.ZERO

var capacity := 0
var rec := PackedInt32Array()
var _mm: MultiMesh


## glow: ignores the darkness (souls, projectiles). Otherwise lit by 2D lights and able to flash.
## frames: tex is a horizontal strip of that many walk frames (not glow pools).
func setup(tex: Texture2D, cap: int, glow: bool, frames: int = 1) -> void:
	assert(tex != null and cap > 0)
	capacity = cap
	texture = tex
	var half := Vector2(tex.get_width() / float(frames), tex.get_height()) * 0.5 * (GameData.ART_SCALE if glow else GameData.CREATURE_SCALE)
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = PackedVector2Array([Vector2(-half.x, -half.y), Vector2(half.x, -half.y), Vector2(half.x, half.y), Vector2(-half.x, half.y)])
	arrays[Mesh.ARRAY_TEX_UV] = PackedVector2Array([Vector2(0, 0), Vector2(1, 0), Vector2(1, 1), Vector2(0, 1)])
	arrays[Mesh.ARRAY_INDEX] = PackedInt32Array([0, 1, 2, 0, 2, 3])
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_mm = MultiMesh.new()
	_mm.transform_format = MultiMesh.TRANSFORM_2D
	_mm.use_custom_data = not glow
	_mm.mesh = mesh
	_mm.instance_count = cap
	_mm.visible_instance_count = 0
	multimesh = _mm
	var shader := Shader.new()
	shader.code = GLOW_SHADER if glow else FLASH_SHADER
	var mat := ShaderMaterial.new()
	mat.shader = shader
	if not glow:
		mat.set_shader_parameter("frames", float(frames))
	material = mat


func put(i: int, at: Vector2, rot: float, flip: bool, flash: float = 0.0, scale_f: float = 1.0) -> void:
	_mm.set_instance_transform_2d(i, Transform2D(rot, Vector2(-scale_f if flip else scale_f, scale_f), 0.0, at))
	if _mm.use_custom_data:
		_mm.set_instance_custom_data(i, Color(flash, 0.0, 0.0, 0.0))
	if record:
		var x := roundi(at.x - origin.x)
		var y := roundi(at.y - origin.y)
		if absi(x) < 32000 and absi(y) < 32000:  # farther away nobody can see it
			rec.append((x << 16) | (y & 0xFFFF))
			rec.append(int(fposmod(rot, TAU) * 40.0) | (int(flip) << 8) | (int(clampf(flash, 0.0, 1.0) * 255.0) << 9) | (clampi(roundi(scale_f * 32.0), 0, 255) << 17))


## Draws instances packed by put() on another machine (co-op client).
func put_packed(data: PackedInt32Array, at: Vector2) -> void:
	var count := mini(data.size() / 2, capacity)
	for j in count:
		var a := data[j * 2]
		var b := data[j * 2 + 1]
		var y := a & 0xFFFF
		if y >= 32768:
			y -= 65536
		put(j, at + Vector2(a >> 16, y), float(b & 0xFF) / 40.0, (b >> 8) & 1 == 1, float((b >> 9) & 0xFF) / 255.0, float((b >> 17) & 0xFF) / 32.0)
	finish(count)


func finish(count: int) -> void:
	_mm.visible_instance_count = mini(count, capacity)
