#include "script.h"
#include "world.h"
#include <algorithm>
#include <cstdio>

namespace dl {

namespace {

// Parses one script at p. Returns false if it doesn't look valid.
bool parseOne(Span s, size_t& p, Script& out) {
    if (p + 2 > s.n) return false;
    unsigned nr = s.u16(p);
    if (nr > 200) return false;
    size_t q0 = p + 2;
    Script sc;
    for (unsigned r = 0; r < nr; r++) {
        if (q0 + 2 > s.n) return false;
        size_t len = s.u16(q0), end = q0 + len;
        if (len < 8 || end > s.n) return false;
        size_t q = q0 + 2;
        ScriptRule rule;
        rule.cond.op = s.u16(q);
        size_t clen = s.u16(q + 2);
        if (clen < 2 || q + 2 + clen > end) return false;
        for (size_t i = 2; i + 1 < clen; i += 2) rule.cond.args.push_back(s.u16(q + 2 + i));
        q += 2 + clen;
        if (q + 2 > end) return false;
        unsigned na = s.u16(q);
        q += 2;
        for (unsigned a = 0; a < na; a++) {
            if (q + 4 > end) return false;
            size_t alen = s.u16(q);
            if (alen < 4 || q + alen > end) return false;
            ScriptOp op;
            op.op = s.u16(q + 2);
            for (size_t i = 4; i + 1 < alen; i += 2) op.args.push_back(s.u16(q + i));
            rule.actions.push_back(std::move(op));
            q += alen;
        }
        // Bytes between the last action and the rule end are editor junk.
        sc.push_back(std::move(rule));
        q0 = end;
    }
    p = q0;
    out = std::move(sc);
    return true;
}

bool parsesToEnd(Span s, size_t p, unsigned count) {
    Script tmp;
    for (unsigned i = 0; i < count; i++)
        if (!parseOne(s, p, tmp)) return false;
    return p == s.n;
}

}  // namespace

std::vector<Script> parseScripts(Span s, std::vector<std::string>* warnings) {
    std::vector<Script> out;
    unsigned n = s.u16(0);
    size_t p = 2;
    for (unsigned i = 0; i < n; i++) {
        Script sc;
        size_t q = p;
        if (parseOne(s, q, sc)) {
            out.push_back(std::move(sc));
            p = q;
            continue;
        }
        bool found = false;
        for (size_t r = p + 1; r + 1 < s.n; r++)
            if (parsesToEnd(s, r, n - i)) {
                if (warnings) warnings->push_back("script " + std::to_string(i + 1) + ": skipped " +
                                                  std::to_string(r - p) + " bytes of junk at " + std::to_string(p));
                p = r;
                found = true;
                break;
            }
        if (!found) throw FormatError("script " + std::to_string(i + 1) + " is damaged");
        q = p;
        parseOne(s, q, sc);
        out.push_back(std::move(sc));
        p = q;
    }
    if (p != s.n) throw FormatError("scripts do not end at the end of the file");
    return out;
}

std::string describeOp(const ScriptOp& o, bool action) {
    auto a = [&](size_t i) { return i < o.args.size() ? std::to_string(o.args[i]) : std::string("?"); };
    switch (o.op) {
    case 0: return action ? "op0" : "never (empty rule)";
    case 1: return action ? "put object " + a(0) + " on the cursor" : "holding object " + a(0) + " (0 = anything)";
    case 2: return action ? "remove object " + a(0) : "object " + a(0) + " is gone";
    case 3: return (action ? "close door " : "closed: door ") + a(1) + " of location " + a(0);
    case 4: return (action ? "open door " : "open: door ") + a(1) + " of location " + a(0);
    case 5: return "play animation " + a(0);
    case 6: return action ? "global " + a(0) + " = " + a(1) : "global " + a(0) + " == " + a(1);
    case 7: return (action ? "clear global " : "clear: global ") + a(0) + " bit " + a(1);
    case 8: return (action ? "set global " : "set: global ") + a(0) + " bit " + a(1);
    case 9: return "global " + a(0) + " > " + a(1);
    case 10: return "global " + a(0) + " < " + a(1);
    case 11: return (action ? "go to location " : "at location ") + a(0) + " view " + a(1);
    case 12: return action ? "nothing" : "cursor is " + a(0) + " - 1";
    case 13: return (action ? "show obstacle " : "present: obstacle ") + a(1) + " of location " + a(0) + " frame " + a(2);
    case 14: return (action ? "remove obstacle " : "gone: obstacle ") + a(1) + " of location " + a(0);
    case 16: return (action ? "set weapon class " : "weapon class == ") + a(0);
    case 29: return "the end of the game";
    case 36: return "open the Spell Book at the first spell in global " + a(0);
    case 41: return "the object destroyed last comes back to the cursor";
    case 42: return "special: location 41 (a map)";
    case 43: return "special: location 123 (a map)";
    case 44: return "make location " + a(1) + " the current one (leaving 123, the teleport map, ends the special place)";
    case 51: return "the final trial";
    case 54: return "two characters answer (random order)";
    case 55: return "place the witnesses in the trial hall";
    case 15: return "the character here walks along path " + a(0);
    case 20: return "talk to character " + a(0);
    case 26: return "the character here hands over object " + a(0);
    case 27: return (action ? "set the character here to type " : "the character here is type ") + a(0);
    case 45: return action ? "give object " + a(0) + " to the character here" : "holding object " + a(0) + " and the character here is type " + a(1);
    case 21: return "say line " + a(0);
    case 17: return action ? "make VID " + a(1) + " of location " + a(0) + " clickable again (state 0)" : "VID " + a(1) + " of location " + a(0) + " is spent (state 1)";
    case 18: return action ? "make VID " + a(1) + " of location " + a(0) + " spent (state 1)" : "VID " + a(1) + " of location " + a(0) + " is clickable (state 0)";
    case 19: return action ? "the object is used up" : "always";
    case 23: return action ? "the character here comes back" : "never";
    case 24: return action ? "the character here leaves" : "the character here is away";
    case 28: return "hurt the player: animation " + a(0) + " + random(4), life - 50, balance - 10";
    case 46: return "the character here dies";
    case 59: return "the character here attacks";
    case 25: return (action ? "put back object " : "in place: object ") + a(0);
    case 30: return "skip the default action";
    case 31: return "do the default action";
    case 32: return (action ? "add to satchel: object " : "in satchel: object ") + a(0);
    case 33: return "remember position";
    case 34: return "return to remembered position";
    case 37: return "set view " + a(1);
    case 38: return "redraw view";
    case 39: return "holding something";
    case 40: return "destroy the object on the cursor";
    case 47: return "holding something and global " + a(0) + " < " + a(1);
    case 48: return "holding an equippable object";
    case 49: return "balance? - " + a(0);
    case 50: return "balance? + " + a(0);
    case 52: return "balance? < " + a(0);
    case 53: return "balance? > " + a(0);
    case 56: return "not in place: object " + a(0);
    case 57: return "life + " + a(0);
    case 58: return "life = 0";
    case 60: return "not at location " + a(0) + " view " + a(1);
    case 61: return "the character here gets life " + a(0) + " and attacks";
    case 62: return "skip the next rule";
    default: break;
    }
    std::string t = "op" + std::to_string(o.op) + "(";
    for (size_t i = 0; i < o.args.size(); i++) t += (i ? ", " : "") + std::to_string(o.args[i]);
    return t + ")";
}

namespace {

uint16_t arg(const ScriptOp& o, size_t i) { return i < o.args.size() ? o.args[i] : 0; }

Bytes* blockRecord(World& w, int loc, int entry) { return const_cast<Bytes*>(w.record(w.blocks, loc, entry)); }
Bytes* doorRecord(World& w, int loc, int entry) { return const_cast<Bytes*>(w.record(w.doors, loc, entry)); }
Bytes* videoRecord(World& w, int loc, int entry) { return const_cast<Bytes*>(w.record(w.videos, loc, entry)); }

// Condition handlers (0x14799 -> table). Returns true if the condition holds.
// `known` is cleared for opcodes not implemented.
bool test(const ScriptOp& c, World& w, bool& known) {
    known = true;
    auto g = [&](size_t i) { int n = arg(c, i); return n >= 1 && size_t(n) <= w.globals.size() ? w.globals[size_t(n - 1)] : 0; };
    auto bit = [&](int b) { return b >= 0 && b < 16 ? (1u << b) : 0u; };
    switch (c.op) {
    case 0: return false;  // empty placeholder rules only
    case 1: return arg(c, 0) == 0 ? w.held != 0 : w.held == arg(c, 0);  // 0x15a15
    case 2: return w.objectState(arg(c, 0)) == 0;
    case 3: { auto r = doorRecord(w, arg(c, 0), arg(c, 1)); return r && (*r)[0] == 1; }
    case 4: { auto r = doorRecord(w, arg(c, 0), arg(c, 1)); return r && (*r)[0] == 0; }
    case 6: return g(0) == arg(c, 1);
    case 7: return (g(0) & bit(arg(c, 1))) == 0;
    case 8: return (g(0) & bit(arg(c, 1))) != 0;
    case 9: return int16_t(g(0)) > int16_t(arg(c, 1));
    case 10: return int16_t(g(0)) < int16_t(arg(c, 1));
    case 11: return w.location == arg(c, 0) && (arg(c, 1) == 0 || w.view == arg(c, 1));
    case 12: return w.cursor == arg(c, 0) - 1;      // 0x158be: the cursor (0x1cafef) is type n - 1
    case 13: { auto r = blockRecord(w, arg(c, 0), arg(c, 1)); return r && (*r)[0] == 1 && (*r)[4] == uint8_t(arg(c, 2)); }
    case 14: { auto r = blockRecord(w, arg(c, 0), arg(c, 1)); return r && (*r)[0] == 0; }
    case 16: return w.weaponClass == arg(c, 0);
    case 17: { auto r = videoRecord(w, arg(c, 0), arg(c, 1)); return r && (*r)[0] == 1; }
    case 18: { auto r = videoRecord(w, arg(c, 0), arg(c, 1)); return r && (*r)[0] == 0; }
    case 19: return true;
    case 23: return false;                              // 0x1534e
    case 24: return !w.monsterActive(w.location);        // 0x15395
    case 27: return w.monsterType(w.location) == arg(c, 0);
    case 45: return w.held == arg(c, 0) && w.monsterType(w.location) == arg(c, 1);
    case 25: return w.objectState(arg(c, 0)) == 3;
    case 32: return std::find(w.inventory.begin(), w.inventory.end(), uint8_t(arg(c, 0))) != w.inventory.end();
    case 39: return w.held != 0;
    case 47: return w.held != 0 && int16_t(g(0)) < int16_t(arg(c, 1));
    case 48: {
        if (!w.held || size_t(w.held) > w.objectDetails.size()) return false;
        return w.objectDetails[size_t(w.held - 1)][0x1c] != 0;
    }
    case 52: return w.balance < arg(c, 0);
    case 53: return w.balance > arg(c, 0);
    case 56: return w.objectState(arg(c, 0)) != 3;
    case 60: return !(w.location == arg(c, 0) || (arg(c, 1) != 0 && w.view == arg(c, 1)));  // 0x15856
    default: known = false; return false;
    }
}

void setObjectState(World& w, int n, int st) {
    if (n < 1 || size_t(n) > w.objects.size()) return;
    int old = w.objects[size_t(n - 1)][0];
    w.objects[size_t(n - 1)][0] = uint8_t(st);
    if (old == 1 && st != 1)  // 0x18982: leaves the satchel
        for (auto& slot : w.inventory)
            if (slot == n) slot = 0;
}

// Action handlers. Returns false for opcodes not implemented.
// The final trial (opcode 51, 0x14af0): the judge (character 8) calls a witness for each
// deed of global 39 not yet done; each says a good word (counted) or not, depending on global
// 35 and the balance (variable +0x33). Enough good words (0x14a7a) and you are cleared.
static void trial(World& w, ScriptResult& r) {
    int g39 = w.globals[38], g35 = w.globals[34], g3 = w.globals[2], g12 = w.globals[11], bal = w.balance;
    int need = 0;
    for (int bit : {0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40}) if (!(g39 & bit)) need++;
    if (!(g39 & 0x80)) need += 2;
    for (int bit : {0x100, 0x200}) if (!(g39 & bit)) need++;
    need = ((need + 2) >> 1) + 1;
    int good = 0;
    auto say = [&](int who, int line) { r.events.push_back({'S', who, line}); };
    auto witness = [&](int judgeLine, int who, bool favourable, int goodLine, int badLine) {
        say(8, judgeLine);
        if (favourable) good++;
        say(who, favourable ? goodLine : badLine);
    };
    say(8, 11);
    if (g3 & 0x20) { good++; say(8, 12); }
    if (!(g39 & 0x10)) witness(13, 7, bal > 156, 10, 11);
    if (!(g39 & 0x02)) witness(14, 17, bal < 100, 5, 6);
    if (!(g39 & 0x20)) witness(15, 14, (g35 & 4) != 0, 11, 12);
    if (!(g39 & 0x01)) witness(17, 13, (g35 & 2) || (g12 != 2 && (g12 == 1 || bal >= 156)), 10, 11);
    if (!(g39 & 0x80)) { witness(18, 23, (g35 & 8) != 0, 7, 8); witness(19, 24, (g35 & 0x10) != 0, 7, 8); }
    if (!(g39 & 0x40)) witness(20, 16, (g35 & 1) || bal >= 100, 18, 19);
    if (!(g39 & 0x08)) witness(25, 2, bal >= 100, 8, 9);
    if (!(g39 & 0x100)) witness(26, 5, bal < 100, 6, 7);
    if (!(g39 & 0x04)) witness(27, 6, bal < 156, 5, 6);
    if (!(g39 & 0x200)) witness(28, 4, bal > 100, 6, 7);
    if (good < need) {   // sound 0xd6, then main-loop mode 7: game over
        say(8, 21);
        w.endAfterTalk = 1;
        return;
    }
    say(8, 22);
    if (!(g39 & 0x40)) { say(16, 16); say(16, 17); }
    w.endAfterTalk = 2;   // 0x22bac, flag 0x1ca433
}

// Opcode 55 (0x14887): the witnesses in location 50 (the trial hall), obstacles 1..10,
// appear (state 1, frame 1) when they will speak for you; same tests as the trial.
static void trialHall(World& w) {
    int g39 = w.globals[38], g35 = w.globals[34], g12 = w.globals[11], bal = w.balance;
    auto set = [&](int entry, bool on) {
        if (Bytes* b = blockRecord(w, 50, entry)) { (*b)[0] = on ? 1 : 0; (*b)[4] = on ? 1 : 0; }
    };
    set(9, !(g39 & 0x10) && bal > 156);
    set(2, !(g39 & 0x02) && bal < 100);
    set(4, !(g39 & 0x20) && (g35 & 4));
    bool b8 = false;
    if (!(g39 & 0x01)) b8 = (g12 != 0 && (g35 & 2)) || (g12 != 2 && bal >= 156);
    set(8, b8);
    set(10, !(g39 & 0x80) && (g35 & 8));
    set(10, !(g39 & 0x80) && (g35 & 0x10));   // the game sets entry 10 twice; the second test wins
    set(5, !(g39 & 0x40) && ((g35 & 1) || bal >= 100));
    set(7, !(g39 & 0x08) && bal >= 100);
    set(1, !(g39 & 0x100) && bal < 100);
    set(6, !(g39 & 0x04) && bal < 156);
    set(3, !(g39 & 0x200) && bal > 100);
}

bool act(const ScriptOp& a, World& w, ScriptResult& r, bool& skipNext) {
    auto gi = [&](size_t i) -> uint16_t* { int n = arg(a, i); return n >= 1 && size_t(n) <= w.globals.size() ? &w.globals[size_t(n - 1)] : nullptr; };
    switch (a.op) {
    case 1:  // 0x15b06: object goes to the cursor (state 2)
        w.held = arg(a, 0);
        setObjectState(w, w.held, 2);
        return true;
    case 2:  // 0x15b7d: object gone
        setObjectState(w, arg(a, 0), 0);
        if (w.held == arg(a, 0)) w.held = 0;
        return true;
    case 3: case 4:
        if (auto rec = doorRecord(w, arg(a, 0), arg(a, 1))) (*rec)[0] = a.op == 3 ? 1 : 0;
        return true;
    case 5:
        r.animations.push_back(arg(a, 0));
        r.events.push_back({'A', arg(a, 0), 0});
        return true;
    case 20: w.speaker = arg(a, 0); return true;  // 0x15581: conversation with character a
    case 21: r.events.push_back({'S', w.speaker, arg(a, 0)}); return true;  // 0x155e9: say line a
    case 6: if (auto g = gi(0)) *g = arg(a, 1); return true;
    case 7: if (auto g = gi(0)) *g = uint16_t(*g & ~(1u << (arg(a, 1) & 15))); return true;
    case 8: if (auto g = gi(0)) *g = uint16_t(*g | (1u << (arg(a, 1) & 15))); return true;
    case 11:   // 0x1587e: the move happens at once (0x1b3b8), so what follows acts on the new place
        r.gotoLocation = arg(a, 0);
        if (arg(a, 1)) r.gotoView = arg(a, 1);
        r.events.push_back({'M', arg(a, 0), arg(a, 1)});
        if (arg(a, 0)) w.location = arg(a, 0);
        if (arg(a, 1)) w.view = arg(a, 1);
        return true;
    case 12: return true;
    case 13:
        if (auto rec = blockRecord(w, arg(a, 0), arg(a, 1))) { (*rec)[0] = 1; (*rec)[4] = uint8_t(arg(a, 2)); }
        return true;
    case 14: if (auto rec = blockRecord(w, arg(a, 0), arg(a, 1))) (*rec)[0] = 0; return true;
    case 17: if (auto rec = videoRecord(w, arg(a, 0), arg(a, 1))) (*rec)[0] = 0; return true;
    case 18: if (auto rec = videoRecord(w, arg(a, 0), arg(a, 1))) (*rec)[0] = 1; return true;
    case 25: setObjectState(w, arg(a, 0), 3); return true;
    case 26: {  // 0x153ea: the character here hands object a over (into the satchel)
        int n = arg(a, 0);
        if (w.location >= 1 && size_t(w.location) <= w.monsters.size()) {
            Bytes& m = w.monsters[size_t(w.location - 1)];
            for (int k = 0; k < 4; k++)
                if (m[0x1f + size_t(k)] == n) { m[0x1f + size_t(k)] = 0; if (m[0x1e]) m[0x1e]--; break; }
        }
        setObjectState(w, n, 1);
        for (auto& slot : w.inventory)
            if (slot == 0) { slot = uint8_t(n); break; }
        return true;
    }
    case 27:  // 0x153a7: set the character here
        if (w.location >= 1 && size_t(w.location) <= w.monsters.size()) w.monsters[size_t(w.location - 1)][0] = uint8_t(arg(a, 0));
        return true;
    case 45: {  // 0x15082: object a goes to the character here (state 5)
        int n = arg(a, 0);
        setObjectState(w, n, 5);
        if (w.held == n) w.held = 0;
        if (w.location >= 1 && size_t(w.location) <= w.monsters.size()) {
            Bytes& m = w.monsters[size_t(w.location - 1)];
            for (int k = 0; k < 4; k++)
                if (m[0x1f + size_t(k)] == 0) { m[0x1f + size_t(k)] = uint8_t(n); m[0x1e]++; break; }
        }
        return true;
    }
    case 30: r.skipDefault = true; return true;
    case 31: r.skipDefault = false; return true;
    case 32: {  // 0x15542: into the first free satchel slot, state 1
        for (auto& slot : w.inventory)
            if (slot == 0) { slot = uint8_t(arg(a, 0)); setObjectState(w, arg(a, 0), 1); break; }
        return true;
    }
    case 33: w.savedLocation = w.location; w.savedView = w.view; return true;
    case 34: r.gotoLocation = w.savedLocation; r.gotoView = w.savedView; return true;
    case 37: r.gotoView = arg(a, 1); return true;
    case 38: return true;  // redraw: the viewer redraws every frame
    case 40: w.lastDestroyed = w.held; setObjectState(w, w.held, 0); w.held = 0; return true;   // 0x15a50
    case 41:   // 0x15ab3: the object destroyed last comes back to the cursor
        if (w.lastDestroyed) w.hold(w.lastDestroyed);
        return true;
    case 15:   // 0x1568a: the character here starts along path a (from its first point)
        w.requestPath = arg(a, 0);
        return true;
    case 16: {   // 0x156b2: weapon class; classes above 30 are kept apart (+0x45)
        int c = arg(a, 0);
        if (c == 0) { w.weaponSecondary = 0; if (w.weaponClass > 30) w.weaponClass = 0; }
        else if (c <= 30) w.weaponClass = c;
        else { w.weaponSecondary = c; if (w.weaponClass == 0) w.weaponClass = c; }
        return true;
    }
    case 19: w.objectUsed = true; return true;          // 0x15579
    case 29: w.endAfterTalk = 2; return true;           // 0x15292: flag 0x1ca433, the end
    case 36: {   // 0x15101: the Spell Book: location 121, the page of the first spell known
        int n = arg(a, 0);
        int v = n >= 1 && size_t(n) <= w.globals.size() ? w.globals[size_t(n - 1)] : 0;
        for (int b = 0; b < 8; b++)
            if (v & (1 << b)) { w.specialPlace = 121; r.gotoLocation = 121; r.gotoView = b + 1; break; }
        return true;
    }
    case 42: case 43: {   // 0x1514b / 0x15174: locations 41 / 123, a view chosen by where you are (0x1519d)
        static const std::vector<std::pair<int, std::vector<int>>> kViews = {
            {1, {100}}, {2, {53}}, {3, {122, 46}}, {4, {37, 36}},
            {5, {31, 32, 40, 42, 33, 34, 35, 43, 38, 39, 45}}, {6, {5, 4, 9, 7, 8, 13, 15, 3, 2, 1}},
            {7, {6, 10, 16, 12, 11, 19, 18, 17, 23, 20, 21, 22, 24, 8, 15}},
            {8, {39, 26, 112, 29, 27, 28, 30, 113, 114, 118, 119, 9, 7}}};
        int view = 1;
        for (auto& [v, locs] : kViews)
            if (std::find(locs.begin(), locs.end(), w.location) != locs.end()) { view = v; break; }
        int to = a.op == 42 ? 41 : 123;
        w.specialPlace = to;
        r.gotoLocation = to;
        r.gotoView = view;
        return true;
    }
    case 44:   // 0x150dd: the argument becomes the current location, the one left the previous;
        // leaving the teleport map (123) that way ends the special place (the map's destinations,
        // COND.POR 61..69, do it first, so their flight plays from A4\ and the game goes on as usual)
        if (w.location == 123) w.specialPlace = 0;
        return true;
    case 51: trial(w, r); return true;
    case 54: {   // 0x14f12: two characters answer, in an order the dice pick
        uint16_t* g35 = &w.globals[34];
        if (w.random(0x100) > 0x80) {
            r.events.push_back({'S', 24, 5}); r.events.push_back({'S', 23, 5});
            *g35 = uint16_t((*g35 | 8) & ~0x10);
        } else {
            r.events.push_back({'S', 23, 6}); r.events.push_back({'S', 24, 6});
            *g35 = uint16_t((*g35 | 0x10) & ~8);
        }
        return true;
    }
    case 55: trialHall(w); return true;
    case 61:   // 0x147ed: the character here gets life a and attacks
        if (w.location >= 1 && size_t(w.location) <= w.monsters.size())
            w.monsters[size_t(w.location - 1)][0x11] = uint8_t(std::min(int(arg(a, 0)), 255));
        w.requestAttack = true;
        return true;
    case 49: w.balance = std::max(0, w.balance - int(arg(a, 0))); return true;
    case 50: w.balance = std::min(256, w.balance + int(arg(a, 0))); return true;
    case 57: w.life = std::min(w.maxLife, w.life + int(int16_t(arg(a, 0)))); return true;
    case 58: if (!w.noDamage) w.life = 0; return true;   // 0x14815; the game loop handles death
    case 23: w.setMonsterActive(w.location, true); return true;   // 0x15350
    case 24: w.setMonsterActive(w.location, false); return true;  // 0x15301
    case 28:   // 0x152c2: animation a + random(4), life - 50, balance - 10 (0x14fd7)
        r.events.push_back({'A', arg(a, 0) + w.random(4), 0});
        if (!w.noDamage) w.life -= 50;
        w.balance = std::max(0, w.balance - 10);
        return true;
    case 46: w.requestKill = true; return true;          // 0x15004: combat event 7
    case 59: w.requestAttack = true; return true;        // 0x14806
    case 62: skipNext = true; return true;
    case 0: return true;   // the dispatch lands on a `ret` (0x179de): nothing
    default: return false;
    }
}

}  // namespace

ScriptResult runScript(const std::vector<Script>& scripts, int number, World& w) {
    ScriptResult r;
    if (number < 1 || size_t(number) > scripts.size()) return r;
    const Script& sc = scripts[size_t(number - 1)];
    bool any = false;
    for (size_t i = 0; i < sc.size(); i++) {
        bool known = true;
        bool ok = test(sc[i].cond, w, known);
        if (!known) r.log.push_back("unsupported condition: " + describeOp(sc[i].cond, false) + " (treated as false)");
        if (!ok) continue;
        any = true;
        bool skipNext = false;
        for (auto& a : sc[i].actions) {
            bool done = act(a, w, r, skipNext);
            r.log.push_back(std::string(done ? "" : "unsupported: ") + describeOp(a, true));
        }
        if (!skipNext) {   // 0x14764: the first matching rule ends the script (carry set)...
            r.matched = true;
            return r;
        }
        i++;               // ...unless opcode 62 asked to skip the following rule
    }
    (void)any;             // running off the end returns "no match" (0x1477c), even after a match
    return r;
}

}  // namespace dl
