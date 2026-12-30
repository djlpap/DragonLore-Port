// The sun's shadows out of doors: its picture of how far off everything is, made once.
layout(set = 2, binding = 1) uniform sampler2DShadow sunNear;
layout(set = 2, binding = 2) uniform sampler2D sunDepth;
// The farmer (or the dog) and the cow have their own, made for each picture, as they move; side by side, so many units wide about each.
layout(set = 2, binding = 3) uniform sampler2DShadow manNear;
layout(set = 2, binding = 4) uniform sampler2D manDepth;
const float MAN[2] = float[2](300.0, 460.0);     // as in gpu.cpp
vec2 Disc(int i, int n, float turn) {
    float r = sqrt((float(i) + 0.5) / float(n)), a = float(i) * 2.39996323 + turn;
    return r * vec2(cos(a), sin(a));
}
float Turn(vec2 pixel) { return 6.2831853 * fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))); }
float ManShine(vec4 h, float turn, int who) {
    vec4 there = who == 0 ? light[0] : glow[1], on = who == 0 ? light[1] : glow[2];
    if (there.w < 0.5) return 1.0;
    vec2 m = (h.xy - on.xy) * on.zw;
    if (max(abs(m.x), abs(m.y)) > 0.92) return 1.0;
    vec3 q = vec3(m.x * 0.25 + 0.25 + 0.5 * float(who), 0.5 - m.y * 0.5, h.z);
    vec2 one = vec2(0.5, 1.0) / MAN[who];
    float sum = 0.0, many = 0.0;
    for (int k = 0; k < 8; k++) {
        float s = textureLod(manDepth, q.xy + Disc(k, 8, turn) * 11.0 * one, 0.0).r;
        if (s < q.z - 2.0 * window[2].z) sum += s, many += 1.0;
    }
    if (many == 0.0) return 1.0;
    float off = (q.z - sum / many) / window[2].z, wide = clamp(off * 0.045, 0.5, 11.0), seen = 0.0;
    for (int k = 0; k < 14; k++) seen += textureLod(manNear, vec3(q.xy + Disc(k, 14, turn) * wide * one, q.z - (1.2 + wide * 0.2) * window[2].z), 0.0);
    return seen / 14.0;
}
// How much of the sky's light comes to the ground beside them.
float BesideMan(vec3 p) {
    vec3 d = p - light[0].xyz, e = p - glow[1].xyz;
    float along = dot(e.xz, glow[3].xy), side = dot(e.xz, vec2(glow[3].y, -glow[3].x)), under = max(abs(along) - 75.0, 0.0);
    return (1.0 - light[0].w * 0.5 * exp(-(d.x * d.x + d.z * d.z) / 480.0) * smoothstep(40.0, 5.0, abs(d.y)))
         * (1.0 - glow[1].w * 0.42 * exp(-side * side / 1500.0 - under * under / 900.0) * smoothstep(60.0, 8.0, abs(e.y)));
}
// How much of the sun comes to p. Behind thin clouds it is large: shadows soften quickly away from what casts them.
float Sunshine(vec3 p, vec3 n, float turn) {
    vec4 h = sunView * vec4(p + n * 2.5, 1.0);
    vec3 q = vec3(h.x * 0.5 + 0.5, 0.5 - h.y * 0.5, h.z);
    if (any(lessThan(q, vec3(0.002))) || any(greaterThan(q, vec3(0.998)))) return 1.0;
    float man = min(ManShine(h, turn, 0), ManShine(h, turn, 1));
    float sum = 0.0, many = 0.0;
    for (int k = 0; k < 8; k++) {
        float s = textureLod(sunDepth, q.xy + Disc(k, 8, turn) * 22.0 * window[2].xy, 0.0).r;
        if (s < q.z - 3.0 * window[2].z) sum += s, many += 1.0;
    }
    if (many == 0.0) return man;
    float off = (q.z - sum / many) / window[2].z, wide = clamp(off * 0.035, 1.6, 26.0), seen = 0.0;
    for (int k = 0; k < 14; k++) seen += textureLod(sunNear, vec3(q.xy + Disc(k, 14, turn) * wide * window[2].xy, q.z - (1.5 + wide * 0.15) * window[2].z), 0.0);
    return min(man, seen / 14.0);
}
// The light: from the sky all round, bluer from above, and the sun's.
vec3 Daylight(float up_, float sunny) {
    return mix(vec3(0.62, 0.64, 0.56), vec3(0.74, 0.82, 0.86), up_ * 0.5 + 0.5) + vec3(1.75, 1.36, 0.80) * sunny * sun.w;
}
// Haze, thicker with the distance, warm towards the sun.
vec3 Far(vec3 c, vec3 p, float much) {
    vec3 d = p - eye.xyz;
    float l = length(d), k = 1.0 - exp(-l * 0.00011 * much);
    return mix(c, mix(vec3(0.078, 0.095, 0.090), vec3(0.15, 0.15, 0.105), pow(max(dot(d / l, sun.xyz), 0.0), 5.0) * right.w), k);
}
