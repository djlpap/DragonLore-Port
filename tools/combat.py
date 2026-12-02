#!/usr/bin/env python3
"""Combat dice, hit chances and damage of TALES.EXE. Reference for
port/src/combat.cpp; prints the same blow-by-blow report as `dlview fight`.

usage: combat.py DATA_DIR LOCATION_NUMBER [--weapon N | --spell N] [--save DRAGON.Sn]
DATA_DIR holds VARIABLE.MON, VARIABLE.ARM, VARIABLE.OBJ and TMP.GAM."""
import os, struct, sys
import world


class Rng:
    """0x137dd: random(n) is 0..n inclusive. seed = seed * 0xCBD1 + 1 (16 bits),
    starting at 25656 and never reseeded."""
    def __init__(self, seed=25656):
        self.seed = seed

    def next(self, n):
        if n <= 0:
            return 0
        cx, ax = 0xFFFF, n
        while True:
            cx = (cx << 1) & 0xFFFF
            ax >>= 1
            if not ax:
                break
        mask = ~cx & 0xFFFF
        while True:
            prod = self.seed * 0xCBD1
            self.seed = (prod + 1) & 0xFFFF
            v = ((((prod >> 16) & 0xFF) << 8) | (self.seed >> 8)) & mask
            if v <= n:
                return v


def contest(rng, attacker, defender):
    """0x1fa47 / 0x1f9d5: attacker's life + skill must pass 256 after one roll,
    then beat the defender's after another."""
    a, roll = attacker, rng.next(256)
    if a > 256:
        a -= roll
        if a <= 256:
            return False
    else:
        a += roll
        if a <= 256:
            return False
    roll = rng.next(256)
    d = defender - roll if defender > 256 else defender + roll
    return a - d >= 0


def hit_axis(r, length, b0, b1):
    """0x18521, one axis: where a swing's hit rectangle (r, length) struck a
    character box spanning b0..b1 (the game's own rule, not quite the overlap's middle)."""
    if r - b0 >= 0:
        if r + length - b1 < 0:
            return (length >> 1) + r
        return ((b1 - r) & 0xFFFF) // 2 + r
    if r + length - b1 < 0:
        return (length >> 1) + r
    return ((r + length - b0) & 0xFFFF) // 2 + b0


def swing_effect(weapon_record):
    """The weapon's blood splash: the 5th entry at +0x3d, (first frame, frames), 1-based
    in the AR\\ animation; drawn centred on the hit point when a blow does damage."""
    return struct.unpack_from('<HH', weapon_record, 0x3d + 40)


# Magic. 0x177b3..0x17923: spell n (TMP.GAM order: FLOT FIRE POIS GLAC HEAL ELEC POUS
# VENT TELE) needs this bit of script global 15 and these three runes (0 = none).
SPELL_BITS = [0, 0x20, 0x02, 0x08, 0x80, 0x04, 0x01, 0x10, 0x01, 0x40]
SPELL_RUNES = [(0, 0, 0), (2, 1, 1), (1, 2, 1), (1, 4, 3), (1, 3, 4), (2, 3, 0),
               (3, 3, 1), (2, 1, 3), (4, 3, 3), (1, 3, 2)]


def recognise_spell(known, runes):
    for n in range(1, 10):
        if known & SPELL_BITS[n] and tuple(runes) == SPELL_RUNES[n]:
            return n
    return 0


class Game:
    def __init__(self, data, save=None):
        rd = lambda n: open(os.path.join(data, n), 'rb').read()
        mon = rd('VARIABLE.MON')
        self.monsters = [bytearray(mon[2 + 45 * i:2 + 45 * i + 45]) for i in range(struct.unpack_from('<H', mon, 0)[0])]
        arm = rd('VARIABLE.ARM')
        self.weapons = [struct.unpack_from('<4H', arm, 2 + 8 * i) for i in range(struct.unpack_from('<H', arm, 0)[0])]
        obj = rd('VARIABLE.OBJ')
        n = struct.unpack_from('<H', obj, 0)[0]
        self.details = [obj[2 + 11 * n + 41 * i:2 + 11 * n + 41 * i + 41] for i in range(n)]
        self.world = world.parse(rd('TMP.GAM'))
        self.life = self.max_life = self.skill = self.max_skill = 64
        self.weapon_class = 0
        self.mana = self.max_mana = self.magic_skill = self.max_magic_skill = 64
        man = rd('VARIABLE.MAN')   # no count; records from offset 2: cost, damage, ?, COND.MAN script
        self.spells = [struct.unpack_from('<4h', man, o) for o in range(2, len(man) - 7, 8)]
        self.shield = self.armour = 0
        if save:
            v = save[24:24 + 144]
            u = lambda o: struct.unpack_from('<H', v, o)[0]
            self.life, self.max_life, self.skill, self.max_skill = u(0x23), u(0x25), u(0x2b), u(0x2d)
            self.weapon_class = struct.unpack_from('<I', v, 0x41)[0]
            self.mana, self.max_mana = u(0x27), u(0x29)
            self.magic_skill, self.max_magic_skill = u(0x2f), u(0x31)
            self.shield, self.armour = v[0x54], v[0x5d]
            # the save's character records (131 bytes each) replace VARIABLE.MON
            m = save[self.mon_offset(save):]
            cnt = struct.unpack_from('<H', m, 0)[0]
            self.monsters = [bytearray(m[2 + 131 * i:2 + 131 * i + 131]) for i in range(cnt)]

    @staticmethod
    def mon_offset(save):
        """Offset of the MON section in a save (see tools/save.py)."""
        import save as sv
        return sv.parse(save)['mon'][0]

    def weapon_damage(self, cls):
        return self.weapons[cls - 1][1] if 1 <= cls <= len(self.weapons) else 0

    def detail(self, obj):
        return self.details[obj - 1] if 1 <= obj <= len(self.details) else None

    def player_damage(self, rng):
        """0x1fb68."""
        base = self.weapon_damage(self.weapon_class)
        if base == 0:
            return 0
        d = base + rng.next(self.skill // 5)
        if self.max_life < 255:
            self.max_life += 1
        if self.max_skill < 255:
            self.max_skill += 1
        return max(d, 0)

    def regenerate(self):
        """0x1ab9c, every 0.75 s (150 ticks of the 200 Hz timer): mana + 5, magic skill and skill + 1, up to their ceilings
        (+0x29, +0x31, +0x2d). Life is not regenerated; only scripts (opcode 57) heal."""
        self.mana = min(self.mana + 5, self.max_mana) if self.mana != self.max_mana else self.mana
        if self.magic_skill != self.max_magic_skill:
            self.magic_skill = min(self.magic_skill + 1, self.max_magic_skill)
        if self.skill != self.max_skill:
            self.skill = min(self.skill + 1, self.max_skill)

    def pay_spell(self, rng, n):
        """0x1fadb: one roll (unused), then the spell's cost."""
        rng.next(0x80)
        self.mana -= self.spells[n - 1][0] if 1 <= n <= len(self.spells) else 0
        if self.mana < 0:
            self.mana = 0
            return False
        return True

    def spell_hits(self, rng, location):
        """0x1fac5: random(128) is drawn, then 128 (the bound still in bx, not the number) is
        compared with the character's record +0x15: only above 128 is it hurt."""
        rng.next(0x80)
        return 0x80 < self.monsters[location - 1][0x15]

    def spell_damage(self, rng, n):
        """0x1fb68 / 0x1fbcb."""
        d = (self.spells[n - 1][1] if 1 <= n <= len(self.spells) else 0) + rng.next(self.magic_skill // 5)
        if self.max_mana < 255:
            self.max_mana += 1
        if self.max_magic_skill < 255:
            self.max_magic_skill += 1
        return max(d, 0)

    def foe_damage(self, rng, foe_skill, location):
        """0x1fb1d."""
        base = 255 if location == 46 else 20
        d = self.detail(self.monsters[location - 1][0x1f])
        if d and d[0x1c]:
            base = self.weapon_damage(struct.unpack_from('<H', d, 0x1f)[0])
        armour = 0
        d = self.detail(self.armour)
        if d and d[0x12]:
            armour += struct.unpack_from('<H', d, 0x15)[0]
        d = self.detail(self.shield)
        if d and d[0x17]:
            armour += struct.unpack_from('<H', d, 0x1a)[0]
        return max(base + rng.next(foe_skill // 5) - armour, 0)


def fight(g, location, spell=0):
    rec = g.monsters[location - 1]
    if not rec[0]:
        return ['nobody to fight here']
    foe_life, foe_skill = rec[0x11], rec[0x13]
    rng = Rng()
    wc = g.weapon_class
    has = 1 <= wc <= len(g.weapons)
    out = [f'player life {g.life}/{g.max_life} skill {g.skill} weapon {wc} '
           f'(damage {g.weapons[wc - 1][1] if has else 0}, reach {g.weapons[wc - 1][3] if has else 0}); '
           f"{world.name13(g.world['monster_types'][rec[0] - 1], 0)} life {foe_life} skill {foe_skill}"]
    for rnd in range(1, 31):
        line = f'round {rnd}:'
        if spell:
            rune_cost = 5 * sum(1 for r in SPELL_RUNES[spell] if r)
            if g.mana < rune_cost:
                out.append(line + ' out of mana')
                break
            g.mana -= rune_cost
            if not g.pay_spell(rng, spell):
                line += f' not enough mana (mana {g.mana})'
            elif g.spell_hits(rng, location):
                d = g.spell_damage(rng, spell)
                foe_life = max(0, foe_life - d)
                line += f' spell hits -{d} (foe {foe_life}, mana {g.mana})'
            else:
                line += f' resisted (mana {g.mana})'
        elif contest(rng, g.life + g.skill, foe_life + foe_skill):
            d = g.player_damage(rng)
            foe_life = max(0, foe_life - d)
            line += f' you hit -{d} (foe {foe_life})'
        else:
            line += ' you miss'
        if foe_life <= 0:
            out.append(line + '; the foe dies')
            break
        if contest(rng, foe_life + foe_skill, g.life + g.skill):
            d = g.foe_damage(rng, foe_skill, location)
            g.life -= d
            line += f', foe hits -{d} (life {g.life})'
        else:
            line += ', foe misses'
        if g.life <= 0:
            out.append(line + '; you die')
            break
        out.append(line)
    out.append(f'rng seed {rng.seed}, maximum life {g.max_life}, maximum skill {g.max_skill}, '
               f'mana {g.mana}/{g.max_mana}')
    return out


if __name__ == '__main__':
    args = sys.argv[1:]
    weapon = save = None
    spell = 0
    if '--spell' in args:
        i = args.index('--spell'); spell = int(args[i + 1]); del args[i:i + 2]
    if '--weapon' in args:
        i = args.index('--weapon'); weapon = int(args[i + 1]); del args[i:i + 2]
    if '--save' in args:
        i = args.index('--save'); save = open(args[i + 1], 'rb').read(); del args[i:i + 2]
    g = Game(args[0], save)
    if weapon is not None:
        g.weapon_class = weapon
    print('\n'.join(fight(g, int(args[1]), spell)))
