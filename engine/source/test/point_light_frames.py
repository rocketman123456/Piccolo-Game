"""Verify that the twentieth point light illuminates the scene and casts a floor shadow."""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from editor_frames import blank, read_scene


# EditorUI::beforeTick disables directional shadows at these two frames.
FRAMES = {"forward": 37, "deferred": 40}
LIGHT_DEFINITION = Path("asset/objects/environment/point_light/point_light.object.json")
LEVEL = Path("asset/level/1-1.level.json")


def lamp(name, position, flux, shadows=True):
    transform = {"position": position, "rotation": dict(w=1, x=0, y=0, z=0), "scale": dict(x=1, y=1, z=1)}
    return {
        "name": name,
        "definition": LIGHT_DEFINITION.as_posix(),
        "instanced_components": [
            {"$typeName": "TransformComponent", "$context": {"transform": transform}},
            {"$typeName": "PointLightComponent", "$context": {"flux": flux, "cast_shadows": shadows}},
        ],
    }


def prepare_scene(root, engine):
    shutil.copytree(engine / "asset", root / "asset")
    shutil.copytree(engine / "source/editor/resource", root / "resource")
    shutil.copy2(engine / "3rdparty/imgui/misc/fonts/Roboto-Medium.ttf", root / "resource")
    shutil.copy2(engine / "configs/deployment/PiccoloEditor.ini", root)

    config_path = root / "asset/global/rendering.global.json"
    config = json.loads(config_path.read_text())
    config["camera_config"]["pose"].update(position=dict(x=-1.1, y=3.45, z=3.15),
                                            target=dict(x=3, y=3.35, z=0.6))
    config["directional_light"].update(color=dict(r=0.075, g=0.09, b=0.125), cast_shadows=False)
    config_path.write_text(json.dumps(config))

    level = json.loads((root / LEVEL).read_text())
    # All 19 lights are closer to the camera than the key light and request shadows.
    # Their 0.38 m radii reach the ground at the sides, well clear of the player.
    positions = [(x, y, z) for x, z in ((1.47, 0.27), (1.59, 0.29), (1.71, 0.33))
                 for y in (1.37, 1.70, 2.03, 4.50, 4.83, 5.16)]
    positions.append((1.6, 2.36, 0.3))
    for i, (x, y, z) in enumerate(positions, 1):
        level["objects"].append(lamp(f"Footlight {i:02d}", dict(x=x, y=y, z=z), dict(x=1.2, y=1.5, z=1.85)))
    return level


def capture(editor, directory):
    directory.mkdir()
    env = dict(os.environ,
               VK_INSTANCE_LAYERS=os.pathsep.join(("VK_LAYER_LUNARG_screenshot", "VK_LAYER_KHRONOS_validation")),
               VK_LAYER_ENABLES="VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT",
               VK_SCREENSHOT_DIR=str(directory), VK_SCREENSHOT_FRAMES=",".join(map(str, FRAMES.values())))
    result = subprocess.run([editor, "--smoke-test"], cwd=editor.parent, env=env, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, errors="replace", timeout=90)
    if result.returncode:
        raise ValueError(f"{directory.name} editor exited with {result.returncode}\n{result.stdout}")
    if re.search(r"hazard detected\b|\bVUID-|\bSYNC-HAZARD-|validation error", result.stdout, re.IGNORECASE):
        raise ValueError(f"{directory.name} Vulkan validation failed\n{result.stdout}")


def check_frames(dim, unshadowed, shadowed):
    def rgb_sums(scene):
        channels = iter(scene)
        return map(sum, zip(channels, channels, channels))

    for pipeline, frame in FRAMES.items():
        sizes, scenes = zip(*(read_scene(root / f"{frame}.ppm") for root in (dim, unshadowed, shadowed)))
        if len(set(sizes)) != 1 or any(map(blank, scenes)):
            raise ValueError(f"{pipeline} frame {frame} has mismatched sizes or a blank viewport: {sizes}")

        # Use the read_scene crop. The floor left of the player excludes the
        # animated character, whose pose may vary between editor launches.
        width = int(0.68 * sizes[0][0]) - int(0.27 * sizes[0][0])
        total = len(scenes[0]) // 3
        height, remainder = divmod(total, width)
        if remainder or min(width, height) < 10:
            raise ValueError(f"{pipeline} frame {frame} has an unexpected viewport crop")
        left, right = int(0.10 * width), int(0.45 * width)
        top, bottom = int(0.30 * height), int(0.80 * height)
        lit = shadow = 0
        for i, (base, off, on) in enumerate(zip(*map(rgb_sums, scenes))):
            # Require a visible gain from lamp 20. Outside the shadow, both
            # lit frames agree. Inside, enabling shadows restores the baseline.
            if off - base < 3 * 6:
                continue
            if on - base >= 3 * 6 and abs(off - on) <= 3 * 2:
                lit += 1
            if off - on >= 3 * 6 and abs(on - base) <= 3 * 2:
                row, col = divmod(i, width)
                if top <= row < bottom and left <= col < right:
                    shadow += 1
        lit /= total
        shadow /= (right - left) * (bottom - top)
        print(f"{pipeline} frame {frame}: {lit:.2%} lit, {shadow:.2%} floor shadow")
        if lit < 0.10 or shadow < 0.02:
            raise ValueError(f"{pipeline} expected lamp 20 to light at least 10% of the viewport crop "
                             "and shadow at least 2% of the floor sample")


def main(editor, engine):
    with tempfile.TemporaryDirectory(prefix="piccolo-point-lights-") as directory:
        root = Path(directory).resolve()
        # The editor locates its config relative to argv[0].
        executable = Path(shutil.copy2(editor, root))
        level = prepare_scene(root, engine)
        (root / LEVEL).write_text(json.dumps(level))
        capture(executable, root / "dim")
        for case, shadows in (("unshadowed", False), ("shadowed", True)):
            key_light = lamp("Street Lamp", dict(x=3.35, y=2.05, z=2.75), dict(x=250, y=140, z=55), shadows)
            scene = dict(level, objects=[*level["objects"], key_light])
            (root / LEVEL).write_text(json.dumps(scene))
            capture(executable, root / case)
        check_frames(root / "dim", root / "unshadowed", root / "shadowed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("editor", type=Path, help="Path to PiccoloEditor")
    parser.add_argument("engine", type=Path, help="Engine source directory containing asset and configs")
    args = parser.parse_args()
    try:
        main(args.editor, args.engine)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        sys.exit(str(error))
