class_name SpritePool
extends MultiMeshInstance2D
## Draws many copies of one texture in a single draw call (enemies, projectiles, souls).
## Per instance: position, rotation, horizontal flip and a white hit-flash (custom data .x).

const FLASH_SHADER := """
shader_type canvas_item;
varying float flash;
void vertex() { flash = INSTANCE_CUSTOM.x; }
void fragment() {
	vec4 c = texture(TEXTURE, UV) * COLOR;
	c.rgb = mix(c.rgb, vec3(1.0), flash);
	COLOR = c;
}
"""
const GLOW_SHADER := """
shader_type canvas_item;
render_mode unshaded;
"""

var capacity := 0
var _mm: MultiMesh


## glow: ignores the darkness (souls, projectiles). Otherwise lit by 2D lights and able to flash.
func setup(tex: Texture2D, cap: int, glow: bool) -> void:
	assert(tex != null and cap > 0)
	capacity = cap
	texture = tex
	var half := tex.get_size() * 0.5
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
	material = mat


func put(i: int, at: Vector2, rot: float, flip: bool, flash: float = 0.0, scale_f: float = 1.0) -> void:
	_mm.set_instance_transform_2d(i, Transform2D(rot, Vector2(-scale_f if flip else scale_f, scale_f), 0.0, at))
	if _mm.use_custom_data:
		_mm.set_instance_custom_data(i, Color(flash, 0.0, 0.0, 0.0))


func finish(count: int) -> void:
	_mm.visible_instance_count = mini(count, capacity)
