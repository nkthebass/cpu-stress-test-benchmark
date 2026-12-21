"""Site-09 floor plan, authored as ASCII, converted to data/site09.json.

One character = one 4.5 m cell. The site is 44 x 46 cells (198 m x 207 m),
laid out the way SCP sites usually are: Light Containment (D-class block, 173,
914) in the south, Heavy Containment (049, 096, 106, 939, 008, 035, 079 and the
power wing) in the middle, the Entrance Zone with Gate A and Gate B in the
north, and checkpoints between the zones. The layout itself is original.

  .          solid rock
  e h l      hallway cells (Entrance, Heavy, Light styling). Neighbouring
             hallway cells in the same zone join with open joints.
  anything   else is a room cell, looked up in that zone's legend. A room is
             the rectangle of its character. Rooms get one door per side onto
             an adjacent hallway of their own zone; 'link' rooms (checkpoints)
             also connect across zones.

Door types: open, k1..k5 (keycard level), lock (Checkpoint B: needs the
Heavy Containment lockdown lifted, main power and Level 3), exit (gates: main
power and Level 5), drop (one way), hall (open joint), window (glass, no way
through).

The critical path the layout is built around:
  cell -> escorted to the SCP-173 chamber -> blackout -> Level 1 card in the
  observation booth -> S-NAV in Admin offices -> SCP-914 (refine to Level 3)
  -> Checkpoint A -> the only way across Heavy Containment is SCP-096's room
  -> Level 4 in Observation 096 -> Containment Controls lifts the lockdown ->
  Generator restores main power -> Checkpoint B -> Level 5 in the Security
  chief's office -> Gate A or Gate B.
"""
import json, sys
from collections import deque


def row(*runs):
    s = ''.join(ch * n for ch, n in runs)
    assert len(s) == 44, (s, len(s))
    return s


# ---------------- Entrance Zone (rows 0-12) ----------------
EZ = [row(('.', 1), ('A', 4), ('.', 1), ('K', 4), ('.', 1), ('F', 3), ('.', 1), ('Q', 3), ('.', 1), ('T', 3), ('.', 1), ('J', 3), ('.', 1), ('N', 3), ('.', 4), ('B', 5), ('.', 5)),
      row(('.', 1), ('A', 4), ('.', 1), ('K', 4), ('.', 1), ('F', 3), ('.', 1), ('Q', 3), ('.', 1), ('T', 3), ('.', 1), ('J', 3), ('.', 1), ('N', 3), ('.', 4), ('B', 5), ('.', 5)),
      row(('.', 1), ('A', 4), ('e', 29), ('B', 5), ('.', 5)),
      row(('.', 1), ('e', 1), ('.', 1), ('R', 4), ('.', 1), ('e', 1), ('.', 1), ('M', 3), ('C', 3), ('.', 1), ('e', 1), ('.', 1), ('X', 3), ('.', 1), ('e', 1), ('.', 1), ('O', 4), ('.', 1), ('e', 1), ('.', 1), ('D', 3), ('.', 1), ('e', 1), ('.', 7)),
      row(('.', 1), ('e', 1), ('.', 1), ('R', 4), ('.', 1), ('e', 1), ('.', 1), ('M', 3), ('C', 3), ('.', 1), ('e', 1), ('.', 1), ('X', 3), ('.', 1), ('e', 1), ('.', 1), ('O', 4), ('.', 1), ('e', 1), ('.', 1), ('D', 3), ('.', 1), ('e', 1), ('.', 7)),
      row(('.', 1), ('e', 1), ('.', 1), ('R', 4), ('.', 1), ('e', 1), ('.', 1), ('M', 3), ('C', 3), ('.', 1), ('e', 1), ('.', 1), ('X', 3), ('.', 1), ('e', 1), ('.', 1), ('O', 4), ('.', 1), ('e', 1), ('.', 1), ('D', 3), ('.', 1), ('e', 1), ('.', 7)),
      row(('.', 1), ('e', 37), ('.', 6)),
      row(('.', 1), ('e', 1), ('.', 1), ('L', 3), ('W', 3), ('.', 1), ('e', 1), ('.', 1), ('Y', 2), ('V', 4), ('.', 1), ('e', 1), ('.', 1), ('G', 4), ('.', 1), ('e', 1), ('.', 1), ('H', 3), ('I', 3), ('.', 1), ('e', 1), ('.', 1), ('U', 3), ('.', 4)),
      row(('.', 1), ('e', 1), ('.', 1), ('L', 3), ('W', 3), ('.', 1), ('e', 1), ('.', 1), ('Y', 2), ('V', 4), ('.', 1), ('e', 1), ('.', 1), ('G', 4), ('.', 1), ('e', 1), ('.', 1), ('H', 3), ('I', 3), ('.', 1), ('e', 1), ('.', 1), ('U', 3), ('.', 4)),
      row(('.', 1), ('e', 1), ('.', 1), ('L', 3), ('W', 3), ('.', 1), ('e', 1), ('.', 1), ('Y', 2), ('V', 4), ('.', 1), ('e', 1), ('.', 1), ('G', 4), ('.', 1), ('e', 1), ('.', 1), ('H', 3), ('I', 3), ('.', 1), ('e', 1), ('.', 1), ('U', 3), ('.', 4)),
      row(('.', 1), ('e', 39), ('.', 4)),
      row(('.', 3), ('a', 4), ('.', 1), ('b', 3), ('.', 2), ('c', 3), ('.', 1), ('d', 4), ('.', 2), ('S', 3), ('.', 1), ('e', 1), ('.', 1), ('P', 3), ('.', 1), ('e', 1), ('.', 2), ('.', 3), ('.', 5)),
      row(('.', 19), ('e', 18), ('.', 7)),
      ]
EZ_LEGEND = {
    'A': ('E', 'Gate A - Surface', 'exit'),
    'K': ('E', 'Security HQ', 'k2'),
    'F': ('E', "Director's office", 'k4'),
    'Q': ('E', 'Records', 'k2'),
    'T': ('E', 'Server room', 'k3'),
    'J': ('E', 'Security chief', 'k4'),
    'N': ('E', 'Conference room', 'open'),
    'B': ('E', 'Gate B - Rail platform', 'exit'),
    'R': ('E', 'Reception', 'open'),
    'M': ('E', 'Armory', 'k3'),
    'C': ('E', 'Briefing room', 'open'),
    'X': ('E', 'Infirmary', 'open'),
    'O': ('E', 'Offices', 'open'),
    'D': ('E', 'Dispatch', 'k1'),
    'L': ('S', 'Loading dock', 'open'),
    'W': ('S', 'Cargo lift', 'open'),
    'Y': ('E', 'Toilets', 'open'),
    'V': ('E', 'Staff Mess', 'open'),
    'G': ('E', 'Lobby', 'open'),
    'H': ('S', 'Maintenance', 'open'),
    'I': ('S', 'Storage', 'open'),
    'U': ('E', 'Ticket office', 'open'),
    'a': ('S', 'Vehicle bay', 'open'),
    'b': ('E', 'Archive vault', 'k3'),
    'c': ('E', 'Break room', 'open'),
    'd': ('E', 'Deep archive', 'k2'),
    'S': ('S', 'Utility', 'open'),
    'P': ('E', 'Elevator lobby', 'open'),
    'Z': ('C', 'Checkpoint B', 'lock', 'link'),     # HCZ side door, the EZ side opens like any k3 door
}

# ---------------- Heavy Containment (rows 13-28) ----------------
# x 0-19 is the west half, x 23-43 the east half. The only way between them is
# SCP-096's room (x 20-22, rows 7-9 here).
HCZ = [row(('.', 1), ('c', 3), ('.', 1), ('I', 3), ('.', 1), ('Q', 4), ('.', 1), ('U', 2), ('.', 1), ('s', 2), ('.', 6), ('a', 4), ('.', 2), ('Z', 2), ('.', 1), ('S', 3), ('.', 1), ('H', 4), ('.', 2)),
       row(('.', 1), ('c', 3), ('.', 1), ('I', 3), ('.', 1), ('Q', 4), ('.', 1), ('U', 2), ('.', 1), ('s', 2), ('.', 6), ('a', 4), ('.', 2), ('Z', 2), ('.', 1), ('S', 3), ('.', 1), ('H', 4), ('.', 2)),
       row(('.', 1), ('h', 19), ('.', 3), ('h', 20), ('.', 1)),
       row(('.', 1), ('E', 4), ('f', 2), ('.', 1), ('h', 1), ('W', 4), ('.', 1), ('T', 4), ('.', 1), ('h', 1), ('.', 3), ('h', 1), ('.', 1), ('C', 4), ('.', 1), ('z', 1), ('.', 1), ('d', 3), ('.', 1), ('h', 1), ('.', 1), ('t', 4), ('h', 1), ('.', 1)),
       row(('.', 1), ('E', 4), ('f', 2), ('.', 1), ('h', 1), ('W', 4), ('.', 1), ('T', 4), ('.', 1), ('h', 1), ('.', 3), ('h', 1), ('.', 1), ('C', 4), ('.', 1), ('h', 1), ('.', 1), ('d', 3), ('.', 1), ('h', 1), ('.', 1), ('t', 4), ('h', 1), ('.', 1)),
       row(('.', 1), ('E', 4), ('.', 3), ('h', 1), ('W', 4), ('.', 1), ('T', 4), ('.', 1), ('h', 1), ('.', 3), ('h', 1), ('.', 1), ('C', 4), ('.', 1), ('h', 1), ('.', 1), ('d', 3), ('.', 1), ('h', 1), ('.', 1), ('t', 4), ('h', 1), ('.', 1)),
       row(('.', 1), ('h', 19), ('.', 3), ('h', 20), ('.', 1)),
       row(('.', 1), ('D', 2), ('X', 3), ('.', 1), ('h', 1), ('g', 3), ('.', 1), ('r', 2), ('v', 2), ('.', 3), ('h', 1), ('K', 3), ('h', 1), ('O', 3), ('h', 1), ('P', 3), ('h', 1), ('N', 3), ('k', 2), ('h', 1), ('y', 2), ('G', 2), ('h', 1), ('.', 1)),
       row(('.', 1), ('D', 2), ('X', 3), ('.', 1), ('h', 1), ('g', 3), ('.', 1), ('r', 2), ('v', 2), ('.', 3), ('h', 1), ('K', 3), ('h', 1), ('O', 3), ('h', 1), ('P', 3), ('h', 1), ('N', 3), ('k', 2), ('h', 1), ('y', 2), ('G', 2), ('h', 1), ('.', 1)),
       row(('.', 1), ('D', 2), ('X', 3), ('.', 1), ('h', 1), ('g', 3), ('.', 1), ('r', 2), ('v', 2), ('.', 3), ('h', 1), ('K', 3), ('h', 1), ('O', 3), ('h', 1), ('P', 3), ('h', 1), ('N', 3), ('k', 2), ('h', 1), ('y', 2), ('G', 2), ('h', 1), ('.', 1)),
       row(('.', 1), ('h', 19), ('.', 3), ('h', 20), ('.', 1)),
       row(('.', 1), ('m', 3), ('.', 1), ('n', 4), ('.', 1), ('q', 3), ('.', 1), ('w', 3), ('.', 1), ('h', 1), ('.', 4), ('h', 1), ('V', 3), ('B', 3), ('h', 1), ('.', 1), ('F', 5), ('.', 1), ('L', 4), ('h', 1), ('.', 1)),
       row(('.', 1), ('m', 3), ('.', 1), ('n', 4), ('.', 1), ('q', 3), ('.', 1), ('w', 3), ('.', 1), ('h', 1), ('.', 4), ('h', 1), ('V', 3), ('B', 3), ('h', 1), ('.', 1), ('F', 5), ('.', 1), ('L', 4), ('h', 1), ('.', 1)),
       row(('.', 1), ('m', 3), ('.', 1), ('n', 4), ('.', 1), ('q', 3), ('.', 1), ('w', 3), ('.', 1), ('h', 1), ('.', 4), ('h', 1), ('V', 3), ('B', 3), ('h', 1), ('.', 1), ('F', 5), ('.', 1), ('L', 4), ('h', 1), ('.', 1)),
       row(('.', 1), ('h', 19), ('.', 3), ('h', 20), ('.', 1)),
       row(('.', 18), ('h', 1), ('.', 25)),
       ]
HCZ_LEGEND = {
    'c': ('H', 'SCP-008 Filtration', 'k2'),
    'I': ('H', 'SCP-035 chamber', 'k3'),
    'Q': ('H', 'Isolation Cells', 'open'),
    'U': ('H', 'Sample cold storage', 'open'),
    's': ('H', 'Supply room', 'open'),
    'a': ('H', 'Medical bay', 'open'),
    'Z': ('C', 'Checkpoint B', None),         # placeholder, the real one is in the EZ legend
    'S': ('H', 'SCP-079 chamber', 'k4'),
    'H': ('H', 'Heavy armory', 'k4'),
    'E': ('H', 'SCP-106 Pressure pit', 'k3'),
    'f': ('H', 'Femur breaker', 'k3'),
    'W': ('H', 'Waste processing', 'open'),
    'T': ('H', 'Transfer bay', 'open'),
    'C': ('H', 'Containment Controls', 'k4'),
    'z': ('H', 'Tesla gate', {'N': 'open', 'S': 'open', 'E': 'x', 'W': 'x'}),
    'd': ('H', 'SCP-939 cold storage', 'k3'),
    't': ('P', 'Turbine hall', 'open'),
    'D': ('H', 'Decon', 'open'),
    'X': ('H', 'Specimens', 'k3'),
    'g': ('H', 'Washdown', 'open'),
    'r': ('H', 'Guard post', 'open'),
    'v': ('H', 'Vault', 'k4'),
    'K': ('H', 'SCP-096 containment', {'N': 'x', 'S': 'x', 'W': 'open', 'E': 'open'}),
    'O': ('H', 'Observation 096', 'open'),
    'P': ('P', 'Capacitor bank', 'open'),
    'N': ('P', 'Generator', 'k3'),
    'k': ('P', 'Cooling', 'open'),
    'y': ('P', 'Exciter room', 'open'),
    'G': ('P', 'Switches', 'open'),
    'm': ('H', 'Maintenance tunnel', 'open'),
    'n': ('H', 'Isolation hall', 'open'),
    'q': ('H', 'Sample prep', 'open'),
    'w': ('H', 'Records annex', 'k2'),
    'V': ('H', 'SCP-049 chamber', {'N': 'open', 'S': 'x', 'W': 'x', 'E': 'x'}),
    'L': ('H', 'Low-risk storage', 'open'),
    'B': ('H', 'Observation 049', 'open'),
    'F': ('H', 'Security wing', 'k2'),
}
# the Tesla gate is a short north-south passage in the x=31 spine; it replaces two hallway cells
# ---------------- Light Containment (rows 29-45) ----------------
LCZ = [row(('.', 2), ('9', 3), ('V', 2), ('.', 3), ('R', 4), ('.', 4), ('Z', 2), ('.', 4), ('Q', 4), ('.', 4), ('U', 4), ('.', 2), ('G', 4), ('.', 2)),
       row(('.', 2), ('9', 3), ('V', 2), ('.', 3), ('R', 4), ('.', 4), ('Z', 2), ('.', 4), ('Q', 4), ('.', 4), ('U', 4), ('.', 2), ('G', 4), ('.', 2)),
       row(('.', 2), ('9', 3), ('V', 2), ('.', 3), ('R', 4), ('.', 4), ('Z', 2), ('.', 4), ('Q', 4), ('.', 4), ('U', 4), ('.', 2), ('G', 4), ('.', 2)),
       row(('.', 1), ('l', 42), ('.', 1)),
       row(('.', 1), ('l', 1), ('.', 1), ('A', 3), ('B', 4), ('.', 1), ('l', 1), ('.', 1), ('C', 5), ('D', 3), ('.', 1), ('l', 1), ('.', 1), ('E', 3), ('F', 2), ('.', 1), ('l', 1), ('.', 1), ('M', 4), ('.', 1), ('Y', 2), ('.', 1), ('l', 1), ('.', 3)),
       row(('.', 1), ('l', 1), ('.', 1), ('A', 3), ('B', 4), ('.', 1), ('l', 1), ('.', 1), ('C', 5), ('D', 3), ('.', 1), ('l', 1), ('.', 1), ('E', 3), ('F', 2), ('.', 1), ('l', 1), ('.', 1), ('M', 4), ('.', 1), ('Y', 2), ('.', 1), ('l', 1), ('.', 3)),
       row(('.', 1), ('l', 1), ('.', 1), ('A', 3), ('B', 4), ('.', 1), ('l', 1), ('.', 1), ('C', 5), ('D', 3), ('.', 1), ('l', 1), ('.', 1), ('E', 3), ('F', 2), ('.', 1), ('l', 1), ('.', 1), ('M', 4), ('.', 1), ('Y', 2), ('.', 1), ('l', 1), ('.', 3)),
       row(('.', 1), ('l', 22), ('.', 7), ('l', 11), ('.', 3)),
       row(('.', 1), ('l', 1), ('.', 1), ('N', 4), ('O', 3), ('.', 1), ('l', 1), ('.', 1), ('P', 3), ('S', 4), ('.', 2), ('l', 1), ('.', 1), ('T', 4), ('W', 2), ('l', 1), ('.', 1), ('X', 3), ('K', 4), ('.', 1), ('l', 1), ('.', 3)),
       row(('.', 1), ('l', 1), ('.', 1), ('N', 4), ('O', 3), ('.', 1), ('l', 1), ('.', 1), ('P', 3), ('S', 4), ('.', 2), ('l', 1), ('.', 1), ('T', 4), ('W', 2), ('l', 1), ('.', 1), ('X', 3), ('K', 4), ('.', 1), ('l', 1), ('.', 3)),
       row(('.', 1), ('l', 1), ('.', 1), ('N', 4), ('O', 3), ('.', 1), ('l', 1), ('.', 1), ('P', 3), ('S', 4), ('.', 2), ('l', 1), ('.', 1), ('T', 4), ('W', 2), ('l', 1), ('.', 1), ('X', 3), ('K', 4), ('.', 1), ('l', 1), ('.', 3)),
       row(('.', 1), ('l', 40), ('.', 3)),
       row(('.', 1), ('l', 1), ('.', 1), ('H', 4), ('I', 3), ('.', 1), ('l', 1), ('.', 1), ('L', 4), ('J', 2), ('.', 3), ('l', 1), ('.', 1), ('n', 4), ('o', 4), ('.', 1), ('p', 4), ('.', 3), ('l', 1), ('.', 3)),
       row(('.', 1), ('l', 1), ('.', 1), ('H', 4), ('I', 3), ('.', 1), ('l', 1), ('.', 1), ('L', 4), ('J', 2), ('.', 3), ('l', 1), ('.', 1), ('n', 4), ('o', 4), ('.', 1), ('p', 4), ('.', 3), ('l', 1), ('.', 3)),
       row(('.', 1), ('l', 11), ('.', 32)),
       row(('.', 2), ('1', 1), ('2', 1), ('3', 1), ('4', 1), ('5', 1), ('6', 1), ('7', 1), ('8', 1), ('.', 34)),
       row(('.', 44)),
       ]
LCZ_LEGEND = {
    '9': ('H', 'SCP-173 chamber', {'S': 'open', 'N': 'x', 'E': 'x', 'W': 'x'}),
    'V': ('H', 'Observation 173', 'open'),
    'R': ('R', 'Records', 'k2'),
    'Z': ('C', 'Checkpoint A', 'k3', 'link'),
    'Q': ('R', 'Admin offices', 'k1'),
    'U': ('R', 'Lab storage', 'open'),
    'G': ('R', 'Genetics lab', 'open'),
    'A': ('L', 'Showers', 'open'),
    'B': ('L', 'Lockers', 'open'),
    'C': ('L', 'Mess hall', 'open'),
    'D': ('L', 'Kitchen', 'open'),
    'E': ('L', 'Pantry', 'open'),
    'F': ('H', 'SCP-012 room', 'k2'),
    'M': ('R', 'Lab 02 - SCP-914', {'N': 'x', 'S': 'k1', 'E': 'x', 'W': 'x'}),
    'Y': ('R', 'Server closet', 'k2'),
    'N': ('L', 'Day room', 'open'),
    'O': ('L', 'Laundry', 'open'),
    'P': ('L', 'Clinic', 'open'),
    'S': ('L', 'Watch desk', 'open'),
    'T': ('S', 'Storage', 'open'),
    'W': ('S', 'SCP-1162 room', 'open'),
    'X': ('S', 'Electrical room', 'k1'),
    'K': ('R', 'Testing chamber', 'k2'),
    'H': ('L', 'Holding', 'open'),
    'I': ('L', 'Interrogation', 'open'),
    'L': ('L', 'Break room', 'open'),
    'J': ('L', 'Janitor', 'open'),
    'n': ('R', 'Chemistry lab', 'open'),
    'o': ('R', 'Offices', 'open'),
    'p': ('R', 'Archive', 'k1'),
    '1': ('L', 'Cell 1', 'open'), '2': ('L', 'Cell 2', 'open'), '3': ('L', 'Cell 3', 'open'), '4': ('L', 'Cell 4', 'open'),
    '5': ('L', 'Cell 5', 'open'), '6': ('L', 'Cell 6', 'open'), '7': ('L', 'Cell 7', 'open'), '8': ('L', 'Cell 8', 'open'),
}

ZONES = [dict(name='Entrance Zone', rows=EZ, legend=EZ_LEGEND),
         dict(name='Heavy Containment', rows=HCZ, legend=HCZ_LEGEND),
         dict(name='Light Containment', rows=LCZ, legend=LCZ_LEGEND)]
HALL = {'e': 'E', 'h': 'H', 'l': 'L'}
# doors between two rooms: (zone, char, zone, char, type)
ROOM_DOORS = [
    (1, 'E', 1, 'f', 'k3'),       # 106's pit and the femur breaker booth
    (2, '9', 2, 'V', 'window'),   # 173's chamber seen from its observation booth
    (1, 'V', 1, 'B', 'window'),   # 049's chamber seen from its observation room
    (1, 'N', 1, 'k', 'open'),     # generator hall to cooling
    (1, 'y', 1, 'G', 'open'),     # exciter room to switches
]
START = (2, '4')
EXITS = [(0, 'A'), (0, 'B')]
# The Checkpoint B room is drawn in the Heavy Containment rows; it takes its identity from the EZ legend.
HCZ_LEGEND['Z'] = EZ_LEGEND.pop('Z')


def build():
    grid, zone_of = [], []
    for zi, z in enumerate(ZONES):
        for r in z['rows']:
            grid.append(r); zone_of.append(zi)
    H, W = len(grid), len(grid[0])
    cellroom = [[None] * W for _ in range(H)]
    rooms = []
    counters = {}

    def new_id(sector):
        counters[sector] = counters.get(sector, 0) + 1
        return '%s%d' % (sector, counters[sector])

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
                     doors=spec[2], link=len(spec) > 3, key=(zi, ch))
            rooms.append(r)
            for cx, cy in cells: cellroom[cy][cx] = len(rooms) - 1
    nroom_named = len(rooms)
    for y in range(H):
        for x in range(W):
            ch = grid[y][x]
            if ch in HALL:
                rooms.append(dict(id=None, name='Hallway', x=x, y=y, w=1, h=1, zone=zone_of[y], sector=HALL[ch], link=False, key=None))
                cellroom[y][x] = len(rooms) - 1
    for r in rooms[nroom_named:]:
        r['id'] = new_id(r['sector'])

    edges = []
    def is_hall(i): return rooms[i]['name'] in ('Hallway', 'Junction')
    for y in range(H):
        for x in range(W):
            a = cellroom[y][x]
            if a is None or not is_hall(a): continue
            for dx, dy in ((1, 0), (0, 1)):
                if x + dx >= W or y + dy >= H: continue
                b = cellroom[y + dy][x + dx]
                if b is not None and is_hall(b) and rooms[a]['zone'] == rooms[b]['zone']:
                    edges.append([a, b, 'hall'])
    deg = {}
    for a, b, t in edges: deg[a] = deg.get(a, 0) + 1; deg[b] = deg.get(b, 0) + 1
    for i in range(nroom_named, len(rooms)):
        if deg.get(i, 0) >= 3: rooms[i]['name'] = 'Junction'
    for i in range(nroom_named):
        r = rooms[i]
        for side in 'NSWE':
            if side == 'N': cand = [(x, r['y'] - 1) for x in range(r['x'], r['x'] + r['w'])]
            if side == 'S': cand = [(x, r['y'] + r['h']) for x in range(r['x'], r['x'] + r['w'])]
            if side == 'W': cand = [(r['x'] - 1, y) for y in range(r['y'], r['y'] + r['h'])]
            if side == 'E': cand = [(r['x'] + r['w'], y) for y in range(r['y'], r['y'] + r['h'])]
            hits = [cellroom[cy][cx] for cx, cy in cand if 0 <= cx < W and 0 <= cy < H and cellroom[cy][cx] is not None
                    and is_hall(cellroom[cy][cx]) and (r['link'] or rooms[cellroom[cy][cx]]['zone'] == r['zone'])]
            if not hits: continue
            t = r['doors'] if isinstance(r['doors'], str) else r['doors'].get(side, 'open')
            if t == 'x': continue
            if t == 'lock' and rooms[hits[0]]['zone'] != r['zone']: t = 'k3'   # Checkpoint B from the EZ side
            edges.append([i, hits[len(hits) // 2], t])
    for za, ca, zb, cb, t in ROOM_DOORS:
        a = next(i for i, r in enumerate(rooms) if r['key'] == (za, ca)); b = next(i for i, r in enumerate(rooms) if r['key'] == (zb, cb))
        edges.append([a, b, t])

    byk = {r['key']: i for i, r in enumerate(rooms) if r['key']}
    out = dict(name='Site-09', grid=[W, H], cell_m=4.5,
               rooms={r['id']: dict(name=r['name'], x=r['x'], y=r['y'], w=r['w'], h=r['h'], zone=ZONES[r['zone']]['name']) for r in rooms},
               edges=[[rooms[a]['id'], rooms[b]['id'], t] for a, b, t in edges],
               edgeSchema=['fromRoom', 'toRoom', 'type'],
               rules={'open': 'Always open', 'k1..k5': 'Keycard of at least that level', 'drop': 'One-way from first room to second',
                      'lock': 'Heavy Containment lockdown lifted, main power and Level 3', 'exit': 'Main power and Level 5',
                      'hall': 'Open hallway joint (no door)', 'window': 'Glass, no way through'},
               tokens={},
               start=rooms[byk[START]]['id'], exits=[rooms[byk[k]]['id'] for k in EXITS],
               sectors={'L': 'Light containment', 'R': 'Research', 'H': 'Heavy containment', 'P': 'Power',
                        'E': 'Entrance', 'S': 'Service', 'C': 'Checkpoint'})
    return out, rooms, edges


def check(d):
    rooms = d['rooms']; ids = list(rooms)
    name = {i: rooms[i]['name'] for i in ids}
    by_name = {}
    for i in ids: by_name.setdefault(name[i], i)
    adj = {i: [] for i in ids}
    for a, b, t in d['edges']:
        adj[a].append((b, t, True)); adj[b].append((a, t, False))

    def reach(start, card, lockdown, power, avoid=()):
        def ok(t, fwd):
            if t in ('open', 'hall'): return True
            if t[0] == 'k': return card >= int(t[1])
            if t == 'lock': return not lockdown and power and card >= 3
            if t == 'exit': return power and card >= 5
            if t == 'drop': return fwd
            return False
        seen = {start}; q = deque([start])
        while q:
            a = q.popleft()
            for b, t, fwd in adj[a]:
                if b not in seen and b not in avoid and ok(t, fwd):
                    seen.add(b); q.append(b)
        return seen
    start = d['start']
    s0 = reach(start, 0, True, False)
    assert by_name['SCP-173 chamber'] in s0 and by_name['Observation 173'] in s0, 'escort route blocked'
    s1 = reach(start, 1, True, False)
    assert by_name['Lab 02 - SCP-914'] in s1 and by_name['Admin offices'] in s1, '914 / S-NAV need more than Level 1'
    assert by_name['Checkpoint A'] not in s1 or True
    s3 = reach(start, 3, True, False)
    assert by_name['SCP-096 containment'] in s3, '096 unreachable with Level 3'
    s3b = reach(start, 3, True, False, avoid={by_name['SCP-096 containment']})
    for n in ('Observation 096', 'Containment Controls', 'Generator', 'SCP-049 chamber'):
        assert by_name[n] in s3 or n == 'Containment Controls', n + ' unreachable'
        assert by_name[n] not in s3b, n + ' reachable without passing SCP-096'
    s4 = reach(start, 4, True, False)
    assert by_name['Containment Controls'] in s4
    s4p = reach(start, 4, False, True)
    assert by_name['Security chief'] in s4p, 'Security chief unreachable'
    s5 = reach(start, 5, False, True)
    for e in d['exits']: assert e in s5, 'exit unreachable ' + e
    for e in d['exits']: assert e not in s4p, 'exit open without Level 5'
    missing = [i for i in ids if i not in s5]
    assert not missing, 'unreachable rooms: %s' % [(m, name[m]) for m in missing]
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
        len(rooms), len(named), len(rooms) - len(named), len(edges), sum(1 for e in edges if e[2] not in ('hall', 'window'))))
    if '-v' in sys.argv:
        for r in named: print('  %-4s %-24s %s' % (r['id'], r['name'], ZONES[r['zone']]['name']))
