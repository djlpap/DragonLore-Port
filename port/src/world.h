// Game-wide tables: TMP.GAM (location and animation names) and the per-location
// state tables from the VARIABLE.* files (starting values for a new game).
#pragma once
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
