extends Node

const RATE := 22050
const STEP_VOICES := 8
const VOICES := 12
# Peak levels in dBFS. Leave room for nearby animals and an action at the same time.
const STEPS := {"grass": -16, "dirt": -16, "soil": -16, "stone": -18, "wood": -17}
const ACTIONS := {
	"hammer": -10, "place": -10, "break": -11, "glass": -15,
	"open": -12, "close": -11, "drawer": -12, "cloth": -14, "knock": -11,
	"hoe": -11, "sow": -13, "water": -14, "harvest": -12,
	"chop": -10, "mine": -12, "gather": -12,
	"tick": -20, "select": -15, "cancel": -16, "error": -15, "page": -15,
	"coin": -16, "repair": -12, "transfer": -14, "talk": -16, "piano": -14,
}

static var bank: Dictionary[String, AudioStreamWAV] = {}
var voices: Array[AudioStreamPlayer] = []
var variation := RandomNumberGenerator.new()
var next_action := 0
var play_count := 0
var ambience := AudioStreamPlayer.new()
var rumble := AudioStreamPlayer.new()

func _ready():
	# Render once at scene load, never on the first footfall or click.
	if bank.is_empty():
		for cue in STEPS:
			bank[cue] = Sample.new().render(cue, STEPS[cue])
		for cue in ACTIONS:
			bank[cue] = Sample.new().render(cue, ACTIONS[cue])
	for i in VOICES:
		var voice := AudioStreamPlayer.new()
		add_child(voice)
		voices.append(voice)
	add_child(ambience)
	add_child(rumble)

# Continuous, independent of the action and footstep pools. Reuse the same
# loop when the clock changes or the player travels to a different map.
const WEATHER_DB = {'小雨':-23.0,'雨':-18.0,'大雨':-14.0,'雷雨':-13.0,'雪':-25.0,'大雪':-17.0}

func set_weather(weather: String):
	if weather != '雷雨': rumble.stop()
	if not WEATHER_DB.has(weather):
		ambience.stop()
		ambience.stream = null
		return
	var cue := 'wind' if weather in ['雪','大雪'] else 'rain'
	if not bank.has(cue): bank[cue] = Sample.new().render(cue,0.0)
	ambience.volume_db = WEATHER_DB[weather]
	ambience.pitch_scale = 0.84 if weather in ['小雨','雪'] else 1.0
	if ambience.stream == bank[cue]: return
	ambience.stream = bank[cue]
	if DisplayServer.get_name() != 'headless': ambience.play()

func play_thunder():
	if DisplayServer.get_name() == 'headless': return
	if not bank.has('thunder'): bank['thunder'] = Sample.new().render('thunder',-9.0)
	rumble.stream = bank['thunder']
	rumble.pitch_scale = variation.randf_range(.84,1.04)
	rumble.play()

func play(cue: String, db := 0.0, pitch := 1.0):
	var step := STEPS.has(cue)
	var voice: AudioStreamPlayer
	# Keep footsteps from cutting off interaction sounds, even in a crowd.
	if step:
		for i in STEP_VOICES:
			if not voices[i].playing:
				voice = voices[i]
				break
		if not voice:
			return
	else:
		var count := VOICES - STEP_VOICES
		for i in count:
			var index := (next_action + i) % count
			if not voices[STEP_VOICES + index].playing:
				next_action = index
				break
		voice = voices[STEP_VOICES + next_action]
		next_action = (next_action + 1) % count
	voice.stream = bank[cue]
	voice.volume_db = db
	var spread := 0.075 if step else 0.027
	voice.pitch_scale = pitch if cue == "piano" else pitch * variation.randf_range(1.0 - spread, 1.0 + spread)
	if DisplayServer.get_name() != 'headless': voice.play()
	play_count += 1

# Layer short resonances and filtered transients in a mono mix. Times are milliseconds.
class Sample:
	var mix := PackedFloat32Array()
	var rng := RandomNumberGenerator.new()

	func frames(ms: float) -> int:
		return roundi(ms * RATE / 1000.0)

	func reserve(start: int, length: int):
		if start + length > mix.size():
			mix.resize(start + length)

	func tone(at: float, ms: float, hz: float, gain: float, slide := 0.0, attack := 1.5):
		var start := frames(at)
		var n := frames(ms)
		reserve(start, n)
		var phase := 0.0
		var speed := TAU * hz / RATE
		var bend := TAU * slide / (RATE * n)
		var decay := exp(-6.5 / n)
		var rise := 1.0 / frames(attack)
		for i in n:
			mix[start + i] += sin(phase) * gain * minf(1.0, i * rise)
			phase += speed
			speed += bend
			gain *= decay

	func noise(at: float, ms: float, low: float, high: float, gain: float, attack := 2.0):
		var start := frames(at)
		var n := frames(ms)
		reserve(start, n)
		var fast := 1.0 - exp(-TAU * high / RATE)
		var slow := 1.0 - exp(-TAU * low / RATE)
		var a := 0.0
		var b := 0.0
		var decay := exp(-5.5 / n)
		var rise := 1.0 / frames(attack)
		for i in n:
			var white := rng.randf_range(-1.0, 1.0)
			a += fast * (white - a)
			b += slow * (white - b)
			mix[start + i] += (a - b) * gain * minf(1.0, i * rise)
			gain *= decay

	func grains(at: float, span: float, count: int, hz: float, gain: float):
		for i in count:
			var t := rng.randf()
			noise(at + span * t, rng.randf_range(8, 31), hz * 0.25, hz, gain * (1.0 - 0.7 * t), 0.5)

	func impact(at: float, hz: float, gain: float):
		tone(at, 135, hz, gain, -hz * 0.32)
		tone(at, 62, hz * 2.74, gain * 0.32)
		noise(at, 47, 180, 3200, gain * 1.2, 0.6)

	func ring(at: float, hz: float, gain: float):
		tone(at, 360, hz, gain)
		tone(at, 180, hz * 2.36, gain * 0.32)
		tone(at, 108, hz * 3.71, gain * 0.14)

	func weather_loop(wind: bool):
		var n := RATE * 4
		mix.resize(n)
		var fast := 0.0
		var slow := 0.0
		var cutoff := 0.08 if wind else 0.79
		for i in n:
			var white := rng.randf_range(-1.0,1.0)
			fast += cutoff*(white-fast)
			slow += 0.024*(white-slow)
			mix[i] = fast-slow
		if wind:
			# Smooth gusts at integer multiples of the loop period.
			for i in n:
				var phase := TAU*i/n
				mix[i] *= 0.64+0.24*sin(phase)+0.12*sin(phase*3.0)
		else:
			for i in 260:
				noise(rng.randf_range(0,3950),rng.randf_range(12,48),450,5100,rng.randf_range(0.6,2.2),0.7)
		# Bring the two ends to the same zero crossing without an audible gap.
		for i in 48:
			mix[i] *= i/48.0
			mix[n-1-i] *= i/48.0

	func render(cue: String, db: float) -> AudioStreamWAV:
		rng.seed = cue.hash()
		match cue:
			'rain','wind': weather_loop(cue == 'wind')
			'thunder':
				noise(0,460,80,1800,.58,6)
				noise(18,1800,35,260,3.6,49)
				noise(190,2400,22,145,4.5,140)
				noise(730,2550,28,185,3.1,190)
			"grass":
				noise(0, 172, 650, 4600, 0.92, 16)
				grains(9, 95, 21, 6100, 0.34)
				tone(16, 119, 114, 0.33, -49)
			"dirt":
				impact(0, 132, 0.52)
				noise(12, 125, 120, 1330, 1.6)
				grains(18, 63, 13, 3350, 0.54)
			"soil":
				noise(0, 184, 70, 670, 2.7, 9)
				tone(7, 137, 126, 0.45, -75)
				noise(44, 103, 320, 1900, 0.75, 12)
				tone(59, 50, 290, 0.13, 260)
			"stone":
				impact(0, 211, 0.65)
				noise(0, 31, 1160, 7800, 1.4, 0.4)
				tone(1, 86, 1286, 0.22)
				impact(43, 248, 0.23)
			"wood":
				impact(0, 156, 0.83)
				tone(1, 181, 361, 0.31)
				tone(4, 112, 715, 0.16)
				noise(25, 103, 490, 2300, 0.59)
			"hammer":
				impact(0, 189, 1.0)
				ring(1, 1160, 0.29)
				impact(81, 256, 0.32)
			"place":
				noise(0, 135, 90, 1700, 1.3, 26)
				impact(42, 105, 1.0)
				impact(92, 303, 0.44)
				grains(50, 99, 19, 3300, 0.53)
			"break":
				noise(0, 85, 410, 6700, 1.8, 0.5)
				impact(8, 129, 0.88)
				impact(58, 236, 0.65)
				grains(22, 246, 65, 4860, 1.0)
				noise(70, 332, 90, 895, 1.9, 26)
			"glass":
				ring(0, 1690, 0.62)
				ring(38, 2040, 0.31)
				noise(0, 38, 1200, 8100, 0.75)
			"open", "close":
				var opening := cue == "open"
				impact(0 if opening else 139, 128, 0.93)
				impact(38 if opening else 174, 409, 0.45)
				for i in 9:
					var hz := 425 + (i if opening else 8 - i) * 24
					tone((57 if opening else 0) + i * 13, 67, hz, 0.17, 53, 5)
				noise(34, 204, 140, 1500, 0.7, 39)
			"drawer":
				impact(0, 215, 0.51)
				noise(10, 381, 165, 1250, 2.4, 59)
				grains(23, 143, 34, 1750, 0.65)
				impact(199, 151, 0.8)
			"cloth":
				noise(0, 276, 240, 2300, 1.3, 45)
				noise(91, 201, 610, 3600, 0.65, 36)
			"knock":
				impact(0, 248, 0.86)
				impact(128, 226, 1.0)
			"hoe":
				noise(0, 128, 270, 2800, 1.1, 26)
				impact(49, 145, 0.94)
				noise(58, 218, 120, 1120, 2.1)
				grains(65, 142, 26, 3550, 0.58)
			"sow":
				noise(0, 179, 640, 3600, 0.47, 28)
				for i in 12:
					impact(rng.randf_range(31, 185), rng.randf_range(515, 1060), rng.randf_range(0.07, 0.2))
			"water":
				noise(0, 599, 340, 4700, 0.92, 71)
				grains(15, 301, 54, 6400, 0.31)
				for i in 17:
					var hz := rng.randf_range(390, 1480)
					tone(rng.randf_range(11, 323), 84, hz, rng.randf_range(0.09, 0.26), hz * 1.8)
			"harvest":
				noise(0, 218, 660, 3900, 1.1, 34)
				grains(20, 93, 23, 5700, 0.51)
				tone(88, 143, 317, 0.6, 715)
				noise(87, 41, 440, 5500, 1.05)
			"chop":
				noise(0, 131, 170, 1780, 1.4, 29)
				impact(51, 169, 1.0)
				tone(52, 161, 438, 0.43)
				noise(54, 59, 870, 6700, 1.6, 0.4)
				grains(72, 112, 14, 4800, 0.61)
			"mine":
				impact(0, 182, 0.85)
				ring(2, 1378, 0.52)
				ring(3, 2184, 0.2)
				grains(27, 163, 21, 3800, 0.7)
			"gather":
				noise(0, 153, 330, 3050, 0.92, 22)
				impact(41, 360, 0.45)
				tone(65, 126, 516, 0.4, 380)
			"tick":
				noise(0, 32, 950, 5600, 0.82, 0.5)
				tone(0, 55, 1100, 0.57, -230)
			"select":
				impact(0, 575, 0.42)
				tone(13, 141, 843, 0.44, 205)
			"cancel":
				noise(0, 83, 370, 2500, 0.59)
				tone(0, 158, 534, 0.54, -425, 4)
			"error":
				for at in [0, 79]:
					tone(at, 127, 205, 0.63, -62, 4)
					tone(at, 102, 395, 0.31, -110, 4)
			"page":
				noise(0, 186, 1140, 6300, 0.94, 33)
				noise(65, 121, 430, 4200, 0.8, 14)
				noise(101, 81, 130, 950, 1.55)
			"coin":
				ring(0, 1465, 0.54)
				ring(62, 1910, 0.75)
				noise(61, 38, 840, 7000, 0.57)
			"repair":
				impact(0, 228, 0.84)
				impact(116, 264, 0.89)
				ring(119, 1230, 0.45)
			"transfer":
				impact(0, 397, 0.51)
				noise(5, 132, 440, 2100, 1.0, 23)
				impact(79, 602, 0.43)
			"talk":
				tone(0, 202, 247, 0.53, 177, 12)
				tone(0, 169, 494, 0.37, 295, 10)
				tone(0, 113, 741, 0.19, 297, 7)
			"piano":
				# One struck A4; the upper partials are stretched and decay faster.
				noise(0, 54, 120, 2400, 0.34)
				tone(0, 1620, 440, 0.62, 0.0, 5)
				tone(0, 1290, 880.4, 0.32, 0.0, 4)
				tone(0, 857, 1321.5, 0.18)
				tone(0, 538, 1764, 0.09)
				tone(0, 278, 2649, 0.05)
		var peak := 0.0
		for i in mix.size():
			peak = maxf(peak, absf(mix[i]))
		var scale := 32767.0 * db_to_linear(db) / peak
		var pcm := PackedByteArray()
		pcm.resize(mix.size() * 2)
		for i in mix.size():
			pcm.encode_s16(i * 2, roundi(mix[i] * scale))
		var stream := AudioStreamWAV.new()
		stream.format = AudioStreamWAV.FORMAT_16_BITS
		stream.mix_rate = RATE
		stream.data = pcm
		if cue in ['rain','wind']:
			stream.loop_mode = AudioStreamWAV.LOOP_FORWARD
			stream.loop_end = mix.size()
		return stream
