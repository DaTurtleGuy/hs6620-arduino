#!/usr/bin/env python3
"""
Convert any PNG/JPG image into an 80x160 RGB565 C header (image_data.h)
for the FitPro LH716 (JD9850) display.

Usage:
    python3 tools/img2rgb565.py input.png output_image_data.h
"""
import os
import sys
from PIL import Image, ImageOps

W, H = 80, 160


def fit_centered(im: Image.Image, target_w: int = W, target_h: int = H):
    iw, ih = im.size
    scale = min(target_w / iw, target_h / ih)
    nw = max(1, int(round(iw * scale)))
    nh = max(1, int(round(ih * scale)))
    resized = im.resize((nw, nh), Image.Resampling.LANCZOS)
    canvas = Image.new("RGB", (target_w, target_h), (0, 0, 0))
    canvas.paste(resized, ((target_w - nw) // 2, (target_h - nh) // 2))
    return canvas, (nw, nh)


def to_rgb565(im: Image.Image):
    return [
        ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        for r, g, b in im.getdata()
    ]


def format_array(name: str, data):
    lines = [f"static const uint16_t {name}[{W} * {H}] = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{v:04X}" for v in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    if len(sys.argv) < 3:
        print("Usage: img2rgb565.py <input_image> <output_header.h>", file=sys.stderr)
        sys.exit(1)

    in_path, out_path = sys.argv[1], sys.argv[2]
    img = ImageOps.exif_transpose(Image.open(in_path))

    if img.mode in ("RGBA", "LA") or (img.mode == "P" and "transparency" in img.info):
        rgba = img.convert("RGBA")
        rgb = Image.alpha_composite(Image.new("RGBA", rgba.size, (0, 0, 0, 255)), rgba).convert("RGB")
    else:
        rgb = img.convert("RGB")

    orig_w, orig_h = rgb.size
    upright_img, upright_sz = fit_centered(rgb)
    upright_565 = to_rgb565(upright_img)

    has_rotated = orig_w > orig_h * 1.15
    rotated_565 = None
    if has_rotated:
        rot_img, _ = fit_centered(rgb.rotate(-90, expand=True))
        rotated_565 = to_rgb565(rot_img)

    with open(out_path, "w") as f:
        f.write("#ifndef IMAGE_DATA_H\n#define IMAGE_DATA_H\n\n#include <stdint.h>\n\n")
        f.write(f"#define IMG_ORIG_W {orig_w}\n")
        f.write(f"#define IMG_ORIG_H {orig_h}\n")
        f.write(f"#define HAS_ROTATED_VIEW {1 if has_rotated else 0}\n\n")
        f.write(format_array("IMG_UPRIGHT", upright_565) + "\n\n")
        if has_rotated:
            f.write(format_array("IMG_ROTATED", rotated_565) + "\n\n")
        f.write("#endif /* IMAGE_DATA_H */\n")

    print(f"Converted {in_path} ({orig_w}x{orig_h}) -> {out_path} (fit {upright_sz[0]}x{upright_sz[1]}, {os.path.getsize(out_path)} B)")


if __name__ == "__main__":
    main()
