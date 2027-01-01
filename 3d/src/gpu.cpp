#include "gpu.h"
#include "shaders.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace {
[[noreturn]] void fail(const char* what) { throw std::runtime_error(std::string(what) + ": " + SDL_GetError()); }

struct Point { float p[3], n[3], t[3]; };   // as the shaders take it
struct Scene {                               // scene.glsl
    float view[16], eye[4], right[4], up[4], sun[4], window[3][4], walls[4], light[12][4], glow[12][4], sunView[16], spark[4][4], ember[4][4];
};
constexpr SDL_GPUTextureFormat HDR = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, PLAIN = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr int GLOWS = 4;
constexpr int LAMP = 512, SUN = 2048, DAY = 4096;     // the shadow pictures' size; that of the sun out of doors
constexpr int MAN = 1536;                             // that of each figure's own shadow
constexpr float MAN_WIDE[2] = {300, 460};             // so much of the ground is on it: the farmer's or the dog's, and the cow's
constexpr Uint32 GRASS = 176 * 176, BLADES = 4 * 15;  // as in grass.vert
constexpr float LAMP_NEAR = 2, LAMP_FAR = 1600;       // as in shadow.glsl

// What one sees from `eye` with these axes: as the shaders take it.
M4 axes(V3 r, V3 u, V3 f, V3 eye) {
    M4 m;
    const V3 row[3] = {r, u, f};
    for (int i = 0; i < 3; i++) m.m[i] = row[i].x, m.m[4 + i] = row[i].y, m.m[8 + i] = row[i].z, m.m[12 + i] = -dot(row[i], eye);
    m.m[15] = 1;
    return m;
}
}  // namespace

struct Gpu::Parts {
    SDL_Window* window = nullptr;
    SDL_GPUDevice* dev = nullptr;
    SDL_GPUTextureFormat out = PLAIN, depthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    SDL_GPUSampleCount smooth = SDL_GPU_SAMPLECOUNT_4;
    SDL_GPUGraphicsPipeline *solid = nullptr, *glass = nullptr, *flame = nullptr, *small = nullptr, *last = nullptr, *over = nullptr, *lastShot = nullptr, *overShot = nullptr, *shadow = nullptr, *mirrored = nullptr, *mirroredFlame = nullptr, *grass = nullptr;
    SDL_GPUBuffer *points = nullptr, *corners = nullptr;
    Uint32 solids = 0, things = 0, glasses = 0, flames = 0;   // indices, one after the other; things: the last of the solids
    std::vector<char> thingThere;                     // of the room's things, each
    SDL_GPUTexture *paint = nullptr, *was = nullptr, *words = nullptr, *said = nullptr, *carried = nullptr, *barred = nullptr;
    int carriedW = 0, carriedH = 0, wasW = 0, wasH = 0, wordsW = 0, wordsH = 0, saidW = 0, saidH = 0, barredW = 0, barredH = 0;
    SDL_GPUTexture *lamps = nullptr, *sunlit = nullptr;   // how far off things are for each light
    SDL_GPUSampler *fine = nullptr, *tiled = nullptr, *plain = nullptr, *nearer = nullptr, *point = nullptr;
    struct Part { Uint32 first, count; V3 mid; float r; bool sun; int thing = 0; };
    std::vector<Part> parts;                          // the patches among the indices; sun: it can stand in the sun's way; thing: from 1
    // The parts of the room that move: their points as the model has them, which are sent anew when they do.
    struct Mover { Uint32 first = 0, count = 0, from = 0; std::vector<Point> rest; V3 mid; float r = 0; bool there = true; void measure(const std::vector<Point>& now); };
    std::vector<Mover> movers;
    // Where any are: the shadows of all that stands still, to which theirs are added.
    SDL_GPUTexture *lampsStill = nullptr, *sunStill = nullptr;
    bool stale[12] = {}, sunStale = false, hadMan[12] = {};
    int w = 0, h = 0;                                 // the pictures between
    SDL_GPUTexture *color = nullptr, *depth = nullptr, *flat = nullptr, *glow[GLOWS] = {}, *mirror = nullptr, *mirrorDepth = nullptr;
    // The farmer or the dog, and the cow: their points are sent anew for each picture.
    struct Man {
        const std::vector<Farmer::Place>* places = nullptr;
        Uint32 faces = 0;                             // (their corners)
        SDL_GPUBuffer *points = nullptr, *corners = nullptr;
        SDL_GPUTransferBuffer* up = nullptr;
        SDL_GPUTexture* paint = nullptr;
        std::vector<Point> now;
        V3 at;
        float yaw = 0;
    } men[FIGURES];
    Man flying;                                       // the fire that flies about
    static constexpr int FLARES = 320;
    SDL_GPUTexture* manLit = nullptr;                 // their shadows, side by side
    Lens lens;
    bool outdoors = false, polished = false;          // polished: the floor mirrors
    Part water{0, 0, {}, 0, false};
    Scene scene{};
    V3 hearth;
    int candles = 0;

    ~Parts() {
        if (!dev) return;
        SDL_WaitForGPUIdle(dev);
        between(0, 0);
        for (auto* p : {solid, glass, flame, small, last, over, lastShot, overShot, shadow, mirrored, mirroredFlame, grass}) if (p) SDL_ReleaseGPUGraphicsPipeline(dev, p);
        for (Man* q : {&men[HE], &men[COW], &men[HAND], &men[LYING], &flying}) {
            Man& m = *q;
            if (m.up) SDL_ReleaseGPUTransferBuffer(dev, m.up);
            for (auto* b : {m.points, m.corners}) if (b) SDL_ReleaseGPUBuffer(dev, b);
            if (m.paint) SDL_ReleaseGPUTexture(dev, m.paint);
        }
        for (auto* b : {points, corners}) if (b) SDL_ReleaseGPUBuffer(dev, b);
        for (auto* t : {paint, was, words, said, carried, barred, lamps, sunlit, manLit, lampsStill, sunStill}) if (t) SDL_ReleaseGPUTexture(dev, t);
        for (auto* s : {fine, tiled, plain, nearer, point}) if (s) SDL_ReleaseGPUSampler(dev, s);
        if (window) SDL_ReleaseWindowFromGPUDevice(dev, window);
        SDL_DestroyGPUDevice(dev);
    }

    template <size_t N> SDL_GPUShader* shader(const uint32_t (&code)[N], bool vertex, Uint32 samplers, Uint32 uniforms) {
        SDL_GPUShaderCreateInfo i{};
        i.code = reinterpret_cast<const Uint8*>(code), i.code_size = sizeof code, i.entrypoint = "main";
        i.format = SDL_GPU_SHADERFORMAT_SPIRV, i.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
        i.num_samplers = samplers, i.num_uniform_buffers = uniforms;
        SDL_GPUShader* s = SDL_CreateGPUShader(dev, &i);
        if (!s) fail("A shader");
        return s;
    }
    enum Mix { kSolid, kOver, kAdd, kDepth };   // (kDepth: no colour, for the shadows)
    // model: takes the points; else it makes its own (once: not smoothed)
    SDL_GPUGraphicsPipeline* pipe(SDL_GPUShader* v, SDL_GPUShader* f, bool world, Mix mix, SDL_GPUTextureFormat to, bool model = true, bool once = false) {
        SDL_GPUGraphicsPipelineCreateInfo i{};
        i.vertex_shader = v, i.fragment_shader = f;
        i.primitive_type = world ? SDL_GPU_PRIMITIVETYPE_TRIANGLELIST : SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
        SDL_GPUVertexBufferDescription b{};
        b.pitch = sizeof(Point), b.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        SDL_GPUVertexAttribute a[3]{};
        for (Uint32 k = 0; k < 3; k++) a[k].location = k, a[k].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, a[k].offset = k * 12;
        if (world) {
            i.vertex_input_state.vertex_buffer_descriptions = &b, i.vertex_input_state.num_vertex_buffers = model;
            i.vertex_input_state.vertex_attributes = a, i.vertex_input_state.num_vertex_attributes = model ? 3 : 0;
            i.multisample_state.sample_count = mix == kDepth || once ? SDL_GPU_SAMPLECOUNT_1 : smooth;
            i.depth_stencil_state.enable_depth_test = true, i.depth_stencil_state.enable_depth_write = mix == kSolid || mix == kDepth;
            i.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
            i.target_info.has_depth_stencil_target = true, i.target_info.depth_stencil_format = mix == kDepth ? SDL_GPU_TEXTUREFORMAT_D32_FLOAT : depthFormat;
        }
        i.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        i.rasterizer_state.enable_depth_clip = true;
        SDL_GPUColorTargetDescription c{};
        c.format = to;
        if (mix == kOver || mix == kAdd) {
            c.blend_state.enable_blend = true;
            c.blend_state.src_color_blendfactor = mix == kAdd ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_SRC_ALPHA;
            c.blend_state.dst_color_blendfactor = mix == kAdd ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            c.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO, c.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            c.blend_state.color_blend_op = c.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        }
        i.target_info.color_target_descriptions = &c, i.target_info.num_color_targets = mix == kDepth ? 0 : 1;
        SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(dev, &i);
        if (!p) fail("A pipeline");
        return p;
    }
    SDL_GPUTexture* texture(SDL_GPUTextureFormat f, SDL_GPUTextureUsageFlags use, int tw, int th, Uint32 levels = 1, SDL_GPUSampleCount s = SDL_GPU_SAMPLECOUNT_1) {
        SDL_GPUTextureCreateInfo i{};
        i.type = SDL_GPU_TEXTURETYPE_2D, i.format = f, i.usage = use, i.width = Uint32(tw), i.height = Uint32(th);
        i.layer_count_or_depth = 1, i.num_levels = levels, i.sample_count = s;
        SDL_GPUTexture* t = SDL_CreateGPUTexture(dev, &i);
        if (!t) fail("A texture");
        return t;
    }
    // Bytes to a buffer (from x on) or a texture.
    void send(const void* from, Uint32 size, SDL_GPUBuffer* b, SDL_GPUTexture* t, int tw, int th, bool levels, int x = 0, int y = 0) {
        SDL_GPUTransferBufferCreateInfo i{};
        i.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, i.size = size;
        SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(dev, &i);
        void* to = tb ? SDL_MapGPUTransferBuffer(dev, tb, false) : nullptr;
        if (!to) fail("Memory");
        std::memcpy(to, from, size);
        SDL_UnmapGPUTransferBuffer(dev, tb);
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(dev);
        SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
        if (b) {
            SDL_GPUTransferBufferLocation l{tb, 0};
            SDL_GPUBufferRegion r{b, Uint32(x), size};
            SDL_UploadToGPUBuffer(pass, &l, &r, false);
        } else {
            SDL_GPUTextureTransferInfo l{};
            l.transfer_buffer = tb, l.pixels_per_row = Uint32(tw), l.rows_per_layer = Uint32(th);
            SDL_GPUTextureRegion r{};
            r.texture = t, r.x = Uint32(x), r.y = Uint32(y), r.w = Uint32(tw), r.h = Uint32(th), r.d = 1;
            SDL_UploadToGPUTexture(pass, &l, &r, false);
        }
        SDL_EndGPUCopyPass(pass);
        if (levels) SDL_GenerateMipmapsForGPUTexture(cmd, t);
        SDL_SubmitGPUCommandBuffer(cmd);
        SDL_ReleaseGPUTransferBuffer(dev, tb);
    }
    SDL_GPUBuffer* buffer(const void* from, size_t size, SDL_GPUBufferUsageFlags use) {
        SDL_GPUBufferCreateInfo i{};
        i.usage = use, i.size = Uint32(size);
        SDL_GPUBuffer* b = SDL_CreateGPUBuffer(dev, &i);
        if (!b) fail("A buffer");
        send(from, Uint32(size), b, nullptr, 0, 0, false);
        return b;
    }

    void between(int nw, int nh) {   // the pictures between, anew for another size; 0: none
        if (nw == w && nh == h) return;
        auto drop = [&](SDL_GPUTexture*& t) { if (t) SDL_ReleaseGPUTexture(dev, t); t = nullptr; };
        drop(color), drop(depth), drop(flat), drop(mirror), drop(mirrorDepth);
        for (auto*& g : glow) drop(g);
        w = nw, h = nh;
        if (!w || !h) return;
        const SDL_GPUTextureUsageFlags both = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        if (smooth != SDL_GPU_SAMPLECOUNT_1) color = texture(HDR, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, w, h, 1, smooth);
        depth = texture(depthFormat, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, w, h, 1, smooth);
        flat = texture(HDR, both, w, h);
        if (outdoors || polished) mirror = texture(HDR, both, std::max(1, w / 2), std::max(1, h / 2)), mirrorDepth = texture(depthFormat, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, std::max(1, w / 2), std::max(1, h / 2));
        for (int i = 0; i < GLOWS; i++) glow[i] = texture(HDR, both, std::max(1, w >> (i + 1)), std::max(1, h >> (i + 1)));
    }

    // One picture laid on another, whole or in `place` (xywh of 0 to 1).
    void lay(SDL_GPURenderPass* on, SDL_GPUCommandBuffer* cmd, SDL_GPUGraphicsPipeline* p, std::initializer_list<SDL_GPUTexture*> from, const float place[4], const float how[4]) {
        SDL_BindGPUGraphicsPipeline(on, p);
        SDL_GPUTextureSamplerBinding b[8];
        Uint32 n = 0;
        for (SDL_GPUTexture* t : from) b[n++] = {t, plain};
        SDL_BindGPUFragmentSamplers(on, 0, b, n);
        SDL_PushGPUVertexUniformData(cmd, 0, place, 16);
        SDL_PushGPUFragmentUniformData(cmd, 0, how, 16);
        SDL_DrawGPUPrimitives(on, 4, 1, 0, 0);
    }

    void render(SDL_GPUCommandBuffer* cmd, const Look& l, SDL_GPUTexture* to, int tw, int th, bool toShot) {
        between(tw, th);
        const float cy = std::cos(l.yaw), sy = std::sin(l.yaw), cp = std::cos(l.pitch), sp = std::sin(l.pitch);
        const V3 r{cy, 0, -sy}, f{sy * cp, sp, cy * cp}, u{-sy * sp, cp, -cy * sp};
        const M4 eye = axes(r, u, f, l.eye);
        M4 glass_;
        const float NEAR = outdoors ? 6.f : 3.f, FAR = outdoors ? 26000.f : 9000.f, wide = l.tall * float(tw) / float(th);
        glass_.m[0] = 1 / wide, glass_.m[5] = 1 / l.tall, glass_.m[10] = FAR / (FAR - NEAR), glass_.m[11] = 1, glass_.m[14] = -NEAR * FAR / (FAR - NEAR);
        const M4 view = glass_ * eye;
        std::memcpy(scene.view, view.m, sizeof scene.view);
        auto put = [](float* o, V3 v, float a) { o[0] = v.x, o[1] = v.y, o[2] = v.z, o[3] = a; };
        put(scene.eye, l.eye, float(std::fmod(l.seconds, 3600.0)));
        put(scene.right, r, l.fresh), put(scene.up, u, l.fire);
        const float t = scene.eye[3];
        if (!outdoors) put(scene.glow[candles], (scene.glow[1][3] > 0 ? V3{1.45f, 0.92f, 0.50f} : V3{1.55f, 0.72f, 0.24f}) * (l.fire * (0.85f + 0.1f * std::sin(t * 7.3f) * std::sin(t * 4.1f) + 0.08f * std::sin(t * 17.f))), 0);

        scene.glow[0][3] = l.shadows;

        if (!flying.now.empty()) upload(cmd, flying);
        const SDL_GPUBufferBinding v{points, 0}, x{corners, 0};
        const bool someone = sendMen(cmd) || (outdoors && !men[LYING].now.empty()), armed = sendHand(cmd, l, r, u, f);
        const SDL_GPUTextureSamplerBinding day[6] = {{paint, fine}, {sunlit, nearer}, {sunlit, point}, {manLit, nearer}, {manLit, point}, {mirror, plain}};
        if (outdoors) {
            scene.window[1][1] = 0, scene.window[1][2] = 1 / float(tw), scene.window[1][3] = 1 / float(th);
            // What the pond mirrors: all of it upside down, as seen from as far under the water.
            const V3 to_ = water.mid - l.eye;
            if (l.fresh > 0 && dot(to_, f) > -water.r) {
                Scene s = scene;
                M4 turned;
                turned.m[0] = turned.m[10] = turned.m[15] = 1, turned.m[5] = -1, turned.m[13] = 2 * scene.window[1][0];
                const M4 under = view * turned;
                std::memcpy(s.view, under.m, sizeof s.view);
                s.eye[1] = 2 * scene.window[1][0] - l.eye.y, s.window[1][1] = 1;
                SDL_GPUColorTargetInfo c{};
                c.texture = mirror, c.clear_color = {0.3f, 0.3f, 0.2f, 1}, c.load_op = SDL_GPU_LOADOP_CLEAR, c.store_op = SDL_GPU_STOREOP_STORE;
                SDL_GPUDepthStencilTargetInfo d{};
                d.texture = mirrorDepth, d.clear_depth = 1, d.load_op = SDL_GPU_LOADOP_CLEAR, d.store_op = SDL_GPU_STOREOP_DONT_CARE;
                d.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, d.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
                SDL_GPURenderPass* on = SDL_BeginGPURenderPass(cmd, &c, 1, &d);
                SDL_PushGPUVertexUniformData(cmd, 0, &s, sizeof s);
                SDL_PushGPUFragmentUniformData(cmd, 0, &s, sizeof s);
                SDL_BindGPUGraphicsPipeline(on, mirrored);
                SDL_BindGPUVertexBuffers(on, 0, &v, 1);
                SDL_BindGPUIndexBuffer(on, &x, SDL_GPU_INDEXELEMENTSIZE_32BIT);
                const SDL_GPUTextureSamplerBinding none[6] = {day[0], day[1], day[2], day[3], day[4], {paint, plain}};   // (itself isn't there yet)
                SDL_BindGPUFragmentSamplers(on, 0, none, 6);
                drawSolids(on);
                if (someone) drawMen(on, none[5]);
                SDL_EndGPURenderPass(on);
            }
        }
        if (polished) {
            scene.glow[3][3] = 0, scene.glow[4][3] = 1 / float(tw), scene.glow[5][3] = 1 / float(th);
            if (l.fresh > 0 && f.y - l.tall < 0.05f) {       // (else one sees no floor)
                Scene s = scene;
                M4 turned;
                turned.m[0] = turned.m[10] = turned.m[15] = 1, turned.m[5] = -1, turned.m[13] = 2 * scene.walls[2];
                const M4 under = view * turned;
                std::memcpy(s.view, under.m, sizeof s.view);
                s.eye[1] = 2 * scene.walls[2] - l.eye.y, s.glow[3][3] = 1;
                SDL_GPUColorTargetInfo c{};
                c.texture = mirror, c.clear_color = {0, 0, 0, 1}, c.load_op = SDL_GPU_LOADOP_CLEAR, c.store_op = SDL_GPU_STOREOP_STORE;
                SDL_GPUDepthStencilTargetInfo d{};
                d.texture = mirrorDepth, d.clear_depth = 1, d.load_op = SDL_GPU_LOADOP_CLEAR, d.store_op = SDL_GPU_STOREOP_DONT_CARE;
                d.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, d.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
                SDL_GPURenderPass* on = SDL_BeginGPURenderPass(cmd, &c, 1, &d);
                SDL_PushGPUVertexUniformData(cmd, 0, &s, sizeof s);
                SDL_PushGPUFragmentUniformData(cmd, 0, &s, sizeof s);
                SDL_BindGPUGraphicsPipeline(on, mirrored);
                SDL_BindGPUVertexBuffers(on, 0, &v, 1);
                SDL_BindGPUIndexBuffer(on, &x, SDL_GPU_INDEXELEMENTSIZE_32BIT);
                const SDL_GPUTextureSamplerBinding none[6] = {{paint, fine}, {lamps, nearer}, {lamps, point}, {sunlit, nearer}, {sunlit, point}, {paint, plain}};
                SDL_BindGPUFragmentSamplers(on, 0, none, 6);
                SDL_DrawGPUIndexedPrimitives(on, solids, 1, 0, 0, 0);
                if (someone) {
                    bindMan(on, men[0]);
                    const SDL_GPUTextureSamplerBinding own[6] = {{men[0].paint, fine}, none[1], none[2], none[3], none[4], none[5]};
                    SDL_BindGPUFragmentSamplers(on, 0, own, 6);
                    SDL_DrawGPUIndexedPrimitives(on, men[0].faces, 1, 0, 0, 0);
                    SDL_BindGPUVertexBuffers(on, 0, &v, 1);
                    SDL_BindGPUIndexBuffer(on, &x, SDL_GPU_INDEXELEMENTSIZE_32BIT);
                }
                SDL_BindGPUGraphicsPipeline(on, mirroredFlame);
                if (flames) SDL_DrawGPUIndexedPrimitives(on, flames, 1, solids + glasses, 0, 0);
                drawFlying(on);
                SDL_EndGPURenderPass(on);
            }
        }
        SDL_GPUColorTargetInfo c{};
        c.clear_color = {0, 0, 0, 1}, c.load_op = SDL_GPU_LOADOP_CLEAR;
        if (color) c.texture = color, c.resolve_texture = flat, c.store_op = SDL_GPU_STOREOP_RESOLVE;
        else c.texture = flat, c.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPUDepthStencilTargetInfo d{};
        d.texture = depth, d.clear_depth = 1, d.load_op = SDL_GPU_LOADOP_CLEAR, d.store_op = SDL_GPU_STOREOP_DONT_CARE;
        d.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, d.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        SDL_GPURenderPass* on = SDL_BeginGPURenderPass(cmd, &c, 1, &d);
        SDL_PushGPUVertexUniformData(cmd, 0, &scene, sizeof scene);
        SDL_PushGPUFragmentUniformData(cmd, 0, &scene, sizeof scene);
        const SDL_GPUTextureSamplerBinding inside[6] = {{paint, fine}, {lamps, nearer}, {lamps, point}, {sunlit, nearer}, {sunlit, point}, {polished ? mirror : paint, plain}};
        const SDL_GPUTextureSamplerBinding* s = outdoors ? day : inside;
        const Uint32 many = 6;
        SDL_BindGPUGraphicsPipeline(on, solid);
        SDL_BindGPUVertexBuffers(on, 0, &v, 1);
        SDL_BindGPUIndexBuffer(on, &x, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        SDL_BindGPUFragmentSamplers(on, 0, s, many);
        drawSolids(on);
        for (const Mover& m : movers) if (m.there && m.count) SDL_DrawGPUIndexedPrimitives(on, m.count, 1, m.first, 0, 0);
        if (someone) {
            if (outdoors) drawMen(on, day[5]);
            else {
                bindMan(on, men[0]);
                const SDL_GPUTextureSamplerBinding own[6] = {{men[0].paint, fine}, s[1], s[2], s[3], s[4], s[5]};
                SDL_BindGPUFragmentSamplers(on, 0, own, 6);
                SDL_DrawGPUIndexedPrimitives(on, men[0].faces, 1, 0, 0, 0);
            }
            SDL_BindGPUVertexBuffers(on, 0, &v, 1);
            SDL_BindGPUIndexBuffer(on, &x, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        }
        if (outdoors && l.fresh > 0) {
            SDL_BindGPUGraphicsPipeline(on, grass);
            const SDL_GPUTextureSamplerBinding ground{paint, plain};
            SDL_BindGPUVertexSamplers(on, 0, &ground, 1);
            SDL_BindGPUFragmentSamplers(on, 0, s, 5);
            SDL_DrawGPUPrimitives(on, BLADES, GRASS, 0, 0);
        }
        SDL_BindGPUGraphicsPipeline(on, glass);
        SDL_BindGPUFragmentSamplers(on, 0, s, many);
        SDL_DrawGPUIndexedPrimitives(on, glasses, 1, solids, 0, 0);
        if (flames) {
            SDL_BindGPUGraphicsPipeline(on, flame);
            SDL_DrawGPUIndexedPrimitives(on, flames, 1, solids + glasses, 0, 0);
        }
        if (!flying.now.empty()) SDL_BindGPUGraphicsPipeline(on, flame), drawFlying(on);
        if (armed) {             // over all else: it is near one's eye, and never in a wall
            const SDL_GPUViewport front{0, 0, float(w), float(h), 0, 0.04f};
            SDL_SetGPUViewport(on, &front);
            SDL_BindGPUGraphicsPipeline(on, solid);
            bindMan(on, men[HAND]);
            const SDL_GPUTextureSamplerBinding own[6] = {{men[HAND].paint, fine}, s[1], s[2], s[3], s[4], s[5]};
            SDL_BindGPUFragmentSamplers(on, 0, own, 6);
            SDL_DrawGPUIndexedPrimitives(on, men[HAND].faces, 1, 0, 0, 0);
        }
        SDL_EndGPURenderPass(on);

        const float whole[4] = {0, 0, 1, 1};
        SDL_GPUTexture* from = flat;
        int fw = w, fh = h;
        for (int i = 0; i < GLOWS; i++) {
            SDL_GPUColorTargetInfo g{};
            g.texture = glow[i], g.load_op = SDL_GPU_LOADOP_DONT_CARE, g.store_op = SDL_GPU_STOREOP_STORE;
            const float how[4] = {1 / float(fw), 1 / float(fh), i ? 0.f : 1.f, 0};
            on = SDL_BeginGPURenderPass(cmd, &g, 1, nullptr);
            lay(on, cmd, small, {from}, whole, how);
            SDL_EndGPURenderPass(on);
            from = glow[i], fw = std::max(1, w >> (i + 1)), fh = std::max(1, h >> (i + 1));
        }
        SDL_GPUColorTargetInfo o{};
        o.texture = to, o.load_op = SDL_GPU_LOADOP_DONT_CARE, o.store_op = SDL_GPU_STOREOP_STORE;
        on = SDL_BeginGPURenderPass(cmd, &o, 1, nullptr);
        const float how[4] = {l.fresh, 1 + (l.bright - 1) * l.fresh, float(std::fmod(l.seconds, 10.0)), l.dark > 0 ? -std::min(l.dark, 1.f) : std::min(l.hurt, 1.f)};
        lay(on, cmd, toShot ? lastShot : last, {flat, glow[0], glow[1], glow[2], glow[3]}, whole, how);
        if (was && l.compare > 0) {
            // As large as the view it was painted from is in this one.
            const float pw = 320 / lens.fx / 2 / wide, ph = 200 / lens.fy / 2 / l.tall;
            const float ox = (160 - lens.cx) / lens.fx / 2 / wide, oy = (100 - lens.cy) / lens.fy / 2 / l.tall;
            const float place[4] = {0.5f - pw / 2 + ox, 0.5f - ph / 2 + oy, pw, ph}, much[4] = {l.compare, 0, 0, 0};
            lay(on, cmd, toShot ? overShot : over, {was}, place, much);
        }
        if (words) {
            const float k = std::max(1.f, std::floor(float(th) / 540));
            const float place[4] = {8 * k / float(tw), 1 - (float(wordsH) + 8) * k / float(th), float(wordsW) * k / float(tw), float(wordsH) * k / float(th)}, much[4] = {1, 0, 0, 0};
            lay(on, cmd, toShot ? overShot : over, {words}, place, much);
        }
        if (said) {              // four of its pixels to one of the game's, of which the screen is 280 high
            const float k = std::min(float(th) / 280 / 4, float(tw) * 0.96f / float(saidW));
            const float place[4] = {0.5f - float(saidW) * k / 2 / float(tw), 0.965f - float(saidH) * k / float(th), float(saidW) * k / float(tw), float(saidH) * k / float(th)}, much[4] = {1, 0, 0, 0};
            lay(on, cmd, toShot ? overShot : over, {said}, place, much);
        }
        if (barred) {
            const float k = float(th) / 280 / 2;
            const float place[4] = {0.5f - float(barredW) * k / 2 / float(tw), 14 * k / float(th), float(barredW) * k / float(tw), float(barredH) * k / float(th)}, much[4] = {1, 0, 0, 0};
            lay(on, cmd, toShot ? overShot : over, {barred}, place, much);
        }
        if (carried) {
            const float k = float(th) / 280 / 2;
            const float place[4] = {1 - (float(carriedW) + 14) * k / float(tw), 1 - (float(carriedH) + 14) * k / float(th), float(carriedW) * k / float(tw), float(carriedH) * k / float(th)}, much[4] = {1, 0, 0, 0};
            lay(on, cmd, toShot ? overShot : over, {carried}, place, much);
        }
        SDL_EndGPURenderPass(on);
    }

    // All of them as they are now, to the card, and the picture of their shadows. Whether anybody is there.
    bool sendMen(SDL_GPUCommandBuffer* cmd) {
        if (!outdoors) return sendIndoors(cmd);
        bool any = false;
        // (scene.glsl's lamps and flames are of no use out of doors)
        float* const spot[2] = {scene.light[0], scene.glow[1]}, * const lit[2] = {scene.light[1], scene.glow[2]};
        for (int i = 0; i < HAND; i++) {
            const Man& m = men[i];
            const bool there = m.places && !m.now.empty();
            const float at[4] = {m.at.x, m.at.y, m.at.z, there ? 1.f : 0.f};
            std::memcpy(spot[i], at, 16), any = any || there;
        }
        const float way[4] = {std::sin(men[1].yaw), std::cos(men[1].yaw), 0, 0};
        std::memcpy(scene.glow[3], way, 16);
        if (!any) return false;
        SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
        for (int n = 0; n < HAND; n++) {
            const Man& m = men[n];
            if (!m.places || m.now.empty()) continue;
            const Uint32 size = Uint32(m.now.size() * sizeof(Point));
            void* to = SDL_MapGPUTransferBuffer(dev, m.up, true);
            if (!to) fail("Memory");
            std::memcpy(to, m.now.data(), size);
            SDL_UnmapGPUTransferBuffer(dev, m.up);
            const SDL_GPUTransferBufferLocation l{m.up, 0};
            const SDL_GPUBufferRegion r{m.points, 0, size};
            SDL_UploadToGPUBuffer(pass, &l, &r, true);
        }
        SDL_EndGPUCopyPass(pass);
        SDL_GPUDepthStencilTargetInfo d{};
        d.texture = manLit, d.clear_depth = 1, d.load_op = SDL_GPU_LOADOP_CLEAR, d.store_op = SDL_GPU_STOREOP_STORE, d.cycle = true;
        d.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, d.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        SDL_GPURenderPass* on = SDL_BeginGPURenderPass(cmd, nullptr, 0, &d);
        SDL_BindGPUGraphicsPipeline(on, shadow);
        for (int n = 0; n < HAND; n++) {                 // as the sun sees all, but larger, about each
            const Man& m = men[n];
            if (!m.places || m.now.empty()) continue;
            M4 all, near;
            std::memcpy(all.m, scene.sunView, sizeof all.m);
            const V3 c = m.at + V3{0, 84, 0};
            float mid[2];
            for (int i = 0; i < 2; i++) mid[i] = all.m[i] * c.x + all.m[4 + i] * c.y + all.m[8 + i] * c.z + all.m[12 + i];
            const float kx = 1 / (scene.window[2][0] * MAN_WIDE[n]), ky = 1 / (scene.window[2][1] * MAN_WIDE[n]), where[4] = {mid[0], mid[1], kx, ky};
            std::memcpy(lit[n], where, 16);
            near.m[0] = kx, near.m[5] = ky, near.m[10] = near.m[15] = 1, near.m[12] = -mid[0] * kx, near.m[13] = -mid[1] * ky;
            const M4 view = near * all;
            const SDL_GPUViewport half{float(n * MAN), 0, float(MAN), float(MAN), 0, 1};
            const SDL_Rect only{n * MAN, 0, MAN, MAN};
            SDL_SetGPUViewport(on, &half), SDL_SetGPUScissor(on, &only);
            SDL_PushGPUVertexUniformData(cmd, 0, view.m, sizeof view.m);
            bindMan(on, m);
            SDL_DrawGPUIndexedPrimitives(on, m.faces, 1, 0, 0, 0);
        }
        SDL_EndGPURenderPass(on);
        return true;
    }
    void drawSolids(SDL_GPURenderPass* on) {
        SDL_DrawGPUIndexedPrimitives(on, solids - things, 1, 0, 0, 0);
        for (const Part& p : parts) if (p.thing && thingThere[size_t(p.thing - 1)]) SDL_DrawGPUIndexedPrimitives(on, p.count, 1, p.first, 0, 0);
    }
    // One's own arm, from how one sees it to where that is.
    bool sendHand(SDL_GPUCommandBuffer* cmd, const Look& l, V3 r, V3 u, V3 f) {
        const Man& m = men[HAND];
        if (!m.places || m.now.empty()) return false;
        Man there;
        there.up = m.up, there.points = m.points, there.now = m.now;
        const float k = l.tall / 0.52f;           // (as large, however closely one looks)
        for (Point& q : there.now) {
            const V3 p = l.eye + r * (q.p[0] * k) + u * (q.p[1] * k) + f * q.p[2], n = r * q.n[0] + u * q.n[1] + f * q.n[2];
            q.p[0] = p.x, q.p[1] = p.y, q.p[2] = p.z, q.n[0] = n.x, q.n[1] = n.y, q.n[2] = n.z;
        }
        upload(cmd, there);
        return true;
    }
    void upload(SDL_GPUCommandBuffer* cmd, const Man& m) {
        const Uint32 size = Uint32(m.now.size() * sizeof(Point));
        void* to = SDL_MapGPUTransferBuffer(dev, m.up, true);
        if (!to) fail("Memory");
        std::memcpy(to, m.now.data(), size);
        SDL_UnmapGPUTransferBuffer(dev, m.up);
        SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
        const SDL_GPUTransferBufferLocation l{m.up, 0};
        const SDL_GPUBufferRegion r{m.points, 0, size};
        SDL_UploadToGPUBuffer(pass, &l, &r, true);
        SDL_EndGPUCopyPass(pass);
    }
    // Indoors: whoever is there, and the shadows of all that has moved since.
    bool sendIndoors(SDL_GPUCommandBuffer* cmd) {
        const Man& m = men[0];
        const bool there = m.places && !m.now.empty();
        if (there) upload(cmd, m);
        if (!lampsStill) return there;
        for (int n = 0; n < int(scene.walls[3]); n++) {
            const V3 at{scene.light[n][0], scene.light[n][1], scene.light[n][2]};
            const bool has = there && length(m.at - at) < std::fabs(scene.light[n][3]) + 150;
            if (stale[n] || has || hadMan[n]) castMoving(cmd, n, has);
            stale[n] = false, hadMan[n] = has;
        }
        if (sunStale) castMovingSun(cmd);
        sunStale = false;
        return there;
    }
    void copyStill(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* from, SDL_GPUTexture* to, Uint32 layer, Uint32 layers, int size) {
        SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
        for (Uint32 k = layer; k < layer + layers; k++) {
            SDL_GPUTextureLocation a{}, b{};
            a.texture = from, b.texture = to, a.layer = b.layer = k;
            SDL_CopyGPUTextureToTexture(pass, &a, &b, Uint32(size), Uint32(size), 1, false);
        }
        SDL_EndGPUCopyPass(pass);
    }
    void castMoving(SDL_GPUCommandBuffer* cmd, int n, bool man) {
        copyStill(cmd, lampsStill, lamps, Uint32(n * 6), 6, LAMP);
        const V3 at{scene.light[n][0], scene.light[n][1], scene.light[n][2]};
        for (int k = 0; k < 6; k++) cast(cmd, lamps, Uint32(n * 6 + k), sideView(k, at), at, SIDES[k][0], SIDES[k][1], SIDES[k][2], std::fabs(scene.light[n][3]), true, man);
    }
    void castMovingSun(SDL_GPUCommandBuffer* cmd) {
        copyStill(cmd, sunStill, sunlit, 0, 1, SUN);
        M4 view;
        std::memcpy(view.m, scene.sunView, sizeof view.m);
        cast(cmd, sunlit, 0, view, {}, {}, {}, {}, 0, true);
    }
    static void bindMan(SDL_GPURenderPass* on, const Man& m) {
        const SDL_GPUBufferBinding v{m.points, 0}, x{m.corners, 0};
        SDL_BindGPUVertexBuffers(on, 0, &v, 1);
        SDL_BindGPUIndexBuffer(on, &x, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    }
    void drawFlying(SDL_GPURenderPass* on) {
        if (flying.now.empty()) return;
        bindMan(on, flying);
        SDL_DrawGPUIndexedPrimitives(on, Uint32(flying.now.size() / 4 * 6), 1, 0, 0, 0);
    }
    // With the pipeline that is on already.
    void drawMen(SDL_GPURenderPass* on, const SDL_GPUTextureSamplerBinding& mirror_) {
        for (int n = 0; n < FIGURES; n++) {
            const Man& m = men[n];
            if (n == HAND || !m.places || m.now.empty()) continue;
            bindMan(on, m);
            const SDL_GPUTextureSamplerBinding s[6] = {{m.paint, n == COW ? tiled : fine}, {sunlit, nearer}, {sunlit, point}, {manLit, nearer}, {manLit, point}, mirror_};
            SDL_BindGPUFragmentSamplers(on, 0, s, 6);
            SDL_DrawGPUIndexedPrimitives(on, m.faces, 1, 0, 0, 0);
        }
    }
    // One picture of how far off things are. Only what is near enough, and within a cube's side if `reach` is given.
    void cast(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* to, Uint32 layer, const M4& view, V3 from, V3 r, V3 u, V3 f, float reach, bool moving = false, bool man = false) {
        SDL_GPUDepthStencilTargetInfo d{};
        d.texture = to, d.layer = Uint8(layer), d.clear_depth = 1, d.load_op = moving ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR, d.store_op = SDL_GPU_STOREOP_STORE;
        d.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, d.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        SDL_GPURenderPass* on = SDL_BeginGPURenderPass(cmd, nullptr, 0, &d);
        const SDL_GPUBufferBinding v{points, 0}, x{corners, 0};
        SDL_BindGPUGraphicsPipeline(on, shadow);
        SDL_BindGPUVertexBuffers(on, 0, &v, 1);
        SDL_BindGPUIndexBuffer(on, &x, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        SDL_PushGPUVertexUniformData(cmd, 0, view.m, sizeof view.m);
        auto sees = [&](V3 mid, float wide) {
            const V3 c = mid - from;
            bool out = length(c) > reach + wide;
            for (V3 side : {r, r * -1, u, u * -1}) out = out || dot(f + side, c) < -1.4143f * wide;
            return !out;
        };
        for (const Part& p : parts) {
            if (moving != (p.thing && lampsStill != nullptr) || (p.thing && !thingThere[size_t(p.thing - 1)])) continue;
            if (reach > 0 ? !sees(p.mid, p.r) : !p.sun) continue;
            SDL_DrawGPUIndexedPrimitives(on, p.count, 1, p.first, 0, 0);
        }
        if (moving) for (const Mover& m : movers) if (m.there && m.count && (reach <= 0 || sees(m.mid, m.r))) SDL_DrawGPUIndexedPrimitives(on, m.count, 1, m.first, 0, 0);
        if (outdoors && !men[LYING].now.empty()) bindMan(on, men[LYING]), SDL_DrawGPUIndexedPrimitives(on, men[LYING].faces, 1, 0, 0, 0);
        if (man && sees(men[0].at + V3{0, 84, 0}, 150)) bindMan(on, men[0]), SDL_DrawGPUIndexedPrimitives(on, men[0].faces, 1, 0, 0, 0);
        SDL_EndGPURenderPass(on);
    }
    // All the shadow pictures. Once, and again when something is taken away: neither the room nor its lights move.
    void castAll(const Room& room) {
        const int lights = int(scene.walls[3]);
        const SDL_GPUTextureUsageFlags use = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        SDL_GPUTextureCreateInfo i{};
        i.type = SDL_GPU_TEXTURETYPE_CUBE_ARRAY, i.format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT, i.usage = use;
        i.width = i.height = LAMP, i.layer_count_or_depth = Uint32(lights * 6), i.num_levels = 1;
        lamps = lights ? SDL_CreateGPUTexture(dev, &i) : nullptr;
        if (lights && !lamps) fail("The shadows");
        if (!outdoors && !movers.empty()) {       // (the first pictures are of what stands still)
            lampsStill = SDL_CreateGPUTexture(dev, &i), sunStill = texture(SDL_GPU_TEXTUREFORMAT_D32_FLOAT, use, SUN, SUN);
            if (!lampsStill) fail("The shadows");
            std::fill(std::begin(stale), std::end(stale), true), sunStale = true;
        }
        const int fine_ = outdoors ? DAY : SUN;
        sunlit = texture(SDL_GPU_TEXTUREFORMAT_D32_FLOAT, use, fine_, fine_);
        castLamps();
        // The sun: from outside, straight, just wide enough for the whole room.
        const V3 f = V3{scene.sun[0], scene.sun[1], scene.sun[2]} * -1, r = unit(cross(V3{0, 1, 0}, f)), u = cross(f, r);
        V3 low{1e9f, 1e9f, 1e9f}, high = low * -1;
        for (int k = 0; k < 8; k++) {
            const float more = outdoors ? 600.f : 0.f;   // (what stands beyond the fence casts shadows too)
            const V3 c{k & 1 ? room.x1 + more : room.x0 - more, k & 2 ? room.high : room.floor - (outdoors ? 50.f : 5.f), k & 4 ? room.z1 + more : room.z0 - more}, q{dot(r, c), dot(u, c), dot(f, c)};
            low = {std::min(low.x, q.x), std::min(low.y, q.y), std::min(low.z, q.z)}, high = {std::max(high.x, q.x), std::max(high.y, q.y), std::max(high.z, q.z)};
        }
        M4 fit;
        const V3 size = high - low;
        fit.m[0] = 2 / size.x, fit.m[5] = 2 / size.y, fit.m[10] = 1 / size.z;
        fit.m[12] = -(high.x + low.x) / size.x, fit.m[13] = -(high.y + low.y) / size.y, fit.m[14] = -low.z / size.z, fit.m[15] = 1;
        const M4 view = fit * axes(r, u, f, {});
        std::memcpy(scene.sunView, view.m, sizeof scene.sunView);
        if (outdoors) scene.window[2][0] = 1 / size.x, scene.window[2][1] = 1 / size.y, scene.window[2][2] = 1 / size.z;
        castSun();
    }
    // A cube's sides: right, up and forward of each.
    static constexpr V3 SIDES[6][3] = {{{0, 0, -1}, {0, 1, 0}, {1, 0, 0}}, {{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}}, {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}, {{1, 0, 0}, {0, 0, 1}, {0, -1, 0}}, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}}};
    static M4 sideView(int k, V3 at) {
        M4 lens;
        lens.m[0] = lens.m[5] = 1, lens.m[10] = LAMP_FAR / (LAMP_FAR - LAMP_NEAR), lens.m[11] = 1, lens.m[14] = -LAMP_NEAR * LAMP_FAR / (LAMP_FAR - LAMP_NEAR);
        return lens * axes(SIDES[k][0], SIDES[k][1], SIDES[k][2], at);
    }
    void castLamps() {
        for (int n = 0; n < int(scene.walls[3]); n++) {
            SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(dev);
            if (!cmd) fail("The shadows");
            const V3 at{scene.light[n][0], scene.light[n][1], scene.light[n][2]};
            for (int k = 0; k < 6; k++) cast(cmd, lampsStill ? lampsStill : lamps, Uint32(n * 6 + k), sideView(k, at), at, SIDES[k][0], SIDES[k][1], SIDES[k][2], std::fabs(scene.light[n][3]));
            SDL_SubmitGPUCommandBuffer(cmd);
        }
    }
    void castSun() {
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(dev);
        if (!cmd) fail("The shadows");
        M4 view;
        std::memcpy(view.m, scene.sunView, sizeof view.m);
        cast(cmd, sunStill ? sunStill : sunlit, 0, view, {}, {}, {}, {}, 0);
        SDL_SubmitGPUCommandBuffer(cmd);
    }

    void show(SDL_GPUTexture*& t, int& tw, int& th, const uint32_t* px, int nw, int nh) {
        if (t && (tw != nw || th != nh)) SDL_ReleaseGPUTexture(dev, t), t = nullptr;
        if (!t) t = texture(PLAIN, SDL_GPU_TEXTUREUSAGE_SAMPLER, nw, nh);
        tw = nw, th = nh;
        send(px, Uint32(nw * nh * 4), nullptr, t, nw, nh, false);
    }
};

void Gpu::Parts::Mover::measure(const std::vector<Point>& now) {
    V3 low{1e9f, 1e9f, 1e9f}, high = low * -1;
    for (const Point& q : now) low = {std::min(low.x, q.p[0]), std::min(low.y, q.p[1]), std::min(low.z, q.p[2])}, high = {std::max(high.x, q.p[0]), std::max(high.y, q.p[1]), std::max(high.z, q.p[2])};
    mid = (low + high) * 0.5f, r = length(high - low) / 2;
}

Gpu::Gpu(SDL_Window* window, const Room& room, const Atlas& atlas) : p_(new Parts) {
    Parts& p = *p_;
    p.dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, SDL_getenv("DL3D_CHECK") != nullptr, nullptr);
    if (!p.dev) fail("This needs a graphics card with Vulkan, and its driver");
    if (window) {
        if (!SDL_ClaimWindowForGPUDevice(p.dev, window)) fail("The window");
        p.window = window;
        p.out = SDL_GetGPUSwapchainTextureFormat(p.dev, window);
    }
    if (!SDL_GPUTextureSupportsFormat(p.dev, p.depthFormat, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) p.depthFormat = SDL_GPU_TEXTUREFORMAT_D24_UNORM;
    if (!SDL_GPUTextureSupportsSampleCount(p.dev, HDR, p.smooth) || !SDL_GPUTextureSupportsSampleCount(p.dev, p.depthFormat, p.smooth)) p.smooth = SDL_GPU_SAMPLECOUNT_1;

    SDL_GPUShader* rv = p.shader(room_vert, true, 0, 1);
    SDL_GPUShader* rf = p.shader(room_frag, false, 6, 1);
    SDL_GPUShader* fv = p.shader(flame_vert, true, 0, 1);
    SDL_GPUShader* ff = p.shader(flame_frag, false, 0, 1);
    SDL_GPUShader* ov = p.shader(over_vert, true, 0, 1);
    SDL_GPUShader* cf = p.shader(copy_frag, false, 1, 1);
    SDL_GPUShader* sf = p.shader(small_frag, false, 1, 1);
    SDL_GPUShader* lf = p.shader(last_frag, false, 5, 1);
    p.lens = room.lens, p.outdoors = room.outdoors, p.polished = room.polished && !room.outdoors;
    if (room.outdoors) {
        SDL_GPUShader* lv = p.shader(land_vert, true, 0, 1);
        SDL_GPUShader* lt = p.shader(land_frag, false, 6, 1);
        SDL_GPUShader* gv = p.shader(grass_vert, true, 1, 1);
        SDL_GPUShader* gf = p.shader(grass_frag, false, 5, 1);
        p.solid = p.pipe(lv, lt, true, Parts::kSolid, HDR);
        p.glass = p.pipe(lv, lt, true, Parts::kOver, HDR);
        p.mirrored = p.pipe(lv, lt, true, Parts::kSolid, HDR, true, true);
        p.grass = p.pipe(gv, gf, true, Parts::kSolid, HDR, false);
        for (SDL_GPUShader* s : {lv, lt, gv, gf}) SDL_ReleaseGPUShader(p.dev, s);
    } else {
        p.solid = p.pipe(rv, rf, true, Parts::kSolid, HDR);
        p.glass = p.pipe(rv, rf, true, Parts::kOver, HDR);
        if (p.polished) p.mirrored = p.pipe(rv, rf, true, Parts::kSolid, HDR, true, true), p.mirroredFlame = p.pipe(fv, ff, true, Parts::kAdd, HDR, true, true);
    }
    p.flame = p.pipe(fv, ff, true, Parts::kAdd, HDR);
    p.small = p.pipe(ov, sf, false, Parts::kSolid, HDR);
    p.last = p.pipe(ov, lf, false, Parts::kSolid, p.out);
    p.over = p.pipe(ov, cf, false, Parts::kOver, p.out);
    p.lastShot = p.pipe(ov, lf, false, Parts::kSolid, PLAIN);
    p.overShot = p.pipe(ov, cf, false, Parts::kOver, PLAIN);
    SDL_GPUShader* hv = p.shader(shadow_vert, true, 0, 1);
    SDL_GPUShader* hf = p.shader(shadow_frag, false, 0, 0);
    p.shadow = p.pipe(hv, hf, true, Parts::kDepth, HDR);
    for (SDL_GPUShader* s : {rv, rf, fv, ff, ov, cf, sf, lf, hv, hf}) SDL_ReleaseGPUShader(p.dev, s);

    SDL_GPUSamplerCreateInfo s{};
    s.min_filter = s.mag_filter = SDL_GPU_FILTER_LINEAR, s.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    s.address_mode_u = s.address_mode_v = s.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    p.plain = SDL_CreateGPUSampler(p.dev, &s);
    s.max_lod = 3, s.enable_anisotropy = true, s.max_anisotropy = 8;   // (smaller, and the patches' borders would run together)
    p.fine = SDL_CreateGPUSampler(p.dev, &s);
    s.max_lod = 1;                                                     // (the cow's skin has a small square for each face)
    p.tiled = SDL_CreateGPUSampler(p.dev, &s);
    s = {};
    s.address_mode_u = s.address_mode_v = s.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    p.point = SDL_CreateGPUSampler(p.dev, &s);
    s.min_filter = s.mag_filter = SDL_GPU_FILTER_LINEAR, s.enable_compare = true, s.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    p.nearer = SDL_CreateGPUSampler(p.dev, &s);
    if (!p.plain || !p.fine || !p.point || !p.nearer) fail("A sampler");

    p.paint = p.texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, atlas.size, atlas.size, 4);
    p.send(atlas.px.data(), Uint32(atlas.px.size() * 4), nullptr, p.paint, atlas.size, atlas.size, true);

    // The model: what is solid, then the glasses; then the dust and the flames.
    std::vector<Point> points;
    std::vector<Uint32> corners;
    p.thingThere.assign(room.things.size(), 1);
    for (int turn = 0; turn < 3; turn++) {
        const bool glass = turn == 2;
        for (const Patch& q : room.patches) {
            if (q.ghost || q.part) continue;
            const int thing = 1 + int(std::find_if(room.things.begin(), room.things.end(), [&](const Thing& t) { return q.name == t.name; }) - room.things.begin()), is = thing > int(room.things.size()) ? 0 : thing;
            if ((q.material == kGlass || q.material == kWater ? 2 : is ? 1 : 0) != turn || q.tri.empty()) continue;
            const Uint32 base = Uint32(points.size());
            V3 low{1e9f, 1e9f, 1e9f}, high = low * -1;
            for (const Vertex& v : q.v) low = {std::min(low.x, v.p.x), std::min(low.y, v.p.y), std::min(low.z, v.p.z)}, high = {std::max(high.x, v.p.x), std::max(high.y, v.p.y), std::max(high.z, v.p.z)};
            // (the left wall and what is on it let the sun in: Through in scene.glsl)
            if (q.material != kSky) p.parts.push_back({Uint32(corners.size()), Uint32(q.tri.size()), (low + high) * 0.5f, length(high - low) / 2, room.outdoors ? q.material != kGround && q.material != kWater && q.material != kFar && q.material != kDome : room.windowsBehind ? q.material != kWax && high.z > room.z0 + 8 : room.windowsAhead ? low.z < room.z1 - 8 : high.x > room.x0 + 8, is});
            if (q.material == kWater) p.water = p.parts.back();
            for (const Vertex& v : q.v) points.push_back({{v.p.x, v.p.y, v.p.z}, {v.n.x * v.shade, v.n.y * v.shade, v.n.z * v.shade}, {v.u, v.v, float(q.material) + std::min(v.sway, 0.99f)}});
            for (uint32_t i : q.tri) corners.push_back(base + i);
        }
        if (turn == 1) p.things = Uint32(corners.size()) - p.solids;
        (glass ? p.glasses : p.solids) = Uint32(corners.size()) - (glass ? p.solids : 0);
    }
    auto square = [&](V3 at, float hw, float hh, float own, int what) {
        const Uint32 base = Uint32(points.size());
        for (int k = 0; k < 4; k++) points.push_back({{at.x, at.y, at.z}, {hw, hh, own}, {k & 1 ? 1.f : -1.f, k & 2 ? 1.f : -1.f, float(what)}});
        for (Uint32 k : {0u, 1u, 2u, 1u, 3u, 2u}) corners.push_back(base + k);
    };
    uint32_t dice = 99;
    auto roll = [&] { dice = dice * 1664525u + 1013904223u; return float(dice >> 8) / 16777216.f; };
    for (int i = 0; i < 420 && !room.outdoors; i++) {
        const V3 at{room.x0 + (room.x1 - room.x0) * roll(), room.floor + 240 * roll(), room.z0 + (room.z1 - room.z0) * roll()};
        const float big = 0.22f + 0.25f * roll();
        square(at, big, big, roll() * 10, 3);
    }
    for (float i = 0; i < 3 && !room.outdoors && room.fire; i++) square({room.hearth.x + (i - 1) * 7, room.floor + 13 + 24, room.hearth.z + std::copysign(i * 5, room.hearthOut)}, 38 - 4 * i, 24, 3 + i * 5, 2);
    for (size_t i = 0; i < room.candles.size(); i++) {
        const Candle& q = room.candles[i];
        if (q.size > 1) { square(q.flame, 2.3f * q.size, 4 * q.size, float(i), 4), square(q.flame, 9 * q.size, 9 * q.size, float(i), 1); continue; }
        square(q.flame, 1.5f, 3.4f, float(i), 0);
        square(q.flame, 17, 17, float(i), 1);
    }
    p.flames = Uint32(corners.size()) - p.solids - p.glasses;
    // What moves comes last, each part by itself.
    for (const Patch& q : room.patches) if (q.part && size_t(q.part) >= p.movers.size()) p.movers.resize(size_t(q.part) + 1);
    for (size_t n = 1; n < p.movers.size(); n++) {
        Parts::Mover& m = p.movers[n];
        m.first = Uint32(corners.size()), m.from = Uint32(points.size());
        for (const Patch& q : room.patches) {
            if (q.part != int(n)) continue;
            const Uint32 base = Uint32(points.size());
            for (const Vertex& v : q.v) points.push_back({{v.p.x, v.p.y, v.p.z}, {v.n.x * v.shade, v.n.y * v.shade, v.n.z * v.shade}, {v.u, v.v, float(q.material)}});
            for (uint32_t i : q.tri) corners.push_back(base + i);
        }
        m.count = Uint32(corners.size()) - m.first, m.rest.assign(points.begin() + m.from, points.end());
        m.measure(m.rest);
    }
    p.points = p.buffer(points.data(), points.size() * sizeof(Point), SDL_GPU_BUFFERUSAGE_VERTEX);
    p.corners = p.buffer(corners.data(), corners.size() * 4, SDL_GPU_BUFFERUSAGE_INDEX);

    Scene& c = p.scene;
    p.candles = std::min(11, int(room.candles.size()));
    for (int i = 0; i < p.candles; i++) {
        const V3 f = room.candles[size_t(i)].flame + room.candles[size_t(i)].out;
        const float s = room.candles[size_t(i)].size, l[4] = {f.x, f.y + 2, f.z, s > 1 ? 1000.f : 300.f}, k = s > 1 ? 1.2f * s : 1, g[4] = {1.5f * k, (s > 1 ? 0.88f : 0.78f) * k, (s > 1 ? 0.42f : 0.30f) * k, 0};
        std::memcpy(c.light[i], l, 16), std::memcpy(c.glow[i], g, 16);
    }
    for (const Lamp& l : room.lamps) {       // (less than 0: it stands still)
        if (p.candles == 11) break;
        const float at[4] = {l.at.x, l.at.y, l.at.z, -l.reach}, g[4] = {l.colour.x, l.colour.y, l.colour.z, 0};
        std::memcpy(c.light[p.candles], at, 16), std::memcpy(c.glow[p.candles++], g, 16);
    }
    if (room.outdoors) {
        const V3 day = unit(room.sun);   // an evening sun, behind thin clouds: where the pictures are lit from
        const float to[4] = {day.x, day.y, day.z, 1}, walls[4] = {room.x0, room.x1, room.floor, 0};
        std::memcpy(c.sun, to, 16), std::memcpy(c.walls, walls, 16);
        for (const Patch& q : room.patches)
            if (q.material == kGround) {   // (the first: near by)
                const Vertex &a = q.v.front(), &b = q.v.back();
                const float x = (b.u - a.u) / (b.p.x - a.p.x), z = (b.v - a.v) / (b.p.z - a.p.z), at[4] = {x, a.u - x * a.p.x, z, a.v - z * a.p.z};
                std::memcpy(c.window[0], at, 16);
                break;
            }
        c.window[1][0] = room.water;
        const float land[4] = {room.floor, room.eye / 136.3f, room.mountains ? 1e6f : room.endless ? 2350.f : 1350.f, room.mountains ? 2e6f : room.endless ? 3150.f : 2150.f};
        std::memcpy(c.light[2], room.flat.data(), 16), std::memcpy(c.light[3], land, 16);
        const auto far = std::find_if(room.patches.begin(), room.patches.end(), [](const Patch& q) { return q.material == kFar; });
        const float mist[4] = {room.mist.colour.x, room.mist.colour.y, room.mist.colour.z, room.mist.thick};
        const float how[4] = {room.mist.over, room.endless ? 1.f : 0.f, far == room.patches.end() ? 0 : far->plain.x, far == room.patches.end() ? 0 : far->plain.z};
        std::memcpy(c.light[4], mist, 16), std::memcpy(c.glow[4], how, 16);
        c.glow[5][0] = room.mist.top;
        p.castAll(room);
        p.manLit = p.texture(SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, 2 * MAN, MAN);
        return;
    }
    const float hearth[4] = {room.hearth.x, room.fire ? room.floor + 40 : room.hearth.y, room.hearth.z + room.hearthOut, 1500};
    std::memcpy(c.light[p.candles], hearth, 16);
    const V3 sun = unit(room.windowsBehind ? V3{0.035f, 0.075f, -1} : room.windowsAhead ? V3{-0.50f, 0.42f, 0.76f} : V3{-0.90f, 0.31f, 0.27f});
    const float to[4] = {sun.x, sun.y, sun.z, room.windowsBehind ? 1.5f : 4.5f}, walls[4] = {room.windowsBehind ? room.z0 : room.windowsAhead ? room.z1 : room.x0, room.windowsAhead || room.windowsBehind ? 1.f : 0.f, room.floor, float(p.candles + 1)};
    std::memcpy(c.sun, to, 16), std::memcpy(c.walls, walls, 16);
    for (size_t i = 0; i < 3; i++) {
        const std::array<float, 4> none{1e6f, 1e6f, 1e6f, 1e6f};
        std::memcpy(c.window[i], i < room.windows.size() ? room.windows[i].data() : none.data(), 16);
    }
    c.glow[1][3] = room.windowsBehind ? 1.f : 0.f, c.glow[2][3] = room.aside;
    p.castAll(room);
}

Gpu::~Gpu() = default;

void Gpu::figure(const std::vector<Farmer::Place>& places, const std::vector<uint32_t>& tri, const Atlas& atlas, Who who) {
    Parts& p = *p_;
    if (who == LYING && !p.outdoors) return;
    Parts::Man& m = p.men[who];
    m.places = &places, m.faces = Uint32(tri.size());
    m.corners = p.buffer(tri.data(), tri.size() * 4, SDL_GPU_BUFFERUSAGE_INDEX);
    SDL_GPUBufferCreateInfo i{};
    i.usage = SDL_GPU_BUFFERUSAGE_VERTEX, i.size = Uint32(places.size() * sizeof(Point));
    m.points = SDL_CreateGPUBuffer(p.dev, &i);
    SDL_GPUTransferBufferCreateInfo t{};
    t.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, t.size = i.size;
    m.up = SDL_CreateGPUTransferBuffer(p.dev, &t);
    if (!m.points || !m.up) fail("A buffer");
    m.paint = p.texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, atlas.size, atlas.size, 4);
    p.send(atlas.px.data(), Uint32(atlas.px.size() * 4), nullptr, m.paint, atlas.size, atlas.size, true);
}

void Gpu::stand(const std::vector<Farmer::Point>& points, V3 at, float yaw, Who who) {
    Parts::Man& m = p_->men[who];
    if (!m.places || (!points.empty() && points.size() != m.places->size())) return;
    m.at = at, m.yaw = yaw;
    m.now.resize(points.size());
    for (size_t i = 0; i < points.size(); i++) {
        const Farmer::Point& q = points[i];
        m.now[i] = {{q.p.x, q.p.y, q.p.z}, {q.n.x, q.n.y, q.n.z}, {(*m.places)[i].u, (*m.places)[i].v, float(kBody)}};
    }
    if (who != LYING) return;
    if (!points.empty()) {
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(p_->dev);
        if (!cmd) fail("Drawing");
        p_->upload(cmd, m);
        SDL_SubmitGPUCommandBuffer(cmd);
    }
    p_->castSun();
}

void Gpu::fire(const std::vector<Flare>& all, const std::vector<Glow>& lights) {
    Parts& p = *p_;
    Parts::Man& m = p.flying;
    const size_t many = std::min(all.size(), size_t(Parts::FLARES));
    if (many && !m.points) {
        std::vector<Uint32> corners;
        for (Uint32 i = 0; i < Uint32(Parts::FLARES); i++) for (Uint32 k : {0u, 1u, 2u, 1u, 3u, 2u}) corners.push_back(i * 4 + k);
        m.corners = p.buffer(corners.data(), corners.size() * 4, SDL_GPU_BUFFERUSAGE_INDEX);
        SDL_GPUBufferCreateInfo i{};
        i.usage = SDL_GPU_BUFFERUSAGE_VERTEX, i.size = Uint32(size_t(Parts::FLARES) * 4 * sizeof(Point));
        m.points = SDL_CreateGPUBuffer(p.dev, &i);
        SDL_GPUTransferBufferCreateInfo t{};
        t.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, t.size = i.size;
        m.up = SDL_CreateGPUTransferBuffer(p.dev, &t);
        if (!m.points || !m.up) fail("A buffer");
    }
    m.now.clear();
    for (size_t i = 0; i < many; i++) {
        const Flare& f = all[i];
        const float own = float(f.own % 64) + std::clamp(f.bright, 0.f, 0.999f);
        for (int k = 0; k < 4; k++) {
            const bool own4 = f.kind == Flare::BLADE || f.kind == Flare::TRAIL;
            const V3 at = own4 ? f.corner[k] : f.at;
            const float x = own4 ? k & 1 ? f.to : f.from : k & 1 ? 1.f : -1.f, y = own4 ? k & 2 ? f.high : f.wide : k & 2 ? 1.f : -1.f;
            m.now.push_back({{at.x, at.y, at.z}, {f.wide, f.high, own}, {x, y, float(f.kind)}});
        }
    }
    for (size_t i = 0; i < 4; i++) {
        const bool there = i < lights.size();
        const float at[4] = {there ? lights[i].at.x : 0, there ? lights[i].at.y : 0, there ? lights[i].at.z : 0, there ? lights[i].reach : 0};
        const float c[4] = {there ? lights[i].colour.x : 0, there ? lights[i].colour.y : 0, there ? lights[i].colour.z : 0, 0};
        std::memcpy(p.scene.spark[i], at, 16), std::memcpy(p.scene.ember[i], c, 16);
    }
}

void Gpu::original(const Picture& q) {
    std::vector<uint32_t> px(q.px.size());
    for (size_t i = 0; i < px.size(); i++) px[i] = 0xFF000000u | (q.px[i] & 0xFF00) | (q.px[i] >> 16 & 255) | (q.px[i] & 255) << 16;
    p_->show(p_->was, p_->wasW, p_->wasH, px.data(), q.w, q.h);
}

void Gpu::text(const SDL_Surface* s) {
    Parts& p = *p_;
    if (s) p.show(p.words, p.wordsW, p.wordsH, static_cast<const uint32_t*>(s->pixels), s->w, s->h);
    else if (p.words) SDL_ReleaseGPUTexture(p.dev, p.words), p.words = nullptr;
}

void Gpu::caption(const SDL_Surface* s) {
    Parts& p = *p_;
    if (s) p.show(p.said, p.saidW, p.saidH, static_cast<const uint32_t*>(s->pixels), s->w, s->h);
    else if (p.said) SDL_ReleaseGPUTexture(p.dev, p.said), p.said = nullptr;
}

void Gpu::carry(const SDL_Surface* s) {
    Parts& p = *p_;
    if (s) p.show(p.carried, p.carriedW, p.carriedH, static_cast<const uint32_t*>(s->pixels), s->w, s->h);
    else if (p.carried) SDL_ReleaseGPUTexture(p.dev, p.carried), p.carried = nullptr;
}

void Gpu::bars(const SDL_Surface* s) {
    Parts& p = *p_;
    if (s) p.show(p.barred, p.barredW, p.barredH, static_cast<const uint32_t*>(s->pixels), s->w, s->h);
    else if (p.barred) SDL_ReleaseGPUTexture(p.dev, p.barred), p.barred = nullptr;
}

void Gpu::things(int n, bool there) {
    Parts& p = *p_;
    if (n < 0 || size_t(n) >= p.thingThere.size() || p.thingThere[size_t(n)] == char(there)) return;
    p.thingThere[size_t(n)] = there;
    if (std::none_of(p.parts.begin(), p.parts.end(), [&](const Parts::Part& q) { return q.thing == n + 1; })) return;
    if (p.lampsStill) { std::fill(std::begin(p.stale), std::end(p.stale), true), p.sunStale = true; return; }
    if (!p.outdoors) p.castLamps();
    p.castSun();
}

Pose Gpu::turned(V3 about, V3 axis, float angle, V3 moved) {
    const float c = std::cos(angle), s = std::sin(angle);
    auto turn = [&](V3 v) { return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1 - c)); };
    return {turn({1, 0, 0}), turn({0, 1, 0}), turn({0, 0, 1}), about - turn(about) + moved};
}

void Gpu::part(int n, bool there, const Pose& o) {
    Parts& p = *p_;
    if (n < 1 || size_t(n) >= p.movers.size() || !p.movers[size_t(n)].count) return;
    Parts::Mover& m = p.movers[size_t(n)];
    auto touch = [&] {       // the lights near by have to look again
        for (int i = 0; i < int(p.scene.walls[3]); i++)
            if (length(m.mid - V3{p.scene.light[i][0], p.scene.light[i][1], p.scene.light[i][2]}) < std::fabs(p.scene.light[i][3]) + m.r) p.stale[i] = true;
        p.sunStale = true;
    };
    touch(), m.there = there;
    if (!there) return;
    std::vector<Point> now = m.rest;
    for (Point& q : now) {
        const V3 a = o.at + o.x * q.p[0] + o.y * q.p[1] + o.z * q.p[2], b = o.x * q.n[0] + o.y * q.n[1] + o.z * q.n[2];
        q.p[0] = a.x, q.p[1] = a.y, q.p[2] = a.z, q.n[0] = b.x, q.n[1] = b.y, q.n[2] = b.z;
    }
    m.measure(now);
    p.send(now.data(), Uint32(now.size() * sizeof(Point)), p.points, nullptr, 0, 0, false, int(m.from * sizeof(Point)));
    touch();
}

void Gpu::mouth(const Farmer::Mouth& m, int n) {
    Parts& p = *p_;
    if (!p.men[0].paint || n < 0 || size_t(n) >= m.px.size()) return;
    p.send(m.px[size_t(n)].data(), Uint32(m.px[size_t(n)].size() * 4), nullptr, p.men[0].paint, m.w, m.h, true, m.x, m.y);
}

void Gpu::draw(const Look& look) {
    Parts& p = *p_;
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(p.dev);
    if (!cmd) fail("Drawing");
    SDL_GPUTexture* to = nullptr;
    Uint32 w = 0, h = 0;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, p.window, &to, &w, &h)) fail("The window");
    if (to && w && h) p.render(cmd, look, to, int(w), int(h), false);
    SDL_SubmitGPUCommandBuffer(cmd);
    if (!to) SDL_Delay(20);   // (it is minimised)
}

SDL_Surface* Gpu::shot(const Look& look, int w, int h) {
    Parts& p = *p_;
    SDL_GPUTexture* to = p.texture(PLAIN, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, w, h);
    SDL_GPUTransferBufferCreateInfo i{};
    i.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, i.size = Uint32(w * h * 4);
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(p.dev, &i);
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(p.dev);
    if (!tb || !cmd) fail("A picture");
    p.render(cmd, look, to, w, h, true);
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion r{};
    r.texture = to, r.w = Uint32(w), r.h = Uint32(h), r.d = 1;
    SDL_GPUTextureTransferInfo l{};
    l.transfer_buffer = tb, l.pixels_per_row = Uint32(w), l.rows_per_layer = Uint32(h);
    SDL_DownloadFromGPUTexture(pass, &r, &l);
    SDL_EndGPUCopyPass(pass);
    SDL_GPUFence* done = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (done) SDL_WaitForGPUFences(p.dev, true, &done, 1), SDL_ReleaseGPUFence(p.dev, done);
    SDL_Surface* s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (const void* px = s ? SDL_MapGPUTransferBuffer(p.dev, tb, false) : nullptr) {
        for (int y = 0; y < h; y++) std::memcpy(static_cast<Uint8*>(s->pixels) + y * s->pitch, static_cast<const Uint8*>(px) + y * w * 4, size_t(w) * 4);
        SDL_UnmapGPUTransferBuffer(p.dev, tb);
    }
    SDL_ReleaseGPUTransferBuffer(p.dev, tb);
    SDL_ReleaseGPUTexture(p.dev, to);
    return s;
}

const char* Gpu::card() const {
    const char* n = SDL_GetStringProperty(SDL_GetGPUDeviceProperties(p_->dev), SDL_PROP_GPU_DEVICE_NAME_STRING, nullptr);
    return n ? n : SDL_GetGPUDeviceDriver(p_->dev);
}
