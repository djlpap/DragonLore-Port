// Dragon Lore in 3D, a trial: the tavern, to walk about in.
//
//   tavern3d [FOLDER]            the folder with DRAGON1 and DRAGON2 (or OBRG.KFG); without it: beside the
//                                program, the current folder, those above them, and (Windows) the CD drives
// For tests:
//   --shot FILE.bmp [--size W,H] [--at X,Z,YAW,PITCH] [--old] [--flat] [--time S] [--view N]   one picture, no window
//                                (--view -1: all of the game's views, FILE1.bmp and so on)
//   --walk                       walks to and fro by itself through the room, and says whether it got stuck
#include "gpu.h"
#include "views.h"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {
constexpr float PI = 3.14159265f, BODY = 15;   // how much room one takes, each way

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

int run(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string shot;
    Look look;
    int w = 1280, h = 720, view = 0;
    float at[4] = {0, 60, 180, -4};
    bool old = false, walk = false;
    double when = 3;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        const char* next = i + 1 < argc ? argv[i + 1] : "";
        if (a == "--shot") shot = next, i++;
        else if (a == "--size") std::sscanf(next, "%d,%d", &w, &h), i++;
        else if (a == "--at") std::sscanf(next, "%f,%f,%f,%f", &at[0], &at[1], &at[2], &at[3]), i++;
        else if (a == "--time") when = std::atof(next), i++;
        else if (a == "--view") view = std::atoi(next), i++;
        else if (a == "--old") old = true;
        else if (a == "--flat") look.shadows = 0;
        else if (a == "--walk") walk = true;
        else dirs.push_back(a);
    }
    if (w < 16 || h < 16 || w > 8192 || h > 8192) throw std::runtime_error("--size: 16 to 8192");
    if (!shot.empty()) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    if (!SDL_Init(walk ? 0 : shot.empty() ? SDL_INIT_VIDEO | SDL_INIT_GAMEPAD : SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());

    Room room = tavern();
    look.eye = {at[0], 0, at[1]}, look.yaw = at[2] * PI / 180, look.pitch = at[3] * PI / 180;

    if (walk) {   // no graphics card, no game's files
        int stuck = 0;
        V3 p = look.eye;
        const V3 to[] = {{0, 0, 440}, {0, 0, -300}, {-60, 0, -200}, {-180, 0, 20}, {0, 0, 60}, {60, 0, -340}, {-60, 0, -340}, {0, 0, 440}};
        for (V3 t : to) {
            float moved = 1e9f;
            for (int i = 0; i < 2000 && length(t - p) > 4 && moved > 0.02f; i++) {
                const V3 was = p;
                p = p + unit(t - p) * 2.5f;
                keepOut(room, p);
                moved = length(p - was);
            }
            const bool ok = length(t - p) <= 4;
            std::printf("to %.0f,%.0f: %s at %.0f,%.0f\n", double(t.x), double(t.z), ok ? "there" : "stopped", double(p.x), double(p.z));
            stuck += !ok;
        }
        return stuck ? 1 : 0;
    }

    dl::Resources res;
    find(res, dirs);
    if (!res.tryLoad("OBRG.KFG"))
        throw std::runtime_error("The game's files weren't found. Put this beside the game's DRAGON1 and DRAGON2, or start it with their folder:\n\n    tavern3d FOLDER");
    int large = 0;
    const std::vector<Shot> shots = views(res, "OBRG", large);

    constexpr int SIZE = 6144;
    const float detail = pack(room, SIZE);
    const Uint64 start = SDL_GetTicks();
    const Atlas atlas = bake(room, shots, SIZE);
    relieve(room, atlas);
    size_t triangles = 0;
    for (const Patch& p : room.patches) triangles += p.tri.size() / 3;
    std::printf("%zu triangles, detail %.2f\n", triangles, double(detail));
    std::printf("%zu views, %d of them AI upscaled; painted in %.1f s\n", shots.size(), large, double(SDL_GetTicks() - start) / 1000);

    if (!shot.empty()) {
        Gpu gpu(nullptr, room, atlas);
        look.seconds = when, look.fresh = old ? 0.f : 1.f;
        const size_t dot = shot.rfind('.');
        for (int v = view < 0 ? 1 : view; view < 0 && v <= int(shots.size()); v++) {   // all of them, numbered
            const Camera& c = shots[size_t(v - 1)].camera;
            look.eye = c.eye, look.yaw = float(c.facing) * PI / 4, look.pitch = 0, look.tall = 100 / Camera::FY;
            SDL_Surface* s = gpu.shot(look, w, h);
            const bool ok = s && SDL_SaveBMP(s, (shot.substr(0, dot) + std::to_string(v) + ".bmp").c_str());
            SDL_DestroySurface(s);
            if (!ok) return 1;
        }
        if (view < 0) return 0;
        if (view > 0 && view <= int(shots.size())) {
            const Camera& c = shots[size_t(view - 1)].camera;
            look.eye = c.eye, look.yaw = float(c.facing) * PI / 4, look.pitch = 0, look.tall = 100 / Camera::FY;
        }
        SDL_Surface* s = gpu.shot(look, w, h);
        const bool ok = s && SDL_SaveBMP(s, shot.c_str());
        SDL_DestroySurface(s);
        std::printf("%s: %s\n", gpu.card(), ok ? shot.c_str() : SDL_GetError());
        return ok ? 0 : 1;
    }

    std::unique_ptr<SDL_Window, void (*)(SDL_Window*)> window(SDL_CreateWindow("Dragon Lore: the tavern in 3D", w, h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), SDL_DestroyWindow);
    if (!window) throw std::runtime_error(SDL_GetError());
    Gpu gpu(window.get(), room, atlas);

    const std::vector<std::string> help = {
        "Mouse, or drag a finger on the right half: look   (click: catch the mouse, Esc: let it go)",
        "W A S D or arrows, or a finger on the left half: walk     Shift: run     Wheel: zoom",
        "Tab (hold): the game's own picture from the nearest spot",
        "L: new light, or as the game painted it     F: fire     X: shadows     F11: full screen     H: this help",
        std::to_string(large) + " of " + std::to_string(shots.size()) + " pictures AI upscaled" + (large ? "" : " (tools/upscale.py makes them sharper)") + "     " + gpu.card(),
    };
    bool showHelp = true, wantLight = true, wantFire = true, wantShadows = true, caught = false, full = false, comparing = false;
    auto words = [&](bool on) {
        SDL_Surface* s = on ? write(help) : nullptr;
        gpu.text(s);
        SDL_DestroySurface(s);
    };
    words(true);
    double shown = 0;
    float speedX = 0, speedZ = 0, tall = look.tall, step = 0, glide = 0;
    int nearest = 0;
    Look from = look;
    std::unique_ptr<SDL_Gamepad, void (*)(SDL_Gamepad*)> pad(nullptr, SDL_CloseGamepad);
    SDL_FingerID walking = 0, looking = 0;
    float walkX = 0, walkY = 0, pushX = 0, pushY = 0;
    Uint64 last = SDL_GetTicksNS();

    for (bool going = true; going;) {
        float turnX = 0, turnY = 0;
        for (SDL_Event e; SDL_PollEvent(&e);) {
            switch (e.type) {
            case SDL_EVENT_QUIT: going = false; break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (e.button.which != SDL_TOUCH_MOUSEID && !caught) caught = SDL_SetWindowRelativeMouseMode(window.get(), true);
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
                else if (!looking) looking = e.tfinger.fingerID;
                break;
            case SDL_EVENT_FINGER_MOTION:
                if (e.tfinger.fingerID == walking) pushX = std::clamp((e.tfinger.x - walkX) * 9, -1.f, 1.f), pushY = std::clamp((walkY - e.tfinger.y) * 6, -1.f, 1.f);
                else if (e.tfinger.fingerID == looking) turnX += e.tfinger.dx * 3.2f, turnY -= e.tfinger.dy * 2;
                break;
            case SDL_EVENT_FINGER_UP:
            case SDL_EVENT_FINGER_CANCELED:
                if (e.tfinger.fingerID == walking) walking = 0, pushX = pushY = 0;
                if (e.tfinger.fingerID == looking) looking = 0;
                break;
            case SDL_EVENT_GAMEPAD_ADDED: if (!pad) pad.reset(SDL_OpenGamepad(e.gdevice.which)); break;
            case SDL_EVENT_GAMEPAD_REMOVED: if (pad && SDL_GetGamepadID(pad.get()) == e.gdevice.which) pad.reset(); break;
            case SDL_EVENT_KEY_DOWN:
                if (e.key.repeat) break;
                switch (e.key.key) {
                case SDLK_ESCAPE:
                    if (caught) SDL_SetWindowRelativeMouseMode(window.get(), false), caught = false;
                    else going = false;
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
        const float dt = std::min(0.05f, float(double(now - last) / 1e9));
        last = now;
        look.seconds += double(dt);
        if (showHelp && (shown += double(dt)) > 14) words(showHelp = false);   // (not if H called it up)

        int count = 0;
        const bool* key = SDL_GetKeyboardState(&count);
        auto down = [&](SDL_Scancode k) { return int(k) < count && key[k]; };
        auto stick = [&](SDL_GamepadAxis a) {
            float v = pad ? float(SDL_GetGamepadAxis(pad.get(), a)) / 32767 : 0;
            return std::fabs(v) < 0.18f ? 0.f : (v - std::copysign(0.18f, v)) / 0.82f;
        };
        const bool hold = down(SDL_SCANCODE_TAB) || (pad && SDL_GetGamepadButton(pad.get(), SDL_GAMEPAD_BUTTON_SOUTH));
        turnX += stick(SDL_GAMEPAD_AXIS_RIGHTX) * dt * 2.6f, turnY -= stick(SDL_GAMEPAD_AXIS_RIGHTY) * dt * 1.8f;

        if (hold && !comparing) {   // to the nearest of the game's views, and its picture over it
            float best = 1e9f;
            for (size_t i = 0; i < shots.size(); i++) {
                const Camera& c = shots[i].camera;
                const float d = length(c.eye - look.eye) + 150 * std::fabs(turnTo(look.yaw, float(c.facing) * PI / 4));
                if (d < best) best = d, nearest = int(i);
            }
            gpu.original(shots[size_t(nearest)].picture);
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
                look.eye = mix(from.eye, c.eye, s), look.yaw = from.yaw + turnTo(from.yaw, float(c.facing) * PI / 4) * s;
                look.pitch = from.pitch * (1 - s), look.tall = from.tall + (100 / Camera::FY - from.tall) * s;
                look.compare = std::clamp((glide - 0.65f) / 0.3f, 0.f, 1.f);
            }
            speedX = speedZ = 0;
        } else {
            look.yaw = std::remainder(look.yaw + turnX * look.tall / 0.52f, 2 * PI);
            look.pitch = std::clamp(look.pitch + turnY * look.tall / 0.52f, -1.35f, 1.35f);
            float side = float(down(SDL_SCANCODE_D) || down(SDL_SCANCODE_RIGHT)) - float(down(SDL_SCANCODE_A) || down(SDL_SCANCODE_LEFT));
            float on = float(down(SDL_SCANCODE_W) || down(SDL_SCANCODE_UP)) - float(down(SDL_SCANCODE_S) || down(SDL_SCANCODE_DOWN));
            side += pushX + stick(SDL_GAMEPAD_AXIS_LEFTX), on += pushY - stick(SDL_GAMEPAD_AXIS_LEFTY);
            const float much = std::sqrt(side * side + on * on);
            if (much > 1) side /= much, on /= much;
            const float fast = down(SDL_SCANCODE_LSHIFT) || down(SDL_SCANCODE_RSHIFT) || (pad && SDL_GetGamepadButton(pad.get(), SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) ? 430.f : 270.f;
            const float c = std::cos(look.yaw), s = std::sin(look.yaw), ease = 1 - std::exp(-dt * 9);
            speedX += ((side * c + on * s) * fast - speedX) * ease, speedZ += ((on * c - side * s) * fast - speedZ) * ease;
            V3 p = look.eye;
            const V3 was = p;
            p.x += speedX * dt, p.z += speedZ * dt;
            keepOut(room, p);
            const float gone = std::sqrt((p.x - was.x) * (p.x - was.x) + (p.z - was.z) * (p.z - was.z));
            step += gone;
            p.y = std::sin(step * 0.075f) * 1.3f * std::min(1.f, gone / std::max(dt, 1e-4f) / 120);
            p.y = was.y + (p.y - was.y) * ease;
            look.eye = p;
            look.tall += (tall - look.tall) * ease;
        }
        look.fresh += ((wantLight ? 1.f : 0.f) - look.fresh) * (1 - std::exp(-dt * 5));
        if (!wantLight && look.fresh < 0.004f) look.fresh = 0;
        look.fire += ((wantFire ? 1.f : 0.f) - look.fire) * (1 - std::exp(-dt * 3));
        look.shadows += ((wantShadows ? 1.f : 0.f) - look.shadows) * (1 - std::exp(-dt * 5));
        if (!wantShadows && look.shadows < 0.004f) look.shadows = 0;
        gpu.draw(look);
    }
    return 0;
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
        if (!test) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Dragon Lore: the tavern in 3D", e.what(), nullptr);
    }
    SDL_Quit();
    return result;
}
