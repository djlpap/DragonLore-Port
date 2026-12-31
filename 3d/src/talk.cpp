#include "talk.h"
#include "combat.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

Voice::Voice() {
    if (!SDL_WasInit(SDL_INIT_AUDIO)) return;
    const SDL_AudioSpec as{SDL_AUDIO_U8, 1, 22222};
    out_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &as, nullptr, nullptr);
    if (out_) SDL_ResumeAudioStreamDevice(out_);
}
Voice::~Voice() { if (out_) SDL_DestroyAudioStream(out_); }
void Voice::play(const dl::Pcm& p) {
    if (!out_) return;
    const SDL_AudioSpec as{SDL_AUDIO_U8, 1, p.rate};
    SDL_ClearAudioStream(out_);
    SDL_SetAudioStreamFormat(out_, &as, nullptr);
    SDL_PutAudioStreamData(out_, p.samples.data(), int(p.samples.size()));
    SDL_FlushAudioStream(out_);
}
void Voice::stop() { if (out_) SDL_ClearAudioStream(out_); }
void Voice::gain(float g) { if (out_) SDL_SetAudioStreamGain(out_, g); }

Growls::Growls(const dl::Resources& res, const dl::World& world, int type) {
    if (type < 1 || size_t(type) > world.typeSounds.size() || size_t(type) > world.monsterTypes.size()) return;
    const std::string name = world.monsterTypes[size_t(type - 1)].substr(0, 4) + ".SND";
    auto b = res.tryLoad("SD\\" + name);
    if (!b) b = res.tryLoad(name);
    if (!b) return;
    try {
        for (const dl::Bytes& v : dl::readSoundBank(*b)) {
            sounds_.emplace_back();
            try { sounds_.back() = dl::decodeVoc(v); } catch (const std::exception&) {}
        }
    } catch (const std::exception&) { sounds_.clear(); }
    for (const auto& anim : world.typeSounds[size_t(type - 1)].anims) {
        cues_.emplace_back();
        for (const auto& c : anim) if (!c.sounds.empty()) cues_.back().push_back({c.frame, c.sounds[0]});
    }
}
void Growls::step(double seconds, int anim, float gain, float rest, int frames) {
    if (anim != anim_) anim_ = anim, clock_ = rest_ = 0, frame_ = -1;
    at_ += seconds;
    seconds = std::min(seconds, 0.1);             // (held up: go on from there, don't hurry after it)
    voice_.gain(gain);
    if (rest_ > 0) rest_ -= seconds;
    else clock_ += seconds;
    if (clock_ * 25 >= frames) {
        clock_ = 0, frame_ = -1;
        dice_ = dice_ * 1103515245u + 12345u;
        rest_ = double(rest) * (0.35 + 0.65 * double(dice_ >> 16 & 1023) / 1023);
    }
    const int frame = rest_ > 0 ? -1 : int(clock_ * 25);
    if (anim >= 1 && size_t(anim) <= cues_.size())
        while (frame_ < frame) {
            frame_++;
            for (const auto& [at, sound] : cues_[size_t(anim - 1)]) {
                if (at != frame_ || sound < 1 || size_t(sound) > sounds_.size() || sounds_[size_t(sound - 1)].samples.empty()) continue;
                now_ = sound, at_ = 0;
                voice_.play(sounds_[size_t(sound - 1)]);
            }
        }
    float sum = 0;
    if (now_) {
        const dl::Pcm& p = sounds_[size_t(now_ - 1)];
        const size_t from = size_t(at_ * p.rate), n = size_t(p.rate / 30);
        for (size_t i = from; i < from + n && i < p.samples.size(); i++) sum += float((p.samples[i] - 128) * (p.samples[i] - 128));
        sum = n ? std::sqrt(sum / float(n)) / 60 : 0;
    }
    loud_ = std::min(1.f, sum);
}

Story::Story(const dl::Resources& res) : res_(res) {
    try { world_ = dl::World::load(res); } catch (const std::exception& e) { std::fprintf(stderr, "Nobody will talk: %s\n", e.what()), world_ = dl::World(); }
    if (!world_.objects.empty()) new_ = dl::SaveGame::newGame(res);
    for (const dl::Bytes& m : world_.monsters) whole_.push_back(m.size() > 0x11 ? m[0x11] : uint8_t(0));
    for (dl::Bytes* b : {&new_.mon, &new_.arm, &new_.inv}) if (b->size() < 2) b->assign(2, 0);     // (a file that isn't here: a table with nothing in it)
    if (const auto b = res.tryLoad("FONT.SPR"))
        try { font_ = std::make_unique<dl::SpriteBank>(dl::Span(*b)); } catch (const std::exception&) {}
}
Story::~Story() { stop(); }

dl::Bytes Story::saved() const {
    if (world_.objects.empty()) return {};
    dl::SaveGame s = new_;
    world_.storeInto(s);
    return s.serialize();
}
bool Story::restore(const dl::Bytes& b) {
    try {
        // As many of everything as a new game has here?
        const dl::SaveGame s = dl::SaveGame::parse(b), n = dl::SaveGame::parse(new_.serialize());
        if (world_.objects.empty() || s.objects.size() != n.objects.size() || s.globals.size() != n.globals.size() || s.mon.size() != n.mon.size() || s.doors.size() != n.doors.size()
            || s.blocks.size() != n.blocks.size() || s.videos.size() != n.videos.size()) return false;
        world_.applySave(s);
        return true;
    } catch (const std::exception&) { return false; }
}

bool Story::can(int location) const {
    return location >= 1 && size_t(location) <= world_.monsters.size() && !world_.dialogue.empty() && world_.monsterType(location) && world_.monsterClickScript(location);
}

bool Story::lies(int n) const { return world_.objectState(n) == 3; }
bool Story::locked(int location, int door) const {
    dl::Door d;
    return world_.door(location, door, d) && d.state;
}
SDL_Surface* Story::icon(int n) const {
    const auto b = res_.tryLoad("CURSOR.BIN");
    if (!b || n < 1) return nullptr;
    try {
        const std::vector<dl::SpriteBank> all = dl::SpriteBank::loadCollection(*b);
        if (size_t(n) > all.size() || !all[size_t(n - 1)].size()) return nullptr;
        const dl::SpriteBank& bank = all[size_t(n - 1)];
        if (bank[0].w < 1 || bank[0].h < 1) return nullptr;
        const dl::Sprite& s = bank[0];
        constexpr int MORE = 4;
        SDL_Surface* out = SDL_CreateSurface(s.w * MORE, s.h * MORE, SDL_PIXELFORMAT_RGBA32);
        if (!out) return nullptr;
        for (int y = 0; y < s.h * MORE; y++)
            for (int x = 0; x < s.w * MORE; x++) {
                const uint8_t v = s.pixels[size_t(y / MORE * s.w + x / MORE)], *c = &bank.palette().rgb[size_t(v) * 3];
                reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(out->pixels) + y * out->pitch)[x] = v ? 0xFF000000u | uint32_t(c[2]) << 16 | uint32_t(c[1]) << 8 | c[0] : 0;
            }
        return out;
    } catch (const std::exception&) { return nullptr; }
}

void Story::next() {
    const int most = int(world_.objects.size()), from = held();
    int n = from + 1;
    while (n <= most && (!has(n) || arms(n))) n++;
    if (from) world_.stow();
    if (n <= most && !held()) world_.hold(n);
}

std::string Story::name(int n) const {
    const std::string s = world_.itemName(n);
    return !s.empty() ? s : n == 3 ? "The rope" : n == 18 ? "The old key" : n == 20 ? "The bone" : n == 21 ? "The bowl" : n == 31 ? "The ring" : n == 41 ? "The whistle" : n == PAGE ? "A page of the Spell Book" : "Something";
}

bool Story::barred() const {
    return world_.invScripts.size() > 65 && world_.invScripts[65] && !world_.invScripts2.empty() && world_.objectState(41) >= 0 && size_t(65) <= world_.monsters.size() && world_.monsterType(65) && locked(65, 1);
}
void Story::whistle() {
    if (!barred() || !has(41)) return;
    ready(41);
    world_.location = 65;
    dl::runScript(world_.invScripts2, world_.invScripts[65], world_);     // (its film is what one sees here anyhow)
}

dl::Pcm Story::sound(const std::string& name) const {
    auto b = res_.tryLoad("SD\\" + name);
    if (!b) b = res_.tryLoad(name);
    try { if (b) return dl::decodeVoc(*b); } catch (const std::exception&) {}
    return {};
}

// The places' numbers in the game: the road 65, the pasture 51, the kennel 66 (its door 2 leads to the pasture).
bool Story::canLead() const {
    return world_.objectState(3) > 0 && world_.globals.size() > COW && world_.videoScript(65, 1) && world_.videoScript(51, 1) && world_.doorScript(66, 2) && world_.doorScript(51, 1)
        && !world_.videoScripts.empty() && !world_.doorScripts.empty();
}
bool Story::fits() {
    if (locked(HALL, 1) && has(RING)) ready(RING), run(world_.doorScripts, HALL, world_.doorScript(HALL, 1));
    return !sealed();
}
bool Story::touch() {
    const int n = world_.objects.empty() ? 0 : world_.videoScript(CRYPT, 1);
    if (n < 1) return false;
    world_.location = CRYPT;
    hear(dl::runScript(world_.videoScripts, n, world_));
    return talking();
}

void Story::run(const std::vector<dl::Script>& scripts, int location, int number) {
    if (world_.objects.empty() || number < 1) return;
    world_.location = location;
    dl::runScript(scripts, number, world_);       // (its films are what one sees here anyhow)
}
void Story::lead() { if (canLead()) run(world_.videoScripts, 65, world_.videoScript(65, 1)); }
void Story::tie() { if (canLead()) run(world_.videoScripts, 51, world_.videoScript(51, 1)); }
void Story::toPasture() { if (canLead() && cow() == 1) run(world_.doorScripts, 66, world_.doorScript(66, 2)); }
void Story::fromPasture() { if (canLead() && cow() == 2) run(world_.doorScripts, 51, world_.doorScript(51, 1)); }

bool Story::open(int door) {
    if (const int key = door == 2 ? OLD_KEY : KEY; has(key)) ready(key), run(world_.doorScripts, DEEP, world_.doorScript(DEEP, door));
    return !locked(DEEP, door);
}
bool Story::sprung() const {
    const dl::Bytes* b = world_.record(world_.blocks, DEEP, 1);
    return b && !b->empty() && !(*b)[0];
}
bool Story::press() {
    if (sprung()) return false;
    run(world_.doorScripts, DEEP, world_.doorScript(DEEP, 1));
    return sprung();
}
bool Story::roused() {
    const bool was = world_.requestAttack;
    world_.requestAttack = false;
    return was;
}

// ---------------------------------------------------------------- fighting

float Story::life(int l) const {
    return l < 1 || size_t(l) > whole_.size() || size_t(l) > world_.monsters.size() || !whole_[size_t(l - 1)] ? 0.f : float(world_.monsters[size_t(l - 1)][0x11]) / float(whole_[size_t(l - 1)]);
}
void Story::stowAway() {
    if (world_.held) world_.stow();
    if (world_.held) return;                 // (no room: it stays in the hand)
    if (world_.weapon) world_.takeOff(0), world_.stow();
}
bool Story::arms(int n) const {
    return n >= 1 && size_t(n) <= world_.objectDetails.size() && world_.objectDetails[size_t(n - 1)].size() > 0x20 && world_.objectDetails[size_t(n - 1)][0x1c] == 8 && dl::rd16(&world_.objectDetails[size_t(n - 1)][0x1f]) > 0;
}
int Story::another() {
    const int from = world_.weapon, most = int(world_.objects.size());
    stowAway();
    if (world_.held) return world_.weapon;
    for (int n = from + 1; n <= most; n++)
        if (world_.objectState(n) == 1 && arms(n)) {
            world_.hold(n), world_.equipHeld();
            break;
        }
    return world_.weapon;
}
int Story::put(int n) {
    if (n < 1 || size_t(n) > world_.objects.size() || size_t(n) > world_.objectDetails.size()) return 0;
    const bool blade = arms(n);
    if (blade) stowAway();
    else if (world_.held) world_.stow();
    if (world_.held) { const int was = world_.held; world_.held = 0, world_.hold(n), world_.stow(), world_.held = was; return 0; }
    world_.hold(n);
    if (blade) world_.equipHeld();
    else for (int slot : {1, 4}) if (world_.held) world_.wear(slot);
    if (!world_.held) return 1;
    world_.stow();
    return 0;
}
int Story::strike(int l, bool open) {
    dl::Foe f = dl::Foe::of(world_, l);
    if (f.life <= 0 || !world_.weapon || !(open || dl::playerHits(world_.rng, world_, f))) return 0;
    const int d = dl::playerDamage(world_.rng, world_);
    f.life -= d, f.store(world_, l);
    return d;
}
int Story::struck(int l) {
    const dl::Foe f = dl::Foe::of(world_, l);
    if (f.life <= 0 || !dl::foeHits(world_.rng, world_, f)) return -1;
    const int d = dl::foeDamage(world_.rng, world_, f, l);
    world_.life = std::max(0, world_.life - d);
    return d;
}
void Story::again(int l) {
    world_.life = world_.maxLife;
    if (l >= 1 && size_t(l) <= whole_.size() && size_t(l) <= world_.monsters.size()) world_.monsters[size_t(l - 1)][0x11] = whole_[size_t(l - 1)];
}
void Story::slain(int l) {
    if (l < 1 || size_t(l) > world_.monsters.size() || world_.monsters[size_t(l - 1)].size() < 0x2b) return;
    world_.monsters[size_t(l - 1)][0x11] = 0;
    run(world_.deadScripts, l, dl::rd16(&world_.monsters[size_t(l - 1)][0x29]));
}
std::vector<int> Story::carried(int l) const {
    std::vector<int> o;
    if (l >= 1 && size_t(l) <= world_.monsters.size() && world_.monsters[size_t(l - 1)].size() >= 0x23)
        for (int k = 0x1f; k < 0x23; k++) if (const int n = world_.monsters[size_t(l - 1)][size_t(k)]; n && (world_.objectState(n) == 4 || (world_.objectState(n) == 2 && !has(n) && world_.weapon != n && !wears(n)))) o.push_back(n);
    return o;
}

std::vector<int> Story::search(int l) {
    std::vector<int> o = carried(l);
    std::stable_partition(o.begin(), o.end(), [&](int n) { return !arms(n); });     // (the weapon last: it stays in the hand)
    for (int n : o) {
        put(n);
        for (size_t k = 0x1f; k < 0x23; k++) if (world_.monsters[size_t(l - 1)][k] == n) world_.monsters[size_t(l - 1)][k] = 0;
    }
    return o;
}

std::unique_ptr<Growls> Story::growls(int location) const {
    return std::make_unique<Growls>(res_, world_, location >= 1 && size_t(location) <= world_.monsters.size() ? world_.monsterType(location) : 0);
}

void Story::begin(int location) {
    if (!can(location)) return;
    world_.location = location;
    hear(dl::runScript(world_.clickScripts, world_.monsterClickScript(location), world_));
}
void Story::hear(const dl::ScriptResult& r) {
    const bool idle = lines_.empty();
    for (const auto& e : r.events)
        if (e.kind == 'S') lines_.push_back({e.a, e.b});
    if (idle && !lines_.empty()) start();
}
void Story::say(int who, int line) {
    stop(), lines_.push_back({who, line}), start();
}
void Story::skip() {
    if (lines_.empty()) return;
    lines_.pop_front();
    start();
}
void Story::stop() {
    lines_.clear();
    start();
}

void Story::start() {
    voice_.stop();
    lips_ = {}, levels_.clear(), at_ = length_ = 0, next_ = 0, counter_ = 0, picture_ = -1, loud_ = 0, closed_ = true;
    if (lines_.empty()) return;
    const Line l = lines_.front();
    if (l.who < 1 || size_t(l.who) > world_.dialogue.size() || l.line < 1 || size_t(l.line) > world_.dialogue[size_t(l.who - 1)].size()) {
        lines_.pop_front(), start();
        return;
    }
    const dl::DialogueLine& d = world_.dialogue[size_t(l.who - 1)][size_t(l.line - 1)];
    length_ = 1.5 + 0.06 * double(d.text.size());      // (time to read it, if there is no voice)
    if (const auto b = res_.tryLoad(world_.voiceFile(d.voice, ".PLS")))
        try { lips_ = dl::readLipSync(*b); } catch (const std::exception&) {}
    if (const auto b = res_.tryLoad(world_.voiceFile(d.voice)))
        try {
            const dl::Pcm pcm = dl::decodeVoc(*b);
            if (pcm.rate <= 0 || pcm.samples.empty()) return;
            length_ = double(pcm.samples.size()) / pcm.rate + 0.25;
            const size_t each = size_t(std::max(1, pcm.rate / 60));
            for (size_t i = 0; i < pcm.samples.size(); i += each) {
                float sum = 0, n = 0;
                for (size_t k = i; k < std::min(i + each, pcm.samples.size()); k++) sum += float((pcm.samples[k] - 128) * (pcm.samples[k] - 128)), n++;
                levels_.push_back(std::sqrt(sum / n));
            }
            // As loud as this voice mostly is when it is loud: 1.
            std::vector<float> all = levels_;
            std::nth_element(all.begin(), all.begin() + std::ptrdiff_t(all.size() * 9 / 10), all.end());
            const float top = std::max(4.f, all[all.size() * 9 / 10]);
            for (float& v : levels_) v = std::min(1.2f, v / top);
            voice_.play(pcm);
        } catch (const std::exception& e) { std::fprintf(stderr, "A voice: %s\n", e.what()); }
}

void Story::step(double seconds, float gain) {
    if (lines_.empty()) return;
    at_ += seconds;
    voice_.gain(std::clamp(gain, 0.f, 1.f));
    const size_t level = size_t(at_ * 60);
    const float now = level < levels_.size() ? levels_[level] : 0;
    loud_ += (now - loud_) * float(1 - std::exp(-seconds * (now > loud_ ? 40 : 16)));
    const Line l = lines_.front();
    const double each = double(200 / (lips_.fps ? std::max(1, int(lips_.fps)) : 15)) / 200;     // (the game's clock has whole ticks)
    while (next_ < lips_.frames.size() && double(next_) * each <= at_) {
        const auto [mouth, variant] = lips_.frames[next_++];
        if (mouth) closed_ = mouth == 2;
        if (size_t(l.who) <= world_.heads.size())
            if (const int f = dl::lipFrame(world_.heads[size_t(l.who - 1)], uint32_t(mouth) | uint32_t(variant) << 8, counter_); f >= 0) picture_ = f;
    }
    if (at_ >= length_) skip();
}

std::string Story::words() const {
    if (lines_.empty()) return "";
    const Line l = lines_.front();
    return world_.dialogue[size_t(l.who - 1)][size_t(l.line - 1)].text;
}

SDL_Surface* Story::write(const std::string& text, bool bright) const {
    constexpr int MORE = 4, WIDE = 300;
    auto glyph = [&](char c) -> const dl::Sprite* {      // as the game picks them (0x1638c)
        const uint8_t u = uint8_t(c);
        const size_t g = u == 0xE1 ? 0x87 : u == 0xA8 ? 0x88 : u == 0xAD ? 0x89 : u >= 0x20 ? size_t(u - 0x20) : 0;
        return font_ && g < font_->size() ? &(*font_)[g] : nullptr;
    };
    auto width = [&](const std::string& t) {
        int w = 0;
        for (char c : t) if (const dl::Sprite* s = glyph(c)) w += s->w; else if (!font_) w += 8;
        return w;
    };
    std::vector<std::string> rows{""};
    for (size_t i = 0; i < text.size();) {
        const size_t to = std::min(text.find(' ', i), text.size());
        const std::string word = text.substr(i, to - i);
        i = to + 1;
        if (word.empty()) continue;
        const std::string both = rows.back().empty() ? word : rows.back() + " " + word;
        if (!rows.back().empty() && width(both) > WIDE) rows.push_back(word);
        else rows.back() = both;
    }
    int wide = 0;
    for (const std::string& r : rows) wide = std::max(wide, width(r));
    const int w = wide + 12, h = int(rows.size()) * 12 + 8;
    std::vector<uint32_t> px(size_t(w * h), 0x78000000u);          // (a dark ground, to be read before anything)
    const uint32_t ink = bright ? 0xFF3CE6FFu : 0xFFAAD7EBu;       // yellow, as the game has it; what the program says in its own colour
    for (size_t r = 0; r < rows.size(); r++) {
        int x = (w - width(rows[r])) / 2;
        const int y = 4 + int(r) * 12;
        for (char c : rows[r])
            if (const dl::Sprite* s = glyph(c)) {
                for (int j = 0; j < s->h; j++)
                    for (int i = 0; i < s->w; i++)
                        if (const uint8_t v = s->pixels[size_t(j * s->w + i)]; v && x + i < w && y + j < h) px[size_t((y + j) * w + x + i)] = v == 1 ? 0xFF000000u : ink;
                x += s->w;
            }
    }
    SDL_Surface* out = SDL_CreateSurface(w * MORE, h * MORE, SDL_PIXELFORMAT_RGBA32);
    if (!out) return nullptr;
    for (int y = 0; y < h * MORE; y++)
        for (int x = 0; x < w * MORE; x++) reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(out->pixels) + y * out->pitch)[x] = px[size_t(y / MORE * w + x / MORE)];
    if (!font_)      // (the game's letters aren't there)
        if (SDL_Renderer* r = SDL_CreateSoftwareRenderer(out)) {
            SDL_SetRenderDrawColor(r, 255, 230, 60, 255);
            SDL_SetRenderScale(r, MORE, MORE);
            for (size_t i = 0; i < rows.size(); i++) SDL_RenderDebugText(r, float(w - width(rows[i])) / 2, 6 + 12 * float(i), rows[i].c_str());
            SDL_RenderPresent(r), SDL_DestroyRenderer(r);
        }
    return out;
}
