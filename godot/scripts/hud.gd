class_name Hud
extends Control
## Title screen, top and bottom bars and banners, drawn with the same 5 x 7 pixel font as the C++ version.
## Coordinates are in a 720 pixel high space; the width follows the window.

const PANEL := Color(0.008, 0.008, 0.01, 0.92)
const AMBER := Color(0.95, 0.5, 0.02)
const CREAM := Color(0.85, 0.78, 0.62)
const RED := Color(1, 0.12, 0.06)
const GREEN := Color(0.3, 0.95, 0.4)

# Each row is 5 bits, the highest bit is the leftmost pixel.
const GLYPHS := {
	"0": [0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E],
	"1": [0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E],
	"2": [0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F],
	"3": [0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E],
	"4": [0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02],
	"5": [0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E],
	"6": [0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E],
	"7": [0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08],
	"8": [0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E],
	"9": [0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C],
	"A": [0x0E, 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11],
	"B": [0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E],
	"C": [0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E],
	"D": [0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C],
	"E": [0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F],
	"F": [0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10],
	"G": [0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F],
	"H": [0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11],
	"I": [0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E],
	"J": [0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C],
	"K": [0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11],
	"L": [0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F],
	"M": [0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11],
	"N": [0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11],
	"O": [0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E],
	"P": [0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10],
	"Q": [0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D],
	"R": [0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11],
	"S": [0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E],
	"T": [0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04],
	"U": [0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E],
	"V": [0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04],
	"W": [0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A],
	"X": [0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11],
	"Y": [0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04],
	"Z": [0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F],
	"!": [0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04],
	"+": [0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00],
	"-": [0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00],
	".": [0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C],
	"/": [0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10],
	":": [0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00],
	"<": [0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02],
	">": [0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08],
	"?": [0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04],
}

enum Align { LEFT, CENTER, RIGHT }

var game: SweeperGame
var cheats: CheatMenu
var controller := false
var muted := false
var platform := ""
var flash := 0.0
var time := 0.0
var _width := 1280.0


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE


func _process(delta: float) -> void:
	time += delta
	position = Vector2.ZERO
	size = get_viewport_rect().size
	flash = maxf(flash - delta * 2.0, 0.0)
	queue_redraw()


func _draw() -> void:
	var scale := size.y / 720.0
	_width = size.x / scale
	draw_set_transform(Vector2.ZERO, 0.0, Vector2(scale, scale))
	if game.state == SweeperGame.State.TITLE:
		_draw_title()
	else:
		_draw_hud()
	if cheats and cheats.open:
		_draw_cheats()


func text_width(value: String, s: float) -> float:
	return 0.0 if value.is_empty() else (value.length() * 6 - 1) * s


func text(x: float, y: float, s: float, value: String, color: Color, align := Align.LEFT, shadow := true) -> void:
	value = value.to_upper()
	if align == Align.CENTER:
		x -= text_width(value, s) / 2
	elif align == Align.RIGHT:
		x -= text_width(value, s)
	if shadow:
		text(x + s * 0.6, y + s * 0.6, s, value, Color(0, 0, 0, color.a * 0.7), Align.LEFT, false)
	for ch in value:
		var rows: Array = GLYPHS.get(ch, [])
		for row in rows.size():
			# One rectangle per horizontal run of lit pixels.
			var col := 0
			while col < 5:
				if not (rows[row] & (0x10 >> col)):
					col += 1
					continue
				var start := col
				while col < 5 and (rows[row] & (0x10 >> col)):
					col += 1
				draw_rect(Rect2(x + start * s, y + row * s, (col - start) * s, s), color)
		x += 6 * s


func _rect(x: float, y: float, w: float, h: float, color: Color) -> void:
	draw_rect(Rect2(x, y, w, h), color)


func _scaled(c: Color, f: float) -> Color:
	return Color(c.r * f, c.g * f, c.b * f, c.a)


func _status() -> void:
	var fps := "%d FPS" % Engine.get_frames_per_second()
	var line := platform + "   " + ("GELUID UIT   " if muted else "") + fps
	text(_width - 24, 694, 2, line, _scaled(CREAM, 0.7), Align.RIGHT, false)


## A strip of hazard tape: alternating amber and black blocks.
func _hazard(y: float, h: float, offset: float) -> void:
	_rect(0, y, _width, h, Color(0.02, 0.02, 0.02, 0.95))
	var x := fposmod(offset, 2 * h) - 2 * h
	while x < _width:
		_rect(x, y, h, h, AMBER)
		x += 2 * h


func _banner(title: String, line: String, title_color: Color) -> void:
	_rect(0, 280, _width, 160, Color(0.005, 0.005, 0.006, 0.85))
	_rect(0, 280, _width, 3, AMBER)
	_rect(0, 437, _width, 3, AMBER)
	text(_width / 2, 332.0 if line.is_empty() else 305.0, 8, title, title_color, Align.CENTER)
	if not line.is_empty():
		text(_width / 2, 385, 3, line, CREAM, Align.CENTER)


func _draw_title() -> void:
	var w := _width
	_rect(0, 0, w, 720, Color(0, 0, 0, 0.3))
	# Logo between two strips of hazard tape that slide in opposite directions.
	_hazard(92, 14, time * 40)
	_rect(0, 106, w, 226, Color(0.008, 0.008, 0.01, 0.82))
	_hazard(332, 14, -time * 40)
	text(w / 2, 124, 13, "TUNNEL", AMBER, Align.CENTER)
	text(w / 2, 228, 13, "RESCUE", CREAM, Align.CENTER)
	var pulse := 0.7 + 0.3 * sin(time * 4.0)
	text(w / 2, 520, 7, "PRESS START", Color(1, 0.85, 0.4, pulse), Align.CENTER)
	text(w / 2, 590, 2.5, "A  OF  MENU" if controller else "ENTER", _scaled(CREAM, 0.85), Align.CENTER)
	text(24, 694, 2, "B STOPPEN   X GELUID" if controller else "ESC STOPPEN   M GELUID", _scaled(CREAM, 0.8))
	_status()


func _draw_hud() -> void:
	var w := _width
	var g := game
	if flash > 0:
		_rect(0, 0, w, 720, Color(1, 0.6, 0.2, flash * 0.6))

	# Top bar: title, sector, time, score, lives.
	_rect(0, 0, w, 54, PANEL)
	_rect(0, 52, w, 2, _scaled(AMBER, 0.7))
	for i in 3:
		_rect(20 + i * 14, 14, 8, 26, AMBER)
	text(72, 17, 3, "TUNNEL RESCUE", CREAM)
	_rect(w / 2 - 120, 8, 240, 38, AMBER)
	text(w / 2, 17, 3, "SECTOR %02d/%02d" % [g.level_index + 1, g.level_count()], PANEL, Align.CENTER, false)

	var low_time := g.time_left < 5 and g.state == SweeperGame.State.PLAYING
	var hide := low_time and fmod(time * 4.0, 1.0) < 0.3
	var shown := g.tally_left if g.state == SweeperGame.State.DEFUSED else g.ticks_left()
	text(w - 470, 21, 2, "TIME", CREAM)
	if not hide:
		text(w - 360, 17, 3, str(shown), RED if low_time else AMBER, Align.RIGHT)
	text(w - 330, 21, 2, "SCORE", CREAM)
	text(w - 160, 17, 3, str(g.score), AMBER, Align.RIGHT)
	for i in 3:
		var helmet := AMBER if i < g.lives else Color(0.12, 0.1, 0.08)
		_rect(w - 130 + i * 38, 18, 26, 14, helmet)
		_rect(w - 134 + i * 38, 30, 34, 5, helmet)

	# Active test menu settings, just below the top bar.
	var active := ("GOD MODE   " if g.god_mode else "") + ("TIMER STIL" if g.timer_stopped else "")
	if not active.is_empty():
		text(24, 66, 2, active.strip_edges(), RED)

	# Bottom bar: controls for the controller or the keyboard, platform status.
	_rect(0, 680, w, 40, PANEL)
	_rect(0, 680, w, 2, _scaled(AMBER, 0.7))
	var controls := "D-PAD BEWEGEN   Y BOEM   MENU PAUZE   X GELUID   B STOP" if controller \
		else "PIJLTJES BEWEGEN   R BOEM   P PAUZE   M GELUID   ESC STOP"
	text(24, 694, 2, controls, CREAM)
	_status()

	match g.state:
		SweeperGame.State.PAUSED:
			_banner("PAUZE", "MENU: VERDER   B: STOPPEN" if controller else "P: VERDER   ESC: STOPPEN", AMBER)
		SweeperGame.State.DEFUSED:
			_rect(w / 2 - 200, 610, 400, 48, AMBER)
			text(w / 2, 624, 3, "BOM ONSCHADELIJK", PANEL, Align.CENTER, false)
		SweeperGame.State.EXPLODED:
			if g.state_time > 0.3:
				_banner("BOEM!", "NOG EEN POGING" if g.lives > 0 else "", RED)
		SweeperGame.State.GAME_OVER:
			_banner("GAME OVER", "SCORE %d - %s" % [g.score, "A OM OPNIEUW TE BEGINNEN" if controller else "ENTER OM OPNIEUW TE BEGINNEN"], RED)
		SweeperGame.State.FINISHED:
			_banner("SECTOR VEILIG", "SCORE %d - %s" % [g.score, "A OM OPNIEUW TE SPELEN" if controller else "ENTER OM OPNIEUW TE SPELEN"], GREEN)
		SweeperGame.State.PLAYING:
			if g.state_time < 1.2:
				text(w / 2, 600, 5, "SECTOR %02d" % (g.level_index + 1), Color(CREAM, 1 - g.state_time / 1.2), Align.CENTER)


## The test menu: a panel with four rows; the selected row is amber.
func _draw_cheats() -> void:
	var w := _width
	var x := w / 2 - 300
	_rect(x, 170, 600, 380, PANEL)
	_rect(x, 170, 600, 4, AMBER)
	_rect(x, 546, 600, 4, AMBER)
	text(w / 2, 196, 5, "TESTMENU", AMBER, Align.CENTER)
	var rows := [
		["SECTOR", "< %02d >" % (cheats.sector + 1)],
		["GOD MODE", "AAN" if game.god_mode else "UIT"],
		["TIMER", "STIL" if game.timer_stopped else "LOOPT"],
		["TERUG", ""],
	]
	for i in rows.size():
		var y := 262.0 + i * 58
		var on: bool = i == cheats.selected
		if on:
			_rect(x + 30, y - 12, 540, 46, AMBER)
		var color := PANEL if on else CREAM
		text(x + 54, y, 3, rows[i][0], color, Align.LEFT, not on)
		text(x + 546, y, 3, rows[i][1], color, Align.RIGHT, not on)
	var hint := "D-PAD KIEZEN   A OK   B TERUG" if controller else "PIJLTJES KIEZEN   ENTER OK   ESC TERUG"
	text(w / 2, 510, 2, hint, _scaled(CREAM, 0.8), Align.CENTER, false)
