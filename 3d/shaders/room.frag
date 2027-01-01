#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE_SET 3
#define SHADOWS
#include "scene.glsl"
layout(set = 2, binding = 0) uniform sampler2D paint;   // the views' pictures; a: how light it is painted round about
layout(set = 2, binding = 5) uniform sampler2D mirror;  // the room as a polished floor shows it
layout(location = 0) centroid in vec3 at;
layout(location = 1) centroid in vec3 normal;
layout(location = 2) centroid in vec2 uv;
layout(location = 3) in flat int material;
layout(location = 0) out vec4 colour;

// n: with the grain's bumps; flat_: without; shadows: whether there are any.
vec3 Lights(vec3 n, vec3 flat_, vec3 v, float gloss, bool shadows) {
    float turn = Turn(gl_FragCoord.xy);
    vec3 sum = vec3(0.0);
    for (int i = 0; i < int(walls.w); i++) {
        vec3 d = light[i].xyz - at;
        float far = length(d), k = max(1.0 - far / abs(light[i].w), 0.0);
        if (k <= 0.0) continue;
        d /= far;
        if (gl_FragCoord.z < 0.04) far = max(far, 130.0);     // (one's own hand is not blinded by a lamp that one stands at)
        float fall = k * k / (1.0 + far * far * (i == int(walls.w) - 1 ? 0.000012 : 0.0006));   // (the fire is large, and carries far)
        if (i == int(walls.w) - 1) fall *= mix(0.30, 1.0, smoothstep(40.0, 190.0, far));      // (nor does it blind close by)
        float shine = pow(max(dot(n, normalize(d + v)), 0.0), 40.0) * gloss;
        float open = 1.0;
        if (shadows && fall > 0.0004) open = mix(1.0, dot(flat_, d) > -0.05 ? Lamp(i, at, flat_, turn) : 0.0, glow[0].w);
        // (some light comes back from the walls into the shadow)
        sum += glow[i].rgb * fall * ((max(dot(n, d), 0.0) * 0.8 + shine) * open + 0.2 * mix(0.45, 1.0, open)) * (light[i].w > 0.0 ? Flicker(float(i)) : 0.94);
    }
    for (int i = 0; i < 4 && spark[i].w > 0.0; i++) {
        vec3 d = spark[i].xyz - at;
        float far = length(d), k = max(1.0 - far / spark[i].w, 0.0);
        d /= max(far, 0.01);
        if (gl_FragCoord.z < 0.04) far = max(far, 130.0);
        float shine = pow(max(dot(n, normalize(d + v)), 0.0), 40.0) * gloss;
        sum += ember[i].rgb * k * k / (1.0 + far * far * 0.0006) * (max(dot(n, d), 0.0) * 0.8 + shine + 0.14) * Flicker(float(i) + 20.0);
    }
    return sum;
}

void main() {
    if (glow[3].w > 0.5 && at.y < walls.z + 0.4) discard;       // (nothing under the floor is mirrored in it)
    vec3 v = normalize(eye.xyz - at), n = normalize(normal);
    if (dot(n, v) < 0.0) n = -n;
    float fresh = right.w;
    if (material == 1) {                     // glass, green
        float rim = pow(1.0 - max(dot(n, v), 0.0), 2.0);
        vec3 l = Lights(n, n, v, 9.0, false) * fresh;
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
    if (material == 7 || material == 12) c *= length(normal);  // (made of a piece of a picture: some darker than others)
    float about = pow(t.a, 2.2);             // the light painted there, to be taken off: what is left is the thing's own colour
    vec3 own = clamp(c / (about + 0.007), 0.0, 1.8) * 0.36;
    own = mix(vec3(0.10, 0.075, 0.055), own, smoothstep(0.0, 0.0011, about));   // (pitch black: there is no telling its colour)
    // All a little paler, as firelight is red enough.
    own = mix(vec3(dot(own, vec3(0.3, 0.55, 0.15))), own, glow[1].w > 0.5 ? 0.55 : 0.80);
    // What is light in the picture stands out a little: cracks and grain catch the new light.
    float h = dot(c, vec3(0.4)) / (about + 0.02);
    vec3 dx = dFdx(at), dy = dFdy(at), a = cross(dy, n), b = cross(n, dx);
    float area = dot(dx, a);
    vec3 slope = (dFdx(h) * a + dFdy(h) * b) * sign(area) / max(abs(area), 1e-5);
    vec3 m = normalize(n - clamp(slope, -1.2, 1.2) * 0.55 * smoothstep(900.0, 60.0, length(eye.xyz - at)));
    bool shadows = glow[0].w > 0.0;
    vec3 l = fresh > 0.0 ? Lights(m, n, v, 0.25, shadows) : vec3(0.0);
    float s = Through(at + n * 0.5, 1.0) * max(dot(m, sun.xyz), 0.0) * sun.w;
    if (s > 0.001 && shadows && fresh > 0.0) s *= mix(1.0, SunSoft(at, n, Turn(gl_FragCoord.xy)), glow[0].w);
    l += mix(vec3(1.0, 0.80, 0.50), vec3(0.86, 0.95, 0.84), glow[1].w) * s * (1.0 - 0.45 * glow[0].w);
    if (glow[1].w > 0.5) {                   // the grey day at the passage's end: from all of the opening, less further in
        float in_ = max(at.z - walls.x, 0.0);
        float aside = max(abs(at.x - 0.5 * (window[0].x + window[0].y)) - 0.5 * (window[0].y - window[0].x), 0.0) * glow[2].w;
        l += vec3(0.62, 0.70, 0.64) * (0.30 + 0.70 * max(-m.z, 0.0) + 0.15 * m.y) / (1.0 + in_ * in_ * 0.000009 + aside * aside * 0.0001);
    }
    if (gl_FragCoord.z < 0.04) l = min(l, vec3(0.42, 0.42, 0.40));      // (nor by the day, which stands right behind one)
    // The far side of things is no lighter than it was: what was painted stays under it all.
    colour = vec4(c * mix(1.0, 0.95 - 0.50 * glow[0].w, fresh) + own * l * fresh * (1.0 + 1.7 * glow[0].w) + Haze(at, gl_FragCoord.xy), 1.0);
    if (material == 13 && glow[4].w > 0.0) {  // polished: the flatter one looks, the more it mirrors; its joints less
        float turn = Turn(gl_FragCoord.xy), far = length(eye.xyz - at);
        vec2 to = gl_FragCoord.xy * vec2(glow[4].w, glow[5].w) + (m.xz - n.xz) * 0.02;
        vec3 r = vec3(0.0);
        for (int i = 0; i < 6; i++) r += min(textureLod(mirror, to + Disc(i, 6, turn) * vec2(glow[4].w / glow[5].w, 1.0) * 0.0035, 0.0).rgb, vec3(3.0));
        float k = fresh * mix(0.20, 0.72, pow(1.0 - max(dot(n, v), 0.0), 2.5)) * smoothstep(0.35, 0.8, h);
        colour.rgb = mix(colour.rgb, r / 6.0, k);
    }
}
