"""Site-09 floor plan, authored as ASCII, converted to data/site09.json.

One character = one 4.5 m cell. The site is 30 x 34 cells (135 m x 153 m),
about the footprint of a generated SCP - Containment Breach facility, and is
laid out the same way SCP sites usually are: Light Containment (D-class block,
173, 914) in the south, Heavy Containment (049, 096, 106, 939, 008, 035, 079,
power plant) in the middle, the Entrance Zone with Gate A and Gate B in the
north, and checkpoints between the zones. The layout itself is original.

  .          solid rock
  e h p l r  hallway cells (Entrance, Heavy, Power, Light, Research styling).
             Neighbouring hallway cells in the same zone join with open joints.
  anything   else is a room cell, looked up in that zone's legend. A room is
             the rectangle of its character. Rooms get one door per side onto
             an adjacent hallway of their own zone; 'gate' rooms (checkpoints)
             also connect across zones.
"""
import json, sys

ZONES = [
 # ---------------- Entrance Zone ----------------
 dict(name='Entrance Zone', rows=[
  ".AAAA.KKKK.FF.QQ.TT.GG.BBBBB..",
  ".AAAA.KKKK.FF.QQ.TT.GG.BBBBB..",
  ".eeeeeeeeeeeeeeeeeeeeeeeeeeee.",
  ".RRReWWMMCCCXXeOOODDeUUUU.e...",
  ".RRReWWMMCCCXXeOOODDeUUUU.e...",
  ".eeeeeeeeeeeeeeeeeeeeeeeeeeee.",
  ".LLLVVeNNNNYJJJeIIHHHHe.PP.e..",
  ".LLLVVeNNNNYJJJeIIHHHHe.PP.e..",
  ".eeeeeeeeeeeeeeeeeeeeeeeeeeee.",
  "..aaaa.bbbb..ZZZ.cccc.ddd.S...",
  "..aaaa.bbbb..ZZZ.cccc.ddd.S...",
 ], legend={
  'A': ('E', 'Gate A - Surface', 'both'),
  'K': ('E', 'Security HQ', 'open'),
  'F': ('E', "Director's office", 'open'),
  'Q': ('E', 'Records', 'open'),
  'T': ('E', 'Server room', 'open'),
  'G': ('E', 'Security chief', 'open'),
  'B': ('E', 'Gate B - Rail platform', 'both'),
  'R': ('E', 'Reception', 'open'),
  'W': ('E', 'Lobby', 'open'),
  'M': ('E', 'Armory', 'id'),
  'C': ('E', 'Briefing room', 'open'),
  'X': ('E', 'Infirmary', 'open'),
  'O': ('E', 'Offices', 'open'),
  'D': ('E', 'Dispatch', 'open'),
  'U': ('E', 'Ticket office', 'open'),
  'L': ('S', 'Loading dock', 'open'),
  'V': ('S', 'Cargo lift', 'open'),
  'N': ('E', 'Staff Mess', 'open'),
  'Y': ('E', 'Toilets', 'open'),
  'J': ('E', 'Deep archive', 'open'),
  'I': ('S', 'Maintenance', 'open'),
  'H': ('S', 'Storage', 'open'),
  'P': ('S', 'Utility', 'open'),
  'a': ('S', 'Vehicle bay', 'open'),
  'b': ('E', 'Archive vault', 'open'),
  'c': ('E', 'Break room', 'open'),
  'd': ('E', 'Janitor', 'open'),
  'Z': ('C', 'Checkpoint B', 'power', 'gate'),
  'S': ('C', 'Crawlway', 'seal', 'gate'),
 }),
 # ---------------- Heavy Containment Zone ----------------
 dict(name='Heavy Containment', rows=[
  ".hhhhhhhhhhhhhhhhhhhhhhhhhhhh.",
  ".aaahEEEEEffffhKKKKKOOOOhCCCC.",
  ".aaahEEEEEffffhKKKKKOOOOhCCCC.",
  ".ccchEEEEEgggghKKKKKSSSShXXXX.",
  ".ccchIIIIJJJJJhVVVDDSSSShXXXX.",
  ".ccchIIIIJJJJJhVVVDDSSSShXXXX.",
  "....hhhhhhhhhhhhhhhhhhhhh.....",
  ".dddhTTTTTUUUUZtttttyyyyhGGG..",
  ".dddhTTTTTUUUUZtttttyyyyhGGG..",
  ".dddhWWWWWQQQQhppppppppphNNN..",
  ".dddhWWWWWQQQQhPPPPPkkkkhNNNm.",
  "....hhhhhhhhhhhPPPPPkkkkhNNNm.",
 ], legend={
  'a': ('H', 'SCP-049 chamber', 'open'),
  'E': ('H', 'SCP-106 Pressure pit', 'open'),
  'f': ('H', 'Femur breaker', 'open'),
  'K': ('H', 'SCP-096 cell', 'open'),
  'O': ('H', 'Observation 096', 'open'),
  'C': ('H', 'Containment Controls', 'open'),
  'c': ('H', 'SCP-008 Filtration', 'open'),
  'g': ('H', 'Washdown', 'open'),
  'S': ('H', 'SCP-079 Scan room', 'open'),
  'X': ('H', 'Specimens', 'open'),
  'I': ('H', 'SCP-035 chamber', 'open'),
  'J': ('H', 'Isolation hall', 'open'),
  'V': ('H', 'Vault', 'id'),
  'D': ('H', 'Decon', 'open'),
  'd': ('H', 'SCP-939 cold storage', 'open'),
  'T': ('H', 'Transfer bay', 'open'),
  'U': ('H', 'Sample cold storage', 'open'),
  'Z': ('H', 'Tesla gate', 'open'),
  't': ('P', 'Turbine hall', 'open'),
  'y': ('P', 'Exciter room', 'open'),
  'G': ('P', 'Switches', 'open'),
  'W': ('H', 'Waste processing', 'open'),
  'Q': ('H', 'Isolation Cells', 'open'),
  'P': ('P', 'Capacitor bank', 'open'),
  'k': ('P', 'Cooling', 'open'),
  'N': ('P', 'Generator', 'id'),
  'm': ('H', 'Drop shaft', {'S': 'drop', 'N': 'x', 'E': 'x', 'W': 'x'}, 'gate'),
 }),
 # ---------------- Light Containment Zone ----------------
 dict(name='Light Containment', rows=[
  ".AAAOOOO.ZZZ.CCCCQQQQ999VVV.l.",
  ".AAAOOOO.ZZZ.CCCCQQQQ999VVV.l.",
  ".llllllllllllllllllllllllllll.",
  ".DDDLLLlRRRRRWWWSSNNlMMMMGGGl.",
  ".DDDLLLlRRRRRWWWSSNNlMMMMGGGl.",
  ".EEEEEElKKKTTIIIBBBBlMMMMFFFl.",
  ".EEEEEElKKKTTIIIBBBBlMMMMFFFl.",
  ".llllllllllllllllllllllllllll.",
  ".HH11223344.UUUU.PPP.XXXXXX.l.",
  ".HH11223344.UUUU.PPP.XXXXXX.l.",
  "..............................",
 ], legend={
  'A': ('S', 'Storage', 'open'),
  'O': ('R', 'Admin offices', 'open'),
  'Z': ('C', 'Checkpoint A', 'id', 'gate'),
  'C': ('H', 'SCP-012 room', 'open'),
  'Q': ('R', 'Records', 'open'),
  '9': ('H', 'SCP-173 chamber', 'open'),
  'V': ('H', 'Observation 173', 'open'),
  'D': ('L', 'Day room', 'open'),
  'L': ('L', 'Lockers', 'open'),
  'R': ('L', 'Roll call', 'open'),
  'W': ('L', 'Watch desk', 'open'),
  'S': ('L', 'Showers', 'open'),
  'N': ('L', 'Linen', 'open'),
  'M': ('R', 'Lab 02 - SCP-914', 'open'),
  'G': ('R', 'Genetics lab', 'open'),
  'E': ('L', 'Mess hall', 'open'),
  'K': ('L', 'Kitchen', 'open'),
  'T': ('L', 'Stores', 'open'),
  'I': ('L', 'Clinic', 'open'),
  'B': ('L', 'Briefing room', 'open'),
  'F': ('R', 'Offices', 'open'),
  'H': ('L', 'Holding', 'open'),
  '1': ('L', 'Cell block A', 'open'),
  '2': ('L', 'Cell block B', 'open'),
  '3': ('L', 'Cell block C', 'open'),
  '4': ('L', 'Cell block D', 'open'),
  'U': ('S', 'Workshop', 'open'),
  'P': ('L', 'Pantry', 'open'),
  'X': ('S', 'Storage depot', 'open'),
 }),
]
HALL = {'e': 'E', 'h': 'H', 'p': 'P', 'l': 'L', 'r': 'R'}
# doors between two rooms: (zone, char, zone, char, type)
ROOM_DOORS = [
 (1, 'E', 1, 'f', 'open'),     # 106's pit and the femur breaker booth
 (1, 'K', 1, 'O', 'open'),     # 096's cell and its observation room
 (1, 'N', 1, 'm', 'open'),     # generator hall to the drop shaft
 (2, '9', 2, 'V', 'open'),     # 173's chamber and its observation room
]
TOKENS = {(2, 'W'): 1, (1, 'V'): 2, (1, 'N'): 4}     # ID, override, power
START = (2, 'H')
EXITS = [(0, 'A'), (0, 'B')]


def build():
    grid, zone_of = [], []
    for zi, z in enumerate(ZONES):
        for row in z['rows']:
            assert len(row) == 30, (z['name'], row, len(row))
            grid.append(row); zone_of.append(zi)
    H, W = len(grid), len(grid[0])
    cellroom = [[None] * W for _ in range(H)]
    rooms = []        # dict(id, name, x, y, w, h, zone, sector, doors, gate, key)
    counters = {}

    def new_id(sector):
        counters[sector] = counters.get(sector, 0) + 1
        return '%s%d' % (sector, counters[sector])

    # rooms
    seen = set()
    for y in range(H):
        for x in range(W):
            ch = grid[y][x]
            if ch == '.' or ch in HALL or (zone_of[y], ch) in seen: continue
            zi = zone_of[y]; seen.add((zi, ch))
            spec = ZONES[zi]['legend'][ch]
            cells = [(xx, yy) for yy in range(H) for xx in range(W) if grid[yy][xx] == ch and zone_of[yy] == zi]
            x0 = min(c[0] for c in cells); x1 = max(c[0] for c in cells); y0 = min(c[1] for c in cells); y1 = max(c[1] for c in cells)
            assert len(cells) == (x1 - x0 + 1) * (y1 - y0 + 1), 'room %s in %s is not a rectangle' % (ch, ZONES[zi]['name'])
            r = dict(id=new_id(spec[0]), name=spec[1], x=x0, y=y0, w=x1 - x0 + 1, h=y1 - y0 + 1, zone=zi,
                     doors=spec[2], gate=len(spec) > 3, key=(zi, ch))
            rooms.append(r)
            for cx, cy in cells: cellroom[cy][cx] = len(rooms) - 1
    nroom_named = len(rooms)
    # hallway cells
    for y in range(H):
        for x in range(W):
            ch = grid[y][x]
            if ch in HALL:
                rooms.append(dict(id=None, name='Hallway', x=x, y=y, w=1, h=1, zone=zone_of[y], sector=HALL[ch], gate=False, key=None))
                cellroom[y][x] = len(rooms) - 1
    for r in rooms[nroom_named:]:
        r['id'] = new_id(r['sector'])

    edges = []
    def is_hall(i): return rooms[i]['name'] in ('Hallway', 'Junction')
    # hallway joints
    for y in range(H):
        for x in range(W):
            a = cellroom[y][x]
            if a is None or not is_hall(a): continue
            for dx, dy in ((1, 0), (0, 1)):
                if x + dx >= W or y + dy >= H: continue
                b = cellroom[y + dy][x + dx]
                if b is not None and is_hall(b) and rooms[a]['zone'] == rooms[b]['zone']:
                    edges.append([a, b, 'hall'])
    # junction names
    deg = {}
    for a, b, t in edges: deg[a] = deg.get(a, 0) + 1; deg[b] = deg.get(b, 0) + 1
    for i in range(nroom_named, len(rooms)):
        if deg.get(i, 0) >= 3: rooms[i]['name'] = 'Junction'
    # room doors onto hallways: one per side, at the middle of the run
    for i in range(nroom_named):
        r = rooms[i]
        for side in 'NSWE':
            if r['x'] is None: continue
            if side == 'N': cand = [(x, r['y'] - 1) for x in range(r['x'], r['x'] + r['w'])]
            if side == 'S': cand = [(x, r['y'] + r['h']) for x in range(r['x'], r['x'] + r['w'])]
            if side == 'W': cand = [(r['x'] - 1, y) for y in range(r['y'], r['y'] + r['h'])]
            if side == 'E': cand = [(r['x'] + r['w'], y) for y in range(r['y'], r['y'] + r['h'])]
            hits = [cellroom[cy][cx] for cx, cy in cand if 0 <= cx < W and 0 <= cy < H and cellroom[cy][cx] is not None
                    and is_hall(cellroom[cy][cx]) and (r['gate'] or rooms[cellroom[cy][cx]]['zone'] == r['zone'])]
            if not hits: continue
            t = r['doors'] if isinstance(r['doors'], str) else r['doors'].get(side, 'open')
            if t == 'x': continue
            edges.append([i, hits[len(hits) // 2], t])     # drop runs from the room outward
    for za, ca, zb, cb, t in ROOM_DOORS:
        a = next(i for i, r in enumerate(rooms) if r['key'] == (za, ca)); b = next(i for i, r in enumerate(rooms) if r['key'] == (zb, cb))
        edges.append([a, b, t])

    byk = {r['key']: i for i, r in enumerate(rooms) if r['key']}
    out = dict(name='Site-09', grid=[W, H], cell_m=4.5,
               rooms={r['id']: dict(name=r['name'], x=r['x'], y=r['y'], w=r['w'], h=r['h'], zone=ZONES[r['zone']]['name']) for r in rooms},
               edges=[[rooms[a]['id'], rooms[b]['id'], t] for a, b, t in edges],
               edgeSchema=['fromRoom', 'toRoom', 'type'],
               rules={'open': 'Always open', 'id': 'Requires ID', 'drop': 'One-way from first room to second',
                      'seal': 'Open until power is on', 'power': 'Requires power', 'both': 'Requires power and override',
                      'hall': 'Open hallway joint (no door)'},
               flags={'ID': 1, 'override': 2, 'power': 4},
               tokens={rooms[byk[k]]['id']: v for k, v in TOKENS.items()},
               start=rooms[byk[START]]['id'], exits=[rooms[byk[k]]['id'] for k in EXITS],
               sectors={'L': 'Light containment', 'R': 'Research', 'H': 'Heavy containment', 'P': 'Power',
                        'E': 'Entrance', 'S': 'Service', 'C': 'Checkpoint'})
    return out, rooms, edges


def check(d):
    """Every room reachable once the three tokens are collected, and both exits reachable in order."""
    rooms = d['rooms']; ids = list(rooms)
    adj = {i: [] for i in ids}
    for a, b, t in d['edges']:
        adj[a].append((b, t, True)); adj[b].append((a, t, False))
    def ok(t, fwd, mask, power):
        return {'open': True, 'hall': True, 'id': mask & 1, 'power': power and mask & 1, 'seal': not power,
                'both': power and mask & 2, 'drop': fwd}[t]
    # phase 1: power off (the generator has not been restarted yet); phase 2: power on
    from collections import deque
    def reach(starts, mask, power):
        seen = set(starts); q = deque(starts); m = mask
        while q:
            a = q.popleft(); m |= d['tokens'].get(a, 0) & (7 if power else 3)
            for b, t, fwd in adj[a]:
                if b not in seen and ok(t, fwd, m, power):
                    seen.add(b); q.append(b)
            if not q:   # a token picked up late can open doors next to rooms already visited
                more = [x for x in seen for b, t, fwd in adj[x] if b not in seen and ok(t, fwd, m, power)]
                for x in set(more): q.append(x)
        return seen, m
    seen1, m1 = reach([d['start']], 0, False)
    gen = [k for k, v in d['tokens'].items() if v == 4][0]
    assert gen in seen1, 'generator unreachable with the power off'
    seen2, m = reach(list(seen1), m1 | 4, True)
    seen = seen1 | seen2
    assert m == 7, 'tokens not all reachable: mask %d' % m
    for e in d['exits']: assert e in seen2, 'exit unreachable ' + e
    missing = [i for i in ids if i not in seen]
    assert not missing, 'unreachable rooms: %s' % missing
    per = {}
    for a, b, t in d['edges']:
        per[a] = per.get(a, 0) + 1; per[b] = per.get(b, 0) + 1
    worst = max(per.items(), key=lambda kv: kv[1])
    assert worst[1] <= 12, 'too many doors on %s (%d)' % worst


if __name__ == '__main__':
    d, rooms, edges = build()
    check(d)
    json.dump(d, open(sys.argv[1], 'w'), indent=1)
    named = [r for r in rooms if r['name'] not in ('Hallway', 'Junction')]
    print('rooms %d (%d named, %d hallway cells), edges %d (%d doors)' % (
        len(rooms), len(named), len(rooms) - len(named), len(edges), sum(1 for e in edges if e[2] != 'hall')))
    for r in named: print('  %-4s %-24s %s' % (r['id'], r['name'], ZONES[r['zone']]['name']))
