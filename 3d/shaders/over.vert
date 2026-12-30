#version 450
// A rectangle of the picture: xy its corner, zw its size, all of 0 to 1 from the top left.
layout(std140, set = 1, binding = 0) uniform Place { vec4 place; };
layout(location = 0) out vec2 uv;
void main() {
    uv = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
    vec2 p = place.xy + uv * place.zw;
    gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);
}
