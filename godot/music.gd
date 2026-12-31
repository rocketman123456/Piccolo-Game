extends Node

# In travel.REGIONS order. Only keep decoders for audible arrangements.
const THEMES = ['mountain','arcade','estate','station']
const LEVEL := 0.20
const FADE_SECONDS := 1.25
var players: Dictionary[String,AudioStreamPlayer] = {}
var current := ''
var muted := false

func _ready():
	set_process(false)

func select(region: int):
	# Each map ships one track. Weather ambience is mixed separately.
	var next: String = THEMES[region]+'_day_clear'
	if next == current: return
	current = next
	set_process(DisplayServer.get_name() != 'headless')

func toggle():
	muted = not muted
	set_process(DisplayServer.get_name() != 'headless')

func _start():
	var track: AudioStreamOggVorbis = load('res://music/'+current+'.ogg')
	track.loop = true
	var player := AudioStreamPlayer.new()
	player.stream = track
	player.volume_linear = 0.0
	add_child(player)
	players[current] = player
	player.play()

func _process(delta: float):
	if not muted and current and not players.has(current): _start()
	var fading := false
	for key in players.keys():
		var player := players[key]
		var active: bool = key == current and not muted
		var target := LEVEL if active else 0.0
		var gain := move_toward(player.volume_linear, target, LEVEL * delta / FADE_SECONDS)
		player.volume_linear = gain
		if gain != target: fading = true
		elif not active:
			player.stop()
			player.queue_free()
			players.erase(key)
	set_process(fading and DisplayServer.get_name() != 'headless')
