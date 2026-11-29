"""Generate the two authored G6 interiors in metres. Reuses the hardware trim sheet."""
import argparse
import copy
import json
import math
import random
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

def skin(level,name,m,temp=20):
    count=write_glb(name,m)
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
    for z in [1.55,2.30,2.86]:
        for y in [.41,1.16]:
            m.box([-2.94,y,z],[.49,.28,.42],'chalk')
            m.box([-2.68,y,z],[.028,.098,.28],'enamelblue')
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

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('room',choices=['1'])
    room=parser.parse_args().room
    result=lab()
    (LEVELS/f'room{room}.json').write_text(json.dumps(result,indent=2)+'\n')
    print(result['name'],result['architectureTriangles'],'architectural triangles')
