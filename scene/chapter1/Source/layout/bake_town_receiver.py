"""Build a version-matched contact map for the original 320px town export.

Run in Blender with -- followed by the read-only package's Assets directory.
Outputs always go to this checkout. Future exports write their own bounds.
"""
import json
import sys
import zlib
from pathlib import Path

import numpy as np
from mathutils.bvhtree import BVHTree

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "shared")]
import bake
import town_casters


def main(assets):
    source = assets / "nodes" / "town"
    destination = HERE.parents[1] / "Assets" / "town"
    destination.mkdir(exist_ok=True, parents=True)
    town_casters.configure(bake)
    config = (source / "stage.json").read_bytes()
    mesh = (source / "stage.mesh").read_bytes()
    height = source / "height.bin"
    points, faces = [], []
    for batch in json.loads(config)["batches"]:
        if "pivot" in batch or batch["material"] in bake.NOCAST:
            continue
        start, n, count = (batch[k] for k in ("offset", "vertices", "indices"))
        if min(start, n, count) < 0 or n > 65535 or start + 32*n + 2*count > len(mesh):
            raise ValueError("Invalid town mesh extent")
        vertices = np.frombuffer(mesh, "<f4", n*8, start).reshape(n, 8)
        indices = np.frombuffer(mesh, "<u2", count, start+32*n).reshape(-1, 3)
        if indices.max() >= n or not np.isfinite(vertices).all():
            raise ValueError("Invalid town triangle")
        # Convert Cocos metres to Blender east, north, up.
        xyz = vertices[:, [0, 2, 1]].copy()
        xyz[:, 1] *= -1
        faces.extend((indices.astype(np.int32) + len(points)).tolist())
        points.extend(xyz.tolist())
    if not height.is_file():
        raise FileNotFoundError(height)
    print("Static receivers and casters", len(faces), flush=True)
    tree = BVHTree.FromPolygons(points, faces, all_triangles=True)
    image = destination / "receiver_ao.png"
    stamp = dict(stage_crc32=zlib.crc32(config), mesh_crc32=zlib.crc32(mesh),
                 samples_crc32=zlib.crc32(height.read_bytes()[20:]),
                 walk_crc32=zlib.crc32((source / "walk.bin").read_bytes()[20:]),
                 floor_ao_rows="south_to_north")
    stamp["floor_ao_bounds"] = bake.floor_ao(tree, image, height)
    stamp["png_crc32"] = zlib.crc32(image.read_bytes())
    image.with_suffix(".json").write_bytes((json.dumps(stamp, indent=2) + "\n").encode())
    print(image, stamp, flush=True)


if __name__ == "__main__":
    main(Path(sys.argv[sys.argv.index("--")+1]).resolve())
