# SPDX-License-Identifier: GPL-3.0-or-later
"""Asset-free tests for both offline depth importers."""
import io
from pathlib import Path
import struct
import tempfile
import unittest

import numpy as np
from PIL import Image

from build_shadow_depth import anchor, write_atlas
from export_ai_depth import convert, COS
from export_model_depth import raster
from shadow_inputs import predictions


class ShadowDepthTests(unittest.TestCase):
    def test_atlas(self):
        self.assertEqual(anchor({"kind":"shp_canvas","size_px":[9,13]}),(-4,-6))
        self.assertEqual(anchor({"kind":"rendered_sprite_crop","size_px":[9,13],
                                 "map_anchor_offset_px":[-4,-6]}),(-4,-21))
        with tempfile.TemporaryDirectory() as td:
            out = Path(td)/"YRDepth.bin"
            write_atlas(out,{"Z":((0,0,1,1),b"Z"),"A":((-1,-2,2,1),b"AB")})
            baseline = out.read_bytes()
            self.assertEqual(baseline[:8],b"YRD1\x02\0\0\0")
            self.assertEqual(struct.unpack_from("<hhHHI",baseline,24),(-1,-2,2,1,64))
            self.assertEqual(baseline[64:],b"ABZ")
            with self.assertRaises(ValueError):
                write_atlas(out,{"GACNST":((0,0,1,2),b"")})
            self.assertEqual(out.read_bytes(),baseline)

    def test_orthographic_occlusion(self):
        # Two coplanar triangles at each height. The upper square is
        # displaced in world Z to cover the same screen pixels as the lower.
        vertices = np.array([(u,h,2*(v+COS*h)) for h in (0,3)
                             for u,v in ((0,0),(3,0),(3,3),(0,3))])
        faces = np.array([[0,1,2],[0,2,3],[4,5,6],[4,6,7]])
        for order in (faces,faces[::-1]):
            z = raster(vertices,order,(4,4),0,1,(0,0),0)
            np.testing.assert_allclose(z[:3,:3],3)
            self.assertTrue(np.isneginf(z[3,:]).all() and np.isneginf(z[:,3]).all())

    def test_ai(self):
        data = np.tile(np.array([0,1,32768,65535],np.uint16),(16,1))
        buf = io.BytesIO()
        Image.fromarray(data).save(buf,"PNG")
        cfg = {"size":[4,16],"depth_span":40,"ground_intercept":24}
        z,valid,_ = convert(buf.getvalue(),cfg,None)
        self.assertFalse(valid[:,0].any())
        self.assertAlmostEqual(z[0,3]-z[0,1],20)
        self.assertAlmostEqual(z[0,1]-z[1,1],COS)
        other,_,_ = convert(buf.getvalue(),dict(cfg,invert=True),None)
        np.testing.assert_allclose(z[:,1:],other[:,3:0:-1])
        ref = np.where(valid,np.rint(z)+1,0).astype(np.uint8).tobytes()
        result,_,meta = convert(buf.getvalue(),{"size":[4,16],"reference_plane":ref},valid)
        self.assertEqual(meta["calibration"],"reference")
        np.testing.assert_allclose(z[valid],result[valid],atol=0.5)
        with self.assertRaises(ValueError):
            convert(buf.getvalue(),{"size":[4,15]},None)

    def test_local_names(self):
        with tempfile.TemporaryDirectory() as td:
            for name in ["GACNST-source.png.depth.png","兵营.png.depth.png","ignored.png"]:
                (Path(td)/name).touch()
            self.assertEqual([k for k,_ in predictions(Path(td))],["GACNST","兵营"])


if __name__ == "__main__":
    unittest.main()
