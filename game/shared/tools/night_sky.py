"""Build Narusaka's linear RGBE sky and ambient cubemaps with the standard library."""
from pathlib import Path
from math import exp, sin, sqrt
from sky_cube import write_cube
from random import Random

out = Path(__file__).resolve().parents[1] / 'asset/texture/narusaka_night'
rng = Random(1996)


def sky(x,y,z):
    length = sqrt(x*x + y*y + z*z)
    x,y,z = x/length,y/length,z/length
    horizon = exp(-abs(z)*6)
    haze = exp(-abs(z)*16)
    d2 = (x-.987)**2 + (y+.035)**2 + (z-.156)**2
    halo = .12*exp(-d2*64) + .3*exp(-d2*480)
    moon = max(0, min(1, (.00083-d2)*5000))
    cloud = sin(38*z+3*x+sin(y*12)) + .35*sin(91*z+21*y+5*x) + .12*sin(160*z-24*x)
    mist = (.008 if cloud > .95 else .003 if cloud > .6 else 0)*exp(-abs(z-.14)*9)
    star = rng.uniform(.035,.19) if z>.06 and d2>.006 and rng.random()<.0015 else 0
    return (.003+.017*horizon+.045*haze+halo*.52+mist+star+moon*2.1,
            .006+.044*horizon+.029*haze+halo*.78+mist+star+moon*1.85,
            .023+.126*horizon+.021*haze+halo+mist+star+moon*1.32)


def irradiance(x, y, z):
    weight = .74 + .26 * z/sqrt(x*x+y*y+z*z)
    return [c*weight for c in (.009,.017,.04)]


if __name__ == '__main__':
    write_cube(out, sky, irradiance)
