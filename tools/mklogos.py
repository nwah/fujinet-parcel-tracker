#!/usr/bin/env python3
"""Generate src/atari/logo_data.c from logos/*.txt.

Usage: python3 tools/mklogos.py [--logos DIR] [--out FILE]

See the LogoArt comments in src/atari/logo_data.h for what is produced.
Art file format:

    # comment
    slugs: dhl dhl-global-mail
    bg: $1E         # COLPF2 of the header rows
    fg: $10         # COLPF1 (optional without '#' pixels)
    R: $34          # sprite colour for the character 'R'
    art:
    <16 lines of 32 characters: '.' background, '#' foreground, or a
     colour character>
"""

import os
import re
import sys

W = 32
H = 16
UNUSED = 0xFF
MAX_SLOTS = 4


class LogoError(Exception):
    pass


def parse_byte(s, where):
    s = s.strip()
    try:
        if s.startswith("$"):
            v = int(s[1:], 16)
        else:
            v = int(s, 0)
    except ValueError:
        raise LogoError("%s: bad colour value %r" % (where, s))
    if not 0 <= v <= 255:
        raise LogoError("%s: colour value out of range: %r" % (where, s))
    return v


def parse_file(path):
    name = os.path.basename(path)
    with open(path) as f:
        lines = f.read().split("\n")
    slugs = None
    bg = fg = None
    colours = {}
    art = None
    i = 0
    while i < len(lines):
        raw = lines[i]
        i += 1
        text = raw.strip()
        if not text or text.startswith("#"):
            continue
        if text == "art:":
            art = lines[i:i + H]
            rest = lines[i + H:]
            for extra in rest:
                if extra.strip() and not extra.strip().startswith("#"):
                    raise LogoError("%s: more than %d art lines" % (name, H))
            break
        m = re.match(r"^(\S+?)\s*:\s*(.*)$", text)
        if not m:
            raise LogoError("%s:%d: cannot parse %r" % (name, i, text))
        key, val = m.group(1), m.group(2)
        val = re.sub(r"\s+#.*$", "", val).strip()
        where = "%s:%d" % (name, i)
        if key == "slugs":
            slugs = val.split()
            for s in slugs:
                if not re.match(r"^[a-z0-9][a-z0-9-]*$", s):
                    raise LogoError("%s: bad slug %r" % (where, s))
        elif key == "bg":
            bg = parse_byte(val, where)
        elif key == "fg":
            fg = parse_byte(val, where)
        elif len(key) == 1 and key not in ".#":
            colours[key] = parse_byte(val, where)
        else:
            raise LogoError("%s: unknown key %r" % (where, key))
    if art is None:
        raise LogoError("%s: no 'art:' line" % name)
    if not slugs:
        raise LogoError("%s: missing slugs" % name)
    if bg is None:
        raise LogoError("%s: missing bg" % name)
    if len(art) != H:
        raise LogoError("%s: art has %d lines, need %d" % (name, len(art), H))
    for n, row in enumerate(art):
        if len(row) != W:
            raise LogoError("%s: art line %d has %d characters, need %d"
                            % (name, n + 1, len(row), W))
        for ch in row:
            if ch in ".#":
                continue
            if ch not in colours:
                raise LogoError("%s: art line %d: unknown character %r "
                                "(no colour line)" % (name, n + 1, ch))
    has_fg = any("#" in row for row in art)
    if fg is None:
        fg = 0
    return {"name": name, "stem": os.path.splitext(name)[0], "slugs": slugs,
            "bg": bg, "fg": fg, "has_fg": has_fg, "colours": colours,
            "art": art}


def covers(cols):
    """All ways to cover the sorted columns with 8- and 2-wide windows,
    as {(nplayers, nmissiles): [windows]} with window = ('p'|'m', start).
    A window always starts at the leftmost uncovered column (starting
    earlier only covers less)."""
    cols = sorted(cols)
    memo = {}

    def rec(idx):
        if idx == len(cols):
            return {(0, 0): []}
        if idx in memo:
            return memo[idx]
        c = cols[idx]
        res = {}
        for kind, width in (("p", 8), ("m", 2)):
            j = idx
            while j < len(cols) and cols[j] < c + width:
                j += 1
            for (np_, nm), wins in rec(j).items():
                key = (np_ + (kind == "p"), nm + (kind == "m"))
                if key[0] > MAX_SLOTS or key[1] > MAX_SLOTS:
                    continue
                if key not in res:
                    res[key] = [(kind, c)] + wins
        memo[idx] = res
        return res

    return rec(0)


def allocate(logo):
    art = logo["art"]
    colours = logo["colours"]
    # group by colour value
    groups = {}
    for ch, val in colours.items():
        groups.setdefault(val, set())
    for row in art:
        for x, ch in enumerate(row):
            if ch not in ".#":
                groups[colours[ch]].add(x)
    groups = {v: c for v, c in groups.items() if c}
    order = sorted(groups)
    options = []
    for v in order:
        opts = covers(groups[v])
        # missiles need a player slot each: slots = max(np, nm)
        options.append(sorted(opts.items()))

    best = [None]

    def search(i, slots, players, missiles, chosen):
        if slots > MAX_SLOTS:
            return
        if i == len(order):
            cost = (slots, missiles)
            if best[0] is None or cost < best[0][0]:
                best[0] = (cost, list(chosen))
            return
        for (np_, nm), wins in options[i]:
            chosen.append(((np_, nm), wins))
            search(i + 1, slots + max(np_, nm), players + np_,
                   missiles + nm, chosen)
            chosen.pop()

    search(0, 0, 0, 0, [])
    if best[0] is None:
        desc = []
        for v in order:
            xs = sorted(groups[v])
            ranges = []
            s = p = xs[0]
            for x in xs[1:] + [None]:
                if x is not None and x == p + 1:
                    p = x
                    continue
                ranges.append("%d-%d" % (s, p) if s != p else "%d" % s)
                if x is not None:
                    s = p = x
            desc.append("colour $%02X: columns %s" % (v, ", ".join(ranges)))
        raise LogoError("%s: cannot allocate sprites (4 players + 4 missiles "
                        "are not enough):\n  %s" % (logo["name"],
                                                    "\n  ".join(desc)))
    return order, best[0][1]


def encode(logo):
    art = logo["art"]
    colours = logo["colours"]
    order, chosen = allocate(logo)

    pcolor = [0] * 4
    phpos = [UNUSED] * 4
    mhpos = [UNUSED] * 4
    player = [[0] * H for _ in range(4)]
    missile = [0] * H

    slot = 0
    for v, ((np_, nm), wins) in zip(order, chosen):
        k = max(np_, nm)
        pw = [w for w in wins if w[0] == "p"]
        mw = [w for w in wins if w[0] == "m"]
        for n in range(k):
            pcolor[slot + n] = v
        for n, (_, s) in enumerate(pw):
            phpos[slot + n] = s
        for n, (_, s) in enumerate(mw):
            mhpos[slot + n] = s
        for y in range(H):
            for x in range(W):
                ch = art[y][x]
                if ch in ".#" or colours[ch] != v:
                    continue
                done = False
                for n, (_, s) in enumerate(pw):
                    if s <= x < s + 8:
                        player[slot + n][y] |= 0x80 >> (x - s)
                        done = True
                        break
                if done:
                    continue
                for n, (_, s) in enumerate(mw):
                    if s <= x < s + 2:
                        b = 2 * (slot + n) + (1 if x == s else 0)
                        missile[y] |= 1 << b
                        done = True
                        break
                assert done, "pixel not covered"
        slot += k

    glyphs = None
    if logo["has_fg"]:
        glyphs = [0] * 128
        for y in range(H):
            for x in range(W):
                if art[y][x] == "#":
                    cell = (y // 8) * 8 + x // 4
                    sh = 7 - 2 * (x % 4)
                    glyphs[cell * 8 + y % 8] |= (1 << sh) | (1 << (sh - 1))

    # Self-check: rebuild the picture from the encoded data.
    for y in range(H):
        for x in range(W):
            got = None
            for n in range(4):
                if phpos[n] != UNUSED and 0 <= x - phpos[n] < 8 \
                        and player[n][y] & (0x80 >> (x - phpos[n])):
                    got = ("s", pcolor[n])
                    break
                if mhpos[n] != UNUSED and 0 <= x - mhpos[n] < 2:
                    b = 2 * n + (1 if x == mhpos[n] else 0)
                    if missile[y] & (1 << b):
                        got = ("s", pcolor[n])
                        break
            gl = glyphs is not None and bool(
                glyphs[((y // 8) * 8 + x // 4) * 8 + y % 8]
                & (0x80 >> (2 * (x % 4))))
            ch = art[y][x]
            if got is not None:
                assert ch not in ".#" and colours[ch] == got[1], \
                    "%s: mismatch at %d,%d" % (logo["name"], x, y)
                assert not gl, "%s: glyph under sprite at %d,%d" % (
                    logo["name"], x, y)
            elif gl:
                assert ch == "#", "%s: stray glyph at %d,%d" % (
                    logo["name"], x, y)
            else:
                assert ch == ".", "%s: missing pixel at %d,%d" % (
                    logo["name"], x, y)

    return {"pcolor": pcolor, "phpos": phpos, "mhpos": mhpos,
            "player": player, "missile": missile, "glyphs": glyphs}


def hexlist(vals):
    return ", ".join("0x%02X" % v for v in vals)


def emit(logos, encs):
    o = []
    o.append("/* Generated by tools/mklogos.py from logos/<name>.txt. "
             "Do not edit. */\n")
    o.append('#include "logo_data.h"\n')
    for i, (lg, en) in enumerate(zip(logos, encs)):
        if en["glyphs"] is not None:
            o.append("static const uint8_t glyphs_%d[128] = {" % i)
            g = en["glyphs"]
            for c in range(16):
                o.append("    %s%s" % (hexlist(g[c * 8:c * 8 + 8]),
                                       "," if c < 15 else ""))
            o.append("};\n")
    o.append("const LogoArt logo_art[] = {")
    for i, (lg, en) in enumerate(zip(logos, encs)):
        o.append("    /* %s */" % lg["stem"])
        o.append("    {")
        o.append("        0x%02X, 0x%02X," % (lg["bg"], lg["fg"]))
        o.append("        { %s }," % hexlist(en["pcolor"]))
        o.append("        { %s }," % hexlist(en["phpos"]))
        o.append("        { %s }," % hexlist(en["mhpos"]))
        o.append("        {")
        for n in range(4):
            o.append("            { %s }%s" % (hexlist(en["player"][n]),
                                               "," if n < 3 else ""))
        o.append("        },")
        o.append("        { %s }," % hexlist(en["missile"]))
        o.append("        %s" % ("glyphs_%d" % i if en["glyphs"] is not None
                                 else "0"))
        o.append("    }%s" % ("," if i < len(logos) - 1 else ""))
    o.append("};\n")
    o.append("const LogoSlug logo_slugs[] = {")
    entries = []
    for i, lg in enumerate(logos):
        for s in lg["slugs"]:
            entries.append('    { "%s", %d }' % (s, i))
    o.append(",\n".join(entries))
    o.append("};\n")
    o.append("const uint8_t logo_nslugs = %d;" % len(entries))
    return "\n".join(o) + "\n"


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    logos_dir = os.path.join(root, "logos")
    out = os.path.join(root, "src", "atari", "logo_data.c")
    args = argv[1:]
    while args:
        a = args.pop(0)
        if a == "--logos" and args:
            logos_dir = args.pop(0)
        elif a == "--out" and args:
            out = args.pop(0)
        else:
            print("usage: mklogos.py [--logos DIR] [--out FILE]",
                  file=sys.stderr)
            return 2
    try:
        files = sorted(f for f in os.listdir(logos_dir) if f.endswith(".txt"))
        if not files:
            raise LogoError("no *.txt files in %s" % logos_dir)
        logos = [parse_file(os.path.join(logos_dir, f)) for f in files]
        seen = {}
        for lg in logos:
            for s in lg["slugs"]:
                if s in seen:
                    raise LogoError("duplicate slug %r in %s and %s"
                                    % (s, seen[s], lg["name"]))
                seen[s] = lg["name"]
        encs = [encode(lg) for lg in logos]
        text = emit(logos, encs)
    except LogoError as e:
        print("mklogos: %s" % e, file=sys.stderr)
        return 1
    with open(out, "w") as f:
        f.write(text)
    print("mklogos: %d logos, %d slugs -> %s"
          % (len(logos), sum(len(l["slugs"]) for l in logos), out))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
