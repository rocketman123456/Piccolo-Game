"""Verify that switching levels changes the editor viewport and switching back restores it."""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from editor_frames import MAX_MEAN_ERROR, blank, mean_error, read_scene
from point_light_frames import LEVEL, lamp


# Switch at frame 42, cancel an unsaved switch, then return via the picker at 55.
FRAMES = (41, 45, 58)
SECOND_LEVEL = LEVEL.with_name("2-lamps.level.json")


def prepare_levels(root, engine):
    # Keep the test independent of other levels that may be added to the engine.
    shutil.copytree(engine / "asset", root / "asset", ignore=shutil.ignore_patterns("*.level.json"))
    shutil.copy2(engine / LEVEL, root / LEVEL)
    shutil.copytree(engine / "source/editor/resource", root / "resource")
    shutil.copy2(engine / "3rdparty/imgui/misc/fonts/Roboto-Medium.ttf", root / "resource")
    shutil.copy2(engine / "configs/deployment/PiccoloEditor.ini", root)

    world_path = root / "asset/world/hello.world.json"
    world = json.loads(world_path.read_text())
    world["default_level_url"] = LEVEL.as_posix()
    world["level_urls"] = [LEVEL.as_posix()]
    world_path.write_text(json.dumps(world))

    config_path = root / "asset/global/rendering.global.json"
    config = json.loads(config_path.read_text())
    config["camera_config"]["pose"].update(position=dict(x=-1.1, y=3.45, z=3.15),
                                            target=dict(x=3, y=3.35, z=0.6))
    config["directional_light"]["color"] = dict(r=0.075, g=0.09, b=0.125)
    config_path.write_text(json.dumps(config))

    # The second deployment profile exercises environment descriptor replacement
    # and toggles FXAA without rebuilding the UI render pass.
    (root / "Lamps.ini").write_text("BinaryRootFolder=.\nAssetFolder=asset\n"
                                   "DefaultWorld=asset/world/lamps.world.json\n"
                                   "GlobalRenderingRes=asset/global/lamps.global.json\n")
    (root / "asset/world/lamps.world.json").write_text(json.dumps({"default_level_url": SECOND_LEVEL.as_posix()}))
    config["enable_fxaa"] = not config.get("enable_fxaa", False)
    (root / "asset/global/lamps.global.json").write_text(json.dumps(config))

    level = json.loads((root / LEVEL).read_text())
    objects = [obj for obj in level["objects"] if obj["name"] != "Emitter"]
    if len(objects) != len(level["objects"]) - 1:
        raise ValueError(f"Expected a single particle emitter in {LEVEL}")
    objects.append(lamp("Street Lamp", dict(x=3.35, y=2.05, z=2.75), dict(x=650, y=220, z=45)))
    level["objects"] = objects
    (root / SECOND_LEVEL).write_text(json.dumps(level))


def check_frames(directory):
    sizes, scenes = zip(*(read_scene(directory / f"{frame}.ppm") for frame in FRAMES))
    if len(set(sizes)) != 1 or any(map(blank, scenes)):
        raise ValueError(f"Level frames {FRAMES} have mismatched dimensions or a blank viewport: {sizes}")
    before, lit, restored = scenes
    error = mean_error(before, restored)
    if error > MAX_MEAN_ERROR:
        raise ValueError(f"Original level did not recover after switching back: RGB error {error:.2f}/255")

    # Count stable pixels where the lamp adds more red than blue. This excludes
    # differences from the animated player and a uniform change in exposure.
    warm = 0
    for i in range(0, len(before), 3):
        if abs(before[i] - restored[i]) > 3 or abs(before[i + 2] - restored[i + 2]) > 3:
            continue
        red_gain = lit[i] - max(before[i], restored[i])
        blue_gain = lit[i + 2] - min(before[i + 2], restored[i + 2])
        if red_gain >= 12 and red_gain - blue_gain >= 8:
            warm += 1
    coverage = warm / (len(before) // 3)
    print(f"Level frames {FRAMES}: {coverage:.2%} warm light coverage, restored RGB error {error:.2f}/255")
    if coverage < 0.15:
        raise ValueError(f"Expected at least 15% of the viewport crop to warm up only in {SECOND_LEVEL.name}")


def main(editor, engine):
    with tempfile.TemporaryDirectory(prefix="piccolo-levels-") as directory:
        root = Path(directory).resolve()
        executable = shutil.copy2(editor, root)
        prepare_levels(root, engine)
        env = dict(os.environ,
                   VK_INSTANCE_LAYERS=os.pathsep.join(("VK_LAYER_LUNARG_screenshot", "VK_LAYER_KHRONOS_validation")),
                   VK_LAYER_ENABLES="VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT",
                   VK_SCREENSHOT_DIR=str(root), VK_SCREENSHOT_FRAMES=",".join(map(str, FRAMES)))
        result = subprocess.run([executable, "--smoke-test", "--switch-level", SECOND_LEVEL.as_posix()], cwd=root, env=env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, errors="replace", timeout=90)
        if result.returncode:
            raise ValueError(f"Level switch smoke test exited with {result.returncode}\n{result.stdout}")
        if re.search(r"hazard detected\b|\bVUID-|\bSYNC-HAZARD-|validation error", result.stdout, re.IGNORECASE):
            raise ValueError(f"Vulkan validation failed during level switching\n{result.stdout}")
        check_frames(root)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("editor", type=Path, help="Path to PiccoloEditor")
    parser.add_argument("engine", type=Path, help="Engine source directory containing asset and configs")
    args = parser.parse_args()
    try:
        main(args.editor, args.engine)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        sys.exit(str(error))
