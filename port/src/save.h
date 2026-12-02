// Save games (DRAGON.S1..S4). TALES.EXE writer 0x1aed2, reader 0x1af6b.
// A save is the game variables plus the live copies of the VARIABLE.* tables.
#pragma once
#include "bytes.h"
#include "world.h"
#include "resources.h"

namespace dl {

struct SaveGame {
    Bytes inventory;                  // 20 slots (0x1c3333): object numbers, 0 = empty
    Bytes vars;                       // 144 bytes (0x1cafa2), see the offsets below
    std::vector<Bytes> objects;       // 11-byte records: state, location, ..., u16 number at +9
    std::vector<Bytes> objectDetails; // 41-byte records (equip data at +0x1c)
    StateTable blocks;                // VARIABLE.BLK, 5-byte records
    StateTable videos;                // VARIABLE.VID, 3-byte records
    StateTable doors;                 // VARIABLE.POR, 6-byte records
    Bytes mon, arm, man, inv;         // raw sections, not decoded yet
    std::vector<uint16_t> globals;    // 42 global variables (names in VARIABLE.VAR)
    std::vector<std::vector<Bytes>> locationLists;  // per location, 16-byte entries

    // Offsets in `vars` (address 0x1cafa2 + offset in TALES.EXE).
    static constexpr size_t kLocation = 0x35;     // u16, 1-based
    static constexpr size_t kView = 0x3B;         // u16, 1-based
    static constexpr size_t kWeaponClass = 0x41;  // u32
    static constexpr size_t kWeapon = 0x51;       // u8 object number
    static constexpr size_t kWeaponValue = 0x52;  // u16

    int location() const { return rd16(&vars[kLocation]); }
    int view() const { return rd16(&vars[kView]); }
    int weapon() const { return vars[kWeapon]; }
    int weaponValue() const { return rd16(&vars[kWeaponValue]); }
    int weaponClass() const { return int(rd32(&vars[kWeaponClass])); }

    // Throws FormatError unless the sections add up to exactly the file size.
    static SaveGame parse(Span s);
    // The inverse of parse (0x1aed2): parse(serialize()) gives the same save, and an
    // unmodified save serializes to the same bytes. The per-location word lists the game
    // skips on load are written as it writes them: 2 + 2k + record size x j.
    Bytes serialize() const;
    // The save a new game would make, built from the VARIABLE.* files (what the port does
    // not track yet, such as most of the variable block, starts at zero).
    static SaveGame newGame(const Resources& res);
};

}  // namespace dl
