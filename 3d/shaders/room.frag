#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE_SET 3
#include "scene.glsl"
layout(set = 2, binding = 0) uniform sampler2D paint;   // the views' pictures; a: how light it is painted round about
layout(location = 0) in vec3 at;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
layout(location = 3) in flat int material;
layout(location = 0) out vec4 colour;

vec3 Lights(vec3 n, vec3 v, float gloss) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < int(walls.w); i++) {
        vec3 d = light[i].xyz - at;
        float far = length(d), k = max(1.0 - far / light[i].w, 0.0);
        if (k <= 0.0) continue;
        d /= far;
        float fall = k * k / (1.0 + far * far * 0.0009);
        float shine = pow(max(dot(n, normalize(d + v)), 0.0), 40.0) * gloss;
        sum += glow[i].rgb * fall * (max(dot(n, d), 0.0) * 0.8 + 0.2 + shine) * Flicker(float(i));
    }
    return sum;
}

void main() {
    vec3 v = normalize(eye.xyz - at), n = normalize(normal);
    if (dot(n, v) < 0.0) n = -n;
    float fresh = right.w;
    if (material == 1) {                     // glass, green
        float rim = pow(1.0 - max(dot(n, v), 0.0), 2.0);
        vec3 l = Lights(n, v, 9.0) * fresh;
        colour = vec4(vec3(0.035, 0.085, 0.045) * (0.5 + 1.2 * rim) + l * vec3(0.09, 0.13, 0.08), 0.30 + 0.45 * rim);
        return;
    }
    if (material == 2) {                     // wax, lit from within near the flame
        colour = vec4(vec3(0.60, 0.50, 0.32) * (0.55 + fresh * 0.5) + vec3(0.9, 0.5, 0.2) * fresh * 0.35, 1.0);
        return;
    }
    vec4 t = texture(paint, uv);
    if (material == 4) {                     // sky and hills
        colour = vec4(t.rgb * (1.0 + 1.1 * fresh) + Haze(at, gl_FragCoord.xy), 1.0);
        return;
    }
    vec3 c = t.rgb;                          // (already linear)
    float about = pow(t.a, 2.2);             // the light painted there, to be taken off: what is left is the thing's own colour
    vec3 own = clamp(c / (about + 0.012), 0.0, 1.8) * 0.36;
    own = mix(vec3(dot(own, vec3(0.3, 0.55, 0.15))) * vec3(1.05, 1.0, 0.9), own, smoothstep(0.001, 0.02, about));   // (near black there is no telling its colour)
    // What is light in the picture stands out a little: cracks and grain catch the new light.
    float h = dot(c, vec3(0.4)) / (about + 0.02);
    vec3 dx = dFdx(at), dy = dFdy(at), a = cross(dy, n), b = cross(n, dx);
    float area = dot(dx, a);
    vec3 slope = (dFdx(h) * a + dFdy(h) * b) * sign(area) / max(abs(area), 1e-5);
    vec3 m = normalize(n - clamp(slope, -1.2, 1.2) * 0.55 * smoothstep(900.0, 60.0, length(eye.xyz - at)));
    vec3 l = Lights(m, v, 0.25);
    float s = Through(at + n * 0.5, 1.0) * max(dot(m, sun.xyz), 0.0) * sun.w;
    l += vec3(1.0, 0.80, 0.50) * s;
    // The far side of things is no lighter than it was: what was painted stays under it all.
    colour = vec4(c * mix(1.0, 0.95, fresh) + own * l * fresh + Haze(at, gl_FragCoord.xy), 1.0);
}
