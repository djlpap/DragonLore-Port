#!/usr/bin/env python3
"""Dragon Lore condition/action scripts (COND.* files), from TALES.EXE's
interpreter at 0x1473b (rules), 0x14799 (conditions) and 0x147b1 (actions).

  file:    u16 n_scripts, n_scripts x script     (scripts are numbered from 1)
  script:  u16 n_rules, n_rules x rule
  rule:    u16 length (whole rule), u16 condition opcode,
           u16 condition length (incl. itself), condition args (u16 each),
           u16 n_actions, n_actions x action
  action:  u16 length (incl. itself), u16 opcode, args (u16 each)

Opcodes index the table at 0x1c4279: 8 bytes each, {condition handler,
action handler}. Rules are tried in order; the first rule whose condition
holds runs its actions and ends the script, unless an action sets the
"skip next rule" flag (opcode 62), in which case the following rule is
skipped and the script continues.
usage: cond.py FILE [SCRIPT_NUMBER]"""
import struct, sys

def u16(b, o): return struct.unpack_from('<H', b, o)[0]

def _parse_script(d, p):
    """Parses one script at p; returns (rules, end) or raises ValueError."""
    nr = u16(d, p); p += 2
    if nr > 200:
        raise ValueError(f'implausible rule count {nr}')
    rules = []
    for _ in range(nr):
        ln = u16(d, p); end = p + ln
        if ln < 8 or end > len(d):
            raise ValueError(f'bad rule length {ln} at {p}')
        q = p + 2
        cop = u16(d, q); q += 2
        clen = u16(d, q)
        cargs = [u16(d, q + 2 + 2 * i) for i in range((clen - 2) // 2)]
        q += clen
        na = u16(d, q); q += 2; acts = []
        for _ in range(na):
            alen = u16(d, q)
            if alen < 4:
                raise ValueError(f'bad action length {alen} at {q}')
            acts.append((u16(d, q + 2), [u16(d, q + 4 + 2 * i) for i in range((alen - 4) // 2)]))
            q += alen
        if q > end:
            raise ValueError(f'rule at {p}: parts end at {q}, past the rule end {end}')
        # A few rules carry leftover bytes after their last action (editor
        # junk); the interpreter skips them by using the rule length.
        rules.append(dict(cond=(cop, cargs), actions=acts, junk=end - q))
        p = end
    return rules, p

def _parses_to_end(d, p, count):
    try:
        for _ in range(count):
            _, p = _parse_script(d, p)
        return p == len(d)
    except (ValueError, struct.error):
        return False

def parse_file(d, warnings=None):
    """Returns a list of scripts; script = list of rules; rule = dict(cond=(op, args),
    actions=[(op, args)], junk=bytes). If a script is damaged (COND.VID has a
    1024-byte block of junk between scripts 41 and 42), parsing resumes at the
    nearest offset from which the remaining scripts parse exactly to the end of
    the file; a message is appended to `warnings`. For COND.VID this gives the
    same scripts 43-79 as the game's own loader (checked under the emulator);
    script 42 is never used."""
    n = u16(d, 0); p = 2; scripts = []
    for i in range(n):
        try:
            rules, end = _parse_script(d, p)
            scripts.append(rules); p = end
            continue
        except (ValueError, struct.error) as e:
            err = e
        for q in range(p + 1, len(d) - 1):
            if _parses_to_end(d, q, n - i):
                if warnings is not None:
                    warnings.append(f'script {i + 1}: skipped {q - p} bytes of junk at {p}')  # cause: {err}
                p = q
                break
        else:
            raise ValueError(f'script {i + 1}: {err}')
        rules, p = _parse_script(d, p)
        scripts.append(rules)
    if p != len(d):
        raise ValueError(f'scripts end at {p}, file is {len(d)} bytes')
    return scripts

# opcode -> (condition text, action text), from the handlers in TALES.EXE.
# A '?' marks a meaning that is a guess. Args are u16; locations are 1-based
# TMP.GAM numbers, objects are SMALLENG.BIN item numbers.
NAMES = {
    0: ('never (empty rule)', 'nothing (no handler)'),   # only in empty placeholder rules; no handler exists
    1: ('holding object {0} on the cursor (0 = anything)', 'put object {0} on the cursor'),
    2: ('object {0} is gone (state 0)', 'remove object {0} (state 0)'),
    3: ('door {1} of location {0} is closed', 'close door {1} of location {0}'),
    4: ('door {1} of location {0} is open', 'open door {1} of location {0}'),
    5: (None, 'play animation {0}'),
    6: ('global {0} == {1}', 'global {0} = {1}'),
    7: ('global {0} bit {1} clear', 'clear global {0} bit {1}'),
    8: ('global {0} bit {1} set', 'set global {0} bit {1}'),
    9: ('global {0} > {1}', None),
    10: ('global {0} < {1}', None),
    11: ('at location {0} view {1} (0 = any view)', 'go to location {0} view {1}'),
    12: ('cursor is {0} - 1', 'nothing'),
    13: ('obstacle {1} of location {0} present with frame {2}', 'show obstacle {1} of location {0} with frame {2}'),
    14: ('obstacle {1} of location {0} gone', 'remove obstacle {1} of location {0}'),
    15: ('(no test)', 'the character here walks along path {0}'),
    16: ('weapon class == {0}', 'set weapon class {0}'),
    17: ('VID {1} of location {0} is spent (state 1)', 'make VID {1} of location {0} clickable again (state 0)'),
    18: ('VID {1} of location {0} is clickable (state 0)', 'make VID {1} of location {0} spent (state 1)'),
    19: ('always', 'the object is used up'),
    20: (None, 'talk to character {0}'),
    21: (None, 'say line {0}'),
    23: ('never', 'the character here comes back'),
    24: ('the character here is away', 'the character here leaves'),
    25: ('object {0} in its place (state 3)', 'put object {0} back in its place (state 3)'),
    26: (None, 'monster gives object {0} to the satchel'),
    27: ('monster here is {0}', 'set monster here to {0}'),
    28: (None, 'hurt the player: animation {0} + random(4), life - 50, balance - 10'),
    29: (None, 'the end of the game'),
    30: (None, 'set flag 0x1ca441'),
    31: (None, 'clear flag 0x1ca441'),
    32: ('object {0} in the satchel', 'add object {0} to the satchel'),
    33: (None, 'remember position'),
    34: (None, 'return to remembered position'),
    35: (None, 'op35 (refresh, set var +0x01)'),
    36: (None, 'open the Spell Book at the first spell in global {0}'),
    37: (None, 'set view {1}'),
    38: (None, 'redraw view'),
    39: ('holding something on the cursor', None),
    40: (None, 'destroy the object on the cursor'),
    41: (None, 'the object destroyed last comes back to the cursor'),
    42: (None, 'special: location 41 (a map)'),
    43: (None, 'special: location 123 (a map)'),
    44: (None, 'make location {1} the current one (leaving 123, the teleport map, ends the special place)'),
    45: ('holding object {0} and monster here is {1}', 'give object {0} to the monster (state 5)'),
    46: (None, 'the character here dies'),
    47: ('holding something and global {0} < {1}', None),
    48: ('holding an equippable object', None),
    49: (None, 'balance - {0}'),
    50: (None, 'balance + {0}'),
    51: (None, 'the final trial'),
    52: ('balance < {0}', None),
    53: ('balance > {0}', None),
    54: (None, 'two characters answer (random order)'),
    55: (None, 'place the witnesses in the trial hall'),
    56: ('object {0} not in its place', None),
    57: (None, 'life + {0} (up to the maximum)'),
    58: (None, 'life = 0'),
    59: (None, 'the character here attacks'),
    60: ('not at location {0} view {1}', None),
    61: (None, 'the character here gets life {0} and attacks'),
    62: (None, 'skip the next rule'),
}

def fmt(op, args, action):
    name = NAMES.get(op, (None, None))[1 if action else 0]
    if name:
        try:
            return name.format(*args)
        except (IndexError, ValueError):
            pass
    return f'op{op}(' + ', '.join(map(str, args)) + ')'

def dump(scripts, only=None):
    for i, rules in enumerate(scripts, 1):
        if only and i != only:
            continue
        if not rules:
            continue
        print(f'script {i}:')
        for r in rules:
            op, args = r['cond']
            print('  if ' + fmt(op, args, False) + ':')
            for aop, aargs in r['actions']:
                print('      ' + fmt(aop, aargs, True))

if __name__ == '__main__':
    d = open(sys.argv[1], 'rb').read()
    dump(parse_file(d), int(sys.argv[2]) if len(sys.argv) > 2 else None)
