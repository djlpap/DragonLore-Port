// Dragon Lore in 3D, a trial: the farm, the cabin on it, the road by it, the standing stones, the stone gates west of them, the circle of thrones over them, the burial chamber, the catacombs, the hall under them, the Dragon Knight's tomb, the kennel, the pasture and the tavern, to walk about in.
//
//   lore3d [FOLDER] [--place farm|tavern|cabin|kennel|pasture|road|stones|chamber|catacombs|passage|tomb|circle|gates] [--again] [--new]
//                                FOLDER: with DRAGON1 and DRAGON2 (or CAB1.KFG and OBRG.KFG); without it: beside the
//                                program, the current folder, those above them, and (Windows) the CD drives
//   --again                      paints the place anew, even if it was kept from the last time
//   --new                        begins anew: what one had done is kept as lore3d.save.before
// For tests (none of them reads or writes lore3d.save, nor do --at, --have, --cow and --line):
//   --shot FILE.bmp [--size W,H] [--at X,Z,YAW,PITCH] [--old] [--flat] [--time S] [--view N]   one picture, no window
//                                (--view -1: all of the game's views, FILE1.bmp and so on; the same with more than one --at)
//   --walk                       walks round the place by itself, and says whether it got stuck
#include "arms.h"
#include "cache.h"
#include "cow.h"
#include "dog.h"
#include "dragon.h"
#include "farmer.h"
#include "keep.h"
#include "knight.h"
#include "skeleton.h"
#include "swordsman.h"
#include "talk.h"
#include "gpu.h"
#include "views.h"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <thread>

namespace fs = std::filesystem;

namespace {
constexpr float PI = 3.14159265f;

struct Place { const char *name, *title, *file; Room (*build)(); };
constexpr Place PLACES[] = {{"farm", "the farm", "CAB1", farm}, {"tavern", "the tavern", "OBRG", tavern}, {"cabin", "the cabin", "CAB1", cabin}, {"kennel", "the kennel", "NICH", kennel}, {"pasture", "the pasture", "PAT1", pasture}, {"road", "the road", "RDOG", road}, {"stones", "the standing stones", "DOL1", stones}, {"chamber", "the burial chamber", "CAT1", chamber}, {"catacombs", "the catacombs", "CAT2", catacombs}, {"passage", "the hall under the catacombs", "TRAP", passage}, {"tomb", "the Dragon Knight's tomb", "TOMB", dragontomb}, {"circle", "the circle of thrones", "DOL4", circle}, {"gates", "the stone gates", "DOL3", gates}};
constexpr int MANY = 13, KENNEL = 3, PASTURE = 4, ROAD = 5, CHAMBER = 7, CATACOMBS = 8, PASSAGE = 9, TOMB = 10, CIRCLE = 11, GATES_ = 12;
// Where the farmer stands, as the game has it, and where he goes now and then.
constexpr V3 HIS_PLACE{-107, 0, -996}, HIS_OTHER{-268, 0, -905};
constexpr float HE_LOOKS = PI / 4;
constexpr int HIS_FARM = 54, HIS_DOOR = 2;       // the place's number in the game, and that of his cabin's door there
constexpr int BONE = 20, BOWL = 21, SHIELD = 1, ARMOUR = 4;
// The dog waits in the kennel's inner gate; when he has his bone he goes to the barn.
constexpr V3 DOG_PLACE{147.8f, 0, -2943}, DOG_GOES{147.8f, 0, -1149};
constexpr float DOG_LOOKS = PI;
constexpr int KENNEL_IS = 66, INNER_GATE = 3;    // the place's number in the game, and that of the gate there
// Another stands on the road, before the standing stones, and goes away along them when he hears the whistle that the farmer gives.
constexpr V3 STONES_DOG{-2439, 0, -3563};
constexpr float STONES_DOG_LOOKS = 80 * PI / 180;
constexpr int GATES_IS = 49;                     // the place's number in the game
constexpr int ROAD_IS = 65, RING = 31, WHISTLE = 41;
// The skeleton's round in the catacombs, as the game has it but for a little more room beside the pillars; without its last part
// once the ball lies in pieces there.
std::vector<V3> hisRound(bool all) {
    std::vector<V3> p;
    for (const auto& [x, z] : std::vector<std::pair<float, float>>{{676, -40}, {660, -18}, {-160, -14}, {-176, 60}, {-176, 436}, {-192, 470}, {-190, 60}, {-215, -18}, {-560, -18}, {-692, 40}, {-692, 440}, {-710, 480}, {-708, 40}, {-560, -40}}) p.push_back(V3{x, 0, z} * deep::K);
    if (!all) p.erase(p.begin() + 9, p.begin() + 13);
    return p;
}
constexpr float HALL_K = hall::K;                            // the hall under them is made larger by so much
constexpr int WALKS = 1, SNARLS = 15, ROARS = 6, FALLS = 6, STRIKES = 2, HURTS = 8, PARRIES = 13;            // the numbers of what he does, for the sounds with it

// The farmer's cow stands by the road; once she is led along she is where you are, until she is tied to the tree in the pasture.
constexpr int ROPE = 3;
struct Post { V3 at; float yaw; };
constexpr Post COW_WAITS{{-1050, 0, -1505}, 116.6f * PI / 180}, COW_GRAZES{{254.6f, 0, -506}, 314.9f * PI / 180};
constexpr V3 TREE{180, 0, -227};
constexpr float ROPE_HIGH = 92;                      // the rope goes round it so high

struct Options {
    std::string shot;
    int w = 1280, h = 720, view = 0;
    std::vector<std::array<float, 4>> at;
    bool old = false, walk = false, flat = false, again = false;
    std::string keep;   // the folder for what is painted, the program's own; "": none
    double when = 3;
    int line = 0, have = 0, cow = -1;     // in tests: that the farmer says; the thing that one carries; how far it is with the cow
    std::array<float, 3> cowAt{};         // going on where one was: where she stood on the rope (nothing: beside one)
    std::string farmer() const { return keep.empty() ? "" : keep + "farmer.painted"; }
    std::string dog() const { return keep.empty() ? "" : keep + "dog.painted"; }
    std::string chenLai() const { return keep.empty() ? "" : keep + "chenlai.painted"; }
    std::string dragons() const { return keep.empty() ? "" : keep + "dragon.painted"; }
    std::string cows() const { return keep.empty() ? "" : keep + "cow.painted"; }
    std::string kept(int place) const { return keep.empty() ? "" : keep + PLACES[place].name + ".painted"; }
};

void find(dl::Resources& res, std::vector<std::string> dirs) {
    if (dirs.empty()) {
        const char* base = SDL_GetBasePath();
        for (fs::path p : {fs::path(base ? base : "."), fs::path(".")}) dirs.push_back(p.string()), dirs.push_back((p / "..").string());
#ifdef _WIN32
        for (char c = 'D'; c <= 'Z'; c++) dirs.push_back(std::string(1, c) + ":\\");
#endif
    }
    std::error_code ec;
    for (const std::string& d : dirs) {
        if (!fs::is_directory(d, ec)) continue;
        bool any = false;
        for (const char* n : {"DRAGON1", "DRAGON2"})
            if (fs::is_regular_file(fs::path(d) / n, ec)) res.addArchive((fs::path(d) / n).string()), any = true;
        res.addDirectory(d);
        if (any) break;   // one game is enough
    }
}

// Out of whatever one walked into: along its edge.
void keepOut(const Room& r, V3& p) {
    const float BODY = r.eye * 0.15f;   // how much room one takes, each way
    for (int again = 0; again < 4; again++) {
        for (const Block& b : r.blocks) {
            if (b.r > 0) {
                const float dx = p.x - b.x0, dz = p.z - b.z0, d = std::sqrt(dx * dx + dz * dz), need = b.r + BODY;
                if (d < need && d > 0.01f) p.x = b.x0 + dx / d * need, p.z = b.z0 + dz / d * need;
                continue;
            }
            const float nx = std::clamp(p.x, b.x0, b.x1), nz = std::clamp(p.z, b.z0, b.z1);
            const float dx = p.x - nx, dz = p.z - nz, d = std::sqrt(dx * dx + dz * dz);
            if (d >= BODY) continue;
            if (d > 0.01f) { p.x = nx + dx / d * BODY, p.z = nz + dz / d * BODY; continue; }
            const float out[4] = {p.x - b.x0, b.x1 - p.x, p.z - b.z0, b.z1 - p.z};   // inside it: the shortest way
            const int k = int(std::min_element(out, out + 4) - out);
            if (k == 0) p.x = b.x0 - BODY;
            if (k == 1) p.x = b.x1 + BODY;
            if (k == 2) p.z = b.z0 - BODY;
            if (k == 3) p.z = b.z1 + BODY;
        }
        p.x = std::clamp(p.x, r.x0 + BODY, r.x1 - BODY), p.z = std::clamp(p.z, r.z0 + BODY, r.z1 - BODY);
    }
}

// The cow on the rope, where one has just come to a place: beside one and a little behind, wherever there is room for her.
void beside(const Room& room, V3 eye, float yaw, Herd& herd) {
    const V3 you{eye.x, 0, eye.z};
    auto off = [&](V3 p) { const V3 was = p; keepOut(room, p); return length(p - was); };
    float best = 1e9f;
    for (float turn : {0.f, 0.5f, -0.5f, 1.f, -1.f, 1.6f, -1.6f, 2.4f, -2.4f, 3.1f})
        for (float side : {125.f, -125.f}) {
            const V3 way{std::sin(yaw + turn), 0, std::cos(yaw + turn)}, mid = you + V3{way.z, 0, -way.x} * side - way * 60.f;
            float bad = 12 * std::fabs(turn) + (side < 0 ? 8.f : 0.f);
            for (float k : {-130.f, -80.f, -20.f, 40.f, 80.f, 140.f}) bad += off(mid + way * k);
            for (float k : {0.25f, 0.5f, 0.75f, 1.f}) bad += 10 * (off(mix(you, mid, k)) + off(mix(you, mid + way * Cow::FRONT, k)));      // (no fence between)
            if (bad < best) best = bad, herd.put(mid, yaw + turn);
        }
    herd.does = Herd::LED;
}

// How much life you have left, and whoever you fight (none: no name); each 0 to 1.
SDL_Surface* lives(float you, const std::string& name, float his) {
    const int rows = name.empty() ? 1 : 2, W = 330;
    SDL_Surface* s = SDL_CreateSurface(W, rows * 18 + 6, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer* r = s ? SDL_CreateSoftwareRenderer(s) : nullptr;
    if (!r) return s;
    SDL_SetRenderDrawColor(r, 0, 0, 0, 130);
    SDL_RenderClear(r);
    for (int i = 0; i < rows; i++) {
        const float y = float(i * 18 + 6), k = std::clamp(i ? his : you, 0.f, 1.f);
        SDL_SetRenderDrawColor(r, 235, 215, 170, 255);
        SDL_RenderDebugText(r, 8, y + 2, i ? name.c_str() : "You");
        const SDL_FRect all{120, y, 202, 12}, in{121, y + 1, 200, 10}, left{121, y + 1, 200 * k, 10}, shine{121, y + 2, 200 * k, 3};
        SDL_RenderFillRect(r, &all);
        SDL_SetRenderDrawColor(r, 34, 22, 16, 255), SDL_RenderFillRect(r, &in);
        if (i) SDL_SetRenderDrawColor(r, 150, 42, 26, 255); else SDL_SetRenderDrawColor(r, 78, 128, 52, 255);
        SDL_RenderFillRect(r, &left);
        if (i) SDL_SetRenderDrawColor(r, 196, 84, 58, 255); else SDL_SetRenderDrawColor(r, 128, 176, 88, 255);
        SDL_RenderFillRect(r, &shine);
    }
    SDL_RenderPresent(r);
    SDL_DestroyRenderer(r);
    return s;
}

SDL_Surface* write(const std::vector<std::string>& lines) {
    size_t wide = 0;
    for (const std::string& l : lines) wide = std::max(wide, l.size());
    SDL_Surface* s = SDL_CreateSurface(int(wide) * 8 + 12, int(lines.size()) * 11 + 9, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer* r = s ? SDL_CreateSoftwareRenderer(s) : nullptr;
    if (!r) return s;
    SDL_SetRenderDrawColor(r, 0, 0, 0, 150);
    SDL_RenderClear(r);
    SDL_SetRenderDrawColor(r, 235, 215, 170, 255);
    for (size_t i = 0; i < lines.size(); i++) SDL_RenderDebugText(r, 6, 6 + 11 * float(i), lines[i].c_str());
    SDL_RenderPresent(r);
    SDL_DestroyRenderer(r);
    return s;
}

float turnTo(float from, float to) { return std::remainder(to - from, 2 * PI); }

// The next moment of what he says, on his face. Which of the mouth's pictures it takes.
template <class Man> int speak(Story& story, Man& life, double seconds, float gain) {
    story.step(seconds, gain);
    // The game's pictures of him are in fives: the mouth closed, half open, open... with other brows in each.
    static constexpr float OPEN[] = {0, 0.55f, 0.85f, 1, 0.75f}, BROW[] = {0, -0.45f, 0.75f, 0, 0, 0, 0.25f, 0.45f, -0.35f};
    const int n = std::max(0, story.picture());
    const float open = std::clamp(OPEN[n % 5] * (0.25f + 0.75f * story.loud()), 0.f, 1.f);
    life.loud = story.loud();
    life.jaw += (open - life.jaw) * float(1 - std::exp(-seconds * 22));
    life.brow += (BROW[std::min(n / 5, 8)] - life.brow) * float(1 - std::exp(-seconds * 7));
    return int(std::min(1.f, life.jaw * 4) * 5 + 0.5f);
}

// While he talks he fills the picture from his head to his waist, in the middle.
constexpr float HIS_MIDDLE = 130, HALF = 45;
float closer(V3 at, V3 eye, float tall, float big = 1) {
    const float x = at.x - eye.x, z = at.z - eye.z;
    return std::clamp(HALF * big / std::max(1.f, std::sqrt(x * x + z * z)) * tall / 0.52f, 0.12f, 0.75f);     // (the wheel still counts)
}

// On the way through the hatch under the catacombs' trapdoor, one comes in by it: falling, or climbing out.
enum Jump { WALKED, FELL, CLIMBED };
// The Dragon Knight's round about his coffin, as the game has it.
std::vector<V3> knightsRound() {
    std::vector<V3> o;
    for (const auto& [x, z] : std::vector<std::pair<float, float>>{{-235, -1620}, {-235, -710}, {442, -710}, {442, -1620}}) o.push_back({x * vault::K, vault::DOWN * vault::K, z * vault::K});
    return o;
}
// Chen Lai's, between the stones and under the first two gates, and back beside his own steps.
std::vector<V3> hisWay() { return {{-3255, 0, -2500}, {-3260, 0, -3360}, {-3160, 0, -3330}, {-3150, 0, -1660}, {-3250, 0, -1640}}; }
// Where the weapons lie on the farm that somebody can take: in the cart, and on the ground behind the house.
Arms::Held inCart(bool there) {
    const V3 y = unit({26, 13.3f, 16}), up = unit(cross(cross(y, {0, 1, 0}), y));      // (the cart's floor slopes)
    return {there, V3{1174, -63.3f, -95.4f} - y * 6 + up * 1.4f, {cross(y, up), y, up}, 0.75f};
}
Arms::Held behindHouse(const Room& room, bool there) {
    const V3 end{339, 0, -2164}, head{431, 0, -2070}, y = unit(head - end), x{-y.z, 0, y.x};
    constexpr float BIG = 1.5f;
    return {there, V3{head.x, (room.ground ? room.ground(head.x, head.z) : 0) + 8 * BIG, head.z} - y * (53 * BIG), {x, y, {0, 1, 0}}, BIG};
}

// Everything at one place, until one leaves for another (returned: which; and where to begin there, if it was through a door) or quits (-1; in tests: -2 if it failed).
int visit(int which, const Options& o, std::vector<std::array<float, 4>>& arrive, const dl::Resources& res, Story* story, std::unique_ptr<SDL_Window, void (*)(SDL_Window*)>& window, std::unique_ptr<Gpu>& gpu_, std::unique_ptr<Cow>& cow, std::string& news, Keeper& keeper, bool& anew, Jump& jump) {
    Look look;
    const std::string& shot = o.shot;
    const int w = o.w, h = o.h, view = o.view;
    look.shadows = o.flat ? 0.f : 1.f;
    const Place& place = PLACES[which];
    Room room = place.build();
    if (which == ROAD) room.doors.push_back({-2720, -3790, -2655, -3330, {-1, 0, 0}, "stones", -3685, 4400, 270});
    look.eye = {room.start.x, 0, room.start.z}, look.yaw = room.startYaw * PI / 180, look.pitch = room.startPitch * PI / 180;
    auto climb = [&](V3 p) { return room.climb ? room.climb(p.x, p.z) : 0; };         // how much higher one stands there: stairs
    look.eye.y = climb(look.eye);
    auto stand = [&](const std::array<float, 4>& a) { look.eye = {a[0], climb({a[0], 0, a[1]}), a[1]}, look.yaw = a[2] * PI / 180, look.pitch = a[3] * PI / 180; };
    if (!o.at.empty()) stand(o.at[0]);
    if (room.outdoors) look.bright = 1.15f;

    if (o.walk) {   // no graphics card, no game's files
        int stuck = 0;
        V3 p = look.eye;
        p.y = 0;
        for (V3 t : room.round) {
            float moved = 1e9f;
            for (int i = 0; i < 4000 && length(t - p) > 4 && moved > 0.02f; i++) {
                const V3 was = p;
                p = p + unit(t - p) * 2.5f;
                keepOut(room, p);
                moved = length(p - was);
            }
            const bool ok = length(t - p) <= 4;
            std::printf("to %.0f,%.0f: %s at %.0f,%.0f\n", double(t.x), double(t.z), ok ? "there" : "stopped", double(p.x), double(p.z));
            stuck += !ok;
        }
        if (room.outdoors) {     // the same round once more, with the cow on the rope: she must keep up, and not go through things
            Herd herd;
            p = look.eye;
            beside(room, p, look.yaw, herd);
            const auto roomFor = [&](V3& q) { const float y = q.y; keepOut(room, q), keepOut(room, q), q.y = y; };
            float far = 0, in = 0, slow = 0;
            double took = 0;
            int lost = 0;
            for (V3 t : room.round) {
                float left = 60;                 // seconds to get there
                for (; left > 0 && length(t - p) > 12; left -= 1 / 60.f) {
                    const V3 way = unit(t - p), was = p;
                    const float yaw = std::atan2(way.x, way.z);
                    p = p + way * (2.7f * room.eye / 60 * herd.lets(p, way));
                    keepOut(room, p), herd.keepOff(p, room.eye * 0.15f), keepOut(room, p);
                    herd.step(1 / 60.f, p, yaw, roomFor);
                    const V3 h = herd.head();
                    V3 q = h;
                    roomFor(q);
                    far = std::max(far, length(h - p)), in = std::max(in, length(q - h)), slow += length(p - was) < 0.5f * 2.7f * room.eye / 60 ? 1 / 60.f : 0.f, took += 1 / 60.;
                }
                lost += left <= 0;
            }
            std::printf("with the cow: %d not reached, %.0f s (%.0f slowly); her head at the most %.0f away, %.0f into things\n", lost, took, double(slow), double(far), double(in));
            stuck += lost > 0 || !(far < 700);
        }
        return stuck ? -2 : -1;
    }

    constexpr int SIZE = 6144;
    const Uint64 start = SDL_GetTicks();
    std::unique_ptr<Views> views;
    Atlas atlas;
    std::unique_ptr<Farmer> farmer;
    std::unique_ptr<Dog> dog;
    std::unique_ptr<Skeleton> bones;
    std::unique_ptr<Dragon> dragon;
    Watcher knight(knightsRound());
    constexpr float CRYPT_FLOOR = vault::DOWN * vault::K;
    std::unique_ptr<Arms> arms;
    std::unique_ptr<Swordsman> lai;              // he walks under the stone gates
    Stroll stroll(hisWay());
    const bool below = which == CATACOMBS, scripted = below && story && story->scripted();
    // The dog of this place, if there is one: in the kennel's gate; on the road, as long as he hasn't heard the whistle.
    const bool byStones = which == ROAD;
    Watch watch(byStones ? STONES_DOG : DOG_PLACE, byStones ? STONES_DOG_LOOKS : DOG_LOOKS, byStones ? 0.9f : 0.35f);
    const bool withDog = !o.old && (which == KENNEL || (byStones && story && story->barred()));
    const std::vector<V3> along = {{-2650, 0, -3580}, {-3200, 0, -3565}, {-4200, 0, -3608}, {-5400, 0, -3650}};
    Life life(HIS_PLACE, HE_LOOKS, HIS_OTHER);
    // Is the cow here? By the road until she is led away; then with you, wherever there is room for her.
    Herd herd;
    if (story && which == PASTURE) story->toPasture();
    const int cowIs = story ? story->cow() : 0;
    const bool withCow = room.outdoors && !o.old && (which == ROAD ? cowIs <= 1 : which == PASTURE ? cowIs >= 1 : cowIs == 1);
    int large = 0;
    float detail = 0;
    std::string wrong;
    std::atomic<int> far{0};
    std::atomic<bool> done{false}, painting{false};
    bool kept = false;
    std::thread work([&] {   // (so that the window goes on answering)
        try {
            views = std::make_unique<Views>(res, place.file, room);
            detail = pack(room, SIZE);
            // Painted before, from the same pictures by the same program?
            Mark mark = programMark();
            views->mark(mark);
            mark.add(SIZE);
            for (const Patch& p : room.patches) mark.add(p.x), mark.add(p.y), mark.add(p.pw), mark.add(p.ph);
            const std::string file = o.kept(which);
            kept = !file.empty() && !o.again && loadPainting(file, mark.n, atlas, large);
            if (!kept) {
                painting = true;
                large = views->readAll();
                atlas = bake(room, views->shots, views->things(room), SIZE, [&](float f) { far = int(f * 100); });
                views->forget();
                if (!file.empty() && !savePainting(file, mark.n, atlas, large)) std::fprintf(stderr, "Can't write %s: it will be painted again the next time\n", file.c_str());
            }
            relieve(room, atlas);
            if (!which && !o.old) farmer = Farmer::make(res, o.farmer(), o.again);
            if (withDog) dog = Dog::make(res, o.dog(), o.again);
            if (below && !o.old) bones = Skeleton::make(res);
            if (which == TOMB && !o.old) dragon = Dragon::make(res, o.dragons(), o.again);
            if (which == GATES_ && !o.old) lai = Swordsman::make(res, o.chenLai(), o.again);
            if (withCow && !cow) cow = Cow::make(res, o.cows(), o.again);
            if (!o.old && story) arms = Arms::make(res);
        } catch (const std::exception& e) { wrong = e.what(); }
        done = true;
    });
    bool leave = false;
    while (!done) {
        SDL_Delay(30);
        if (!window) continue;
        SDL_SetWindowTitle(window.get(), (painting ? "Dragon Lore in 3D: painting " + std::string(place.title) + " from your pictures, " + std::to_string(far) + "% (only this once)" : "Dragon Lore in 3D: to " + std::string(place.title)).c_str());
        for (SDL_Event e; SDL_PollEvent(&e);) leave = leave || e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE);
    }
    work.join();
    if (!wrong.empty()) throw std::runtime_error(wrong);
    if (leave) return -1;
    const std::vector<Shot>& shots = views->shots;
    size_t triangles = 0;
    for (const Patch& p : room.patches) triangles += p.tri.size() / 3;
    std::printf("%zu triangles, detail %.2f\n", triangles, double(detail));
    std::printf("%zu views, %d of them AI upscaled; %s in %.1f s\n", shots.size(), large, kept ? "painted before; ready" : "painted", double(SDL_GetTicks() - start) / 1000);

    if (farmer) std::printf("the farmer: %zu triangles, %d of his 137 pictures AI upscaled%s\n", farmer->tri.size() / 3, farmer->large, farmer->kept ? "; painted before" : "");

    if (withCow && cow) std::printf("the cow: %zu triangles%s\n", cow->tri.size() / 3, cow->kept ? "; painted before" : "");
    // Where she is when one comes: at her place; or on the rope, a little behind and to the right, wherever there is room.
    auto roomFor = [&](V3& p) {
        const V3 was = p;
        keepOut(room, p), keepOut(room, p);
        p.y = was.y;
    };
    auto tieHer = [&] {      // round the trunk as it is at that height
        const float high = -room.eye + ROPE_HIGH;
        V3 low{1e9f, high, 1e9f}, top{-1e9f, high, -1e9f};
        for (const Patch& p : room.patches)
            if (p.material == kBark)
                for (const Vertex& v : p.v) {
                    const float dx = v.p.x - TREE.x, dz = v.p.z - TREE.z;
                    if (std::fabs(v.p.y - high) < 14 && dx * dx + dz * dz < 60 * 60) low = {std::min(low.x, v.p.x), high, std::min(low.z, v.p.z)}, top = {std::max(top.x, v.p.x), high, std::max(top.z, v.p.z)};
                }
        if (low.x > top.x) herd.tie(V3{TREE.x, high, TREE.z}, 26);
        else herd.tie((low + top) * 0.5f, std::max(top.x - low.x, top.z - low.z) / 2 + 1.2f);
    };
    auto cowComes = [&] {
        const int now = story ? story->cow() : 0;
        if (which == PASTURE && now >= 3) { herd.put(COW_GRAZES.at, COW_GRAZES.yaw), tieHer(); return; }
        if (now < 1) { herd.put(COW_WAITS.at, COW_WAITS.yaw); return; }
        beside(room, look.eye, look.yaw, herd);
        if (const auto& [x, z, yaw] = o.cowAt; x != 0 || z != 0) herd.put({x, 0, z}, yaw);
    };
    if (withCow && cow) cowComes();
    // The rope's other end: in one's right hand.
    auto hand = [&] { const float s = std::sin(look.yaw), c = std::cos(look.yaw); return look.eye + V3{c * 26 + s * 34, -room.eye * 0.42f, c * 34 - s * 26}; };

    if (dog) std::printf("the dog: %zu triangles, %d of his 320 pictures AI upscaled%s\n", dog->tri.size() / 3, dog->large, dog->kept ? "; painted before" : "");

    if (dragon) std::printf("the Dragon Knight: %zu triangles%s\n", dragon->tri.size() / 3, dragon->kept ? "; painted before" : "");
    if (lai) std::printf("Chen Lai: %zu triangles, %d of his 161 pictures AI upscaled%s\n", lai->tri.size() / 3, lai->large, lai->kept ? "; painted before" : "");
    if (bones) std::printf("the skeleton: %zu triangles\n", bones->tri.size() / 3);
    // The catacombs' moving parts: how far each gate is open (0 to 1), and how far the ball has rolled.
    using namespace deep;
    float swung[2] = {}, lid = 0, rolled = 0, speed = 0, shake = 0;
    bool rolls = false;
    constexpr float LAST = (BALL - BREAKS) * K;
    auto show = [&](Gpu& gpu, int n) {
        const float t = n <= GATE_CELL ? swung[n - 1] * swung[n - 1] * (3 - 2 * swung[n - 1]) : 0;
        if (n == GATE_IN) gpu.part(n, true, Gpu::turned(V3{HINGE, 0, GATE} * K, {0, 1, 0}, -1.82f * t));
        if (n == GATE_CELL) gpu.part(n, true, Gpu::turned(V3{HINGE2, 0, GATE2} * K, {0, 1, 0}, 1.62f * t));
        if (n == STONE_BALL) gpu.part(n, rolled < LAST, Gpu::turned(V3{BALL, DOWN + BIG - 7.6f, BALL_Z} * K, {0, 0, 1}, rolled / (BIG * K), {-rolled, 0, 0}));
        if (n == SHARDS) gpu.part(n, rolled >= LAST), gpu.things(0, rolled >= LAST && (!story || !scripted || story->lies(Story::KEY)));
        if (n == LID) gpu.part(n, true, Gpu::turned(V3{TRAP_X, DOWN, -470} * K, {1, 0, 0}, -1.75f * lid * lid * (3 - 2 * lid)));
        if (n == PLATE) gpu.part(n, true, Gpu::turned({}, {0, 1, 0}, 0, {0, 0, rolled > 0 || rolls ? -1.7f * K : 0}));
    };
    if (scripted) for (int d : {2, 3}) swung[d - 2] = story->locked(Story::DEEP, d) ? 0.f : 1.f;
    if (scripted && story->sprung()) rolled = LAST;
    Guard guard(hisRound(rolled < LAST), 8);

    // One's arm, with what is in the hand.
    Swing swing;
    Arms::Which inHand = story ? Arms::which(story->weapon()) : Arms::NONE;
    auto arm = [&](Gpu& gpu, float walked, float moves) {
        if (swing.away() || !inHand) { gpu.stand({}, {}, 0, Gpu::HAND); return; }
        Arms::Held hold, none;
        V3 elbow;
        swing.now(walked, moves, float(std::fmod(look.seconds, 3600.0)), hold, elbow);
        if (inHand == Arms::HAMMER) hold.size *= 0.78f;      // (or one would see nothing but it)
        gpu.stand(arms->pose(inHand == Arms::SWORD ? hold : none, inHand == Arms::HAMMER ? hold : none, inHand == Arms::KNIFE ? hold : none, &elbow, hold), {}, 0, Gpu::HAND);
    };
    auto lay = [&](Gpu& gpu) {               // what lies about on the farm
        if (which || !arms) return;
        auto lies = [&](int n) { return !story || !story->can(HIS_FARM) || story->lies(n); };
        const bool sword = lies(Arms::SWORD_IS), hammer = lies(Arms::HAMMER_IS);
        gpu.stand(sword || hammer ? arms->pose(inCart(sword), behindHouse(room, hammer), {}, nullptr, {}) : std::vector<Farmer::Point>(), {}, 0, Gpu::LYING);
    };

    if (!shot.empty()) {
        Gpu gpu(nullptr, room, atlas);
        if (arms) {
            if (!which) gpu.figure(arms->places, arms->tri, arms->atlas, Gpu::LYING), lay(gpu);
            gpu.figure(arms->places, arms->tri, arms->atlas, Gpu::HAND);
            swing.show(inHand);
            for (int i = 0; i < 60; i++) swing.step(1 / 60.f);
            arm(gpu, 0, 0);
        }
        if (below && !o.old) {
            if (o.line == 3) rolled = LAST, swung[0] = swung[1] = 1;
            for (int n = 1; n < PARTS; n++) show(gpu, n);
        }
        if (bones) {
            gpu.figure(bones->places, bones->tri, bones->atlas);
            if (o.line == 2) guard.lie(*bones, DOWN * K);
            if (o.line == 1) guard.rouse();
            for (double t = 0; t < o.when; t += 1 / 60.) guard.step(1 / 60.f, look.eye, true, [](V3&) {});
            gpu.stand(guard.now(*bones, DOWN * K, 1 / 60.f), guard.at);
        }
        if (dragon) {
            gpu.figure(dragon->places, dragon->tri, dragon->atlas);
            if (o.line == 1) knight.roar();
            Fires fires;
            std::vector<Gpu::Flare> flares;
            std::vector<Gpu::Glow> lights;
            // (3 to 7: what he does in a fight, just begun when he has turned to one; 8: he falls)
            const bool fights = o.line >= 3 && o.line <= 8;
            for (double t = fights ? -4 : 0; t < o.when; t += 1 / 60.) {
                if (fights && t < 0 && t + 1 / 60. >= 0) { if (o.line == 8) knight.fall([&](V3& p) { keepOut(room, p); }); else knight.rouse(), knight.begin(Watcher::Act(o.line - 2)); }
                knight.step(1 / 60.f, o.line == 2 ? V3{0, 0, 1e5f} : look.eye, false, [](V3&) {});
                knight.launch(fires, look.eye, {}, CRYPT_FLOOR), fires.step(1 / 60.f, look.eye, [](V3) { return false; }, [](int) {});
                flares.clear(), lights.clear(), knight.show(flares, lights, CRYPT_FLOOR, look.eye), fires.show(flares, lights);
            }
            gpu.stand(knight.now(*dragon, CRYPT_FLOOR), knight.at), gpu.fire(flares, lights);
        }
        if (farmer) {
            gpu.figure(farmer->places, farmer->tri, farmer->atlas);
            const Farmer::Mouth mouth = o.line && story ? farmer->mouth() : Farmer::Mouth();
            if (o.line && story) story->say(1, o.line), life.talks = true;
            int face = -1;
            for (double t = 0; t < o.when; t += 1 / 60.) {
                if (life.talks) face = speak(*story, life, 1 / 60., 0);
                life.step(1 / 60.f, look.eye);
            }
            if (life.talks) {
                look.tall = closer(life.at, look.eye, look.tall);
                const float x = life.at.x - look.eye.x, z = life.at.z - look.eye.z;
                look.yaw = std::atan2(x, z), look.pitch = std::atan2((room.ground ? room.ground(life.at.x, life.at.z) : 0) + HIS_MIDDLE - look.eye.y, std::sqrt(x * x + z * z));
                gpu.mouth(mouth, face);
                SDL_Surface* s = story->write(story->words(), true);
                gpu.caption(s), SDL_DestroySurface(s);
            }
            const auto points = life.now(*farmer, room.ground);
            gpu.stand(points, life.at);
        }
        if (lai) {
            gpu.figure(lai->places, lai->tri, lai->atlas);
            if (o.line && story) story->say(2, o.line), stroll.talks = true;
            int face = -1;
            for (double t = 0; t < o.when; t += 1 / 60.) {
                if (stroll.talks) face = speak(*story, stroll, 1 / 60., 0);
                stroll.step(1 / 60.f, look.eye);
            }
            if (stroll.talks) {
                look.tall = closer(stroll.at, look.eye, look.tall, Stroll::BIG);
                const float x = stroll.at.x - look.eye.x, z = stroll.at.z - look.eye.z;
                look.yaw = std::atan2(x, z), look.pitch = std::atan2(room.ground(stroll.at.x, stroll.at.z) + HIS_MIDDLE * Stroll::BIG - look.eye.y, std::sqrt(x * x + z * z));
                gpu.mouth(lai->mouth(), face);
                SDL_Surface* s = story->write(story->words(), true);
                gpu.caption(s), SDL_DestroySurface(s);
            }
            gpu.stand(stroll.now(*lai, room.ground), stroll.at);
        }
        if (dog) {
            gpu.figure(dog->places, dog->tri, dog->atlas);
            if (o.line && byStones) watch.obey(along);
            else if (o.line) watch.leave(DOG_GOES);       // (as if he had his bone)
            for (double t = 0; t < o.when; t += 1 / 60.) watch.step(1 / 60.f, look.eye);
            gpu.stand(watch.now(*dog, room.ground), watch.at);
        }
        if (withCow && cow) {
            gpu.figure(cow->places, cow->tri, cow->atlas, Gpu::COW);
            for (double t = 0; t < o.when; t += 1 / 60.) herd.step(1 / 60.f, look.eye, look.yaw, roomFor);
            gpu.stand(herd.now(*cow, room.ground, hand()), herd.at, herd.yaw, Gpu::COW);
        }
        look.seconds = o.when, look.fresh = o.old ? 0.f : 1.f;
        const size_t dot = shot.rfind('.');
        const int all = view < 0 ? int(shots.size()) : o.at.size() > 1 ? int(o.at.size()) : 0;
        for (int v = 1; v <= all; v++) {   // several, numbered
            if (view < 0) {
                const Camera& c = shots[size_t(v - 1)].camera;
                look.eye = c.eye, look.yaw = c.yaw(), look.pitch = 0, look.tall = 100 / c.lens.fy;
            } else {
                stand(o.at[size_t(v - 1)]);
            }
            SDL_Surface* s = gpu.shot(look, w, h);
            const bool ok = s && SDL_SaveBMP(s, (shot.substr(0, dot) + std::to_string(v) + ".bmp").c_str());
            SDL_DestroySurface(s);
            if (!ok) return -2;
        }
        if (all) return -1;
        if (view > 0 && view <= int(shots.size())) {
            const Camera& c = shots[size_t(view - 1)].camera;
            look.eye = c.eye, look.yaw = c.yaw(), look.pitch = 0, look.tall = 100 / c.lens.fy;
        }
        SDL_Surface* s = gpu.shot(look, w, h);
        const bool ok = s && SDL_SaveBMP(s, shot.c_str());
        SDL_DestroySurface(s);
        std::printf("%s: %s\n", gpu.card(), ok ? shot.c_str() : SDL_GetError());
        return ok ? -1 : -2;
    }

    gpu_.reset();
    gpu_ = std::make_unique<Gpu>(window.get(), room, atlas);
    Gpu& gpu = *gpu_;
    atlas = {};
    const size_t others = room.blocks.size();
    // He is in one's way: his trunk, his neck, his tail.
    auto bulk = [&] {
        room.blocks.resize(others);
        if (!dragon) return;
        if (knight.dead()) { for (V3 p : knight.lies()) room.blocks.push_back({p.x, p.z, 0, 0, 30}); return; }
        for (const auto& [on, wide] : {std::pair{-72.f, 14.f}, {-44.f, 24.f}, {-8.f, 44.f}, {34.f, 38.f}, {68.f, 26.f}, {98.f, 22.f}}) room.blocks.push_back({knight.at.x + std::sin(knight.yaw) * on, knight.at.z + std::cos(knight.yaw) * on, 0, 0, wide});
    };
    if (dragon) {
        gpu.figure(dragon->places, dragon->tri, dragon->atlas), dragon->atlas = {};
        if (story && story->can(Story::CRYPT) && !story->alive(Story::CRYPT)) knight.at = knightsRound()[3], knight.yaw = -2.2f, knight.fallen([&](V3& p) { keepOut(room, p); });
        else if (std::hypot(look.eye.x - knight.at.x, look.eye.z - knight.at.z) < 500) knight.at = knightsRound()[2];
        bulk();
    }
    const bool answers = dragon && story && story->can(Story::CRYPT);
    const std::unique_ptr<Growls> breath = dragon && story ? story->growls(Story::CRYPT) : nullptr;
    const bool talker = farmer && story && story->can(HIS_FARM);
    const bool lordly = lai && story && story->can(GATES_IS);      // (Chen Lai talks)
    auto has = [&](int n) { return res.tryLoad(std::string(PLACES[n].file) + ".KFG").has_value(); };
    // His cabin is locked until he has his bowl, as the script has it; not if the bowl can't be fetched.
    const bool lockable = talker && (story->lies(BOWL) || story->has(BOWL)) && has(KENNEL);
    auto locked = [&] { return lockable && story->locked(HIS_FARM, HIS_DOOR); };
    auto carry = [&] {
        SDL_Surface* s = story && story->held() ? story->icon(story->held()) : nullptr;
        gpu.carry(s), SDL_DestroySurface(s);
        if (below) { show(gpu, SHARDS); return; }
        for (size_t i = 0; i < room.things.size(); i++) gpu.things(int(i), !story || !story->can(HIS_FARM) || story->lies(room.things[i].number));
    };
    carry();
    if (arms) {
        if (!which) gpu.figure(arms->places, arms->tri, arms->atlas, Gpu::LYING), lay(gpu);
        gpu.figure(arms->places, arms->tri, arms->atlas, Gpu::HAND), arms->atlas = {};
    }
    std::string note;                        // what the program has to say, for some seconds
    double noted = 0;
    if (!news.empty()) note = news, noted = 6, news.clear();
    else if (which == PASTURE && withCow && cow && story->cow() == 2) note = "Here she can stay. Tie her to the tree by the shelter.", noted = 6;
    auto tell = [&](const std::string& t) { note = t, noted = 4; };
    Farmer::Mouth mouth;
    int face = 0;
    std::string caption;
    float greet = 0;                         // one is turned to him while this is above 0; looking elsewhere uses it up
    auto say = [&](const std::string& t, bool bright) {
        if (t == caption) return;
        caption = t;
        SDL_Surface* s = t.empty() ? nullptr : story->write(t, bright);
        gpu.caption(s), SDL_DestroySurface(s);
    };
    if (farmer) gpu.figure(farmer->places, farmer->tri, farmer->atlas);
    if (talker) mouth = farmer->mouth();
    auto hisBulk = [&] { room.blocks.resize(others), room.blocks.push_back({stroll.at.x, stroll.at.z, 0, 0, 62 * Stroll::BIG}); };
    if (lai) {
        gpu.figure(lai->places, lai->tri, lai->atlas), mouth = lai->mouth(), lai->atlas = {};
        if (std::hypot(look.eye.x - stroll.at.x, look.eye.z - stroll.at.z) < 200) stroll.at = hisWay()[3];      // (not where one goes on from a save)
        hisBulk();
    }
    // The dog lets nobody through the inner gate until he has the bone; unless that can't be fetched.
    if (dog) gpu.figure(dog->places, dog->tri, dog->atlas), dog->atlas = {};
    if (talker && !story->alive(HIS_FARM)) life.fallen(), life.bare = story->carried(HIS_FARM).empty();
    const bool herds = withCow && cow, leads = herds && story && story->canLead();
    if (herds) gpu.figure(cow->places, cow->tri, cow->atlas, Gpu::COW);
    Voice cowVoice;
    const dl::Pcm lows = herds && story ? story->sound("COW01.VOC") : dl::Pcm();
    double quiet = 7;                        // seconds until she lows again
    auto low = [&] { if (!lows.samples.empty()) cowVoice.play(lows); herd.low(), quiet = 24 + std::fmod(look.seconds * 7.7, 26.0); };
    const bool fetch = dog && story && story->can(KENNEL_IS) && (story->lies(BONE) || story->has(BONE)) && has(PASTURE);
    auto guards = [&] { return byStones ? dog && story->barred() : fetch && story->locked(KENNEL_IS, INNER_GATE); };
    if (dog && !byStones && !guards()) watch.settle(DOG_GOES);
    const std::unique_ptr<Growls> growls = dog && story ? story->growls(byStones ? ROAD_IS : KENNEL_IS) : nullptr;
    constexpr size_t OF_DOG = 3;
    // (before all others, which so have the last word: he pushes nobody through a fence)
    if (dog) room.blocks.insert(room.blocks.begin(), OF_DOG + 1, Block{1e7f, 1e7f, 1e7f + 1, 1e7f + 1, 0});
    auto block = [&] {
        static constexpr float ON[OF_DOG] = {62, 0, -66}, WIDE[OF_DOG] = {56, 52, 46};
        for (size_t i = 0; i < OF_DOG; i++)
            room.blocks[i] = {watch.at.x + std::sin(watch.yaw) * ON[i], watch.at.z + std::cos(watch.yaw) * ON[i], 0, 0, WIDE[i]};
        room.blocks[OF_DOG] = watch.leaves() ? Block{1e7f, 1e7f, 1e7f + 1, 1e7f + 1, 0} : byStones ? Block{-2800, -4500, STONES_DOG.x - 60, -2700, 0} : Block{10, DOG_PLACE.z - 115, 272, DOG_PLACE.z, 0};
    };
    if (dog) block();
    if (byStones && guards() && look.eye.x < STONES_DOG.x + 60) look.eye.x = STONES_DOG.x + 260;   // (from the stones, where one was without passing him: not into him)
    if (farmer) farmer->atlas = {};
    if (farmer) room.blocks.push_back({life.at.x, life.at.z, 0, 0, 62});
    // What is in one's way in the catacombs besides the walls: the gates' leaves, the ball or its pieces, and the skeleton.
    const size_t fixed = room.blocks.size();
    const float floor = DOWN * K;
    // (a gate whose key can't be fetched stands open)
    if (scripted && story->locked(Story::DEEP, 2) && !story->has(Story::OLD_KEY) && !(story->lies(Story::OLD_KEY) && has(CHAMBER))) swung[0] = 1;
    if (below && !scripted) swung[0] = swung[1] = 1;
    if (below && look.eye.z < (GATE2 - 20) * K && look.eye.x > 0) swung[1] = 1;       // (one has come up through the trapdoor)
    constexpr Block NOWHERE{1e7f, 1e7f, 1e7f + 1, 1e7f + 1, 0};
    auto bar = [&] {
        auto box = [](float x0, float z0, float x1, float z1) { return Block{x0 * K, z0 * K, x1 * K, z1 * K, 0}; };
        room.blocks.resize(fixed);
        room.blocks.push_back(swung[0] < 0.5f ? box(HINGE, GATE - 3, -634, GATE + 3) : box(-791, GATE, HINGE - 6, GATE + 118));
        room.blocks.push_back(swung[1] < 0.5f ? box(HINGE2, GATE2 - 3, 657, GATE2 + 3) : box(HINGE2 - 8, GATE2 - 122, HINGE2 + 3, GATE2));
        room.blocks.push_back(bones ? Block{guard.at.x, guard.at.z, 0, 0, guard.dead() ? 0.01f : 50.f} : NOWHERE);
        room.blocks.push_back(rolled < LAST ? Block{BALL * K - rolled, BALL_Z * K, 0, 0, BIG * K} : Block{-716 * K, -46 * K, 0, 0, 40});
    };
    if (below) { for (int n = 1; n < PARTS; n++) show(gpu, n); bar(); }
    if (bones) {
        gpu.figure(bones->places, bones->tri, bones->atlas), bones->atlas = {};
        if (scripted && !story->guarded()) guard.lie(*bones, floor);
        else if (rolled >= LAST || std::hypot(guard.at.x - look.eye.x, guard.at.z - look.eye.z) < 500) guard = Guard(hisRound(rolled < LAST), look.eye.x < 0 ? 0 : 6);
    }
    const std::unique_ptr<Growls> steps = lai && story ? story->growls(GATES_IS) : nullptr;
    const std::unique_ptr<Growls> grunts = talker ? story->growls(HIS_FARM) : nullptr;
    const std::unique_ptr<Growls> rattles = bones && story ? story->growls(Story::DEEP) : nullptr;
    Voice gateVoice, ballVoice, dramaVoice;
    const dl::Pcm creak = (below || which == PASSAGE) && story ? story->sound("DOOR07.VOC") : dl::Pcm(), drama = below && story ? story->sound("DRAMA1.MUS") : dl::Pcm();
    // The ball's rolling and its end are heard only in the film's music: here a low rumble, and stones breaking.
    dl::Pcm rumble, crash;
    if (below) {
        rumble.rate = crash.rate = 11025;
        uint32_t dice = 99;
        auto noise = [&] { dice = dice * 1103515245u + 12345u; return float(dice >> 16 & 0x7FFF) / 16384 - 1; };
        float low = 0, lower = 0, sharp = 0;
        for (int i = 0; i < 11025 * 8; i++) {
            const float t = float(i) / 11025;
            low += (noise() - low) * 0.045f, lower += (low - lower) * 0.05f;
            rumble.samples.push_back(uint8_t(std::clamp(128 + (low * 170 + lower * 900) * (0.75f + 0.25f * std::sin(t * 9 + std::sin(t * 3.1f))) * std::min(1.f, t * 2), 1.f, 255.f)));
        }
        for (int i = 0; i < 11025 * 2; i++) {
            const float t = float(i) / 11025, knock = std::exp(-std::fmod(t, 0.11f + 0.05f * std::floor(t * 3)) * 45) * std::exp(-t * 2.6f);
            sharp += (noise() - sharp) * 0.35f, low += (noise() - low) * 0.06f;
            crash.samples.push_back(uint8_t(std::clamp(128 + sharp * 190 * knock + low * 620 * std::exp(-t * 4), 1.f, 255.f)));
        }
    }
    enum At { NOTHING, OLD_GATE, STONE_PLATE, CELL_GATE, TRAPDOOR, HATCH, TOMB_DOOR, KNIGHT, KNIGHTS_RUBY, CHEN_LAI } at = NOTHING;      // what one stands before there
    SDL_SetWindowTitle(window.get(), ("Dragon Lore in 3D: " + std::string(place.title)).c_str());

    const std::vector<std::string> help = {
        "Mouse, or drag a finger on the right half: look   (click: catch the mouse, Esc: let it go)",
        "W A S D or arrows, or a finger on the left half: walk     Shift: run     Wheel: zoom",
        std::string("Tab (hold): the game's own picture from the nearest spot") + (talker ? "     E, or a click or tap when near: talk to the farmer" : lordly ? "     E, or a click or tap when near: talk to Chen Lai" : guards() && !byStones ? "     E, or a click or tap when near: give the dog something" : withCow && cow && story && story->cow() < 3 ? "     E, or a click or tap: put the rope on the cow, tie her to the tree" : below || which == PASSAGE ? "     E, or a click or tap when near: open it, push it, take it, jump" : answers ? "     E, or a click or tap when near: touch it, talk to him" : story && !room.things.empty() ? "     E, or a click or tap when near: take it" : ""),
        "1: the farm     2: the tavern     3: the cabin (or walk in at its door)     4: the kennel (or out of the farm's gate and right)     5: the pasture     6: the road (left of the gate)     7: the standing stones (west along the road)     8: the burial chamber (the western door there)     9: the catacombs (the eastern one)     0: the hall under them (through the trapdoor)     T: the Dragon Knight's tomb (behind the oak door there)     C: the circle of thrones (up the hill by the standing stones)     G: the stone gates (west of them)",
        std::string("L: new light, or as the game painted it") + (room.outdoors || !room.fire ? "" : "     F: fire") + "     Q: what you hold     Click, tap or Ctrl: strike     R: another weapon     X: shadows     F11: full screen     N, twice: begin anew     H: this help",
        std::to_string(large) + " of " + std::to_string(shots.size()) + " pictures AI upscaled" + (large ? "" : " (tools/upscale.py makes them sharper)") + "     " + gpu.card(),
    };
    bool showHelp = true, wantLight = true, wantFire = true, wantShadows = true, caught = SDL_GetWindowRelativeMouseMode(window.get()), full = SDL_GetWindowFlags(window.get()) & SDL_WINDOW_FULLSCREEN, comparing = false;
    auto words = [&](bool on) {
        SDL_Surface* s = on ? write(help) : nullptr;
        gpu.text(s);
        SDL_DestroySurface(s);
    };
    words(showHelp = noted <= 0);            // (not over what there is to say)
    // What one has done, and where one is: kept at once after whatever changes the story, else from time to time.
    double due = 1;                          // seconds until then
    Look from = look;                        // (while the game's own picture is shown: from where)
    auto remember = [&] {
        due = 20;
        const Look& now = comparing ? from : look;
        const bool led = withCow && cow && herd.does == Herd::LED;
        if (keeper.save({place.name, now.eye.x, now.eye.z, now.yaw * 180 / PI, now.pitch * 180 / PI, led ? herd.at.x : 0, led ? herd.at.z : 0, led ? herd.yaw : 0, story ? story->saved() : dl::Bytes()})) return;
        keeper.off(), std::fprintf(stderr, "Can't write lore3d.save beside the program\n");
        tell("What you do can't be saved: the program's folder can't be written to."), noted = 8;
    };
    double asked = -9;                       // when one last pressed N
    double shown = 0;
    float speedX = 0, speedZ = 0, tall = look.tall, step = 0, glide = 0;
    float rise = climb(look.eye);            // how much higher one stands than elsewhere
    int nearest = 0;
    bool near = false, facing = false;       // to speak to him; the dog bars one's way
    bool byBody = false;                     // the farmer's, whom one has killed
    bool byCow = false, byTree = false;      // near enough to put the rope on her, or to tie her
    const Thing* before = nullptr;           // what lies before one
    bool gave = false, knightWoken = false;  // the Dragon Knight: whether he just gave one something; whether he spoke to one
    bool opens = false, given = false;       // he goes to unlock his cabin; he gives what he owes for the cow
    Voice whistleVoice;
    const dl::Pcm blown = story ? story->sound("SIFFLET.VOC") : dl::Pcm();
    double blew = -9;                        // when one last blew it
    auto blow = [&] {
        if (look.seconds - blew < 1.2) return;
        blew = look.seconds, words(showHelp = false);
        if (!blown.samples.empty()) whistleVoice.gain(0.8f), whistleVoice.play(blown);
        if (!byStones || !guards()) { tell("You blow the whistle. Nobody comes."); return; }
        const bool seen = std::hypot(watch.at.x - look.eye.x, watch.at.z - look.eye.z) < 1500;
        story->whistle(), carry();
        if (!guards()) watch.obey(along), tell(seen ? "The dog knows that whistle. He goes, and the way is free." : "Over by the standing stones a dog hears it, and is off.");
    };
    // Another of the things one has into the hand; its name, as the game has it.
    auto change = [&] {
        if (!story || story->talking()) return;
        const int was = story->held();
        story->next(), carry(), words(showHelp = false), due = 0;
        const int n = story->held();
        tell(n == WHISTLE ? story->name(n) + ". E: blow it" : n ? story->name(n) : was ? "You put it away." : "You have nothing with you.");
    };
    int through = -1;                        // a hatch leads one there
    // ---- through the hatch, as in the game's films TRAPCUT2 (down) and TRAPCUT (up)
    enum Trip { NO, STEPS_IN, LANDS, LEAPS, COMES_OUT, GOES_IN } trip = NO;
    float since = 0;                         // how long that has been going on
    Look before_ = look;                     // and how one stood when it began
    Voice tripVoice, shoutVoice, blowVoice, hitVoice;
    const bool byHatch = below || which == PASSAGE;
    auto sound = [&](bool here, const char* n) { return here && story ? story->sound(n) : dl::Pcm(); };
    const dl::Pcm woosh = sound(true, "WOOSH04.VOC"), lands = sound(byHatch, "PAS02IN.VOC"), thud = sound(byHatch, "CORPS54.VOC"), leaps = sound(byHatch, "R_WERA06.VOC"), pulls = sound(true, "R_WERA03.VOC"), hits = sound(true, "KOUP34.VOC"), clang = sound(true, "METAL01.VOC");
    auto play = [&](Voice& v, const dl::Pcm& p, float gain) { if (!p.samples.empty()) v.gain(gain), v.play(p); };
    auto begin = [&](Trip t) { trip = t, since = 0, before_ = look, words(showHelp = false); };
    if (jump == FELL && which == PASSAGE) look.eye = {hall::MID * HALL_K, 0, hall::HATCH * HALL_K}, begin(LANDS), look.dark = 1;
    if (jump == CLIMBED && below) look.eye = {TRAP_X * K, 0, TRAP_Z * K}, lid = 1, show(gpu, LID), begin(COMES_OUT), look.dark = 1;
    jump = WALKED;
    // One moment of it.
    auto goOn = [&](float dt) {
        const float was = since;
        since += dt;
        auto now = [&](float t) { return was < t && since >= t; };
        auto from = [&](float a, float b) { const float k = std::clamp((since - a) / (b - a), 0.f, 1.f); return k * k * (3 - 2 * k); };
        auto over = [&](float a, float b) { return std::clamp((since - a) / (b - a), 0.f, 1.f); };
        const float x = (below ? TRAP_X * K : hall::MID * HALL_K), z = (below ? TRAP_Z * K : hall::HATCH * HALL_K);
        float up = 0;
        if (trip == STEPS_IN) {
            lid = std::max(lid, over(0, 1)), show(gpu, LID);
            const float dx = x - before_.eye.x, dz = z - before_.eye.z, k = from(0.95f, 1.6f), t = std::max(0.f, since - 1.62f);
            look.yaw = before_.yaw + turnTo(before_.yaw, std::atan2(dx, dz)) * from(0, 0.6f);
            look.pitch = before_.pitch + (-0.75f - before_.pitch) * from(0, 0.8f) - 0.5f * k * (1 - from(1.6f, 1.9f) * 0.8f);
            look.eye.x = before_.eye.x + dx * k, look.eye.z = before_.eye.z + dz * k;
            up = 6 * std::sin(PI * over(1.3f, 1.62f)) - 700 * t * t, look.dark = from(1.68f, 2);
            if (now(1.7f)) play(tripVoice, woosh, 0.6f);
            if (since > 2.1f) trip = NO, through = PASSAGE, jump = FELL, arrive = {{hall::MID * HALL_K, 232 * HALL_K, 180, 0}};
        } else if (trip == LANDS) {
            up = since < 0.585f ? 190 - 735 * since * since : -62 * (1 - from(0.75f, 1.5f));
            look.yaw = PI, look.pitch = -0.45f + 0.30f * from(0, 0.5f) + 0.15f * from(0.8f, 1.5f), look.dark = 1 - from(0, 0.3f);
            if (now(0.13f)) play(tripVoice, woosh, 0.6f);
            if (now(0.52f)) play(shoutVoice, thud, 0.45f);
            if (now(0.585f)) play(tripVoice, lands, 1);
            if (since > 1.5f) trip = NO;
        } else if (trip == LEAPS) {          // he crouches, leaps, hangs by his hands and swings, and is up
            const float k = from(0, 0.35f);
            look.eye.x = before_.eye.x + (x - before_.eye.x) * k, look.eye.z = before_.eye.z + (z - before_.eye.z) * k + 16 * std::sin(std::max(0.f, since - 0.72f) * 4.6f) * (1 - from(1.75f, 2.1f));
            look.pitch = before_.pitch + (1.05f - before_.pitch) * from(0.05f, 0.5f) - 0.5f * from(0.8f, 1.5f) - 0.4f * from(1.8f, 2.2f);
            up = -46 * from(0.05f, 0.33f) + (46 + 84) * from(0.44f, 0.76f) - 10 * std::sin(PI * over(0.76f, 1.2f)) - 12 * from(1.35f, 1.75f) + 135 * from(1.75f, 2.3f);
            look.dark = from(1.95f, 2.3f);
            if (now(0.455f)) play(tripVoice, lands, 1), play(shoutVoice, leaps, 0.8f);
            if (now(0.845f)) play(shoutVoice, pulls, 0.8f);
            if (now(1.755f)) play(tripVoice, woosh, 1);
            if (since > 2.35f) trip = NO, through = CATACOMBS, jump = CLIMBED, arrive = {{TRAP_X * K, (TRAP_Z + 62) * K, 0, 0}};
        } else if (trip == GOES_IN) {        // through the oak door, as it swings open
            const float dx = 106.7f * HALL_K - before_.eye.x, k = from(0.35f, 1.4f);
            look.yaw = before_.yaw + turnTo(before_.yaw, PI) * from(0, 0.6f), look.pitch = before_.pitch * (1 - from(0, 0.6f)), look.dark = from(0.5f, 1.35f);
            look.eye.x = before_.eye.x + dx * from(0, 0.7f), look.eye.z = before_.eye.z + (-172 * HALL_K - before_.eye.z) * k;
            if (since > 1.45f) trip = NO, through = TOMB, arrive.clear();
        } else if (trip == COMES_OUT) {
            up = -100 * (1 - from(0, 0.8f)), look.dark = 1 - from(0, 0.45f), look.yaw = 0, look.pitch = 0.25f * (1 - from(0.2f, 0.9f));
            look.eye.x = x, look.eye.z = z + 62 * K * from(0.45f, 1.25f);
            if (since > 1.3f) trip = NO;
        }
        look.eye.y = climb(look.eye) + up;
    };
    // ---- fighting
    constexpr float REACH = 240;             // so far one's weapon goes, with a step
    const bool hisFight = talker, guardFight = below && scripted && bones, knightFight = answers;
    Fires fires;                             // the Dragon Knight's
    float sinceFall = story && answers && !story->alive(Story::CRYPT) ? 9.f : 0;
    int burnt = -1;                          // by which of his blows one was hit last
    auto fighting = [&] { return life.fights() || (guardFight && guard.fights()) || (knightFight && knight.fights()); };
    float hurt = 0, beaten = -1;             // how much of the last blow one still sees; how long one has been lying there
    double heals = 0;
    int foe = 0;                             // whom one fights: his place's number
    std::string shownLives;
    auto fists = [&] { return story && !trip && beaten < 0 && !comparing && !story->talking() && arms; };
    auto strike = [&] {
        if (!fists()) return;
        words(showHelp = false);
        if (!story->weapon()) { tell("You have no weapon in your hand."); return; }
        if (story->held()) { while (story->held()) story->next(); carry(); }
        swing.strike();
    };
    auto otherWeapon = [&] {
        if (!fists() || swing.busy()) return;
        const int was = story->weapon(), n = story->another();
        words(showHelp = false), due = 0;
        tell(n ? story->name(n) + ". A click, or Ctrl: strike" : was ? "You put your weapon away." : "You have no weapon with you.");
    };
    // Your blow, when it comes to where he may stand.
    auto blow_ = [&] {
        play(blowVoice, woosh, 0.55f);
        auto before__ = [&](V3 p) { const float dx = p.x - look.eye.x, dz = p.z - look.eye.z; return std::hypot(dx, dz) < REACH && std::fabs(turnTo(look.yaw, std::atan2(dx, dz))) < 0.6f; };
        Duel* d = nullptr;
        if (guardFight && !guard.dead() && before__(guard.at)) d = &guard.duel, foe = Story::DEEP;
        else if (hisFight && !life.dead() && before__(life.at)) d = &life.duel, foe = HIS_FARM;
        const V3 his = knight.head(0);
        if (!d && knightFight && !knight.dead() && ((std::hypot(knight.at.x - look.eye.x, knight.at.z - look.eye.z) < REACH && before__(knight.at)) || (std::hypot(his.x - look.eye.x, his.z - look.eye.z) < 200 && before__(his)))) {
            foe = Story::CRYPT;
            const int harm = story->strike(foe, !knight.fights() || knight.open());
            knight.rouse(), swing.shaken(), due = 0;
            if (!harm) { play(hitVoice, clang, 0.7f), knight.leap(), tell("He gets out of your blow's way. Strike when he strikes."), noted = 1.6; return; }
            play(hitVoice, hits, 1);
            if (story->alive(foe)) { knight.flinch(); return; }
            story->slain(foe), room.blocks.resize(others), room.blocks.push_back({look.eye.x, look.eye.z, 0, 0, 40}), knight.fall([&](V3& p) { keepOut(room, p); }), bulk(), tell("The Dragon Knight falls. You may search him."), noted = 6;
            return;
        }
        if (!d && lai && before__(stroll.at)) {         // (to fight him is for later)
            stroll.startle(), swing.shaken(), play(hitVoice, clang, 0.7f), tell("He wards off your blow, and waits for you to come to your senses."), noted = 3;
            return;
        }
        if (!d) return;
        const bool calm = foe == HIS_FARM ? !life.fights() : !guard.fights();       // (he didn't expect it)
        const int harm = story->strike(foe, calm || d->open());
        if (foe == HIS_FARM) life.rouse(); else guard.rouse();
        swing.shaken(), due = 0;
        if (!harm) { play(hitVoice, clang, 0.7f), tell("He wards off your blow. Strike when he strikes."), noted = 1.6; return; }
        play(hitVoice, hits, 1), d->flinch();
        if (story->alive(foe)) return;
        story->slain(foe);
        if (foe == HIS_FARM) life.fall(), carry(), tell("The farmer falls. You may search him."), noted = 6;
        else guard.burst(V3{std::sin(look.yaw), 0.25f, std::cos(look.yaw)} * 170), tell("The skeleton falls to pieces."), noted = 5;
    };
    // What a blow of his does to you, if it reached you.
    auto wound = [&](int place_, bool burns) {
        const int harm = story->struck(place_);
        foe = place_, due = 0;
        if (harm < 0) { if (burns) tell("The fire goes past you by a hair."), noted = 1.2; else if (story->weapon()) play(hitVoice, clang, 0.6f); return; }
        hurt = 1, play(shoutVoice, pulls, 0.9f), play(hitVoice, hits, 0.8f);
        if (story->life() <= 0) beaten = 0, tell("You are beaten."), noted = 3;
    };
    // His: whoever still stands before him then may be hit.
    auto suffers = [&](Duel& d, V3 at_, float yaw_, int place_) {
        if (!d.lands()) return;
        const float dx = look.eye.x - at_.x, dz = look.eye.z - at_.z;
        if (beaten >= 0 || std::hypot(dx, dz) > 235 || std::fabs(turnTo(yaw_, std::atan2(dx, dz))) > 0.6f) return;
        wound(place_, false);
    };
    auto speakTo = [&](bool click = false) {
        if (trip || beaten >= 0) return;
        if (click && story && story->weapon() && fighting()) { strike(); return; }
        if (story && story->talking()) story->skip();
        else if (near) {
            const bool was = locked(), gives = story->has(BOWL), had = story->given();
            if (gives) story->ready(BOWL);
            story->begin(HIS_FARM), greet = 1, words(showHelp = false);
            opens = was && !locked();
            carry(), given = !had && story->given();
        } else if (facing && !byStones && story->has(BONE)) {
            story->ready(BONE), story->begin(KENNEL_IS), carry(), words(showHelp = false);
            if (!guards()) watch.leave(DOG_GOES), tell("He takes the bone, and lets you through.");
        } else if (byCow && story->has(ROPE)) {
            story->ready(ROPE), story->lead(), carry(), words(showHelp = false);
            if (story->cow() == 1) herd.does = Herd::LED, low(), tell("She comes along with you. The farmer wants her in the pasture.");
        } else if (byTree) {
            story->ready(ROPE), story->tie(), carry(), words(showHelp = false);
            if (story->cow() == 3) tieHer(), low(), tell("You tie the cow to the tree. The farmer will be glad to hear it.");
        } else if (at == OLD_GATE || at == CELL_GATE) {
            const int n = at == OLD_GATE ? 0 : 1;
            words(showHelp = false);
            if (!story->open(n + 2)) { tell(n ? "It is locked. Its key must be somewhere down here." : "It is locked. An old key would fit."); return; }
            carry(), swung[n] = 0.001f, bar(), at = NOTHING;
            if (!creak.samples.empty()) gateVoice.gain(0.9f), gateVoice.play(creak);
            if (story->roused() && bones && !guard.dead()) {
                if (std::hypot(guard.at.x - look.eye.x, guard.at.z - look.eye.z) > 900) guard.put(V3{-350, 0, -18} * K, 8);      // (round the corner, out of sight)
                guard.rouse();
            }
            tell(n ? "The key turns. Behind the gate there is a trapdoor." : bones && !guard.dead() ? "The old key turns, and stays in the lock. Something in there has heard it." : "The old key turns, and stays in the lock.");
        } else if (at == STONE_PLATE) {
            words(showHelp = false);
            if (!story->press()) return;
            rolls = true, at = NOTHING, show(gpu, PLATE);
            if (!drama.samples.empty()) dramaVoice.gain(0.7f), dramaVoice.play(drama);
            ballVoice.gain(0.2f), ballVoice.play(rumble);
            tell("The stone gives way. At the end of the corridor something starts to roll...");
        } else if (at == TRAPDOOR) {
            words(showHelp = false);
            if (has(PASSAGE)) begin(STEPS_IN), play(gateVoice, rumble, 0.35f);
            else tell("It leads further down, but the way there needs TRAP.KFG, which isn't here.");
        } else if (at == HATCH) {
            words(showHelp = false);
            if (has(CATACOMBS)) begin(LEAPS);
            else tell("The way to the catacombs needs CAT2.KFG, which isn't here.");
        } else if (at == TOMB_DOOR) {
            words(showHelp = false);
            const bool was = story && story->sealed();
            if (!has(TOMB)) { tell("What is behind that door needs TOMB.KFG, which isn't here."); return; }
            if (story && story->scripted() && !story->fits()) { tell("It is locked. In the middle of the rosette there is a round hollow, as for a ring."), noted = 6; return; }
            if (was && story->scripted()) carry(), news = "The farmer's ring fits the rosette. The door opens.";
            begin(GOES_IN), play(gateVoice, creak, 0.9f);
        } else if (at == KNIGHT) {
            const bool had = story->has(Story::PAGE);
            words(showHelp = false), story->begin(Story::CRYPT), greet = 1;
            if (!story->talking()) tell(knightWoken ? "He has said what he had to say." : "He looks at you, and says nothing."); else knightWoken = true;
            gave = !had && story->has(Story::PAGE);
        } else if (at == CHEN_LAI) {
            words(showHelp = false), story->begin(GATES_IS), greet = 1, due = 0;
            if (!story->talking()) tell("He looks at you, and says nothing.");
        } else if (at == KNIGHTS_RUBY) {
            words(showHelp = false);
            if (knight.dead() || !story->touch()) tell("The ruby sits fast. The hollow beside it is empty: there one like it is missing."), noted = 6;
        }
        else if (byBody) {
            const std::vector<int> all = story->search(dragon ? Story::CRYPT : HIS_FARM);
            std::string s;
            auto n_ = [&](int n) { return n == Story::PAGE ? std::string("a page of the Spell Book") : story->name(n); };
            for (size_t i = 0; i < all.size(); i++) s += (i ? i + 1 < all.size() ? ", " : " and " : "") + (all[i] == Arms::KNIFE_IS ? std::string("his knife") : n_(all[i]));
            life.bare = true, carry(), words(showHelp = false), tell(s.empty() ? "He has nothing more." : "You find " + s + "."), noted = 6;
        } else if (before) {
            const int n = before->number;
            const bool blade = story->arms(n);
            if (blade || n == SHIELD || n == ARMOUR) story->put(n); else story->take(n);
            carry(), lay(gpu), words(showHelp = false);
            tell(std::string("You take the ") + before->name + (blade ? ". A click, or Ctrl: strike" : story->wears(n) ? n == SHIELD ? ", and put it on your arm. Blows will hurt less." : ", and put it on. Blows will hurt less." : ".")), before = nullptr;
        }
        else if (story && story->has(WHISTLE) && (facing || story->held() == WHISTLE)) blow();
        else { if (click) strike(); return; }
        due = 0;
    };
    std::unique_ptr<SDL_Gamepad, void (*)(SDL_Gamepad*)> pad(nullptr, SDL_CloseGamepad);
    SDL_FingerID walking = 0, looking = 0;
    Uint64 tapped = 0;
    float strayed = 0;
    bool pulled = false;                     // the pad's trigger
    float walkX = 0, walkY = 0, pushX = 0, pushY = 0;
    Uint64 last = SDL_GetTicksNS();

    bool wakes = false;                      // one comes to
    int next = -1;
    for (bool going = true; going;) {
        float turnX = 0, turnY = 0;
        for (SDL_Event e; SDL_PollEvent(&e);) {
            switch (e.type) {
            case SDL_EVENT_QUIT: going = false; break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (e.button.which == SDL_TOUCH_MOUSEID) break;
                if (caught && e.button.button == SDL_BUTTON_RIGHT) change();
                else if (caught) speakTo(true);
                else caught = SDL_SetWindowRelativeMouseMode(window.get(), true);
                break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                if (caught) SDL_SetWindowRelativeMouseMode(window.get(), false), caught = false;
                break;
            case SDL_EVENT_MOUSE_MOTION:
                if (caught && e.motion.which != SDL_TOUCH_MOUSEID) turnX += e.motion.xrel * 0.0024f, turnY -= e.motion.yrel * 0.0024f;
                break;
            case SDL_EVENT_MOUSE_WHEEL: tall = std::clamp(tall * (1 - e.wheel.y * 0.08f), 0.15f, 0.75f); break;
            case SDL_EVENT_FINGER_DOWN:
                if (e.tfinger.x < 0.5f && !walking) walking = e.tfinger.fingerID, walkX = e.tfinger.x, walkY = e.tfinger.y;
                else if (!looking) looking = e.tfinger.fingerID, tapped = SDL_GetTicks(), strayed = 0;
                break;
            case SDL_EVENT_FINGER_MOTION:
                if (e.tfinger.fingerID == walking) pushX = std::clamp((e.tfinger.x - walkX) * 9, -1.f, 1.f), pushY = std::clamp((walkY - e.tfinger.y) * 6, -1.f, 1.f);
                else if (e.tfinger.fingerID == looking) turnX += e.tfinger.dx * 3.2f, turnY -= e.tfinger.dy * 2, strayed += std::fabs(e.tfinger.dx) + std::fabs(e.tfinger.dy);
                break;
            case SDL_EVENT_FINGER_UP:
            case SDL_EVENT_FINGER_CANCELED:
                if (e.tfinger.fingerID == walking) walking = 0, pushX = pushY = 0;
                if (e.tfinger.fingerID == looking) {
                    looking = 0;
                    if (e.type == SDL_EVENT_FINGER_UP && SDL_GetTicks() - tapped < 300 && strayed < 0.02f) { if (story && story->held() && e.tfinger.x > 0.86f && e.tfinger.y > 0.7f) change(); else speakTo(true); }
                }
                break;
            case SDL_EVENT_GAMEPAD_ADDED: if (!pad) pad.reset(SDL_OpenGamepad(e.gdevice.which)); break;
            case SDL_EVENT_GAMEPAD_REMOVED: if (pad && SDL_GetGamepadID(pad.get()) == e.gdevice.which) pad.reset(); break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN: if (e.gbutton.button == SDL_GAMEPAD_BUTTON_WEST) speakTo(); else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_NORTH) change(); else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) otherWeapon(); break;
            case SDL_EVENT_GAMEPAD_AXIS_MOTION:
                if (e.gaxis.axis != SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) break;
                if (e.gaxis.value > 16000 && !pulled) pulled = true, strike();
                else if (e.gaxis.value < 8000) pulled = false;
                break;
            case SDL_EVENT_KEY_DOWN:
                if (e.key.repeat) break;
                switch (e.key.key) {
                case SDLK_ESCAPE:
                    if (caught) SDL_SetWindowRelativeMouseMode(window.get(), false), caught = false;
                    else going = false;
                    break;
                case SDLK_1:
                case SDLK_2:
                case SDLK_3:
                case SDLK_4:
                case SDLK_5:
                case SDLK_6:
                case SDLK_7:
                case SDLK_8:
                case SDLK_9:
                case SDLK_0:
                case SDLK_T: case SDLK_C: case SDLK_G:
                    if (const int to = e.key.key == SDLK_T ? TOMB : e.key.key == SDLK_C ? CIRCLE : e.key.key == SDLK_G ? GATES_ : e.key.key == SDLK_0 ? PASSAGE : int(e.key.key - SDLK_1); to != which && has(to)) next = to, going = false;
                    else if (to != which) tell(std::string("The way to ") + PLACES[to].title + " needs " + PLACES[to].file + ".KFG, which isn't here.");
                    break;
                case SDLK_E:
                case SDLK_RETURN:
                case SDLK_SPACE: speakTo(); break;
                case SDLK_Q: change(); break;
                case SDLK_R: otherWeapon(); break;
                case SDLK_LCTRL:
                case SDLK_RCTRL: strike(); break;
                case SDLK_N:
                    if (look.seconds - asked < 5) anew = true, going = false;
                    else asked = look.seconds, words(showHelp = false), tell("N again: begin anew, as if nothing had happened."), noted = 5;
                    break;
                case SDLK_L: wantLight = !wantLight; break;
                case SDLK_F: wantFire = !wantFire; break;
                case SDLK_X: wantShadows = !wantShadows; break;
                case SDLK_H: words(showHelp = !showHelp), shown = -1e9; break;
                case SDLK_F11: SDL_SetWindowFullscreen(window.get(), full = !full); break;
                default: break;
                }
                break;
            default: break;
            }
        }
        const Uint64 now = SDL_GetTicksNS();
        const double passed = double(now - last) / 1e9;
        const float dt = std::min(0.05f, float(passed));
        last = now;
        look.seconds += double(dt);
        if (showHelp && ((shown += double(dt)) > 14 || (noted > 0 && shown > 0))) words(showHelp = false);   // (not if H called it up)

        int count = 0;
        const bool* key = SDL_GetKeyboardState(&count);
        auto down = [&](SDL_Scancode k) { return int(k) < count && key[k]; };
        auto stick = [&](SDL_GamepadAxis a) {
            float v = pad ? float(SDL_GetGamepadAxis(pad.get(), a)) / 32767 : 0;
            return std::fabs(v) < 0.18f ? 0.f : (v - std::copysign(0.18f, v)) / 0.82f;
        };
        const bool hold = !trip && beaten < 0 && (down(SDL_SCANCODE_TAB) || (pad && SDL_GetGamepadButton(pad.get(), SDL_GAMEPAD_BUTTON_SOUTH)));
        turnX += stick(SDL_GAMEPAD_AXIS_RIGHTX) * dt * 2.6f, turnY -= stick(SDL_GAMEPAD_AXIS_RIGHTY) * dt * 1.8f;

        if (hold && !comparing) {   // to the nearest of the game's views, and its picture over it
            float best = 1e9f;
            for (size_t i = 0; i < shots.size(); i++) {
                if (shots[i].aside) continue;
                const Camera& c = shots[i].camera;
                const float d = length(c.eye - look.eye) + 150 * std::fabs(turnTo(look.yaw, c.yaw()));
                if (d < best) best = d, nearest = int(i);
            }
            gpu.original(views->picture(size_t(nearest)));
            from = look, comparing = true, glide = 0;
        }
        if (comparing) {
            glide = hold ? std::min(1.f, glide + dt * 2.2f) : glide - dt * 3;
            if (glide <= 0) {
                comparing = false, look.compare = 0;
                look.eye = from.eye, look.yaw = from.yaw, look.pitch = from.pitch, look.tall = from.tall;
            } else {
                const Camera& c = shots[size_t(nearest)].camera;
                const float k = std::min(1.f, glide * 1.6f), s = k * k * (3 - 2 * k);
                look.eye = mix(from.eye, c.eye, s), look.yaw = from.yaw + turnTo(from.yaw, c.yaw()) * s;
                look.pitch = from.pitch * (1 - s), look.tall = from.tall + (100 / c.lens.fy - from.tall) * s;
                look.compare = std::clamp((glide - 0.65f) / 0.3f, 0.f, 1.f);
            }
            speedX = speedZ = 0;
        } else if (trip) {
            goOn(dt), speedX = speedZ = 0, look.tall += (0.52f - look.tall) * (1 - std::exp(-dt * 6));
            if (!trip && through < 0) rise = climb(look.eye), look.eye.y = rise, look.dark = 0, keepOut(room, look.eye), due = 0;
        } else if (beaten >= 0) {               // one falls, and comes to where one came in
            beaten += dt, speedX = speedZ = 0;
            look.eye.y = climb(look.eye) - 78 * std::min(1.f, beaten * beaten / 0.7f), look.dark = std::clamp((beaten - 0.6f) / 1.1f, 0.f, 1.f), look.pitch += (0.5f - look.pitch) * (1 - std::exp(-dt * 2));
            if (beaten > 2.4f) {
                beaten = -1, story->again(foe), life.calm(), life.duel = {}, hurt = 0, due = 0;
                if (dragon) knight.calm(), knight.at = knightsRound()[2], fires.clear();
                stand({room.start.x, room.start.z, room.startYaw, 0}), rise = look.eye.y, look.dark = 1, wakes = true;
                if (below) guard = Guard(hisRound(rolled < LAST), 6);
                tell(foe == Story::CRYPT ? "You come to by the door. The Dragon Knight is whole again, and goes his round." : foe == HIS_FARM ? "You come to at the gate. The farmer has gone back to his work." : "You come to where you came in. The skeleton is whole again, too."), noted = 7;
            }
        } else {
            if (wakes) { look.dark -= dt * 0.9f; if (look.dark <= 0) look.dark = 0, wakes = false; }
            look.yaw = std::remainder(look.yaw + turnX * look.tall / 0.52f, 2 * PI);
            look.pitch = std::clamp(look.pitch + turnY * look.tall / 0.52f, -1.35f, 1.35f);
            float side = float(down(SDL_SCANCODE_D) || down(SDL_SCANCODE_RIGHT)) - float(down(SDL_SCANCODE_A) || down(SDL_SCANCODE_LEFT));
            float on = float(down(SDL_SCANCODE_W) || down(SDL_SCANCODE_UP)) - float(down(SDL_SCANCODE_S) || down(SDL_SCANCODE_DOWN));
            side += pushX + stick(SDL_GAMEPAD_AXIS_LEFTX), on += pushY - stick(SDL_GAMEPAD_AXIS_LEFTY);
            const float much = std::sqrt(side * side + on * on);
            if (much > 1) side /= much, on /= much;
            const float fast = down(SDL_SCANCODE_LSHIFT) || down(SDL_SCANCODE_RSHIFT) || (pad && SDL_GetGamepadButton(pad.get(), SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) ? 4.3f * room.eye : 2.7f * room.eye;
            const float c = std::cos(look.yaw), s = std::sin(look.yaw), ease = 1 - std::exp(-dt * 9);
            speedX += ((side * c + on * s) * fast - speedX) * ease, speedZ += ((on * c - side * s) * fast - speedZ) * ease;
            V3 p = look.eye;
            const V3 was = p;
            if (herds) if (const float v = std::hypot(speedX, speedZ); v > 1) { const float k = herd.lets(p, {speedX / v, 0, speedZ / v}); speedX *= k, speedZ *= k; }
            p.x += speedX * dt, p.z += speedZ * dt;
            keepOut(room, p);
            if (herds) herd.keepOff(p, room.eye * 0.15f), keepOut(room, p);
            const float low = rise;
            rise += (climb(p) - rise) * (1 - std::exp(-dt * 14));
            const float gone = std::sqrt((p.x - was.x) * (p.x - was.x) + (p.z - was.z) * (p.z - was.z));
            step += gone;
            p.y = std::sin(step * 7.5f / room.eye) * 0.013f * room.eye * std::min(1.f, gone / std::max(dt, 1e-4f) / (1.2f * room.eye));
            p.y = rise + was.y - low + (p.y - was.y + low) * ease;
            look.eye = p;
            for (const Door& d : room.doors)
                if (p.x > d.x0 && p.x < d.x1 && p.z > d.z0 && p.z < d.z1 && speedX * d.way.x + speedZ * d.way.z > 0.5f * room.eye) {
                    const int to = int(std::find_if(PLACES, PLACES + MANY, [&](const Place& q) { return std::string(q.name) == d.to; }) - PLACES);
                    if (d.shut) { tell(d.shut); continue; }
                    if (std::string(d.to) == "cabin" && locked()) { tell(story->has(BOWL) ? "The cabin is locked. The farmer is waiting for his bowl." : "The cabin is locked. The farmer has the key, and wants a bowl."); continue; }
                    if (!has(to)) { tell(std::string("The way to ") + PLACES[to].title + " needs " + PLACES[to].file + ".KFG, which isn't here."); continue; }
                    next = to, going = false;
                    if (d.x < 1e8f) arrive = {{d.x, d.z, d.yaw, 0}};
                    else arrive = {{p.x, d.z < 1e8f ? d.z : p.z, look.yaw * 180 / PI, look.pitch * 180 / PI}};
                }
            // While he talks one looks at him more closely, as the game does; from further away, that a face looks as it should.
            look.tall += ((story && story->talking() && talker ? closer(life.at, look.eye, tall) : story && story->talking() && lordly ? closer(stroll.at, look.eye, tall, Stroll::BIG) : tall) - look.tall) * (story && (life.talks || stroll.talks) ? 1 - std::exp(-dt * 3) : ease);
        }
        look.fresh += ((wantLight ? 1.f : 0.f) - look.fresh) * (1 - std::exp(-dt * 5));
        if (!wantLight && look.fresh < 0.004f) look.fresh = 0;
        look.fire += ((wantFire ? 1.f : 0.f) - look.fire) * (1 - std::exp(-dt * 3));
        look.shadows += ((wantShadows ? 1.f : 0.f) - look.shadows) * (1 - std::exp(-dt * 5));
        if (!wantShadows && look.shadows < 0.004f) look.shadows = 0;
        if (below) {
            const V3 you = look.eye;
            // (whether a wall or a closed gate is between two places)
            auto open = [&](V3 a, V3 b) {
                for (int i = 1; i < 24; i++) {
                    const V3 p = mix(a, b, float(i) / 24);
                    for (size_t n = 0; n < fixed + 2; n++) { const Block& q = room.blocks[n]; if (q.r > 0 ? std::hypot(p.x - q.x0, p.z - q.z0) < q.r : p.x > q.x0 && p.x < q.x1 && p.z > q.z0 && p.z < q.z1) return false; }
                }
                return true;
            };
            if (lid > 0 && !trip && std::hypot(TRAP_X * K - you.x, TRAP_Z * K - you.z) > 80) lid = std::max(0.f, lid - dt * 1.1f), show(gpu, LID);
            for (int n = 0; n < 2; n++) if (swung[n] > 0 && swung[n] < 1) swung[n] = std::min(1.f, swung[n] + dt / 1.7f), show(gpu, n + 1);
            if (rolls) {
                speed = std::min(speed + 210 * dt, 470.f), rolled = std::min(LAST, rolled + speed * dt);
                const float x = BALL * K - rolled, off = std::hypot(x - you.x, BALL_Z * K - you.z);
                ballVoice.gain(std::clamp(1.15f - off / 2600, 0.12f, 1.f));
                shake = std::clamp(1.2f - off / 900, 0.f, 1.f) * std::min(1.f, speed / 300);
                if (bones && !guard.dead() && x - guard.at.x < BIG * K + 26 && x - guard.at.x > -BIG * K && std::fabs(guard.at.z - BALL_Z * K) < BIG * K + 20)
                    guard.burst({-speed * 0.9f, 60, 0}), tell("The ball runs the skeleton down.");
                if (rolled >= LAST) {
                    rolls = false, shake = 1.6f, ballVoice.gain(std::clamp(1.2f - off / 2600, 0.3f, 1.f)), ballVoice.play(crash);
                    show(gpu, SHARDS), tell(std::string("The ball breaks to pieces at the corridor's end.") + (story->lies(Story::KEY) ? " Something fell out of it." : "")), noted = 7;
                    if (!guard.dead()) guard.keep(hisRound(false));
                }
                show(gpu, STONE_BALL);
            } else shake *= std::exp(-dt * 3.5f);
            if (guard.dead() && scripted && story->guarded()) story->broken(), due = 0;
            bar();
            if (!comparing && !trip) keepOut(room, look.eye);
            auto sees = [&](float x, float z, float far) { const float dx = x * K - you.x, dz = z * K - you.z; return !comparing && std::hypot(dx, dz) < far && std::fabs(turnTo(look.yaw, std::atan2(dx, dz))) < 0.7f; };
            at = !scripted ? sees(TRAP_X, TRAP_Z, 220) && swung[1] > 0.9f ? TRAPDOOR : NOTHING : swung[0] <= 0 && sees(-696, GATE, 230) ? OLD_GATE : swung[1] <= 0 && sees(594, GATE2, 230) ? CELL_GATE : !story->sprung() && sees(PRESSED, SOUTH, 230) ? STONE_PLATE : sees(TRAP_X, TRAP_Z, 220) ? TRAPDOOR : NOTHING;
            if (bones) {
                const float far = std::hypot(guard.at.x - you.x, guard.at.z - you.z);
                guard.step(dt, you, !comparing && open(guard.at, you), [&](V3& p) { for (int k = 0; k < 2; k++) { room.blocks[fixed + 2] = NOWHERE, keepOut(room, p); } });
                if (rattles) rattles->step(passed, guard.dead() ? 0 : guard.duel.hurt() ? HURTS : guard.duel.strikes() ? STRIKES + guard.duel.blows() % 3 : guard.walks() ? WALKS : guard.snarls() && far < 700 ? ROARS : 0, std::clamp(1.1f - far / 1500, 0.f, 1.f), guard.walks() ? 0.f : 3.f, guard.walks() ? 26 : 40);
                bar();
                if (!comparing && !trip) keepOut(room, look.eye);
                if (guardFight && !guard.dead()) suffers(guard.duel, guard.at, guard.yaw, Story::DEEP);
                gpu.stand(guard.now(*bones, floor, dt), guard.at);
            }
        }
        if (farmer) {
            const V3 to{life.at.x - look.eye.x, life.at.y + HIS_MIDDLE - look.eye.y, life.at.z - look.eye.z};
            const float far = std::sqrt(to.x * to.x + to.z * to.z), aside = turnTo(look.yaw, std::atan2(to.x, to.z));
            if (talker) {
                near = !comparing && !life.fights() && !life.dead() && beaten < 0 && far < 330 && std::fabs(aside) < 0.6f;
                const V3 body = life.at - V3{std::sin(life.yaw), 0, std::cos(life.yaw)} * 75;
                byBody = life.dead() && !comparing && std::hypot(body.x - look.eye.x, body.z - look.eye.z) < 285 && !story->carried(HIS_FARM).empty();
                if (story->talking()) {
                    if (far > 700) story->stop();
                    const int n = speak(*story, life, passed, std::clamp(1.25f - far / 700, 0.15f, 1.f));
                    if (n != face) gpu.mouth(mouth, face = n);
                    if (greet > 0 && !comparing) {
                        greet -= 2.5f * (std::fabs(turnX) + std::fabs(turnY));
                        const float k = 1 - std::exp(-dt * 9);
                        look.yaw += aside * k, look.pitch += (std::atan2(to.y, far) - look.pitch) * k;
                    }
                }
                life.talks = story->talking();
                if (!life.talks) {
                    life.loud = 0, life.jaw *= std::exp(-dt * 20), life.brow *= std::exp(-dt * 5);
                    if (face) gpu.mouth(mouth, face = 0);
                }
                if (opens && !life.talks) opens = false, tell("He takes the bowl and unlocks the cabin for you.");
                if (given && !life.talks) given = false, tell("He gives you a ring and a whistle. Q: take one in your hand"), noted = 7;
            }
            life.step(dt, look.eye, [&](V3& p) { const Block own = room.blocks[others]; room.blocks[others] = NOWHERE, keepOut(room, p), keepOut(room, p), room.blocks[others] = own; });
            room.blocks[others] = life.dead() ? NOWHERE : Block{life.at.x, life.at.z, 0, 0, 62};
            if (hisFight && life.fights()) suffers(life.duel, life.at, life.yaw, HIS_FARM);
            if (grunts) grunts->step(passed, life.dead() || !life.fights() ? 0 : life.duel.hurt() ? HURTS : life.duel.strikes() ? STRIKES + life.duel.blows() % 3 : 0, std::clamp(1.1f - far / 1500, 0.f, 1.f), 3);
            if (life.fights() && !comparing) keepOut(room, look.eye);
            const auto points = life.now(*farmer, room.ground);
            gpu.stand(points, life.at);
        }
        if (lai) {
            const V3 to{stroll.at.x - look.eye.x, stroll.at.y + HIS_MIDDLE * Stroll::BIG - look.eye.y, stroll.at.z - look.eye.z};
            const float far = std::hypot(to.x, to.z), aside = turnTo(look.yaw, std::atan2(to.x, to.z));
            if (lordly) {
                if (story->talking()) {
                    if (far > 450) story->stop();
                    const int n = speak(*story, stroll, passed, std::clamp(1.25f - far / 450, 0.15f, 1.f));
                    if (n != face) gpu.mouth(mouth, face = n);
                    if (greet > 0 && !comparing) {
                        greet -= 2.5f * (std::fabs(turnX) + std::fabs(turnY));
                        const float k = 1 - std::exp(-dt * 9);
                        look.yaw += aside * k, look.pitch += (std::atan2(to.y, far) - look.pitch) * k;
                    }
                }
                stroll.talks = story->talking();
                if (!stroll.talks) {
                    stroll.loud = 0, stroll.jaw *= std::exp(-dt * 20), stroll.brow *= std::exp(-dt * 5);
                    if (face) gpu.mouth(mouth, face = 0);
                }
                at = !comparing && !stroll.talks && !stroll.startled() && beaten < 0 && far < 225 && std::fabs(aside) < 0.6f ? CHEN_LAI : NOTHING;
            }
            stroll.step(dt, look.eye, [&](V3& p) { room.blocks.resize(others), keepOut(room, p), keepOut(room, p); });
            hisBulk();
            if (!comparing) keepOut(room, look.eye);
            if (steps) steps->step(passed * 0.64, stroll.walks() > 0.5f ? WALKS : 0, std::clamp(1.0f - far / 1100, 0.f, 1.f), 0, 20);     // (20 pictures, 16 a second)
            gpu.stand(stroll.now(*lai, room.ground), stroll.at);
        }
        if (dog) {
            const V3 to{watch.at.x - look.eye.x, 0, watch.at.z - look.eye.z};
            const float far = length(to);
            facing = guards() && !watch.leaves() && !comparing && far < 380 && std::fabs(turnTo(look.yaw, std::atan2(to.x, to.z))) < 0.6f;
            if (growls) growls->step(passed, watch.anger() > 0.4f ? SNARLS : watch.walks() ? WALKS : 0, std::clamp(1.1f - far / 900, 0.f, 1.f), watch.anger() > 0.4f ? 2.4f : 0.f), watch.growl = watch.anger() > 0.4f ? growls->loud() : 0;
            watch.step(dt, look.eye), block();
            if (!comparing) keepOut(room, look.eye);     // (he may turn towards one)
            if (byStones && watch.there()) gpu.stand({}, {});      // out of sight, for good
            else gpu.stand(watch.now(*dog, room.ground), watch.at);
        }
        if (herds) {
            const V3 head = herd.head();
            auto sees = [&](V3 at, float far, float wide) { const float x = at.x - look.eye.x, z = at.z - look.eye.z; return !comparing && std::hypot(x, z) < far && std::fabs(turnTo(look.yaw, std::atan2(x, z))) < wide; };
            byCow = leads && which == ROAD && story->cow() == 0 && (sees(head, 300, 0.7f) || sees(herd.at, 260, 0.7f));
            byTree = leads && which == PASTURE && story->cow() == 2 && story->has(ROPE) && sees(TREE, 330, 0.8f) && std::hypot(head.x - TREE.x, head.z - TREE.z) < 330;
            herd.step(dt, look.eye, look.yaw, roomFor);
            if (!comparing) herd.keepOff(look.eye, room.eye * 0.15f), keepOut(room, look.eye);
            const V3 to{herd.at.x - look.eye.x, 0, herd.at.z - look.eye.z};
            cowVoice.gain(std::clamp(1.05f - length(to) / 2600, 0.f, 1.f) * 0.8f);
            if ((quiet -= passed) < 0 && !(story && story->talking())) low();
            gpu.stand(herd.now(*cow, room.ground, hand()), herd.at, herd.yaw, Gpu::COW);
        }
        if (dragon) {
            const bool talks = story && story->talking();
            if (talks) story->step(passed, 1), knight.speaks = story->loud(); else knight.speaks = -1;
            auto stops = [&](V3 p) {             // (the coffin, the chariot and all else there is higher than one's eyes)
                for (size_t n = 0; n < others; n++) { const Block& q = room.blocks[n]; if (q.r > 0 ? std::hypot(p.x - q.x0, p.z - q.z0) < q.r : p.x > q.x0 && p.x < q.x1 && p.z > q.z0 && p.z < q.z1) return true; }
                return p.y < CRYPT_FLOOR;
            };
            const bool lively = beaten < 0 && !comparing && !trip;
            bool clear = lively;
            for (int i = 1; i < 40 && clear; i++) clear = !stops(mix(knight.at, look.eye, float(i) / 40) + V3{0, 50, 0});
            if (!comparing) knight.step(dt, look.eye, talks, [&](V3& p) { room.blocks.resize(others), keepOut(room, p), keepOut(room, p); }, clear);
            bulk();
            if (lively) keepOut(room, look.eye);
            if (knightFight) {
                if (beaten >= 0 && knight.fights()) knight.calm();
                if (lively) knight.launch(fires, look.eye, {speedX, 0, speedZ}, CRYPT_FLOOR);
                if (!comparing) fires.step(dt, look.eye, stops, [&](int blow) { if (lively && beaten < 0 && burnt != blow) burnt = blow, wound(Story::CRYPT, true); });
                if (knight.lands() && lively && std::hypot(knight.at.x - look.eye.x, knight.at.z - look.eye.z) < Watcher::REACH && std::fabs(turnTo(knight.yaw, std::atan2(look.eye.x - knight.at.x, look.eye.z - knight.at.z))) < 0.9f) wound(Story::CRYPT, true);
                std::vector<Gpu::Flare> flares;
                std::vector<Gpu::Glow> lights;
                knight.show(flares, lights, CRYPT_FLOOR, look.eye), fires.show(flares, lights);
                gpu.fire(flares, lights);
            }
            const V3 head = knight.head(CRYPT_FLOOR);
            const float far = std::hypot(knight.at.x - look.eye.x, knight.at.z - look.eye.z), aside = turnTo(look.yaw, std::atan2(head.x - look.eye.x, head.z - look.eye.z));
            const float rx = vault::RUBY_X * vault::K - look.eye.x, rz = vault::RUBY_Z * vault::K - look.eye.z;
            const bool ruby = std::hypot(rx, rz) < 250 && std::fabs(turnTo(look.yaw, std::atan2(rx, rz))) < 0.5f, him = far < 330 && std::fabs(aside) < 0.6f && !knight.dead();
            byBody = false;
            if (answers && knight.dead() && !comparing && sinceFall > 1.3f && !story->carried(Story::CRYPT).empty())
                for (V3 q : knight.lies()) byBody = byBody || (std::hypot(q.x - look.eye.x, q.z - look.eye.z) < 250 && std::fabs(turnTo(look.yaw, std::atan2(q.x - look.eye.x, q.z - look.eye.z))) < 0.7f);
            at = !answers || knight.fights() || talks || comparing ? NOTHING : ruby && !(him && std::fabs(aside) < std::fabs(turnTo(look.yaw, std::atan2(rx, rz)))) ? KNIGHTS_RUBY : him ? KNIGHT : NOTHING;
            if (talks && greet > 0 && !comparing) {
                greet -= 2.5f * (std::fabs(turnX) + std::fabs(turnY));
                const float k = 1 - std::exp(-dt * 5);
                look.yaw += aside * k, look.pitch += (std::atan2(head.y - look.eye.y, std::hypot(head.x - look.eye.x, head.z - look.eye.z)) - look.pitch) * k;
            }
            if (gave && !talks) gave = false, tell("He gives you a page of the Spell Book. Q: take it in your hand"), noted = 7, due = 0;
            static constexpr int ACTS[] = {0, STRIKES, STRIKES + 1, STRIKES + 2, HURTS, PARRIES};
            sinceFall = knight.dead() ? sinceFall + dt : 0;
            if (breath) breath->step(passed, talks ? 0 : knight.dead() ? sinceFall < 1.6f ? FALLS : 0 : knight.act() ? ACTS[knight.act()] : knight.roaring() ? ROARS : knight.walks() ? WALKS : 0, std::clamp(1.15f - far / 1800, 0.f, 1.f), 0, knight.act() == Watcher::THROWS ? 45 : knight.act() == Watcher::HURT ? 20 : knight.walks() && !knight.roaring() && !knight.act() ? 35 : 40);
            gpu.stand(knight.now(*dragon, CRYPT_FLOOR), knight.at);
        }
        if (which == PASSAGE) {
            auto sees = [&](float x, float z, float far) { const float dx = x * HALL_K - look.eye.x, dz = z * HALL_K - look.eye.z; return !comparing && std::hypot(dx, dz) < far && std::fabs(turnTo(look.yaw, std::atan2(dx, dz))) < 0.7f; };
            at = !comparing && std::hypot(look.eye.x - hall::MID * HALL_K, look.eye.z - hall::HATCH * HALL_K) < 90 ? HATCH : sees(106.7f, -204, 260) ? TOMB_DOOR : NOTHING;
        }
        if (story && arms) {
            const Arms::Which now_ = Arms::which(story->weapon());
            if (now_ != inHand && swing.away()) inHand = now_;
            swing.quick(inHand == Arms::HAMMER ? 0.74f : inHand == Arms::KNIFE ? 1.12f : 1);
            swing.show(inHand && now_ == inHand && !story->held() && !story->talking() && !comparing && !trip && beaten < 0);
            swing.step(dt);
            if (swing.lands() && beaten < 0) blow_();
            const float v = std::hypot(speedX, speedZ);
            if (comparing) gpu.stand({}, {}, 0, Gpu::HAND); else arm(gpu, step * 7.5f / room.eye / 2, std::min(1.f, v / (1.2f * room.eye)));
            const bool fight = fighting();
            if (fight || beaten >= 0) heals = 0;
            else if ((heals += double(dt)) > 9) heals -= 0.9, story->heal(1);       // (out of danger wounds close, slowly)
            const float his = foe ? story->life(foe) : 0;
            const bool both = foe && his > 0 && (foe == HIS_FARM ? life.fights() : foe == Story::CRYPT ? knight.fights() : guard.fights() || his < 1);
            const std::string lines = fight || beaten >= 0 || story->life() < 0.995f ? std::to_string(int(story->life() * 200)) + (both ? "/" + std::to_string(int(his * 200)) : "") : "";
            if (lines != shownLives) {
                shownLives = lines;
                SDL_Surface* s = lines.empty() ? nullptr : lives(story->life(), both ? foe == HIS_FARM ? "The farmer" : foe == Story::CRYPT ? "The knight" : "The skeleton" : "", his);
                gpu.bars(s), SDL_DestroySurface(s);
            }
            hurt = std::max(0.f, hurt - dt * 1.4f), look.hurt = hurt;
        }
        if (through >= 0) next = through, going = false;
        if (story) {
            before = nullptr;
            for (const Thing& t : room.things) {
                const float x = t.at.x - look.eye.x, z = t.at.z - look.eye.z;
                if ((below ? rolled >= LAST : story->can(HIS_FARM)) && story->lies(t.number) && !comparing && std::sqrt(x * x + z * z) < 3.1f * room.eye && std::fabs(turnTo(look.yaw, std::atan2(x, z))) < 0.6f) before = &t;
            }
            noted -= passed;
            say(trip ? "" : story->talking() ? story->words() : noted > 0 ? note : showHelp || beaten >= 0 ? "" : byBody ? "E: search him" : near ? story->has(BOWL) ? "E: give the farmer the bowl" : "E: talk to the farmer" : facing && byStones ? story->has(WHISTLE) ? "E: blow the whistle" : "The dog won't let you by. He would listen to a whistle." : facing ? story->has(BONE) ? "E: give the dog the bone" : "The dog won't let you through. He looks hungry."
                : byCow ? story->has(ROPE) ? "E: put the rope round the cow's neck" : "The farmer's cow. On a rope she would come along." : byTree ? "E: tie the cow to the tree" : at == OLD_GATE ? story->has(Story::OLD_KEY) ? "E: open the gate with the old key" : "The gate is locked. An old key would fit." : at == CELL_GATE ? story->has(Story::KEY) ? "E: open the gate with the key" : "This gate is locked too." : at == STONE_PLATE ? "E: push the stone plate" : at == TRAPDOOR ? "E: open the trapdoor, and jump down" : at == HATCH ? "E: jump up through the hatch" : at == TOMB_DOOR ? !story->sealed() ? "E: go into the tomb" : story->has(RING) ? "E: put the farmer's ring into the rosette" : "E: try the door" : at == CHEN_LAI ? "E: talk to Chen Lai" : at == KNIGHT ? "E: talk to the Dragon Knight" : at == KNIGHTS_RUBY ? "E: touch the ruby"
                : before ? std::string("E: take the ") + before->name : "", story->talking());
        }
        if ((due -= passed) < 0) remember();
        if (shake > 0.01f && !comparing) {        // the ground trembles
            Look now_ = look;
            const float t = float(look.seconds);
            now_.eye.y += shake * 1.6f * std::sin(t * 61), now_.pitch += shake * 0.006f * std::sin(t * 47 + 1), now_.yaw += shake * 0.004f * std::sin(t * 53);
            gpu.draw(now_);
        } else gpu.draw(look);
    }
    if (anew) { if (story) story->stop(), say("", false); return 0; }
    if (story) story->stop(), say("", false);
    if (story && which == PASTURE && next >= 0 && story->cow() == 2) story->fromPasture(), news = "The cow wasn't tied. She has gone back to the road.";
    remember();
    std::error_code ec;
    if (next >= 0 && (o.again || !fs::exists(o.kept(next), ec))) {
        SDL_Surface* s = write({std::string("One moment: ") + PLACES[next].title + (next == CATACOMBS || std::string(PLACES[next].name) == "stones" ? " are" : " is") + " being painted from your pictures. (Only this once.)"});
        gpu.text(s), SDL_DestroySurface(s);
        gpu.draw(look);
    }
    return next;
}

int run(int argc, char** argv) {
    std::vector<std::string> dirs;
    Options o;
    int which = 0;
    bool chosen = false, anew = false;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        const char* next = i + 1 < argc ? argv[i + 1] : "";
        if (a == "--shot") o.shot = next, i++;
        else if (a == "--place") {
            for (which = 0; which < MANY && std::string(next) != PLACES[which].name;) which++;
            if (which == MANY) throw std::runtime_error("--place: farm, tavern, cabin, kennel, pasture, road, stones, chamber, catacombs, passage, tomb, circle or gates");
            chosen = true, i++;
        } else if (a == "--size") std::sscanf(next, "%d,%d", &o.w, &o.h), i++;
        else if (a == "--at") {
            std::array<float, 4> p{};
            if (std::sscanf(next, "%f,%f,%f,%f", &p[0], &p[1], &p[2], &p[3]) >= 2) o.at.push_back(p);
            i++;
        }
        else if (a == "--time") o.when = std::atof(next), i++;
        else if (a == "--line") o.line = std::atoi(next), i++;
        else if (a == "--cow") o.cow = std::atoi(next), i++;
        else if (a == "--have") o.have = std::atoi(next), i++;
        else if (a == "--view") o.view = std::atoi(next), i++;
        else if (a == "--old") o.old = true;
        else if (a == "--flat") o.flat = true;
        else if (a == "--walk") o.walk = true;
        else if (a == "--again") o.again = true;
        else if (a == "--new") anew = true;
        else dirs.push_back(a);
    }
    if (o.w < 16 || o.h < 16 || o.w > 8192 || o.h > 8192) throw std::runtime_error("--size: 16 to 8192");
    if (!o.shot.empty()) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    if (!SDL_Init(o.walk ? 0 : o.shot.empty() ? SDL_INIT_VIDEO | SDL_INIT_GAMEPAD : SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());

    if (const char* p = SDL_GetBasePath()) o.keep = p;
    const bool test = !o.shot.empty() || o.walk || !o.at.empty() || o.have || o.cow >= 0 || o.line;
    Keeper keeper(test || o.keep.empty() ? "" : o.keep + "lore3d.save");
    Progress was;
    const Kept kept = anew ? Kept::NONE : keeper.load(was);
    const int begins = which;
    if (kept == Kept::WHOLE && !chosen)
        for (int n = 0; n < MANY; n++) if (was.place == PLACES[n].name) which = n;
    dl::Resources res;
    std::unique_ptr<SDL_Window, void (*)(SDL_Window*)> window(nullptr, SDL_DestroyWindow);
    std::unique_ptr<Gpu> gpu;   // (it goes before its window)
    if (!o.walk) {   // (a walk needs no graphics card, and none of the game's files)
        find(res, dirs);
        auto there = [&](int n) { return res.tryLoad(std::string(PLACES[n].file) + ".KFG").has_value(); };
        if (!chosen && !there(which)) which = begins;
        for (int n = 0; n < MANY && !chosen && !there(which); n++) which = n;
        if (!there(which))
            throw std::runtime_error("The game's files weren't found. Put this beside the game's DRAGON1 and DRAGON2, or start it with their folder:\n\n    lore3d FOLDER");
        if (o.shot.empty()) {
            window.reset(SDL_CreateWindow("Dragon Lore in 3D", o.w, o.h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY));
            if (!window) throw std::runtime_error(SDL_GetError());
        }
    }
    if (window && !SDL_InitSubSystem(SDL_INIT_AUDIO)) std::fprintf(stderr, "No sound: %s\n", SDL_GetError());
    std::unique_ptr<Story> story(o.walk ? nullptr : new Story(res));
    if (story && o.have > 0) { if (story->arms(o.have)) story->put(o.have); else story->take(o.have); }
    if (story && o.cow >= 0) story->setCow(o.cow);
    std::unique_ptr<Cow> cow;     // (she comes along)
    std::string news;
    auto fresh = [&] {            // as if nothing had happened
        if (!keeper.aside(".before")) keeper.off(), news = "What you had done can't be put aside, so from here on nothing is saved.";
        else news = "You begin anew.";
        anew = false;
    };
    if (anew) fresh();
    else if (kept == Kept::DAMAGED) {
        if (!keeper.aside(".damaged")) keeper.off();
        news = "What was saved can't be read. You begin anew; the file is now lore3d.save.damaged.";
    } else if (kept == Kept::WHOLE) {
        if (!was.story.empty() && !story->restore(was.story)) keeper.off(), news = "What was saved belongs to other files of the game. It is left as it is, and nothing is saved now.";
        else {
            if (was.place == PLACES[which].name) o.at = {{was.x, was.z, was.yaw, was.pitch}}, o.cowAt = {was.cowX, was.cowZ, was.cowYaw};
            if (which != PASTURE) story->fromPasture();
            news = "You go on where you were.";
        }
    }
    Jump jump = WALKED;
    while (which >= 0) {
        std::vector<std::array<float, 4>> arrive;
        which = visit(which, o, arrive, res, story.get(), window, gpu, cow, news, keeper, anew, jump), o.at = arrive, o.cowAt = {};
        if (anew) {
            fresh(), story = std::make_unique<Story>(res);
            for (int n = 0; n < MANY && !res.tryLoad(std::string(PLACES[which].file) + ".KFG"); n++) which = n;
        }
    }
    gpu.reset();
    return which == -2 ? 1 : 0;
}
}  // namespace

int main(int argc, char** argv) {
    int result = 1;
    try {
        result = run(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        bool test = false;
        for (int i = 1; i < argc; i++) test = test || !std::strncmp(argv[i], "--", 2);
        if (!test) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Dragon Lore in 3D", e.what(), nullptr);
    }
    SDL_Quit();
    return result;
}
