// Out of doors. What Scene's fields are there instead:
//   window[0]: the ground's place in the texture: u = x * x + y, v = z * z + w
//   window[1]: x: how high the water is; y: 1 while its mirror picture is drawn; zw: 1 / the picture's size
//   window[2]: xyz: 1 / how much the sun's shadow picture spans, to the side, up, and away
//   light[2]: where the ground is flat: about x z, so far to each side; light[3]: x: the ground's height, y: how large things are (the farm's: 1),
//             zw: between which heights far mountains go over into the sky
//   light[0], glow[1]: where the farmer (or the dog) and the cow stand, w: whether they are there; light[1], glow[2]: their own shadow pictures'
//             middle on the sun's, and how much larger they are; glow[3]: xy: which way she looks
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
    vec3 p = vec3(d.xz * 2.2 + vec2(eye.w * 0.0045, -eye.w * 0.003), d.y * 13.0);
    float a = Banks(p, 4), b = Banks(p * vec3(1.9, 1.9, 1.5) + a * 1.1, 6);
    float thick = smoothstep(0.26, 0.46, a * 0.7 + b * 0.32), lit = smoothstep(0.30, 0.72, b * 0.85 + a * 0.2);
    vec3 blue = mix(vec3(0.20, 0.25, 0.22), vec3(0.11, 0.155, 0.155), smoothstep(0.1, 0.8, d.y));
    vec3 cloud = mix(mix(vec3(0.095, 0.105, 0.075), vec3(0.30, 0.28, 0.15), smoothstep(0.0, 0.55, lit)), vec3(0.82, 0.71, 0.33), smoothstep(0.45, 1.0, lit));
    cloud = mix(cloud, vec3(0.70, 0.62, 0.30), 0.45 * smoothstep(0.24, 0.05, d.y));                           // brighter low down
    cloud += vec3(0.8, 0.55, 0.2) * pow(max(dot(d, sun.xyz), 0.0), 6.0) * lit * 0.5;
    return mix(blue, cloud, thick);
}
