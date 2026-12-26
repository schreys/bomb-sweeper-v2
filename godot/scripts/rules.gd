class_name Rules
extends RefCounted
## Maze rules, identical to game/game.js. Edge keys are "h<row><col>" (horizontal) or "v<row><col>" (vertical).

const ROWS := 4
const COLS := 6

var walls := {} # edge key -> true
var bombs := PackedStringArray()
var player := Vector2i.ZERO # x = row, y = column


static func delta(dir: String) -> Vector2i:
	match dir:
		"U": return Vector2i(-1, 0)
		"D": return Vector2i(1, 0)
		"L": return Vector2i(0, -1)
	return Vector2i(0, 1)


static func edge_key(cell: Vector2i, d: Vector2i) -> String:
	if d.x == -1: return "h%d%d" % [cell.x, cell.y]
	if d.x == 1: return "h%d%d" % [cell.x + 1, cell.y]
	if d.y == -1: return "v%d%d" % [cell.x, cell.y]
	return "v%d%d" % [cell.x, cell.y + 1]


static func is_boundary(key: String) -> bool:
	return (key[0] == "h" and (key[1] == "0" or key[1] == "4")) or (key[0] == "v" and (key[2] == "0" or key[2] == "6"))


static func inside(cell: Vector2i) -> bool:
	return cell.x >= 0 and cell.x < ROWS and cell.y >= 0 and cell.y < COLS


func load_level(level: Dictionary) -> void:
	walls.clear()
	for key in level.walls:
		walls[key] = true
	bombs = PackedStringArray(level.bombs)
	player = Vector2i(level.start[0], level.start[1])


## [from, to] when there is a wall in that direction which can slide one cell further, otherwise [].
func can_push(dir: String) -> Array:
	var d := delta(dir)
	var next := player + d
	if not inside(next):
		return []
	# A wall can only be pushed one cell further if nothing blocks it there.
	var key := edge_key(player, d)
	var far := edge_key(next, d)
	if not walls.has(key) or is_boundary(key) or walls.has(far):
		return []
	return [key, far]


## {type, from, to}; type is "moved", "pushed", "bumped" or "defused".
func move(dir: String) -> Dictionary:
	var d := delta(dir)
	var next := player + d
	var key := edge_key(player, d)
	if not inside(next):
		# Bombs lie outside the maze in an opening of the outer wall.
		if not walls.has(key) and key in bombs:
			return {type = "defused", from = key}
		return {type = "bumped"}
	if walls.has(key):
		var push := can_push(dir)
		if push.is_empty():
			return {type = "bumped"}
		walls.erase(push[0])
		walls[push[1]] = true
		player = next
		return {type = "pushed", from = push[0], to = push[1]}
	player = next
	return {type = "moved"}
