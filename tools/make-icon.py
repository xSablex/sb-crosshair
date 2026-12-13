"""Builds res/app.ico from docs/logo.png. Needs Pillow. Only rerun when the logo changes.

Sizes of 64 px and up use the full logo. Smaller sizes use only the SB emblem on SB burgundy
(#380E0E), because the full artwork is unreadable at that scale.
"""
import io
import struct
from pathlib import Path

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parent.parent
BURGUNDY = (0x38, 0x0E, 0x0E)
EMBLEM = (318, 366, 984, 716)  # crop of the SB emblem in the 1254 px logo

logo = Image.open(ROOT / "docs/logo.png").convert("RGB")
scale = logo.width / 1254
emblem = logo.crop(tuple(round(v * scale) for v in EMBLEM))


def small(size):
    tile = Image.new("RGB", (size, size), BURGUNDY)
    art = emblem.resize((size, round(size * emblem.height / emblem.width)), Image.LANCZOS)
    layer = Image.new("RGB", (size, size))
    layer.paste(art, (0, (size - art.height) // 2))
    return ImageChops.lighter(tile, layer)


images = []
for size in (16, 20, 24, 32, 40, 48, 64, 128, 256):
    image = small(size) if size < 64 else logo.resize((size, size), Image.LANCZOS)
    data = io.BytesIO()
    image.convert("RGBA").save(data, "PNG", optimize=True)
    images.append((size, data.getvalue()))

offset = 6 + 16 * len(images)
header = struct.pack("<3H", 0, 1, len(images))
for size, data in images:
    header += struct.pack("<4B2H2I", size % 256, size % 256, 0, 0, 1, 32, len(data), offset)
    offset += len(data)
(ROOT / "res/app.ico").write_bytes(header + b"".join(data for _, data in images))
print(f"app.ico: {offset} bytes, {len(images)} sizes")
