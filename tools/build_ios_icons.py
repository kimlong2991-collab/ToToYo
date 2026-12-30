"""Draws the icons of the iPhone app from the same shapes as the Android icon (res/drawable/ic_launcher_foreground.xml).
   python3 tools/build_ios_icons.py        needs Pillow. The finished pictures are in ios/icons."""
import re
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
RES = ROOT / "app/src/main/res"
SIZES = {"AppIcon60x60@2x.png": 120, "AppIcon60x60@3x.png": 180, "AppIcon76x76@2x~ipad.png": 152, "AppIcon83.5x83.5@2x~ipad.png": 167}

back = re.search(r"night_navy\">(#\w+)<", (RES / "values/colors.xml").read_text())[1]
shapes = re.findall(r'fillColor="(#\w+)"\s+android:pathData="([^"]+)"', (RES / "drawable/ic_launcher_foreground.xml").read_text())
SIDE, FINE = 1024, 4
# Android shows only the middle 72 of 108 units.
scale = SIDE * FINE / 72
picture = Image.new("RGB", (SIDE * FINE, SIDE * FINE), back)
draw = ImageDraw.Draw(picture)
for color, path in shapes:
    points = [((float(x) - 18) * scale, (float(y) - 18) * scale) for x, y in re.findall(r"([\d.]+),([\d.]+)", path)]
    draw.polygon(points, fill=color)
picture = picture.resize((SIDE, SIDE), Image.LANCZOS)
for name, size in SIZES.items():
    picture.resize((size, size), Image.LANCZOS).save(ROOT / "ios/icons" / name, optimize=True)
picture.save(ROOT / "ios/icons/AppIcon1024.png", optimize=True)
