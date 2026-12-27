class_name CheatMenu
extends RefCounted
## Test menu: pick a sector, god mode, stop the clock. Opened by clicking both thumbsticks (or F1).
## The game stands still while it is open.

enum Item { SECTOR, GOD, TIMER, CLOSE }
const ITEM_COUNT := 4

var open := false
var selected := Item.SECTOR
var sector := 0


func toggle(game: SweeperGame) -> void:
	open = not open
	if open:
		selected = Item.SECTOR
		sector = game.level_index


## Handles a menu action; returns true when something changed, so the caller can give feedback.
func handle(action: String, game: SweeperGame) -> bool:
	match action:
		"up":
			selected = wrapi(selected - 1, 0, ITEM_COUNT) as Item
		"down":
			selected = wrapi(selected + 1, 0, ITEM_COUNT) as Item
		"left", "right":
			var step := -1 if action == "left" else 1
			match selected:
				Item.SECTOR: sector = wrapi(sector + step, 0, game.level_count())
				Item.GOD: game.god_mode = not game.god_mode
				Item.TIMER: game.timer_stopped = not game.timer_stopped
				_: return false
		"confirm":
			match selected:
				Item.SECTOR:
					game.jump_to(sector)
					open = false
				Item.GOD: game.god_mode = not game.god_mode
				Item.TIMER: game.timer_stopped = not game.timer_stopped
				Item.CLOSE: open = false
		"back", "menu", "pause":
			open = false
		_:
			return false
	return true
