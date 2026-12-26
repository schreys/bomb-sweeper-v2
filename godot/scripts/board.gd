class_name Board
extends Node3D
## The tunnel, the maze, the bombs and the player, built in code. Same layout and camera as the C++ version:
## x = column, z = row, the board is 6 x 4 cells.

const STEEL := Color(0.3, 0.31, 0.33)
const RUST := Color(0.85, 0.42, 0.08)
const AMBER := Color(0.95, 0.5, 0.02)
const CREAM := Color(0.85, 0.78, 0.62)
const CONCRETE := Color(0.2, 0.2, 0.21)
const RED := Color(1, 0.12, 0.06)
const GREEN := Color(0.3, 0.95, 0.4)
const LAMP := Color(1, 0.75, 0.35)

const WALL_HEIGHT := 0.5
const WALL_THICKNESS := 0.14
const HALF := WALL_THICKNESS / 2

enum Kind { NONE, OUTER, INNER, PUSHABLE }

var game: SweeperGame
var shake := 0.0
var time := 0.0

var _camera := Camera3D.new()
var _walls := Node3D.new()
var _slides := Node3D.new()
var _tracks := Node3D.new()
var _bombs := Node3D.new()
var _player := Node3D.new()
var _materials := {}
var _glow := StandardMaterial3D.new()
var _track := StandardMaterial3D.new()
var _walls_signature := ""
var _bombs_signature := ""
var _bomb_parts: Array[Dictionary] = []
var _yaw := 0.0


func _ready() -> void:
	_build_environment()
	_build_tunnel()
	for node in [_walls, _slides, _tracks, _bombs, _player]:
		add_child(node)
	_build_player()
	_glow.roughness = 0.5
	_track.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_track.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	add_child(_camera)
	_camera.current = true
	game.exploded.connect(_on_exploded)
	game.defused.connect(_on_defused)


func _process(delta: float) -> void:
	time += delta
	shake = maxf(shake - delta * 1.6, 0.0)
	var pulse := 0.5 + 0.5 * sin(time * 5.0)
	_update_camera()

	# Walls the player can push glow; a track on the floor shows where they will slide.
	var pushable := {}
	var tracks: Array = []
	if game.state == SweeperGame.State.PLAYING:
		for dir in ["U", "D", "L", "R"]:
			var push := game.maze.can_push(dir)
			if not push.is_empty():
				pushable[push[0]] = true
				tracks.append(push)
	var sliding := {}
	for slide in game.slides:
		sliding[slide.to] = true

	var signature := "%d|%s|%s" % [game.walls_version, ",".join(pushable.keys()), ",".join(sliding.keys())]
	if signature != _walls_signature:
		_walls_signature = signature
		_rebuild_walls(pushable, sliding)
		_rebuild_tracks(tracks)
	var glow := RUST.lerp(Color(1, 0.85, 0.2), pulse * 0.6)
	_glow.albedo_color = glow
	_glow.emission_enabled = true
	_glow.emission = glow
	_glow.emission_energy_multiplier = 0.6 + 0.9 * pulse
	_track.albedo_color = Color(1, 0.8, 0.1, 0.35 + 0.25 * pulse)

	_update_slides()
	_update_bombs()
	_update_player(delta)


# --- Scene -------------------------------------------------------------------------------------------------

func _build_environment() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.005, 0.005, 0.008)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.45, 0.5, 0.65)
	env.ambient_light_energy = 0.2 # dark, so the lights stand out
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	env.tonemap_exposure = 1.0
	env.glow_enabled = true
	env.glow_intensity = 1.0
	env.glow_bloom = 0.08
	env.glow_hdr_threshold = 0.9
	env.ssao_enabled = true
	env.ssao_radius = 0.6
	env.ssao_intensity = 1.6
	env.fog_enabled = true
	env.fog_light_color = Color(0.05, 0.045, 0.04)
	env.fog_density = 0.025
	var world := WorldEnvironment.new()
	world.environment = env
	add_child(world)

	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-58, -28, 0)
	sun.light_color = Color(0.7, 0.78, 1.0)
	sun.light_energy = 0.28
	sun.shadow_enabled = true
	sun.shadow_blur = 1.5
	sun.directional_shadow_max_distance = 25
	add_child(sun)


func _build_tunnel() -> void:
	# Tunnel floor, side walls and the rock beyond.
	_box(self, Vector3(3, -0.15, 2), Vector3(18, 0.2, 14), CONCRETE * 0.6)
	_box(self, Vector3(3, 1.2, -3.2), Vector3(18, 2.8, 0.6), CONCRETE * 0.75)
	for i in range(-4, 11, 3):
		_box(self, Vector3(i, 1.2, -2.85), Vector3(0.35, 2.8, 0.2), STEEL * 0.8, false, 0.5) # pillars
		_box(self, Vector3(i, 2.4, -2.7), Vector3(0.5, 0.12, 0.12), LAMP, true) # lamps
		var light := OmniLight3D.new()
		light.position = Vector3(i, 2.2, -2.4)
		light.light_color = LAMP
		light.light_energy = 2.2
		light.omni_range = 4.5
		add_child(light)
	_pipe(Vector3(3, 0.3, -2.5), 0.07, RUST) # pipes along the back wall
	_pipe(Vector3(3, 0.55, -2.5), 0.05, STEEL * 0.9)

	# Floor tiles of the maze.
	for row in Rules.ROWS:
		for col in Rules.COLS:
			var tile := Color(0.24, 0.25, 0.27) if (row + col) % 2 else Color(0.21, 0.22, 0.24)
			_box(self, Vector3(col + 0.5, -0.025, row + 0.5), Vector3(0.96, 0.05, 0.96), tile)


func _pipe(at: Vector3, radius: float, color: Color) -> void:
	var mesh := CylinderMesh.new()
	mesh.top_radius = radius
	mesh.bottom_radius = radius
	mesh.height = 18
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = _mat(color, false, 0.6)
	node.position = at
	node.rotation_degrees = Vector3(0, 0, 90)
	add_child(node)


func _build_player() -> void:
	# Suit, face, helmet with lamp and visor at the front (+z), an air tank on the back.
	_box(_player, Vector3(0, 0.24, 0), Vector3(0.34, 0.38, 0.28), Color(0.12, 0.32, 0.7))
	_box(_player, Vector3(0, 0.46, 0), Vector3(0.26, 0.12, 0.24), Color(0.85, 0.7, 0.55))
	_box(_player, Vector3(0, 0.56, 0), Vector3(0.34, 0.12, 0.32), AMBER, false, 0.4)
	_box(_player, Vector3(0, 0.46, 0.125), Vector3(0.2, 0.06, 0.02), Color(0.05, 0.05, 0.06))
	_box(_player, Vector3(0, 0.58, 0.17), Vector3(0.08, 0.05, 0.03), Color(1, 0.95, 0.7), true)
	_box(_player, Vector3(0, 0.28, -0.18), Vector3(0.22, 0.26, 0.08), STEEL * 1.3, false, 0.4)
	_box(_player, Vector3(0, 0.43, -0.18), Vector3(0.06, 0.05, 0.05), RED)
	# The helmet lamp shines where the player is going.
	var lamp := SpotLight3D.new()
	lamp.position = Vector3(0, 0.58, 0.2)
	lamp.basis = Basis.looking_at(Vector3(0, -0.6, 1))
	lamp.light_color = Color(1, 0.95, 0.75)
	lamp.light_energy = 6.0
	lamp.spot_range = 4.0
	lamp.spot_angle = 28
	lamp.spot_attenuation = 0.8
	lamp.shadow_enabled = true
	_player.add_child(lamp)


func _update_camera() -> void:
	# Oblique camera looking into the tunnel. During play the maze and its bombs fill the space between
	# the HUD bars; on the title screen the camera drifts slowly and looks further into the tunnel.
	var title := game.state == SweeperGame.State.TITLE
	var sx := sin(time * 0.25) * 1.1 if title else 0.0
	var sy := sin(time * 0.17) * 0.4 + 0.4 if title else 0.0
	var size := get_viewport().get_visible_rect().size
	var aspect := size.x / maxf(size.y, 1)
	if title:
		_camera.projection = Camera3D.PROJECTION_PERSPECTIVE
		_camera.look_at_from_position(Vector3(3 + sx, 7.4 + sy, 9.2), Vector3(3 + sx * 0.5, -0.2, -0.15))
		# Wide screens keep the vertical view; narrow ones widen it so the board stays visible.
		_camera.fov = 38.0 if aspect >= 1.5 else minf(38.0 * 1.5 / aspect, 100)
	else:
		_frame_maze(aspect)
	if shake > 0:
		_camera.position += Vector3(sin(time * 61), cos(time * 47), 0) * shake * 0.25


## Fits the walls and the bombs of this sector between the top bar (54 px) and the bottom bar (40 px).
func _frame_maze(aspect: float) -> void:
	_camera.look_at_from_position(Vector3(3, 7.4, 8.4), Vector3(3, -0.2, 2.1))
	var boxes: Array = [[Vector3(-HALF, 0, -HALF), Vector3(Rules.COLS + HALF, WALL_HEIGHT, Rules.ROWS + HALF)]]
	for key in game.maze.bombs:
		var p := SweeperGame.bomb_pos(key)
		boxes.append([p - Vector3(0.42, 0, 0.42), p + Vector3(0.42, 0.95, 0.42)])
	var inverse := _camera.global_transform.affine_inverse()
	var lo := Vector2(INF, INF)
	var hi := -lo
	for box in boxes:
		for i in 8:
			var corner := Vector3(box[1].x if i & 1 else box[0].x, box[1].y if i & 2 else box[0].y, box[1].z if i & 4 else box[0].z)
			var q: Vector3 = inverse * corner
			var t := Vector2(q.x, q.y) / -q.z
			lo = lo.min(t)
			hi = hi.max(t)
	const TOP := 54.0 / 720
	const BOTTOM := 40.0 / 720
	const MARGIN := 0.035
	# Visible height (as a tangent) so the maze fits the band between the bars, and the width of the window.
	var height := maxf((hi.y - lo.y) / (1.0 - TOP - BOTTOM - 2 * MARGIN), (hi.x - lo.x) / (aspect * (1.0 - 2 * MARGIN / aspect)))
	# Shift the view so the maze sits in the middle of that band.
	var center := (lo + hi) / 2
	var offset := Vector2(center.x, center.y + (TOP - BOTTOM) / 2 * height)
	const NEAR := 0.1
	_camera.set_frustum(height * NEAR, offset * NEAR, NEAR, 100)


# --- Walls -------------------------------------------------------------------------------------------------

## Walls of the same kind are merged into one mesh with CSG, so corners and crossings show no seams.
## Walls of different kinds never overlap: where they meet, one stops against or inside the other.
func _rebuild_walls(pushable: Dictionary, sliding: Dictionary) -> void:
	for child in _walls.get_children():
		child.free()
	var groups := {}
	for k in [Kind.OUTER, Kind.INNER, Kind.PUSHABLE]:
		var group := CSGCombiner3D.new()
		_walls.add_child(group)
		groups[k] = group
	var walls := game.maze.walls
	var kind := func(key: String) -> Kind:
		if not walls.has(key) or sliding.has(key):
			return Kind.NONE
		if Rules.is_boundary(key):
			return Kind.OUTER
		return Kind.PUSHABLE if pushable.has(key) else Kind.INNER
	# Kinds of the walls that cross a grid point (row, col) in the other direction.
	var verticals := func(row: int, col: int) -> Array:
		return [kind.call(_key("v", row - 1, col)), kind.call(_key("v", row, col))].filter(func(k): return k != Kind.NONE)
	var horizontals := func(row: int, col: int) -> Array:
		return [kind.call(_key("h", row, col - 1)), kind.call(_key("h", row, col))].filter(func(k): return k != Kind.NONE)
	# How far a wall reaches past a grid point where crossing walls meet it (negative: it stops short).
	# - Walls of one kind merge, so one of them simply fills the corner: horizontal walls run through.
	# - Walls of different kinds stop against each other's face, so no two materials overlap.
	# - All walls are equally high, so an inner wall always stops against the inside of the frame;
	#   the frame runs on into its corners, also at a bomb opening.
	var reach := func(k: Kind, crossing: Array, free: bool, horizontal: bool) -> float:
		if crossing.is_empty():
			return 0.0
		if k == Kind.OUTER:
			return HALF if free else 0.0
		if Kind.OUTER in crossing:
			return -HALF
		if horizontal:
			return HALF if free else 0.0
		return 0.0 if crossing.all(func(c): return c == k) else -HALF
	var h_reach := func(k: Kind, row: int, col: int, free: bool) -> float:
		return reach.call(k, verticals.call(row, col), free, true)
	var v_reach := func(k: Kind, row: int, col: int, free: bool) -> float:
		return reach.call(k, horizontals.call(row, col), free, false)

	# Walls in line with each other become one block. Horizontal lines: rows 0..4, along the columns.
	for row in Rules.ROWS + 1:
		var col := 0
		while col < Rules.COLS:
			var k: Kind = kind.call(_key("h", row, col))
			var end := col + 1
			while end < Rules.COLS and kind.call(_key("h", row, end)) == k:
				end += 1
			if k != Kind.NONE:
				var a: float = h_reach.call(k, row, col, kind.call(_key("h", row, col - 1)) == Kind.NONE)
				var b: float = h_reach.call(k, row, end, end >= Rules.COLS or kind.call(_key("h", row, end)) == Kind.NONE)
				_wall(groups[k], col - a, row - HALF, end + b, row + HALF, k)
			col = end
	# Vertical lines: columns 0..6, along the rows.
	for col in Rules.COLS + 1:
		var row := 0
		while row < Rules.ROWS:
			var k: Kind = kind.call(_key("v", row, col))
			var end := row + 1
			while end < Rules.ROWS and kind.call(_key("v", end, col)) == k:
				end += 1
			if k != Kind.NONE:
				var a: float = v_reach.call(k, row, col, kind.call(_key("v", row - 1, col)) == Kind.NONE)
				var b: float = v_reach.call(k, end, col, end >= Rules.ROWS or kind.call(_key("v", end, col)) == Kind.NONE)
				_wall(groups[k], col - HALF, row - a, col + HALF, end + b, k)
			row = end


static func _key(kind: String, row: int, col: int) -> String:
	return "%s%d%d" % [kind, row, col]


## A wall from (x0, z0) to (x1, z1) along one grid line. Inside a CSG combiner it becomes a CSG box.
func _wall(parent: Node3D, x0: float, z0: float, x1: float, z1: float, k: Kind) -> void:
	var height := WALL_HEIGHT
	var size := Vector3(maxf(x1 - x0, WALL_THICKNESS), height, maxf(z1 - z0, WALL_THICKNESS))
	var center := Vector3((x0 + x1) / 2, height / 2, (z0 + z1) / 2)
	var material: Material = _mat(STEEL, false, 0.5) if k == Kind.OUTER else (_glow if k == Kind.PUSHABLE else _mat(RUST, false, 0.7))
	if parent is CSGCombiner3D:
		var box := CSGBox3D.new()
		box.size = size
		box.position = center
		box.material = material
		parent.add_child(box)
	else:
		_box_with(parent, center, size, material)

func _rebuild_tracks(tracks: Array) -> void:
	for child in _tracks.get_children():
		child.free()
	for push in tracks:
		var p := SweeperGame.wall_pos(push[0])
		var to := SweeperGame.wall_pos(push[1])
		var horizontal: bool = push[0][0] == "h"
		var size := Vector3(0.9, 0.01, absf(to.z - p.z) + 0.06) if horizontal else Vector3(absf(to.x - p.x) + 0.06, 0.01, 0.9)
		_box_with(_tracks, Vector3((p.x + to.x) / 2, 0.005, (p.z + to.z) / 2), size, _track)


## Walls that are still sliding are drawn on their own, between their old and new place.
func _update_slides() -> void:
	for child in _slides.get_children():
		child.free()
	for slide in game.slides:
		var from := SweeperGame.wall_pos(slide.from)
		var to := SweeperGame.wall_pos(slide.to)
		var t: float = 1.0 - (1.0 - slide.t) * (1.0 - slide.t)
		var p := from.lerp(to, t)
		if slide.to[0] == "h":
			_wall(_slides, p.x - 0.5, p.z - HALF, p.x + 0.5, p.z + HALF, Kind.INNER)
		else:
			_wall(_slides, p.x - HALF, p.z - 0.5, p.x + HALF, p.z + 0.5, Kind.INNER)


# --- Bombs and player --------------------------------------------------------------------------------------

# Segments a..g of a seven-segment digit: top, top right, bottom right, bottom, bottom left, top left, middle.
const DIGITS := [0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F]
const DIGIT_W := 0.06
const DIGIT_H := 0.1
const SEGMENT := 0.013


func _update_bombs() -> void:
	var signature := "%d|%s" % [game.level_index, ",".join(game.maze.bombs)]
	if signature != _bombs_signature:
		_bombs_signature = signature
		for child in _bombs.get_children():
			child.free()
		_bomb_parts.clear()
		for key in game.maze.bombs:
			_bomb_parts.append(_build_bomb(key))

	# The red light blinks faster as time runs out; the display counts down the ticks.
	var fraction := game.time_left / maxf(1.0, game.level().time)
	var rate := 2.0 + (1.0 - fraction) * 10.0
	var blink := fmod(time * rate, 1.0) < 0.5
	var playing := game.state == SweeperGame.State.PLAYING
	var shown := game.tally_left if game.state == SweeperGame.State.DEFUSED else game.ticks_left()
	var low := playing and game.time_left < 5 and fmod(time * 4.0, 1.0) < 0.3
	for part in _bomb_parts:
		part.node.visible = not (game.state == SweeperGame.State.EXPLODED and game.state_time > 0.05)
		var defused: bool = part.key == game.defused_at
		var red_on := not defused and (blink or not playing)
		_lamp(part.red, red_on, RED)
		_lamp(part.green, defused, GREEN)
		part.light.light_color = GREEN if defused else RED
		part.light.light_energy = 1.8 if defused or red_on else 0.0
		var on: Material = part.digit_green if defused else part.digit_red
		var digits: Array = part.digits
		for d in digits.size():
			var digit: int = (shown / int(pow(10, digits.size() - 1 - d))) % 10
			var segments: Array = digits[d]
			for s in 7:
				var lit: bool = DIGITS[digit] & (1 << s) and not low
				segments[s].material_override = on if lit else part.digit_off


func _lamp(lamp: MeshInstance3D, on: bool, color: Color) -> void:
	var m: StandardMaterial3D = lamp.material_override
	m.albedo_color = color if on else color * 0.25
	m.emission = color
	m.emission_energy_multiplier = 2.5 if on else 0.0


func _cylinder(parent: Node3D, at: Vector3, radius: float, height: float, material: Material) -> MeshInstance3D:
	var mesh := CylinderMesh.new()
	mesh.top_radius = radius
	mesh.bottom_radius = radius
	mesh.height = height
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = material
	node.position = at
	parent.add_child(node)
	return node


## A canister with hazard bands, and on top a control box tilted towards the camera with a countdown
## display, a red and a green light.
func _build_bomb(key: String) -> Dictionary:
	var node := Node3D.new()
	node.position = SweeperGame.bomb_pos(key)
	node.scale = Vector3.ONE * 1.3
	_bombs.add_child(node)
	_box(node, Vector3(0, 0.04, 0), Vector3(0.62, 0.08, 0.62), STEEL * 0.7, false, 0.5) # plinth
	_cylinder(node, Vector3(0, 0.25, 0), 0.2, 0.34, _mat(Color(0.07, 0.07, 0.08), false, 0.35))
	_cylinder(node, Vector3(0, 0.15, 0), 0.208, 0.045, _mat(AMBER, false, 0.5))
	_cylinder(node, Vector3(0, 0.35, 0), 0.208, 0.045, _mat(AMBER, false, 0.5))
	_cylinder(node, Vector3(0, 0.43, 0), 0.17, 0.03, _mat(STEEL, false, 0.4))
	# Wires from the control box down the side of the canister.
	_box(node, Vector3(0.13, 0.33, 0.155), Vector3(0.018, 0.2, 0.018), Color(0.8, 0.1, 0.05))
	_box(node, Vector3(0.16, 0.31, 0.12), Vector3(0.018, 0.22, 0.018), Color(0.1, 0.3, 0.85))

	var face := Node3D.new()
	face.position = Vector3(0, 0.52, 0.02)
	face.rotation_degrees.x = -40
	node.add_child(face)
	_box(face, Vector3.ZERO, Vector3(0.32, 0.17, 0.09), Color(0.16, 0.16, 0.17), false, 0.4) # housing
	_box(face, Vector3(0, -0.005, 0.044), Vector3(0.26, 0.13, 0.004), Color(0.01, 0.01, 0.01), false, 0.15) # screen
	var digit_red := StandardMaterial3D.new()
	digit_red.albedo_color = RED
	digit_red.emission_enabled = true
	digit_red.emission = RED
	digit_red.emission_energy_multiplier = 2.5
	var digit_green: StandardMaterial3D = digit_red.duplicate()
	digit_green.albedo_color = GREEN
	digit_green.emission = GREEN
	var digit_off := _mat(Color(0.09, 0.02, 0.015), false, 0.3)
	var count := str(ceili(game.level().time / SweeperGame.TICK)).length()
	var digits: Array = []
	for d in count:
		var x := (d - (count - 1) / 2.0) * (DIGIT_W + 0.03)
		digits.append(_build_digit(face, Vector3(x, -0.005, 0.047)))
	var red := _cylinder(face, Vector3(-0.1, 0.1, -0.01), 0.032, 0.035, StandardMaterial3D.new())
	var green := _cylinder(face, Vector3(0.1, 0.1, -0.01), 0.032, 0.035, StandardMaterial3D.new())
	for lamp in [red, green]:
		lamp.material_override.emission_enabled = true
		lamp.material_override.roughness = 0.2
	var light := OmniLight3D.new()
	light.position = Vector3(0, 0.8, 0.1)
	light.omni_range = 1.8
	node.add_child(light)
	return {key = key, node = node, light = light, red = red, green = green, digits = digits,
		digit_red = digit_red, digit_green = digit_green, digit_off = digit_off}


func _build_digit(parent: Node3D, at: Vector3) -> Array:
	var w := DIGIT_W
	var h := DIGIT_H / 2
	var t := SEGMENT
	var horizontal := Vector3(w - t, t, 0.003)
	var vertical := Vector3(t, h - t, 0.003)
	var places := [
		[Vector3(0, h, 0), horizontal], [Vector3(w / 2, h / 2, 0), vertical], [Vector3(w / 2, -h / 2, 0), vertical],
		[Vector3(0, -h, 0), horizontal], [Vector3(-w / 2, -h / 2, 0), vertical], [Vector3(-w / 2, h / 2, 0), vertical],
		[Vector3(0, 0, 0), horizontal]]
	var segments: Array = []
	for place in places:
		segments.append(_box(parent, at + place[0], place[1], Color.BLACK))
	return segments


func _update_player(delta: float) -> void:
	_player.visible = game.state != SweeperGame.State.GAME_OVER
	var p := game.player_pos()
	var bob := sin(game.walk_t * PI) * 0.05 if game.walk_t < 1 else 0.0
	_player.position = p + Vector3(0, bob, 0)
	# Turn towards the direction the player last tried to go; when blown up, tumble away from the bomb.
	var target: float = {D = 0.0, U = PI, L = -PI / 2, R = PI / 2}[game.facing]
	_yaw = lerp_angle(_yaw, target, minf(delta * 16.0, 1.0))
	var tumble := -game.hurt_dir * minf(game.state_time / 0.9, 1.0) * PI * 0.5 if game.hurt_dir != 0.0 else 0.0
	_player.basis = Basis(Vector3.BACK, tumble) * Basis(Vector3.UP, _yaw)


# --- Effects -----------------------------------------------------------------------------------------------

func _on_exploded(at: Array) -> void:
	shake = 1.0
	for p in at:
		_burst(p + Vector3(0, 0.3, 0), [Color(1, 0.85, 0.3), Color(1, 0.4, 0.05), Color(0.5, 0.1, 0.02)], 70, 5.0, 1.3)


func _on_defused(at: Vector3) -> void:
	_burst(at + Vector3(0, 0.5, 0), [GREEN, AMBER, CREAM], 50, 3.5, 1.6)


func _burst(at: Vector3, colors: Array, amount: int, speed: float, life: float) -> void:
	var particles := CPUParticles3D.new()
	var mesh := BoxMesh.new()
	mesh.size = Vector3.ONE * 0.07
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.vertex_color_use_as_albedo = true
	material.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mesh.material = material
	particles.mesh = mesh
	particles.position = at
	particles.amount = amount
	particles.lifetime = life
	particles.one_shot = true
	particles.explosiveness = 1.0
	particles.direction = Vector3.UP
	particles.spread = 75
	particles.initial_velocity_min = speed * 0.4
	particles.initial_velocity_max = speed
	particles.gravity = Vector3(0, -7, 0)
	particles.scale_amount_min = 0.6
	particles.scale_amount_max = 1.6
	particles.angular_velocity_min = -360
	particles.angular_velocity_max = 360
	var gradient := Gradient.new()
	gradient.set_color(0, colors[0])
	gradient.set_color(1, Color(colors[-1], 0))
	gradient.add_point(0.4, colors[1])
	particles.color_ramp = gradient
	add_child(particles)
	particles.emitting = true
	particles.finished.connect(particles.queue_free)


# --- Helpers -----------------------------------------------------------------------------------------------

func _mat(color: Color, emissive := false, roughness := 0.85) -> StandardMaterial3D:
	var id := "%s|%s|%s" % [color, emissive, roughness]
	if not _materials.has(id):
		var m := StandardMaterial3D.new()
		m.albedo_color = color
		m.roughness = roughness
		if emissive:
			m.emission_enabled = true
			m.emission = color
			m.emission_energy_multiplier = 3.0
		_materials[id] = m
	return _materials[id]


func _box(parent: Node3D, at: Vector3, size: Vector3, color: Color, emissive := false, roughness := 0.85) -> MeshInstance3D:
	return _box_with(parent, at, size, _mat(color, emissive, roughness))


func _box_with(parent: Node3D, at: Vector3, size: Vector3, material: Material) -> MeshInstance3D:
	var mesh := BoxMesh.new()
	mesh.size = size
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = material
	node.position = at
	parent.add_child(node)
	return node
