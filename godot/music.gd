extends Node

# In travel.REGIONS order. Only keep decoders for audible arrangements.
const THEMES = ['mountain','arcade','estate','station']
const SKIES = {'晴':'clear','多云':'cloud','阴':'grey','雾':'fog','小雨':'drizzle',
	'雨':'rain','大雨':'downpour','雷雨':'storm','雪':'snow','大雪':'blizzard'}
const LEVEL := 0.20
const FADE_SECONDS := 1.25
var players: Dictionary[String,AudioStreamPlayer] = {}
var current := ''
var theme := ''
var muted := false

func _ready():
	set_process(false)

func select(region: int, minute: int, sky: String):
	var period := 'night' if minute < 360 or minute >= 1080 else 'day'
	var next_theme: String = THEMES[region]+'_'+period
	var next: String = next_theme+'_'+SKIES[sky]
	if next == current: return
	theme = next_theme
	current = next
	set_process(DisplayServer.get_name() != 'headless')

func toggle():
	muted = not muted
	set_process(DisplayServer.get_name() != 'headless')

func _start():
	# Weather arrangements share a sample grid; carry the phrase across the fade.
	var offset := 0.0
	for key in players:
		if key.begins_with(theme+'_'):
			offset = players[key].get_playback_position()
			break
	var track: AudioStreamOggVorbis = load('res://music/'+current+'.ogg')
	track.loop = true
	var player := AudioStreamPlayer.new()
	player.stream = track
	player.volume_linear = 0.0
	add_child(player)
	players[current] = player
	player.play(offset)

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
