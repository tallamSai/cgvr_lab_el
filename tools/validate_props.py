"""Validate the actual GLB payloads and their placement contracts. Run from any directory."""
import argparse
from functools import lru_cache
import json
import math
from pathlib import Path
import re
import struct
import sys
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets"
PROPS = ASSETS / "props"
# Independent outside dimensions in metres (width, height, depth), including projecting hardware.
ENVELOPE = {
    "security_door": (2.93,2.94,.46), "cabinet": (1.12,1.04,.70), "locker": (.75,1.98,.78),
    "switch_panel": (1.36,.56,.27), "service_panel": (.84,.68,.14), "pedestal": (.80,1.30,.70),
    "generator": (1.62,1.11,.90), "energy_cell": (.22,.39,.22), "pass_key": (.15,.076,.020),
    "portal": (2.87,2.94,.74), "container": (1.14,.72,.74), "stabilizer": (.68,.206,.666),
    "bridge_bay": (4,1.48,4)
}
MODES = {"normal","wire","thermal","xray","depth"}

def require(test, message):
    if not test:
        raise ValueError(message)

def load_json(path):
    return json.loads(path.read_text(encoding="utf8"))

def visibility(fields):
    exclusive = ["wireOnly","xrayHidden","depthOnly"]
    for name in exclusive+["xrayTransparent","xrayReveal"]:
        require(isinstance(fields.get(name,False),bool), f"{name} must be boolean")
    modes=set(fields.get("visibleIn",MODES))
    require(modes and modes<=MODES, "invalid visibility mask")
    require(sum(bool(fields.get(k)) for k in exclusive)<=1,"conflicting view flags")
    require(math.isfinite(fields.get("temperature",18)), "temperature")
    for k,v in fields.get("interactable",{}).items():
        require(k in MODES and isinstance(v,bool),"invalid interaction policy")

def validate_modes(name, item, parts):
    visibility(item)
    for part in parts.values():
        visibility({**item,**part})
    for control in item.get("controls",[]):
        visibility(control)
        require(np.isfinite(control["point"]).all(),"invalid activation point")
        require(control.get("part",next(iter(parts))) in parts,"unknown control part")
    if name=="energy_cell":
        require(set(item["visibleIn"])=={"thermal","xray"} and item["xrayReveal"],"cell reveal")
    elif name=="pass_key":
        require(item["xrayHidden"],"key visibility")
    elif name=="stabilizer":
        require(item["wireOnly"],"receiver visibility")
    elif name=="service_panel":
        require(parts["service contact"]["wireOnly"],"wire button")
    elif name=="container":
        require(parts["depth access"]["depthOnly"],"depth button")
    elif name=="switch_panel":
        require([parts[f"switch{i}"]["temperature"] for i in (1,2,3)]==[35,55,80],"switch temperatures")
        require([c["order"] for c in item["controls"]]==[1,2,3],"switch order")

@lru_cache(None)
def texture(path,vk_format):
    require(path.is_file(),f"glTF texture missing: {path}")
    with path.with_suffix(".ktx2").open("rb") as f: head=f.read(80)
    require(head[:12]==bytes.fromhex("ab4b5458203230bb0d0a1a0a"),"KTX2 signature")
    require(struct.unpack_from("<IIII",head,12)==(vk_format,1,1024,1024),f"BC format/size: {path}")
    require(struct.unpack_from("<I",head,40)[0]==11,f"mip chain: {path}")

def check_glb(path,parts):
    data=path.read_bytes()
    require(struct.unpack_from("<4sII",data)==(b"glTF",2,len(data)),"GLB header")
    length,kind=struct.unpack_from("<I4s",data,12)
    require(kind==b"JSON","missing GLB JSON")
    g=json.loads(data[20:20+length])
    length_bin,kind=struct.unpack_from("<I4s",data,20+length)
    start=28+length
    require(kind==b"BIN\0" and len(data)==start+length_bin,"bad binary chunk")
    def accessor(index):
        a=g["accessors"][index]; view=g["bufferViews"][a["bufferView"]]
        require(a["componentType"]==5126 and a["type"] in ("VEC2","VEC3"),"vertex format")
        cols=int(a["type"][-1]); count=a["count"]*cols;offset=a.get("byteOffset",0)
        require(offset+count*4<=view["byteLength"],"accessor bounds")
        arr=np.frombuffer(data,dtype="<f4",count=count,offset=start+view.get("byteOffset",0)+offset).reshape(-1,cols)
        require(np.isfinite(arr).all(),"nonfinite vertex")
        return arr
    def check_map(binding,fmt):
        tex=g["textures"][binding["index"]]
        texture(PROPS/g["images"][tex["source"]]["uri"],fmt)
    for m in g["materials"]:
        pbr=m["pbrMetallicRoughness"]
        check_map(pbr["baseColorTexture"],146)
        if m["name"]!="nameplate":
            check_map(pbr["metallicRoughnessTexture"],145); check_map(m["normalTexture"],141)
    vertices=[];triangles=0
    for n in g["nodes"]:
        pivot=parts[n["name"]]["pivot"]
        require(np.allclose(n["translation"],pivot),"mesh/joint pivot mismatch")
        for p in g["meshes"][n["mesh"]]["primitives"]:
            require(p.get("mode",4)==4 and "indices" not in p,"expected triangle soup")
            a=p["attributes"];v=accessor(a["POSITION"]);uv=accessor(a["TEXCOORD_0"]);norm=accessor(a["NORMAL"])
            require(len(v)%3==0 and len(v)==len(uv)==len(norm),"incomplete triangle")
            tri=v.reshape(-1,3,3)
            require((np.linalg.norm(np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0]),axis=1)>1e-11).all(),"degenerate face")
            t=uv.reshape(-1,3,2);a=t[:,1]-t[:,0];b=t[:,2]-t[:,0]
            require(np.abs(uv).max()<10 and (np.abs(a[:,0]*b[:,1]-a[:,1]*b[:,0])>1e-11).all(),"invalid tiling UV")
            require(np.allclose(np.linalg.norm(norm,axis=1),1,atol=.002),"normal length")
            vertices.append(v+pivot);triangles+=len(tri)
    verts=np.concatenate(vertices)
    return triangles,verts.min(0),verts.max(0)

def validate(name,placements):
    spec=load_json(PROPS/(name+".json"));parts=spec["parts"]
    require(spec["id"]==name and spec["units"]=="metres","identity or units")
    require(len(placements)==(3 if name=="cabinet" else 1),"placement count")
    for i in placements:
        validate_modes(name,i,parts)
    counts=[]
    for lod in range(3):
        count,lo,hi=check_glb(PROPS/f"{name}.{lod}.glb",parts)
        counts.append(count)
        require(np.allclose(hi-lo,ENVELOPE[name],rtol=.18,atol=.011),f"scale at LOD{lod}: {hi-lo}")
        require((lo[[0,2]]<=0).all() and (hi[[0,2]]>=0).all(),"root outside footprint")
        datum=hi[1] if name=="bridge_bay" else lo[1]
        require(abs(datum)<.03,"vertical datum")
    require(counts==spec["triangles"] and counts[0]>counts[1]>counts[2]>0,"LOD counts or ordering")
    require(counts[0]<(15000 if name in {"generator","portal","bridge_bay"} else 6000),"triangle budget")
    require(spec["colliders"],"missing collider")
    for c in spec["colliders"]:
        require(c["part"] in parts and np.isfinite(c["center"]).all(),"collider origin")
        if "points" in c:
            pts=np.array(c["points"])
            require(np.isfinite(pts).all() and np.linalg.matrix_rank(pts-pts[0])==3,"degenerate hull")
        else:
            size=np.array(c["size"]);require(size.shape==(3,) and np.isfinite(size).all() and (size>0).all(),"box size")
    for k,d in parts.items():
        if "drive" in d:
            require(any(c["part"]==k for c in spec["colliders"]) or name=="switch_panel","hinge collider")
    return counts

def kit_triangles(item):
    g=load_json(ASSETS/item["file"])
    # Scene roots may reference the same mesh more than once.
    def node(i):
        n=g["nodes"][i];total=0
        if "mesh" in n:
            for p in g["meshes"][n["mesh"]]["primitives"]:
                require(p.get("mode",4)==4,"unexpected kit topology")
                total+=g["accessors"][p.get("indices",p["attributes"]["POSITION"])]["count"]//3
        return total+sum(node(k) for k in n.get("children",[]))
    return sum(node(i) for i in g["scenes"][g.get("scene",0)]["nodes"])*(1+sum(not i.get("devOnly",False) for i in item.get("instances",[])))

def check_sheets():
    from PIL import Image
    exclusive={"pass_key":{3,5},"energy_cell":{2,3,5},"stabilizer":{1,5}}
    for name in ENVELOPE:
        image=np.asarray(Image.open(ROOT/"screenshots/props"/(name+".png")).convert("RGB")).astype(np.int16)
        height,width=image.shape[:2]; require(width%3==0 and height%2==0,"sheet layout")
        width//=3;height//=2
        for i in range(6):
            x=i%3*width;y=i//3*height
            tile=image[y:y+height-24,x:x+width]
            foreground=np.max(np.abs(tile-tile[0,0]),axis=2)>12
            expected=i in exclusive.get(name,range(6))
            require((np.count_nonzero(foreground)>300)==expected,f"{name}: visibility in tile {i}")
    print("PASS 13 rendered contact sheets, including all exclusive mode masks")

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sheets",action="store_true",help="also check mode coverage in exported contact sheets")
    args=parser.parse_args()
    level=load_json(ASSETS/"levels/foundation.json");fail=False;total=0
    require(set(i["id"] for i in level["props"])==set(ENVELOPE),"prop inventory")
    for name in ENVELOPE:
        try:
            placements=[i for i in level["props"] if i["id"]==name]
            counts=validate(name,placements);total+=len(placements)*counts[0]
            print(f"PASS {name:14} LOD0/1/2 "+"/".join(map(str,counts)))
        except (ValueError,KeyError,IndexError,OSError,struct.error) as err:
            print(f"FAIL {name}: {err}"); fail=True
    if fail:return 1
    kit=sum(kit_triangles(i) for i in level["models"])
    cells=int(re.search(r"int cells = (\d+)",(ROOT/"src/Geometry/MorphMesh.hpp").read_text()).group(1))
    dynamic=12*cells*cells*(sum(not i.get("devOnly",False) for i in level["manipulables"])+len(level["sockets"]))
    room=total+kit+dynamic+2*len(level["strips"])
    asset_bytes=sum(p.stat().st_size for p in ASSETS.rglob("*") if p.is_file())
    require(room<40000 and asset_bytes<1500000000,f"room/assets over budget: {room}, {asset_bytes}")
    print(f"PASS room {room} triangles, including {total} placed prop triangles at LOD0, {kit} kit, {dynamic} editables/ghosts, strips. Assets {asset_bytes} bytes.")
    if args.sheets:check_sheets()
    return 0

if __name__=="__main__":
    sys.exit(main())
