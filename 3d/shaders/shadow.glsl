// Shadows, from pictures of how far off things are that each light had made when the program started
// (nothing in the room moves, but the flames). Sharp where a thing touches what its shadow falls on, softer further off.
layout(set = 2, binding = 1) uniform samplerCubeArrayShadow lampNear;
layout(set = 2, binding = 2) uniform samplerCubeArray lampDepth;
layout(set = 2, binding = 3) uniform sampler2DShadow sunNear;
layout(set = 2, binding = 4) uniform sampler2D sunDepth;

const float NEAR = 2.0, FAR = 1600.0;           // as in gpu.cpp
const int TAPS = 14;

// Points spread evenly over a disc, turned for each point of the picture.
vec2 Disc(int i, int n, float turn) {
    float r = sqrt((float(i) + 0.5) / float(n)), a = float(i) * 2.39996323 + turn;
    return r * vec2(cos(a), sin(a));
}
float Turn(vec2 pixel) { return 6.2831853 * fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))); }
float Major(vec3 d) { vec3 a = abs(d); return max(a.x, max(a.y, a.z)); }
float Stored(float z) { return FAR / (FAR - NEAR) * (1.0 - NEAR / z); }

// How much of lamp i's light comes to p; n: the surface's own direction there.
float Lamp(int i, vec3 p, vec3 n, float turn) {
    vec3 from = light[i].xyz;
    float far = length(p - from), size = i == int(walls.w) - 1 ? 13.0 : 1.7;      // the fire is a large light
    vec3 d = p + n * (0.35 + 0.006 * far) - from;
    vec3 a = normalize(abs(d.y) < 0.9 * far ? cross(d, vec3(0, 1, 0)) : cross(d, vec3(1, 0, 0))), b = normalize(cross(d, a));
    // What stands before it, and how far off on average.
    float wide = min(size * 4.0, 0.16 * far), sum = 0.0, many = 0.0;
    for (int k = 0; k < 8; k++) {
        vec2 o = Disc(k, 8, turn) * wide;
        vec3 q = d + a * o.x + b * o.y;
        float z = Major(q), s = NEAR / (1.0 - textureLod(lampDepth, vec4(q, float(i)), 0.0).r * (FAR - NEAR) / FAR);
        if (s < z - 0.8) sum += s / z, many += 1.0;
    }
    if (many == 0.0) return 1.0;
    float at_ = sum / many, off = (1.0 - at_) / max(at_, 0.05);      // so much larger than itself is what the light does at its edges
    float t = eye.w, own = float(i) * 5.1;
    vec3 sway = vec3(sin(t * 2.3 + own) * sin(t * 1.1 + own * 2.0), 0.4 * sin(t * 3.7 + own), sin(t * 1.9 + own * 1.7)) * size * 0.35;
    if (light[i].w > 0.0) d -= sway * min(off, 1.5);
    wide = clamp(size * off, 0.004 * far, 0.16 * far);
    float seen = 0.0;
    for (int k = 0; k < TAPS; k++) {
        vec2 o = Disc(k, TAPS, turn) * wide;
        vec3 q = d + a * o.x + b * o.y;
        seen += texture(lampNear, vec4(q, float(i)), Stored(Major(q) - 0.45));
    }
    return seen / float(TAPS);
}

vec3 SunPlace(vec3 p) { vec4 q = sunView * vec4(p, 1.0); return vec3(q.x * 0.5 + 0.5, 0.5 - q.y * 0.5, q.z); }

// Whether something in the room keeps the sun from p (the windows' edges: Through).
float Sunny(vec3 p) {
    vec3 q = SunPlace(p);
    return textureLod(sunNear, vec3(q.xy, q.z - 0.0004), 0.0);
}
float SunSoft(vec3 p, vec3 n, float turn) {
    vec3 q = SunPlace(p + n * 0.8);
    float sum = 0.0, many = 0.0;
    for (int k = 0; k < 6; k++) {
        float s = textureLod(sunDepth, q.xy + Disc(k, 6, turn) * 0.004, 0.0).r;
        if (s < q.z - 0.0008) sum += s, many += 1.0;
    }
    if (many == 0.0) return 1.0;
    float wide = clamp((q.z - sum / many) * 0.028, 0.0005, 0.008), seen = 0.0;
    for (int k = 0; k < TAPS; k++) seen += textureLod(sunNear, vec3(q.xy + Disc(k, TAPS, turn) * wide, q.z - 0.0005), 0.0);
    return seen / float(TAPS);
}
