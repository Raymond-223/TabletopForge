#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 texcoord;
out vec3 world_pos,world_normal,local_pos;
out vec2 uv;
uniform mat4 model,view_projection,normal_transform;
void main(){vec4 p=model*vec4(position,1);world_pos=p.xyz;local_pos=position;world_normal=normalize((normal_transform*vec4(normal,0)).xyz);uv=texcoord;gl_Position=view_projection*p;}
