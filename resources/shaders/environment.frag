#version 330 core
in vec2 screen_uv;out vec4 color;uniform mat4 inverse_view;uniform vec3 lens;uniform bool perspective;uniform float strength;
void main(){vec2 p=(screen_uv*2.-1.)*lens.xy;vec3 R=normalize((inverse_view*vec4(perspective?vec3(p,-1):vec3(0,0,-1),0)).xyz);vec3 room=mix(vec3(.12),vec3(.65),smoothstep(-.3,.8,R.y));float panel=exp(-pow((R.x+.45)/.22,4.))*smoothstep(-.2,.2,R.y);float window=exp(-pow((R.z-.6)/.25,4.))*smoothstep(-.1,.2,R.y);room+=vec3(2.8)*panel+vec3(2.2)*window;color=vec4(room*strength,1);}
