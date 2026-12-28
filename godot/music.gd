extends Node

const TRACKS = [
	preload('res://music/terraces.ogg'), preload('res://music/fireflies.ogg'),
	preload('res://music/record_shop.ogg'), preload('res://music/last_train.ogg'),
]
const LEVEL := 0.20
const FADE_SECONDS := 1.25
var players: Array[AudioStreamPlayer] = []
var current := -1
var muted := false

func _ready():
	for track in TRACKS:
		var player := AudioStreamPlayer.new()
		player.stream = track
		player.volume_linear = 0.0
		add_child(player)
		players.append(player)
	set_process(false)

func select(street: bool, minute: int):
	var night := minute < 360 or minute >= 1080
	var index := int(street) * 2 + int(night)
	if index == current: return
	current = index
	# A headless run has no audio output; don't start a streaming decoder.
	set_process(DisplayServer.get_name() != 'headless')

func toggle():
	muted = not muted
	set_process(DisplayServer.get_name() != 'headless')

# Reverse an unfinished fade in place, including during rapid time previews.
func _process(delta: float):
	var fading := false
	for i in players.size():
		var player := players[i]
		var active := i == current and not muted
		if not player.playing:
			if not active: continue
			player.play()
		var target := LEVEL if active else 0.0
		var gain := move_toward(player.volume_linear, target, LEVEL * delta / FADE_SECONDS)
		player.volume_linear = gain
		if gain != target: fading = true
		elif not active: player.stop()
	set_process(fading)
