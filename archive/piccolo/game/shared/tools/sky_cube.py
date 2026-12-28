"""Write linear RGBE cubemaps in Piccolo's Z-up world coordinates."""
from math import frexp

# The sky shader samples (world X, world Z, world Y) in Vulkan cube order.
faces = {'X+': lambda u,v: (1,-u,-v), 'X-': lambda u,v: (-1,u,-v),
         'Z+': lambda u,v: (u,v,1), 'Z-': lambda u,v: (u,-v,-1),
         'Y+': lambda u,v: (u,1,-v), 'Y-': lambda u,v: (-u,-1,-v)}


def encode(rgb):
    power = frexp(max(rgb))[1]
    return bytes([int(v * 2**(8-power)) for v in rgb]+[power+128])


def write_cube(out, sky, irradiance, resolution=512):
    out.mkdir(parents=True, exist_ok=True)
    for name, direction in faces.items():
        for kind, size, sample in [('specular', resolution, sky), ('irradiance', 16, irradiance)]:
            with (out/f'{kind}_{name}.hdr').open('wb') as f:
                f.write(f'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y {size} +X {size}\n'.encode())
                coords = [(2*i+1)/size-1 for i in range(size)]
                for v in coords:
                    f.write(b''.join(encode(sample(*direction(u,v))) for u in coords))
