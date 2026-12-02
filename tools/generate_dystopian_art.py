"""Bake the sky atlas and a contact sheet locally using NumPy and Pillow."""

import argparse
from dataclasses import asdict
from functools import lru_cache
import hashlib
import json
import math
from pathlib import Path
import zlib

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from dystopian_models import Mesh, MODELS


ROOT = Path(__file__).resolve().parents[1]
PLATFORM = ROOT / "duct-tape-doom-main/platform"
PREVIEWS = ROOT / "docs/assets/dystopian"
MAX_LOD = 4
ALIGNMENT = 1 << MAX_LOD
ATLAS_WIDTH = 2048
VIEW = np.array((.52, -1, .38))
SUN = np.array((-.48, -.55, .68))

# Deliberately weighted districts by profile and ring (far, middle, near).
POOLS = (
    ((6, 13, 6, 14, 16, 8), (6, 14, 13, 17, 16, 8), (14, 6, 17, 6, 13, 8)),
    ((2, 1, 2, 13, 16, 8), (2, 2, 13, 16, 1, 8), (1, 2, 8, 13, 2, 16)),
    ((0, 7, 1, 1, 7, 8), (0, 1, 7, 8, 16, 7), (1, 0, 7, 16, 7, 8)),
    ((9, 12, 12, 11, 10, 17), (9, 10, 11, 12, 17, 8), (10, 11, 9, 17, 12, 8)),
    ((13, 14, 8, 16, 13, 8), (14, 13, 16, 8, 8, 14), (14, 14, 13, 13, 16, 8)),
)
LANDMARKS = ((13, 6, 5), (2, 3, 2), (0, 0, 4), (11, 10, 9), (13, 14, 15))
MEDIUM_LANDMARKS = (5, 3, 4, 10, 15)


def align(value):
    return (value + ALIGNMENT - 1) // ALIGNMENT * ALIGNMENT


def project(points):
    x, y, z = points.T
    return np.stack((x+.52*y, -z+.22*x-.2656*y), axis=-1)


@lru_cache(maxsize=64)
def pixel_grid(width, height):
    ys, xs = np.mgrid[:height, :width]
    return xs+.5, ys+.5


def triangle(points, depths, target, color, emission, surface, light, face_index):
    # Evaluate the three half planes and depth on the source pixel grid.
    x0, y0 = np.maximum(np.floor(points.min(axis=0)).astype(int), 0)
    x1, y1 = np.minimum(np.ceil(points.max(axis=0)).astype(int), target.shape[::-1])
    if x1 <= x0 or y1 <= y0:
        return
    a, b, c = points
    det = (b[0]-a[0])*(c[1]-a[1]) - (c[0]-a[0])*(b[1]-a[1])
    if abs(det) < 1e-8:
        return
    gx, gy = pixel_grid(x1-x0, y1-y0)
    x, y = gx+x0-a[0], gy+y0-a[1]
    u = (x*(c[1]-a[1]) - y*(c[0]-a[0])) / det
    v = (y*(b[0]-a[0]) - x*(b[1]-a[1])) / det
    depth = depths[0]+u*(depths[1]-depths[0])+v*(depths[2]-depths[0])
    region = np.s_[y0:y1, x0:x1]
    valid = (u >= -1e-8) & (v >= -1e-8) & (u+v <= 1.00000001) & (depth > target[region])
    target[region][valid] = depth[valid]
    # Clustered streaks and patches in the material, quantized to four levels.
    # Use the same surface treatment for every triangle of a polygon.
    xx, yy = (gx+x0)[valid], (gy+y0)[valid]
    weathering = (
        ((xx//11 + yy//17*3 + face_index) % 7 == 2)*5
        + ((xx//3 + face_index*7) % 23 == 0)*3
        + ((xx//31 + yy//7 + face_index) % 13 == 2)*4
    )
    color[region][valid, :3] = np.clip(surface - weathering[:, None], 0, 255)
    color[region][valid, 3] = 255
    emission[region][valid] = light


def bake(model):
    mesh = Mesh()
    model.build(mesh)
    points = np.concatenate([np.array(face[0]) for face in mesh.faces])
    low, high = project(points).min(axis=0), project(points).max(axis=0)
    extent = high-low
    span = 432 if model.landmark else 240
    scale = span / max(extent)
    w, h = np.ceil(extent*scale).astype(int) + 4
    color = np.zeros((h, w, 4), dtype=np.uint8)
    mask = np.zeros_like(color)
    target = np.full((h, w), -np.inf)
    for index, (vertices, material, light) in enumerate(mesh.faces):
        vertices = np.asarray(vertices, dtype=float)
        normal = np.cross(vertices[1]-vertices[0], vertices[2]-vertices[0])
        magnitude = np.linalg.norm(normal)
        if magnitude < 1e-8 or np.dot(normal, VIEW) <= 1e-8:
            continue
        normal /= magnitude
        diffuse = round(max(0., np.dot(normal, SUN))*10)/10
        exposure = .54 + .58*diffuse + .14*max(0., normal[2])
        surface = np.round(np.array(material)*exposure/3)*3
        screen = (project(vertices)-low)*scale+2
        depths = vertices @ VIEW
        for i in range(1, len(vertices)-1):
            piece = [0, i, i+1]
            triangle(screen[piece], depths[piece], target, color, mask, surface, light, index)
    # The ground lies in the middle of the perspective-projected foundation.
    foot = project(points[points[:, 2] == 0])[:, 1].mean()
    anchor = float((foot-low[1])*scale+2)/h
    return color, mask, anchor


def arrange(sprites):
    x, y, shelf = 0, 0, 0
    rects = [None]*len(sprites)
    for i in sorted(range(len(sprites)), key=lambda i: -sprites[i][0].shape[0]):
        h, w, _ = sprites[i][0].shape
        padded_w, padded_h = align(w)+2*ALIGNMENT, align(h)+2*ALIGNMENT
        if x+padded_w > ATLAS_WIDTH:
            x, y, shelf = 0, y+shelf, 0
        rects[i] = (x+ALIGNMENT, y+ALIGNMENT, w, h)
        x += padded_w
        shelf = max(shelf, padded_h)
    height = y+shelf
    assert height <= 2048
    return height, rects


def packed_levels(sprites, rects, size, channel):
    # RGBA is already premultiplied at the binary-coverage source level.
    # Treat channels independently when filtering. Pillow's RGBA resampler
    # would implicitly premultiply again for fractional coverage.
    atlas = np.zeros((size[1], size[0], 4), dtype=np.uint8)
    for sprite, (x, y, w, h) in zip(sprites, rects):
        atlas[y:y+h, x:x+w] = sprite[channel]
    levels = []
    for lod in range(MAX_LOD+1):
        levels.append(atlas.tobytes())
        if lod < MAX_LOD:
            hh, ww, _ = atlas.shape
            atlas = ((atlas.reshape(hh//2, 2, ww//2, 2, 4).sum(axis=(1, 3), dtype=np.uint16)+2)//4).astype(np.uint8)
    return levels


def embed(size, payloads):
    with (PLATFORM / "scene3d/dystopian_art.generated.h").open("w", encoding="ascii", newline="\n") as file:
        file.write("// Generated by tools/generate_dystopian_art.py.\n")
        file.write("namespace dystopian_art {\n")
        file.write(f"constexpr int width={size[0]}, height={size[1]}, levels={MAX_LOD+1};\n")
        file.write(f"constexpr size_t bytes={len(payloads[0])};\n")
        for name, payload in zip(("color", "emission"), payloads):
            file.write(f"constexpr unsigned char {name}[]={{\n")
            data = zlib.compress(payload, 9)
            for at in range(0, len(data), 24):
                file.write("".join(f"0x{byte:02x}," for byte in data[at:at+24])+"\n")
            file.write("};\n")
        file.write("}\n")


def shader_metadata(size, rects, sprites):
    def vec(values):
        return "vec4(" + ",".join(f"{v:.6f}" for v in values) + ")"

    with (PLATFORM / "shaders/dystopian_art.generated.glsl").open("w", encoding="ascii", newline="\n") as file:
        file.write("// Generated by tools/generate_dystopian_art.py.\n")
        file.write(f"const vec2 artAtlasSize=vec2({size[0]},{size[1]});\n")
        file.write(f"const float artMaxLod={MAX_LOD}.0;\n")
        for name, values in (
            ("artRects", [vec(rect) for rect in rects]),
            ("artTraits", [vec((sprite[2], *model.smoke, model.landmark))
                           for model, sprite in zip(MODELS, sprites)]),
            ("artGlow", [vec(model.glow) for model in MODELS]),
        ):
            file.write(f"const vec4 {name}[{len(rects)}]=vec4[] (\n    " + ",\n    ".join(values) + "\n);\n")
        flat = [str(i) for profile in POOLS for ring in profile for i in ring]
        terminal = [str(i) for profile in LANDMARKS for i in profile]
        file.write(f"const int artPool[{len(flat)}]=int[]({','.join(flat)});\n")
        file.write(f"const int artLandmarks[{len(terminal)}]=int[]({','.join(terminal)});\n")
        medium = ",".join(map(str, MEDIUM_LANDMARKS))
        file.write(f"const int artMediumLandmarks[{len(MEDIUM_LANDMARKS)}]=int[]({medium});\n")


def contact_sheet(sprites):
    font = ImageFont.truetype("DejaVuSans.ttf", 15) if (Path(ImageFont.__file__).parent / "fonts/DejaVuSans.ttf").exists() else ImageFont.load_default(size=15)
    sheet = Image.new("RGB", (1380, 1052), "#12191c")
    draw = ImageDraw.Draw(sheet)
    draw.text((24, 19), "HELLFORGE  /  DYSTOPIAN AMBIENT 2.0  /  ARCHITECTURAL KIT", fill="#e8eeef", font=font)
    draw.text((24, 43), "Original depth-tested pixel artwork with preview illumination", fill="#aebcbf", font=font)
    for i, (model, (color, mask, _)) in enumerate(zip(MODELS, sprites)):
        x, y = 20+(i%6)*224, 76+(i//6)*321
        draw.rounded_rectangle((x, y, x+215, y+309), radius=7, fill="#1b252a")
        lights = mask.astype(float)/255 @ np.array([[133, 66, 22], [42, 103, 123], [145, 74, 19], [154, 24, 7]])
        rgb = Image.fromarray(np.concatenate((np.clip(color[..., :3].astype(float)*1.3+lights, 0, 255).astype("uint8"),
                                               color[..., 3:]), axis=-1))
        rgb.thumbnail((205, 251), Image.Resampling.LANCZOS)
        sheet.paste(rgb, (x+(215-rgb.width)//2, y+249-rgb.height), rgb)
        title = model.title
        if draw.textlength(title, font=font) > 195:
            cut = title.rfind(" ", 0, 25)
            title = title[:cut]+"\n"+title[cut+1:]
        draw.multiline_text((x+10, y+257), title, fill="#d3dce0", font=font, spacing=0)
        draw.text((x+10, y+289), f"{color.shape[1]} x {color.shape[0]} px", fill="#96a8ad", font=font)
    sheet.save(PREVIEWS / "architecture.png", optimize=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--timestamp", required=True, help="Auckland timestamp recorded in the manifest")
    args = parser.parse_args()
    sprites = [bake(model) for model in MODELS]
    height, rects = arrange(sprites)
    size = (ATLAS_WIDTH, height)
    payloads = [b"".join(packed_levels(sprites, rects, size, channel)) for channel in range(2)]
    embed(size, payloads)
    shader_metadata(size, rects, sprites)
    PREVIEWS.mkdir(parents=True, exist_ok=True)
    contact_sheet(sprites)
    assets = []
    for model, rect, sprite in zip(MODELS, rects, sprites):
        entry = asdict(model)
        entry["id"] = entry.pop("build").__name__
        entry["rect"] = rect
        entry["aspect"] = rect[2]/rect[3]
        entry["ground"] = sprite[2]
        entry["view"] = "fixed front-right"
        assets.append(entry)
    manifest = dict(timestamp=args.timestamp, size=size, levels=MAX_LOD+1,
                    payload_bytes_per_atlas=len(payloads[0]), color_sha256=hashlib.sha256(payloads[0]).hexdigest(),
                    emission_sha256=hashlib.sha256(payloads[1]).hexdigest(), assets=assets)
    (PREVIEWS / "atlas.json").write_text(json.dumps(manifest, indent=2)+"\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
