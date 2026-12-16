#version 330 core
in vec3 world_pos,world_normal;uniform mat4 view_matrix;out vec4 back_data;
void main(){back_data=vec4(-(view_matrix*vec4(world_pos,1)).z,normalize(world_normal));}
