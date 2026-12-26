extends SceneTree
## Plays the stored solution of every level; each one must end by defusing the bomb.
## Run: godot --headless --path godot --script res://tests/test_rules.gd

const LEVELS = preload("res://scripts/level_data.gd").LEVELS


func _init() -> void:
	var failed := 0
	for level in LEVELS:
		var maze := Rules.new()
		maze.load_level(level)
		var last := "bumped"
		for dir in level.solution:
			last = maze.move(dir).type
		if last != "defused":
			print("level %d: solution does not defuse the bomb" % level.id)
			failed += 1
	print("%d levels, %d failed" % [LEVELS.size(), failed])
	quit(0 if failed == 0 else 1)
