class_name PlayerInput
## Input layer: builds the InputMap actions from the saved key bindings plus fixed extras
## (arrow keys, Enter, gamepad), and turns them into a move vector.

## action -> [label, default physical key]. Save.keys overrides the key.
const ACTIONS := {
	"move_up": ["Hoch", KEY_W], "move_down": ["Runter", KEY_S],
	"move_left": ["Links", KEY_A], "move_right": ["Rechts", KEY_D],
	"use": ["Benutzen", KEY_E], "menu": ["Menü", KEY_ESCAPE],
	"map": ["Karte", KEY_TAB],
}
const EXTRA_KEYS := {
	"move_up": [KEY_UP], "move_down": [KEY_DOWN], "move_left": [KEY_LEFT], "move_right": [KEY_RIGHT],
	"use": [KEY_ENTER, KEY_KP_ENTER, KEY_SPACE], "menu": [], "map": [KEY_M],
}
const PAD_BUTTONS := {
	"move_up": JOY_BUTTON_DPAD_UP, "move_down": JOY_BUTTON_DPAD_DOWN,
	"move_left": JOY_BUTTON_DPAD_LEFT, "move_right": JOY_BUTTON_DPAD_RIGHT,
	"use": JOY_BUTTON_A, "menu": JOY_BUTTON_START, "map": JOY_BUTTON_BACK,
}
const PAD_AXES := {
	"move_up": [JOY_AXIS_LEFT_Y, -1.0], "move_down": [JOY_AXIS_LEFT_Y, 1.0],
	"move_left": [JOY_AXIS_LEFT_X, -1.0], "move_right": [JOY_AXIS_LEFT_X, 1.0],
}
const DEADZONE := 0.25
const PAD_HINT := "Controller: Stick/Steuerkreuz bewegen · A wählen · B zurück · Start Menü"


## (Re)creates every action. Safe to call again after a rebind.
static func setup() -> void:
	for action: String in ACTIONS:
		if InputMap.has_action(action):
			InputMap.erase_action(action)
		InputMap.add_action(action, DEADZONE)
		var keys: Array = [key_of(action)] + EXTRA_KEYS[action]
		for k: int in keys:
			var ev := InputEventKey.new()
			ev.physical_keycode = k
			InputMap.action_add_event(action, ev)
		var pb := InputEventJoypadButton.new()
		pb.button_index = PAD_BUTTONS[action]
		InputMap.action_add_event(action, pb)
		if PAD_AXES.has(action):
			var pm := InputEventJoypadMotion.new()
			pm.axis = PAD_AXES[action][0]
			pm.axis_value = PAD_AXES[action][1]
			InputMap.action_add_event(action, pm)


static func key_of(action: String) -> int:
	return int(Save.keys.get(action, ACTIONS[action][1]))


static func key_name(action: String) -> String:
	return OS.get_keycode_string(DisplayServer.keyboard_get_keycode_from_physical(key_of(action)))


## Binds a physical key; an action that had this key gets the old one, so nothing is left unbound.
static func rebind(action: String, physical: int) -> void:
	if not ACTIONS.has(action) or physical == KEY_NONE:
		return
	var old := key_of(action)
	for other: String in ACTIONS:
		if other != action and key_of(other) == physical:
			Save.keys[other] = old
	Save.keys[action] = physical
	setup()


static func move_vector(_player_id: int = 0) -> Vector2:
	if not InputMap.has_action("move_up"):
		setup()
	return Input.get_vector("move_left", "move_right", "move_up", "move_down")
