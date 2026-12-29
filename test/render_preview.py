"""用本地 M5GFX 离屏渲染 Tab5 界面，输出到 .pio/preview。需要 SDL2 和 pkg-config。"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]
M5 = ROOT / ".pio/libdeps/m5stack-tab5/M5GFX/src"
LIB = M5 / "lgfx"
V1 = LIB / "v1"
OUT = ROOT / ".pio/preview"


def pkg(option):
    return shlex.split(subprocess.check_output(["pkg-config", option, "sdl2"], text=True))


def render(work, animation=False):
    subprocess.run([sys.executable, ROOT / "scripts/subset_font.py",
                    "--output", work / "sdeq_font.h"], check=True)
    flags = ["-I", work, "-I", ROOT, "-isystem", M5, "-DSDEQ_SUBSET_FONT",
             "-ffunction-sections", "-fdata-sections", *pkg("--cflags")]
    if animation:
        flags.append("-O2")
    cxx = os.environ.get("CXX", "c++")
    sources = [
        ROOT / "test/preview/scenes.cpp", ROOT / "chart_data.cpp", ROOT / "chart_viewport.cpp",
        ROOT / "chart_view.cpp", ROOT / "pressure_rewards.cpp", ROOT / "robot_view.cpp",
        V1 / "LGFX_Sprite.cpp", V1 / "LGFXBase.cpp", V1 / "lgfx_fonts.cpp",
        V1 / "panel/Panel_Device.cpp", V1 / "platforms/sdl/common.cpp", V1 / "lv_font/font_fmt_txt.c",
        *sorted((V1 / "misc").glob("*.cpp")), *sorted((LIB / "utility").glob("*.c")),
    ]

    def compile_source(source):
        compiler = [cxx, "-std=c++17"] if source.suffix == ".cpp" else [os.environ.get("CC", "cc"), "-std=c11"]
        obj = work / (source.name + ".o")
        subprocess.run([*compiler, *flags, "-c", source, "-o", obj], check=True)
        return obj

    with ThreadPoolExecutor(max_workers=4) as pool:
        objects = list(pool.map(compile_source, sources))
    exe = work / "preview"
    strip = "-Wl,-dead_strip" if sys.platform == "darwin" else "-Wl,--gc-sections"
    subprocess.run([cxx, *objects, strip, *pkg("--libs"), "-o", exe], check=True)
    OUT.mkdir(parents=True, exist_ok=True)
    command = [exe]
    if animation:
        (OUT / "frames").mkdir(exist_ok=True)
        command.append("--animation")
    subprocess.run(command, cwd=OUT, env={**os.environ, "SDL_VIDEODRIVER": "dummy"}, check=True)
    print(f"预览已保存到 {OUT}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--animation", action="store_true",
                        help="额外导出机器人演示的连续帧到 .pio/preview/frames/，每帧 32 毫秒")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="sdeq-preview-") as tmp:
        render(Path(tmp), args.animation)
