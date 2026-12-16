#version 330 core
out vec2 screen_uv;
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);screen_uv=p;gl_Position=vec4(p*2.-1.,0,1);}
