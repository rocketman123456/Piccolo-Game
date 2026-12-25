"""Flat-shaded animals. Z up, facing -Y, on the shared seven-joint rig."""
import json
from math import cos, sin, pi
from pathlib import Path

import geometry
from geometry import box, face, puff, rings

catalog = json.loads((Path(__file__).resolve().parents[1] / 'data/animals.json').read_text(encoding='utf8'))


def sweep(sections, colors):
    """Octagonal cross sections (y, z, half width, half height) along +Y."""
    last = None
    for j, (y, z, w, h) in enumerate(sections):
        row = [(w*cos(i*pi/4), y, z+h*sin(i*pi/4)) for i in range(8)]
        if last is None:
            face(colors[0], *row)
        else:
            for i in range(8):
                face(colors[j-1], last[i-1], row[i-1], row[i], last[i])
        last = row
    face(colors[-1], *reversed(last))


def ears(kind, spec, style, coat):
    w, d, h = spec['head']
    y, z = spec['headPos']
    for side in (-1, 1):
        x = side*w*.32
        base = z+h*.26
        height = spec['earH']
        if style == 'pointed':
            a = (x-.074, y-.064, base)
            b = (x+.074, y-.064, base)
            c = (x+side*.044, y-.015, base+height)
            back = (x, y+.064, base)
            dark = 'ink' if kind == 'fox' else coat
            face(coat, a, b, c)
            face(dark, a, c, back)
            face(dark, b, back, c)
            face(coat, a, back, b)
            face('cream' if kind == 'fox' else 'pink', (x-.043,y-.061,base+.022),
                 (x+.043,y-.061,base+.022), (x+side*.032,y-.031,base+height*.74))
        elif style == 'long':
            puff(x,y,base+.145,.057,.051,.21,coat)
            puff(x,y-.038,base+.15,.034,.018,.167,'pink')
        elif style == 'round':
            puff(side*w*.43,y,base,.08,.052,.087,coat)
            puff(side*w*.43,y-.036,base,.052,.023,.061,'pink')
        else:
            puff(side*w*.48,y,z-.014,.068,.104,.169,'beam' if kind == 'dog' else coat)


def head(kind, spec, coat, bib, pattern, style):
    geometry.joint = 2
    w, d, h = spec['head']
    y, z = spec['headPos']
    front = y-d/2
    fur = spec.get('headColor', coat)
    puff(0,y,z,w/2,d/2,h/2,fur)
    ears(kind, spec, style, fur)
    for s in (-1,1):
        x = s*w*.224
        eye = front+.022
        puff(x,eye,z+.013,.033,.021,.039,'ink')
        box(x-.006,eye-.02,z+.025,.012,.007,.013,'white')
        if kind == 'cat':
            puff(s*.044,front-.006,z-.05,.058,.041,.044,bib)
            for i in (-1,1):
                box(s*.145,front-.026,z-.047+i*.016,.143,.007,.006,'beam')
            box(s*.054,front+.028,z+.081,.019,.021,.051,'wood')
        elif kind == 'fox':
            puff(s*.104,y-.08,z-.055,.099,.099,.054,bib)
    if kind == 'cat':
        face('pink',(-.026,front-.05,z-.023),(0,front-.05,z-.05),(.026,front-.05,z-.023))
        box(0,front+.012,z+.089,.023,.026,.064,'wood')
    elif kind == 'fox':
        sweep([(front-.157,z-.065,.032,.026),(front-.043,z-.061,.098,.063),
               (y,z-.04,.153,.103)], [fur,fur])
        puff(0,front-.069,z-.098,.073,.092,.032,bib)
        puff(0,front-.158,z-.054,.041,.033,.031,'ink')
    elif kind == 'pig':
        puff(0,front-.018,z-.055,.109,.065,.071,'clay')
        for s in (-1,1):
            box(s*.043,front-.079,z-.055,.024,.012,.031,'beam')
    else:
        depth = .094 if kind == 'dog' else .042
        puff(0,front,z-.054,w*.30,depth,.067,bib if pattern != 'solid' else fur)
        puff(0,front-depth,z-.028,.043,.031,.028,'pink' if kind == 'rabbit' else 'ink')
    if spec.get('topknot'):
        puff(0,y,z+h*.42,.171,.125,.082,coat)


def body(kind, spec, coat, bib, pattern):
    geometry.joint = 1
    w, d, h = spec['body']
    z = spec['bodyZ']
    puff(0,0,z,w/2,d/2,h/2,coat)
    puff(0,-.245,z+.045,w*.45,.166,h*.56,coat)
    puff(0,.215,z-.008,w*.46,.165,h*.51,coat)
    if pattern != 'solid':
        puff(0,-.352,z+.016,w*.335,.089,h*.46,bib)
    if pattern == 'patch':
        for s in (-1,1):
            puff(s*w*.417,.013,z+.008,w*.098,d*.19,h*.335,bib)
    if kind == 'cat':
        for y in (-.115,0,.115):
            puff(0,y,z+h*.307,w*.39,.029,h*.174,'wood')
    elif kind == 'sheep':
        for y in (-.18,0,.18):
            puff(0,y,z+.102,w*.52,.186,h*.41,coat)


def legs(kind, spec, coat, bib, pattern):
    width = spec['legW']
    for i in range(4):
        geometry.joint = 4+i
        front = i < 2
        x, y = (.103 if i%2 else -.103), (-.23 if front else .23)
        upper = spec.get('legColor', coat)
        lower = 'ink' if kind == 'fox' else bib if pattern != 'solid' else upper
        radius = width*(1.48 if not front and kind == 'rabbit' else 1)
        puff(x,y,.302,radius,radius*1.21,.171,upper)
        ankle = .16 if kind == 'fox' else .103
        rings(x,y,[(ankle,width*.61,width*.65),(.30,width*.92,width)],upper)
        rings(x,y,[(.024,width*.60,width*.64),(ankle,width*.61,width*.65)],lower)
        length = width*(1.94 if kind == 'rabbit' else 1.15)
        rings(x,y-length*.32,[(0,width*.77,length),(.04,width*.84,length),(.078,width*.54,length*.57)],
              'ink' if spec.get('hooves') else lower)


def tail(kind, style, coat, bib):
    geometry.joint = 3
    if style == 'bushy':
        if kind == 'fox':
            sweep([(.25,.45,.049,.047),(.48,.36,.114,.124),(.69,.32,.147,.161),
                   (.89,.37,.106,.119),(1.07,.47,.019,.024)], [coat,coat,coat,bib])
        else:
            sweep([(.25,.44,.051,.052),(.46,.55,.084,.111),(.58,.68,.072,.095),
                   (.68,.74,.027,.029)], [coat,coat,bib])
    elif style == 'slim':
        sweep([(.24,.45,.041,.044),(.43,.51,.045,.063),(.51,.72,.042,.103),
               (.58,.803,.037,.048),(.68,.806,.025,.029)], [coat,coat,coat,bib])
    elif style == 'curl':
        for i in range(7):
            puff(.053*sin(i),.36+.012*i,.499-.053*cos(i),.029,.029,.03,coat)
    else:
        r = .091 if style == 'puff' else .056
        puff(0,.361,.444,r,r,r,bib if style == 'puff' else coat)


def assemble(look):
    kind = look['species']
    spec = catalog['species'][kind]
    coat, pattern = look['coat'], look['pattern']
    bib = look['marking'] if pattern != 'solid' else coat
    try:
        body(kind, spec, coat, bib, pattern)
        head(kind, spec, coat, bib, pattern, look['ears'])
        legs(kind, spec, coat, bib, pattern)
        tail(kind, look['tail'], coat, bib)
    except (KeyError, TypeError, ValueError, IndexError):
        geometry.faces.clear()
        raise
    finally:
        geometry.joint = 0
