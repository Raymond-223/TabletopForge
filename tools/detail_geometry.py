from math import sin,cos,pi,sqrt,exp,atan2
import json

def smooth(t):t=max(0,min(1,t));return t*t*(3-2*t)
def reverse(m):
 n,mat,v,f,uv=m.parts[-1];m.parts[-1]=(n,mat,v,[(a,c,b) for a,b,c in f],uv)
def curve(m,name,mat,points,r=.001,sides=10,closed=True):
 v=[];f=[];N=len(points)
 for i,p in enumerate(points):
  a=points[(i-1)%N if closed else max(0,i-1)];b=points[(i+1)%N if closed else min(N-1,i+1)];t=[b[k]-a[k] for k in range(3)];length=sqrt(sum(x*x for x in t));t=[x/length for x in t]
  up=[0,1,0] if abs(t[1])<.9 else [0,0,1];n=[t[1]*up[2]-t[2]*up[1],t[2]*up[0]-t[0]*up[2],t[0]*up[1]-t[1]*up[0]];l=sqrt(sum(x*x for x in n));n=[x/l for x in n];b=[t[1]*n[2]-t[2]*n[1],t[2]*n[0]-t[0]*n[2],t[0]*n[1]-t[1]*n[0]]
  for j in range(sides):v.append(tuple(p[k]+r*(cos(2*pi*j/sides)*n[k]+sin(2*pi*j/sides)*b[k]) for k in range(3)))
 for i in range(N if closed else N-1):
  for j in range(sides):
   a=i*sides+j;b=i*sides+(j+1)%sides;c=((i+1)%N)*sides+j;d=((i+1)%N)*sides+(j+1)%sides;f.extend([(a,b,c),(b,d,c)])
 m.add(name,mat,v,f)

def cushion(M,cfg):
 m=M();w,h,d=cfg['size'];folds=[(-.70,-1,.0016),(.47,-1,.0011),(-.55,1,.0012),(.65,1,.0018)]
 def surface(u,v,top=True):
  x=u*w/2*(1-.028*abs(v)**12);z=v*d/2*(1-.028*abs(u)**12);q=max(0,(1-u*u)*(1-v*v));seam=.025+.0014*(1-u*u)*(1-v*v)
  if top:
   y=seam+h*.70*(sqrt(q+.06)-sqrt(.06))/(sqrt(1.06)-sqrt(.06))
   for center,side,amp in folds:y-=amp*exp(-((u-center-.16*(1-side*v))/.045)**2)*exp(-((v-side*.84)/.14)**2)
   for center,side,amp in [(-.42,-1,.0012),(.5,1,.0016)]:y-=amp*exp(-((v-center)/.05)**2)*exp(-((u-side*.87)/.12)**2)
   y+=.0012*sin(3*u+v)*q
  else:y=max(.0008,seam-.024*(sqrt(q+.06)-sqrt(.06))/(sqrt(1.06)-sqrt(.06)))
  return x,y,z
 m.patch('Cushion_upper_fabric','cushion_photo',lambda u,v:surface(u,v),112)
 m.patch('Cushion_lower_fabric','fabric',lambda u,v:surface(u,v,False),112);reverse(m)
 edge=[]
 for side in range(4):
  for j in range(112):
   t=j/112*2-1;u,v=[(t,-1),(1,t),(-t,1),(-1,-t)][side];edge.append(surface(u,v))
 curve(m,'Continuous_sewn_piping','fabric',edge,.0011,10)
 # A small fabric tag and a concealed zipper along the seam, not a row of bead spheres.
 m.box('Fabric_tag','plastic_white',(-w/2-.004,.005,-.04),(.012,.0008,.018))
 zipper=[(-w/2+.001,.005,-.09+i*.003) for i in range(55)];curve(m,'Concealed_zipper','seam',zipper,.00045,6,False)
 for j in range(24):
  z=-.075+j*.005;m.box('Zip_tooth_%02d'%j,'seam',(-w/2+.001,.0055,z),(.0016,.0005,.0007))
 return m

def tissue(M,cfg):
 m=M();W=.136;D=.096
 def top(u,v):
  x=W/2*u*(1-.10*abs(v)**8);z=D/2*v*(1-.028*abs(u)**12);y=.047-.009*(abs(u)**10+abs(v)**10)
  y-=.0018*exp(-((u+.27*v-.4)/.10)**2)*exp(-((v+.65)/.42)**2)
  y+=.0012*exp(-((u-.5*v+.2)/.12)**2)*exp(-((v-.5)/.45)**2)
  return x,y,z
 m.patch('Printed_soft_package','tissue_photo',top,72)
 # Rounded side gussets with broad triangular folds, not a cushion tapering to a flat skirt.
 for side in range(4):
  v=[];uv=[];f=[];N=72
  for ring in range(9):
   t=ring/8;scale=.94+.06*sin(pi*t/2)
   for j in range(N+1):
    a=j/N*2-1;u,z=[(a,-1),(1,a),(-a,1),(-1,-a)][side];p=top(u,z);crease=.0035*exp(-((a-.25*(2*t-1))/.18)**2)*sin(pi*t)
    x=p[0]*scale;zz=p[2]*scale
    if side%2:x-=crease*(1 if side==1 else -1)
    else:zz-=crease*(1 if side==2 else -1)
    v.append((x,.002+t*(p[1]-.002),zz));uv.append((j/N,t))
  for k in range(8):
   for j in range(N):
    a=k*(N+1)+j;b=a+1;c=a+N+1;f.extend([(a,c,b),(b,c,c+1)])
  m.add('Crimped_side_%d'%side,'tissue_seal' if side%2 else 'tissue_green',v,f,uv)
 # Flattened sealed ends with crimp serrations.
 for side in [-1,1]:
  v=[];f=[]
  for j in range(73):
   z=(j/72*2-1)*.044;v.extend([(side*.066,.018,z),(side*(.074+.00035*cos(j*pi)),.015+.001*sin(j*.65),z)])
   if j:a=(j-1)*2;f.extend([(a,a+1,a+2),(a+1,a+3,a+2)])
  m.add('End_heat_seal_'+str(side),'tissue_seal',v,f)
 m.patch('Folded_bottom','tissue_green',lambda u,v:(top(u,v)[0]*.94,.002,top(u,v)[2]*.94),72);reverse(m)
 return m

def controller(M,root):
 contour=json.loads((root/'tools/controller_contour.json').read_text())
 for _ in range(3):contour=[q for i,p in enumerate(contour) for q in [[.75*p[0]+.25*contour[(i+1)%len(contour)][0],.75*p[1]+.25*contour[(i+1)%len(contour)][1]],[.25*p[0]+.75*contour[(i+1)%len(contour)][0],.25*p[1]+.75*contour[(i+1)%len(contour)][1]]]]
 for _ in range(12):contour=[[(contour[(i-1)%len(contour)][k]+2*p[k]+contour[(i+1)%len(contour)][k])/4 for k in range(2)] for i,p in enumerate(contour)]
 # Resample at equal arc lengths to avoid pinched normals from uneven photo contour points.
 lengths=[0]
 for i,p in enumerate(contour):q=contour[(i+1)%len(contour)];lengths.append(lengths[-1]+sqrt((p[0]-q[0])**2+(p[1]-q[1])**2))
 equal=[];k=0
 for i in range(256):
  t=lengths[-1]*i/256
  while lengths[k+1]<t:k+=1
  f=(t-lengths[k])/(lengths[k+1]-lengths[k]);p=contour[k];q=contour[(k+1)%len(contour)];equal.append([(1-f)*p[j]+f*q[j] for j in range(2)])
 # Low-pass the equal-arc outline: preserve grips/notch, reject segmentation-edge ripples.
 filtered=[]
 coeff=[]
 for dim in range(2):
  pairs=[]
  for k in range(13):pairs.append((sum(p[dim]*cos(2*pi*k*j/256) for j,p in enumerate(equal))/256,sum(p[dim]*sin(2*pi*k*j/256) for j,p in enumerate(equal))/256))
  coeff.append(pairs)
 for j in range(256):
  q=[]
  for dim in range(2):
   value=coeff[dim][0][0]
   for k in range(1,13):
    weight=1 if k<7 else .5*(1+cos(pi*(k-6)/6));a,b=coeff[dim][k];value+=2*weight*(a*cos(2*pi*k*j/256)+b*sin(2*pi*k*j/256))
   q.append(value)
  filtered.append(q)
 equal=filtered
 xy=[((x-145)*.00059,(y-145)*.00059) for x,y in equal];cx=sum(x for x,z in xy)/len(xy);cz=sum(z for x,z in xy)/len(xy);m=M()
 def loft(name,mat,rings,down=False):
  v=[];uv=[];f=[];N=len(xy)
  for radius,y in rings:
   for x,z in xy:
    X=cx+(x-cx)*radius;Z=cz+(z-cz)*radius;v.append((X,y,Z));uv.append(((X/.00059+145)/290,1-(Z/.00059+145)/285))
  for j in range(len(rings)-1):
   for i in range(N):
    a=j*N+i;b=j*N+(i+1)%N;c=a+N;f.extend([(a,c,b),(b,c,(j+1)*N+(i+1)%N)])
  if down:f=[(a,c,b) for a,b,c in f]
  m.add(name,mat,v,f,uv)
 loft('Unified_white_shell','controller_photo',[(0,.031),(.45,.031),(.70,.031),(.86,.0305),(.93,.029),(.975,.024),(1,.016)])
 loft('Black_lower_shell','rubber',[(0,.002),(.65,.002),(.88,.004),(.97,.009),(1,.014),(1,.016)],True)
 curve(m,'Controller_case_seam','rubber',[(x,.015,z) for x,z in xy],.00055,8)
 def pos(x,y):return ((x-475)*.00059,0,(y-710)*.00059)
 for i,(x,y) in enumerate([(472,732),(563,694)]):
  X,_,Z=pos(x,y)
  m.lathe('Stick_socket_%d'%i,'rubber',(X,.0295,Z),[(0,0),(.011,0),(.011,.001),(.0095,.002),(0,.002)],64)
  m.lathe('Orange_stick_ring%d'%i,'orange',(X,.0305,Z),[(.009,0),(.0105,0),(.0108,.001),(.0103,.002),(.009,.002)],64)
  m.lathe('Rubber_stick%d'%i,'rubber',(X,.0315,Z),[(0,0),(.004,0),(.004,.005),(.0075,.005),(.0087,.0065),(.0087,.008),(.0078,.009),(.006,.0085),(0,.008)],64)
  curve(m,'Stick_grip_rim_%d'%i,'rubber',[(X+.00825*cos(j*2*pi/96),.040,Z+.00825*sin(j*2*pi/96)) for j in range(96)],.00025,6)
 # One beveled twelve-sided plus replaces two intersecting blocks.
 X,_,Z=pos(515,690);a=.010;b=.0032;outline=[(-b,-a),(b,-a),(b,-b),(a,-b),(a,b),(b,b),(b,a),(-b,a),(-b,b),(-a,b),(-a,-b),(-b,-b)]
 v=[];f=[]
 for scale,y in [(1,.0305),(1,.033),(.88,.034)]:
  for x,z in outline:v.append((X+scale*(x*cos(pi/4)-z*sin(pi/4)),y,Z+scale*(x*sin(pi/4)+z*cos(pi/4))))
 v.append((X,.034,Z))
 for k in range(2):
  for i in range(12):a=k*12+i;b=k*12+(i+1)%12;c=a+12;f.extend([(a,c,b),(b,c,k*12+(i+1)%12+12)])
 for i in range(12):f.append((36,24+(i+1)%12,24+i))
 m.add('Beveled_Dpad','rubber',v,f)
 for i,(x,y) in enumerate([(459,770),(480,770),(459,792),(480,792)]):
  X,_,Z=pos(x,y);m.lathe('Face_button%d'%i,'rubber',(X,.0305,Z),[(0,0),(.0042,0),(.0042,.001),(.0038,.0035),(.0032,.004),(0,.004)],40)
 # Small physical menu buttons at visible printed button positions; unseen back hardware is not invented.
 for i,(x,y) in enumerate([(495,742),(527,731)]):
  X,_,Z=pos(x,y);m.ellipsoid('Menu_button%d'%i,'rubber',(X,.032,Z),(.003,.0013,.0015),.6,20,10)
 return m

def bottle(M):
 m=M();H=.170
 # Smooth shoulder and petaloid bottom, with shallow molded lower ribs.
 outer=[(0,.008),(.008,.007),(.018,.0035),(.024,.002),(.027,.005),(.029,.012)]
 for j in range(70):
  y=.015+j*.00135;r=.0285+.00023*cos((y-.023)/.0075*2*pi)*exp(-((y-.038)/.021)**4);outer.append((r,y))
 for j in range(1,31):
  t=j/30;outer.append((.0285+(.0124-.0285)*smooth(t),.108+.043*t))
 outer +=[(.0124,.155),(.0124,.165),(.0129,.1688),(.0126,.170),(.0107,.170),(.0104,.1685),(.0104,.152)]
 m.lathe('Clear_PET_shell','glass',(0,0,0),outer,160)
 m.lathe('Red_printed_label','red_label',(0,0,0),[(.0288,.057),(.0288,.094)],128)
 m.lathe('Tamper_ring','red_ring',(0,0,0),[(.0124,.152),(.0133,.153),(.0135,.155),(.0130,.157),(.0124,.157)],96)
 points=[]
 for i in range(181):
  a=i/180*2*pi*2;points.append((.01265*cos(a),.159+i/180*.006,.01265*sin(a)))
 curve(m,'Continuous_neck_thread','glass',points,.00043,8,False)
 m.lathe('Water_volume','water',(0,0,0),[(0,.009),(.020,.006),(.026,.012),(.0266,.102),(.0264,.103),(.024,.1024),(0,.1023)],96)
 return m

def table(M,R,H):
 m=M();m.lathe('Woodgrain_table','tabletop',(0,H,0),[(0,-.017),(R-.002,-.017),(R-.0008,-.0165),(R,-.015),(R,-.002),(R-.0007,-.0006),(R-.002,0),(0,0)],192)
 m.lathe('Chrome_base','chrome',(0,0,0),[(0,.004),(.185,.004),(.195,.006),(.199,.010),(.197,.014),(.190,.017),(.165,.024),(.125,.034),(.085,.044),(.052,.052),(.035,.061),(.029,.072),(.027,.087)],160)
 m.lathe('Chrome_column','chrome',(0,0,0),[(.027,.087),(.027,H-.040),(.030,H-.033),(.041,H-.029),(0,H-.029)],160)
 m.box('Mount_plate','rubber',(0,H-.025,0),(.14,.012,.14))
 for i,(x,z) in enumerate([(-.055,-.055),(.055,-.055),(.055,.055),(-.055,.055)]):m.lathe('Mount_fastener_%d'%i,'chrome',(x,H-.033,z),[(0,0),(.003,0),(.003,.002),(0,.002)],16)
 return m
