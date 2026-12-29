#!/usr/bin/env python3
"""Finds the solid parts of the haunted house that lie outside of its rooms, for kHauntedSolid in world/world_map.cpp.

    python3 tools/solid_haunted_house.py content/models/haunted.glb

It cuts the model into small cells, fills what cannot be reached from the garden, and covers that with few round
pillars and boxes. Needs numpy and scipy. Run it again only when the model changes.
"""
import json
import struct
import sys

import numpy as np
d=open(sys.argv[1],'rb').read(); n=struct.unpack('<I',d[12:16])[0]; t=json.loads(d[20:20+n]); st=28+n
def num(i):
    a=t['accessors'][i];v=t['bufferViews'][a['bufferView']];w={'SCALAR':1,'VEC3':3,'VEC2':2}[a['type']];k={5126:'<f4',5125:'<u4',5123:'<u2'}[a['componentType']]
    return np.frombuffer(d,k,a['count']*w,st+v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,w)
p=t['meshes'][0]['primitives'][0]; P=num(p['attributes']['POSITION']).astype(float); T=num(p['indices']).reshape(-1,3)
tri=P[T]; pts=[]
for a,b,c in tri:
    if min(a[1],b[1],c[1])>26: continue
    L=max(np.linalg.norm(a-b),np.linalg.norm(b-c),np.linalg.norm(c-a)); k=max(1,int(np.ceil(L/0.12)))
    i,j=np.meshgrid(np.arange(k+1),np.arange(k+1)); m=i+j<=k; u=(i[m]/k)[:,None]; v=(j[m]/k)[:,None]; pts.append(a+(b-a)*u+(c-a)*v)
pts=np.concatenate(pts)
from scipy import ndimage as nd
R=.3; X0,Z0=-17.1,-19.5; NX,NZ=114,120; LH=.5; NL=52
pts=pts[(pts[:,1]>0)]
ix=((pts[:,0]-X0)/R).astype(int); iz=((pts[:,2]-Z0)/R).astype(int); il=(pts[:,1]/LH).astype(int)
ok=(ix>=0)&(ix<NX)&(iz>=0)&(iz<NZ)&(il<NL)
S=np.zeros((NL,NZ,NX),bool); S[il[ok],iz[ok],ix[ok]]=1
cx=X0+(np.arange(NX)+.5)*R; cz=Z0+(np.arange(NZ)+.5)*R; CX,CZ=np.meshgrid(cx,cz)
ell=lambda x,z,rx,rz:((CX-x)/rx)**2+((CZ-z)/rz)**2<1
rect=lambda a,b,c,d:(CX>a)&(CX<c)&(CZ>b)&(CZ<d)
parts=[(0.3,-10.1,7.7,-8.55),(-1.9,-8.55,7.7,3.95),(-4.2,1.2,-1.9,3.95),(-4.2,3.95,3.85,7.15),(7.7,-7.4,11.6,2.3)]
house=np.zeros_like(CX,bool)
for a in parts: house|=rect(a[0]-.9,a[1]-.9,a[2]+.9,a[3]+.9)
M=house|ell(-5.76,-2.9,4.9,4.9)|ell(-11.2,.2,3.2,3.2)|ell(6.1,-14,4.3,3.6)|ell(-2.4,-11.4,3.7,4.7)|ell(10.9,-10.9,2.75,2.3)|rect(-4.6,7,4.4,13.6)
# rooms per height: walls of 0.15 half width stay outside
def rooms(y0,y1):
    m=np.zeros_like(CX,bool)
    for k,a in enumerate(parts):
        top=3.66+(17.2 if k<2 else 8.8)
        if y0<top: m|=rect(a[0]-.16,a[1]-.16,a[2]+.16,a[3]+.16)
    return m
solid=np.zeros_like(S)
near=nd.generate_binary_structure(2,2)
for l in range(NL):
    y0=l*LH; s=S[l]&M; free=~nd.binary_dilation(S[l],near)   # a body needs about one cell on each side
    lab,_=nd.label(free); out=lab==lab[0,0]
    # everywhere outside M is open
    ids=set(np.unique(lab[~M&free]))-{0}; reach=np.isin(lab,list(ids)); reach=nd.binary_dilation(reach,near)&~S[l]
    if y0<14: full=(M&~reach)|s
    else: full=s|(M&~reach)
    full&=~rooms(y0,y0+LH)
    corridor=rect(-2.45,7.0,2.45,15); 
    full&=~corridor
    solid[l]=full
# What WorldMap::buildHaunted already has as round pillars: x, z, radius, height.
pil=[(-5.76,-2.9,3.6,44),(-11.2,.2,2.3,13),(6.2,-14,2.4,17),(-2.7,-11.8,2.4,17)]
E=[0,1.0,2.0,3.5,5.5,8.0,12.0]
Lr=[solid[int(E[i]/LH):int(E[i+1]/LH)].any(0) for i in range(len(E)-1)]
for i,l in enumerate(Lr):
    l&=~rooms(E[i],E[i+1]) & ~rect(-2.45,7.0,2.45,15)
out=[]
for i,l in enumerate(Lr):
    y0,y1=E[i],E[i+1]; rem=l.copy()
    for x,z,r,t in pil:
        if y1<=t: rem&=~(((CX-x)**2+(CZ-z)**2)<(r-.1)**2)
    # walls' own blocks: free to overlap
    may=l|rooms(y0,y1)&False
    dt=nd.distance_transform_edt(np.pad(may,1))[1:-1,1:-1]*R
    while rem.sum()>0:
        # circle
        best=(0,)
        for z,x in np.argwhere(dt>.55):
            r=dt[z,x]+.05; 
            g=(rem&(((CX-cx[x])**2+(CZ-cz[z])**2)<r*r)).sum()
            if g>best[0]: best=(g,'c',cx[x],cz[z],r)
        # boxes through every remaining cell
        for z,x in np.argwhere(rem)[::3]:
            for order in (0,1):
                a,b_,c,d=z,z+1,x,x+1
                for ax in ((0,1) if order else (1,0)):
                    if ax==0:
                        while b_<NZ and may[b_,c:d].all(): b_+=1
                        while a>0 and may[a-1,c:d].all(): a-=1
                    else:
                        while d<NX and may[a:b_,d].all(): d+=1
                        while c>0 and may[a:b_,c-1].all(): c-=1
                g=rem[a:b_,c:d].sum()
                if g>best[0]: best=(g,'b',X0+c*R,Z0+a*R,X0+d*R,Z0+b_*R)
        if best[0]<=2: break
        if best[1]=='c': rem&=~(((CX-best[2])**2+(CZ-best[3])**2)<best[4]**2)
        else:
            rem&=~((CX>best[2])&(CX<best[4])&(CZ>best[3])&(CZ<best[5]))
        out.append((y0,y1)+best[1:])
for q in out:
    low = -2.0 if q[0] == 0 else q[0]
    if q[2] == 'c':
        print('{%.1ff, %.1ff, %.2ff, %.2ff, %.2ff, 0.0f},' % (low, q[1], q[3], q[4], q[5]))
    else:
        print('{%.1ff, %.1ff, %.2ff, %.2ff, %.2ff, %.2ff},' % (low, q[1], q[3], q[4], q[5] - q[3], q[6] - q[4]))

