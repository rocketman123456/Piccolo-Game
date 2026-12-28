"""Faceted character heads. All coordinates here are local to the common head bone."""
from math import cos, sin
from geometry import box, face, rings, puff

from person_catalog import catalog

anchors = catalog['anchors']
BRIDGE, SLOPE = anchors['bridge'], anchors['slope']
CHEEK, JAW = anchors['cheek'], anchors['jaw']


def surface(x, z, lift=0):
    return x, BRIDGE + abs(x)*SLOPE + .14*max(0, CHEEK-z) - lift, z


def head(look):
    chin, jaw, temple, forehead, base = catalog['profiles'][look['face']]
    width = look['faceWidth'] / 100
    jaw *= width * {'male':1.045, 'neutral':1, 'female':.95}[look['gender']]
    chin *= width
    temple *= width
    skin = look['skinTone']
    last = None
    for z, radius, front, depth in [
        (base, chin, -.115, .52),
        ((base+JAW)/2, .4*jaw + .6*chin, -.141, .68),
        (JAW, .74*jaw + .26*chin, surface(0, JAW)[1], .83),
        (CHEEK, temple, BRIDGE, 1),
        (1.606, temple, BRIDGE, 1),
        (1.663, .94*temple, -.146, .96),
        (1.707, forehead*width, -.113, .86),
    ]:
        side = [(.78*radius, front + .78*radius*SLOPE), (.947*radius, -.025-.066*depth),
                (radius, -.025), (.91*radius, -.025+.062*depth), (.61*radius, -.025+.113*depth),
                (.31*radius, -.025+.132*depth)]
        outline = [(0,front), *side, (0,-.025+.14*depth), *((-x,y) for x,y in reversed(side))]
        row = [(x,y,z) for x,y in outline]
        if last:
            for i in range(len(row)):
                face(skin, last[i-1], last[i], row[i], row[i-1])
        else:
            face(skin, *reversed(row))
        last = row
    face(skin, *last)
    return temple


def patch(color, x, z, lift, outline):
    face(color, *(surface(x+dx, z+dz, lift) for dx,dz in outline))


def stroke(color, x, z, lift, side, sections):
    # Each section is (horizontal offset, lower edge, upper edge). Split curved
    # strokes into convex quads so the preview and the published triangle fan agree.
    last = None
    for dx, low, high in sections:
        edge = (surface(x+side*dx, z+low, lift), surface(x+side*dx, z+high, lift))
        if last:
            left, right = (last, edge) if side > 0 else (edge, last)
            face(color, left[0], right[0], right[1], left[1])
        last = edge


def eye_detail(look, x, size, side):
    expression = catalog['expressions'][look['expression']]
    z = anchors['eye']
    w, h = .023*size, .014*size*expression.get('eyeHeight',1)
    patch('ivory', x, z, .0006, [(-w,-.28*h),(-.62*w,-.81*h),(.58*w,-.81*h),(w,-.22*h),
                                  (.91*w,.52*h),(.53*w,.95*h),(-.57*w,.95*h),(-.94*w,.48*h)])
    iris = .56*w
    patch(look['eyeColor'], x, z, .001, [(-iris,-.39*h),(-.6*iris,-.87*h),(.6*iris,-.87*h),
                                        (iris,-.39*h),(iris,.9*h),(-iris,.9*h)])
    patch('ink', x, z, .0014, [(-.27*w,-.43*h),(.27*w,-.43*h),(.27*w,.8*h),(-.27*w,.8*h)])
    stroke('ink', x, z, .0018, side, [(-w,.32*h,.49*h),(-.56*w,.73*h,1.06*h),
                                      (.56*w,.73*h,1.06*h),(1.05*w,.32*h,.55*h)])
    patch('white', x, z, .0022, [(-.39*w,.06*h),(-.02*w,.06*h),(-.02*w,.63*h),(-.39*w,.63*h)])

    arch, thickness = catalog['browShapes'][look['brows']]
    high = anchors['brow'] + .009*size + expression.get('browLift',0)
    length = .020 + .003*size
    stroke(look['hair'], x, high, .0009, side,
           [(-length,-arch,thickness-arch),(.18*length,0,thickness),(length,-arch,.5*thickness-arch)])


def glasses(x, size, temple, side):
    # The rim follows the same angle as the eyes. Extend the arms back to the ears.
    w, h = min(.035*size, abs(x)-.005), .023*size
    def rim(a, b):
        return [surface(x+dx,anchors['eye']+.001+dz,.008) for dx,dz in
                [(-a,-b*.64),(-a*.75,-b),(a*.75,-b),(a,-b*.64),
                 (a,b*.72),(a*.8,b),(-a*.8,b),(-a,b*.72)]]
    outer, inner = rim(w+.0025, h+.0025), rim(w-.0025, h-.0025)
    for i in range(len(outer)):
        face('ink', outer[i-1], outer[i], inner[i], inner[i-1])
    edge, y, _ = surface(x+side*w, 1.558, .008)
    # Wrap the hinge around the cheek, then taper the arm back to the ear.
    last = None
    for x0, y0 in [(edge,y), (side*.87*temple,y+.008), (side*(temple+.003),-.087),
                   (side*(temple+.003),-.018)]:
        row = [(x0+side*dx, y0, 1.558+dz) for dx,dz in
               [(-.002,-.003),(.002,-.003),(.002,.003),(-.002,.003)]]
        if side > 0:
            row.reverse()
        if last:
            for i in range(4):
                face('ink', last[i-1], last[i], row[i], row[i-1])
        last = row
    if side > 0:
        for s in (-1,1):
            stroke('ink', 0, 1.555, .008, s, [(0,-.0025,.0025),(x-w,-.0025,.0025)])


def features(look):
    skin, hair, extras = look['skinTone'], look['hair'], look['extras']
    temple = head(look)
    size = look['eyeSize'] / 100
    spacing = anchors['spacing'] * look['eyeSpacing'] / 100 * look['faceWidth'] / 100
    for s in (-1,1):
        puff(s*temple,-.014,anchors['ear'],.016,.025,.036,skin)
        if 'earrings' in extras:
            puff(s*temple,-.029,1.499,.009,.009,.015,'brass')
        eye_detail(look, spacing*s, size, s)
        cheek = s*min(spacing+.023, .78*temple-.013)
        patch('pink', cheek, 1.518, .0007, [(-.012,0),(-.007,-.003),(.009,-.003),
                                            (.012,0),(.007,.003),(-.009,.003)])
        if 'freckles' in extras:
            for dx,dz in [(-.009,0),(0,.003),(.008,-.002)]:
                patch('beam', cheek+s*dx, 1.525+dz, .001,
                      [(-.002,-.002),(.002,-.002),(.002,.002),(-.002,.002)])
        if 'glasses' in extras:
            glasses(spacing*s, size, temple, s)

    nose = look['noseSize']/100
    tip = surface(0, 1.518, .011*nose)
    for s in (-1,1):
        wing = surface(s*.009*nose, 1.513, .0004)
        edge = [surface(0,1.544), wing, surface(0,1.509)]
        if s > 0:
            edge.reverse()
        face(skin, edge[0], edge[1], tip)
        face(skin, edge[1], edge[2], tip)

    lip = 'beam' if skin not in ('wood','beam') else 'pink'
    width = .023*look['mouthWidth']/100
    corner = catalog['expressions'][look['expression']]['corner']
    for s in (-1,1):
        stroke(lip, 0, anchors['mouth'], .001, s, [(0,-.0026,.0026),(.55*width,-.002+.18*corner,.0026+.18*corner),
                                       (width,corner,corner+.0035)])
        if 'moustache' in extras:
            stroke(hair, 0, 1.499, .002, s, [(0,-.004,.004),(.017,-.006,.006),(.043,-.008,-.001)])
    return temple


def hairstyle(look, temple):
    width = max(1, temple/.14)
    cut, hair, trim = look['cut'], look['hair'], look['accent']
    hat = 'straw' in look['extras'] or 'cap' in look['extras']
    if cut == 'buzz':
        rings(0,-.015,[(1.642,temple+.014,.159),(1.711,temple+.006,.15),
                       (1.744,.082,.087)],hair,12)
        for s in (-1,1):
            box((temple-.005)*s,-.013,1.628,.029,.123,.086,hair)
        return
    nape = {'layered':1.485, 'bob':1.385, 'pony':1.475, 'crop':1.535, 'long':1.182,
            'twins':1.48, 'bun':1.495, 'sidePart':1.502, 'curly':1.435}[cut]
    rings(0,.063,[(nape,.124*width,.085),(1.604,.163*width,.123),(1.728,.127*width,.086)],hair,10)
    rings(0,-.01,[(1.624,.16*width,.165),(1.714,.166*width,.17),
                  (1.779,.107*width,.113),(1.793,.051,.055)],hair,10)
    for i in range(7):
        a = (i-3)*.39
        fringe = 1.614+.009*sin(i*4)
        if cut == 'crop': fringe = 1.655
        if cut == 'bob': fringe = 1.608
        if cut == 'sidePart': fringe = 1.61 + .071*max(0,1-abs(i-2)/3)
        box(.13*width*sin(a),-.136*cos(a)-.016,fringe+.045,.053*width,.049,.09,hair)
    for s in (-1,1):
        side = (temple+.004)*s
        end = max(nape,1.329)
        box(side,-.058,(1.665+end)/2,.037,.079,1.665-end,hair)
        for j in range(3):
            box(s*(.026+.041*j)*width,.15-.017*j,nape+.062+j*.014,.046,.047,.14,hair)
        if cut == 'long':
            rings(side,.067,[(1.19,.028,.034),(1.38,.059,.087),(1.626,.041,.086)],hair)
        elif cut == 'twins':
            puff(side,.069,1.602,.054,.061,.047,trim)
            puff(side*1.31,.076,1.461,.065,.082,.176,hair)
            puff(side*1.45,.097,1.332,.047,.063,.093,hair)
    if cut == 'curly':
        for i in range(12):
            a = i*.523599
            puff(.14*width*sin(a),.139*cos(a),1.657+.013*sin(a*3),.064,.063,.069,hair)
            if cos(a) > -.2:
                puff(.147*width*sin(a),.135*cos(a),1.541,.064,.07,.089,hair)
    elif cut == 'pony':
        puff(0,.18,1.66,.085,.063,.08,trim)
        puff(0,.231,1.54,.107,.1,.184,hair)
    elif cut == 'bun':
        puff(0,.149,1.707,.092,.057,.084,trim)
        puff(0,.206 if hat else .151,1.67 if hat else 1.781,.103,.095,.099,hair)
    elif cut == 'layered' and not hat:
        box(.043,.007,1.793,.051,.064,.047,hair,.36)
        box(.068,.032,1.817,.041,.049,.029,hair,.36)


def portrait(look):
    temple = features(look)
    hairstyle(look, temple)
    width = max(1, temple/.14)
    extras, trim = look['extras'], look['accent']
    if 'straw' in extras:
        rings(0,0,[(1.691,.305,.28),(1.713,.305,.28),(1.72,.2*width,.191),(1.868,.154,.155)],'cream',12)
        rings(0,0,[(1.719,.206*width,.197),(1.765,.19*width,.188)],'pine',12)
        rings(0,0,[(1.69,.308,.283),(1.701,.308,.283)],'cedar',12)
    elif 'cap' in extras:
        rings(0,-.01,[(1.66,.183*width,.193),(1.76,.165*width,.171),
                       (1.816,.098,.106)],look['coat'],12)
        box(0,-.18,1.668,.301,.185,.021,trim,.095)
        box(0,-.198,1.732,.063,.016,.054,trim)
    if 'band' in extras:
        rings(0,-.016,[(1.613,.182*width,.184),(1.665,.182*width,.183)],trim,12)
        box(0,-.198,1.639,.043,.013,.03,'red')
