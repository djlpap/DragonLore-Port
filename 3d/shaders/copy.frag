#version 450
layout(set = 2, binding = 0) uniform sampler2D from;
layout(std140, set = 3, binding = 0) uniform How { vec4 how; };   // x: how much of it is seen
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;
void main() { vec4 c = texture(from, uv); colour = vec4(c.rgb, c.a * how.x); }
