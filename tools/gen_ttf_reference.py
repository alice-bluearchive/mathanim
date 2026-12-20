"""用 fontTools 独立校验 mathanim 自带的 TrueType 解析器。

对每个字体、每个码位，比对：
  1. 字形是否存在
  2. advance width
  3. 轮廓数量（TrueType 二次贝塞尔轮廓的条数）
输出 JSON 供 C++ 侧读取比对。
"""

import json
import sys
from fontTools.ttLib import TTFont

FONTS = {
    "main": "third_party/fonts/KaTeX_Main-Regular.ttf",
    "math_italic": "third_party/fonts/KaTeX_Math-Italic.ttf",
    "size1": "third_party/fonts/KaTeX_Size1-Regular.ttf",
    "ams": "third_party/fonts/KaTeX_AMS-Regular.ttf",
}

result = {}
for key, path in FONTS.items():
    font = TTFont(path)
    cmap = font.getBestCmap()
    glyf = font["glyf"]
    hmtx = font["hmtx"]
    upem = font["head"].unitsPerEm

    entries = {}
    for cp in sorted(cmap.keys()):
        name = cmap[cp]
        if name not in glyf:
            continue
        glyph = glyf[name]
        # 复合字形没有直接的轮廓数
        n_contours = getattr(glyph, "numberOfContours", 0)
        advance = hmtx[name][0]
        entries[str(cp)] = {
            "advance": advance / upem,
            "contours": n_contours if n_contours > 0 else 0,
            "composite": n_contours < 0,
            "empty": glyph.numberOfContours == 0,
        }
    result[key] = entries

with open(sys.argv[1] if len(sys.argv) > 1 else "tmp/ttf_reference.json", "w",
          encoding="utf-8") as f:
    json.dump(result, f)

for key, entries in result.items():
    composite = sum(1 for v in entries.values() if v["composite"])
    print(f"{key:12s} codepoints={len(entries):4d} composite={composite}")
