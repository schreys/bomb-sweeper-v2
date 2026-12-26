extends SceneTree
## Drives the game states: solve a sector, tally the score, move on, blow up until game over.
## Run: godot --headless --path godot --script res://tests/test_game.gd

const NAMES := {U = "up", D = "down", L = "left", R = "right"}

var failures := 0
var sounds: Array[String] = []


func check(ok: bool, what: String) -> void:
	if not ok:
		print("FAILED: " + what)
		failures += 1


func run(game: SweeperGame, seconds: float) -> void:
	var t := 0.0
	while t < seconds:
		game.update(1.0 / 60)
		t += 1.0 / 60


func _init() -> void:
	var game := SweeperGame.new()
	game.sound.connect(func(name): sounds.append(name))
	game.start()
	check(game.state == SweeperGame.State.TITLE, "starts on the title screen")
	game.handle("menu")
	check(game.state == SweeperGame.State.PLAYING and game.lives == 3, "menu starts a game")
	check("level_start" in sounds, "level start sound")

	run(game, 2.0)
	check("clock" in sounds, "clock ticks")
	var ticks := game.ticks_left()
	for dir in game.level().solution:
		game.handle(NAMES[dir])
		run(game, 0.2)
	check(game.state == SweeperGame.State.DEFUSED, "solution defuses the bomb")
	run(game, 10.0)
	check(game.level_index == 1 and game.state == SweeperGame.State.PLAYING, "next sector after the tally")
	check(game.score > 0 and game.score <= ticks, "ticks left counted into the score (%d)" % game.score)

	game.handle("pause")
	check(game.state == SweeperGame.State.PAUSED, "pause")
	game.handle("menu")
	check(game.state == SweeperGame.State.PLAYING, "menu resumes")

	for i in 3:
		game.handle("boom")
		check(game.state == SweeperGame.State.EXPLODED, "boom blows up the bomb")
		run(game, 3.0)
	check(game.state == SweeperGame.State.GAME_OVER and "game_over" in sounds, "game over after three lives")
	run(game, 16.0)
	check(game.state == SweeperGame.State.TITLE, "back to the title screen")
	game.handle("back")
	check(game.wants_quit, "back on the title screen quits")

	print("game test: %d failed" % failures)
	quit(0 if failures == 0 else 1)
