"""Bake the daylight environment for Narusaka's coastal street."""
from math import exp, sin, sqrt
from pathlib import Path
from sky_cube import write_cube

asset = Path(__file__).resolve().parents[1] / 'asset'


def sky(x, y, z):
    length = sqrt(x*x + y*y + z*z)
    x, y, z = x/length, y/length, z/length
    if z < 0:
        # Reflections below the horizon pick up the quay, not a second sky.
        haze = exp(12*z)
        return .16+.89*haze, .145+1.14*haze, .12+1.36*haze
    haze = exp(-4.2*z)
    # The moving disk and halo are evaluated from the current light direction at runtime.
    # Broad cloud banks with two stepped values, continuous across cube seams.
    bank = sin(11*x+8*y+20*z) + .52*sin(23*y-12*x-44*z) + .23*sin(61*x+73*z+27*y)
    cloud = (.66 if bank>1.06 else .31 if bank>.76 else 0)*exp(-7*(z-.25)**2)
    return (.105+.945*haze + cloud,
            .39+.895*haze + .91*cloud,
            .95+.53*haze + .73*cloud)


def irradiance(x, y, z):
    # Diffuse fill only. The directional light owns the sun and its shadows.
    up = z/sqrt(x*x + y*y + z*z)
    return .135+.018*up, .158+.069*up, .205+.139*up


if __name__ == '__main__':
    write_cube(asset/'texture/narusaka_day', sky, irradiance, 256)
