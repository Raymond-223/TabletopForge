from pathlib import Path
import cv2,numpy as np,json
from PIL import Image
r=Path(__file__).resolve().parents[1];t=r/'scene/textures';manifest={}
for name in ['cushion_top','fabric','tissue_top','controller_top','bottle_label']:
 a=np.array(Image.open(t/(name+'.jpg')).convert('RGB')).astype('float32')/255
 if name=='controller_top':
  mask=np.zeros(a.shape[:2],np.uint8)
  for x,y,rad in [(142,167,23),(233,129,22),(185,125,25),(129,205,10),(150,205,10),(129,227,10),(151,226,10)]:cv2.circle(mask,(x,y),rad,255,-1)
  a=cv2.inpaint((a*255).astype('uint8'),mask,7,cv2.INPAINT_TELEA).astype('float32')/255
 linear=np.maximum(a,.001)**2.2;lum=linear@np.array([.2126,.7152,.0722]);blur=cv2.GaussianBlur(lum,(0,0),max(a.shape[:2])/12)
 # Estimate low frequency illumination; preserve printed chroma, restrict correction for packaging.
 target=np.median(blur);gain=np.clip(target/np.maximum(blur,.02),.65 if name in ['tissue_top','bottle_label'] else .45,1.5)
 linear*=gain[:,:,None]
 albedo=np.clip(linear,0,1)**(1/2.2)
 if name=='controller_top':
  white=(a.max(axis=2)-a.min(axis=2)<.22)&(a.mean(axis=2)>.55);grain=a.mean(axis=2)-cv2.GaussianBlur(a.mean(axis=2),(0,0),2);albedo[white]=np.repeat(np.clip(.86+grain[white,None]*.08,0,1),3,axis=1)
 Image.fromarray((albedo*255).astype('uint8')).save(t/(name+'_albedo.png'))
 high=(lum-cv2.GaussianBlur(lum,(0,0),3)).astype(np.float32);dx=cv2.Sobel(high,cv2.CV_32F,1,0,ksize=3);dy=cv2.Sobel(high,cv2.CV_32F,0,1,ksize=3)
 strength=.55 if name in ['fabric','cushion_top'] else .12
 n=np.stack([-dx*strength,dy*strength,np.ones_like(dx)],axis=-1);n/=np.linalg.norm(n,axis=-1,keepdims=True)
 if name=='controller_top':n[:]=[0,0,1]
 Image.fromarray(((n*.5+.5)*255).astype('uint8')).save(t/(name+'_normal.png'))
 rough={'cushion_top':.88,'fabric':.90,'tissue_top':.36,'controller_top':.33,'bottle_label':.46}[name]
 rr=np.clip(.5+high*.4,.08,.98);Image.fromarray((rr*255).astype('uint8')).save(t/(name+'_rough.png'))
 manifest[name]={'source':name+'.jpg','albedo':'bounded low-frequency illumination normalization; not measured intrinsic albedo','normal':'high-frequency luminance gradient estimate, not scanned normals','roughness_base':rough}
(r/'material_preparation.json').write_text(json.dumps(manifest,indent=2))
