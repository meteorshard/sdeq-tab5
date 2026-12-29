"""从 M5GFX 的 efontCN_24_b 提取屏幕文案。也可直接运行并指定 --output。"""

import codecs
import re
import struct
from pathlib import Path


FONT = Path("M5GFX/src/lgfx/Fonts/efont/lgfx_efont_cn.c")


def read_font(path):
    # M5GFX 0.2.20 用相邻的 C 字符串保存字库。逐段解码以免串联八进制转义。
    source = path.read_bytes()
    match = re.search(rb"lgfx_efont_cn_24_b\[(\d+)\]\s*=", source)
    if not match:
        raise ValueError(f"{path} 中找不到 efontCN_24_b")
    block = source[match.end():source.index(b"#endif", match.end())]
    parts = re.findall(rb'"([^"]*)"', block)
    data = b"".join(codecs.escape_decode(part)[0] for part in parts) + b"\0"
    if len(data) != int(match[1]):
        raise ValueError("efontCN_24_b 数据长度与声明不符")
    return data


def subset(font, chars):
    # U8g2 头长 23 字节。原样保留单字节区及 A、a、Unicode 三个相对偏移。
    table = 23 + int.from_bytes(font[21:23], "big")
    result = bytearray(font[:table])
    present = set()
    pos = 23
    while font[pos + 1]:
        present.add(chr(font[pos]))
        pos += font[pos + 1]

    # Unicode 表首项的相对跳距等于索引表的总长度，随后是升序字形。
    pos = table + int.from_bytes(font[table:table + 2], "big")
    glyphs = []
    while pos < len(font) - 2:
        code, size = struct.unpack_from(">HB", font, pos)
        if size <= 3 or pos + size > len(font) - 2:
            raise ValueError(f"efontCN_24_b 字形损坏，偏移 {pos}")
        if chr(code) in chars:
            present.add(chr(code))
            glyphs.append(font[pos:pos + size])
        pos += size
    if chars - present:
        missing = " ".join(f"{c}(U+{ord(c):04X})" for c in sorted(chars - present))
        raise ValueError(f"efontCN_24_b 缺少字形 {missing}")

    # 每 16 字一个索引，记录距上组起点的字节数和该组最大编码。
    # 最后一组用 0xFFFF 兜底，空字库也须提供索引和终止符。
    groups = [glyphs[i:i + 16] for i in range(0, len(glyphs), 16)] or [[]]
    offset = 4 * len(groups)
    for i, group in enumerate(groups):
        high = group[-1][:2] if i + 1 < len(groups) else b"\xff\xff"
        result += offset.to_bytes(2, "big") + high
        offset = sum(map(len, group))
    result[0] = len(present) & 255
    return bytes(result) + b"".join(glyphs) + b"\0\0"


def generate(source, font, output):
    # 只提取 UTF-8 字符串中的可打印字符，不收录中文注释。
    literals = re.findall(r'//[^\n]*|/\*.*?\*/|"((?:[^"\\]|\\.)*)"',
                          source.read_text(encoding="utf-8"), re.DOTALL)
    chars = {c for text in literals for c in text if ord(c) >= 32}
    data = subset(read_font(font), chars)
    license_text = font.with_name("COPYRIGHT.txt").read_text(encoding="utf-8")
    rows = ["    " + ", ".join(f"0x{x:02x}" for x in data[i:i + 16]) + ","
            for i in range(0, len(data), 16)]
    header = "\n".join([
        "// 由 scripts/subset_font.py 从 M5GFX efontCN_24_b 自动生成。",
        "/*", license_text.rstrip(), "*/", "#pragma once", "#include <M5GFX.h>",
        "static constexpr uint8_t sdeqFontBytes[] = {", *rows, "};",
        "static constexpr lgfx::U8g2font sdeqFont{sdeqFontBytes};", "",
    ]).encode("utf-8")
    if not output.exists() or output.read_bytes() != header:
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_bytes(header)
        print(f"生成 {output.name}，字库 {len(data)} 字节")


if "Import" in globals():
    # post 阶段依赖已就绪，应用源文件使用 PlatformIO 克隆出的 projenv。
    if "nobuild" not in COMMAND_LINE_TARGETS:
        Import("env", "projenv")
        build = Path(env.subst("$BUILD_DIR"))
        deps = Path(env.subst("$PROJECT_LIBDEPS_DIR/$PIOENV"))
        generate(Path(env.subst("$PROJECT_DIR")) / "chart_view.cpp", deps / FONT,
                 build / "sdeq_font.h")
        projenv.Append(CPPPATH=[str(build)], CPPDEFINES=["SDEQ_SUBSET_FONT"])
elif __name__ == "__main__":
    import argparse

    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=root / "chart_view.cpp")
    parser.add_argument("--font", type=Path, default=root / ".pio/libdeps/m5stack-tab5" / FONT)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    generate(args.source, args.font, args.output)
