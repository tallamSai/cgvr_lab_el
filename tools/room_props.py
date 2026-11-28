"""Author lab hardware in metres. Run with a prop id or 'all' to reproduce its GLBs."""
from collections import defaultdict
from pathlib import Path
import argparse
import json
import math
import struct
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'assets/props'
PALETTE = {
    'enamel': ([.53,.60,.57],.44,.49), 'petrol': ([.075,.23,.24],.53,.43),
    'rubber': ([.045,.054,.055],.02,.77), 'steel': ([.65,.69,.67],.88,.33),
    'bronze': ([.75,.41,.12],.78,.39), 'oxide': ([.55,.13,.055],.4,.52),
    'ink': ([.072,.085,.09],.58,.46), 'amber': ([.94,.37,.035],.33,.39),
    'red': ([.90,.025,.012],.12,.28), 'green': ([.04,.89,.38],.1,.25),
    'ice': ([.04,.70,.87],.13,.22), 'ceramic': ([.87,.81,.65],.12,.46)
}
EMISSION = {'red':[1,.008,.003],'green':[.015,1,.13],'ice':[.015,.66,1]}
# Each enamel identification plate occupies a guttered island on one shared 1K sheet.
PLATES = [
    ('TRANSFER','AIRLOCK   /   D-03'), ('ARCHIVE','SPECIMEN   /   A-12'),
    ('EQUIPMENT','LOCKER   /   L-07'), ('THERMAL','INTERLOCK   /   T-03'),
    ('SERVICE','ACCESS   /   S-12'), ('METROLOGY','CALIBRATION   /   G-04'),
    ('INDUCTION','POWER UNIT   /   R-09'), ('FIELD CELL','STORAGE   /   C-18'),
    ('TRANSIT','APERTURE   /   P-02'), ('SEALED','CONTAINMENT   /   C-03'),
    ('PHASE','STABILIZER   /   S-08'), ('CAUTION','SERVICE VOID   /   B-02')]
def plate_atlas():
    from PIL import Image, ImageDraw
    atlas=Image.new('RGB',(1024,1024),(31,45,47))
    font=Image.open(ROOT/'assets/ui/edit-font.png').convert('L')
    cw,ch=font.width//16,font.height//6
    def lettering(x,y,word,scale,ink):
        for char in word:
            i=ord(char)-32;l=(i%16)*cw;t=(i//16)*ch
            glyph=font.crop((l,t,l+cw,t+ch)).resize((cw*scale,ch*scale),Image.Resampling.NEAREST)
            atlas.paste(ink,(x,y,x+cw*scale,y+ch*scale),glyph)
            x+=cw*scale
    pen=ImageDraw.Draw(atlas)
    for i,(name,serial) in enumerate(PLATES):
        x=i%2*512;y=i//2*128
        pen.rounded_rectangle((x+8,y+8,x+503,y+119),radius=6,fill=(205,206,184),outline=(90,102,99),width=4)
        pen.rectangle((x+20,y+20,x+34,y+106),fill=(182,82,42))
        lettering(x+50,y+19,name,3,(27,47,50));lettering(x+53,y+82,serial,1,(52,62,62))
        for j in range(14):
            width=1+(i+j*3)%4
            pen.rectangle((x+398+j*6,y+82,x+398+j*6+width,y+99),fill=(51,66,62))
    atlas.save(OUT/'nameplates.png')

def liner_textures():
    """Bake recess patina into a shared liner. The exposed centre retains the measured steel grain."""
    from PIL import Image
    steel=ROOT/'assets/surfaces/Metal009'
    color=np.array(Image.open(steel/'Metal009_Color.jpg').convert('RGB'),dtype=float)
    orm=np.array(Image.open(steel/'Metal009_ORM.png').convert('RGB'),dtype=float)/255
    y,x=np.mgrid[:1024,:1024]/1023
    rng=np.random.default_rng(314)
    coarse=Image.fromarray(rng.integers(0,256,(48,48),dtype='uint8')).resize((1024,1024),Image.Resampling.BICUBIC)
    grain=np.asarray(coarse,dtype=float)/255
    edge=np.minimum(np.minimum(x,1-x),np.minimum(y,1-y))
    film=np.exp(-edge*(15+20*grain))*(.22+.54*grain)
    color=color*(1-.39*film[:,:,None])+film[:,:,None]*[14,10,5]
    orm[:,:,0]*=1-.48*film
    orm[:,:,1]=np.clip(.33+.49*orm[:,:,1]+.32*film,0,1)
    orm[:,:,2]*=1-.65*film
    Image.fromarray(color.clip(0,255).astype('uint8')).save(OUT/'liner_Color.png')
    Image.fromarray((orm*255).astype('uint8')).save(OUT/'liner_ORM.png')

RECIPES={}
def recipe(f):
    RECIPES[f.__name__]=f
    return f
class Model:
    def __init__(self,lod):
        self.lod=lod
        self.parts=defaultdict(lambda:defaultdict(list))
        self.groups={}
        self.colliders=[]
        self.group('housing')
    def group(self,name,pivot=(0,0,0),**metadata):
        self.current=name
        self.groups[name]=dict(pivot=list(pivot),**metadata)
    def collider(self,c,s,group=None):
        self.colliders.append(dict(center=c,size=s,part=group or self.current))
    def face(self,pts,mat):
        pts=np.array(pts,float)
        n=np.cross(pts[1]-pts[0],pts[2]-pts[0]);length=np.linalg.norm(n)
        if length<1e-10:return
        n/=length
        drop=np.argmax(abs(n));axes=[i for i in range(3) if i!=drop]
        # World-space metre projection preserves grain scale across the sheet bends.
        uv=pts[:,axes]*1.43+[.137,.281]
        if n[drop]<0:uv[:,0]*=-1
        dst=self.parts[self.current][mat]
        for i in range(1,len(pts)-1):
            for k in (0,i,i+1):dst.append([*pts[k],*n,*uv[k]])
    def plate_id(self,c,width,number,top=False):
        if self.lod==2:return
        h=width*.224
        u=(number%2*512+9)/1024;v=(number//2*128+9)/1024
        for k in (0,1,2,0,2,3):
            x,t=[(-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5)][k]
            pos=np.asarray(c)+([x*width,0,-t*h] if top else [x*width,t*h,0])
            self.parts[self.current]['nameplate'].append([*pos,*([0,1,0] if top else [0,0,1]),
                u+(x+.5)*494/1024,v+(.5-t)*110/1024])
    def box(self,c,s,mat='enamel',b=.005,solid=False,detail=2,liner=None):
        if solid:self.collider(c,s)
        if self.lod>detail:return
        x,y,z=np.array(s)*.5;b=min(b,x*.4,y*.4,z*.4)
        ext=np.array([x,y,z]);center=np.asarray(c)
        # A clipped cube uses 6 face quads, 12 bevel quads and 8 corner triangles.
        # Share each geometric corner between its three planes rather than adding
        # another rectangular ring to every UV island.
        def polygon(points,color):
            a=np.asarray(points)
            n=np.cross(a[1]-a[0],a[2]-a[0])
            self.face((a if np.dot(n,a.mean(0))>0 else a[::-1])+center,color)
        for k in range(3):
            u,v=(k+1)%3,(k+2)%3
            for sign in (-1,1):
                points=[]
                for su,sv in [(-1,-1),(1,-1),(1,1),(-1,1)]:
                    q=np.zeros(3);q[k]=sign*ext[k];q[u]=su*(ext[u]-b);q[v]=sv*(ext[v]-b)
                    if self.lod==2:q[u]=su*ext[u];q[v]=sv*ext[v]
                    points.append(q)
                if liner==(k,sign):
                    first=len(self.parts[self.current]['liner'])
                    polygon(points,'liner')
                    for vert in self.parts[self.current]['liner'][first:]:
                        vert[6:]=[.5+(vert[u]-center[u])/(2*ext[u]),.5+(vert[v]-center[v])/(2*ext[v])]
                else:polygon(points,mat)
        if self.lod==2:return
        edge=mat if mat in ('rubber','ice','red','green','ceramic') else mat+'_lip'
        for k in range(3):
            u,v=(k+1)%3,(k+2)%3
            for su in (-1,1):
                for sv in (-1,1):
                    points=[]
                    for sk,at_u in [(-1,True),(1,True),(1,False),(-1,False)]:
                        q=np.zeros(3);q[k]=sk*(ext[k]-b);q[u]=su*(ext[u]-(0 if at_u else b));q[v]=sv*(ext[v]-(b if at_u else 0))
                        points.append(q)
                    polygon(points,edge)
        for sx in (-1,1):
            for sy in (-1,1):
                for sz in (-1,1):
                    polygon([(ext-b+np.eye(3)[k]*b)*[sx,sy,sz] for k in range(3)],edge)
    def plate(self,c,poly,thick,mat,b=.005):
        poly=np.asarray(poly,float);edges=np.roll(poly,-1,axis=0)-poly
        edges/=np.linalg.norm(edges,axis=1)[:,None];inside=np.stack([-edges[:,1],edges[:,0]],axis=1)
        prev=np.roll(inside,1,axis=0)
        inset=poly+b*(inside+prev)/(1+(inside*prev).sum(axis=1))[:,None]
        rings=[(inset,-thick*.5),(poly,-thick*.5+b),(poly,thick*.5-b),(inset,thick*.5)]
        if self.lod==2:rings=[(poly,-thick*.5),(poly,thick*.5)]
        p=[np.column_stack((ring,np.full(len(ring),z)))+c for ring,z in rings]
        self.face(p[0][::-1],mat);self.face(p[-1],mat)
        for j in range(len(p)-1):
            for i in range(len(poly)):
                k=(i+1)%len(poly)
                self.face([p[j][i],p[j][k],p[j+1][k],p[j+1][i]],mat)
    def turn(self,c,profile,mat='steel',axis='y',sides=24,detail=2):
        """Closed surface of revolution, profile runs up the outside and back down the bore."""
        if self.lod>detail:return
        segments=max(6,round(sides*(.72 if max(r for r,_ in profile)<.35 else 1))//(1<<self.lod))
        def point(i,r,z):
            t=math.tau*i/segments;a=r*math.cos(t);b=r*math.sin(t)
            return np.asarray(c)+{'y':(a,z,-b),'z':(a,b,z),'x':(z,a,b)}[axis]
        for k,(ra,za) in enumerate(profile):
            rb,zb=profile[(k+1)%len(profile)]
            for i in range(segments):
                face=[point(i,ra,za),point(i+1,ra,za),point(i+1,rb,zb),point(i,rb,zb)]
                if ra==0:face.pop(0)
                if rb==0:face.pop(-1)
                if len(face)>2:
                    before=len(self.parts[self.current][mat]);self.face(face,mat)
                    idx={'x':0,'y':1,'z':2}[axis]
                    for vert in self.parts[self.current][mat][before:]:
                        n=np.array(vert[3:6]);radial=np.asarray(vert[:3])-c;radial[idx]=0
                        radius=np.linalg.norm(radial)
                        if radius>1e-8:
                            axial=n[idx];sgn=1 if n@radial>=0 else -1
                            n=radial*(sgn*math.sqrt(max(0,1-axial*axial))/radius);n[idx]=axial
                            vert[3:6]=n.tolist()
    def ring(self,c,r,inner,height,mat='steel',axis='y',sides=24,detail=2):
        b=min(.005,height*.22,(r-inner)*.22);h=height*.5
        profile=[(r-b,-h),(r,-h+b),(r,h-b),(r-b,h)]
        if inner:profile += [(inner+b,h),(inner,h-b),(inner,-h+b),(inner+b,-h)]
        else:profile += [(0,h),(0,-h)]
        self.turn(c,profile,mat,axis,sides,detail)
    def bolts(self,c,dx,dy):
        for x in (-dx,dx):
            for y in (-dy,dy):self.ring([c[0]+x,c[1]+y,c[2]],.012,.004,.009,'steel','z',8,0)
    def vent(self,c,width,count,spacing):
        self.box(c,[width+.04,count*spacing+.035,.022],'rubber')
        for i in range(count):
            self.box([c[0],c[1]+(i-(count-1)/2)*spacing,c[2]+.019],[width,.014,.031],'steel',detail=1)
    def handle(self,c,length):
        for dy in [-length/2,length/2]:self.box([c[0],c[1]+dy,c[2]+.025],[.035,.035,.060],'steel')
        self.box([c[0],c[1],c[2]+.058],[.038,length+.035,.038],'rubber')

def write_glb(name,m):
    buf=bytearray();views=[];acc=[];meshes=[];nodes=[]
    used=list(dict.fromkeys(mat for part in m.parts.values() for mat in part))
    surfaces=['Metal009_Color.jpg','Metal009_NormalGL.jpg','Metal009_ORM.png']
    def accessor(array):
        array=np.array(array,'<f4');start=len(buf);buf.extend(array.tobytes())
        views.append(dict(buffer=0,byteOffset=start,byteLength=array.nbytes,target=34962))
        acc.append(dict(bufferView=len(views)-1,componentType=5126,count=len(array),
                        type='VEC'+str(array.shape[1]),min=array.min(axis=0).tolist(),max=array.max(axis=0).tolist()))
        return len(acc)-1
    for part,mats in m.parts.items():
        pivot=m.groups[part]['pivot'];prims=[]
        for mat,verts in mats.items():
            v=np.array(verts);v[:,:3]-=pivot
            prims.append(dict(attributes=dict(POSITION=accessor(v[:,:3]),NORMAL=accessor(v[:,3:6]),
                             TEXCOORD_0=accessor(v[:,6:])),material=used.index(mat)))
        nodes.append(dict(name=part,mesh=len(meshes),translation=pivot));meshes.append(dict(primitives=prims))
    materials=[]
    for mat in used:
        if mat=='liner':
            materials.append(dict(name=mat,pbrMetallicRoughness=dict(baseColorFactor=[.51,.53,.48,1],
                metallicFactor=.71,roughnessFactor=.89,baseColorTexture={'index':4},metallicRoughnessTexture={'index':5}),
                normalTexture={'index':1,'scale':.17},occlusionTexture={'index':5}))
            continue
        if mat=='nameplate':
            materials.append(dict(name=mat,pbrMetallicRoughness=dict(metallicFactor=.24,roughnessFactor=.53,baseColorTexture={'index':3})))
            continue
        color,metal,rough=PALETTE[mat.removesuffix('_lip')]
        if mat.endswith('_lip'):
            color=[min(1,x*.86+.105) for x in color];metal=min(1,metal+.14);rough*=.81
        materials.append(dict(name=mat,pbrMetallicRoughness=dict(baseColorFactor=color+[1],
            metallicFactor=metal,roughnessFactor=rough,baseColorTexture={'index':0},metallicRoughnessTexture={'index':2}),
            normalTexture=dict(index=1,scale=.21),occlusionTexture=dict(index=2,strength=.52),emissiveFactor=EMISSION.get(mat,[0,0,0])))
    g=dict(asset=dict(version='2.0',generator='Reality Shift workshop'),scene=0,scenes=[dict(nodes=list(range(len(nodes))))],
        nodes=nodes,meshes=meshes,materials=materials,images=[dict(uri='../surfaces/Metal009/'+v) for v in surfaces]+[dict(uri=i) for i in ['nameplates.png','liner_Color.png','liner_ORM.png']],
        textures=[dict(source=i) for i in range(6)],buffers=[dict(byteLength=len(buf))],bufferViews=views,accessors=acc)
    bindings=[]
    for material in materials:
        bindings.extend(value for key,value in material.items() if key.endswith('Texture'))
        bindings.extend(value for key,value in material['pbrMetallicRoughness'].items() if key.endswith('Texture'))
    ids=sorted({b['index'] for b in bindings})
    g['images']=[g['images'][i] for i in ids]
    g['textures']=[dict(source=i) for i in range(len(ids))]
    for binding in bindings:binding['index']=ids.index(binding['index'])
    j=json.dumps(g,separators=(',',':')).encode();j+=b' '*(-len(j)%4)
    data=struct.pack('<4sII',b'glTF',2,28+len(j)+len(buf))+struct.pack('<I4s',len(j),b'JSON')+j+struct.pack('<I4s',len(buf),b'BIN\0')+buf
    (OUT/f'{name}.{m.lod}.glb').write_bytes(data)
    return sum(len(v)//3 for group in m.parts.values() for v in group.values())

def build(name):
    OUT.mkdir(exist_ok=True)
    counts=[]
    for lod in range(3):
        m=Model(lod);RECIPES[name](m);counts.append(write_glb(name,m))
        if lod==0:
            detail=m
    desc=dict(id=name,units='metres',parts=detail.groups,colliders=detail.colliders,triangles=counts)
    (OUT/f'{name}.json').write_text(json.dumps(desc,indent=2)+'\n')
    print(name,*counts)

@recipe
def security_door(m):
    for x in [-1.35,1.35]:
        m.box([x,1.47,0],[.23,2.94,.36],'petrol',solid=True)
        m.box([x,1.48,.187],[.125,2.55,.025],'steel')
    m.box([0,2.83,0],[2.52,.22,.36],'petrol',solid=True)
    m.group('leaf',[-1.232,0,.09],drive='door_open',angle=0,slide=[-2.54,0,0])
    m.box([0,1.36,.025],[2.46,2.70,.13],'enamel',solid=True)
    for side in [-1,1]:
        m.box([0,.48,side*.083+.025],[2.27,.76,.032],'ink')
        m.box([-.35,1.66,side*.09+.025],[1.49,1.39,.036],'petrol')
        m.box([-.35,1.94,side*.116+.025],[1.21,.075,.022],'ceramic',detail=1)
    m.plate_id([-.35,1.94,.153],.81,0)
    for y in [.38,1.35,2.31]:m.ring([-1.23,y,.095],.042,0,.19,'steel','y',12)
    m.group('reader')
    m.box([1.36,1.27,.22],[.218,.41,.094],'ink')
    for x in [-.05,0,.05]:
        for y in [-.065,0,.065]:m.box([1.36+x,1.24+y,.273],[.035,.04,.013],'ceramic',detail=1)
    m.ring([1.36,1.12,.276],.027,.009,.015,'bronze','z',12)
    m.group('locked',signal='door_open',when=False)
    m.box([1.36,1.421,.273],[.132,.033,.013],'red')
    m.group('unlocked',signal='door_open',when=True)
    m.box([1.36,1.421,.273],[.132,.033,.013],'green')

@recipe
def cabinet(m):
    w,h,d=1.1,1.04,.56
    for x in [-.533,.533]:m.box([x,.55,0],[.034,.98,d],'enamel',solid=True)
    m.box([0,.55,-.265],[1.05,.98,.03],'petrol',solid=True,liner=(2,1))
    m.box([0,.08,0],[1.07,.14,.52],'ink',solid=True)
    m.box([0,1.025,0],[1.12,.05,.58],'enamel',solid=True)
    for y in [.16,.53,.79]:
        m.box([0,y,-.012],[1.04,.024,.51],'steel',solid=True,liner=(1,1))
        m.box([0,y+.015,.235],[1.02,.033,.025],'petrol',detail=1)
    m.group('leaf',[-.53,.12,.284],drive='@open',angle=-108,xrayTransparent=True)
    m.box([0,.576,.29],[1.056,.886,.035],'enamel',solid=True)
    m.box([0,.584,.311],[.918,.738,.013],'petrol')
    m.handle([.428,.59,.326],.21)
    for y in [.27,.89]:m.ring([-.533,y,.29],.022,0,.102,'steel','y',10)
    m.box([-.30,.85,.324],[.25,.066,.013],'steel')
    m.box([-.33,.85,.334],[.14,.015,.01],'ink',detail=1)
    m.plate_id([-.30,.85,.341],.245,1)
    m.bolts([0,.584,.326],.422,.334)

@recipe
def locker(m):
    m.group('housing',xrayTransparent=True)
    for x in [-.359,.359]:m.box([x,1.01,0],[.032,1.98,.65],'petrol',solid=True)
    m.box([0,1.01,-.312],[.69,1.96,.026],'enamel',solid=True,liner=(2,1))
    for y in [.09,1.21,1.98]:m.box([0,y,0],[.69,.034,.62],'steel',solid=True,liner=(1,1))
    m.ring([0,1.75,-.04],.015,0,.68,'bronze','x',12)
    m.group('leaf',[-.351,.06,.33],drive='@open',angle=-105,xrayTransparent=True)
    m.box([0,1.02,.33],[.70,1.89,.032],'enamel',solid=True)
    m.plate_id([-.08,1.46,.349],.36,2)
    m.vent([0,1.78,.355],.42,5,.043)
    m.vent([0,.31,.355],.42,3,.046)
    m.box([.248,1.09,.36],[.127,.31,.025],'ink')
    m.handle([.249,1.09,.381],.18)
    m.ring([.248,.89,.362],.032,.009,.024,'bronze','z',12)
    for y in [.23,1.70]:m.ring([-.352,y,.332],.024,0,.13,'steel','y',12)

@recipe
def switch_panel(m):
    m.box([0,.28,0],[1.36,.56,.12],'petrol',solid=True)
    m.box([0,.28,.069],[1.28,.49,.024],'steel')
    m.plate_id([0,.515,.083],.315,3)
    m.bolts([0,.28,.089],.596,.205)
    for i,x in enumerate([-.41,0,.41],1):
        m.box([x,.275,.097],[.30,.336,.039],'ink')
        m.group('switch'+str(i),[x,.245,.14],drive='@s'+str(i),angle=-27,axis=[1,0,0],temperature=[35,55,80][i-1],interactable={'thermal':True})
        m.ring([x,.245,.14],.057,0,.19,'steel','x',12)
        m.box([x,.30,.169],[.08,.145,.058],'rubber')
        m.box([x,.367,.17],[.176,.059,.081],['ceramic','amber','oxide'][i-1])
        m.group('lamp'+str(i),signal='@s'+str(i),when=True)
        m.box([x,.46,.092],[.12,.023,.013],'green')
        m.group('housing')

    m.group('fault',signal='@fault',when=True,temperature=82)
    m.box([.563,.46,.085],[.085,.03,.014],'red')

@recipe
def service_panel(m):
    m.box([0,.34,0],[.84,.68,.080],'ink',solid=True)
    m.box([0,.34,.047],[.806,.644,.027],'enamel')
    for y in [.12,.55]:m.box([-.08,y,.066],[.50,.017,.013],'petrol',detail=1)
    m.plate_id([-.08,.44,.062],.33,4)
    m.bolts([0,.34,.066],.353,.27)
    m.group('service contact',wireOnly=True,interactable={'wire':True})
    m.ring([.17,.33,.071],.078,.044,.024,'steel','z',24)
    m.ring([.17,.33,.091],.041,0,.026,'amber','z',16)

@recipe
def pedestal(m):
    m.box([0,.07,0],[.80,.14,.70],'ink',solid=True)
    m.box([0,.18,0],[.59,.08,.50],'steel',solid=True)
    m.box([0,.70,0],[.40,1.02,.36],'petrol',solid=True)
    m.box([0,.71,.191],[.17,.84,.031],'rubber')
    for y in [.37,.51,.65,.79,.93]:m.box([0,y,.21],[.113,.027,.018],'steel',detail=1)
    m.box([0,1.186,0],[.67,.115,.62],'enamel',solid=True)
    m.box([0,1.244,0],[.418,.012,.418],'rubber',solid=True)
    for x in [-.252,.252]:
        m.box([x,1.269,0],[.082,.05,.46],'steel',solid=True)
        m.box([x,1.298,0],[.026,.009,.298],'bronze',detail=0)
    m.plate_id([0,.71,.210],.15,5)
    m.group('indicator',signal='Gauge socket',when=True)
    m.box([0,1.184,.315],[.25,.027,.012],'green')

@recipe
def generator(m):
    for x in [-.59,.59]:m.box([x,.087,0],[.24,.174,.90],'rubber',solid=True)
    m.box([0,.24,0],[1.62,.18,.89],'ink',solid=True)
    m.box([0,.66,0],[1.44,.73,.77],'petrol',solid=True)
    m.box([0,.99,0],[1.50,.115,.82],'steel',solid=True)
    m.ring([0,1.062,0],.336,.222,.085,'bronze','y',32)
    for x in [-.57,.57]:
        m.ring([x,.69,.405],.145,.108,.08,'steel','z',16)
        m.box([x,.69,.398],[.12,.08,.032],'rubber')
    m.plate_id([0,.82,.389],.39,6)
    m.vent([0,.66,.402],.42,5,.061)
    for x in [-.59,.59]:
        m.box([x,.72,-.398],[.21,.435,.042],'oxide')
        m.bolts([x,.72,-.429],.078,.18)
    m.group('excited',signal='Generator socket',when=True,temperature=63)
    m.box([0,.901,.4],[.72,.024,.023],'ice')
    m.group('idle',signal='Generator socket',when=False)
    m.box([0,.901,.4],[.72,.024,.023],'ink')

@recipe
def energy_cell(m):
    m.ring([0,.037,0],.109,0,.074,'ink',sides=16)
    m.ring([0,.187,0],.072,0,.240,'ice',sides=24)
    for i in range(4):
        a=math.pi*(.25+i*.5)
        m.box([.067*math.cos(a),.185,.067*math.sin(a)],[.029,.266,.028],'steel')
    for y in [.081,.286]:m.ring([0,y,0],.101,.066,.032,'bronze',sides=16)
    m.plate_id([0,.034,.103],.057,7)
    m.ring([0,.331,0],.106,0,.069,'petrol',sides=16)
    for x in [-.037,.037]:m.ring([x,.377,0],.018,0,.034,'bronze',sides=12)
    m.collider([0,.193,0],[.194,.386,.194])

@recipe
def pass_key(m):
    m.ring([-.053,.040,0],.038,.017,.014,'bronze','z',24)
    m.box([.010,.040,0],[.090,.017,.014],'bronze',.003)
    m.box([-.014,.040,0],[.012,.029,.020],'steel',.003)
    for x,y in [(.027,.012),(.041,.018),(.055,.009)]:
        m.box([x,.033-y*.5,0],[.012,y+.012,.014],'bronze',.003)
    m.collider([-.015,.040,0],[.151,.07,.016])

@recipe
def portal(m):
    for x in [-1.14,1.14]:
        m.box([x,.092,0],[.59,.184,.74],'ink',solid=True)
        m.box([x,.49,0],[.35,.66,.45],'petrol',solid=True)
        m.vent([x,.42,.236],.18,3,.055)
    # A closed annular casting with separate front and rear bevels. The centre is walkable.
    def hoop(rx,ry,width,depth,mat,collision=False):
        count=[40,24,16][m.lod]
        b=min(.007,width*.24,depth*.18)
        section=[(0,-depth/2+b),(0,depth/2-b),(b,depth/2),(width-b,depth/2),
                 (width,depth/2-b),(width,-depth/2+b),(width-b,-depth/2),(b,-depth/2)]
        def point(t,w,z):return [(rx-w)*math.cos(t),1.48+(ry-w)*math.sin(t),z]
        for i in range(count):
            a=math.tau*i/count;t=math.tau*(i+1)/count
            for j,(w,z) in enumerate(section):
                v,h=section[(j+1)%len(section)]
                m.face([point(a,w,z),point(t,w,z),point(t,v,h),point(a,v,h)],mat)
        if collision:
            for i in range(16):
                angles=[math.tau*(i+j)/16 for j in (0,1)]
                pts=[point(a,w,z) for z in [-depth/2,depth/2] for a in angles for w in [0,width]]
                m.colliders.append(dict(center=[0,0,0],points=pts,part=m.current))
    hoop(1.38,1.46,.20,.34,'steel',True)
    hoop(1.32,1.40,.085,.366,'petrol')
    m.ring([1.14,.814,0],.148,.111,.052,'bronze',sides=16)
    m.box([1.14,.78,.224],[.14,.08,.036],'rubber')
    m.group('cell indicator',signal='cell_inserted',when=True)
    m.box([1.14,.78,.246],[.076,.025,.012],'green')
    m.group('standby',signal='Stabilizer socket',when=False)
    hoop(1.202,1.282,.031,.352,'ink')
    m.group('energized',signal='Stabilizer socket',when=True,temperature=72)
    hoop(1.202,1.282,.031,.352,'ice')
    m.group('crown')
    m.box([0,2.836,0],[.47,.175,.432],'bronze')
    m.plate_id([0,2.795,.218],.25,8)
    m.box([0,2.84,.223],[.235,.06,.016],'rubber')

@recipe
def container(m):
    m.group('case',xrayTransparent=True)
    m.box([0,.08,0],[1.14,.16,.70],'ink',solid=True,liner=(1,1))
    for x in [-.53,.53]:m.box([x,.38,0],[.075,.5,.67],'oxide',solid=True)
    m.box([0,.39,-.315],[1.06,.48,.052],'enamel',solid=True,liner=(2,1))
    m.box([0,.255,.308],[1.04,.216,.062],'petrol',solid=True)
    m.box([0,.574,.308],[1.04,.096,.062],'petrol',solid=True)
    m.plate_id([.22,.572,.340],.37,9)
    m.group('IR window',visibleIn=['normal','wire','depth'])
    m.box([0,.447,.309],[1.01,.162,.028],'ink',solid=True)
    m.group('lid',[0,.61,-.32],drive='@release',angle=-82,axis=[1,0,0],xrayTransparent=True)
    m.box([0,.65,0],[1.14,.084,.71],'petrol',solid=True)
    for x in [-.37,.37]:m.box([x,.703,0],[.072,.026,.62],'steel')
    m.group('depth access',depthOnly=True,interactable={'depth':True})
    m.ring([0,.263,.355],.059,.034,.026,'steel','z',16)
    m.ring([0,.263,.373],.033,0,.021,'amber','z',12)

@recipe
def stabilizer(m):
    m.box([0,.075,0],[.68,.15,.65],'petrol',solid=True)
    m.ring([0,.158,0],.307,.256,.096,'steel',sides=24)
    for x,z in [(.236,.235),(-.236,.235),(.236,-.235),(-.236,-.235)]:
        m.ring([x,.151,z],.038,.014,.026,'bronze',sides=10,detail=1)
    m.plate_id([.177,.083,.327],.19,10)
    m.box([0,.091,.333],[.19,.033,.016],'ice')

@recipe
def bridge_bay(m):
    # Floor tile replacement. A 2.4 m beam bears on 0.35 m at each end.
    for x in [-1.425,1.425]:
        m.box([x,-.10,0],[1.15,.20,4],'petrol',solid=True)
        edge=-.89 if x<0 else .89
        m.box([edge,-.049,0],[.075,.09,2.34],'bronze')
        for z in [-.92,-.62,-.32,.32,.62,.92]:
            m.box([edge,.003,z],[.071,.009,.11],'amber',detail=1)
        m.box([edge,-.75,0],[.08,1.17,2.32],'ink',solid=True)
    m.plate_id([1.44,.001,.78],.58,11,True)
    for z in [-1.58,1.58]:
        m.box([0,-.10,z],[1.70,.20,.84],'petrol',solid=True)
        m.box([0,-.75,(-1 if z<0 else 1)*1.19],[1.72,1.20,.065],'steel',solid=True)
    m.box([0,-1.39,0],[1.82,.16,2.48],'rubber',solid=True,liner=(1,1))
    for z in [-.77,0,.77]:m.ring([0,-1.18,z],.082,0,1.68,'oxide','x',12)

if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('prop',choices=['all',*RECIPES],default='all',nargs='?')
    prop=parser.parse_args().prop
    OUT.mkdir(exist_ok=True);plate_atlas();liner_textures()
    for name in RECIPES if prop=='all' else [prop]:build(name)
