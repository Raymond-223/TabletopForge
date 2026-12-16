#version 330 core
in vec3 world_pos,world_normal,local_pos;
in vec2 uv;
out vec4 frag_color;
struct Material{vec3 ambient;vec3 diffuse;vec3 specular;float shininess;};
uniform Material material;
uniform bool thin_shell,liquid_layer;
uniform mat4 view_matrix,inverse_projection,view_projection;uniform sampler2D scene_depth,back_map;uniform vec3 absorption;uniform float thickness_scale;
uniform vec3 pet_absorption,water_absorption;uniform bool reflections_enabled;
uniform bool ao_enabled;uniform vec3 object_color;
uniform int debug_mode;
uniform bool auxiliary,has_planar,has_probe;uniform vec3 planar_normal,clip_normal,probe_position;uniform float clip_d;uniform mat4 planar_vp;uniform sampler2D planar_map;uniform samplerCube environment_map;
uniform vec3 camera_position,camera_forward;
uniform bool perspective;
uniform mat4 normal_transform;
uniform float metallic_value,transmission_value;
uniform vec3 light_position[4],light_color[4];
uniform float light_power[4];
uniform float light_radius[4],shadow_far;uniform bool light_shadow[4];
uniform int light_count;
uniform int debug_mask;
uniform bool shadows_enabled,has_albedo,has_normal,has_roughness,receives_shadow;
uniform float roughness_value,ior,normal_strength;
uniform sampler2D normal_map,roughness_map,scene_map;
uniform vec3 viewport_size;
uniform float ambient_strength,environment_strength,opacity,surface;
uniform sampler2D albedo_map;
uniform samplerCube shadow0,shadow1,shadow2,shadow3,trans0,trans1,trans2,trans3;
vec3 geometric_normal;float geometric_curvature;
const float PI=3.14159265359;
float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);}
float shadowDepth(int i,vec3 d){if(i==0)return texture(shadow0,d).r*shadow_far;if(i==1)return texture(shadow1,d).r*shadow_far;if(i==2)return texture(shadow2,d).r*shadow_far;return texture(shadow3,d).r*shadow_far;}
// Compare at the actual nearest cubemap texel's direction, using the geometric
// receiver plane. This avoids both slope acne and an oversized constant bias.
vec3 texelDirection(vec3 v){vec3 a=abs(v),d;vec2 st;int f;if(a.x>=a.y&&a.x>=a.z){if(v.x>0.){f=0;st=vec2(-v.z,-v.y)/a.x;}else{f=1;st=vec2(v.z,-v.y)/a.x;}}else if(a.y>=a.z){if(v.y>0.){f=2;st=vec2(v.x,v.z)/a.y;}else{f=3;st=vec2(v.x,-v.z)/a.y;}}else{if(v.z>0.){f=4;st=vec2(v.x,-v.y)/a.z;}else{f=5;st=vec2(-v.x,-v.y)/a.z;}}float res=float(textureSize(shadow0,0).x);st=((floor((st*.5+.5)*res)+.5)/res)*2.-1.;if(f==0)d=vec3(1,-st.y,-st.x);else if(f==1)d=vec3(-1,-st.y,st.x);else if(f==2)d=vec3(st.x,1,st.y);else if(f==3)d=vec3(st.x,-1,-st.y);else if(f==4)d=vec3(st.x,-st.y,1);else d=vec3(-st.x,-st.y,-1);return normalize(d);}
float litSample(int i,vec3 ray,vec3 delta,float bias){vec3 d=texelDirection(ray),Ng=geometric_normal;float den=dot(d,Ng);float expected=abs(den)>1e-6?dot(delta,Ng)/den:length(delta);if(expected<0.)expected=length(delta);return expected-bias<=shadowDepth(i,d)?1.:0.;}
vec4 transDepth(int i,vec3 d){if(i==0)return texture(trans0,d);if(i==1)return texture(trans1,d);if(i==2)return texture(trans2,d);return texture(trans3,d);}
vec3 visibility(int index,vec3 N,vec3 L){
 if(!shadows_enabled||!receives_shadow||!light_shadow[index])return vec3(1);
 vec3 delta=world_pos-light_position[index];float dist=length(delta);vec3 dir=delta/max(dist,1e-7);float bias=max(.00006,.00022*(1.-abs(dot(geometric_normal,L))));
 float footprint=2.*dist/float(textureSize(shadow0,0).x);bias+=clamp(.5*geometric_curvature*footprint*footprint,0.,.002);
 vec3 hint=abs(dir.y)>.9?vec3(1,0,0):vec3(0,1,0);vec3 T=normalize(cross(dir,hint)),B=cross(dir,T);float blocker=0.,n=0.;
 if(!auxiliary&&light_radius[index]>.00001){for(int i=0;i<12;++i){float a=float(i)*2.399963;vec2 disk=vec2(cos(a),sin(a))*sqrt((float(i)+.5)/12.);float d=shadowDepth(index,dir+(T*disk.x+B*disk.y)*light_radius[index]/max(dist,.001));if(d<dist-bias){blocker+=d;n++;}}}
 float angle=n>0.?light_radius[index]*(dist-blocker/n)/max(blocker/n*dist,.00001):0.;if(light_radius[index]>0.&&!auxiliary)angle=max(angle,1.25/float(textureSize(shadow0,0).x));float sum=0.;int samples=auxiliary||light_radius[index]<=.00001?1:16;
 for(int i=0;i<20;++i){if(i>=samples)break;float a=float(i)*2.399963;vec2 disk=vec2(cos(a),sin(a))*sqrt((float(i)+.5)/20.);sum+=litSample(index,dir+(T*disk.x+B*disk.y)*angle,delta,bias);}
 vec4 depth=transDepth(index,dir);if(depth.x>depth.y)depth.x=0.;if(depth.z>depth.w)depth.z=0.;float pet=clamp(dist-depth.x,0.,max(0.,depth.y-depth.x)),water=clamp(dist-depth.z,0.,max(0.,depth.w-depth.z));
 return vec3(sum/float(samples))*exp(-pet*pet_absorption-water*water_absorption);
}
vec3 fresnel(float angle,vec3 f0){if(max(f0.r,max(f0.g,f0.b))<1e-10)return vec3(0);return f0+(1.-f0)*pow(clamp(1.-angle,0.,1.),5.);}
bool traceBackground(vec3 start,vec3 direction,out vec2 hit){
 float stride=.001;for(int i=0;i<80;++i){float travel=stride*(exp(float(i)*.115)-1.);vec3 p=start+direction*travel;vec4 q=view_projection*vec4(p,1);if(q.w<=0.)return false;vec2 st=q.xy/q.w*.5+.5;if(any(lessThan(st,vec2(0)))||any(greaterThan(st,vec2(1))))return false;float stored=texture(scene_depth,st).r;float z=q.z/q.w*.5+.5;
  if(stored<.999999&&z>=stored){hit=st;return true;}}
 return false;
}
vec3 room(vec3 R){
 vec3 c=mix(vec3(.035),vec3(.55),smoothstep(-.1,.85,R.y));
 float panel=pow(max(0.,1.-abs(R.x*.5+R.z*.7+.15)),24.);return c+vec3(.4)*panel;
}
void main(){
 geometric_normal=normalize(cross(dFdx(world_pos),dFdy(world_pos)));geometric_curvature=length(dFdx(normalize(world_normal)))/max(length(dFdx(world_pos)),1e-6)+length(dFdy(normalize(world_normal)))/max(length(dFdy(world_pos)),1e-6);
 if(dot(clip_normal,world_pos)+clip_d<0.)discard;
 if(debug_mode==2){frag_color=vec4(.8,.83,.88,1);return;}if(debug_mode==7){frag_color=vec4(object_color,1);return;}if(debug_mode==6){float z=-(view_matrix*vec4(world_pos,1)).z;frag_color=vec4(vec3(clamp(z/4.,0.,1.)),1);return;}
 if(debug_mask>0){frag_color=vec4(debug_mask==1?vec3(1):vec3(0),1);return;}
 vec3 N=normalize(world_normal);if(!gl_FrontFacing)N=-N;
 vec3 V=perspective?normalize(camera_position-world_pos):-camera_forward;
 vec3 base=pow(max(material.diffuse,vec3(0)),vec3(2.2));if(has_albedo)base*=pow(texture(albedo_map,uv).rgb,vec3(2.2));if(surface==6.&&!gl_FrontFacing)base=vec3(.42);
 if(has_normal&&debug_mode!=1){
  vec3 dp1=dFdx(world_pos),dp2=dFdy(world_pos);vec2 du1=dFdx(uv),du2=dFdy(uv);float det=du1.x*du2.y-du1.y*du2.x;
  if(abs(det)>1e-9){vec3 T=(dp1*du2.y-dp2*du1.y)/det;T=normalize(T-N*dot(N,T));vec3 B=normalize(cross(N,T))*sign(det);vec3 n=texture(normal_map,uv).xyz*2.-1.;n.xy*=normal_strength;N=normalize(mat3(T,B,N)*normalize(n));}
 }
 float metallic=metallic_value<0.?(surface==3.?1.:0.):clamp(metallic_value,0.,1.);bool metal=metallic>.99;float roughness=clamp(sqrt(2./(material.shininess+2.)),.13,.9);
 if(surface==1.){
  float phase=local_pos.x*1100.+noise(local_pos.xz*8.)*20.;float aa=exp(-.12*pow(fwidth(phase),2.));
  float grain=sin(phase)*aa;base*=.80+.20*grain;N=normalize(N+(normal_transform*vec4(grain*.006,0,0,0)).xyz);roughness=clamp(roughness+.10,.20,.60);
 }
 if(roughness_value>=0.)roughness=roughness_value;if(surface==1.&&dot(normalize(world_normal),planar_normal)<.5)roughness=max(roughness,.75);
 if(has_roughness)roughness=clamp(roughness_value+(texture(roughness_map,uv).r-.5)*.30,.05,.98);
 if(surface==2.)roughness=max(.75,roughness);
 if(debug_mode==5){frag_color=vec4(N*.5+.5,1);return;}if(debug_mode==3){vec3 L=light_count>0?normalize(light_position[0]-world_pos):N;frag_color=vec4(light_count>0?visibility(0,N,L):vec3(1),1);return;}
 if(debug_mode==1){base=vec3(.35);roughness=.7;metallic=0.;metal=false;}
 float ao=1.;if(ao_enabled){vec3 Ng=normalize(world_normal),hint=abs(Ng.y)>.9?vec3(1,0,0):vec3(0,1,0),Ta=normalize(cross(Ng,hint)),Ba=cross(Ng,Ta);float occ=0.;for(int j=0;j<12;++j){float angle=float(j)*2.399963;float z=(float(j)+.5)/12.;vec3 candidate=world_pos+(Ta*cos(angle)*sqrt(1.-z*z)+Ba*sin(angle)*sqrt(1.-z*z)+Ng*z)*.035;vec4 q=view_projection*vec4(candidate,1);vec2 st=q.xy/q.w*.5+.5;if(any(lessThan(st,vec2(0)))||any(greaterThan(st,vec2(1))))continue;float depth=texture(scene_depth,st).r;vec4 vp=inverse_projection*vec4(st*2.-1.,depth*2.-1.,1);float sampleZ=vp.z/vp.w;float cz=(view_matrix*vec4(candidate,1)).z;occ+=(sampleZ>cz+.0008&&abs(sampleZ-cz)<.035)?1.:0.;}ao=1.-occ/12.*.6;}
 float ndv=max(dot(N,V),.001);float transmit=(surface==4.?1.:0.);if(transmission_value>=0.)transmit=transmission_value;transmit=clamp(transmit*(1.-opacity),0.,1.);vec3 f0=metal?clamp(material.specular,vec3(.04),vec3(.99)):clamp(material.specular*.09,vec3(.001),vec3(.09));vec3 color=base*ambient_strength*(metal?.10:1.)*ao;
 if(surface==4.&&debug_mode!=1){f0=vec3(pow((ior-1.)/(ior+1.),2.));color*=1.-transmit;}
 else if(!metal)f0=vec3(pow((ior-1.)/(ior+1.),2.));
 f0=mix(f0,base,metallic);vec3 Fenv=fresnel(ndv,f0);vec3 R=reflect(-V,N);vec3 reflected=environment_strength*room(R);
 if(has_probe&&!auxiliary)reflected=textureLod(environment_map,R,roughness*7.).rgb;
 if(has_planar&&!auxiliary&&dot(normalize(world_normal),planar_normal)>.8){vec4 q=planar_vp*vec4(world_pos,1);vec2 st=q.xy/q.w*.5+.5;if(q.w>0.&&all(greaterThan(st,vec2(0)))&&all(lessThan(st,vec2(1)))){vec4 reflectedPlane=textureLod(planar_map,st,roughness*7.);reflected=mix(reflected,reflectedPlane.rgb,reflectedPlane.a);}}
 if(!reflections_enabled)reflected=vec3(0);if(debug_mode==4){frag_color=vec4(reflected,1);return;}
 color+=reflected*Fenv*(1.-roughness*.5);
 for(int i=0;i<4;++i){
  if(i>=light_count)break;if(light_power[i]<=0.)continue;
  vec3 delta=light_position[i]-world_pos;float dist2=max(dot(delta,delta),.0001);vec3 L=delta*inversesqrt(dist2);
  float ndl=max(dot(N,L),0.);if(ndl<=0.)continue;
  vec3 h=L+V;vec3 H=length(h)>.0001?normalize(h):N;float ndh=max(dot(N,H),0.),vdh=max(dot(V,H),0.);
  float a=roughness*roughness,a2=a*a,den=ndh*ndh*(a2-1.)+1.;float D=a2/max(PI*den*den,.000001);
  float k=(roughness+1.)*(roughness+1.)/8.;float G=(ndv/(ndv*(1.-k)+k))*(ndl/(ndl*(1.-k)+k));
  vec3 F=fresnel(vdh,f0),spec=D*G*F/max(4.*ndv*ndl,.0001),diff=(1.-F)*base/PI*(1.-metallic);
  if(surface==2.)diff+=base*pow(1.-max(dot(N,V),0.),3.)*.10;
  if(surface==4.&&debug_mode!=1)diff*=1.-transmit;
  color+=(diff+spec)*light_color[i]*(light_power[i]/max(dist2,.0025))*ndl*visibility(i,N,L);
 }
 if(debug_mode!=1&&(thin_shell||liquid_layer)){
  vec2 screen=gl_FragCoord.xy/viewport_size.xy;vec3 Nv=(view_matrix*vec4(N,0)).xyz;float front=-(view_matrix*vec4(world_pos,1)).z;
  float path=thin_shell?.00055:max(texture(back_map,screen).r-front,0.);float pixels=thin_shell?.65:min(2.5,path*35.);
  vec2 offset=clamp(Nv.xy*(ior-1.)*pixels,vec2(-2),vec2(2))/viewport_size.xy;vec2 st=screen+offset;
  if(any(lessThan(st,vec2(0)))||any(greaterThan(st,vec2(1))))st=screen;
  float F=fresnel(ndv,f0).r;vec3 behind=texture(scene_map,st).rgb;vec3 beer=exp(-max(absorption,vec3(0))*path);
  color+=behind*beer*(1.-F)*transmit;frag_color=vec4(max(color,vec3(0)),1);return;
 }
 if(debug_mode!=1&&(surface==4.||transmit>0.)){
  vec2 screen=gl_FragCoord.xy/viewport_size.xy;vec4 back=texture(back_map,screen);float front=-(view_matrix*vec4(world_pos,1)).z;vec3 I=-V,T=refract(I,N,1./max(ior,1.));float thickness=max(back.r-front,0.)*thickness_scale;
  vec3 tv=(view_matrix*vec4(T,0)).xyz;float path=thickness/max(abs(tv.z),.05);vec3 exitPoint=world_pos+T*path;vec3 exitNormal=length(back.gba)>.1?normalize(back.gba):-N;vec3 exitRay=refract(T,-exitNormal,max(ior,1.));bool tir=length(exitRay)<.001;
  vec3 behind=vec3(0);vec2 hit;bool found=false;if(abs(ior-1.)<.0001){hit=screen;found=true;}else if(!tir)found=traceBackground(exitPoint,normalize(exitRay),hit);
  if(found)behind=texture(scene_map,hit).rgb;else if(has_probe)behind=textureLod(environment_map,tir?reflect(T,exitNormal):exitRay,roughness*7.).rgb;
  else behind=environment_strength*room(tir?reflect(T,exitNormal):exitRay);
  float F=fresnel(ndv,f0).r;vec3 beer=exp(-max(absorption,vec3(0))*path);color+=behind*beer*(1.-F)*transmit;
  frag_color=vec4(max(color,vec3(0)),1.);return;
 }
 frag_color=vec4(max(color,vec3(0)),debug_mode==1?1.:opacity);
}
