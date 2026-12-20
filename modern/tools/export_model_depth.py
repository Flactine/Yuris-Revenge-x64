# SPDX-License-Identifier: GPL-3.0-or-later
"""Project single-mesh GLB 2.0 buildings into an x64 YRDepth.bin."""
import json
import math
import struct
import numpy as np
import cv2


def mesh(raw):
    magic, ver, total, n, kind = struct.unpack_from("<4sIII4s", raw)
    if (magic, ver, total, kind) != (b"glTF", 2, len(raw), b"JSON"):
        raise ValueError("Expected GLB 2.0")
    doc = json.loads(raw[20:20+n])
    size, kind = struct.unpack_from("<I4s", raw, 20+n)
    blob = memoryview(raw)[28+n:28+n+size]
    if kind != b"BIN\0" or len(blob) != size or len(doc["nodes"]) != 1:
        raise ValueError("Export one joined mesh with transforms applied")
    node = doc["nodes"][0]
    if any(k in node for k in ("matrix","translation","rotation","scale","skin")):
        raise ValueError("Apply node transforms before exporting")
    prim, = doc["meshes"][node["mesh"]]["primitives"]
    if prim.get("mode",4) != 4:
        raise ValueError("Expected indexed triangles")

    def array(index, components, formats):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        if (view["buffer"] or "sparse" in a or a["componentType"] not in formats
                or a["type"] != ("VEC3" if components == 3 else "SCALAR")):
            raise ValueError("Unsupported GLB accessor")
        dtype = np.dtype({5126:"<f4",5125:"<u4",5123:"<u2",5121:"u1"}[a["componentType"]])
        stride = view.get("byteStride", components*dtype.itemsize)
        start = view.get("byteOffset",0)
        data = blob[start:start+view["byteLength"]]
        if stride < components*dtype.itemsize or not 0 < a["count"] <= 6000000:
            raise ValueError("Invalid or excessive GLB geometry")
        return np.ndarray((a["count"],components), dtype, data, a.get("byteOffset",0),
                          strides=(stride,dtype.itemsize))
    vertices = array(prim["attributes"]["POSITION"],3,{5126})
    faces = array(prim["indices"],1,{5121,5123,5125}).reshape(-1,3)
    if not np.isfinite(vertices).all() or faces.max() >= len(vertices):
        raise ValueError("Bad GLB vertices or indices")
    return vertices, faces


def camera(vertices, yaw):
    # glTF is Y-up. At yaw 0 the camera is on +Z, looking down 30 degrees.
    x,y,z = vertices.T
    a = math.radians(yaw)
    c,s = math.cos(a),math.sin(a)
    return x*c-z*s, (x*s+z*c)*0.5-y*math.cos(math.pi/6)


def fit(vertices, mask, yaw=None):
    # Estimate pose on a small binary silhouette. The final depth pass uses
    # every triangle. Translation and uniform scale are shared by all axes.
    h,w = mask.shape
    ratio = 112/max(h,w)
    target = cv2.resize(mask.astype(np.uint8),(max(1,round(w*ratio)),max(1,round(h*ratio))),
                        interpolation=cv2.INTER_NEAREST)
    area = int(target.sum())
    if not area:
        raise ValueError("Empty reference mask")
    padded = np.pad(target,112)
    sample = vertices[::max(1,len(vertices)//40000)]
    kernel = np.ones((3,3),np.uint8)

    def score(angle, zoom):
        u,v = camera(sample,angle)
        left,top = u.min(),v.min()
        span = max(np.ptp(u),np.ptp(v))
        if span <= 0:
            raise ValueError("Collapsed mesh")
        scale = zoom / span
        x,y = ((u-left)*scale).astype(int), ((v-top)*scale).astype(int)
        model = np.zeros((y.max()+1,x.max()+1),np.uint8)
        model[y,x] = 1
        model = cv2.morphologyEx(model,cv2.MORPH_CLOSE,kernel)
        _, overlap, _, pos = cv2.minMaxLoc(cv2.matchTemplate(padded,model,cv2.TM_CCORR))
        iou = overlap / (area + float(model.sum()) - overlap)
        return iou, float(angle), zoom, float(scale/ratio), [(pos[0]-112-left*scale)/ratio,
                                                            (pos[1]-112-top*scale)/ratio]

    angles = [yaw] if yaw is not None else range(0,360,10)
    best = max(score(a,z) for a in angles for z in (90,108,126))
    angles = [yaw] if yaw is not None else range(int(best[1])-7,int(best[1])+8,2)
    best = max([best]+[score(a,z) for a in angles for z in range(best[2]-12,best[2]+13,4)])
    _,angle,_,scale,origin = best
    return angle%360,scale,[float(c) for c in origin]

def raster(vertices, faces, size, yaw, scale, origin, ground):
    """Pixel-centre barycentrics. On a fixed camera ray higher Y is nearer."""
    w,h = size
    u,v = camera(vertices,yaw)
    pts = np.column_stack((u*scale+origin[0]-0.5, v*scale+origin[1]-0.5,
                           (vertices[:,1]-ground)*scale))
    result = np.full(w*h,-np.inf,np.float32)
    # Only visit pixels within triangle boxes. Split large batches to bound
    # scratch storage even for a single triangle covering a 2048² canvas.
    for start in range(0,len(faces),32768):
        tri = pts[faces[start:start+32768]]
        lo = np.ceil(tri[:,:,:2].min(1)).clip([0,0],[w,h]).astype(int)
        hi = np.floor(tri[:,:,:2].max(1)).clip([-1,-1],[w-1,h-1]).astype(int)
        span = (hi-lo+1).clip(min=0)
        counts = span[:,0]*span[:,1]
        ends = np.cumsum(counts)
        if ends[-1] > 64000000:
            raise ValueError("Excessive projected triangle overlap")
        for i in range(0,ends[-1],262144):
            at = np.arange(i,min(i+262144,ends[-1]))
            idx = np.searchsorted(ends,at,side="right")
            dy,dx = np.divmod(at-(ends[idx]-counts[idx]),span[idx,0])
            x,y = lo[idx,0]+dx,lo[idx,1]+dy
            a,b,c = tri[idx].transpose(1,2,0)
            bx,by,bh = b-a
            cx,cy,ch = c-a
            den = bx*cy-by*cx
            valid = np.abs(den)>1e-8
            den[~valid] = 1
            s = ((x-a[0])*cy-(y-a[1])*cx)/den
            t = ((y-a[1])*bx-(x-a[0])*by)/den
            valid &= (s>=-1e-5)&(t>=-1e-5)&(s+t<=1.00001)
            z = a[2]+s*bh+t*ch
            np.maximum.at(result,(y*w+x)[valid],z[valid])
    return result.reshape(h,w)


def convert(raw, cfg, mask):
    vs,faces = mesh(raw)
    size = cfg["size"]
    ground = float(cfg.get("ground",np.percentile(vs[:,1],0.5)))
    trim = float(cfg.get("trim_floor",0))
    if all(key in cfg for key in ("origin","yaw","scale")):
        yaw,scale,origin = cfg["yaw"],cfg["scale"],cfg["origin"]
    elif mask is not None:
        visible = vs[vs[:,1] > ground+trim] if trim else vs
        yaw,scale,origin = fit(visible,mask,cfg.get("yaw"))
    else:
        yaw = cfg.get("yaw",315)
        x,y = camera(vs,yaw)
        scale = float(cfg.get("scale",min(size[0]/np.ptp(x),size[1]/np.ptp(y))))
        origin = [float((n-(a.max()+a.min())*scale)/2) for a,n in zip((x,y),size)]
    scale = float(cfg.get("scale",scale))
    origin = cfg.get("origin",origin)
    if not np.isfinite([scale,ground,*origin,yaw]).all() or scale <= 0:
        raise ValueError("Invalid camera")
    z = raster(vs,faces,size,yaw,scale,origin,ground)
    valid = np.isfinite(z)
    if trim:
        valid &= z > trim*scale
    info = dict(yaw=yaw,scale=scale,origin=origin,ground=ground)
    if mask is not None:
        info["iou"] = round(float((valid&mask).sum()/(valid|mask).sum()),3)
        valid &= mask
    return z,valid,info


if __name__ == "__main__":
    from shadow_inputs import run
    run(convert, True, __doc__)
