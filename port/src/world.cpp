#include "world.h"
#include "save.h"
#include "script.h"
#include <algorithm>
#include <cstring>

namespace dl {

StateTable readStateTable(Span s, size_t recSize) {
    StateTable t;
    unsigned n = s.u16(0);
    size_t p = 2;
    for (unsigned i = 0; i < n; i++) {
        unsigned k = s.u16(p);
        p += 2 + 2 * size_t(k);
        std::vector<Bytes> recs;
        for (unsigned j = 0; j < k; j++, p += recSize) {
            Span r = s.sub(p, recSize);
            recs.emplace_back(r.p, r.p + r.n);
        }
        t.push_back(std::move(recs));
    }
    return t;
}

static std::string name13(Span s, size_t o) {
    Span e = s.sub(o, 13);
    return std::string(reinterpret_cast<const char*>(e.p), strnlen(reinterpret_cast<const char*>(e.p), 13));
}

World World::load(const Resources& res) {
    World w;
    if (auto g = res.tryLoad("TMP.GAM")) {
        // Loader at 0x1bc3b, in order (tools/world.py):
        Span s(*g);
        w.startLocation = s.u16(0);   // 0x1bc5f: variables +0x35 and +0x37
        w.startView = s.u16(2);
        unsigned n = s.u16(4);
        size_t p = 6;
        for (unsigned i = 0; i < n; i++, p += 13) w.locations.push_back(name13(s, p));   // locations
        unsigned m = s.u16(p + 2);
        p += 4;
        for (unsigned i = 0; i < m; i++, p += 13) w.animations.push_back(name13(s, p));  // A4\ animations
        unsigned types = s.u16(p);
        p += 2;
        for (unsigned i = 0; i < types; i++) {
            w.monsterTypes.push_back(name13(s, p + 169 * size_t(i)));
            Span r = s.sub(p + 169 * size_t(i), 169);
            w.monsterTypeRecords.emplace_back(r.p, r.p + r.n);
        }
        p += 169 * size_t(types);                                                         // monster types
        for (unsigned t = 0; t < types; t++) {                                            // 0x22fd4
            World::TypeSounds ts;
            unsigned c = s.u16(p);
            for (unsigned i = 0; i < c; i++) ts.bankEntries.push_back(s.u16(p + 2 + 2 * i));
            p += 2 + 2 * size_t(c);
            for (int list = 0; list < 18; list++) {
                unsigned k = s.u8(p++);
                for (unsigned j = 0; j < k; j++) {
                    World::SoundCue cue;
                    cue.frame = s.u8(p);
                    cue.n = int8_t(s.u8(p + 1));
                    int a = cue.n < 0 ? -cue.n : cue.n;
                    for (int e = 0; e < a; e++) cue.sounds.push_back(s.u8(p + 2 + 3 * size_t(e)));
                    ts.anims[size_t(list)].push_back(cue);
                    p += 2 + 3 * size_t(a);
                }
            }
            w.typeSounds.push_back(std::move(ts));
        }
        unsigned nv = s.u16(p);
        p += 2;
        for (unsigned i = 0; i < nv; i++, p += 13) w.voices.push_back(name13(s, p));     // voices
        unsigned nw = s.u16(p);                                                          // weapons
        p += 2;
        for (unsigned i = 0; i < nw; i++, p += 113) {
            Span r = s.sub(p, 113);
            w.weaponRecords.emplace_back(r.p, r.p + r.n);
            w.weaponNames.push_back(name13(s, p));
        }
        unsigned nh = s.u16(p);
        p += 2;
        for (unsigned i = 0; i < nh; i++, p += 41) {                                     // heads
            Head h;
            h.lip = name13(s, p);
            for (int j = 0; j < 6; j++) {
                h.first[j] = s.u16(p + 0x11 + 4 * size_t(j));
                h.count[j] = s.u16(p + 0x13 + 4 * size_t(j));
            }
            w.heads.push_back(h);
        }
        unsigned ns = s.u16(p);                                                          // spells
        p += 2;
        for (unsigned i = 0; i < ns; i++, p += 23) {
            Spell sp;
            sp.name = name13(s, p);
            sp.first1 = s.u16(p + 13); sp.count1 = s.u16(p + 15);   // 0x17db9: +0xd + 4 * (phase - 1)
            sp.first2 = s.u16(p + 17); sp.count2 = s.u16(p + 19);
            w.spells.push_back(sp);
        }
    }
    if (auto b = res.tryLoad("DRAGENG.BIN")) w.dialogue = parseDialogue(*b);
    if (auto b = res.tryLoad("VARIABLE.POR")) w.doors = readStateTable(*b, 6);
    if (auto b = res.tryLoad("VARIABLE.BLK")) w.blocks = readStateTable(*b, 5);
    if (auto b = res.tryLoad("VARIABLE.VID")) w.videos = readStateTable(*b, 3);
    auto scripts = [&](const char* name, std::vector<Script>& out) {
        if (auto b = res.tryLoad(name)) {
            std::vector<std::string> warn;
            out = parseScripts(*b, &warn);
            for (auto& x : warn) w.scriptWarnings.push_back(std::string(name) + ": " + x);
        }
    };
    scripts("COND.POR", w.doorScripts);
    scripts("COND.BLK", w.blockScripts);
    scripts("COND.VID", w.videoScripts);
    scripts("COND.OBJ", w.objectScripts);
    scripts("CONDCLIC.MON", w.clickScripts);
    scripts("CONDTAPE.MON", w.tapeScripts);
    scripts("CONDHIT.MON", w.hitScripts);
    scripts("CONDDEAD.MON", w.deadScripts);
    scripts("COND.MAN", w.manScripts);
    scripts("COND.ARM", w.armScripts);
    scripts("COND.INV", w.invScripts2);
    if (auto b = res.tryLoad("VARIABLE.INV")) {   // loader 0x2439f: u16 n, n x u16
        Span s(*b);
        unsigned n = s.u16(0);
        for (unsigned i = 0; i < n; i++) w.invScripts.push_back(s.u16(2 + 2 * size_t(i)));
    }
    if (auto b = res.tryLoad("VARIABLE.MAN")) {  // loader 0x244c6: no count; read from offset 2
        Span s(*b);
        for (size_t o = 2; o + 8 <= s.n; o += 8)
            w.spellTable.push_back({int16_t(s.u16(o)), int16_t(s.u16(o + 2)), int16_t(s.u16(o + 4)), int16_t(s.u16(o + 6))});
    }
    if (auto b = res.tryLoad("VARIABLE.ARM")) {  // loader 0x24285: u16 n, n x 4 u16
        Span s(*b);
        unsigned n = s.u16(0);
        for (unsigned i = 0; i < n; i++) {
            Span r = s.sub(2 + 8 * size_t(i), 8);
            w.weapons.push_back({r.u16(0), r.u16(2), r.u16(4), r.u16(6)});
        }
    }
    if (auto b = res.tryLoad("VARIABLE.MON")) {  // loader 0x2414a: 45 bytes each, padded to 131
        Span s(*b);
        unsigned n = s.u16(0);
        for (unsigned i = 0; i < n; i++) {
            Span r = s.sub(2 + 45 * size_t(i), 45);
            Bytes rec(r.p, r.p + r.n);
            rec.resize(131, 0);
            w.monsters.push_back(std::move(rec));
        }
    }
    if (auto b = res.tryLoad("VARIABLE.OBJ")) {
        // u16 n, n x 11-byte states, n x 41-byte details, then 1278 bytes not decoded yet.
        Span s(*b);
        unsigned n = s.u16(0);
        for (unsigned i = 0; i < n; i++) {
            Span r = s.sub(2 + 11 * size_t(i), 11);
            w.objects.emplace_back(r.p, r.p + r.n);
        }
        for (unsigned i = 0; i < n; i++) {
            Span r = s.sub(2 + 11 * size_t(n) + 41 * size_t(i), 41);
            w.objectDetails.emplace_back(r.p, r.p + r.n);
        }
    }
    if (auto b = res.tryLoad("SMALLENG.BIN")) {
        // u16 offset of the strings, then u16-length strings: 4 labels, then items.
        Span s(*b);
        size_t p = s.u16(0);
        std::vector<std::string> strs;
        while (p + 2 <= s.n) {
            unsigned n = s.u16(p);
            if (n == 0 || n > 60 || p + 2 + n > s.n) break;
            strs.emplace_back(reinterpret_cast<const char*>(s.p + p + 2), n);
            p += 2 + n;
        }
        if (strs.size() > 4) w.items.assign(strs.begin() + 4, strs.end());
        for (size_t e = 0; e + 8 <= s.n && e < s.u16(0); e += 8) {
            size_t o = s.u16(e);
            if (o == 0 || o + 2 > s.n) break;
            size_t n = s.u16(o);
            if (o + 2 + n > s.n) break;
            World::UiLabel l;
            l.text.assign(reinterpret_cast<const char*>(s.p + o + 2), n);
            l.x = s.u16(e + 2);
            l.y = s.u16(e + 4);
            w.labels.push_back(l);
        }
    }
    return w;
}

std::string World::locationName(int n) const {
    return n >= 1 && size_t(n) <= locations.size() ? locations[size_t(n - 1)] : std::string();
}

std::string World::kfgName(int n) const {
    std::string v = locationName(n);
    return v.empty() ? v : v.substr(0, v.find('.')) + ".KFG";
}

int World::locationNumber(const std::string& file) const {
    std::string stem = Resources::normalize(file);
    stem = stem.substr(stem.rfind('\\') + 1);
    stem = stem.substr(0, stem.find('.'));
    for (size_t i = 0; i < locations.size(); i++)
        if (Resources::normalize(locations[i]).substr(0, locations[i].find('.')) == stem) return int(i + 1);
    return 0;
}

std::string World::animationFile(int n) const {
    return n >= 1 && size_t(n) <= animations.size() ? "A4\\" + animations[size_t(n - 1)] : std::string();
}

const Bytes* World::record(const StateTable& t, int location, int entry) const {
    if (location < 1 || size_t(location) > t.size()) return nullptr;
    auto& recs = t[size_t(location - 1)];
    if (entry < 1 || size_t(entry) > recs.size()) return nullptr;
    return &recs[size_t(entry - 1)];
}

bool World::door(int location, int number, Door& out) const {
    const Bytes* r = record(doors, location, number);
    if (!r) return false;
    out.state = (*r)[0];
    out.view = (*r)[3];
    out.location = (*r)[4];
    out.animation = (*r)[5];
    return true;
}

}  // namespace dl

namespace dl {

DroppedObject DroppedObject::from(const Bytes& b) {
    DroppedObject o;
    if (b.size() < 16) return o;
    o.used = b[0];
    o.object = b[1];
    o.x = int16_t(rd16(&b[2]));
    o.height = int16_t(rd16(&b[4]));
    o.z = int16_t(rd16(&b[6]));
    o.facing = b[8];
    o.kind = b[9];
    o.w = rd16(&b[0xa]);
    o.h = rd16(&b[0xc]);
    o.vz = int16_t(rd16(&b[0xe]));
    return o;
}

Bytes DroppedObject::bytes() const {
    Bytes b(16, 0);
    auto put = [&](size_t o, int v) { b[o] = uint8_t(v); b[o + 1] = uint8_t(v >> 8); };
    b[0] = uint8_t(used);
    b[1] = uint8_t(object);
    put(2, x); put(4, height); put(6, z);
    b[8] = uint8_t(facing);
    b[9] = uint8_t(kind);
    put(0xa, w); put(0xc, h); put(0xe, vz);
    return b;
}

std::vector<DroppedObject>* World::droppedAt(int l) {
    if (l < 1) return nullptr;
    if (size_t(l) > dropped.size()) dropped.resize(size_t(l));
    return &dropped[size_t(l - 1)];
}

bool World::noDrop(int l, int v) {
    static const int kNoDrop[][2] = {
        {46, 0}, {115, 0}, {118, 0}, {123, 0}, {122, 0}, {121, 0}, {120, 0}, {119, 0}, {118, 0}, {116, 0},
        {114, 0}, {113, 0}, {112, 0}, {109, 0}, {110, 58}, {97, 58}, {98, 0}, {80, 113}, {76, 33}, {101, 0},
        {103, 0}, {2, 33}, {1, 0}, {14, 65}, {15, 73}, {5, 0}, {31, 0}, {6, 0}, {18, 33}, {12, 33},
        {24, 0}, {42, 49}, {44, 0}, {38, 0}, {37, 0}, {39, 0}, {43, 0}, {36, 0}, {79, 0}, {46, 0},
        {64, 0}, {58, 85}, {58, 83}, {58, 82}, {58, 81}, {58, 84}, {58, 86}, {58, 87}, {58, 88}, {100, 0},
        {86, 0}, {84, 0}, {85, 0}, {87, 0}, {88, 0}, {90, 0}, {91, 0}, {92, 0}, {60, 0}, {61, 0},
        {109, 0}, {110, 0}};
    for (auto& e : kNoDrop)
        if (e[0] == l && (e[1] == 0 || e[1] == v)) return true;
    return false;
}

std::string World::itemName(int n) const {
    return n >= 1 && size_t(n) <= items.size() ? items[size_t(n - 1)] : std::string();
}

void World::applySave(const SaveGame& save) {
    doors = save.doors;
    blocks = save.blocks;
    objects = save.objects;
    objectDetails = save.objectDetails;
    std::copy(save.inventory.begin(), save.inventory.end(), inventory.begin());
    weapon = save.weapon();
    weaponValue = save.weaponValue();
    weaponClass = save.weaponClass();
    videos = save.videos;
    globals = save.globals;
    if (save.mon.size() >= 2) {
        unsigned n = rd16(save.mon.data());
        monsters.clear();
        for (unsigned i = 0; i < n && 2 + 131 * size_t(i + 1) <= save.mon.size(); i++)
            monsters.emplace_back(save.mon.begin() + 2 + 131 * long(i), save.mon.begin() + 2 + 131 * long(i + 1));
    }
    location = save.location();
    view = save.view();
    life = rd16(&save.vars[0x23]);
    maxLife = rd16(&save.vars[0x25]);
    skill = rd16(&save.vars[0x2b]);
    maxSkill = rd16(&save.vars[0x2d]);
    mana = rd16(&save.vars[0x27]);
    maxMana = rd16(&save.vars[0x29]);
    magicSkill = rd16(&save.vars[0x2f]);
    maxMagicSkill = rd16(&save.vars[0x31]);
    for (size_t k = 0; k < 5; k++) equipObject[k] = save.vars[0x51 + 3 * k];
    weaponSecondary = rd16(&save.vars[0x45]);
    lastDestroyed = rd16(&save.vars[0x11]);
    for (size_t k = 0; k < 5; k++) equipFrame[k] = rd16(&save.vars[0x52 + 3 * k]);
    balance = rd16(&save.vars[0x33]);
    held = save.vars[0] ? rd16(&save.vars[0x4b]) : 0;  // 0x1cafa2 holding flag, 0x1cafed object
    dropped.assign(std::max<size_t>(124, save.locationLists.size()), {});
    for (size_t l = 0; l < save.locationLists.size(); l++)
        for (auto& e : save.locationLists[l]) dropped[l].push_back(DroppedObject::from(e));
}

static void set16(Bytes& b, size_t o, int v) { b[o] = uint8_t(v); b[o + 1] = uint8_t(v >> 8); }

void World::storeInto(SaveGame& save) const {
    save.doors = doors;
    save.blocks = blocks;
    save.videos = videos;
    save.objects = objects;
    if (!objectDetails.empty()) save.objectDetails = objectDetails;
    save.inventory.assign(inventory.begin(), inventory.end());
    save.globals = globals;
    if (!monsters.empty()) {
        save.mon.clear();
        save.mon.push_back(uint8_t(monsters.size()));
        save.mon.push_back(uint8_t(monsters.size() >> 8));
        for (auto& r : monsters) {
            Bytes x = r;
            x.resize(131, 0);
            save.mon.insert(save.mon.end(), x.begin(), x.end());
        }
    }
    size_t need = 0;
    for (size_t l = 0; l < dropped.size(); l++) if (!dropped[l].empty()) need = l + 1;
    if (save.locationLists.size() < need) save.locationLists.resize(need);
    for (size_t l = 0; l < save.locationLists.size(); l++) {
        save.locationLists[l].clear();
        if (l < dropped.size())
            for (auto& o : dropped[l]) save.locationLists[l].push_back(o.bytes());
    }
    Bytes& v = save.vars;
    v.resize(144, 0);
    v[0] = held ? 1 : 0;                       // holding flag; +0x4b the object (0x1cafed)
    set16(v, 0x4b, held);
    set16(v, 0x23, life);   set16(v, 0x25, maxLife);
    set16(v, 0x27, mana);   set16(v, 0x29, maxMana);
    set16(v, 0x2b, skill);  set16(v, 0x2d, maxSkill);
    set16(v, 0x2f, magicSkill); set16(v, 0x31, maxMagicSkill);
    set16(v, 0x33, balance);
    set16(v, 0x35, location);
    set16(v, 0x3b, view);
    // 0x1cafdf: the character type of the location; the game leaves the last one there
    // when a location has none (a save in such a location shows a stale type).
    if (int type = monsterType(location))
        for (int i = 0; i < 4; i++) v[0x3d + size_t(i)] = uint8_t(uint32_t(type) >> (8 * i));
    for (int i = 0; i < 4; i++) v[0x41 + size_t(i)] = uint8_t(uint32_t(weaponClass) >> (8 * i));  // 0x1cafe3
    v[0x51] = uint8_t(weapon);
    set16(v, 0x45, weaponSecondary);
    set16(v, 0x11, lastDestroyed);
    set16(v, 0x52, weaponValue);
    for (size_t k = 1; k < 5; k++) {
        v[0x51 + 3 * k] = uint8_t(equipObject[k]);
        set16(v, 0x52 + 3 * k, equipFrame[k]);
    }
}

static int recordScript(const Bytes* r) { return r && r->size() >= 3 ? rd16(&(*r)[1]) : 0; }
int World::doorScript(int l, int d) const { return recordScript(record(doors, l, d)); }
int World::blockScript(int l, int e) const { return recordScript(record(blocks, l, e)); }
int World::videoScript(int l, int e) const { return recordScript(record(videos, l, e)); }
int World::objectScript(int n) const {
    return n >= 1 && size_t(n) <= objects.size() ? rd16(&objects[size_t(n - 1)][7]) : 0;
}

void World::hold(int n) {
    if (n < 1 || size_t(n) > objects.size()) return;
    if (objects[size_t(n - 1)][0] == 1)
        for (auto& slot : inventory)
            if (slot == n) slot = 0;
    objects[size_t(n - 1)][0] = 2;
    held = n;
}

std::string World::equipHeld() {
    if (!held || size_t(held) > objectDetails.size()) return "";
    const Bytes& d = objectDetails[size_t(held - 1)];
    if (d[0x1c] != 8) return itemName(held) + " can't be equipped";
    int old = weapon;
    weapon = held;
    weaponValue = rd16(&d[0x1d]);   // the INVE0001.HNM frame of the weapon in hand
    weaponClass = rd16(&d[0x1f]);
    equipFrame[0] = weaponValue;
    equipObject[0] = weapon;
    std::string t = "equipped " + itemName(held);
    held = old;  // both stay in state 2; the previous weapon goes to the cursor
    if (old) t += ", holding " + itemName(old);
    return t;
}

std::string World::wear(int k) {
    if (k == 0) return equipHeld();
    if (!held || k < 1 || k > 4 || size_t(held) > objectDetails.size()) return "";
    const Bytes& d = objectDetails[size_t(held - 1)];
    size_t f = size_t(kWearFlag[k]);
    if (!d[f]) return itemName(held) + " can't be worn there";
    if (equipObject[size_t(k)]) return "you already wear " + itemName(equipObject[size_t(k)]);
    equipObject[size_t(k)] = held;
    equipFrame[size_t(k)] = rd16(&d[f + 1]);
    std::string t = "wearing " + itemName(held);
    held = 0;   // stays in state 2
    return t;
}

std::string World::takeOff(int k) {
    if (held || k < 0 || k > 4) return "";
    if (k == 0) {   // 0x1a499: the weapon back to the cursor
        if (!weapon) return "";
        held = weapon;
        weapon = 0; weaponValue = 0; weaponClass = 0;
        equipObject[0] = 0; equipFrame[0] = 0;
        return "holding " + itemName(held);
    }
    if (!equipObject[size_t(k)]) return "";
    held = equipObject[size_t(k)];
    equipObject[size_t(k)] = 0;
    equipFrame[size_t(k)] = 0;
    return "holding " + itemName(held);
}

std::string World::stow() {
    if (!held) return "";
    for (auto& slot : inventory)
        if (slot == 0) {
            slot = uint8_t(held);
            objects[size_t(held - 1)][0] = 1;
            std::string t = "put " + itemName(held) + " in the satchel";
            held = 0;
            return t;
        }
    return "the satchel is full";
}

int World::objectState(int n) const {
    return n >= 1 && size_t(n) <= objects.size() ? objects[size_t(n - 1)][0] : -1;
}

std::string World::take(int n) {
    if (objectState(n) != 3) return "nothing to take";
    std::string name = itemName(n);
    const Bytes* d = size_t(n) <= objectDetails.size() ? &objectDetails[size_t(n - 1)] : nullptr;
    if (d && (*d)[0x1c] == 8) {  // can be equipped (0x1a409)
        objects[size_t(n - 1)][0] = 2;
        weapon = n;
        weaponValue = rd16(&(*d)[0x1d]);
        weaponClass = rd16(&(*d)[0x1f]);
        return "equipped " + name;
    }
    for (auto& slot : inventory)
        if (slot == 0) {
            slot = uint8_t(n);
            objects[size_t(n - 1)][0] = 1;
            return "took " + name;
        }
    return "the satchel is full";
}

}  // namespace dl

namespace dl {

std::string World::voiceFile(int n, const char* ext) const {
    if (n < 1 || size_t(n) > voices.size()) return "";
    std::string v = voices[size_t(n - 1)];
    return "LE\\" + v.substr(0, v.find('.')) + ext;  // English (L + language letter, 0x165b0)
}

}  // namespace dl

namespace dl {

int World::monsterType(int l) const {
    return l >= 1 && size_t(l) <= monsters.size() ? monsters[size_t(l - 1)][0] : 0;
}

void World::regenerate() {
    if (mana != maxMana) mana = std::min(mana + 5, maxMana);
    if (magicSkill != maxMagicSkill) magicSkill = std::min(magicSkill + 1, maxMagicSkill);
    if (skill != maxSkill) skill = std::min(skill + 1, maxSkill);
}

int World::monsterField(int l, size_t off) const {
    return l >= 1 && size_t(l) <= monsters.size() ? rd16(&monsters[size_t(l - 1)][off]) : 0;
}

bool World::monsterActive(int l) const {
    return monsterType(l) != 0 && (monsterField(l, 0x2b) & 1) == 0;
}

void World::setMonsterActive(int l, bool on) {
    if (l < 1 || size_t(l) > monsters.size()) return;
    uint8_t& f = monsters[size_t(l - 1)][0x2b];
    f = on ? uint8_t(f & ~1) : uint8_t(f | 1);
}

int World::monsterClickScript(int l) const {
    return l >= 1 && size_t(l) <= monsters.size() ? rd16(&monsters[size_t(l - 1)][0x0f]) : 0;
}

}  // namespace dl
