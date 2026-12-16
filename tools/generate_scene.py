"""Reproducible, photo-guided meshes. Standard library only; maps are bundled."""
import json,math
from pathlib import Path
from math import sin,cos,pi,sqrt
from meshlib import Mesh as Base
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'scene'
MATS={
 'tabletop':([.16,.145,.12],[.6,.6,.6],100,None,1),
 'chrome':([.91,.92,.94],[.95,.95,.95],200,None,1),
 'fabric':([1,1,1],[.025]*3,8,'fabric_albedo.png',1),
 'cushion_photo':([1,1,1],[.025]*3,8,'cushion_top_albedo.png',1),
 'plastic_white':([.8,.79,.77],[.18]*3,65,None,1),
 'controller_photo':([1,1,1],[.12]*3,55,'controller_top_albedo.png',1),
 'rubber':([.022,.024,.027],[.08]*3,20,None,1),
 'orange':([.57,.18,.035],[.25]*3,55,None,1),
 'tissue_photo':([1,1,1],[.15]*3,55,'tissue_top_albedo.png',1),
 'tissue_green':([.56,.72,.12],[.15]*3,55,None,1),
 'tissue_seal':([.76,.82,.55],[.12]*3,50,None,1),
 'glass':([.65,.71,.74],[.9]*3,180,None,.015),
 'water':([.62,.67,.67],[.65]*3,120,None,.005),
 'red_label':([1,1,1],[.18]*3,60,'bottle_label_albedo.png',1),
 'red_ring':([.66,.025,.035],[.35]*3,80,None,1),
 'carpet':([.65,.65,.65],[.02]*3,4,'carpet.jpg',1),
 'seam':([.38,.33,.27],[.01]*3,5,None,1)}
class Mesh(Base):
 def add(self,name,mat,v,f,uv=None):
  if uv is None:
   uv=[(q[0]*8,q[2]*8) for q in v]
  self.parts.append((name,mat,v,f,uv))
 def lathe(self,name,mat,c,profile,n=96):
  v=[];f=[];uv=[];lo=min(y for _,y in profile);hi=max(y for _,y in profile)
  for r,y in profile:
   for i in range(n+1):
    a=2*pi*i/n;rr=r
    if name=='Clear_PET_shell':rr*=1+.06*cos(5*a)*math.exp(-(y/.014)**2)
    v.append((c[0]+rr*cos(a),c[1]+y,c[2]+rr*sin(a)));uv.append((i/n,(y-lo)/max(hi-lo,1e-5)))
  for j in range(len(profile)-1):
   for i in range(n):
    a=j*(n+1)+i;b=a+1;d=a+n+1;e=d+1;f += [(a,d,b),(b,d,e)]
  self.add(name,mat,v,f,uv)
 def patch(self,name,mat,fn,n=72):
  v=[];uv=[];f=[]
  for j in range(n+1):
   for i in range(n+1):
    u=i/n;w=j/n;v.append(fn(u*2-1,w*2-1));uv.append((u,1-w))
  for j in range(n):
   for i in range(n):
    a=j*(n+1)+i;b=a+1;d=a+n+1;e=d+1;f +=[(a,d,b),(b,d,e)]
  self.add(name,mat,v,f,uv)
 def tube(self,name,mat,points,r=.0015,sides=8):
  v=[];f=[]
  for i,p in enumerate(points):
   prev=points[(i-1)%len(points)];nxt=points[(i+1)%len(points)];dx=nxt[0]-prev[0];dz=nxt[2]-prev[2];length=sqrt(dx*dx+dz*dz)
   for j in range(sides):
    a=2*pi*j/sides;v.append((p[0]+r*cos(a)*dz/length,p[1]+r*sin(a),p[2]-r*cos(a)*dx/length))
  for i in range(len(points)):
   for j in range(sides):
    a=i*sides+j;b=i*sides+(j+1)%sides;d=((i+1)%len(points))*sides+j;e=((i+1)%len(points))*sides+(j+1)%sides;f += [(a,b,d),(b,e,d)]
  self.add(name,mat,v,f)
 def write(self,path):
  # Combine repeated zipper teeth without changing their triangles or appearance.
  teeth=[part for part in self.parts if part[0].startswith('Zip_tooth_')]
  if teeth:
   vv=[];ff=[];tt=[]
   for _,_,v,f,uv in teeth:
    base=len(vv);vv.extend(v);ff.extend(tuple(k+base for k in face) for face in f);tt.extend(uv)
   self.parts=[part for part in self.parts if not part[0].startswith('Zip_tooth_')]+[('Zipper_teeth','seam',vv,ff,tt)]
  lines=['mtllib materials.mtl'];offset=1;meta={} 
  for index,(name,mat,v,f,uv) in enumerate(self.parts):
   filtered=[]
   for a,b,c in f:
    u=[v[b][k]-v[a][k] for k in range(3)];w=[v[c][k]-v[a][k] for k in range(3)];cross=[u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]]
    if sum(q*q for q in cross)>1e-22:filtered.append((a,b,c))
   f=filtered;self.parts[index]=(name,mat,v,f,uv)
   lines += ['o '+name,'usemtl '+mat]+['v %.7f %.7f %.7f'%q for q in v]+['vt %.7f %.7f'%q for q in uv]
   lines += ['f '+' '.join('%d/%d'%(k+offset,k+offset) for k in q) for q in f];offset+=len(v)
   meta[name]={'center':[0,0,0],'rotation':[0,0,0,1],'scaling':[1,1,1],'mass':1,'velocity':[0,0,0],'force':[0,0,0]}
  path.write_text('\n'.join(lines),encoding='utf8');return meta

def generate():
 cfg=json.loads((ROOT/'layout.json').read_text(encoding='utf8'));R=cfg['table_radius'];H=cfg['table_height'];groups=[]
 from detail_geometry import table,cushion,tissue,bottle,controller
 groups=[('table',table(Mesh,R,H)),('cushion',cushion(Mesh,cfg['objects']['cushion'])),('tissue',tissue(Mesh,cfg['objects']['tissue'])),('bottle',bottle(Mesh)),('controller',controller(Mesh,ROOT))]
 m=Mesh();m.add('Shadow_floor','carpet',[(-8,-.006,-8),(8,-.006,-8),(8,-.006,8),(-8,-.006,8)],[(0,2,1),(0,3,2)]);groups.append(('ground',m))
 camera=cfg['camera'];metadata={'main_camera':camera,'camera':camera,'lights':cfg['lights'],'ambient_strength':cfg['ambient_strength'],'environment_strength':cfg['environment_strength'],'enable_shadows':True,'groups':[]};manifest=[]
 for name,m in groups:
  info=m.write(OUT/(name+'.obj'));entry=cfg['objects'].get(name,{});yaw=entry.get('yaw',0)*pi/180
  for q in info.values():q['casts_shadow']=True;q['receives_shadow']=True;q['center']=entry.get('position',[0,0,0]);q['rotation']=[0,sin(yaw/2),0,cos(yaw/2)]
  for part in m.parts:
   mat=part[1];kind={'cushion_photo':'cushion_top','fabric':'fabric','tissue_photo':'tissue_top','controller_photo':'controller_top','red_label':'bottle_label'}.get(mat)
   props={'roughness':{'cushion_photo':.88,'fabric':.9,'tissue_photo':.36,'tissue_green':.4,'tissue_seal':.48,'controller_photo':.33,'plastic_white':.34,'rubber':.82,'orange':.4,'glass':.06,'water':.04,'red_label':.46,'chrome':.18,'tabletop':.36,'carpet':.95}.get(mat,.5),'ior':1.333 if mat=='water' else 1.575 if mat=='glass' else 1.48,'normal_strength':.25 if mat in ['fabric','cushion_photo'] else .18}
   if mat in ['glass','water']:props.update({'absorption':[.3,.12,.06] if mat=='glass' else [1.8,.55,.25],'thickness_scale':.025 if mat=='glass' else 1,'transmission':1})
   if mat=='red_label':props['surface']=6 # printed outer face, neutral paper inner face
   if kind:props.update({'normal_map':'scene/textures/'+kind+'_normal.png','roughness_map':'scene/textures/'+kind+'_rough.png'})
   info[part[0]]['surface_material']=props
  vertices=[v for part in m.parts for v in part[2]];pivot=[(min(v[i] for v in vertices)+max(v[i] for v in vertices))*.5 for i in range(3)]
  position=entry.get('position',[0,0,0]);co=cos(yaw);si=sin(yaw);rotated=[co*pivot[0]+si*pivot[2],pivot[1],-si*pivot[0]+co*pivot[2]]
  transform={'translation':[position[i]+rotated[i] for i in range(3)],'rotation':[0,sin(yaw/2),0,cos(yaw/2)],'scale':[1,1,1],'pivot':pivot,'visible':True,'casts_shadow':True,'receives_shadow':True}
  for value in info.values():value['center']=[0,0,0];value['rotation']=[0,0,0,1]
  metadata['groups'].append({'filename':name+'.obj','metadata':{'name':name,'objects_info':info,'transform':transform,'initial_transform':transform}})
  manifest.append({'asset':name,'source':'photo-guided procedural mesh; see tools/generate_scene.py and texture_manifest.json','triangles':sum(len(p[3]) for p in m.parts),'estimated_size':entry.get('size'),'position':entry.get('position',[0,0,0])})
 (OUT/'metadata.json').write_text(json.dumps(metadata,indent=2),encoding='utf8');(ROOT/'asset_manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8')
 lines=[]
 for name,(col,spec,ns,tex,alpha) in MATS.items():
  lines += ['newmtl '+name,'Ka .15 .15 .15','Kd '+' '.join(map(str,col)),'Ks '+' '.join(map(str,spec)),'Ns '+str(ns),'d '+str(alpha)]
  if tex:lines+=['map_Kd textures/'+tex]
 (OUT/'materials.mtl').write_text('\n'.join(lines),encoding='utf8')
 print('Generated',len(groups),'groups',sum(x['triangles'] for x in manifest),'triangles')
if __name__=='__main__':generate()
