// Out of doors. What Scene's fields are there instead:
//   window[0]: the ground's place in the texture: u = x * x + y, v = z * z + w
//   window[1]: x: how high the water is; y: 1 while its mirror picture is drawn; zw: 1 / the picture's size
//   window[2]: xyz: 1 / how much the sun's shadow picture spans, to the side, up, and away
#include "scene.glsl"
float Hash(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float Noise(vec2 p) {
    vec2 i = floor(p), f = p - i;
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(Hash(i), Hash(i + vec2(1, 0)), f.x), mix(Hash(i + vec2(0, 1)), Hash(i + vec2(1, 1)), f.x), f.y);
}
float Clouds(vec2 p, int n) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < n; i++) s += a * Noise(p), p = mat2(1.6, 1.2, -1.2, 1.6) * p + 7.3, a *= 0.5;
    return s;
}
// The wind goes over the farm in waves. p: where; how: how much it takes the thing along.
vec3 Wind(vec3 p, float how) {
    float t = eye.w, gust = 0.55 + 0.45 * sin(dot(p.xz, vec2(0.0021, -0.0016)) + t * 0.55) * sin(p.x * 0.0009 + t * 0.23);
    vec3 d = vec3(0.75, 0.0, -0.66) * (5.0 + 8.0 * gust * (0.6 + 0.4 * sin(t * 1.7 + dot(p.xz, vec2(0.013, 0.017)))));
    d += vec3(sin(t * 4.1 + p.x * 0.11 + p.y * 0.07), 0.6 * sin(t * 5.3 + p.z * 0.13), sin(t * 4.7 + p.z * 0.09 + p.y * 0.05)) * 2.2 * gust;
    return d * how;
}
float Noise3(vec3 p) {
    float i = floor(p.z), f = p.z - i;
    f = f * f * (3.0 - 2.0 * f);
    return mix(Noise(p.xy + i * 37.7), Noise(p.xy + (i + 1.0) * 37.7), f);
}
float Banks(vec3 p, int n) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < n; i++) s += a * Noise3(p), p = vec3(mat2(1.62, 1.22, -1.22, 1.62) * p.xy, p.z * 1.9) + 5.1, a *= 0.5;
    return s;
}
// The evening sky in direction d: long banks of cloud, lit yellow from below.
vec3 Sky(vec3 d) {
    d = normalize(d);
    vec3 p = vec3(d.xz * 3.0 + vec2(eye.w * 0.0045, -eye.w * 0.003), d.y * 12.0);
    float a = Banks(p, 4), b = Banks(p * vec3(2.1, 2.1, 1.9) + a * 2.4, 5);
    float thick = smoothstep(0.30, 0.50, a * 0.6 + b * 0.42), lit = smoothstep(0.46, 0.74, b * 0.75 + a * 0.35);
    vec3 blue = mix(vec3(0.17, 0.22, 0.20), vec3(0.10, 0.145, 0.15), smoothstep(0.1, 0.8, d.y));
    vec3 cloud = mix(mix(vec3(0.10, 0.115, 0.085), vec3(0.36, 0.33, 0.17), smoothstep(0.0, 0.5, lit)), vec3(0.90, 0.78, 0.35), smoothstep(0.42, 0.95, lit));
    cloud += vec3(0.8, 0.55, 0.2) * pow(max(dot(d, sun.xyz), 0.0), 6.0) * lit * 0.6;
    return mix(blue, cloud, thick);
}
