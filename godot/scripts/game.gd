class_name SweeperGame
extends RefCounted
## States, clock, score, lives and the animation state the board reads. Same timing as game/game.js.

signal sound(name: String)
signal defused(at: Vector3)
signal exploded(at: Array)

enum State { TITLE, PLAYING, PAUSED, DEFUSED, EXPLODED, GAME_OVER, FINISHED }

const LEVELS = preload("res://scripts/level_data.gd").LEVELS
const START_LIVES := 3
const TICK := 0.5 # the clock ticks every half second
const MOVE_TIME := 0.12
const PUSH_TIME := 0.16
const BUMP_TIME := 0.15
const TALLY_DELAY := 0.8
const TALLY_RATE := 0.085
const EXPLODED_TIME := 2.6
const BACK_TO_TITLE_TIME := 15.0

var maze := Rules.new()
var state := State.TITLE
var state_time := 0.0
var level_index := 0
var time_left := 0.0
var score := 0
var lives := 0
var tally_left := 0
var wants_quit := false

# Test menu settings.
var god_mode := false # blowing up costs no life
var timer_stopped := false # the clock stands still while playing

# Animation state, read by the board.
var walk_from := Vector3.ZERO
var walk_to := Vector3.ZERO
var walk_t := 1.0
var bump_dir := Vector3.ZERO
var bump_t := 1.0
var slides: Array[Dictionary] = [] # {from, to, t}
var defused_at := ""
var hurt_dir := 0.0
var facing := "D" # last direction the player tried to go
var walls_version := 0 # changes whenever the resting walls change

var _tally_wait := 0.0


func level() -> Dictionary:
	return LEVELS[level_index]


func level_count() -> int:
	return LEVELS.size()


## The title screen shows the first maze behind the logo.
func start() -> void:
	_load_level(0, false)
	_set_state(State.TITLE)


func new_game(index := 0) -> void:
	score = 0
	lives = START_LIVES
	_load_level(index)


func ticks_left() -> int:
	return maxi(0, ceili(time_left / TICK - 1e-6))


## Test menu: go to a sector. During a game the score and lives are kept, otherwise a new game starts there.
func jump_to(index: int) -> void:
	if state in [State.TITLE, State.GAME_OVER, State.FINISHED]:
		new_game(index)
	else:
		_load_level(index)


func pause_if_playing() -> void:
	if state == State.PLAYING:
		_set_state(State.PAUSED)


static func cell_pos(cell: Vector2i) -> Vector3:
	return Vector3(cell.y + 0.5, 0, cell.x + 0.5)


## World position of a bomb in an opening of the outer wall (x = column, z = row): on the tunnel floor just
## outside the frame, close enough that it nearly touches it.
const BOMB_DISTANCE := 0.37 # from the grid line of the opening to the middle of the bomb


static func bomb_pos(key: String) -> Vector3:
	return wall_pos(key) + _outward(key) * BOMB_DISTANCE


## Where the player stands to defuse a bomb: in the opening, just inside the frame, facing the bomb.
static func defuse_pos(key: String) -> Vector3:
	return wall_pos(key) - _outward(key) * 0.1


## Unit vector from the maze out through the opening of a bomb.
static func _outward(key: String) -> Vector3:
	if key[0] == "h":
		return Vector3(0, 0, -1 if key[1] == "0" else 1)
	return Vector3(-1 if key[2] == "0" else 1, 0, 0)


static func wall_pos(key: String) -> Vector3:
	var row := key[1].to_int()
	var col := key[2].to_int()
	if key[0] == "h":
		return Vector3(col + 0.5, 0, row)
	return Vector3(col, 0, row + 0.5)


func player_pos() -> Vector3:
	var t := 1.0 - (1.0 - walk_t) * (1.0 - walk_t) # ease out
	var p := walk_from.lerp(walk_to, t)
	if bump_t < 1.0:
		p += bump_dir * sin(bump_t * PI) * 0.12
	if hurt_dir != 0.0:
		# Blown away from the bomb in an arc.
		var t2 := minf(state_time / 0.9, 1.0)
		p.x += hurt_dir * t2 * 0.8
		p.y += sin(t2 * PI) * 0.9
	return p


## Actions: up, down, left, right, confirm, boom, pause, menu, back.
func handle(action: String) -> void:
	match action:
		"up": _move("U")
		"down": _move("D")
		"left": _move("L")
		"right": _move("R")
		"confirm":
			if state in [State.TITLE, State.GAME_OVER, State.FINISHED]:
				new_game()
		"boom":
			if state == State.PLAYING:
				_blow_up()
		"pause":
			if state == State.PLAYING:
				_set_state(State.PAUSED)
			elif state == State.PAUSED:
				_set_state(State.PLAYING)
		"menu":
			# The controller's Menu button starts a game on a menu screen and pauses during play.
			handle("pause" if state in [State.PLAYING, State.PAUSED] else "confirm")
		"back":
			# Back pauses; pressing it again while paused (or on a menu screen) quits.
			if state == State.PLAYING:
				_set_state(State.PAUSED)
			elif state in [State.PAUSED, State.TITLE, State.GAME_OVER, State.FINISHED]:
				wants_quit = true


func update(delta: float) -> void:
	state_time += delta
	walk_t = minf(walk_t + delta / MOVE_TIME, 1.0)
	bump_t = minf(bump_t + delta / BUMP_TIME, 1.0)
	var finished := false
	for slide in slides:
		slide.t = minf(slide.t + delta / PUSH_TIME, 1.0)
		finished = finished or slide.t >= 1.0
	if finished:
		slides = slides.filter(func(s): return s.t < 1.0)
		walls_version += 1

	match state:
		State.PLAYING:
			if timer_stopped:
				return
			var before := ticks_left()
			time_left -= delta
			if time_left > 0 and ticks_left() < before:
				sound.emit("clock")
			if time_left <= 0:
				time_left = 0
				_blow_up()
		State.DEFUSED:
			# The ticks left are counted into the score one by one.
			_tally_wait -= delta
			while _tally_wait <= 0 and tally_left > 0:
				tally_left -= 1
				score += 1
				sound.emit("score")
				time_left = tally_left * TICK
				_tally_wait += TALLY_RATE if tally_left > 0 else 0.6
			if tally_left == 0 and _tally_wait <= 0:
				if level_index + 1 < LEVELS.size():
					_load_level(level_index + 1)
				else:
					sound.emit("victory")
					_set_state(State.FINISHED)
		State.EXPLODED:
			if state_time > EXPLODED_TIME:
				if lives > 0:
					_load_level(level_index)
				else:
					sound.emit("game_over")
					_set_state(State.GAME_OVER)
		State.GAME_OVER, State.FINISHED:
			# Like an arcade cabinet, return to the title screen after a while.
			if state_time > BACK_TO_TITLE_TIME:
				start()


func _set_state(s: State) -> void:
	state = s
	state_time = 0.0


func _load_level(index: int, with_sound := true) -> void:
	level_index = clampi(index, 0, LEVELS.size() - 1)
	maze.load_level(level())
	time_left = level().time
	defused_at = ""
	slides.clear()
	walk_from = cell_pos(maze.player)
	walk_to = walk_from
	walk_t = 1.0
	bump_t = 1.0
	hurt_dir = 0.0
	facing = "D"
	walls_version += 1
	if with_sound:
		sound.emit("level_start")
	_set_state(State.PLAYING)


func _walk(to: Vector3) -> void:
	walk_from = player_pos()
	walk_from.y = 0
	walk_to = to
	walk_t = 0.0
	bump_t = 1.0


func _move(dir: String) -> void:
	if state != State.PLAYING:
		return
	facing = dir
	var result := maze.move(dir)
	match result.type:
		"moved":
			sound.emit("move")
			_walk(cell_pos(maze.player))
		"pushed":
			sound.emit("push")
			_walk(cell_pos(maze.player))
			slides.append({from = result.from, to = result.to, t = 0.0})
			walls_version += 1
		"bumped":
			var d := Rules.delta(dir)
			bump_dir = Vector3(d.y, 0, d.x)
			bump_t = 0.0
		"defused":
			_defuse(result.from)


func _defuse(key: String) -> void:
	tally_left = ticks_left()
	_tally_wait = TALLY_DELAY
	defused_at = key
	sound.emit("level_end")
	_walk(defuse_pos(key))
	defused.emit(bomb_pos(key))
	_set_state(State.DEFUSED)


func _blow_up() -> void:
	if not god_mode:
		lives -= 1
	sound.emit("boom")
	var player := player_pos()
	var nearest := INF
	var at: Array[Vector3] = []
	for key in maze.bombs:
		var p := bomb_pos(key)
		at.append(p)
		var distance := Vector2(p.x - player.x, p.z - player.z).length()
		if distance < nearest:
			nearest = distance
			hurt_dir = 1.0 if player.x >= p.x else -1.0
	if hurt_dir == 0.0:
		hurt_dir = 1.0
	exploded.emit(at)
	_set_state(State.EXPLODED)
