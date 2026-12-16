#version 330 core
in vec3 point;uniform vec3 lamp;uniform float far_plane;out vec4 trans_depth;
void main(){float d=length(point-lamp);gl_FragDepth=d/far_plane;trans_depth=vec4(d);}
