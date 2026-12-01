#!/usr/bin/env python3
"""Значок вкладки браузера (browser tab icon): tools/icons/icon.svg -> src/web_icons.h.

Рендерить PNG 32x32 (favicon) і 180x180 (значок на головному екрані iOS/Android) через Playwright
(pip install playwright; playwright install chromium) і записує все в src/web_icons.h.
Запуск з кореня проєкту:  python3 tools/icons/build.py
"""
import os
from playwright.sync_api import sync_playwright

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
svg = open(os.path.join(HERE, "icon.svg"), encoding="utf-8").read().strip()

def render(size):
    with sync_playwright() as p:
        b = p.chromium.launch()
        pg = b.new_page(viewport={"width": size, "height": size})
        pg.set_content(f'<html><body style="margin:0;background:transparent">{svg.replace("<svg ", f"<svg width=\"{size}\" height=\"{size}\" ", 1)}</body></html>')
        png = pg.screenshot(omit_background=True, clip={"x": 0, "y": 0, "width": size, "height": size})
        b.close()
    return png

def arr(name, data):
    rows = [", ".join(f"0x{x:02x}" for x in data[i:i + 16]) for i in range(0, len(data), 16)]
    return f"static const uint8_t {name}[] = {{\n  " + ",\n  ".join(rows) + f"\n}};\nstatic const size_t {name}_LEN = sizeof({name});\n"

p32, p180 = render(32), render(180)
out = f'''#pragma once
// Значок вкладки браузера. Згенеровано: python3 tools/icons/build.py з tools/icons/icon.svg.
#include <stddef.h>
#include <stdint.h>
static const char ICON_SVG[] = R"SVG({svg})SVG";
{arr("ICON_PNG32", p32)}{arr("ICON_PNG180", p180)}'''
open(os.path.join(ROOT, "src", "web_icons.h"), "w", encoding="utf-8").write(out)
print(f"src/web_icons.h: svg {len(svg)} B, png32 {len(p32)} B, png180 {len(p180)} B")
