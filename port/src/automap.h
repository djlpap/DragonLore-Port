// What the port's own pages (the automatic map, the autosaves) need to know: a name for each
// location (the game has none), and which views of them have been seen in this game.
#pragma once
#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>

namespace automap {

struct PlaceName { const char* kfg; const char* name; };
inline const PlaceName kPlaceNames[] = {
    {"CAB1", "The farm"},
    {"CAB2", "The cabin"},
    {"NICH", "The kennel"},
    {"RDOG", "The farm road"},
    {"PAT1", "The pasture"},
    {"DOL1", "The stones"},
    {"DOL2", "The stone avenue"},
    {"DOL4", "The stone circle"},
    {"CAT1", "The burial chamber"},
    {"CAT2", "The catacombs"},
    {"TRAP", "The trap"},
    {"TOMB", "The tomb"},
    {"CARU", "The village"},
    {"OBRG", "The tavern"},
    {"DOL3", "Beyond the avenue"},
    {"RUCH", "The hive"},
    {"BAR1", "The ferry"},
    {"BAR2", "The far bank"},
    {"MAGI", "The ruined tower"},
    {"TUNE", "The tunnel"},
    {"MAGU", "Above the village"},
    {"TUN2", "The tunnel"},
    {"CARN", "The red valley"},
    {"CHAM", "The mushrooms"},
    {"CROI", "The stone cross"},
    {"FEXT", "The tree house"},
    {"FEG1", "In the tree"},
    {"FEG2", "The bedroom"},
    {"FEE2", "The white lake"},
    {"FEE1", "The lake house"},
    {"REVE", "The flower garden"},
    {"LABY", "The maze gate"},
    {"LYB1", "The maze"},
    {"LYB2", "A passage"},
    {"LYB3", "The well"},
    {"LYB4", "The locked door"},
    {"LYB7", "The crossing"},
    {"LYB5", "The red hall"},
    {"LYB6", "The dark hall"},
    {"LYB8", "The skull gate"},
    {"BAL1", "The silver scales"},
    {"BAL2", "The golden scales"},
    {"CHEM", "The red rocks"},
    {"BROC", "The river cave"},
    {"BRUC", "Inside the pike"},
    {"BRAC", "Under water"},
    {"CHUT", "The waterfall"},
    {"GROT", "The crystal cave"},
    {"HELE", "The mountain road"},
    {"HEL2", "The high stones"},
    {"FALI", "The dead tree"},
    {"FAI2", "The fallen tree"},
    {"FAA2", "The thieves' wood"},
    {"LACK", "The castle's lake"},
    {"BASR", "The castle gate"},
    {"LAVE", "The lava cave"},
    {"PONT", "The drawbridge"},
    {"GRAN", "The great hall"},
    {"PTIT", "The small room"},
    {"3CHA", "The third room"},
    {"2CHA", "The second room"},
    {"CHAP", "The chapel"},
    {"BISH", "The bishop's room"},
    {"BIBL", "The library"},
    {"ESC1", "The stairs"},
    {"ESC2", "The lower stairs"},
    {"ESC3", "The upper stairs"},
    {"GARD", "The guardroom"},
    {"SAPR", "The pillared hall"},
    {"CHGA", "The wine store"},
    {"CHAG", "The guard's bedroom"},
    {"FORG", "The forge"},
    {"ENTR", "The coal store"},
    {"LITS", "The dormitory"},
    {"LIT2", "The second dormitory"},
    {"COUL", "The corridor"},
    {"CUIS", "The kitchen"},
    {"SAMA", "The dining hall"},
    {"HALL", "The upper hall"},
    {"STAI", "The upper landing"},
    {"STA2", "The narrow stairs"},
    {"SARO", "The hall of the eagle"},
    {"PORT", "The red gallery"},
    {"ROYA", "The royal rooms"},
    {"COCO", "The plant gallery"},
    {"NURS", "The nursery"},
    {"DOMM", "The servants' room"},
    {"DOCA", "The small bedroom"},
    {"AMIS", "The balcony"},
    {"TRAV", "The study"},
    {"NIV2", "The battlements"},
    {"NI22", "The mage's door"},
    {"MAGE", "The mage's room"},
    {"NIV4", "The high walls"},
    {"NIV5", "The top of the tower"},
    {"DEEP", "The rock passage"},
    {"M2SP", "The dungeon"},
    {"M2S2", "The dungeon"},
    {"COTR", "The long passage"},
    {"TRES", "The treasury"},
    {"TORT", "The torture chamber"},
    {"ARMU", "The armoury"},
    {"ANTI", "The flooded hall"},
    {"PISC", "The cistern"},
    {"PIS2", "The cistern"},
    {"SAZA", "The cistern"},
    {"SOUS", "Under water"},
    {"SAZI", "Under water"},
    {"SAZO", "The empty cistern"},
    {"TOUR", "The cave"},
    {"FUKO", "The dragon's lair"},
    {"TRAT", "Diakonov's room"},
    {"MAPA", "The map"},
    {"TELE", "The map"},
    {"BOOK", "The Spell Book"},
    {"CHA2", "Among giants"},
    {"ESKA", "A hollow stalk"},
    {"ESKO", "A hollow stalk"},
    {"ROOM", "The little house"},
    {"ES2A", "A hollow stalk"},
    {"ES2O", "A hollow stalk"},
    {"ROO2", "The empty house"},
};

// A name for "CARU.KFG": "The village"; one without a name keeps its file's.
inline std::string placeName(const std::string& file) {
    std::string stem = file.substr(0, file.find('.'));
    for (const auto& p : kPlaceNames)
        if (stem == p.kfg) return p.name;
    return stem;
}

inline uint64_t hashOf(const void* data, size_t n) {   // FNV-1a
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; i++) h = (h ^ static_cast<const uint8_t*>(data)[i]) * 1099511628211ull;
    return h;
}

// The views seen, by location (both 1-based), and the ways out that were taken: {location, view, to}.
struct Seen {
    std::map<int, std::set<int>> views;
    std::set<std::tuple<int, int, int>> ways;
    bool visited(int location) const { return views.count(location) != 0; }
    bool view(int location, int v) const {
        auto it = views.find(location);
        return it != views.end() && it->second.count(v);
    }
    void clear() { views.clear(); ways.clear(); }
    // Kept beside a save, as the saves stay the game's own format. The save's hash tells that it
    // belongs to it still (the original game may have written the slot since).
    void write(const std::string& path, uint64_t save) const {
        std::ofstream out(path);
        out << "dragonlore-map 1 " << save << '\n';
        for (const auto& [l, vs] : views) {
            out << "seen " << l;
            for (int v : vs) out << ' ' << v;
            out << '\n';
        }
        for (const auto& [l, v, to] : ways) out << "way " << l << ' ' << v << ' ' << to << '\n';
    }
    void read(const std::string& path, uint64_t save) {
        clear();
        std::ifstream in(path);
        std::string word, line;
        int version = 0;
        uint64_t hash = 0;
        if (!(in >> word >> version >> hash) || word != "dragonlore-map" || version != 1 || hash != save) return;
        while (std::getline(in, line)) {
            std::istringstream row(line);
            int l = 0, v = 0, to = 0;
            if (!(row >> word >> l)) continue;
            if (word == "seen") while (row >> v) views[l].insert(v);
            else if (word == "way" && row >> v >> to) ways.insert({l, v, to});
        }
    }
};

}  // namespace automap
