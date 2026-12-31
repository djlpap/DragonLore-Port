#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE_SET 3
#include "land.glsl"
layout(set = 2, binding = 0) uniform sampler2D paint;
#include "sunlight.glsl"
layout(set = 2, binding = 5) uniform sampler2D mirror;   // the scene as the pond shows it
layout(location = 0) centroid in vec3 at;
layout(location = 1) centroid in vec3 normal;
layout(location = 2) centroid in vec2 uv;
layout(location = 3) in flat int material;
layout(location = 4) centroid in float sway;
layout(location = 0) out vec4 colour;

vec2 Slope(vec2 p, float k) {   // of a noise, for bumps
    const float E = 0.35;
    float a = Clouds(p * k, 3), b = Clouds((p + vec2(E / k, 0)) * k, 3), c = Clouds((p + vec2(0, E / k)) * k, 3);
    return vec2(b - a, c - a) / E;
}

void main() {
    float fresh = right.w;
    bool shadows = glow[0].w > 0.0, mirrored = window[1].y > 0.5;
    if (mirrored && at.y < window[1].x) discard;
    vec3 v = normalize(eye.xyz - at), n = normalize(normal);
    float shade = length(normal);                                                                            // (its length: how dark the thing is)
    if (material == 11) { colour = vec4(Sky(at - eye.xyz), 1.0); return; }                                   // the sky
    if (material == 10) {                                                                                     // the mountains
        vec4 p = texture(paint, uv);
        if (sway > 0.98 && p.a < 0.5) discard;                                                                // (over near ones: what is behind them)
        vec3 c = p.rgb;
        float up_ = sway > 0.98 ? 0.0 : max(smoothstep(light[3].z, light[3].w, at.y), smoothstep(0.0, 0.98, sway));
        if (glow[4].y > 0.5) c = mix(pow(light[4].rgb, vec3(2.2)), c, smoothstep(-0.001, 0.020, (at.y - eye.y) / distance(at.xz, eye.xz)));   // (at its foot it is mist, as the ground before it)
        else c *= 1.0 + 0.12 * fresh;
        colour = vec4(mix(c, Sky(at - eye.xyz), up_), 1.0);
        return;
    }
    float turn = Turn(gl_FragCoord.xy), far = length(eye.xyz - at);
    if (material == 6) {                                                                                      // water
        vec3 c = texture(paint, uv).rgb;
        if (fresh <= 0.0) { colour = vec4(c, smoothstep(0.02, 0.1, sway)); return; }
        float t = eye.w * 9.0, calm = 1.0 / (1.0 + far * 0.0016);
        vec2 s = Slope(at.xz + vec2(t, -t * 0.6), 0.021) + Slope(at.xz * mat2(0.8, 0.6, -0.6, 0.8) - vec2(t * 0.7, t), 0.047) * 0.6 + Slope(at.zx + t * 1.3, 0.11) * 0.35;
        vec3 m = normalize(vec3(-s.x * 0.11 * calm, 1.0, -s.y * 0.11 * calm));
        float look = max(dot(m, v), 0.0), rim = 0.05 + 0.95 * pow(1.0 - look, 4.0);
        vec3 r = textureLod(mirror, gl_FragCoord.xy * window[1].zw + vec2(m.x, m.z) * vec2(0.35, 0.55), 0.0).rgb;
        float sunny = shadows ? mix(1.0, Sunshine(at, vec3(0, 1, 0), turn), glow[0].w) : 1.0;
        vec3 deep = vec3(0.17, 0.32, 0.27) * (0.55 + 0.45 * sunny) * mix(1.4, 0.75, sway);
        vec3 l = mix(deep, r * vec3(1.45, 1.62, 1.55) + vec3(0.04, 0.085, 0.07), rim) + c * 0.18;
        l += vec3(1.0, 0.92, 0.6) * smoothstep(0.62, 0.80, Noise(at.xz * vec2(0.16, 0.4) + t * 0.31) * (0.6 + 0.8 * Noise(at.xz * 0.011 - t * 0.02))) * 0.55 * rim * sunny;   // glitter
        l += vec3(1.6, 1.25, 0.7) * pow(max(dot(reflect(-v, m), sun.xyz), 0.0), 420.0) * 0.8 * sunny;
        float shore = sway + 0.10 * (Noise(at.xz * 0.05 + eye.w * 0.25) - 0.5);
        l += vec3(0.30, 0.33, 0.28) * smoothstep(0.10, 0.03, abs(shore - 0.09)) * 0.35;                       // a pale line where it touches the ground
        colour = vec4(l, smoothstep(0.015, 0.09, sway) * mix(0.72, 1.0, clamp(rim + sway, 0.0, 1.0)));
        return;
    }
    if (dot(n, v) < 0.0) n = -n;
    vec4 t = texture(paint, uv);
    vec3 c = t.rgb * shade, m = n;
    float thin = 0.0, haze = 0.0;
    if (material == 5) {                                                                                      // the ground, with more to see than the pictures have
        float close = smoothstep(1100.0, 80.0, far);
        if (close > 0.0 && fresh > 0.0) {
            float fine = Clouds(at.xz * 0.11, 4) * 0.6 + Clouds(at.xz * 0.45, 3) * 0.4;
            c *= mix(1.0, 0.55 + 0.95 * fine, close * 0.75 * fresh);
            vec2 s = Slope(at.xz, 0.13) * 0.6 + Slope(at.xz, 0.5) * 0.4;
            m = normalize(n - vec3(s.x, 0.0, s.y) * 0.55 * close * fresh);
        }
    } else if (material == 7) {                                                                               // bark and planks
        haze = 1.0;
        float h = dot(c, vec3(0.4)) / (t.a + 0.02);
        vec3 dx = dFdx(at), dy = dFdy(at), a = cross(dy, n), b = cross(n, dx);
        float area = dot(dx, a);
        vec3 s = (dFdx(h) * a + dFdy(h) * b) * sign(area) / max(abs(area), 1e-5);
        m = normalize(n - clamp(s, -1.0, 1.0) * 0.5 * fresh * smoothstep(700.0, 60.0, far));
    } else if (material == 8) c = mix(c, vec3(0.055, 0.062, 0.020) * shade, 0.45) * 0.72, thin = 0.55, haze = 1.0;                           // long leaves
    else if (material == 9) c = mix(c, vec3(0.050, 0.060, 0.022) * shade, 0.55), thin = 0.75, haze = 0.6;                             // the trees' leaves
    else {                                                                                                    // walls and roof, as painted
        float h = dot(c, vec3(0.4)) / (pow(t.a, 2.2) + 0.02);
        vec3 dx = dFdx(at), dy = dFdy(at), a = cross(dy, n), b = cross(n, dx);
        float area = dot(dx, a);
        vec3 s = (dFdx(h) * a + dFdy(h) * b) * sign(area) / max(abs(area), 1e-5);
        m = normalize(n - clamp(s, -1.0, 1.0) * 0.4 * fresh * smoothstep(900.0, 60.0, far));
    }
    float face = dot(m, sun.xyz), open = 1.0;
    if (shadows && fresh > 0.0 && (face > 0.0 || thin > 0.0)) open = mix(1.0, Sunshine(at, thin > 0.0 ? vec3(0) : n, turn), glow[0].w);
    vec3 l = Daylight(m.y, max(face, 0.0) * open);
    if (thin > 0.0) l += vec3(1.1, 1.15, 0.35) * thin * max(-face, 0.0) * open * sun.w;                       // the sun shines through leaves
    if (material == 7 || thin > 0.0) l *= mix(0.55, 1.0, smoothstep(light[3].x + 0.3, light[3].x + 41.3 * light[3].y, at.y) * 0.5 + 0.5);        // (darker near the ground)
    if (material == 0 || material == 12) l = mix(l, vec3(1.0), 0.35);                                                            // (these have their own light painted in)
    if (material == 5) l *= mix(1.0, BesideMan(at), glow[0].w);
    c *= mix(vec3(1.0), l, fresh);
    if (material == 12) {                                                                                     // white hair in full sun stays hair, not a lamp
        float top = max(c.r, max(c.g, c.b)), over = max(top - 0.40, 0.0);
        c *= mix(1.0, (min(top, 0.40) + 0.40 * over / (over + 0.40)) / max(top, 1e-4), fresh);
    }
    if (thin > 0.0) c += vec3(0.20, 0.17, 0.10) * pow(max(dot(m, normalize(sun.xyz + v)), 0.0), 30.0) * open * fresh;
    colour = vec4(light[4].w > 0.0 ? Mist(c, at) : Far(c, at, haze), 1.0);
}
