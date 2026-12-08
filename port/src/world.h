// Game-wide tables: TMP.GAM (location and animation names) and the per-location
// state tables from the VARIABLE.* files (starting values for a new game).
#pragma once
#include <array>
#include "bytes.h"
#include "resources.h"
#include "script.h"
#include "dialogue.h"

namespace dl {

// VARIABLE.POR, .BLK and similar (loaders in TALES.EXE at 0x23f9a, 0x245e9):
// u16 n_locations, then per location: u16 k, k x u16 (skipped), k x recSize bytes.
// Result: [location - 1][entry - 1] -> record.
using StateTable = std::vector<std::vector<Bytes>>;
StateTable readStateTable(Span s, size_t recSize);

struct Door {        // VARIABLE.POR record
    int state = 0;   // 0 = open
    int view = 0;    // destination view (1-based)
    int location = 0;
    int animation = 0;
};

// 0x137dd: random(n) returns 0..n inclusive. 16-bit LCG seed = seed * 0xCBD1 + 1
// (seed 25656 at start, never reseeded); the value is (high byte of the low word of
// the 32-bit product's high half : high byte of the new seed), masked to n's bit
// width and redrawn while > n.
struct Rng {
    uint16_t seed = 25656;
    int next(int n);
};

struct Spell {
    std::string name;   // MN\\ animation
    int first1 = 0, count1 = 0, first2 = 0, count2 = 0;
};

// An object dropped into the scene (right-click while holding it, 0x168ce): the game's
// per-location list at 0x1c2f59 (at most 15), saved as the save's location lists.
// 16 bytes: u8 used, u8 object, s16 x, s16 height (the object's bottom, screen-like: grows
// downwards; it rests once past 140), s16 z, u8 facing, u8 kind (1 thrown, 2 resting,
// 3 falling), u16 w, u16 h (its OBJE0001.HNM frame), s16 vertical speed.
struct DroppedObject {
    int used = 1, object = 0, x = 0, height = 0, z = 0, facing = 0, kind = 0, w = 0, h = 0, vz = 0;
    static DroppedObject from(const Bytes& b);
    Bytes bytes() const;
};

struct World {
    std::vector<std::string> locations;   // "OBRG.VUE"; location numbers are 1-based
    std::vector<std::string> animations;  // "VACHE01.HNM" (in A4\); 1-based
    std::vector<std::string> voices;      // "VOXAF01.VOC" (in LE\ for English); 1-based
    std::vector<Head> heads;              // talking heads, one per dialogue character
    std::vector<std::vector<DialogueLine>> dialogue;  // DRAGENG.BIN
    StateTable doors;                     // VARIABLE.POR, 6-byte records
    StateTable blocks;                    // VARIABLE.BLK, 5-byte records
    std::vector<std::string> items;       // SMALLENG.BIN item names; object numbers are 1-based
    // SMALLENG.BIN as a whole: {u16 string offset, u16 x, u16 y, u16 0} per string, where the game
    // draws it: 1..4 LIFE, MANA, WISDOM, VIOLENCE (the stats screen), then object n at n + 4.
    struct UiLabel { std::string text; int x = 0, y = 0; };
    std::vector<UiLabel> labels;

    // Objects (VARIABLE.OBJ for a new game, or a save): 11-byte state records
    // (+0 state: 1 = in the inventory, 2 = taken but not in it (e.g. equipped),
    // 3 = lying in its location; +1 location) and 41-byte details (+0x1c equip
    // flag 8, +0x1d u16 value, +0x1f u16 class).
    std::vector<Bytes> objects, objectDetails;
    std::array<uint8_t, 20> inventory{};  // object numbers, 0 = empty slot
    int weapon = 0, weaponValue = 0, weaponClass = 0;
    StateTable videos;                    // VARIABLE.VID, 3-byte records: state, u16 script
    std::vector<uint16_t> globals = std::vector<uint16_t>(42);  // script variables
    int location = 0, view = 0;           // where the player is (1-based)
    int startLocation = 0, startView = 0; // TMP.GAM's first two words: where a new game begins
    int savedLocation = 0, savedView = 0; // opcodes 33 / 34
    int held = 0;                         // object on the cursor (0 = none)
    // 0x1cafef: the cursor's type when the script was started: the hotspot's cursor (kfg.h),
    // 1 over a character, 11 in the satchel corner, 8 by default, object + 11 while holding one.
    int cursor = 8;
    // Objects dropped into each location (index location - 1); see DroppedObject.
    std::vector<std::vector<DroppedObject>> dropped = std::vector<std::vector<DroppedObject>>(124);
    std::vector<DroppedObject>* droppedAt(int location);
    // 0x16a04: the table at 0x1c4489 of (location, view) pairs, view 0 = all, where
    // nothing can be dropped.
    static bool noDrop(int location, int view);
    // Variables +0x23 life, +0x25 maximum life, +0x2b fighting skill, +0x2d its ceiling,
    // +0x33 balance (0..256, starts at 128). A new game starts with 64 in each (0x1ab02).
    // A blow that lands raises the maximum life and the skill ceiling; the skill itself
    // climbs towards its ceiling over time (regenerate()).
    int life = 64, maxLife = 64, skill = 64, maxSkill = 64, balance = 128;
    // Enhanced, not in the original (the port menu's "No damage"): blows and scripts leave
    // the player's life as it is. Not saved.
    bool noDamage = false;
    // Equipment slots (variables +0x51 + 3k): 0 weapon (also `weapon`), 1 shield (+0x54),
    // 2 head (+0x57), 3 legs (+0x5a), 4 armour (+0x5d). See wear().
    std::array<int, 5> equipObject{};
    // +0x27 mana, +0x29 maximum mana, +0x2f magic skill, +0x31 its ceiling.
    int mana = 64, maxMana = 64, magicSkill = 64, maxMagicSkill = 64;
    // Equipment (variables +0x51..+0x5f): 5 x {u8 object, u16 INVE0001.HNM frame}: the
    // weapon (also `weapon` / `weaponValue`), the shield (+0x54), +0x57, +0x5a, the armour (+0x5d).
    std::array<int, 5> equipFrame{};
    // Dropping the held object on a zone of your figure in the satchel (0x1a38a, zones at
    // 0x1c482d): slot k takes objects whose details have a flag at kWearFlag[k], the INVE
    // frame being the u16 after it. Returns a message; "" if nothing happened.
    static constexpr int kWearFlag[5] = {0x1c, 0x17, 0x21, 0x26, 0x12};
    std::string wear(int slot);
    std::string takeOff(int slot);   // the slot's object back on the cursor
    bool objectUsed = false;         // opcode 19 (0x1ca440): a script used the object up
    int weaponSecondary = 0;         // variable +0x45 (0x1cafe7): opcode 16 with a class above 30
    int lastDestroyed = 0;           // variable +0x11 (0x1cafb3): opcode 40 remembers it, 41 brings it back
    int specialPlace = 0;            // 0x1cb031: in location 41, 121 (the Spell Book) or 123 (opcodes 36, 42, 43)
    int requestPath = 0;             // opcode 15: the character here starts along this path
    Rng rng;                         // the game's dice (scripts, combat, ambience)
    int random(int n) { return rng.next(n); }
    int endAfterTalk = 0;            // opcode 51: 1 = the trial is lost (game over), 2 = won (the end)
    std::vector<int> invScripts;     // VARIABLE.INV: COND.INV script per location, [0] = anywhere
    std::vector<std::vector<ScriptRule>> invScripts2;   // COND.INV
    // 0x1ab9c, every 0.75 s (150 ticks of the 200 Hz timer): mana + 5, magic skill
    // and skill + 1, each up to its ceiling.
    void regenerate();
    int speaker = 0;                      // dialogue character (opcode 20)
    // Characters ("monsters"), one record per location (VARIABLE.MON: 45 bytes
    // in the file, 131 in memory / saves). +0 type (TMP.GAM monster type, 0 =
    // none), +0x0f u16 click script (CONDCLIC.MON), +0x1e carried-object count,
    // +0x1f..+0x22 carried objects, +0x29 u16 script (CONDDEAD.MON?).
    std::vector<Bytes> monsters;
    std::vector<std::string> monsterTypes;  // "FARM0001.HNM"
    // The 169-byte TMP.GAM records: name, u16 +0xd, u16 +0xf walking speed, then
    // at +0x11 u16 first frame and u16 frame count per animation (see actors.h).
    std::vector<Bytes> monsterTypeRecords;
    // Character sounds (TMP.GAM after the monster types, 0x22fd4): per type, its n sounds (from
    // the CD, entries 1..n of SD\<first 4 letters>.SND; the numbers here name loose files for an
    // installed game, 0x2088f), then per animation
    // 1..18 the frames that play one: {frame, n, n x 3 bytes}; the first byte of an entry is the
    // sound. n < 0 looks meant as one of |n| at random, but the game always plays the first
    // (0x23141 tests the zero-extended byte).
    struct SoundCue { int frame = 0; int n = 0; std::vector<int> sounds; };
    struct TypeSounds { std::vector<int> bankEntries; std::array<std::vector<SoundCue>, 18> anims; };
    std::vector<TypeSounds> typeSounds;
    std::vector<std::vector<ScriptRule>> clickScripts;  // CONDCLIC.MON
    // CONDTAPE.MON (the character hit the player; record +0x23), CONDHIT.MON (the
    // player hit the character; +0x25), CONDDEAD.MON (the character died; +0x29).
    std::vector<std::vector<ScriptRule>> tapeScripts, hitScripts, deadScripts;
    int monsterType(int location) const;
    int monsterField(int location, size_t offset) const;   // u16, 0 if none
    // Record +0x2b bit 0 set: the character is not there (opcodes 23 / 24).
    bool monsterActive(int location) const;
    void setMonsterActive(int location, bool on);
    // VARIABLE.ARM, by weapon class (1-based): u16 kind ?, u16 damage, u16 ?, u16 reach.
    std::vector<std::array<int, 4>> weapons;
    // TMP.GAM 113-byte weapon records, by weapon class: the AR\ animation and the
    // swing zones (see combat.h).
    std::vector<Bytes> weaponRecords;
    std::vector<std::string> weaponNames;
    // Spells: TMP.GAM 23-byte records (name, then {first, frames} for the flight or
    // casting and for the impact) and VARIABLE.MAN {cost, damage, ?, COND.MAN script}.
    std::vector<struct Spell> spells;
    std::vector<std::array<int, 4>> spellTable;
    std::vector<std::vector<ScriptRule>> armScripts;   // COND.ARM, run when a swing ends (VARIABLE.ARM +0)
    std::vector<std::vector<ScriptRule>> manScripts;   // COND.MAN   // "DAGE0001.HNM" (in AR\\)
    // Combat requests from scripts, picked up by the game loop (see combat.h).
    bool requestAttack = false;   // opcode 59: the character here attacks
    bool requestKill = false;     // opcode 46: the character here dies
    int monsterClickScript(int location) const;

    // Scripts by kind (COND.POR, .BLK, .VID, .OBJ); see script.h.
    std::vector<std::vector<ScriptRule>> doorScripts, blockScripts, videoScripts, objectScripts;
    std::vector<std::string> scriptWarnings;
    // Script number stored in a record (bytes 1-2 of POR/BLK/VID, 7-8 of objects); 0 = none.
    int doorScript(int location, int door) const;
    int blockScript(int location, int entry) const;
    int videoScript(int location, int entry) const;
    int objectScript(int object) const;

    int objectState(int n) const;        // -1 if unknown
    // Take object n onto the cursor (TALES.EXE 0x174b8 / opcode 1): state 2.
    void hold(int n);
    // Put the object on the cursor into the first free satchel slot.
    std::string stow();
    // Equip the object on the cursor if it can be equipped (0x1a409).
    std::string equipHeld();
    // Simplified "take": weapons are equipped, other items go to the first free
    // inventory slot (in the game the item goes to the cursor and the player
    // places it). Returns a message.
    std::string take(int n);
    // Loads whatever of TMP.GAM / VARIABLE.POR / VARIABLE.BLK is available.
    static World load(const Resources& res);

    std::string locationName(int n) const;   // "" if unknown
    std::string kfgName(int n) const;        // "OBRG.KFG", or "" if unknown
    int locationNumber(const std::string& kfgOrVue) const;  // 0 if unknown
    std::string animationFile(int n) const;  // "A4\\VACHE01.HNM", or "" if unknown
    const Bytes* record(const StateTable& t, int location, int entry) const;
    bool door(int location, int number, Door& out) const;
    std::string itemName(int n) const;   // "" if unknown
    std::string animationName(int n) const { return animationFile(n); }
    std::string voiceFile(int n, const char* ext = ".VOC") const;  // "LE\\VOXAF01.VOC"
    // Replaces the starting state with a save's (doors, blocks).
    void applySave(const struct SaveGame& save);
    // The reverse: writes what the port tracks into a save, leaving the rest as it was.
    void storeInto(struct SaveGame& save) const;
};

}  // namespace dl
