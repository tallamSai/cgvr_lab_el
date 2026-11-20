"""Measure the shipped Quaternius meshes in their glTF scene transforms. Python standard library."""
import json
import math
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
COMPONENT = {5121: "B", 5123: "H", 5125: "I", 5126: "f"}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def audit(path):
    model = json.loads(path.read_text())
    buffers = [(path.parent / b["uri"]).read_bytes() for b in model["buffers"]]

    def accessor(index):
        a = model["accessors"][index]
        v = model["bufferViews"][a["bufferView"]]
        layout = struct.Struct("<" + COMPONENT[a["componentType"]] * WIDTH[a["type"]])
        stride = v.get("byteStride", layout.size)
        start = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        return [layout.unpack_from(buffers[v["buffer"]], start + i * stride) for i in range(a["count"])]

    def transform(p, n):
        if "matrix" in n:
            m = n["matrix"]
            return [sum(m[4*j+i]*p[j] for j in range(3))+m[12+i] for i in range(3)]
        x, y, z, w = n.get("rotation", [0, 0, 0, 1])
        px, py, pz = (a*b for a,b in zip(p,n.get("scale",[1,1,1])))
        vx, vy, vz = 2*(y*pz-z*py), 2*(z*px-x*pz), 2*(x*py-y*px)
        rotated = [px+w*vx+y*vz-z*vy, py+w*vy+z*vx-x*vz, pz+w*vz+x*vy-y*vx]
        return [a+b for a,b in zip(rotated,n.get("translation",[0,0,0]))]

    positions = []
    triangles = tiny_uv = missing_uv = 0

    def visit(index, parents):
        nonlocal triangles, tiny_uv, missing_uv
        node = model["nodes"][index]
        transforms = [node, *parents]
        if "mesh" in node:
            for prim in model["meshes"][node["mesh"]]["primitives"]:
                assert prim.get("mode",4) == 4
                pos = accessor(prim["attributes"]["POSITION"])
                for p in pos:
                    for n in transforms:
                        p = transform(p,n)
                    positions.append(p)
                ids = [i[0] for i in accessor(prim["indices"])] if "indices" in prim else list(range(len(pos)))
                triangles += len(ids)//3
                if "TEXCOORD_0" not in prim["attributes"]:
                    missing_uv += len(ids)//3
                    continue
                uv = accessor(prim["attributes"]["TEXCOORD_0"])
                for i in range(0,len(ids),3):
                    a,b,c = (uv[k] for k in ids[i:i+3])
                    area2 = (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
                    assert math.isfinite(area2)
                    tiny_uv += abs(area2) < 1e-10
        for child in node.get("children",[]):
            visit(child,transforms)

    for node in model["scenes"][model.get("scene",0)]["nodes"]:
        visit(node,[])
    for image in model["images"]:
        assert (path.parent/image["uri"]).is_file()
    dimensions = [max(v)-min(v) for v in zip(*positions)]
    return triangles,dimensions,tiny_uv,missing_uv


if __name__ == "__main__":
    for item in sorted((ROOT/"assets/kit").rglob("*.gltf")):
        triangles, dimensions, tiny, missing = audit(item)
        extent = " x ".join(f"{v:.2f}" for v in dimensions)
        print(f"{item.stem}: {triangles:,} triangles, {extent} m, {tiny} collapsed UV triangles, {missing} without UV0")

