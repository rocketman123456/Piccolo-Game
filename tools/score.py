"""Render the four town scores with Python, numpy and soundfile (Vorbis)."""
from pathlib import Path
from functools import lru_cache
import numpy as np
import soundfile as sf

RATE = 24000
OUT = Path(__file__).resolve().parents[1] / 'godot/music'
# Tonic, bpm, beats, chord roots, 16 bars of eighth-note lead. A/B/C = 10/11/12,
# '-' sustains, '.' breathes. The final eight bars reprise A with a new cadence.
SCORES = {
    'mountain': (62, 86, 4, '1564312516432451', [
        '..3-56--','9--8-5..','6-32--1-','2---..56',
        '8-9-A--9','6--5.32-','3-2-5--6','3----...',
        '.5689--A','B-9-6---','8--65-3-','6---.56-',
        '4-6-9-86','5--32-3-','2---.5-2','1-----..']),
    'arcade': (60, 112, 4, '1625432513642515', [
        '3-.55-68','.93-6-5.','42.46--8','7-5.2-3.',
        '.686-A-9','5-3.7-53','24.6-4.2','5---.2.5',
        '8-.9A-85','7.9-B--9','6-3.56.8','A--86-4.',
        '4.6-8.96','7--5.42-','3-5.8--6','5---..2.']),
    'estate': (65, 96, 3, '1436251514362451', [
        '5-3-12','4--6-8','7-5-3-','6---.5',
        '4-2-46','5--2-7','8-53--','2---..',
        '3-58-9','A--86-','9-75-3','6---32',
        '4-62-4','6-8-64','5-2-7-','8---..']),
    'station': (57, 122, 4, '6415253614512645', [
        '6-36.8-9','A--6-4.6','8-53.5-8','9---75.7',
        '9-64.2-4','5--7-9.5','3-57.9-B','A----.98',
        '5.38--53','6.48--64','7.59--75','8--53-21',
        '2-46-8-9','A-9-86.3','4--6-85-','7---.2-5']),
}
# Sky: broken chord steps (one symbol per eighth), register, voice, percussion intensity.
SKIES = {
    'clear': ('0.12.132', 0, 'pluck', .65), 'cloud': ('.21.0.1.', 0, 'flute', .38),
    'grey': ('0..1.2..', -12, 'reed', .27), 'fog': ('2...3...', 0, 'mist', 0),
    'drizzle': ('..3.1..2', 12, 'drop', .24), 'rain': ('.321.210', 12, 'drop', .48),
    'downpour': ('32102101', 0, 'drop', .83), 'storm': ('00.21.00', -12, 'reed', 1),
    'snow': ('3...1.2.', 12, 'bell', 0), 'blizzard': ('321.32.1', 12, 'mist', .12),
}


def pitch(key, degree):
    octave, step = divmod(degree - 1, 7)
    return key + 12 * octave + (0, 2, 4, 5, 7, 9, 11)[step]


@lru_cache(maxsize=1024)
def tone(voice, note, size):
    t = np.arange(size) / RATE
    attack, decay = .008, 1.6
    phase = t * 440 * 2 ** ((note - 69) / 12)
    if voice == 'hat':
        wave = np.diff(np.random.default_rng(96).uniform(-1, 1, size+1)) * .5
        attack, decay = .001, 57
    elif voice == 'kick':
        wave = np.sin(2*np.pi*(59*t + 2.6*(1-np.exp(-36*t))))
        attack, decay = .002, 18
    elif voice in ('bass', 'mist', 'bell', 'drop'):
        wave = 4*np.abs(phase % 1 - .5)-1
        if voice == 'mist': attack, decay = .14, .75
        if voice in ('bell', 'drop'):
            wave = .8*wave + .2*np.sin(phase*4*np.pi)
            decay = 5 if voice == 'bell' else 16
    else:
        # Band-limit pulse waves before quantizing the chip's output.
        duty = {'pluck':.25, 'reed':.375, 'flute':.5}[voice]
        wave = np.zeros(size)
        for h in range(1, 12):
            if h*440*2**((note-69)/12) > 7000: break
            wave += np.sin(np.pi*h*duty)/h**1.45 * np.cos(2*np.pi*h*phase)
        wave /= np.max(np.abs(wave))
        if voice == 'pluck': decay = 6
    env = np.minimum(1, t/attack) * np.exp(-decay*t) * np.minimum(1, t[::-1]/.053)
    return (np.round(wave*15)/15 * env).astype('f')


def arrange(name, night):
    key, bpm, beats, roots, bars = SCORES[name]
    step = round(RATE*30/(bpm*(.79 if night else 1)))
    width = beats*2
    form = [*range(16), *range(6), 14, 15]
    bed = np.zeros(len(form)*width*step, 'f')
    drums = np.zeros_like(bed)

    def play(track, pos, length, voice, degree, gain, shift=0):
        offset = round(pos*step) % len(track)
        sound = tone(voice, pitch(key, degree)+shift, round(length*step))*gain
        n = min(len(sound), len(track)-offset)
        track[offset:offset+n] += sound[:n]
        if n < len(sound): track[:len(sound)-n] += sound[n:]

    for i, bar in enumerate(form):
        start = i*width
        root = int(roots[bar])
        line = bars[bar]
        assert len(line) == width
        for j, char in enumerate(line):
            if char in '.-': continue
            length = 1
            while j+length < width and line[j+length] == '-': length += 1
            degree = int(char, 13)
            voice = 'flute' if night or name == 'mountain' else 'reed'
            if 8 <= i < 16: voice = 'bell' if night else 'flute'
            play(bed, start+j, length*.96, voice, degree, .28)
            play(bed, start+j+1.5, length, 'mist' if night else voice, degree, .052)
            if i >= 16 and length >= 2:
                play(bed, start+j+.5, length, 'bell', degree, .105, 12)
        play(bed, start, 2.9 if night else 1.8, 'bass', root, .25, -24)
        if not night and name == 'estate':
            for j in (2, 4):
                for d in (2, 4): play(bed, start+j, 1.4, 'pluck', root+d, .092, -12)
        elif not night:
            play(bed, start+(3 if name == 'arcade' else 4), 1.8, 'bass', root+4, .19, -24)
            if name == 'station':
                for j in (2, 6): play(bed, start+j, 1, 'bass', root, .16, -12)
        else:
            play(bed, start+2, width-2, 'mist', root+2, .145, -12)
            play(bed, start+width-2, 2.4, 'bell', root+4, .115)
        for j in range(width):
            if j == 0 or (j == 4 and beats == 4): play(drums, start+j, 1, 'kick', 1, .21)
            elif j%2 or j == 2: play(drums, start+j, .4, 'hat', 1, .115 if j == 2 else .065)

    for sky, (pattern, shift, voice, intensity) in SKIES.items():
        mix = bed + drums*intensity*(.22 if night else 1)
        for i, bar in enumerate(form):
            root = int(roots[bar])
            for j, symbol in enumerate(pattern[:width]):
                if symbol == '.': continue
                d = (0, 2, 4, 7)[int(symbol)]
                length = 4 if voice == 'mist' else (2 if voice in ('bell','flute') else .95)
                play(mix, i*width+j, length, voice, root+d, .15 if night else .137, shift)
                if sky == 'downpour' and j%2:
                    play(mix, i*width+j+.5, .5, 'drop', root+d, .08, 12)
            if sky == 'storm' and i%4 == 0:
                for j in (0, .5, 1.5): play(mix, i*width+j, 1, 'kick', 1, .22)
        path = OUT / f'{name}_{"night" if night else "day"}_{sky}.ogg'
        sf.write(path, np.round(np.tanh(mix)*127)/127, RATE, subtype='VORBIS')


if __name__ == '__main__':
    for region in SCORES:
        for dark in (False, True): arrange(region, dark)
