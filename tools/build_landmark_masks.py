"""Bake the location shader's water, waterfall and emitter channels from painted regions."""

import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter


ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets/hd2d/locations"


def coverage(polygons, size):
    mask = Image.new("L", size)
    draw = ImageDraw.Draw(mask)
    for polygon in polygons:
        draw.polygon([(round(x * size[0]), round(y * size[1])) for x, y in polygon], fill=255)
    return np.asarray(mask.filter(ImageFilter.GaussianBlur(0.55)), dtype=float) / 255


def bake(key, zones):
    path = ROOT / "art/hd2d/HD2D_Ch1_DioramaMap.png" if key == "overview" else ASSETS / (key + ".png")
    with Image.open(path) as source:
        width = 384
        size = width, round(width * source.height / source.width)
        texels = np.asarray(source.convert("RGB").resize(size, Image.Resampling.BOX), dtype=float) / 255
    r, g, b = texels.transpose(2, 0, 1)
    cool = np.clip((b - r + 0.015) * 12, 0, 1)
    foam = np.clip((np.min(texels, axis=2) - 0.48) * 4, 0, 1)
    falls = coverage(zones.get("falls", []), size)
    stream = coverage(zones.get("water", []), size)
    water = np.maximum(falls, stream) * np.maximum(cool, foam)
    y, x = np.mgrid[:size[1], :size[0]]
    warm = np.clip((r - b - 0.16) * 3, 0, 1) * np.clip((r - 0.42) * 3, 0, 1)
    heat = np.zeros_like(water)
    for layer in ("lamps", "fires"):
        # Radius is expressed in fractions of plate width. Distances are isotropic in texels.
        for cx, cy, radius in zones.get(layer, []):
            d2 = ((x + 0.5 - cx * size[0]) ** 2 + (y + 0.5 - cy * size[1]) ** 2) / (radius * size[0]) ** 2
            glow = np.exp(-2.4 * d2) * (0.29 + 0.17 * warm)
            if layer == "fires":
                glow += np.exp(-15 * d2) * (0.60 * warm)
            heat = np.maximum(heat, glow)
    rgb = np.stack((water, falls, heat), axis=2).clip(0, 1)
    Image.fromarray(np.rint(rgb * 255).astype(np.uint8)).save(ASSETS / (key + "_fx.png"), optimize=True)


if __name__ == "__main__":
    regions = json.loads((ASSETS / "fx_zones.json").read_text(encoding="utf-8"))
    for key, zones in regions.items():
        bake(key, zones)
