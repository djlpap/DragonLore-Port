// Game-wide tables: TMP.GAM (location and animation names) and the per-location
// state tables from the VARIABLE.* files (starting values for a new game).
#pragma once
#include <array>
#include "bytes.h"
#include "resources.h"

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

struct World {
    std::vector<std::string> locations;   // "OBRG.VUE"; location numbers are 1-based
    std::vector<std::string> animations;  // "VACHE01.HNM" (in A4\); 1-based
    StateTable doors;                     // VARIABLE.POR, 6-byte records
    StateTable blocks;                    // VARIABLE.BLK, 5-byte records
    std::vector<std::string> items;       // SMALLENG.BIN item names; object numbers are 1-based

    // Objects (VARIABLE.OBJ for a new game, or a save): 11-byte state records
    // (+0 state: 1 = in the inventory, 2 = taken but not in it (e.g. equipped),
    // 3 = lying in its location; +1 location) and 41-byte details (+0x1c equip
    // flag 8, +0x1d u16 value, +0x1f u16 class).
    std::vector<Bytes> objects, objectDetails;
    std::array<uint8_t, 20> inventory{};  // object numbers, 0 = empty slot
    int weapon = 0, weaponValue = 0, weaponClass = 0;

    int objectState(int n) const;        // -1 if unknown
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
    // Replaces the starting state with a save's (doors, blocks).
    void applySave(const struct SaveGame& save);
};

}  // namespace dl
