#version 330 core
in vec2 screen_uv;out vec4 frag_color;uniform sampler2D hdr_map;uniform bool raw_output;
void main(){vec3 c=max(texture(hdr_map,screen_uv).rgb,vec3(0));if(!raw_output){c=c/(1.+c);c=mix(c*12.92,1.055*pow(c,vec3(1./2.4))-.055,step(vec3(.0031308),c));}frag_color=vec4(c,1);}
