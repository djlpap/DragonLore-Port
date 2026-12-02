#include "actors.h"
#include "world.h"
#include <cmath>
#include <cstdlib>

namespace dl {

LocationPaths LocationPaths::read(const Location& loc) {
    LocationPaths r;
    Span g = loc.globalBlock(0);
    if (g.n < 18) return r;
    unsigned n = g.u16(0);
    size_t p = 18, sum = 0;
    int bounds[4] = {int16_t(g.u16(2)), int16_t(g.u16(4)), int16_t(g.u16(6)), int16_t(g.u16(8))};
    for (unsigned i = 0; i < n; i++) sum += g.u16(p + 2 * i);
    p += 2 * size_t(n) + sum;
    for (int k = 1; k <= 5; k++) {
        if (g.u16(p) != unsigned(k)) continue;
        unsigned c = g.u16(p + 2);
        for (unsigned i = 0; i < c; i++) {
            Span e = g.sub(p + 4 + 16 * size_t(i), 16);
            PathPoint pt;
            pt.a = e.u16(0);
            pt.state = e.u16(2);
            pt.x = int16_t(e.u16(8));
            pt.z = int16_t(e.u16(10));
            r.paths[k - 1].push_back(pt);
        }
        p += 4 + 16 * size_t(c);
    }
    unsigned s = g.u32(p) & 0xFFFF;
    r.scale = s ? int(s) : 0x4000;
    r.minX = r.toEngine(bounds[0]); r.maxX = r.toEngine(bounds[1]);   // 0x1c694: rescaled like the cameras
    r.minZ = r.toEngine(bounds[2]); r.maxZ = r.toEngine(bounds[3]);
    Span w = loc.globalBlock(2);
    if (w.n >= 8000) r.wallMap.assign(w.p, w.p + 8000);
    return r;
}

bool LocationPaths::blocked(int x, int z) const {
    if (wallMap.size() < 8000) return false;
    auto s16 = [](int v) { return int(int16_t(uint16_t(v))); };
    int cw = int(uint16_t(maxX - minX)) / 320, ch = int(uint16_t(maxZ - minZ)) / 200;
    if (cw == 0) cw = 1;
    if (ch == 0) ch = 1;
    int col = std::abs(s16(x) - s16(minX)) / cw;
    int row = 200 - std::abs(s16(z) - s16(minZ)) / ch;
    int index = int(uint16_t(uint16_t(row * 40) + (col >> 3)));
    // Outside the map the game reads whatever memory follows; count it as blocked.
    if (index >= 8000) return true;
    return (wallMap[size_t(index)] & (0x80 >> (col & 7))) != 0;
}

Trig::Trig(const Bytes* file) {
    for (int i = 0; i < 1024; i++) {
        if (file && file->size() >= 4096) {
            sin[i] = int16_t(rd16(file->data() + 4 * i));
            cos[i] = int16_t(rd16(file->data() + 4 * i + 2));
        } else {
            sin[i] = int16_t(std::lround(16384 * std::sin(i * 3.14159265358979323846 / 512)));
            cos[i] = int16_t(std::lround(16384 * std::cos(i * 3.14159265358979323846 / 512)));
        }
    }
}

Camera cameraFor(const NavNode& n, const LocationPaths& p) {
    return Camera{p.toEngine(n.x), p.toEngine(n.z), n.height, n.facing & 7};
}

static int s16wrap(int v) { return int(int16_t(uint16_t(v))); }
static int hi16(int a, int b) { return (a * b) >> 16; }   // imul, high word

void toCamera(const Trig& t, const Camera& c, int x, int z, int& lateral, int& depth) {
    int s = t.sin[c.facing * 128], co = t.cos[c.facing * 128];
    int dx = s16wrap(x - c.x), dz = s16wrap(z - c.z);
    lateral = hi16(dx, co) - hi16(dz, s);
    depth = hi16(dx, s) + hi16(dz, co);
}

ScreenBox project(int lateral, int depth, int height, int cameraHeight, int fx, int fy, int fw, int fh) {
    ScreenBox b;
    b.w = fw * kFocal / depth;
    b.h = fh * kFocal / depth;
    b.x = (lateral - (160 - fx)) * kFocal / depth + 160;   // C++ division truncates like idiv
    b.y = (height - (200 - fy - cameraHeight)) * kFocal / depth + 100;
    return b;
}

static std::vector<int> scaleTable(int depth, int outN, int srcN, int full) {
    std::vector<int> out;
    if (depth >= kFocal) {
        int zq = kFocal + (depth - kFocal) / 8 * 8;
        int step = full * kFocal / (full * kFocal / zq);
        int d = kFocal - 1;
        for (int i = 0; i < full + (full == 200 ? 1 : 0) && int(out.size()) < outN; i++) {
            d -= kFocal;
            if (d <= 0) {
                d += step;
                out.push_back(i < srcN ? i : srcN - 1);
            }
        }
    } else {
        int64_t step = (int64_t(depth) << 16) / kFocal;
        for (int j = 0; j < outN; j++) {
            int v = int((j * step) >> 16);
            out.push_back(v < srcN ? v : srcN - 1);
        }
    }
    return out;
}
std::vector<int> scaleColumns(int depth, int outW, int srcW) { return scaleTable(depth, outW, srcW, 320); }
std::vector<int> scaleRows(int depth, int outH, int srcH) { return scaleTable(depth, outH, srcH, 200); }

int animationForState(int state) {
    if (state >= 0 && state < 8) return 1;
    if (state >= 8 && state <= 19) return state - 6;
    if (state >= 21 && state <= 25) return state - 6;
    return 0;
}

bool animationDirectional(int anim) { return anim == 1 || anim == 7 || anim == 14; }

int frameNumber(const Bytes& rec, int anim, int direction, int counter, int* count) {
    if (anim < 1 || rec.size() < size_t(0x11 + 4 * anim)) return 0;
    int first = rd16(&rec[size_t(0x11 + 4 * (anim - 1))]);
    int n = rd16(&rec[size_t(0x13 + 4 * (anim - 1))]);
    if (count) *count = n;
    if (first == 0) return 0;
    return first + (animationDirectional(anim) ? n * (direction & 7) : 0) + counter;
}

int walkSpeed(const Bytes& rec) { return rec.size() >= 0x11 ? rd16(&rec[0xf]) : 0; }

Actor Actor::fromRecord(const Bytes& r, const LocationPaths& paths) {
    Actor a;
    a.type = r[0];
    a.path = r[2];
    a.point = r[3] ? r[3] : 1;
    a.facing = r[4] & 7;
    a.x = int16_t(rd16(&r[9]));
    a.height = int16_t(rd16(&r[0xb]));
    a.z = int16_t(rd16(&r[0xd]));
    if (a.path >= 1 && a.path <= 5 && !paths.paths[a.path - 1].empty()) {
        const auto& pts = paths.paths[a.path - 1];
        if (size_t(a.point) > pts.size()) a.point = 1;
        const PathPoint& pt = pts[size_t(a.point - 1)];
        a.x = paths.toEngine(pt.x);
        a.z = paths.toEngine(pt.z);
        a.state = pt.state;
        a.facing = (pt.state + 4) & 7;
    }
    if (a.state >= 8) a.stance = a.state;
    if (r[0x11] == 0) a.state = 13;   // killed earlier
    a.engaged = r[0x1a] == 1 && !a.dead();   // record +0x1a: behaviour mode (0x1cb01e), 1 = fighting
    return a;
}

// Walking direction of states 0..7 (handlers 0x128de..0x12c54): x and z signs.
static const int kWalkDx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
static const int kWalkDz[8] = {1, 1, 0, -1, -1, -1, 0, 1};

bool Actor::tick(const Bytes& rec, const LocationPaths& paths) {
    int anim = animationForState(state), count = 0;
    frameNumber(rec, anim, 0, 0, &count);
    bool wrapped = false;
    if (++counter >= count) { counter = 0; wrapped = true; }   // 0x13496
    if (state < 0 || state >= 8) return wrapped;
    int sp = walkSpeed(rec);
    if (freeWalk > 0) {
        x += kWalkDx[state] * sp;
        z += kWalkDz[state] * sp;
        freeWalk -= sp;
        if (freeWalk <= 0) { freeWalk = 0; setState(stance); }
        return wrapped;
    }
    if (path < 1 || path > 5) return wrapped;
    const auto& pts = paths.paths[path - 1];
    if (pts.empty()) return wrapped;
    // Walk towards the next point (the last one leads back to the first, 0x132de).
    const PathPoint& next = pts[size_t(point) < pts.size() ? size_t(point) : 0];
    int tx = paths.toEngine(next.x), tz = paths.toEngine(next.z);
    int dx = kWalkDx[state], dz = kWalkDz[state];
    x += dx * sp;
    z += dz * sp;
    bool done = (dx == 0 || (dx > 0 ? x >= tx : x <= tx)) && (dz == 0 || (dz > 0 ? z >= tz : z <= tz));
    if (!done) return wrapped;
    point = size_t(point) < pts.size() ? point + 1 : 1;
    const PathPoint& pt = pts[size_t(point - 1)];
    x = tx;
    z = tz;
    state = pt.state;
    facing = (pt.state + 4) & 7;
    counter = 0;
    return wrapped;
}

int directionTo(int dx, int dz) {
    if (dx == 0 && dz == 0) return 0;
    double a = std::atan2(double(dx), double(dz)) / (3.14159265358979323846 / 4);
    return int(std::lround(a)) & 7;
}

int Actor::frame(const Bytes& rec, int cameraFacing) const {
    return frameNumber(rec, animationForState(state), (facing - cameraFacing) & 7, counter);
}

ActorDraw drawActor(const Actor& a, const Image& f, const Trig& t, const Camera& cam) {
    return drawAt(a.x, a.z, a.height, 0, f, t, cam);
}

ActorDraw drawAt(int x, int z, int height, int depthBias, const Image& f, const Trig& t, const Camera& cam) {
    ActorDraw d;
    int lateral = 0;
    toCamera(t, cam, x, z, lateral, d.depth);
    d.depth += depthBias;
    if (d.depth <= kNear || d.depth > kFar || f.w == 0 || f.h == 0) return d;
    ScreenBox b = project(lateral, d.depth, height, cam.height, f.x, f.y, f.w, f.h);
    if (b.w <= 0 || b.h <= 0 || b.x >= 320 || b.y >= 200 || b.x + b.w <= 0 || b.y + b.h <= 0) return d;
    std::vector<int> cols = scaleColumns(d.depth, b.w, f.w), rows = scaleRows(d.depth, b.h, f.h);
    b.w = int(cols.size());
    b.h = int(rows.size());
    d.box = b;
    d.pixels.assign(size_t(b.w) * size_t(b.h), 0);
    for (int j = 0; j < b.h; j++)
        for (int i = 0; i < b.w; i++)
            d.pixels[size_t(j * b.w + i)] = f.pixels[size_t(rows[size_t(j)] * f.w + cols[size_t(i)])];
    d.visible = true;
    return d;
}

void blitActor(Bytes& screen, const ActorDraw& d) {
    if (!d.visible) return;
    for (int j = 0; j < d.box.h; j++) {
        int y = d.box.y + j;
        if (y < 0 || y >= 200) continue;
        for (int i = 0; i < d.box.w; i++) {
            int x = d.box.x + i;
            uint8_t c = d.pixels[size_t(j * d.box.w + i)];
            if (c && x >= 0 && x < 320) screen[size_t(y * 320 + x)] = c;
        }
    }
}

bool overlayInFront(const Overlay& o, const LocationPaths& p, int actorDepth) {
    return p.toEngine(o.depth) <= actorDepth;
}

void occlude(ActorDraw& d, const Overlay& o) {
    if (!d.visible) return;
    for (int j = 0; j < d.box.h; j++) {
        int oy = d.box.y + j - o.y;
        if (oy < 0 || oy >= o.h) continue;
        for (int i = 0; i < d.box.w; i++) {
            int ox = d.box.x + i - o.x;
            if (ox >= 0 && ox < o.w && o.pixels[size_t(oy * o.w + ox)]) d.pixels[size_t(j * d.box.w + i)] = 0;
        }
    }
}

void stepAlong(const Trig& t, int facing, int speed, int& dx, int& dz) {
    int i = (facing & 7) * 128;
    dx = s16wrap(((speed * t.sin[i]) >> 16) << 2);
    dz = s16wrap(((speed * t.cos[i]) >> 16) << 2);
}

// 0x1e945: an offset of b along the camera's facing, returned as (cx, dx).
static void facingOffset(int facing, int b, int& cx, int& dx) {
    static const int kC[8] = {1, 1, 0, -1, -1, -1, 0, 1}, kD[8] = {0, -1, -1, -1, 0, 1, 1, 1};
    cx = kC[facing & 7] * b;
    dx = kD[facing & 7] * b;
}

DroppedObject dropObject(int object, int mx, int my, int w, int h, const Camera& cam) {
    DroppedObject o;
    o.used = 1;
    o.object = object;
    o.vz = -10;
    o.facing = cam.facing & 7;
    o.height = my - 100 + h;
    o.kind = my <= 110 ? 1 : 3;
    o.w = w;
    o.h = h;
    int cx = 0, dx = 0;
    facingOffset(cam.facing, 0x370, cx, dx);
    int x = cam.x - dx, z = cam.z + cx;
    facingOffset(cam.facing, s16wrap(((w >> 1) + mx - 160) << 2), cx, dx);
    o.x = s16wrap(x + cx);
    o.z = s16wrap(z + dx);
    return o;
}

void stepDropped(DroppedObject& o, const Trig& t, const LocationPaths& p, const Camera& cam,
                 bool foeHere, int foeX, int foeZ) {
    const int speed = 150;   // 0x1ca6de
    auto bounce = [&]() {
        o.facing = (o.facing + 3) & 7;
        int dx = 0, dz = 0;
        stepAlong(t, o.facing, speed, dx, dz);
        o.x = s16wrap(o.x + dx);
        o.z = s16wrap(o.z + dz);
    };
    if (o.kind == 1) {
        int dx = 0, dz = 0;
        stepAlong(t, o.facing, speed, dx, dz);
        o.height = s16wrap(o.height + o.vz);
        o.vz++;
        if (p.blocked(o.x + dx, o.z + dz)) {   // 0x22dcb: a wall ahead turns it by 3 eighths
            o.facing = (o.facing + 3) & 7;
            stepAlong(t, o.facing, speed, dx, dz);
        }
        o.x = s16wrap(o.x + dx);
        o.z = s16wrap(o.z + dz);
        // 0x15dbc: off the character (within 800 units, unless already below -20)...
        if (foeHere && o.height >= -20 && std::abs(s16wrap(foeX - o.x)) <= 800 && std::abs(s16wrap(foeZ - o.z)) <= 800) bounce();
        // 0x15e38: ...and off the player (within 400).
        if (std::abs(s16wrap(cam.x - o.x)) <= 400 && std::abs(s16wrap(cam.z - o.z)) <= 400) bounce();
    } else if (o.kind == 3) {
        o.height = s16wrap(o.height + 10);
        int dx = 0, dz = 0;
        stepAlong(t, o.facing, 60, dx, dz);
        o.x = s16wrap(o.x + dx);
        o.z = s16wrap(o.z + dz);
    }
    if (o.height > 140) { o.kind = 2; return; }   // 0x1681a
    // The game's coordinates are 16-bit: bounds past +-32767 wrap, as the camera's do.
    int x = s16wrap(o.x), z = s16wrap(o.z);
    if (z >= s16wrap(p.maxZ) || z <= s16wrap(p.minZ) || x >= s16wrap(p.maxX) || x <= s16wrap(p.minX)) bounce();
}

ActorDraw drawDropped(const DroppedObject& o, const Image& f, const Trig& t, const Camera& cam) {
    ActorDraw d;
    int lateral = 0;
    toCamera(t, cam, o.x, o.z, lateral, d.depth);
    if (d.depth <= 50 || d.depth > 0x974 || f.w == 0 || f.h == 0) return d;
    ScreenBox b;
    b.w = o.w * kFocal / d.depth;
    b.h = o.h * kFocal / d.depth;
    b.x = lateral * kFocal / d.depth - b.w / 2 + 160;
    b.y = (o.height - o.h) * kFocal / d.depth + 100;
    if (b.w <= 0 || b.h <= 0 || b.x >= 320 || b.y >= 200 || b.x + b.w <= 0 || b.y + b.h <= 0) return d;
    std::vector<int> cols = scaleColumns(d.depth, b.w, f.w), rows = scaleRows(d.depth, b.h, f.h);
    b.w = int(cols.size());
    b.h = int(rows.size());
    d.box = b;
    d.pixels.assign(size_t(b.w) * size_t(b.h), 0);
    for (int j = 0; j < b.h; j++)
        for (int i = 0; i < b.w; i++)
            d.pixels[size_t(j * b.w + i)] = f.pixels[size_t(rows[size_t(j)] * f.w + cols[size_t(i)])];
    d.visible = true;
    return d;
}

}  // namespace dl
