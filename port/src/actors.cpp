#include "actors.h"
#include "world.h"
#include <algorithm>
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

static int s16(int v) { return int(int16_t(uint16_t(v))); }

int LocationPaths::cellW() const { int w = int(uint16_t(maxX - minX)) / 320; return w ? w : 1; }
int LocationPaths::cellH() const { int h = int(uint16_t(maxZ - minZ)) / 200; return h ? h : 1; }

bool LocationPaths::cellBlocked(int col, int row) const {
    if (wallMap.size() < 8000) return false;
    int index = int(uint16_t(uint16_t(row * 40) + (uint16_t(col) >> 3)));
    // Outside the map the game reads whatever memory follows; count it as blocked.
    if (index >= 8000) return true;
    return (wallMap[size_t(index)] & (0x80 >> (col & 7))) != 0;
}

bool LocationPaths::blocked(int x, int z, int& col, int& row) const {
    col = int(uint16_t(std::abs(s16(x) - s16(minX)) / cellW()));
    row = int(uint16_t(200 - std::abs(s16(z) - s16(minZ)) / cellH()));
    return cellBlocked(col, row);
}

bool LocationPaths::blocked(int x, int z) const {
    int c = 0, r = 0;
    return blocked(x, z, c, r);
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
    a.state = r[1];
    a.path = r[2];
    a.facing = r[4] & 7;
    a.tx = int16_t(rd16(&r[5]));
    a.tz = int16_t(rd16(&r[7]));
    a.x = int16_t(rd16(&r[9]));
    a.height = int16_t(rd16(&r[0xb]));
    a.z = int16_t(rd16(&r[0xd]));
    a.mode = r[0x1a];
    if (r.size() >= 0x2f) {
        int depth = rd16(&r[0x2d]) / 12;
        for (int i = 0; i < depth && i < 7 && r.size() >= size_t(0x2f + 12 * (i + 1)); i++) {
            const uint8_t* e = &r[size_t(0x2f + 12 * i)];
            SavedState st;
            st.mode = e[0]; st.state = e[1]; st.counter = rd16(e + 2); st.z = int16_t(rd16(e + 4));
            st.anim = e[6]; st.facing = e[7]; st.tx = int16_t(rd16(e + 8)); st.tz = int16_t(rd16(e + 10));
            a.stack.push_back(st);
        }
    }
    // 0x13290: the point starts again at 1 (0 without a path); never placed -> point 1.
    a.point = 0;
    a.pointCount = 0;
    if (a.path >= 1 && a.path <= 5 && !paths.paths[a.path - 1].empty()) {
        a.pointCount = int(paths.paths[a.path - 1].size());
        a.point = 1;
    }
    if (a.x == 0) a.advancePath(paths);
    // A record the port wrote before it kept states: dead by its life alone.
    if (r[0x11] == 0 && !a.dead()) { a.state = 13; a.mode = 5; a.stack.clear(); }
    if (a.state == 13) a.counter = 0;   // 0x1bf87
    return a;
}

void Actor::store(Bytes& r) const {
    if (r.size() < 0x2f + 84) r.resize(0x2f + 84, 0);
    auto put = [&](size_t o, int v) { r[o] = uint8_t(v); r[o + 1] = uint8_t(v >> 8); };
    r[1] = uint8_t(state);
    r[2] = uint8_t(path);
    r[3] = uint8_t(point);
    r[4] = uint8_t(facing);
    put(5, tx); put(7, tz); put(9, x); put(0xb, height); put(0xd, z);
    r[0x1a] = uint8_t(mode);
    put(0x2d, 12 * int(stack.size()));
    for (size_t i = 0; i < stack.size() && i < 7; i++) {
        uint8_t* e = &r[0x2f + 12 * i];
        const SavedState& st = stack[i];
        e[0] = uint8_t(st.mode); e[1] = uint8_t(st.state);
        e[2] = uint8_t(st.counter); e[3] = uint8_t(st.counter >> 8);
        e[4] = uint8_t(st.z); e[5] = uint8_t(st.z >> 8);
        e[6] = uint8_t(st.anim); e[7] = uint8_t(st.facing);
        e[8] = uint8_t(st.tx); e[9] = uint8_t(st.tx >> 8);
        e[10] = uint8_t(st.tz); e[11] = uint8_t(st.tz >> 8);
    }
}

// 0x132de: on to point `point` of the path (1 = back to its start, placed there).
void Actor::advancePath(const LocationPaths& paths) {
    if (type == 0 || state >= 8 || point == 0 || path < 1 || path > 5) return;
    const auto& pts = paths.paths[path - 1];
    if (pts.empty()) return;
    if (point > pointCount) point = 1;
    const PathPoint& pt = pts[size_t(point - 1)];
    if (point == 1) { x = s16(paths.toEngine(pt.x)); z = s16(paths.toEngine(pt.z)); }
    state = pt.state;
    facing = (pt.state + 4) & 7;
    const PathPoint& next = point == pointCount ? pts[0] : pts[size_t(point)];
    tx = s16(paths.toEngine(next.x));
    tz = s16(paths.toEngine(next.z));
}

void Actor::followPath(int p, const LocationPaths& paths) {
    path = p;
    pointCount = 0;
    point = 0;
    if (p >= 1 && p <= 5 && !paths.paths[p - 1].empty()) {
        pointCount = int(paths.paths[p - 1].size());
        point = 1;
    }
    if (x == 0) advancePath(paths);
    // 0x132f8: 0x132de past its state check: placed at the first point, whatever it was doing.
    if (point) { state = 0; advancePath(paths); }
    if (state <= 7) mode = 0;
}

// Walking direction of states 0..7 (handlers 0x128de..0x12c54): x and z signs.
static const int kWalkDx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
static const int kWalkDz[8] = {1, 1, 0, -1, -1, -1, 0, 1};

bool Actor::tick(const Bytes& rec, const LocationPaths& paths) {
    int anim = animationForState(state), count = 0;
    frameNumber(rec, anim, 0, 0, &count);
    bool wrapped = false;
    if (++counter >= count) { counter = 0; wrapped = true; }
    if (state < 0 || state >= 8) return wrapped;
    int sp = walkSpeed(rec);
    int dx = kWalkDx[state], dz = kWalkDz[state];
    x = s16(x + dx * sp);
    z = s16(z + dz * sp);
    bool done = (dx == 0 || (dx > 0 ? x >= tx : x <= tx)) && (dz == 0 || (dz > 0 ? z >= tz : z <= tz));
    if (done) { point++; advancePath(paths); }
    return wrapped;
}

// ---- Behaviour (0x12854 and what it calls).
static int abs16(int v) { return std::abs(s16(v)); }

bool Actor::hasAnim(const ActorWorld& w, int anim) const {
    size_t o = 0x13 + 4 * size_t(anim - 1);
    return w.type && w.type->size() >= o + 2 && rd16(&(*w.type)[o]) != 0;
}

void Actor::push() {   // 0x13de0: at most 7 (0x54 bytes)
    if (stack.size() >= 7) {
        if (!steady) return;
        stack.erase(stack.begin());   // enhanced: keep the newest
    }
    SavedState st;
    st.mode = mode; st.state = state; st.counter = counter; st.z = z;
    st.anim = animationForState(state); st.facing = facing; st.tx = tx; st.tz = tz;
    stack.push_back(st);
}

void Actor::pop() {    // 0x13e54 (the saved z is not restored)
    if (stack.empty()) return;
    SavedState st = stack.back();
    stack.pop_back();
    state = st.state; mode = st.mode; counter = st.counter;
    facing = st.facing & 7; tx = st.tx; tz = st.tz;
}

bool Actor::animStep(const ActorWorld& w, int anim) {   // 0x13496
    int count = 0;
    if (w.type) frameNumber(*w.type, anim, 0, 0, &count);
    counter++;
    if (count > counter) return false;
    counter = 0;
    return true;
}

bool Actor::drawWeapon(const ActorWorld& w) {   // 0x13a98: animation 9 (if it has an 8th)
    if (weaponOut || !hasAnim(w, 8)) return false;
    push();
    counter = 0; mode = 5; state = 15;
    return true;
}

bool Actor::sheathe(const ActorWorld& w) {      // 0x13a5e: animation 10
    if (!weaponOut || !hasAnim(w, 10)) return false;
    push();
    counter = 0; mode = 5; state = 16;
    return true;
}

void Actor::chase(const ActorWorld& w) {        // 0x13b8a: after the camera
    push();
    aimKind = 0;
    aim(w);
    mode = 6;
    counter = 0;
    sheathe(w);
}

void Actor::startFight(const ActorWorld& w) {   // 0x13b2c
    if (mode == 1 || mode == 6) return;
    push();
    mode = 1; state = 8; counter = 0;
    if (!near) chase(w);
}

void Actor::struck(bool hurt) {                 // 0x138c9..0x13926
    push();
    state = hurt ? 14 : 19;
    mode = 5;
    counter = 0;
}

// 0x13c8a: a step of 150 units in direction dir, kept only if it ends between 220 units
// and its reach from the camera on both axes (mode 3); otherwise nothing happens.
void Actor::sideStep(const ActorWorld& w, int dir) {
    push();
    state = dir;
    facing = (dir - 4) & 7;
    int i = (dir & 7) * 128;
    tx = s16(x + ((150 * (w.trig ? w.trig->sin[i] : 0)) >> 14));
    tz = s16(z + ((150 * (w.trig ? w.trig->cos[i] : 0)) >> 14));
    int reach = w.type ? rd16(&(*w.type)[0xd]) : 800;
    int a = abs16(tx - w.camX), b = abs16(tz - w.camZ);
    if (a > 220 && a - reach < 0 && b > 220 && b - reach < 0) { mode = 3; arrived = 0; return; }
    pop();
}

void Actor::goFetch(const ActorWorld& w) {      // 0x13bff: after a dropped object
    if (!hasAnim(w, 11) || (w.carriesFour && w.carriesFour())) return;
    int k = w.firstDropped ? w.firstDropped() : -1;
    if (k < 0) return;
    aimKind = 2;
    aimIndex = k;
    push();
    aim(w);
    mode = 7;
    counter = 0;
    sheathe(w);
    fetch = 0;
}

// 0x20142: walk towards the aim point: along one axis if the other is more than 128 units
// shorter, else diagonally to it (and a thief may throw something, 0x13d4d).
void Actor::aim(const ActorWorld& w) {
    int ax = aimX, az = aimZ;
    if (aimKind == 0) { ax = w.camX; az = w.camZ; }
    else if (aimKind == 1) { ax = detourX; az = detourZ; }
    else if (w.droppedAt) w.droppedAt(aimIndex, ax, az);
    aimX = s16(ax);
    aimZ = s16(az);
    int dx = s16(aimX - x), dz = s16(aimZ - z);
    int diff = s16(abs16(dx) - abs16(dz));
    if (diff != 0 && abs16(diff) > 0x80) {
        if (diff < 0) {           // along z
            if (dz < 0) { facing = 0; state = 4; } else { facing = 4; state = 0; }
            tz = aimZ; tx = x;
        } else {                  // along x
            if (dx >= 0) { facing = 6; state = 2; } else { facing = 2; state = 6; }
            tz = z; tx = aimX;
        }
        return;
    }
    if (dx >= 0) { if (dz < 0) { facing = 7; state = 3; } else { facing = 5; state = 1; } }
    else { if (dz < 0) { facing = 1; state = 5; } else { facing = 3; state = 7; } }
    tz = aimZ; tx = aimX;
    // 0x13d4d
    if (!w.thief || mode == 7 || !w.random || w.random(30) <= 10) return;
    int obj = w.dropCarried ? w.dropCarried() : 0;
    if (!obj) return;
    dropping = obj;
    push();
    mode = 5; state = 18; counter = 0;
}

void Actor::modeLogic(const ActorWorld& w) {    // 0x1383b
    if (w.life <= 0 && state != 12 && state != 13) {   // 0x13856
        stack.clear();
        mode = 5; state = 12; counter = 0;
    }
    if (hitFlag == 1 && (state == 15 || state == 16 || mode != 5)) {   // 0x13895
        startFight(w);
        hitFlag = 2;
        struck(w.rollPlayerBlow ? w.rollPlayerBlow() : false);
    }
    switch (mode) {
    case 0:   // 0x13927: on its path; you come near: it waits (mode 4)
        if (near) { push(); state = 21; mode = 4; counter = 0; }
        break;
    case 1:   // 0x1394f: fighting
        if (!near) {
            if (w.life > 50) { counter = 0; chase(w); }
            else { pop(); sheathe(w); }   // 0x13b71: too weak to follow
        } else if (!drawWeapon(w) && counter == 0) {   // 0x1397c
            int r = w.random ? w.random(20) : 20;
            static const int kAttack[4] = {8, 9, 10, 11};   // 0x1c4825
            if (r >= 11) goFetch(w);
            else if (r >= 4) sideStep(w, r - 4);
            else state = kAttack[r];
        }
        break;
    case 3:   // 0x139b5: a step; when done, back to what it did
        if (arrived == 1) { arrived = 0; pop(); }
        break;
    case 4:   // 0x139e7: near you, not fighting: fidgets
        if (!near) pop();
        else if (counter == 0) {
            int r = w.random ? w.random(11) : 0;
            if (r >= 4) sideStep(w, r - 4);
        }
        break;
    case 6:   // 0x13a17: chasing the camera
        aim(w);
        if (near) { pop(); drawWeapon(w); }
        break;
    case 7:   // 0x13ae6: fetching a dropped object
        if (fetch == 0) {
            aim(w);
            if (abs16(x - aimX) <= 100 && abs16(z - aimZ) <= 100) {   // 0x1379d
                fetch = 1;
                push();
                state = 17;
                counter = 0;
            }
        }
        if (fetch == 2) pop();
        break;
    case 8:   // 0x13ad2: going round an obstacle
        if (near) { pop(); drawWeapon(w); }
        break;
    case 9:   // 0x12ce0: stuck
        state = 21;
        if (near && steady) {   // enhanced: back to what it did before the step or detour
            while (!stack.empty() && (mode == 9 || mode == 3 || mode == 8)) pop();
            if (mode == 9 || mode == 3 || mode == 8) { mode = 4; state = 21; }
            counter = 0;
        } else if (near) { push(); counter = 0; mode = 4; }
        break;
    default:
        break;
    }
}

// 0x1fec3 / 0x2000f and their callers: a step into a blocked cell looks along the cell's row
// (or column) for the nearest free cells on either side, and goes round by one of them.
void Actor::blocked(const ActorWorld& w, int col, int row) {
    const LocationPaths& p = *w.paths;
    auto stuck = [&]() { mode = 9; modeLogic(w); };   // 0x13828
    // Enhanced: a side-step into a blocked cell is given up, back to the fight. In the game it
    // goes round instead (mode 8), and as you are near, mode 8 at once returns to the step,
    // which is blocked again: the character stands frozen for good.
    if (steady && mode == 3) { pop(); counter = 0; arrived = 0; return; }
    if (mode == 8) { stuck(); return; }
    auto rowScan = [&]() -> bool {
        int cw = p.cellW();
        int right = 0, left = 0;
        int bx = col, bp = x, n = int(uint16_t(320 - col));
        for (int i = 0; i < n; i++) { bp = s16(bp + cw); if (!p.cellBlocked(bx, row)) { right = bp; break; } bx++; }
        bx = col; bp = x; n = col;
        for (int i = 0; i < n; i++) { bp = s16(bp - cw); if (!p.cellBlocked(bx, row)) { left = bp; break; } bx--; }
        detourX = right;
        detourZ = z;
        if (!left && !right) return false;
        if (!left) return true;
        if (!right) { detourX = left; return true; }
        int a = abs16(right - w.camX), b = abs16(left - w.camX), c = abs16(left - a);
        if (c < 220) { if (abs16(right - x) >= abs16(left - x)) detourX = left; }
        else if (!(b > a)) detourX = left;
        return true;
    };
    auto colScan = [&]() -> bool {
        int ch = p.cellH();
        int down = 0, up = 0;
        int r = row, bp = z, n = int(uint16_t(200 - row));
        for (int i = 0; i < n; i++) { if (!p.cellBlocked(col, r)) { down = bp; break; } r++; bp = s16(bp - ch); }
        detourX = x;
        detourZ = down;
        r = row; bp = z; n = row;
        for (int i = 0; i < n; i++) { if (!p.cellBlocked(col, r)) { up = bp; break; } bp = s16(bp + ch); r--; }
        if (!up && !down) return false;
        if (!up) return true;
        if (!down) { detourZ = up; return true; }
        int a = abs16(down - w.camZ), b = abs16(up - w.camZ), c = abs16(up - a);
        if (c < 220) {
            if (abs16(down - z) < abs16(up - z)) return false;   // as the game does (0x20135)
            detourZ = up;
            return true;
        }
        if (!(b > a)) detourZ = up;
        return true;
    };
    bool found = false;
    switch (state) {
    case 0: case 4: found = rowScan(); break;
    case 2: case 6: found = colScan(); break;
    case 3: case 5: found = !p.cellBlocked(col, row - 1) ? rowScan() : colScan(); break;   // 0x1fe7c
    default: found = !p.cellBlocked(col, row + 1) ? rowScan() : colScan(); break;        // 0x1fe82
    }
    if (!found) { stuck(); return; }
    push();                 // 0x13bc5
    aimKind = 1;
    aim(w);
    mode = 8;
    counter = 0;
}

void Actor::walk(const ActorWorld& w) {         // 0x128de..0x12c54
    animStep(w, 1);
    int sp = w.type ? walkSpeed(*w.type) : 0;
    int dx = kWalkDx[state] * sp, dz = kWalkDz[state] * sp;
    int col = 0, row = 0;
    if (w.paths && w.paths->blocked(x + dx, z + dz, col, row)) { blocked(w, col, row); return; }
    x = s16(x + dx);
    z = s16(z + dz);
    bool done = false;
    switch (state) {
    case 0: done = !(tz > z); break;
    case 1: done = !(tz > z) && !(tx > x); break;
    case 2: done = !(tx > x); break;
    case 3: done = !(tx > x) && !(tz < z); break;
    case 4: done = !(tz < z); break;
    case 5: done = !(tz < z) && !(tx < x); break;
    case 6: done = !(tx < x); break;
    default: done = !(tx < x) && !(tz > z); break;
    }
    if (!done) return;
    if (mode == 3) { arrived++; return; }
    if (mode == 8) {   // 0x133ee: the detour is done
        do {
            pop();
            if (stack.empty()) return;
        } while (mode == 8);
        if (!near) chase(w);
        return;
    }
    if (mode == 6) { aim(w); return; }
    point++;
    if (w.paths) advancePath(*w.paths);
}

bool Actor::update(const ActorWorld& w) {
    int reach = w.type ? rd16(&(*w.type)[0xd]) : 800;
    near = abs16(x - w.camX) <= reach && abs16(z - w.camZ) <= reach;   // 0x1370e
    modeLogic(w);
    bool wrapped = false;
    // The animation's event frame: u16 at type +0x5f + 4 * (anim - 1) (0x12d25).
    auto event = [&](int anim) {
        size_t o = 0x5f + 4 * size_t(anim - 1);
        return w.type && w.type->size() >= o + 2 && counter == rd16(&(*w.type)[o]);
    };
    switch (state) {   // table 0x1c415d
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: {
        int before = counter;
        walk(w);
        wrapped = counter == 0 && before != 0;
        break;
    }
    case 8: case 9: case 10:   // attacks: the blow lands at the animation's event frame
        wrapped = animStep(w, state - 6);
        if (event(state - 6) && w.blow) w.blow(state - 7);
        break;
    case 11: wrapped = animStep(w, 5); break;
    case 12:   // dying, then dead
        if ((wrapped = animStep(w, 6))) {
            counter = 0; state = 13; mode = 5; facing = w.camFacing & 7;
            if (w.died) w.died();
        }
        break;
    case 13: wrapped = animStep(w, 7); break;
    case 14: {   // hurt: pushed back along the camera's facing (0x136c3)
        int i = (w.camFacing & 7) * 128;
        int px = w.trig ? (10 * w.trig->sin[i]) >> 14 : 0, pz = w.trig ? (10 * w.trig->cos[i]) >> 14 : 0;
        if (!w.paths || !w.paths->blocked(x + px, z + pz)) { x = s16(x + px); z = s16(z + pz); }
        if ((wrapped = animStep(w, 8))) { pop(); counter = 0; hitFlag = 0; }
        break;
    }
    case 15: if ((wrapped = animStep(w, 9))) { pop(); weaponOut = true; } break;
    case 16: if ((wrapped = animStep(w, 10))) { pop(); weaponOut = false; } break;
    case 17:   // picking up a dropped object
        if ((wrapped = animStep(w, 11))) { pop(); fetch++; }
        else if (event(11) && w.pickUp) w.pickUp(aimIndex);
        break;
    case 18:   // throwing what it carried
        wrapped = animStep(w, 12);
        if (hasAnim(w, 12) && event(12) && w.throwObject) w.throwObject(dropping);
        if (wrapped) pop();
        break;
    case 19: if ((wrapped = animStep(w, 13))) { pop(); counter = 0; hitFlag = 0; } break;
    case 21: case 22: case 23: case 24: case 25: wrapped = animStep(w, state - 6); break;
    default: break;
    }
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

ActorDraw drawActor(const Actor& a, const Image& f, const Trig& t, const Camera& cam, int reach) {
    return drawAt(a.x, a.z, a.height, 0, f, t, cam, reach);
}

ActorDraw drawAt(int x, int z, int height, int depthBias, const Image& f, const Trig& t, const Camera& cam, int reach) {
    ActorDraw d;
    int lateral = 0;
    toCamera(t, cam, x, z, lateral, d.depth);
    d.depth += depthBias;
    if (d.depth <= kNear || d.depth > kFar || f.w == 0 || f.h == 0) return d;
    ScreenBox b = project(lateral, d.depth, height, cam.height, f.x, f.y, f.w, f.h);
    if (b.w <= 0 || b.h <= 0 || b.x >= 320 + reach || b.y >= 200 || b.x + b.w <= -reach || b.y + b.h <= 0) return d;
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

void blitActorSmooth(Bytes& screen, const ActorDraw& d, const Bytes& table, bool unclipped) {
    if (!d.visible) return;
    if (table.size() < 256 * 48) { blitActor(screen, d); return; }
    int x0 = std::max(d.box.x, 0), x1 = std::min(d.box.x + d.box.w, 320);
    int y0 = std::max(d.box.y, 0), y1 = std::min(d.box.y + d.box.h, 200);
    int w = x1 - x0;
    if (w <= 0 || y1 <= y0) return;
    if (unclipped) {
        auto at = [&](int x, int y) -> uint8_t {
            int i = x - d.box.x;
            return i >= 0 && i < d.box.w ? d.pixels[size_t((y - d.box.y) * d.box.w + i)] : 0;
        };
        auto blend = [&](uint8_t under, uint8_t px) -> uint8_t {
            size_t i = size_t(under) * 48 + size_t(px) - 16;
            return px >= 16 && i < table.size() ? table[i] : px;
        };
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                uint8_t cur = at(x, y);
                if (!cur) continue;
                uint8_t& dst = screen[size_t(y * 320 + x)];
                if (!at(x - 1, y) || !at(x + 1, y)) dst = blend(dst, cur);
                else if (!at(x + 2, y) || !at(x - 2, y)) dst = blend(blend(dst, cur), cur);
                else dst = at(x + 1, y);
            }
        return;
    }
    // The rows one after another, as in the game's buffer at 0x1597f0 (a zero either side).
    std::vector<uint8_t> b(size_t(w) * size_t(y1 - y0) + 4, 0);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            b[2 + size_t(y - y0) * size_t(w) + size_t(x - x0)] = d.pixels[size_t((y - d.box.y) * d.box.w + (x - d.box.x))];
    auto blend = [&](uint8_t under, uint8_t px) -> uint8_t {
        size_t i = size_t(under) * 48 + size_t(px) - 16;
        return px >= 16 && i < table.size() ? table[i] : px;
    };
    size_t p = 2;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++, p++) {
            uint8_t cur = b[p];
            if (!cur) continue;
            uint8_t& dst = screen[size_t(y * 320 + x)];
            if (!b[p - 1] || !b[p + 1]) dst = blend(dst, cur);
            else if (!b[p + 2] || !b[p - 2]) dst = blend(blend(dst, cur), cur);
            else dst = b[p + 1];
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

DroppedObject throwFrom(int object, int x, int z, int facing, int w, int h) {
    DroppedObject o;
    o.used = 1;
    o.object = object;
    o.vz = -15;
    o.facing = (facing + 4) & 7;
    o.height = h - 20;
    o.kind = 1;
    o.w = w;
    o.h = h;
    int cx = 0, dx = 0;
    facingOffset(facing, 200, cx, dx);   // 0x1e93d: the character's facing
    o.x = s16wrap(x + dx);
    o.z = s16wrap(z - cx);
    return o;
}

bool stepDropped(DroppedObject& o, const Trig& t, const LocationPaths& p, const Camera& cam,
                 bool foeHere, int foeX, int foeZ) {
    bool hitFoe = false;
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
        if (foeHere && o.height >= -20 && std::abs(s16wrap(foeX - o.x)) <= 800 && std::abs(s16wrap(foeZ - o.z)) <= 800) {
            bounce();
            hitFoe = true;
        }
        // 0x15e38: ...and off the player (within 400).
        if (std::abs(s16wrap(cam.x - o.x)) <= 400 && std::abs(s16wrap(cam.z - o.z)) <= 400) bounce();
    } else if (o.kind == 3) {
        o.height = s16wrap(o.height + 10);
        int dx = 0, dz = 0;
        stepAlong(t, o.facing, 60, dx, dz);
        o.x = s16wrap(o.x + dx);
        o.z = s16wrap(o.z + dz);
    }
    if (o.height > 140) { o.kind = 2; return hitFoe; }   // 0x1681a
    // The game's coordinates are 16-bit: bounds past +-32767 wrap, as the camera's do.
    int x = s16wrap(o.x), z = s16wrap(o.z);
    if (z >= s16wrap(p.maxZ) || z <= s16wrap(p.minZ) || x >= s16wrap(p.maxX) || x <= s16wrap(p.minX)) bounce();
    return hitFoe;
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
