#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE_SET 3
#include "scene.glsl"
layout(location = 0) in vec2 at;
layout(location = 1) in flat vec2 what;
layout(location = 2) in vec3 where;
layout(location = 0) out vec4 colour;     // added to what is there

float Hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float Noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(Hash(i), Hash(i + vec2(1, 0)), f.x), mix(Hash(i + vec2(0, 1)), Hash(i + vec2(1, 1)), f.x), f.y);
}
float Cloud(vec2 p) { return 0.55 * Noise(p) + 0.3 * Noise(p * 2.1 + 3.0) + 0.15 * Noise(p * 4.3 + 7.0); }

void main() {
    float t = eye.w, n = what.y, fresh = right.w;
    vec3 c = vec3(0.0);
    if (what.x < 0.5) {                       // a candle's: a drop, blue at its foot
        float y = at.y * 0.5 + 0.5;
        float x = at.x - 0.35 * y * y * (Noise(vec2(t * 3.0 + n * 17.0, n)) - 0.5);
        float w = 0.62 * sqrt(max(y, 0.0)) * (1.0 - smoothstep(0.25, 1.0, y));
        float in_ = smoothstep(w, w * 0.35, abs(x)) * step(0.02, y);
        c = mix(vec3(0.30, 0.28, 0.9), vec3(4.6, 2.7, 0.95), smoothstep(0.02, 0.28, y)) * in_;
    } else if (what.x < 1.5) {                // the glow about it
        float r = length(at);
        c = vec3(1.0, 0.55, 0.20) * pow(max(1.0 - r, 0.0), 3.0) * 0.20 * fresh * Flicker(n);
    } else if (what.x < 2.5) {                // the fire
        float y = at.y * 0.5 + 0.5;
        vec2 q = vec2(at.x * 2.4 + n, y * 2.2 - t * 1.7);
        float f = Cloud(q + vec2(0.6 * Cloud(q * 0.7 + t * 0.2), 0.0));
        float edge = 1.0 - pow(abs(at.x), 2.2);
        float k = clamp(f * 1.75 * edge - y * 1.25 + 0.06, 0.0, 1.0) * smoothstep(0.0, 0.05, y);
        c = vec3(5.5, 2.1, 0.45) * pow(k, 1.5) + vec3(1.5, 1.2, 0.5) * pow(k, 4.0);
        c *= up.w * fresh;
    } else if (what.x > 3.5) {                // a torch's: a tongue that licks and tears at its end
        float y = at.y * 0.5 + 0.5, s = t * 1.9 + n * 13.0;
        float x = at.x + (Cloud(vec2(n * 7.0, y * 1.6 - s)) - 0.5) * 1.1 * y;
        float w = 0.62 * pow(max(y, 0.0) + 0.02, 0.35) * pow(max(1.0 - y, 0.0), 0.8) + 0.05;
        float f = Cloud(vec2(at.x * 2.2 + n * 5.0, y * 2.6 - s * 1.25));
        float k = clamp((1.0 - abs(x) / w) * 1.5 + (f - 0.52) * (0.8 + 2.4 * y), 0.0, 1.0) * smoothstep(0.0, 0.08, y) * smoothstep(1.0, 0.75, y);
        c = vec3(4.6, 1.55, 0.30) * pow(k, 1.6) + vec3(1.6, 1.7, 0.75) * pow(k, 4.0) * (1.0 - 0.5 * y);
        c *= mix(0.55, 1.0, fresh);
    } else {                                  // dust: seen where the sun is
        float r = length(at);
        c = mix(vec3(1.0, 0.85, 0.6), vec3(0.8, 0.9, 0.8), glow[1].w) * smoothstep(1.0, 0.2, r) * (0.05 + 0.9 * Through(where, 2.0)) * 0.55 * fresh * sun.w;
    }
    colour = vec4(c, 0.0);
}
