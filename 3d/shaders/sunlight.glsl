// The sun's shadows out of doors: its picture of how far off everything is, made once.
layout(set = 2, binding = 1) uniform sampler2DShadow sunNear;
layout(set = 2, binding = 2) uniform sampler2D sunDepth;
// The farmer has one of his own, made for each picture, as he moves: MAN units wide, about him.
layout(set = 2, binding = 3) uniform sampler2DShadow manNear;
layout(set = 2, binding = 4) uniform sampler2D manDepth;
const float MAN = 300.0;     // as in gpu.cpp
vec2 Disc(int i, int n, float turn) {
    float r = sqrt((float(i) + 0.5) / float(n)), a = float(i) * 2.39996323 + turn;
    return r * vec2(cos(a), sin(a));
}
float Turn(vec2 pixel) { return 6.2831853 * fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))); }
float ManShine(vec4 h, float turn) {
    if (light[0].w < 0.5) return 1.0;
    vec2 m = (h.xy - light[1].xy) * light[1].zw;
    if (max(abs(m.x), abs(m.y)) > 0.96) return 1.0;
    vec3 q = vec3(m.x * 0.5 + 0.5, 0.5 - m.y * 0.5, h.z);
    float sum = 0.0, many = 0.0;
    for (int k = 0; k < 8; k++) {
        float s = textureLod(manDepth, q.xy + Disc(k, 8, turn) * 11.0 / MAN, 0.0).r;
        if (s < q.z - 2.0 * window[2].z) sum += s, many += 1.0;
    }
    if (many == 0.0) return 1.0;
    float off = (q.z - sum / many) / window[2].z, wide = clamp(off * 0.045, 0.5, 11.0), seen = 0.0;
    for (int k = 0; k < 14; k++) seen += textureLod(manNear, vec3(q.xy + Disc(k, 14, turn) * wide / MAN, q.z - (1.2 + wide * 0.2) * window[2].z), 0.0);
    return seen / 14.0;
}
// How much of the sky's light comes to the ground beside him.
float BesideMan(vec3 p) {
    vec3 d = p - light[0].xyz;
    return 1.0 - light[0].w * 0.5 * exp(-(d.x * d.x + d.z * d.z) / 480.0) * smoothstep(40.0, 5.0, abs(d.y));
}
// How much of the sun comes to p. Behind thin clouds it is large: shadows soften quickly away from what casts them.
float Sunshine(vec3 p, vec3 n, float turn) {
    vec4 h = sunView * vec4(p + n * 2.5, 1.0);
    vec3 q = vec3(h.x * 0.5 + 0.5, 0.5 - h.y * 0.5, h.z);
    if (any(lessThan(q, vec3(0.002))) || any(greaterThan(q, vec3(0.998)))) return 1.0;
    float man = ManShine(h, turn);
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
