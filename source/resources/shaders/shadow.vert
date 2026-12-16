#version 330 core
layout(location=0)in vec3 position;uniform mat4 model,light_vp;out vec3 point;
void main(){vec4 p=model*vec4(position,1);point=p.xyz;gl_Position=light_vp*p;}
