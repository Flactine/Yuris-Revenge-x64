# SPDX-License-Identifier: GPL-3.0-or-later
"""Bake aligned 16-bit front depth and confidence into the x64 shadow atlas."""
import argparse
import hashlib
import io
import json
import math
import os
from pathlib import Path
import struct
import tempfile
import zipfile

import numpy as np
from PIL import Image


def bake(archive, entry):
    files = entry["files"]
    metadata = json.loads(archive.read(files["depth_metadata"]))
    projection = metadata["projection"]
    front = projection["front"]
    align = entry["alignment"]
    w, h = align["size_px"]
    if not (0 < w <= 2048 and 0 < h <= 2048 and front["size"] == [w, h]
            and front["elevation_deg"] == 30):
        raise ValueError("Unexpected camera or depth dimensions")

    def pixels(field):
        path = files[field]
        data = archive.read(path)
        if hashlib.sha256(data).hexdigest() != metadata["sha256"][Path(path).name]:
            raise ValueError(f"Checksum mismatch in {path}")
        with Image.open(io.BytesIO(data)) as image:
            if image.size != (w, h):
                raise ValueError(path)
            return np.asarray(image, dtype=np.float32)

    code, confidence = pixels("front_depth"), pixels("front_confidence")
    near, far = front["bounds"]
    depth = near + (code-1) * ((far-near)/65534)
    screen_up = front["origin_px"][1] - np.arange(h)[:, None] - 0.5
    # Invert the orthographic camera basis to recover world height.
    z = screen_up * math.cos(math.pi/6) + front["pixels_per_unit"] * (
        0.5*depth - projection["ground_z_estimate"])
    x, y = anchor(align)
    result = np.where((code > 0) & (confidence >= 128), 1+np.clip(np.rint(z), 0, 254), 0)
    return (x, y, w, h), result.astype("uint8").tobytes()


def anchor(align):
    w, h = align["size_px"]
    if align["kind"] == "shp_canvas":
        x, y = -(w//2), -(h//2)
    elif align["kind"] == "rendered_sprite_crop":
        x, y = align["map_anchor_offset_px"]
        y -= 15  # BuildingClass::Render_Coord subtracts half a cell on both axes.
    else:
        raise ValueError(align["kind"])
    return x, y


def write_atlas(output, planes):
    count = len(planes)
    if not 0 < count <= 65536:
        raise ValueError("Invalid building count")
    header = bytearray(struct.pack("<4sI", b"YRD1", count))
    offset = 8 + 28*count
    ordered = sorted(planes)
    for name in ordered:
        key = name.encode("ascii")
        (x, y, w, h), plane = planes[name]
        if (not 0 < len(key) < 16 or b"\0" in key or name != name.upper()
                or not 0 < w <= 2048 or not 0 < h <= 2048 or len(plane) != w*h
                or not -32768 <= x <= 32767 or not -32768 <= y <= 32767):
            raise ValueError(f"Invalid YRD1 entry: {name}")
        header.extend(struct.pack("<16shhHHI", key, x, y, w, h, offset))
        offset += len(plane)
    if offset > 64 * 1024 * 1024:
        raise ValueError("Atlas exceeds the 64 MiB game limit")
    output.parent.mkdir(parents=True, exist_ok=True)
    out = tempfile.NamedTemporaryFile(dir=output.parent, delete=False)
    temp = Path(out.name)
    try:
        with out:
            out.write(header)
            for name in ordered:
                out.write(planes[name][1])
        os.replace(temp, output)
    finally:
        temp.unlink(missing_ok=True)
    print(f"{count} buildings, {offset-len(header)} height samples")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with zipfile.ZipFile(args.archive) as archive:
        items = json.loads(archive.read("index.json"))["buildings"]
        keys = {name.upper(): item for name, item in items.items()}
        if len(keys) != len(items):
            raise ValueError("Invalid building index")
        write_atlas(args.output, {key: bake(archive, e) for key, e in keys.items()})


if __name__ == "__main__":
    main()
