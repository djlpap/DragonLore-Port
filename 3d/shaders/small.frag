#version 450
// Half as large, for the glow; the first time only what is bright.
layout(set = 2, binding = 0) uniform sampler2D from;
layout(std140, set = 3, binding = 0) uniform How { vec4 how; };   // xy: a pixel; z: 1 the first time
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;
void main() {
    vec3 c = vec3(0.0);
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            vec3 q = min(texture(from, uv + vec2(i, j) * how.xy * 1.2).rgb, vec3(8.0));
            c += q * float((2 - abs(i)) * (2 - abs(j)));
        }
    c /= 16.0;
    if (how.z > 0.5) c *= smoothstep(0.45, 1.4, max(c.r, max(c.g, c.b)));
    colour = vec4(c, 1.0);
}
