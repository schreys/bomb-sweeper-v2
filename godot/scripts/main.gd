extends Node3D
## Wires the game, the board, the HUD and the sound together, and maps the keyboard and controller.
## Start a given sector with: godot --path godot -- --level 3
## Test menu: click both thumbsticks at the same time (L3 + R3), or press F1.

const ACTIONS := {
	up = [KEY_UP, KEY_W, KEY_Z, JOY_BUTTON_DPAD_UP],
	down = [KEY_DOWN, KEY_S, JOY_BUTTON_DPAD_DOWN],
	left = [KEY_LEFT, KEY_A, KEY_Q, JOY_BUTTON_DPAD_LEFT],
	right = [KEY_RIGHT, KEY_D, JOY_BUTTON_DPAD_RIGHT],
	confirm = [KEY_ENTER, KEY_KP_ENTER, KEY_SPACE, JOY_BUTTON_A],
	boom = [KEY_R, JOY_BUTTON_Y],
	pause = [KEY_P],
	menu = [JOY_BUTTON_START],
	back = [KEY_ESCAPE, JOY_BUTTON_B],
	fullscreen = [KEY_F, KEY_F11, JOY_BUTTON_BACK],
	mute = [KEY_M, JOY_BUTTON_X],
}
const STICK := { up = [JOY_AXIS_LEFT_Y, -1.0], down = [JOY_AXIS_LEFT_Y, 1.0], left = [JOY_AXIS_LEFT_X, -1.0], right = [JOY_AXIS_LEFT_X, 1.0] }

var game := SweeperGame.new()
var board := Board.new()
var hud := Hud.new()
var sfx := Sfx.new()
var cheats := CheatMenu.new()


func _ready() -> void:
	_map_input()
	add_child(sfx)
	game.sound.connect(sfx.play)
	game.exploded.connect(func(_at): hud.flash = 1.0)
	board.game = game
	add_child(board)
	var layer := CanvasLayer.new()
	add_child(layer)
	hud.game = game
	hud.cheats = cheats
	hud.controller = not Input.get_connected_joypads().is_empty()
	var version := Engine.get_version_info()
	hud.platform = "GODOT %d.%d - %s" % [version.major, version.minor, OS.get_name().to_upper()]
	layer.add_child(hud)
	Input.joy_connection_changed.connect(_on_joy_connection_changed)

	game.start()
	var args := OS.get_cmdline_user_args()
	var at := args.find("--level")
	if at >= 0 and at + 1 < args.size():
		game.new_game(args[at + 1].to_int() - 1)
	if args.has("--cheats"):
		cheats.toggle(game)


func _process(delta: float) -> void:
	for action in ACTIONS:
		if Input.is_action_just_pressed(action):
			_on_action(action)
	# The game stands still while the test menu is open.
	game.update(0.0 if cheats.open else delta)
	hud.muted = sfx.muted
	if game.wants_quit:
		get_tree().quit()


func _on_action(action: String) -> void:
	match action:
		"fullscreen":
			_set_fullscreen(not _is_fullscreen())
		"mute":
			sfx.muted = not sfx.muted
			if sfx.muted:
				sfx.stop_all()
		_:
			if cheats.open:
				if cheats.handle(action, game):
					sfx.play("move")
			else:
				game.handle(action)


func _toggle_cheats() -> void:
	cheats.toggle(game)
	sfx.play("push")


## Shows controller or keyboard hints depending on what was used last.
func _input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_F1:
		_toggle_cheats()
	if event is InputEventJoypadButton and event.pressed and _both_sticks(event):
		_toggle_cheats()
	if event is InputEventKey and event.pressed:
		hud.controller = false
	elif event is InputEventJoypadButton and event.pressed:
		hud.controller = true
	elif event is InputEventJoypadMotion and absf(event.axis_value) > 0.6:
		hud.controller = true


## True when this press of one thumbstick happens while the other one is held down.
func _both_sticks(event: InputEventJoypadButton) -> bool:
	if event.button_index == JOY_BUTTON_LEFT_STICK:
		return Input.is_joy_button_pressed(event.device, JOY_BUTTON_RIGHT_STICK)
	if event.button_index == JOY_BUTTON_RIGHT_STICK:
		return Input.is_joy_button_pressed(event.device, JOY_BUTTON_LEFT_STICK)
	return false


func _notification(what: int) -> void:
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT:
		game.pause_if_playing()


func _on_joy_connection_changed(_device: int, connected: bool) -> void:
	if not connected:
		game.pause_if_playing()


func _is_fullscreen() -> bool:
	return DisplayServer.window_get_mode() in [DisplayServer.WINDOW_MODE_FULLSCREEN, DisplayServer.WINDOW_MODE_EXCLUSIVE_FULLSCREEN]


func _set_fullscreen(on: bool) -> void:
	DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_FULLSCREEN if on else DisplayServer.WINDOW_MODE_WINDOWED)


func _map_input() -> void:
	for action in ACTIONS:
		if InputMap.has_action(action):
			InputMap.erase_action(action)
		# The left stick works like the D-pad: a direction counts once the stick is pushed well over.
		InputMap.add_action(action, 0.6)
		for code in ACTIONS[action]:
			var event: InputEvent
			if code < 32: # joypad buttons are small numbers, key codes are not
				event = InputEventJoypadButton.new()
				event.button_index = code
			else:
				event = InputEventKey.new()
				event.keycode = code # the letter on the key, so ZQSD works on AZERTY too
			event.device = -1
			InputMap.action_add_event(action, event)
		if STICK.has(action):
			var motion := InputEventJoypadMotion.new()
			motion.axis = STICK[action][0]
			motion.axis_value = STICK[action][1]
			motion.device = -1
			InputMap.action_add_event(action, motion)
