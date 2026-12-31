#version 450
// The finished picture: glow added, and light of any strength brought into what a screen can show.
layout(set = 2, binding = 0) uniform sampler2D scene;
layout(set = 2, binding = 1) uniform sampler2D glow1;
layout(set = 2, binding = 2) uniform sampler2D glow2;
layout(set = 2, binding = 3) uniform sampler2D glow3;
layout(set = 2, binding = 4) uniform sampler2D glow4;
layout(std140, set = 3, binding = 0) uniform How { vec4 how; };   // x: the new light; y: brighter; z: seconds; w: less than 0: so dark; more: so red its edges
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;
void main() {
    vec3 c = texture(scene, uv).rgb;
    c += (texture(glow1, uv).rgb * 0.30 + texture(glow2, uv).rgb * 0.26 + texture(glow3, uv).rgb * 0.22 + texture(glow4, uv).rgb * 0.18) * how.x;
    c *= how.y;
    vec3 soft = c * (1.0 + c / 9.0) / (1.0 + c * 0.55);     // rolls off only what is bright
    c = mix(c, soft, how.x);
    vec2 d = uv - 0.5;
    c *= 1.0 - how.x * 0.45 * dot(d, d);
    c = mix(12.92 * c, 1.055 * pow(max(c, 0.0), vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c));
    c *= 1.0 + min(how.w, 0.0);
    c = mix(c, vec3(0.50, 0.02, 0.01), max(how.w, 0.0) * smoothstep(0.05, 0.5, dot(d, d) * 1.4));
    // A trace of noise, against bands in the dark.
    c += (fract(sin(dot(gl_FragCoord.xy + how.z, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    colour = vec4(c, 1.0);
}
