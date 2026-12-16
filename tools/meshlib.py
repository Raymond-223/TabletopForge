import json, math, shutil
from pathlib import Path
from math import sin,cos,pi
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'scene'
MATS={'black':([.055,.045,.04],.35,80),'chrome':([.42,.45,.49],.95,150),'cloth':([.72,.66,.54],.03,8),'white':([.86,.86,.82],.25,35),'dark':([.025,.029,.035],.2,60),'green':([.48,.75,.045],.15,25),'label':([.75,.81,.84],.3,50),'red':([.72,.04,.035],.3,65),'water':([.55,.68,.73],.65,110),'floor':([.25,.27,.25],.02,5),'blue':([.08,.3,.8],.2,40)}
class Mesh:
 def __init__(self): self.parts=[]
 def add(self,name,mat,v,f): self.parts.append((name,mat,v,f))
 def box(self,name,mat,c,s):
  x,y,z=c;a,b,d=[q/2 for q in s];v=[(x+i*a,y+j*b,z+k*d) for i,j,k in [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]]
  self.add(name,mat,v,[(0,2,1),(0,3,2),(4,5,6),(4,6,7),(0,1,5),(0,5,4),(3,7,6),(3,6,2),(0,4,7),(0,7,3),(1,2,6),(1,6,5)])
 def lathe(self,name,mat,c,profile,n=64):
  v=[];f=[]
  for r,y in profile:
   v += [(c[0]+r*cos(i*2*pi/n),c[1]+y,c[2]+r*sin(i*2*pi/n)) for i in range(n)]
  for j in range(len(profile)-1):
   for i in range(n):
    a=j*n+i;b=j*n+(i+1)%n;d=(j+1)*n+i;e=(j+1)*n+(i+1)%n;f += [(a,d,b),(b,d,e)]
  self.add(name,mat,v,f)
 def ellipsoid(self,name,mat,c,s,power=1,n=56,m=28):
  v=[];f=[]
  def sp(x):return math.copysign(abs(x)**power,x)
  for j in range(m+1):
   t=-pi/2+pi*j/m
   for i in range(n):
    a=2*pi*i/n;v.append((c[0]+s[0]*sp(cos(t))*sp(cos(a)),c[1]+s[1]*sp(sin(t)),c[2]+s[2]*sp(cos(t))*sp(sin(a))))
  for j in range(m):
   for i in range(n):
    a=j*n+i;b=j*n+(i+1)%n;d=(j+1)*n+i;e=(j+1)*n+(i+1)%n;f.extend([(a,d,b),(b,d,e)])
  self.add(name,mat,v,f)
 def write(self,path):
  lines=['mtllib materials.mtl'];offset=1;meta={}
  for name,mat,v,f in self.parts:
   lines += ['o '+name,'usemtl '+mat]+['v %.7f %.7f %.7f'%q for q in v]+['f %d %d %d'%tuple(k+offset for k in q) for q in f]
   offset+=len(v);meta[name]={'center':[0,0,0],'rotation':[0,0,0,1],'scaling':[1,1,1],'mass':1,'velocity':[0,0,0],'force':[0,0,0]}
  path.write_text('\n'.join(lines),encoding='utf8');return meta

