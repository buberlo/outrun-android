#version 450
layout(set=1,binding=0) uniform VS { vec4 position; };
void main() {
    vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    gl_Position = vec4(p*2.0-1.0,position.z,1);
}
