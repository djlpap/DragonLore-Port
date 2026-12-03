// Condition/action scripts (COND.* files) and their interpreter.
// TALES.EXE: rule loop 0x1473b, conditions 0x14799, actions 0x147b1, opcode
// table 0x1c4279 ({condition handler, action handler} per opcode).
#pragma once
#include "bytes.h"
#include <functional>
#include <string>
#include <vector>

namespace dl {

struct ScriptOp {
    int op = 0;
    std::vector<uint16_t> args;
};
struct ScriptRule {
    ScriptOp cond;
    std::vector<ScriptOp> actions;
};
using Script = std::vector<ScriptRule>;

// file: u16 n, n scripts; script: u16 rules; rule: u16 length, u16 cond op,
// u16 cond length, args, u16 n actions, actions (u16 length, u16 op, args).
// Scripts are numbered from 1. A damaged region (COND.VID has a 1 KB junk
// block) is skipped by resynchronising; `warnings` says where.
std::vector<Script> parseScripts(Span s, std::vector<std::string>* warnings = nullptr);

// Text for an opcode, as in tools/cond.py.
std::string describeOp(const ScriptOp& o, bool action);

struct World;

// What running a script did, beyond changing the World.
struct ScriptResult {
    bool matched = false;         // a rule's condition held (the engine's carry flag)
    bool skipDefault = false;     // flag 0x1ca441 (opcode 30): don't do the normal action
    std::vector<int> animations;  // animations to play, in order (opcode 5)
    // Animations and speech in script order: kind 'A' (animation a), 'S'
    // (character a says line b; opcode 20 picks the character, 21 the line) or 'M'
    // (opcode 11: the move to location a, view b (0 = the same number) happens here).
    struct Event { char kind; int a, b; };
    std::vector<Event> events;
    int gotoLocation = 0, gotoView = 0;  // opcode 11 / 34 / 37 (0 = unchanged)
    std::vector<std::string> log; // every action executed, and unsupported ones
};

// Runs script `number` (1-based) of `scripts` against `world`.
ScriptResult runScript(const std::vector<Script>& scripts, int number, World& world);

}  // namespace dl
