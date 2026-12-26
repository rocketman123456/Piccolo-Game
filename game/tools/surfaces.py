"""Linear tangent normals and packed occlusion/roughness/metalness for Narusaka."""
from math import hypot, sin
from random import Random

from PIL import Image, ImageDraw, ImageFilter


def bake_grade(path):
    # Display-space blue slices. Keep night blacks and lamp whites anchored.
    n = 32
    strip = Image.new('RGB', (n*n, n))
    pixels = strip.load()
    for b in range(n):
        for g in range(n):
            for r in range(n):
                rgb = (r/(n-1), g/(n-1), b/(n-1))
                y = .213*rgb[0] + .715*rgb[1] + .072*rgb[2]
                mid = 4*y*(1-y)
                value = y + mid*(.043 + .115*(y-.5))
                chroma = 1 + .32*mid*(1-max(rgb)+min(rgb))
                # Peach sunlight and a cooler, softer toe.
                tint = (.024*y, .012, .023-.051*y)
                pixels[b*n+r, g] = tuple(round(255*max(0, min(1, value + (c-y)*chroma + mid*t)))
                                         for c,t in zip(rgb,tint))
    strip.save(path)


def painted_tile(key, color):
    tile = Image.new('RGB', (256,256), '#'+color)
    draw = ImageDraw.Draw(tile)
    rng = Random(key)
    base = tile.getpixel((0,0))
    def shade(d):
        # Shift highlights towards yellow, shadows towards blue-green.
        return tuple(max(0, min(255, c+round(d*k))) for c,k in zip(base,(1.25,1,.65)))

    foliage = key in ('leaf','pine','lime','grass','pink')
    grain = key in ('wood','cedar','beam','sea')
    mineral = key in ('road','stone','clay')
    strength = 15 if foliage else 10 if grain or mineral else 4
    for _ in range(110):
        x,y = rng.randrange(64)*4,rng.randrange(64)*4
        w,h = rng.randrange(2,7)*4,rng.randrange(1,4)*4
        if grain: w,h = w*3,4
        if key=='hair': w,h = 4,h*3
        pigment = shade(rng.choice((-strength, -strength//2, strength//2, strength)))
        draw.rectangle((x,y,x+w-1,y+h-1),pigment)
        if foliage:
            draw.rectangle((x+4,y-4,x+w-1,y),pigment)
    if foliage:
        for _ in range(28):
            x,y = rng.randrange(64)*4,rng.randrange(64)*4
            draw.polygon([(x,y),(x-4,y-8),(x+4,y-4),(x+12,y-12),(x+8,y)],shade(rng.choice((-20,25))))
    return tile

# Perceptual roughness, exposed metal, relief strength, surface pattern.
# Paint, including paint over metal, is a dielectric. Only bare fittings conduct.
SURFACES = {
    'road': (.86, 0, .10, 'aggregate'), 'stone': (.76, 0, .075, 'aggregate'),
    'chalk': (.84, 0, .06, 'plaster'), 'cream': (.81, 0, .055, 'plaster'),
    'mint': (.78, 0, .05, 'plaster'), 'wood': (.65, 0, .12, 'grain'),
    'cedar': (.52, 0, .09, 'grain'), 'beam': (.69, 0, .11, 'grain'),
    'tile': (.38, 0, .04, 'glaze'), 'slate': (.51, 0, .06, 'glaze'),
    'clay': (.72, 0, .09, 'aggregate'), 'glass': (.19, 0, .008, 'glaze'),
    'glint': (.23, 0, .012, 'glaze'), 'ink': (.49, 0, .025, 'paint'),
    'red': (.39, 0, .03, 'paint'), 'gold': (.44, 0, .03, 'paint'),
    'blue': (.42, 0, .03, 'paint'), 'leaf': (.62, 0, .085, 'leaf'),
    'lime': (.57, 0, .08, 'leaf'), 'pine': (.68, 0, .09, 'leaf'),
    'grass': (.88, 0, .13, 'leaf'), 'dark': (.83, 0, .055, 'weave'),
    'skin': (.58, 0, .016, 'soft'), 'hair': (.46, 0, .045, 'strand'),
    'bag': (.57, 0, .075, 'leather'), 'sea': (.24, 0, .14, 'ripple'),
    'hill': (.88, 0, .04, 'leaf'), 'far': (.94, 0, .015, 'soft'),
    'cloud': (.97, 0, .0, 'soft'), 'pink': (.67, 0, .04, 'leaf'),
    'sky': (.82, 0, .015, 'soft'), 'white': (.41, 0, .025, 'paint'),
    'brass': (.29, 1, .025, 'brush'), 'steel': (.42, 1, .045, 'brush'),
    'lacquer': (.22, 0, .012, 'glaze'), 'ivory': (.31, 0, .018, 'glaze'),
    'auburn': (.49, 0, .05, 'strand'), 'greyHair': (.53, 0, .05, 'strand'),
}



def relief(kind, size):
    rng = Random('narusaka:' + kind)

    def noise(w, h):
        return Image.frombytes('L', (w, h), rng.randbytes(w*h)).resize((size, size), Image.Resampling.BICUBIC)

    fine = noise(size, size)
    if kind in ('grain', 'brush', 'strand'):
        fibers = noise(size, 8) if kind == 'strand' else noise(9 if kind == 'grain' else 32, size)
        return Image.blend(fibers, fine, .16)
    if kind == 'weave':
        weave = Image.new('L', fine.size)
        weave.putdata([180 if (x//2 + y//2) % 2 else 76 for y in range(size) for x in range(size)])
        return Image.blend(weave, fine, .22)
    if kind == 'ripple':
        waves = Image.new('L', fine.size)
        waves.putdata([round(128 + 66*sin(x*.52 + 2*sin(y*.12)) + 38*sin(.9*x + .21*y))
                       for y in range(size) for x in range(size)])
        return Image.blend(waves, noise(48, 9), .25)
    if kind == 'aggregate':
        return Image.blend(fine, noise(32, 32), .76)
    if kind == 'leather':
        return noise(60, 60)
    return Image.blend(fine.filter(ImageFilter.GaussianBlur(.7)), noise(14, 14), .4)


def surface_maps(profile, size):
    roughness, metal, strength, kind = profile
    height = relief(kind, size)
    pixels = height.load()
    mean = height.filter(ImageFilter.GaussianBlur(2)).load()
    normals, orm = bytearray(), bytearray()
    for y in range(size):
        for x in range(size):
            # UV v increases down the atlas; the mesh bitangent points up.
            dx = (pixels[max(0,x-1),y] - pixels[min(size-1,x+1),y]) * strength/128
            dy = (pixels[x,min(size-1,y+1)] - pixels[x,max(0,y-1)]) * strength/128
            scale = 127.5 / hypot(dx, dy, 1)
            normals.extend((round(127.5 + dx*scale), round(127.5 + dy*scale), round(127.5 + scale)))
            cavity = max(0, mean[x,y] - pixels[x,y]) * strength
            rough = roughness + (128 - pixels[x,y]) * strength / 200
            orm.extend((round(255 - min(50, cavity*1.8)), min(255, round(255*rough)), 255*metal))
    return (Image.frombytes('RGB', height.size, bytes(normals)), Image.frombytes('RGB', height.size, bytes(orm)))


def bake_surfaces(out, tiles, signs):
    size = 128
    normal = Image.new('RGB', (8*size, 8*size), (128, 128, 255))
    orm = Image.new('RGB', normal.size, (255, 255, 0))
    cache = {}
    for key, (col, row) in tiles.items():
        if key in signs:
            profile = (.36, 0, .02, 'paint')
        elif key.endswith('Cloth'):
            profile = SURFACES['dark']
        else:
            profile = SURFACES[key]
        if profile not in cache:
            cache[profile] = surface_maps(profile, size)
        n, packed = cache[profile]
        normal.paste(n, (col*size, row*size))
        orm.paste(packed, (col*size, row*size))
    normal.save(out/'normal.png')
    orm.save(out/'orm.png')
