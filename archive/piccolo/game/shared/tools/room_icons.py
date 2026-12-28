"""Orthographic thumbnails from the same shaded faces that are exported to OBJ."""
from math import ceil, floor
from geometry import tiles, signs
from palette import colors, VARIANTS

SWATCH = {tile: bytes.fromhex(colors[VARIANTS.get(key, signs.get(key, key))])
          for key, tile in tiles.items()}
SIZE = 40


def thumbnail(faces):
    def project(p):
        x, y, z = p
        return .8*x+.6*y, .3*x-.4*y-.866*z, .52*x-.693*y+.5*z

    points = {p: project(p) for face, *_ in faces for p in face}
    x, y, _ = zip(*points.values())
    scale = (SIZE-2)/max(max(x)-min(x), max(y)-min(y))
    cx, cy = (max(x)+min(x))/2, (max(y)+min(y))/2
    points = {p: ((u-cx)*scale+SIZE/2, (v-cy)*scale+SIZE/2, z) for p, (u, v, z) in points.items()}
    pixels = [[None]*SIZE for _ in range(SIZE)]
    depth = [[float('-inf')]*SIZE for _ in range(SIZE)]
    for face, normal, _, uv, _ in faces:
        pigment = SWATCH[tuple(int(v*8) for v in uv[0][:2])]
        light = .76+.24*normal[2]-.14*normal[1]-.12*normal[0]
        rgb = bytes(min(255, round(v*light)) for v in pigment)
        a, *rest = [points[p] for p in face]
        for b, c in zip(rest, rest[1:]):
            bx, by, bz = (u-v for u, v in zip(b, a))
            dx, dy, dz = (u-v for u, v in zip(c, a))
            det = bx*dy-by*dx
            if abs(det) < 1e-9:
                continue
            xs, ys, _ = zip(a, b, c)
            for j in range(floor(min(ys)), ceil(max(ys))):
                for i in range(floor(min(xs)), ceil(max(xs))):
                    u, v = i+.5-a[0], j+.5-a[1]
                    s, t = (u*dy-v*dx)/det, (v*bx-u*by)/det
                    if min(s, t, 1-s-t) < -1e-7:
                        continue
                    z = a[2]+s*bz+t*dz
                    if z > depth[j][i]:
                        depth[j][i], pixels[j][i] = z, rgb
    # Horizontal spans: x, y, end (exclusive), RGB. Transparent runs are omitted.
    spans = bytearray()
    for y, row in enumerate(pixels):
        start = 0
        for end in range(1, SIZE+1):
            if end == SIZE or row[start] != row[end]:
                if row[start]:
                    spans.extend((start, y, end))
                    spans.extend(row[start])
                start = end
    assert spans
    return spans.hex()
