"""Generate the two authored G6 interiors in metres. Reuses the hardware trim sheet."""
import argparse
import copy
import json
import math
import struct
from pathlib import Path
from room_props import Model, write_glb, PALETTE, EMISSION

ROOT = Path(__file__).resolve().parents[1]
LEVELS = ROOT / 'assets/levels'
BASE = json.loads((LEVELS/'foundation.json').read_text())
PALETTE.update(porcelain=([.73,.83,.86],.24,.31), graphite=([.033,.065,.081],.59,.48),
               enamelblue=([.07,.28,.34],.38,.37), chalk=([.83,.90,.86],.10,.41),
               amberglass=([.95,.36,.055],.14,.28), night=([.022,.032,.074],.38,.42))
EMISSION.update(amberglass=[1,.31,.037], night=[.012,.024,.055])

def fresh(name, camera):
    return dict(name=name, camera=camera, cameraPitch=-5, playBounds=dict(min=[-4,-2,-5.2],max=[4,4.5,5.2]),
                props=[],models=[],colliders=[],manipulables=[],sockets=[],strips=[],lights=[],
                probe=dict(min=[-3.5,0,-4.5],max=[3.5,3.5,4.5],position=[0,1.75,-.3],
                           environment=BASE['probe']['environment']))

def solid(level,name,c,s):
    level['colliders'].append(dict(name=name,center=c,size=s))

def prop(level,name,pos):
    p=copy.deepcopy(next(p for p in BASE['props'] if p['name']==name))
    p['position']=pos
    level['props'].append(p)
    return p

def instrument(level,name,pos,socket,seat):
    for field,ident,xyz in [('manipulables',name,pos),('sockets',socket,seat)]:
        entry=copy.deepcopy(next(v for v in BASE[field] if v['name']==ident))
        entry['position']=xyz
        level[field].append(entry)

def model(level,name,file,pos,temp=20,instances=()):
    level['models'].append(dict(name=name,file=file,position=pos,temperature=temp,
                                instances=[dict(position=p) for p in instances]))

def repeated(level,name,mesh,positions,temp,distance):
    write_glb(name,mesh)
    model(level,name,'props/'+name+'.0.glb',positions[0],temp,positions[1:])
    level['models'][-1]['drawDistance']=distance

def skin(level,name,m,temp=20):
    # Bake immutable triangles by material and floor zone. Frustum culling can
    # reject the rear half of the bay without drawing every bolt in the building.
    baked=Model(0)
    for surfaces in m.parts.values():
        for mat,verts in surfaces.items():
            for i in range(0,len(verts),3):
                triangle=verts[i:i+3]
                z=sum(v[2] for v in triangle)/3
                group='bay_'+str(int(z>=-1.5)+int(z>=1.5))
                if group not in baked.groups:baked.group(group)
                baked.parts[group][mat].extend(triangle)
    count=write_glb(name,baked)
    # Assign the real tiling PBR set only to its matching substrate. Other hardware
    # keeps the shared Metal009 trim. The importer prefers the adjacent BC KTX2.
    path=ROOT/'assets/props'/f'{name}.0.glb'
    raw=path.read_bytes();length=struct.unpack_from('<I',raw,12)[0]
    doc=json.loads(raw[20:20+length]);binary=raw[20+length:]
    for surface,material in [('interior_tiles','enamelblue'),('concrete_floor_02','basalt')]:
        matched=[v for v in doc['materials'] if v['name'].removesuffix('_lip')==material]
        if not matched:continue
        start=len(doc['images'])
        for suffix in ['diff_1k.jpg','nor_gl_1k.png','arm_1k.png']:
            doc['images'].append(dict(uri=f'../surfaces/{surface}/{surface}_{suffix}'))
            doc['textures'].append(dict(source=len(doc['images'])-1))
        for v in matched:
            pbr=v['pbrMetallicRoughness']
            pbr['baseColorTexture']={'index':start};pbr['metallicRoughnessTexture']={'index':start+2}
            v['normalTexture']['index']=start+1;v['occlusionTexture']['index']=start+2
    encoded=json.dumps(doc,separators=(',',':')).encode();encoded+=b' '*(-len(encoded)%4)
    path.write_bytes(struct.pack('<4sIIII',b'glTF',2,20+len(encoded)+len(binary),len(encoded),0x4e4f534a)+encoded+binary)
    model(level,name,'props/'+name+'.0.glb',[0,0,0],temp)
    return count

def shell(level,m,metal,wall,floor):
    for name,c,s,mat in [
        ('Floor',[0,-.09,0],[7.1,.18,9.1],floor),('Soffit',[0,3.56,0],[7.1,.12,9.1],metal),
        ('Port wall',[-3.57,1.75,0],[.14,3.5,9.1],wall),('Starboard wall',[3.57,1.75,0],[.14,3.5,9.1],wall),
        ('Return wall',[0,1.75,4.57],[7,3.5,.14],wall),
        ('Exit left',[-1.95,1.75,-4.57],[3.1,3.5,.14],wall),('Exit right',[3,1.75,-4.57],[1,3.5,.14],wall),
        ('Exit lintel',[1.05,3.23,-4.57],[2.95,.54,.14],wall)]:
        m.box(c,s,mat);solid(level,name,c,s)
    for x in [-3.46,3.46]:
        m.box([x,.095,0],[.075,.19,9],metal)

def lamp(level,pos,colour,power,direction=None):
    src=dict(type='spot' if direction else 'point',position=pos,color=colour,intensity=power,range=8,shadow=True)
    if direction:src.update(direction=direction,inner=23,outer=47)
    level['lights'].append(src)

def lab():
    level=fresh('01   /   Calibration archive',[.2,1.48,3.85])
    m=Model(0)
    shell(level,m,'graphite','porcelain','enamelblue')
    for z in [-3.55,-1.2,1.15,3.55]:
        m.box([0,3.38,z],[7,.23,.15],'chalk')
        for x in [-2.72,2.72]:
            m.box([x,3.25,z],[.3,.17,.29],'graphite')
        for x in [-1.22,1.22]:
            m.box([x,3.42,z+.28],[1.73,.08,.22],'graphite')
            level['strips'].append(dict(name='Suspended fluorescent',center=[x,3.365,z+.28],size=[1.59,.12],
                                        temperature=38,radiance=[11,16,18]))
    # Specimen route. Narrow inlaid bands break the floor into serviceable panels.
    for x in [-2.8,-1.4,0,1.4,2.8]:
        m.box([x,.002,0],[.009,.002,9],'graphite')
    for z in [-3,-1.5,0,1.5,3]:
        m.box([0,.003,z],[7,.002,.009],'graphite')
    for x in [-.91,-.84]:
        m.box([x,.006,-.02],[.028,.003,8.15],'chalk')
    for z in [-3,-1.5,0,1.5,3]:
        m.box([-.70,.007,z],[.23,.003,.039],'amber')
    for i,x in enumerate([-2.72,-1.52,-.32]):
        prop(level,'Archive '+str(i+1),[x,0,-2.62])
    prop(level,'Archive pass key',[-2.66,.545,-2.51])
    prop(level,'Security door',[1.05,0,-4.5])
    prop(level,'Flush service cover',[-2.74,1.44,-4.39])
    prop(level,'Gauge pedestal',[1.93,0,-1.72])
    instrument(level,'Calibration cube',[1.28,.35,.63],'Gauge socket',[1.93,1.45,-1.72])
    # Observation wall, framed glazing, lower equipment rail and storage under the sill.
    for z in [-2.90,-1.45,0,1.45,2.9]:
        m.box([-3.462,1.97,z],[.05,2.32,1.405],'night')
        m.box([-3.408,1.97,z-.704],[.112,2.42,.067],'graphite')
        m.box([-3.408,2.61,z],[.082,.046,1.41],'steel')
    m.box([-3.398,.78,0],[.19,.13,7.29],'chalk')
    m.box([-3.41,3.17,0],[.12,.1,7.29],'graphite')
    level['glass']=dict(center=[-1.29,1.29,1.14],yaw=90,width=1.44,height=2.52,thickness=.04,roughness=.28)
    for z in [.40,1.88]:m.box([-1.29,1.30,z],[.065,2.6,.065],'steel')
    m.box([-1.29,2.59,1.14],[.07,.06,1.54],'steel')
    solid(level,'Observation partition',[-1.29,1.29,1.14],[.065,2.58,1.54])
    # Workbench, storage shelving, spares and monitor.
    m.box([2.68,.89,2.30],[1.35,.078,1.06],'chalk')
    solid(level,'Clean bench',[2.68,.46,2.30],[1.35,.92,1.06])
    for x in [2.13,3.23]:
        for z in [1.90,2.70]:m.box([x,.44,z],[.065,.88,.065],'steel')
    m.box([2.90,1.14,2.47],[.07,.42,.08],'graphite')
    m.box([2.81,1.42,2.48],[.89,.47,.074],'graphite')
    m.box([2.81,1.42,2.439],[.81,.39,.009],'enamelblue')
    for j in range(5):
        m.box([2.66,1.29+j*.053,2.431],[.29+j*.054,.013,.004],'ice')
    for z in [1.04,3.1]:
        for x in [-3.22,-2.63]:m.box([x,.95,z],[.045,1.90,.045],'steel')
    for y in [.23,.98,1.73]:m.box([-2.925,y,2.07],[.65,.044,2.16],'graphite')
    tote=Model(0)
    tote.box([0,0,0],[.49,.28,.42],'chalk')
    tote.box([.26,0,0],[.028,.098,.28],'enamelblue')
    repeated(level,'g6_sample_tote',tote,[[-2.94,y,z] for z in [1.55,2.30,2.86] for y in [.41,1.16]],18,10)
    solid(level,'Sample rack',[-2.925,.94,2.07],[.65,1.88,2.16])
    for x in [2.85,3.10,3.30]:
        m.ring([x,3.18,0],.06,0,8.85,'steel','z',12)
    m.plate_id([-1.66,2.08,-4.482],1.26,5)
    for i in range(8):
        m.box([-2.96+i*.047,1.88+i*.025,-4.492],[.11,.014,.006],'graphite')
    level['architectureTriangles']=skin(level,'g6_archive',m)
    lamp(level,[-2.3,3.14,-.82],[.70,.88,1],56,[.10,-.8,-.65])
    lamp(level,[2.5,2.56,2.15],[1,.59,.30],12)
    lamp(level,[2.2,3.16,-2.1],[.72,.90,1],47,[-.38,-1,-.25])
    lamp(level,[-2.55,3.16,2.85],[.53,.86,1],38,[.42,-1,-.4])
    return level

def boiler():
    level=fresh('02   /   Induction works',[1.54,1.51,3.48])
    m=Model(0)
    PALETTE.update(basalt=([.18,.205,.195],.12,.81), millscale=([.085,.12,.122],.74,.55),
                   patina=([.17,.33,.29],.67,.65), ochre=([.59,.23,.061],.55,.57),
                   wet=([.09,.145,.147],.50,.23))
    shell(level,m,'millscale','basalt','millscale')
    prop(level,'Security door',[1.05,0,-4.5])
    prop(level,'Thermal interlock',[-2.28,1.28,-4.38])
    prop(level,'Equipment locker',[-1.98,0,-2.1])
    instrument(level,'Induction cube',[-1.98,.361,-2.1],'Generator socket',[1.71,1.2975,-1.06])
    prop(level,'Induction generator',[1.71,0,-1.06])
    # A raised maintenance aisle cuts diagonally across the sightline to the vessels.
    for x in [-1.04,-.13]:
        m.box([x,.054,.40],[.073,.105,6.50],'ochre')
    tread=Model(0)
    # One ribbed grate panel is repeated along the aisle. Shared mesh and
    # material IDs let the forward renderer submit all visible panels together.
    for j in range(6):tread.box([0,0,j*.096],[.89,.046,.037],'steel',b=.003)
    repeated(level,'g6_grate',tread,[[-.585,.087,-2.79+j*.576] for j in range(11)],31,16)
    solid(level,'Grated aisle',[-.585,.047,.39],[.986,.094,6.48])
    for z in [-1.04,.27,1.58,2.89]:
        m.ring([-1.06,.42,z],.031,0,.84,'ochre','y',10)
    for y in [.48,.87]:m.ring([-1.06,y,.925],.027,0,4.02,'ochre','z',12)
    for x,z,r in [(-2.59,1.18,.72),(-2.59,3.04,.59),(2.65,2.57,.55)]:
        m.turn([x,1.51,z],[(.34,-1.42),(r*.84,-1.35),(r,-1.18),(r,1.02),
                (r*.95,1.23),(r*.66,1.43),(.24,1.51)],'patina',sides=24)
        solid(level,'Pressure vessel',[x,1.50,z],[r*1.89,2.83,r*1.89])
        for y in [.44,1.62,2.51]:
            m.ring([x,y,z],r+.026,r-.01,.053,'steel','y',24)
        m.ring([x,3.13,z],.14,0,.34,'ochre','y',16)
        # Sight glass, handwheel, hub and five cast spokes.
        m.box([x+.29,1.37,z+r*.93],[.16,.62,.073],'millscale')
        m.box([x+.29,1.37,z+r*.93+.042],[.055,.49,.013],'ice')
        cy=.95
        m.ring([x,cy,z+r+.09],.147,.118,.043,'oxide','z',20)
        m.ring([x,cy,z+r+.08],.044,0,.16,'bronze','z',12)
        for k in range(5):
            a=math.tau*k/5;dx=.125*math.cos(a);dy=.125*math.sin(a)
            m.face([[x,cy,z+r+.108],[x+dx-dy*.11,cy+dy+dx*.11,z+r+.108],
                    [x+dx+dy*.11,cy+dy-dx*.11,z+r+.108]],'oxide')
        m.ring([x,1.94,z+r*.97],.14,0,.11,'steel','z',20)
        m.ring([x,1.94,z+r*.97+.059],.116,0,.013,'ceramic','z',20)
        m.box([x+.012,1.97,z+r*.97+.071],[.014,.082,.009],'oxide')
    for z in [-3.57,-1.32,1.02,3.44]:
        m.box([0,3.32,z],[7,.23,.15],'millscale')
        m.box([0,3.20,z],[7,.041,.28],'ochre')
    for j,(x,y,radius) in enumerate([(-2.02,2.98,.125),(-1.52,3.07,.086),(.89,3.08,.095),(1.33,2.97,.135)]):
        m.ring([x,y,0],radius,0,8.91,'ochre' if j%2 else 'steel','z',16)
        for z in [-3.55,-1.30,1.0,3.45]:
            m.ring([x,y,z],radius+.033,0,.081,'millscale','z',16)
    # Firebox and slotted refractory doors facing across the aisle.
    for z in [-2.8,-.89,.98]:
        m.box([3.30,1.38,z],[.32,2.13,1.61],'ochre')
        m.box([3.12,1.45,z],[.09,1.49,1.39],'millscale')
        for i in range(6):
            m.box([3.068,1+i*.155,z],[.016,.072,1.14],'amberglass')
        for dz in [-.59,.59]:m.box([3.035,1.43,z+dz],[.061,1.39,.064],'steel')
    solid(level,'Firebox',[3.27,1.2,-.89],[.5,2.4,5.60])
    for i in range(14):
        m.box([.12,.006,-3.56+i*.47],[.17,.006,.105],'amber')
    m.vent([-2.27,2.62,-4.454],1.72,9,.065)
    m.plate_id([-2.27,2.12,-4.48],1.18,3)
    for z in [-2.82,.08,2.97]:
        m.box([0,3.19,z],[1.37,.12,.46],'millscale')
        level['strips'].append(dict(name='Caged amber practical',center=[0,3.12,z],size=[1.22,.28],
                                    temperature=64,radiance=[13,6.9,2.7]))
        for i in range(8):m.box([-.60+i*.17,3.10,z],[.027,.034,.34],'millscale')
    level['architectureTriangles']=skin(level,'g6_works',m,31)
    lamp(level,[2.72,2.58,-2.40],[1,.405,.13],49,[-.65,-.80,.28])
    lamp(level,[-2.35,2.54,1.74],[.22,.89,.86],17)
    lamp(level,[-2.65,3.12,-3.05],[.31,.82,.83],47,[.40,-.83,-.35])
    lamp(level,[1.60,3.10,2.95],[1,.52,.21],53,[-.51,-.90,-.32])
    return level

def void_chamber():
    level=fresh('03   /   Parallax Observatory',[0,1.65,4.65])
    level.update(cameraPitch=-6,playBounds=dict(min=[-4.7,-3.7,-6.2],max=[4.7,9,6.2]))
    level['probe'].update(min=[-4.5,-1,-6],max=[4.5,8,6],position=[.2,1.8,-.65])
    PALETTE.update(obsidian=([.093,.093,.165],.67,.22), amethyst=([.38,.14,.59],.80,.32),
        titanium=([.33,.30,.44],.85,.34), inlay=([.12,.45,.9],.51,.32),
        riftglass=([.12,.08,.2],.21,.40), phosphor=([.68,.17,.70],.30,.34))
    EMISSION.update(inlay=[.14,.43,1],phosphor=[.78,.045,.49])
    m=Model(0)
    # Two continuous physical decks under individually bevelled polished slabs.
    for lo,hi in [(-6,-1.64),(1.64,6)]:
        length=hi-lo;mid=(hi+lo)*.5
        solid(level,'Obsidian landing',[0,-.34,mid],[9,.68,length])
        m.box([0,-.41,mid],[9,.52,length],'titanium',b=.008)
        for i in range(6):
            for j in range(4):
                x=-3.75+i*1.5;z=lo+(j+.5)*length/4
                m.box([x,-.089,z],[1.492,.178,length/4-.008],'obsidian',b=.005)
        lip=hi if hi<0 else lo
        for x in [-3.54,-1.79,0,1.79,3.54]:
            m.box([x,-.37,lip],[1.62,.47,.12],'amethyst')
            m.box([x,-.29,lip+(.069 if lip<0 else -.069)],[1.36,.029,.016],'inlay')
        for x in [-.52,.52]:
            for j in range(5):
                m.box([x,.006,lip+(.17+j*.17)*(1 if lip>0 else -1)],[.16,.009,.047],'inlay')
    # Shaft ribs remain visible well below the bridge, with no walkable floor.
    for x in [-4.43,4.43]:
        for z in [-5.35,-3.47,-1.48,1.48,3.47,5.35]:
            m.box([x,2.27,z],[.18,7.7,.32],'titanium')
            m.box([x*.978,2.72,z],[.053,4.18,.105],'phosphor')
        for y in [-2.55,-.93,3.91,6.16]:
            m.box([x,y,0],[.13,.085,12.02],'amethyst')
        m.box([x,3.92,0],[.12,8.12,12.12],'obsidian')
        solid(level,'Observatory side wall',[x,3,0],[.12,9,12.12])
    for z in [-6.07,6.07]:
        m.box([0,3.48,z],[9.05,8.1,.13],'obsidian')
        solid(level,'Observatory end wall',[0,3.4,z],[9.05,8.3,.13])
    # An asymmetric fractured aperture. A bevelled bezel follows the exact opening.
    outline=[(-4.12,1.50),(-3.71,3.97),(-2.40,5.69),(-.58,6.38),(1.18,6.67),
             (3.03,5.62),(4.15,4.10),(3.88,1.46),(2.45,.74),(.50,.52),(-2.02,.81)]
    centre=(0,3.58)
    ring=lambda k,z:[[centre[0]+(x-centre[0])*k,centre[1]+(y-centre[1])*k,z] for x,y in outline]
    inner=ring(.985,-5.85);outer=ring(1.04,-5.87);crest=ring(1.015,-5.78)
    for i in range(len(inner)):
        j=(i+1)%len(inner)
        m.face([[0,3.58,-5.86],inner[j],inner[i]],'riftglass')
        m.face([inner[i],inner[j],crest[j],crest[i]],'phosphor')
        m.face([crest[i],crest[j],outer[j],outer[i]],'titanium')
    # Faceted suspended ejecta, using deterministic offset rings and asymmetric fracture planes.
    for k,(x,y,z,size) in enumerate([(-3.5,2.5,-2.2,.35),(3.2,3.8,-3.8,.57),(-2.74,4.38,-4.1,.48),
         (1.83,5.2,-2.35,.23),(-3.55,1.14,.25,.20),(3.51,2.47,.81,.37),(-1.8,3.38,-3.7,.17)]):
        bands=[]
        for h,radius,twist in [(-1,.24,0),(-.36,1,.19),(.35,.83,-.21),(1,.18,.11)]:
            bands.append([[x+size*radius*math.cos(j*math.tau/5+twist+k)+h*.13*size,
                           y+h*size*1.4,z+size*radius*math.sin(j*math.tau/5+twist+k)] for j in range(5)])
        for b in range(3):
            for j in range(5):
                n=(j+1)%5;m.face([bands[b][j],bands[b+1][j],bands[b+1][n]],'amethyst')
                m.face([bands[b][j],bands[b+1][n],bands[b][n]],'obsidian')
        m.face(bands[0],'obsidian');m.face(bands[-1][::-1],'titanium')
    for sign in [-1,1]:
        # Flanking steps leave a clear approach for the full swept length of the beam.
        for x in [-.80,.80]:
            for height,dist in [(.19,.89),(.37,.33)]:
                center=[x,height*.5,sign*(1.64+dist)]
                size=[.50,height,.60]
                m.box(center,size,'titanium')
                solid(level,'Dock tread',center,size)
            m.box([x,.375,sign*1.77],[.38,.012,.065],'inlay')
    portal=prop(level,'Transit aperture',[0,0,-4.72])
    stabilizer=prop(level,'Phase stabilizer',[2.32,0,-3.05])
    insert=portal.pop('controls')[0];insert['point']=[.48,.53,.18]
    stabilizer['controls']=[insert]
    m.box([2.80,.24,-3.08],[.42,.48,.42],'titanium')
    m.ring([2.8,.48,-3.08],.168,.125,.07,'amethyst')
    solid(level,'Power coupling',[2.8,.24,-3.08],[.42,.48,.42])
    case=prop(level,'Sealed transfer case',[-2.36,0,-3.38])
    case['controls'][0].update(useOnSurface=True,latched=True,hideAfter='@release')
    cell=prop(level,'Field cell',[-2.36,.16,-3.38]);cell['mountAt']=[2.8,.49,-3.08]
    cell['controls'][0]['useOnSurface']=True
    instrument(level,'Bridge blank',[-1.55,.32,2.99],'Bridge socket',[0,.34,0])
    level['manipulables'][-1].update(dimensions=[.64,.64,.64],stretchAxis='z')
    level['sockets'][-1]['dimensions']=[.64,.64,3.28]
    instrument(level,'Stabilizer core',[1.48,.25,-2.64],'Stabilizer socket',[2.32,.408,-3.05])
    level['traversal']=dict(exit=dict(center=[0,1.48,-4.72],radii=[1.11,1.20],requires='portal_active',event='PORTAL_ENTERED'),
        platforms=[dict(min=[-4.32,-.12,1.85],max=[4.32,.48,5.85],spawn=[0,1.65,4.65]),
                   dict(min=[-4.32,-.12,-5.85],max=[4.32,.48,-1.85],spawn=[-.65,1.65,-2.62])],
        fallY=-2.45)
    level['architectureTriangles']=skin(level,'g7_observatory',m,11)
    lamp(level,[-3,4.48,2.2],[.48,.48,1],94,[.54,-.79,-.3])
    lamp(level,[1.86,2.65,-3.94],[.82,.21,1],29)
    lamp(level,[2.89,4.13,-1.71],[.16,.60,1],91,[-.41,-.87,-.11])
    lamp(level,[-3.44,3.11,-3.78],[1,.22,.62],54,[.64,-.7,-.16])
    level['lights'].insert(1,dict(type='point',position=[0,1.53,-4.15],color=[.30,.43,1],range=5,intensity=37,aperture=True))
    return level

def art_direction(room,level):
    names=['rain_city','furnace','rift']
    index=int(room)-1
    def emitter(kind,center,extent,amount,tint):
        return dict(kind=kind,center=center,extent=extent,count=amount,tint=tint)
    sets=[[emitter('dust',[0,1.84,-.56],[3.15,1.38,3.61],82,[.73,.85,1])],
          [emitter('steam',[-2.47,1.12,.86],[.26,1.67,.24],21,[.68,.77,.74]),
           emitter('steam',[2.01,1.11,-1.23],[.17,1.45,.16],15,[.76,.74,.67]),
           emitter('sparks',[2.83,2.66,-2.62],[.45,1.20,.28],14,[1,.33,.045])],
          [emitter('motes',[0,1.5,0],[3,1.4,4],45,[.55,.2,1])]]
    level['look']=dict(window=names[index],grade=[[.92,1.01,1.09],[1.10,.96,.85],[1.03,.84,1.17]][index],
        emissivePalette=[[.83,.96,1],[1,.72,.41],[.72,.27,1]][index],
        surfacePalette=[[.95,1,1],[.99,.94,.86],[.87,.74,1.04]][index],
        exposureBias=[-.09,.07,-.23][index],fog=[.62,1.95,1.35][index],grain=[.42,.85,.64][index],
        bloomColour=[[.86,.97,1],[1,.70,.40],[.76,.49,1]][index],vignetteAspect=[.84,1.18,1.04][index],
        shimmer=[0,1,0][index],emitter=sets[index],
        reflectionProbe=level.pop('probe') if 'probe' in level else BASE['probe'])
    return level

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('room',choices=['1','2','3'])
    room=parser.parse_args().room
    result=lab() if room=="1" else boiler() if room=="2" else void_chamber()
    art_direction(room,result)
    (LEVELS/f'room{room}.json').write_text(json.dumps(result,indent=2)+'\n')
    print(result['name'],result.get('architectureTriangles',0),'architectural triangles')
