# SPDX-License-Identifier: GPL-3.0-or-later
"""Convert Depth Anything grayscale predictions into an x64 YRDepth.bin."""
import io
import math

import numpy as np
from PIL import Image

COS = math.cos(math.pi/6)


def calibrate(d, y, ref, valid):
    # Only fit two camera parameters. No reference pixels are pasted into
    # the result. Refit after trimming large residuals from occluded areas.
    height = np.frombuffer(ref,np.uint8).reshape(valid.shape).astype(float)-1
    common = valid & (height >= 0)
    x = d[common]
    z = (height + COS*y)[common]
    if len(x) < 32:
        return None
    for _ in range(3):
        delta = x-x.mean()
        spread = (delta**2).mean()
        if spread < 1e-5:
            return None
        slope = float((delta*(z-z.mean())).mean()/spread)
        intercept = float(np.median(z-slope*x))
        error = abs(z-slope*x-intercept)
        keep = error <= max(2,3*np.median(error))
        if keep.all() or keep.sum() < 32:
            break
        x,z = x[keep],z[keep]
    return (slope,intercept) if 0 < slope <= max(valid.shape)*2 else None


def convert(raw,cfg,mask):
    with Image.open(io.BytesIO(raw)) as im:
        if im.mode not in ("L","I","I;16","I;16B"):
            raise ValueError("Use an 8/16-bit grayscale depth PNG, not a color visualization")
        if im.size != tuple(cfg["size"]):
            raise ValueError("Depth and reference dimensions differ. Supply size and offset for custom art")
        code = np.asarray(im,dtype=np.float32)
    valid = code > 0
    if mask is not None:
        valid &= mask
    if not valid.any():
        raise ValueError("Empty depth mask")
    if mask is not None and (valid.sum() < mask.sum()*0.5 or not mask.any()):
        raise ValueError("Insufficient foreground overlap. Check sprite alignment")
    lo,hi = code[valid].min(),code[valid].max()
    if hi <= lo:
        raise ValueError("No depth contrast")
    d = (code-lo)/(hi-lo)
    if cfg.get("invert"):
        d = 1-d
    y,x = np.nonzero(valid)
    row = np.arange(code.shape[0])[:,None]+0.5
    fit = calibrate(d,row,cfg["reference_plane"],valid) if "reference_plane" in cfg else None
    if fit:
        slope,intercept = fit
    else:
        # Estimate camera depth span from the footprint, then put the low
        # percentile of the inferred surface at ground level.
        slope = 0.5*float(cfg.get("depth_span",(x.max()-x.min()+1)*COS+(y.max()-y.min()+1)*0.5))
        intercept = float(np.percentile((COS*row-slope*d)[valid],99))
    intercept = float(cfg.get("ground_intercept",intercept))
    if not math.isfinite(slope) or slope <= 0 or not math.isfinite(intercept):
        raise ValueError("Invalid depth calibration")
    z = intercept - COS*row + slope*d
    return z,valid,dict(calibration="reference" if fit else "estimated/manual",
                        depth_span=2*slope,ground_intercept=intercept)


if __name__ == "__main__":
    from shadow_inputs import run
    run(convert, False, __doc__)
