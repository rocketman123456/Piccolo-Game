"""Check viewport stability after resize and optionally verify directional shadows."""

import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


VALIDATION_ERROR = re.compile(r"hazard detected\b|\bVUID-|\bSYNC-HAZARD-|validation error", re.IGNORECASE)
RESIZES = ((20, 21, 23), (27, 28, 30))
# EditorUI::beforeTick renders shadows on, off, then on again in each pipeline.
SHADOWS = {"forward": (36, 37, 38), "deferred": (39, 40, 41)}
# Allow small changes in animated overlays and antialiasing, in 8-bit channel units.
MAX_MEAN_ERROR = 4.0


def read_scene(path):
    if not path.is_file():
        raise ValueError(f"Missing {path.name}. Check that VK_LAYER_LUNARG_screenshot is available.")
    data = path.read_bytes()
    # Consume only the header delimiter. The first binary pixel may include whitespace.
    header = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255(?:\r\n|\s)", data)
    if not header:
        raise ValueError(f"{path.name} is not an 8-bit P6 screenshot")
    w, h = map(int, header.groups())
    rgb = memoryview(data)[header.end():]
    if not w or not h or len(rgb) != w * h * 3:
        raise ValueError(f"{path.name} has {len(rgb)} pixel bytes, expected {w * h * 3} for {w}x{h}")

    # Stay inside the scene, avoiding docks and changing status text at either DPI.
    left, right = int(0.27 * w) * 3, int(0.68 * w) * 3
    rows = range(int(0.26 * h), int(0.70 * h))
    scene = b"".join(rgb[y * w * 3 + left:y * w * 3 + right] for y in rows)
    if not scene:
        raise ValueError(f"{path.name} is too small to contain the viewport")
    return (w, h), scene


def mean_error(a, b):
    return sum(abs(x - y) for x, y in zip(a, b)) / len(a)


def blank(scene):
    return scene == scene[:3] * (len(scene) // 3)


def check_frames(directory):
    errors = []
    sizes = set()
    for first, second, settled in RESIZES:
        expected, reference = read_scene(directory / f"{settled}.ppm")
        sizes.add(expected)
        if blank(reference):
            errors.append(f"Frame {settled} has a blank reference viewport")
        for frame in (first, second):
            size, scene = read_scene(directory / f"{frame}.ppm")
            if size != expected:
                errors.append(f"Frame {frame} has size {size}, expected {expected} from frame {settled}")
                continue
            error = mean_error(scene, reference)
            if error > MAX_MEAN_ERROR:
                errors.append(f"Frame {frame} vs {settled} has viewport mean absolute RGB difference "
                              f"{error:.2f}/255, limit {MAX_MEAN_ERROR:.2f}")
    if len(sizes) == 1:
        errors.append(f"Window resize did not change the captured dimensions {sizes.pop()}")
    if errors:
        raise ValueError("\n".join(errors))


def check_shadows(directory):
    def rgb_sums(scene):
        channels = iter(scene)
        return map(sum, zip(channels, channels, channels))

    for pipeline, frames in SHADOWS.items():
        sizes, scenes = zip(*(read_scene(directory / f"{i}.ppm") for i in frames))
        if len(set(sizes)) != 1:
            raise ValueError(f"{pipeline} shadow frames {frames} differ in size: {sizes}")
        if any(map(blank, scenes)):
            raise ValueError(f"{pipeline} shadow frames {frames} contain a blank viewport")
        before, off, after = scenes
        error = mean_error(before, after)
        if error > 1.0:
            raise ValueError(f"{pipeline} shadows did not recover in frames {frames}: RGB error {error:.2f}/255")

        # Ignore moving pixels. The same area must darken by at least 8/255 on both
        # sides of the toggle, while some of the viewport must remain directly lit.
        pixels = zip(rgb_sums(before), rgb_sums(off), rgb_sums(after))
        darkened = sum(abs(a - c) <= 3 * 2 and b - max(a, c) >= 3 * 8 for a, b, c in pixels)
        coverage = darkened / (len(before) // 3)
        if not 0.05 <= coverage <= 0.95:
            raise ValueError(f"{pipeline} shadow frames {frames}: {coverage:.2%} reversibly darkened, expected 5–95%")


def main(editor, verify_shadows=False):
    groups = RESIZES + tuple(SHADOWS.values()) if verify_shadows else RESIZES
    with tempfile.TemporaryDirectory(prefix="piccolo-frames-") as directory:
        env = dict(os.environ, VK_INSTANCE_LAYERS="VK_LAYER_LUNARG_screenshot",
                   VK_LAYER_VALIDATE_SYNC="1",
                   VK_SCREENSHOT_DIR=directory,
                   VK_SCREENSHOT_FRAMES=",".join(str(i) for group in groups for i in group))
        result = subprocess.run([editor, "--smoke-test"], env=env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, errors="replace")
        if result.returncode:
            raise ValueError(f"Editor smoke test exited with {result.returncode}\n{result.stdout}")
        if VALIDATION_ERROR.search(result.stdout):
            raise ValueError(f"Vulkan validation failed during the editor smoke test\n{result.stdout}")
        check_frames(Path(directory))
        if verify_shadows:
            check_shadows(Path(directory))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("editor", help="Path to PiccoloEditor")
    parser.add_argument("--check-shadows", action="store_true", help="Require visible directional shadows in the scene")
    args = parser.parse_args()
    try:
        main(args.editor, args.check_shadows)
    except (OSError, ValueError) as error:
        sys.exit(str(error))
