# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline input alignment and packaging shared by both shadow importers."""
import argparse
from contextlib import nullcontext
import io
import json
from pathlib import Path
import subprocess
import tarfile
import zipfile

import numpy as np
from PIL import Image
from build_shadow_depth import anchor, bake, write_atlas

ALIASES = {
    "修理厂": "GADEPT",
    "兵营": "GAPILE",
    "基地": "GACNST",
    "巨炮": "GTGCAN",
    "控制中心": "GAROBO",
    "电厂": "GAPOWR",
    "矿场": "GAREFN",
    "矿石精炼器": "GAOREP",
    "空军指挥部": "GAAIRC",
    "船厂": "GAYARD",
    "超时空": "GACSPH",
    "重工": "GAWEAP",
    "闪电风暴": "GAWEAT",
    "间谍卫星": "GASPYSAT"
}
REFERENCE = "原版建筑深度图包.zip"


def models(source):
    if source.is_dir():
        for p in sorted(source.rglob("*")):
            if p.is_file() and p.suffix.lower() == ".glb":
                yield p.stem, p.read_bytes()
    elif source.suffix.lower() == ".glb":
        yield source.stem, source.read_bytes()
    elif source.suffix.lower() == ".7z":
        # Windows bsdtar can stream a solid 7z as UTF-8 PAX. Decode the
        # archive once without ever extracting paths onto the filesystem.
        cmd = ["tar","-cf","-","--format=pax","@"+str(source.resolve())]
        with subprocess.Popen(cmd,stdout=subprocess.PIPE) as proc:
            with tarfile.open(fileobj=proc.stdout,mode="r|",encoding="utf8") as stream:
                for item in stream:
                    if item.isfile() and item.name.lower().endswith(".glb"):
                        if item.size > 256*1024*1024:
                            raise ValueError(f"Oversized model: {item.name}")
                        yield Path(item.name).stem, stream.extractfile(item).read()
            while proc.stdout.read(65536):
                pass
            if proc.wait():
                raise ValueError("7z conversion failed. Use Windows bsdtar or pass a folder")
    else:
        raise ValueError("Expected .7z, .glb or a folder of GLBs")


def predictions(source):
    paths = [source] if source.is_file() else sorted(source.rglob("*"))
    for path in paths:
        if not path.is_file() or path.suffix.lower() != ".png":
            continue
        stem = path.stem
        if stem.lower().endswith(".depth"):
            stem = Path(stem[:-6]).stem
        elif source.is_dir():
            continue
        if stem.lower().endswith("-source"):
            stem = stem[:-7]
        yield stem, path.read_bytes()


def reference_mask(archive,entry):
    with Image.open(io.BytesIO(archive.read(entry["files"]["source_rgba"]))) as im:
        return np.asarray(im.convert("RGBA"))[:,:,3] >= 128


def geometry(cfg, archive, entry, model, raw):
    mask = None
    if entry and not any(k in cfg for k in ("size","offset","sprite")):
        a = entry["alignment"]
        cfg.update(size=a["size_px"],offset=anchor(a))
        mask = reference_mask(archive,entry)
    if "sprite" in cfg:
        with Image.open(cfg["sprite"]) as im:
            mask = np.asarray(im.convert("RGBA"))[:,:,3] >= 128
            cfg.setdefault("size", im.size)
    if "size" not in cfg:
        if model:
            raise ValueError("GLB needs a reference ZIP or a JSON size and offset")
        with Image.open(io.BytesIO(raw)) as im:
            cfg["size"] = im.size
    w,h = cfg["size"]
    if not all(isinstance(i,int) and 0<i<=2048 for i in (w,h)):
        raise ValueError("Expected 1..2048 px")
    if mask is not None and (mask.shape != (h,w) or not mask.any()):
        raise ValueError("Sprite size mismatch or empty silhouette")
    return mask


def run(convert, model, description):
    ap = argparse.ArgumentParser(description=description)
    ap.add_argument("source",type=Path,nargs="?",default=(
        Path.home()/"Downloads"/"3d.7z" if model else
        Path(__file__).resolve().parents[1]/"Depth-Anything-V2"/"output"))
    ap.add_argument("-o","--output",type=Path,help="Output YRDepth.bin")
    ap.add_argument("--config",type=Path,help="JSON keyed by input stem")
    ap.add_argument("--reference",type=Path,help="Original calibrated building ZIP")
    ap.add_argument("--merge",action="store_true",help="Include unchanged buildings from reference")
    ap.add_argument("--auto-merge",action="store_true",help="Include original buildings if available")
    if not model:
        ap.add_argument("--invert",action="store_true",help="Far is bright, zero remains background")
    args = ap.parse_args()
    src = args.source.resolve()
    out = args.output or src.parent/(src.name+"-YRDepth")/"YRDepth.bin"
    if not src.exists():
        ap.error(f"Missing input: {src}. Drag the input folder onto the launcher.")
    if out.suffix.lower() != ".bin" or src == out.resolve():
        ap.error("Provide a separate .bin destination")
    opts = json.loads(args.config.read_text(encoding="utf-8-sig")) if args.config else {}
    ref = args.reference or next((p/REFERENCE for p in (src.parent,Path.home()/"Downloads")
                                  if (p/REFERENCE).is_file()),None)
    if args.merge and not ref:
        ap.error("--merge requires the original reference ZIP")
    out.parent.mkdir(parents=True,exist_ok=True)
    previews = out.parent/(out.stem+"-heights")
    previews.mkdir(exist_ok=True)
    report, planes = {}, {}
    with zipfile.ZipFile(ref) if ref else nullcontext() as archive:
        entries = json.loads(archive.read("index.json"))["buildings"] if archive else {}
        for stem,raw in (models if model else predictions)(src):
            cfg = dict(opts.get(stem,{}))
            if "sprite" in cfg:
                cfg["sprite"] = args.config.parent/cfg["sprite"]
            key = cfg.get("id",ALIASES.get(stem,stem)).upper()
            # This runway does not match the vanilla civilian helipad.
            if cfg.get("skip") or (model and stem == "机场" and "id" not in cfg):
                print(f"Skipping {stem}",flush=True)
                continue
            if not (0<len(key)<16 and key.isascii() and all(c.isalnum() or c in "_.-" for c in key)):
                ap.error(f"{stem}: set a valid building id using --config")
            if model and stem == "船厂" and key == "GAYARD":
                cfg.setdefault("trim_floor",0.016)
            if key in report:
                ap.error(f"Duplicate building: {key}")
            if not model:
                cfg.setdefault("invert",args.invert)
            mask = geometry(cfg,archive,entries.get(key),model,raw)
            if not model and mask is not None and "sprite" not in cfg and "depth_span" not in cfg:
                cfg["reference_plane"] = bake(archive,entries[key])[1]
            z,valid,info = convert(raw,cfg,mask)
            if not valid.any() or not np.isfinite(z[valid]).all() or z[valid].max() < 0.5:
                raise ValueError(f"{stem}: no usable height samples")
            h,w = valid.shape
            x,y = cfg.get("offset",[-(w//2),-(h//2)])
            plane = np.zeros((h,w),np.uint8)
            plane[valid] = 1+np.rint(z[valid]).clip(0,254).astype(np.uint8)
            coverage = float(valid.sum()/mask.sum()) if mask is not None else None
            report[key] = dict(source=stem,size=[w,h],offset=[x,y],coverage=coverage,
                               clipped=int((z[valid]>254).sum()),**info)
            Image.fromarray(plane).save(previews/(key+".png"))
            print(f"{stem} -> {key} {w}x{h}",
                  f"coverage {coverage:.1%}" if coverage is not None else "custom canvas",flush=True)
            planes[key] = ((x,y,w,h),plane.tobytes())
        if not planes:
            ap.error("No usable buildings. Folder mode reads *.glb or *.depth.png")
        if args.merge or (args.auto_merge and archive):
            for key,entry in entries.items():
                if key not in planes:
                    planes[key] = bake(archive,entry)
    write_atlas(out,planes)
    out.with_suffix(".json").write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding="utf8")
    print(out)
