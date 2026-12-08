#!/usr/bin/env python3
"""Builds levels 011-100. A solution is laid out first, then obstacles are added around it.
Every candidate must pass tools/check and differ from all accepted levels.
Usage (from helwan-prism/): make check && python3 tools/generate.py"""
import math, random, subprocess, sys

STEP = {0: (1, 0), 45: (1, 1), 90: (0, 1), 135: (-1, 1), 180: (-1, 0), 225: (-1, -1), 270: (0, -1), 315: (1, -1)}

def seg_dist(p, a, b):
    ex, ey = b[0] - a[0], b[1] - a[1]
    t = max(0, min(1, ((p[0] - a[0]) * ex + (p[1] - a[1]) * ey) / (ex * ex + ey * ey + 1e-9)))
    return math.hypot(p[0] - a[0] - t * ex, p[1] - a[1] - t * ey)

def cross(a, b, c, d):
    def side(p, q, r): return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
    return side(a, b, c) * side(a, b, d) < 0 and side(c, d, a) * side(c, d, b) < 0

def gap(a, b, c, d):
    if cross(a, b, c, d): return 0
    return min(seg_dist(a, c, d), seg_dist(b, c, d), seg_dist(c, a, b), seg_dist(d, a, b))

def edge(p, d):
    dx, dy = STEP[d]
    t = min([(1000 - p[0]) / dx if dx > 0 else -p[0] / dx if dx < 0 else 9999,
             (700 - p[1]) / dy if dy > 0 else -p[1] / dy if dy < 0 else 9999])
    return (p[0] + dx * t, p[1] + dy * t)

class Fail(Exception):
    pass

class Build:
    def __init__(self, rng):
        self.r = rng
        self.nodes, self.segs, self.pieces, self.lines, self.walls = [], [], [], [], []

    def node_ok(self, p):
        return (50 <= p[0] <= 950 and 50 <= p[1] <= 650
                and all(math.dist(p, n) >= 90 for n in self.nodes)
                and all(seg_dist(p, a, b) >= 60 for a, b in self.segs))

    def path_ok(self, a, b):
        return all(seg_dist(n, a, b) >= 60 for n in self.nodes if n != a and n != b)

    def go(self, p, d):
        """next free node straight ahead of p"""
        opts = []
        for k in range(3, 16):
            q = (p[0] + STEP[d][0] * k * 50, p[1] + STEP[d][1] * k * 50)
            if self.node_ok(q) and self.path_ok(p, q):
                opts.append(q)
        if not opts: raise Fail
        q = self.r.choice(opts)
        self.segs.append((p, q))
        self.nodes.append(q)
        return q

    def finish(self, p, d):
        """the beam carries on after p: reserve the way to the edge"""
        e = edge(p, d)
        if math.dist(p, e) > 1:
            if not self.path_ok(p, e): raise Fail
            self.segs.append((p, e))

    def turn(self, d):
        return (d + self.r.choice([90, -90] if d % 90 == 0 else [45, -45])) % 360

    def mirror(self, p, din, dout, kind="mirror"):
        self.pieces.append([kind, p, ((din + dout) / 2) % 180])

    def walk(self, p, d, turns):
        """p is where the beam is; returns (end node, direction) after `turns` mirrors"""
        p = self.go(p, d)
        for _ in range(turns):
            nd = self.turn(d)
            self.mirror(p, d, nd)
            d = nd
            p = self.go(p, d)
        return p, d

    def across(self, length, kinds_taken):
        """a short barrier across one straight stretch of the solution path"""
        order = list(range(len(self.segs)))
        self.r.shuffle(order)
        for i in order:
            a, b = self.segs[i]
            if (a[0] != b[0] and a[1] != b[1]) or math.dist(a, b) < 140 or i in kinds_taken: continue
            if b not in self.nodes: continue
            m = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
            h = length / 2
            c, e = ((m[0], m[1] - h), (m[0], m[1] + h)) if a[1] == b[1] else ((m[0] - h, m[1]), (m[0] + h, m[1]))
            if all(seg_dist(n, c, e) >= 45 for n in self.nodes) and \
               all(gap(c, e, x, y) >= 20 for j, (x, y) in enumerate(self.segs) if j != i):
                kinds_taken.add(i)
                return i, c, e
        raise Fail

def num(v): return ("%g" % v)

def candidate(seed, spec, name, tip):
    r = random.Random(seed)
    b = Build(r)
    f = spec["features"]
    side = r.randrange(4)
    src, d = [((50, r.randrange(2, 13) * 50), 0), ((950, r.randrange(2, 13) * 50), 180),
              ((r.randrange(3, 18) * 50, 50), 90), ((r.randrange(3, 18) * 50, 650), 270)][side]
    src_dir = d
    b.nodes.append(src)
    turns = spec["turns"]
    targets, switches, portals = [], [], []
    taken = set()
    p = src

    p, d = b.walk(p, d, turns[0])

    if "gate" in f:      # tap light off the main beam to feed the switch
        nd = b.turn(d)
        b.mirror(p, d, nd, "split")
        q, qd = b.walk(p, nd, turns[1] % 3)
        switches.append(q); b.finish(q, qd)
        p, d = b.walk(p, d, 1)

    if "portal" in f:
        a_pos = p
        for _ in range(60):
            q = (r.randrange(2, 19) * 50, r.randrange(2, 13) * 50)
            if b.node_ok(q) and math.dist(q, a_pos) > 300: break
        else:
            raise Fail
        b.nodes.append(q)
        portals.append((a_pos, q))
        p, d = b.walk(q, d, max(1, turns[1] - 1))

    if "prism" in f:
        b.pieces.append(["prism", p, 0])
        for off, hue in ((-45, "R"), (0, "G"), (45, "B")):
            q, qd = b.walk(p, (d + off) % 360, spec["arm"] if off else spec["arm"] // 2)
            targets.append((q, hue)); b.finish(q, qd)
    elif "split" in f:
        branches = spec.get("splits", 1)
        for n in range(branches):
            nd = b.turn(d)
            b.mirror(p, d, nd, "split")
            q, qd = b.walk(p, nd, turns[1])
            targets.append((q, "W")); b.finish(q, qd)
            p, d = b.walk(p, d, 0 if n + 1 < branches else turns[2])
        targets.append((p, "W")); b.finish(p, d)
    else:
        targets.append((p, "W")); b.finish(p, d)
        if "relay" in f:  # extra targets that the same beam passes through
            long = [(a, c) for a, c in b.segs if math.dist(a, c) >= 250]
            r.shuffle(long)
            for a, c in long:
                m = (round((a[0] + c[0]) / 100) * 50, round((a[1] + c[1]) / 100) * 50)
                if seg_dist(m, a, c) < 1 and all(math.dist(m, n) >= 75 for n in b.nodes) \
                   and all(seg_dist(m, x, y) >= 60 for x, y in b.segs if (x, y) != (a, c)):
                    targets.append((m, "W")); b.nodes.append(m)
                    break
            else:
                raise Fail

    filters = []
    if "filter" in f:    # repaint the stretch that reaches the last target
        which = max(k for k, (q, _) in enumerate(targets) if any(c == q for _, c in b.segs))
        end = targets[which][0]
        last = [i for i, (a, c) in enumerate(b.segs) if c == end]
        if not last: raise Fail
        i = last[-1]
        a, c = b.segs[i]
        if (a[0] != c[0] and a[1] != c[1]) or math.dist(a, c) < 150: raise Fail
        m = ((a[0] + c[0]) / 2, (a[1] + c[1]) / 2)
        s, t = ((m[0], m[1] - 40), (m[0], m[1] + 40)) if a[1] == c[1] else ((m[0] - 40, m[1]), (m[0] + 40, m[1]))
        if any(gap(s, t, x, y) < 20 for j, (x, y) in enumerate(b.segs) if j != i) or \
           any(seg_dist(n, s, t) < 45 for n in b.nodes): raise Fail
        hue = r.choice("RGBY")
        filters.append((s, t, hue)); taken.add(i)
        targets[which] = (end, hue)
        e = edge(c, (round(math.degrees(math.atan2(c[1] - a[1], c[0] - a[0]))) + 360) % 360)
        if any(n != end and seg_dist(n, c, e) < 45 for n, _ in targets): raise Fail

    gates = []
    if "gate" in f:      # the gate must sit after the tap, on the way to a target
        tap = next(pc[1] for pc in b.pieces if pc[0] == "split")
        start = next(i for i, (a, c) in enumerate(b.segs) if c == tap)
        sw_end = next(i for i, (a, c) in enumerate(b.segs) if c == switches[0])
        for i in range(start):
            taken.add(i)
        for i in range(start, sw_end + 1):
            taken.add(i)
        i, s, t = b.across(90, taken)
        gates.append((s, t))

    shutters = []
    for _ in range(spec.get("shutters", 0)):
        i, s, t = b.across(110, taken)
        vertical = s[0] == t[0]
        shutters.append((s, t, 0 if vertical else 140, 140 if vertical else 0,
                         r.choice([5, 6, 7, 8, 9]), r.randrange(0, 360, 45)))

    # bolted or carried
    for i, pc in enumerate(b.pieces):
        lock = {"M": "M", "R": "R", "X": "R" if i % 2 else "M"}[spec["locks"]]
        if pc[0] == "prism": lock = "M"
        pc.append(lock)

    def clear_of_all(s, t):
        return (all(gap(s, t, x, y) >= 32 for x, y in b.segs) and all(seg_dist(n, s, t) >= 55 for n in b.nodes)
                and all(gap(s, t, x[0], x[1]) >= 30 for x in filters + gates + b.walls))

    for s, t in gates:   # frame the gate
        vertical = s[0] == t[0]
        for end, sign in ((s, -1), (t, 1)):
            for length in (200, 150, 100, 50):
                far = (end[0], end[1] + sign * length) if vertical else (end[0] + sign * length, end[1])
                if all(gap(end, far, x, y) >= 30 for x, y in b.segs) and all(seg_dist(n, end, far) >= 50 for n in b.nodes):
                    b.walls.append((end, far))
                    break

    want = spec["walls"] + len(b.walls)
    for _ in range(600):
        if len(b.walls) >= want: break
        s = (r.randrange(2, 39) * 25, r.randrange(2, 27) * 25)
        length = r.randrange(4, 12) * 25
        t = (s[0] + length, s[1]) if r.random() < 0.5 else (s[0], s[1] + length)
        if t[0] <= 975 and t[1] <= 675 and clear_of_all(s, t):
            b.walls.append((s, t))

    def free_spot(extra=()):
        for _ in range(500):
            q = (r.randrange(2, 39) * 25, r.randrange(2, 27) * 25)
            if all(math.dist(q, n) >= 75 for n in list(b.nodes) + list(extra)) \
               and all(seg_dist(q, x, y) >= 55 for x, y in b.segs) \
               and all(seg_dist(q, x[0], x[1]) >= 45 for x in b.walls + filters + gates):
                return q
        raise Fail

    bombs = []
    if spec.get("bombs"):
        turned = [pc for pc in b.pieces if pc[0] == "mirror"]
        for _ in range(900):
            if len(bombs) >= spec["bombs"]: break
            pc = r.choice(turned)
            wrong = r.choice(list(STEP))
            k = r.randrange(2, 10) * 50
            q = (pc[1][0] + STEP[wrong][0] * k, pc[1][1] + STEP[wrong][1] * k)
            if b.node_ok(q) and all(seg_dist(q, x[0], x[1]) >= 45 for x in b.walls):
                bombs.append(q); b.nodes.append(q)
        if len(bombs) < spec["bombs"]: raise Fail

    starts = []
    for kind, pos, ang, lock in b.pieces:
        if lock == "M":
            q = free_spot(starts)
            starts.append(q)
            a = r.randrange(0, 24) * 7.5
        else:
            q = pos
            a = (ang + r.choice([-1, 1]) * r.choice([30, 45, 60, 75, 90])) % 180
        starts_line = "piece %s %s %s %s %s  %s %s %s" % (
            kind, lock, num(q[0]), num(q[1]), num(a), num(pos[0]), num(pos[1]), num(ang))
        b.lines.append(starts_line)
    for _ in range(spec.get("decoys", 0)):
        q = free_spot(starts)
        starts.append(q); b.nodes.append(q)
        b.lines.append("piece %s M %s %s %s" % (r.choice(["mirror", "split"]), num(q[0]), num(q[1]), num(r.randrange(24) * 7.5)))

    charge = 1.0 if shutters else 0.5
    limit = 45 + 18 * len(b.pieces) - spec["world"] * 2 + (20 if shutters else 0)
    out = ["name " + name, "tip " + tip, "time %d" % max(45, limit), "charge %g" % charge,
           "source %s %s %d" % (num(src[0]), num(src[1]), src_dir)]
    xy = lambda *pts: " ".join(num(v) for q in pts for v in q)
    out += ["wall " + xy(s, t) for s, t in b.walls]
    out += ["filter %s %s" % (xy(s, t), h) for s, t, h in filters]
    out += ["gate %s 1" % xy(s, t) for s, t in gates]
    out += ["switch %s 1" % xy(q) for q in switches]
    out += ["shutter %s %d %d %d %d" % (xy(s, t), dx, dy, per, ph) for s, t, dx, dy, per, ph in shutters]
    out += ["portal " + xy(a, c) for a, c in portals]
    out += ["bomb " + xy(q) for q in bombs]
    out += b.lines
    out += ["target %s %s" % (xy(q), h) for q, h in targets]
    shape = {(k, int(q[0] // 100), int(q[1] // 100)) for k, q, _, _ in b.pieces} | \
            {("t", int(q[0] // 100), int(q[1] // 100)) for q, _ in targets}
    return "\n".join(out) + "\n", shape

# ---- the ten worlds (world 1 is hand made) ----
WORLDS = [
    ("Twins", "Split the beam: every target must shine at once.", ["split"], {}),
    ("Spectrum", "Each colour has its own road.", ["prism"], {}),
    ("Stained Glass", "Mind the glass: some targets only take one colour.", ["filter", "relay"], {}),
    ("Clockwork", "Find the path, then wait for the shutters.", [], {"shutters": 2}),
    ("Minefield", "One careless turn and it blows.", [], {"bombs": 7}),
    ("Wormholes", "In one ring, out of the other, same direction.", ["portal"], {}),
    ("Vaults", "Feed the switch and keep the beam going.", ["gate"], {}),
    ("Alloys", "Old tricks, welded together.", None, {}),
    ("The Summit", "Everything you learned, and spare parts to fool you.", None, {"decoys": 2}),
]
MIX8 = [["split", "filter"], ["portal", "relay"], ["gate", "portal"], ["split", "portal"], ["filter", "portal"],
        ["gate", "filter"], ["prism", "portal"], ["split", "relay"], ["gate", "relay"], ["gate", "prism"]]
MIX9 = [["gate", "split"], ["portal", "prism"], ["gate", "portal", "filter"], ["split", "filter", "portal"],
        ["prism"], ["gate", "split", "portal"], ["portal", "filter", "relay"], ["gate", "prism"],
        ["split", "portal", "relay"], ["gate", "portal", "prism"]]
FIRST = ["Amber", "Silent", "Broken", "Hollow", "Crimson", "Frozen", "Lonely", "Golden", "Twisted", "Hidden"]
LAST = ["Corridor", "Orchard", "Compass", "Labyrinth", "Lantern", "Harbor", "Needle", "Crown", "Mirage"]

def spec_for(w, i):
    """w: 2..10, i: 0..9"""
    title, tip, feats, extra = WORLDS[w - 2]
    if w == 9: feats = MIX8[i]
    if w == 10: feats = MIX9[i]
    hard = i // 4 + (1 if i == 9 else 0)
    base = 2 + hard + (1 if w in (5, 6) else 0)
    s = {"world": w, "features": list(feats), "turns": [min(base, 4), 1 + (i % 2), (i // 3) % 3],
         "locks": "MXRXMXMRXM"[i], "walls": 3 + (w + i) % 5, "arm": 1 if i < 6 else 2, "splits": 2 if i >= 6 else 1}
    s.update(extra)
    if w in (9, 10):
        s["turns"][0] = 1 + i // 4
        if i % 3 == 2: s["shutters"] = 1
        if i % 4 == 1: s["bombs"] = 3
    if w == 2 and i == 9: s["shutters"] = 1
    if "gate" in feats and "filter" in feats: s["shutters"] = 0   # no stretch left for one
    if "gate" in feats and "prism" in feats:   # already crowded: keep the paths short
        s.update(turns=[1, 1, 0], arm=1, walls=3, bombs=0, shutters=0, decoys=min(1, s.get("decoys", 0)))
    if w == 6: s["locks"] = "RRXRRXRXRX"[i]
    return title, tip, s

def shape_of(path):
    out = set()
    for line in open(path):
        w = line.split()
        if w[0] == "piece" and len(w) == 9:
            out.add((w[1], int(float(w[6]) // 100), int(float(w[7]) // 100)))
        elif w[0] == "target":
            out.add(("t", int(float(w[1]) // 100), int(float(w[2]) // 100)))
    return out

def main():
    """no arguments: build 011-100. With numbers: rebuild only those."""
    todo = [int(a) for a in sys.argv[1:]] or list(range(11, 101))
    shapes = [shape_of("levels/%03d.lvl" % n) for n in range(11, 101) if n not in todo]
    for number in todo:
        w, i = (number - 1) // 10 + 1, (number - 1) % 10
        title, tip, spec = spec_for(w, i)
        name = "BOSS - " + title if i == 9 else "%s %s" % (FIRST[(i + w * 3) % 10], LAST[w - 2])
        path = "levels/%03d.lvl" % number
        for tries in range(1, 400001):
            try:
                text, shape = candidate(number * 100003 + tries, spec, name, tip)
            except Fail:
                continue
            if any(len(shape & o) / len(shape | o) > 0.3 for o in shapes):
                continue
            with open(path, "w") as fh:
                fh.write(text)
            if subprocess.run(["tools/check", path], capture_output=True).returncode == 0:
                break
        else:
            sys.exit("could not build level %d %r" % (number, spec))
        shapes.append(shape)
        print(number, name, spec["features"], "tries", tries, flush=True)

main()
