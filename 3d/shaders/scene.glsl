// What all of a picture shares (Scene in gpu.cpp). Lights: xyz, w: how far they reach; and their colour.
layout(std140, set = SCENE_SET, binding = 0) uniform Scene {
    mat4 view;
    vec4 eye;          // w: seconds
    vec4 right, up;    // the camera's; right.w: how much of the new light there is, 0 the pictures as painted; up.w: the fire
    vec4 sun;          // towards it; w: how strong
    vec4 window[3];    // the left wall's: z from and to, y from and to (out of doors other things: land.glsl)
    vec4 walls;        // x of the left wall (z of that ahead), whether the windows are ahead, y of the floor, lights
    vec4 light[12];    // (w less than 0: as far, but it stands quite still)
    vec4 glow[12];     // the first's w: how much of the shadows there is; the second's: whether a grey day comes in, not the sun; the third's: how little of that comes round corners;
                       // the fourth's: 1 while the picture that a polished floor mirrors is drawn; the next two's: 1 / that picture's size
    mat4 sunView;      // the room as the sun sees it
    vec4 spark[4];     // lights that fly about: where, and how far they reach; no shadows are made for them. The first 0: no more
    vec4 ember[4];     // and their colours
};
#ifdef SHADOWS
#include "shadow.glsl"
#endif
// Light and flames never stand quite still. n: another for each.
float Flicker(float n) {
    float t = eye.w;
    return 0.90 + 0.06 * sin(t * 9.1 + n * 7.3) * sin(t * 5.3 + n * 2.1) + 0.04 * sin(t * 23.0 + n * 11.0);
}
// How much sun comes to p through the left wall's windows (walls.y 1: through those of the wall ahead); soft: how soft its edges are.
float Through(vec3 p, float soft) {
    vec3 way = sun.xyz;
    if (walls.y > 0.5) p = p.zyx, way = way.zyx;
    float t = (walls.x - p.x) / way.x;
    if (t < 0.0) return 0.0;
    vec3 h = p + way * t;
    float s = 0.0, e = soft * (2.0 + 0.02 * t);
    for (int i = 0; i < 3; i++) {
        vec4 w = window[i];
        s += smoothstep(w.x - e, w.x + e, h.z) * (1.0 - smoothstep(w.y - e, w.y + e, h.z)) *
             smoothstep(w.z - e, w.z + e, h.y) * (1.0 - smoothstep(w.w - e, w.w + e, h.y));
    }
    return s;
}
// The haze in the sun between the eye and p, looked at in steps, each picture point's a little shifted.
vec3 Haze(vec3 p, vec2 pixel) {
    if (right.w <= 0.0) return vec3(0.0);
    vec3 d = p - eye.xyz;
    float far = min(length(d), 1300.0);
    d = normalize(d);
    if (d.y > 0.0) far = min(far, max((glow[1].w > 0.5 ? 107.0 : 66.0) - eye.y, 0.0) / d.y);   // there is none higher up
    const int STEPS = 36;
    float each = far / float(STEPS), s = 0.0;
    float shift = fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
    for (int i = 0; i < STEPS; i++) {
        float a = (float(i) + shift) * each;
        vec3 q = eye.xyz + d * a;
        float thick = 0.8 + 0.25 * sin(q.x * 0.021 + eye.w * 0.13) * sin(q.y * 0.031 - eye.w * 0.09 + q.z * 0.017);
        float k = Through(q, 3.0) * thick * smoothstep(5.0, 80.0, a);
#ifdef SHADOWS
        if (k > 0.01 && glow[0].w > 0.0) k *= mix(1.0, Sunny(q), glow[0].w);
#endif
        s += k;
    }
    float at_ = pow(max(dot(d, sun.xyz), 0.0), 3.0);     // more when one looks toward the sun
    return mix(vec3(1.0, 0.66, 0.31), vec3(0.20, 0.225, 0.20), glow[1].w) * s * each * (0.00036 + 0.0007 * at_) * sun.w * right.w;
}
