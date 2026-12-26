"""使用项目锁定的 M5Unified 触控实现，在主机上回放 Tab5 场景。"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
HOST = ROOT / "test/host"
TOUCH = ROOT / ".pio/libdeps/m5stack-tab5/M5Unified/src/utility"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sanitize", action="store_true", help="启用 ASan 和 UBSan")
    args = parser.parse_args()
    if not (TOUCH / "Touch_Class.cpp").is_file():
        parser.error("缺少 M5Unified，请先运行 pio run -e m5stack-tab5")

    flags = ["-std=c++17", "-O1", "-g", "-Wall", "-Wextra", "-Werror"]
    if args.sanitize:
        flags += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]

    # PlatformIO 编译期间可能在根目录生成 .ino.cpp，主机已直接编译原始 .ino。
    sources = sorted(p for p in ROOT.glob("*.cpp") if not p.name.endswith(".ino.cpp"))
    with tempfile.TemporaryDirectory(prefix="sdeq-host-") as tmp:
        exe = Path(tmp) / "tests"
        command = [
            os.environ.get("CXX", "c++"), *flags,
            "-I", HOST / "fakes", "-I", ROOT, "-I", TOUCH,
            "-x", "c++", ROOT / "eq_tab5.ino", *sources,
            TOUCH / "Touch_Class.cpp", *sorted(HOST.glob("*.cpp")), "-o", exe,
        ]
        subprocess.run(command, check=True)
        subprocess.run([exe], check=True)


if __name__ == "__main__":
    main()
