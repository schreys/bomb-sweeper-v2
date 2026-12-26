class_name Sfx
extends Node
## Square-wave beeps, synthesized once at start-up. Same tones as game/sound.js and the C++ version;
## the game over and victory jingles are our own.

const RATE := 44100
const VOLUME := 0.07
const RAMP := 0.003

# name -> [[start, end, frequency], ...] in seconds and hertz.
const TONES := {
	move = [[0, 0.055, 900]],
	push = [[0, 0.035, 600], [0.035, 0.07, 450]],
	clock = [[0, 0.06, 1700]],
	score = [[0, 0.025, 2100]],
	level_start = [[0, 0.06, 800], [0.12, 0.18, 900], [0.246, 0.306, 1100], [0.371, 0.431, 1300], [0.496, 0.556, 1600], [0.622, 0.682, 1900]],
	level_end = [[0, 0.06, 2000], [0.12, 0.18, 1700], [0.246, 0.306, 1400], [0.371, 0.431, 1200], [0.496, 0.556, 1000], [0.622, 0.682, 800]],
	boom = [[0, 0.12, 600], [0.246, 0.371, 600], [0.496, 0.622, 500], [0.747, 0.867, 600], [0.997, 1.118, 600], [1.248, 1.368, 600]],
	game_over = [[0, 0.1, 1568], [0.13, 0.23, 1397], [0.26, 0.36, 1175], [0.39, 0.49, 1047], [0.6, 0.9, 880], [1, 1.12, 932], [1.2, 1.7, 698]],
	victory = [[0, 0.08, 1047], [0.1, 0.18, 1319], [0.2, 0.28, 1568], [0.3, 0.6, 2093], [0.7, 0.78, 1568], [0.8, 1.3, 2093]],
}

var muted := false
var _streams := {}
var _players: Array[AudioStreamPlayer] = []
var _next := 0


func _ready() -> void:
	for name in TONES:
		_streams[name] = _synth(TONES[name])
	for i in 12:
		var player := AudioStreamPlayer.new()
		add_child(player)
		_players.append(player)


func play(name: String) -> void:
	if muted or not _streams.has(name):
		return
	# Round robin over a small pool, so sounds can overlap.
	var player := _players[_next]
	_next = (_next + 1) % _players.size()
	player.stream = _streams[name]
	player.play()


func stop_all() -> void:
	for player in _players:
		player.stop()


static func _synth(tones: Array) -> AudioStreamWAV:
	var length := 0.0
	for tone in tones:
		length = maxf(length, tone[1])
	var count := int(length * RATE) + 1
	var samples := PackedFloat32Array()
	samples.resize(count)
	for tone in tones:
		var start := int(tone[0] * RATE)
		var end := mini(int(tone[1] * RATE), count)
		var period := RATE / float(tone[2])
		for i in range(start, end):
			var t := (i - start) / float(RATE)
			var left := (end - i) / float(RATE)
			var envelope := minf(1.0, minf(t, left) / RAMP)
			var square := 1.0 if fmod(i - start, period) < period / 2 else -1.0
			samples[i] += square * envelope * VOLUME
	var data := PackedByteArray()
	data.resize(count * 2)
	for i in count:
		data.encode_s16(i * 2, int(clampf(samples[i], -1, 1) * 32767))
	var stream := AudioStreamWAV.new()
	stream.format = AudioStreamWAV.FORMAT_16_BITS
	stream.mix_rate = RATE
	stream.stereo = false
	stream.data = data
	return stream
