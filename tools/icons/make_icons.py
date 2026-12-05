#!/usr/bin/env python3
"""Icons and splash screen of Ritournelle, from the logo.

    python3 tools/icons/make_icons.py      (needs rsvg-convert: librsvg2-tools / librsvg2-bin, and Pillow)

The symbol (two arrows turning around a keyboard) is drawn here as vector shapes, so that every size is
sharp. Produces, in src/resources/:
    icons/ritournelle-symbol.svg   symbol alone (transparent)
    icons/ritournelle.svg          application icon (symbol on its cream rounded square)
    icons/ritournelle.png          256 x 256 (window icon, AppImage, Linux menus)
    icons/ritournelle.ico          Windows (16 to 256)
    icons/ritournelle.icns         macOS (16 to 1024)
    images/splash.png              splash screen: the logo with its name, from docs/logo/ritournelle-logo.png
"""
import io
import math
import os
import subprocess
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ICONS = os.path.join(ROOT, "src", "resources", "icons")
IMAGES = os.path.join(ROOT, "src", "resources", "images")
LOGO = os.path.join(ROOT, "docs", "logo", "ritournelle-logo.png")

NAVY = "#0f1b2d"
CREAM = "#fdf8f0"
TILE = "#fbf1e3"


def arrow(cx, cy, rx, ry, a_from, a_to, w_tail, w_head, head_len, head_half, steps=72):
    """Tapered elliptic arc from angle a_from to a_to (degrees, counter-clockwise positive, y up), ending in a
    head. The width grows from w_tail to w_head."""
    def point(a, off):
        n = (math.cos(a) * ry, -math.sin(a) * rx)            # outward normal (screen coordinates)
        nl = math.hypot(*n)
        n = (n[0] / nl, n[1] / nl)
        return (cx + rx * math.cos(a) + n[0] * off, cy - ry * math.sin(a) + n[1] * off), n
    pts_out, pts_in = [], []
    for i in range(steps + 1):
        t = i / steps
        a = math.radians(a_from + (a_to - a_from) * t)
        w = w_tail + (w_head - w_tail) * (t ** 0.7)
        pts_out.append(point(a, w / 2)[0])
        pts_in.append(point(a, -w / 2)[0])
    a = math.radians(a_to)
    (bx, by), n = point(a, 0)
    direction = 1 if a_to > a_from else -1
    t = (-rx * math.sin(a) * direction, -ry * math.cos(a) * direction)   # d(point)/da, screen y down
    tl = math.hypot(*t)
    t = (t[0] / tl, t[1] / tl)
    tip = (bx + t[0] * head_len, by + t[1] * head_len)
    h1 = (bx + n[0] * head_half, by + n[1] * head_half)
    h2 = (bx - n[0] * head_half, by - n[1] * head_half)
    pts = pts_out + [h1, tip, h2] + list(reversed(pts_in))
    return "M" + " L".join(f"{x:.2f} {y:.2f}" for x, y in pts) + " Z"


def keyboard(x, y, w, h):
    """Rounded frame, four white keys, three black keys."""
    frame = 17
    out = [f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{h * 0.24:.1f}" fill="{NAVY}"/>']
    ix, iy, iw, ih = x + frame, y + frame, w - 2 * frame, h - 2 * frame
    gap = 8
    kw = (iw - 3 * gap) / 4
    for k in range(4):
        kx = ix + k * (kw + gap)
        out.append(f'<rect x="{kx:.2f}" y="{iy:.2f}" width="{kw:.2f}" height="{ih:.2f}" rx="7" fill="{CREAM}"/>')
    bw = kw * 0.40
    for k in range(1, 4):
        cxk = ix + k * (kw + gap) - gap / 2
        out.append(f'<rect x="{cxk - bw / 2:.2f}" y="{iy - 1:.2f}" width="{bw:.2f}" height="{ih * 0.56:.2f}" rx="4" fill="{NAVY}"/>')
    return "\n  ".join(out)


def symbol_body():
    c = 256
    top = arrow(c, c, 200, 170, 207, 50, 4, 40, 72, 46)
    bottom = arrow(c, c, 200, 170, 27, -130, 4, 40, 72, 46)
    return f"""<defs>
    <linearGradient id="gTop" x1="0" y1="1" x2="1" y2="0">
      <stop offset="0" stop-color="#ff9e1b"/><stop offset="1" stop-color="#ff7a10"/>
    </linearGradient>
    <linearGradient id="gBottom" x1="1" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#ff5a1f"/><stop offset="1" stop-color="#ff8a1a"/>
    </linearGradient>
  </defs>
  <path d="{top}" fill="url(#gTop)"/>
  <path d="{bottom}" fill="url(#gBottom)"/>
  {keyboard(110, 186, 292, 140)}"""


def symbol_svg():
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="512" height="512">\n  {symbol_body()}\n</svg>\n'


def icon_svg():
    # Cream rounded square (as in the logo), the symbol at 90 % in its centre.
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="512" height="512">
  <rect x="16" y="16" width="480" height="480" rx="108" fill="{TILE}"/>
  <rect x="16.5" y="16.5" width="479" height="479" rx="107.5" fill="none" stroke="#e9dcc8" stroke-width="1"/>
  <g transform="translate(256 256) scale(0.90) translate(-256 -256)">
  {symbol_body()}
  </g>
</svg>
"""


def render(svg_path, size):
    png = subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), svg_path], check=True, capture_output=True).stdout
    return Image.open(io.BytesIO(png)).convert("RGBA")


def main():
    os.makedirs(ICONS, exist_ok=True)
    os.makedirs(IMAGES, exist_ok=True)
    sym = os.path.join(ICONS, "ritournelle-symbol.svg")
    ico_svg = os.path.join(ICONS, "ritournelle.svg")
    with open(sym, "w", encoding="utf-8") as f:
        f.write(symbol_svg())
    with open(ico_svg, "w", encoding="utf-8") as f:
        f.write(icon_svg())

    render(ico_svg, 256).save(os.path.join(ICONS, "ritournelle.png"))
    sizes = [16, 24, 32, 48, 64, 128, 256]
    big = render(ico_svg, 256)
    big.save(os.path.join(ICONS, "ritournelle.ico"), sizes=[(s, s) for s in sizes],
             append_images=[render(ico_svg, s) for s in sizes[:-1]])
    render(ico_svg, 1024).save(os.path.join(ICONS, "ritournelle.icns"))

    # Splash: the logo with its name, as drawn by its author (left part of docs/logo/ritournelle-logo.png),
    # on the logo's background with a margin.
    if os.path.exists(LOGO):
        logo = Image.open(LOGO).convert("RGB")
        wm = logo.crop((60, 110, 1460, 580))
        margin_x, margin_y = 90, 70
        background = logo.getpixel((5, 5))          # the logo's own background, so that no edge shows
        splash = Image.new("RGB", (wm.width + 2 * margin_x, wm.height + 2 * margin_y + 40), background)
        splash.paste(wm, (margin_x, margin_y))
        splash.save(os.path.join(IMAGES, "splash.png"), optimize=True)
    else:
        print(f"[warning] {LOGO} missing: splash screen not made", file=sys.stderr)
    print("[OK] icons and splash screen written in src/resources/")


if __name__ == "__main__":
    main()
