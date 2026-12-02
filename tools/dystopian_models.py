"""Original architectural meshes for the Dystopian Ambient sky plates.

Axes are right, away from the viewer, and up. The front is usually y=0.
All decoration is depth-tested with the architecture, including light masks.
"""

from dataclasses import dataclass
import math


STEEL = (74, 86, 90)
CONCRETE = (105, 106, 99)
DARK = (35, 45, 49)
TRIM = (110, 117, 114)
GLASS = (26, 40, 46)
OCHRE = (109, 80, 49)
WARM = (230, 0, 0, 0)
COOL = (0, 195, 0, 0)
SERVICE = (0, 0, 204, 0)
BEACON = (0, 0, 0, 255)
OFF = (0, 0, 0, 0)

GLYPHS = {
    "A": ("010", "101", "111", "101", "101"),
    "C": ("011", "100", "100", "100", "011"),
    "D": ("110", "101", "101", "101", "110"),
    "G": ("011", "100", "101", "101", "011"),
    "H": ("101", "101", "111", "101", "101"),
    "L": ("100", "100", "100", "100", "111"),
    "O": ("010", "101", "101", "101", "010"),
    "Q": ("110", "101", "101", "111", "011"),
    "R": ("110", "101", "110", "101", "101"),
    "U": ("101", "101", "101", "101", "111"),
    "0": ("111", "101", "101", "101", "111"),
    "1": ("010", "110", "010", "010", "111"),
    "3": ("110", "001", "010", "001", "110"),
    "7": ("111", "001", "010", "010", "010"),
}


class Mesh:
    def __init__(self):
        self.faces = []

    def face(self, points, material, light=OFF):
        self.faces.append((tuple(points), material, light))

    def prism(self, outline, y, depth, material):
        # Outline is counterclockwise in the x/z plane, outward toward -y.
        front = [(x, y, z) for x, z in outline]
        back = [(x, y + depth, z) for x, z in outline]
        self.face(front, material)
        self.face(back[::-1], material)
        for i in range(len(front)):
            j = (i + 1) % len(front)
            self.face([front[j], front[i], back[i], back[j]], material)

    def box(self, x, y, z, w, d, h, material=STEEL):
        self.prism([(x, z), (x + w, z), (x + w, z + h), (x, z + h)], y, d, material)

    def front(self, x, y, z, w, h, material, light=OFF):
        self.face([(x, y, z), (x+w, y, z), (x+w, y, z+h), (x, y, z+h)], material, light)

    def side(self, x, y, z, d, h, material, light=OFF):
        self.face([(x, y, z), (x, y+d, z), (x, y+d, z+h), (x, y, z+h)], material, light)

    def lathe(self, x, y, rings, material, sides=20):
        loops = [[(x + r*math.cos(i*math.tau/sides), y + r*math.sin(i*math.tau/sides), z)
                  for i in range(sides)] for z, r in rings]
        for bottom, top in zip(loops, loops[1:]):
            for i in range(sides):
                j = (i + 1) % sides
                self.face([bottom[i], bottom[j], top[j], top[i]], material)
        return loops

    def beam(self, a, b, width, material=TRIM):
        # A square section in the front plane, extruded into depth.
        dx, dz = b[0]-a[0], b[2]-a[2]
        length = math.hypot(dx, dz)
        nx, nz = -dz*width/(2*length), dx*width/(2*length)
        self.prism([(a[0]+nx, a[2]+nz), (a[0]-nx, a[2]-nz),
                    (b[0]-nx, b[2]-nz), (b[0]+nx, b[2]+nz)],
                   a[1]-width/2, width, material)

    def antenna(self, x, y, z, height):
        self.box(x-2, y-2, z, 4, 4, 3, DARK)
        self.box(x-.6, y-.6, z+3, 1.2, 1.2, height-3, TRIM)
        self.box(x-2.7, y-1, z+height*.62, 5.4, 2, .9)
        self.front(x-1.2, y-.7, z+height-1.7, 2.4, 2.4, OCHRE, BEACON)


def facade(m, x, y, z, w, d, floors, pitch, bays, material=STEEL, cool=False):
    """Recessed glazing behind raised pilasters and continuous floor edges."""
    m.box(x, y, z, w, d, floors*pitch, material)
    step = w/bays
    for floor in range(floors):
        h = z + floor*pitch
        m.box(x-1, y-1.8, h+.5, w+2, d+2.8, 1.15, TRIM if floor % 4 == 0 else material)
        for bay in range(bays):
            left = x + bay*step
            m.front(left+.8, y-.05, h+pitch*.28, step-1.6, pitch*.48, DARK)
            if (floor*5 + bay*3 + bays) % 11 not in (0, 4, 9):
                m.front(left+step*.22, y-.10, h+pitch*.43, step*.56, pitch*.24,
                        GLASS, COOL if cool or (floor+bay)%7 == 0 else WARM)
                m.front(left+step*.47, y-.15, h+pitch*.38, .55, pitch*.35, DARK)
        for side_bay in range(max(1, round(d/10))):
            dy = y+2+side_bay*8
            if dy+4 < y+d:
                m.side(x+w+.08, dy, h+pitch*.34, 4, pitch*.31, GLASS,
                       COOL if side_bay % 2 else WARM)
    for bay in range(bays+1):
        m.box(x+bay*step-.65, y-2.5, z, 1.35, 2.7, floors*pitch, material)


def plant(m, x, y, z, w=15):
    m.box(x, y, z, w, 9, 6, DARK)
    m.box(x-.8, y-.5, z+5.8, w+1.6, 10.2, 1.1, TRIM)
    for k in range(5):
        m.front(x+1+k*(w-2)/5, y-.1, z+2, (w-2)/6, 2.3, STEEL)
    m.box(x+w*.7, y+6, z+6, 2, 2, 4, STEEL)


def sign(m, text, x, y, z, pixel=1):
    w = len(text)*4*pixel
    m.box(x-2, y-.1, z-2, w+3, 1, 5*pixel+4, DARK)
    for i, letter in enumerate(text):
        for row, line in enumerate(GLYPHS.get(letter, ())):
            for col, value in enumerate(line):
                if value == "1":
                    m.front(x+(i*4+col)*pixel, y-.2, z+(4-row)*pixel,
                            pixel, pixel, OCHRE, SERVICE)


def footing(m, x, y, w, d, h=5):
    m.prism([(x, 0), (x+w, 0), (x+w-3, h), (x+3, h)], y, d, CONCRETE)
    m.box(x-1, y-1, 0, w+2, d+2, 1.6, DARK)


def gantry(m, x, y, z, w, height, d=8):
    for xx in (x, x+w-5):
        footing(m, xx-2, y-2, 9, d+4, 3)
        m.box(xx, y, z, 5, d, height, CONCRETE)
        m.box(xx+1, y-.6, z+3, 1.2, .8, height-4, DARK)
    m.box(x-1, y-1, z+height-2, w+2, d+2, 2, TRIM)
    for i in range(max(1, int(w/8))):
        xx = x+i*8
        m.beam((xx, y, z+height-6), (min(x+w, xx+8), y, z+height-2), .8)
    m.box(x, y, z+height-6, w, 1.2, .9, DARK)
    for xx in range(int(x+5), int(x+w-4), 11):
        m.front(xx, y-1.1, z+height-1.5, 2.7, .65, OCHRE, SERVICE)


def terminal(m, x, z, w, d, h, label, piers=True):
    if piers:
        for dx in (2, w-18):
            footing(m, x+dx-4, 2, 24, d, 7)
            m.prism([(x+dx-2, 0), (x+dx+19, 0), (x+dx+14, z+2), (x+dx+3, z+2)],
                    3, d-4, CONCRETE)
            m.box(x+dx+7, 1.7, 7, 3, 3, z-7, DARK)
            m.front(x+dx+10, 1.6, 9, .9, z-12, OCHRE, SERVICE)
    m.prism([(x+6, z-3), (x+w-5, z-3), (x+w, z+5), (x+w, z+h-4),
             (x+w-5, z+h), (x+4, z+h), (x, z+h-5), (x, z+5)], 0, d, STEEL)
    m.box(x+5, -1, z+2, w-10, 2, 2, DARK)
    m.box(x+5, -.6, z+h-3, w-10, 2, 1.5, TRIM)
    for xx in range(int(x+7), int(x+w-4), 7):
        m.front(xx, -1.15, z+3, 3.3, .85, GLASS, WARM)
    sign(m, label, x+w*.53-len(label)*2*1.05, -.9, z+8, 1.05)
    for yy in range(3, d-1, 6):
        m.side(x+w+.03, yy, z+5, 3, 2, GLASS, COOL)
    plant(m, x+w*.10, 5, z+h, w*.24)
    plant(m, x+w*.71, d*.51, z+h, w*.18)
    m.antenna(x+w*.20, 8, z+h+6, 14)
    m.antenna(x+w*.83, d-4, z+h+6, 9)


def dish(m, x, y, z, radius):
    # Tilted concave reflector with faceted ribs and feed mast.
    rings = []
    for r in (.12, .50, 1):
        rings.append([(x+radius*r*math.cos(a), y+radius*(.48*r*math.sin(a)+.40*r*r),
                       z+radius*(.84*r*math.sin(a)+.18*r*r))
                      for a in (i*math.tau/20 for i in range(20))])
    m.face(rings[0], TRIM)
    for inner, outer in zip(rings, rings[1:]):
        for i in range(20):
            j = (i+1)%20
            points = [inner[i], outer[i], outer[j], inner[j]]
            m.face(points, TRIM if i%4 else STEEL)
            m.face(points[::-1], STEEL)
    m.box(x-1, y-1, z-radius-2, 2, 3, radius+2, TRIM)
    m.box(x-1, y-radius*.36, z-1, 2, radius*.45, 2, DARK)


def dome(m, x, y, z, r, height, glass=False):
    rings = m.lathe(x, y, [(z+height*math.sin(a), r*math.cos(a))
                          for a in (0, .31, .62, .93, 1.24, 1.55)],
                    GLASS if glass else CONCRETE, 24)
    for lower, upper in zip(rings, rings[1:]):
        for i, (a, b) in enumerate(zip(lower, upper)):
            if i%3 == 0:
                # Individual ribs follow the curved envelope in three dimensions.
                j = (i+1)%24
                def along(p, q):
                    return tuple(p[k]+(q[k]-p[k])*.22 for k in range(3))
                def lift(p):
                    return (x+(p[0]-x)*1.018, y+(p[1]-y)*1.018, p[2]+.15)
                m.face([lift(a), lift(along(a, lower[j])), lift(along(b, upper[j])), lift(b)], TRIM)
            elif glass and i%4 != 1:
                j = (i+1)%24
                m.face([(x+(p[0]-x)*1.003, y+(p[1]-y)*1.003, p[2]+.04)
                        for p in (a, lower[j], upper[j], b)], GLASS, (91, 0, 0, 0))


def tank(m, x, y, z, r, h, material=STEEL):
    loops = m.lathe(x, y, [(z, r), (z+1.3, r+.55), (z+2, r), (z+h-2, r),
                          (z+h-1, r+.55), (z+h, r), (z+h+2, r*.78)], material)
    m.face(loops[-1], material)
    m.box(x-1, y-1, z+h+2, 2, 3, 3, TRIM)


def bay(m, x, y, z, w, h, sealed=False):
    # Lit reveals in front of a recessed, segmented door.
    m.box(x, y, z, w, 1, h, DARK)
    m.box(x+2, y-.2, z+1, w-4, 1, h-4, GLASS)
    for i in range(1, 5):
        m.front(x+2, y-.25, z+i*(h-3)/5, w-4, .55, STEEL)
    rim = [(x-1,z), (x-1,z+h-3), (x+4,z+h+2),
           (x+w-4,z+h+2), (x+w+1,z+h-3), (x+w+1,z)]
    for (left, low), (right, high) in zip(rim, rim[1:]):
        m.beam((left,y,low), (right,y,high), 2, TRIM)
    m.front(x+4, y-1.1, z+h-.9, w-8, .9, OCHRE, SERVICE)
    for xx in (x+.4, x+w-1.2):
        m.front(xx, y-1.1, z+1, .8, h-6, OCHRE, SERVICE if sealed else WARM)


def corporate(m):
    footing(m, -8, -2, 68, 38)
    facade(m, 0, 0, 4, 45, 31, 15, 6, 5)
    facade(m, 7, 4, 94, 34, 23, 4, 6, 3)
    facade(m, 40, 7, 4, 12, 23, 13, 7, 2, CONCRETE)
    m.box(40, -4, 8, 6, 5, 91, DARK)
    m.front(42, -4.1, 10, 1.8, 86, OCHRE, SERVICE)
    m.front(44.2, -4.1, 10, .6, 86, TRIM)
    plant(m, 11, 7, 118)
    m.antenna(22, 10, 124, 17)
    m.antenna(37, 16, 118, 10)
    bay(m, 12, -2.4, 4, 13, 12)


def research(m):
    footing(m, -3, -3, 58, 37)
    facade(m, 6, 2, 4, 30, 29, 14, 6, 4, CONCRETE, True)
    for z, x, w in [(12, 0, 50), (40, 3, 46), (69, -1, 42), (88, 6, 34)]:
        facade(m, x, -4, z, w, 28, 2, 5, 5, STEEL, True)
        m.box(x-1, -5, z+9, w+2, 30, 2, CONCRETE)
    m.box(26, 19, 100, 14, 12, 10, DARK)
    m.antenna(33, 24, 110, 19)
    m.antenna(9, 6, 99, 10)


def laboratory(m):
    footing(m, -5, -4, 88, 42)
    for x, z, w, d in [(0, 4, 78, 35), (11, 17, 56, 31), (18, 30, 34, 27), (22, 43, 24, 20)]:
        facade(m, x, z*.14, z, w, d, 2, 6.5, 4, CONCRETE, True)
        m.box(x-1, z*.14-1, z+12, w+2, d+2, 1.8, TRIM)
    m.prism([(2, 1), (9, 1), (24, 55), (18, 55)], -.5, 5, STEEL)
    m.prism([(54, 1), (63, 1), (53, 42), (48, 42)], 1, 5, STEEL)
    bay(m, 28, -.6, 4, 17, 11, True)
    m.antenna(24, 10, 56, 14)
    m.antenna(39, 19, 56, 11)


def quarantine(m):
    terminal(m, 0, 31, 107, 36, 20, "UAC Q7")
    for x in (8, 84):
        m.beam((x, 2, 15), (x+13, 2, 34), 2.6, DARK)
    gantry(m, 103, 12, 0, 37, 30)
    for x in (31, 55, 74):
        m.box(x, 2, 26, 12, 12, 4, DARK)


def archive(m):
    terminal(m, 0, 39, 145, 47, 24, "UAC ARCH 17")
    for x in (0, 116):
        facade(m, x+2, 11, 7, 24, 32, 9, 7, 3, CONCRETE)
        m.antenna(x+11, 21, 71, 17)
    facade(m, 44, 23, 63, 46, 19, 3, 5, 7)
    m.box(49, 31, 0, 49, 11, 42, DARK)
    for x in range(53, 93, 6):
        m.front(x, 30.9, 6, 1.4, 36, OCHRE, SERVICE)
    gantry(m, 62, -7, 0, 89, 13)


def starport(m):
    terminal(m, 0, 24, 121, 46, 23, "UAC CARGO")
    gantry(m, -17, 3, 0, 29, 24)
    facade(m, 86, 25, 47, 24, 17, 3, 5, 3, DARK)
    for x in (12, 88):
        bay(m, x, .8, 2, 15, 12)
    m.antenna(97, 29, 62, 11)


def hangar(m):
    footing(m, -4, -4, 112, 51)
    # The portal remains open until the door at the rear of the building.
    m.prism([(0, 2), (15, 2), (20, 33), (11, 37), (5, 29)], 0, 41, CONCRETE)
    m.prism([(82, 2), (102, 2), (99, 29), (91, 38), (83, 33)], 0, 41, CONCRETE)
    m.prism([(11,29), (92,29), (96,34), (85,43), (21,43), (11,36)], 0, 41, STEEL)
    m.box(13, 36, 2, 79, 6, 30, DARK)
    bay(m, 21, 35, 3, 59, 22)
    for x in range(22, 87, 13):
        m.front(x, -.1, 32, 7, 1, OCHRE, SERVICE)
    sign(m, "UAC H07", 39, -.3, 35, .9)
    plant(m, 35, 12, 43, 26)
    m.antenna(19, 7, 42, 12)
    m.antenna(72, 24, 43, 16)


def habitat(m):
    footing(m, -2, -1, 75, 34)
    facade(m, 0, 0, 3, 63, 30, 8, 6, 9, CONCRETE)
    facade(m, 12, -3, 28, 49, 32, 4, 6, 7)
    facade(m, 43, 10, 52, 20, 18, 4, 5, 3, CONCRETE)
    facade(m, 3, -2, 3, 10, 23, 9, 6, 2, DARK)
    for z in (18, 35, 49):
        m.box(15, -5, z, 47, 6, 2, STEEL)
    bay(m, 20, -1.9, 3, 13, 11)
    plant(m, 22, 9, 52)
    m.antenna(51, 17, 72, 12)


def service(m):
    footing(m, -3, -2, 58, 33)
    facade(m, 0, 0, 4, 48, 28, 3, 6, 5)
    tank(m, 13, 16, 22, 7, 19)
    tank(m, 30, 18, 22, 6, 24)
    plant(m, 21, 5, 22)
    bay(m, 12, -1.9, 4, 19, 11, True)
    m.antenna(44, 6, 22, 16)
    m.box(44, -2, 2, 3, 3, 21, TRIM)


def cooling(m):
    for x, y, r, h in ((48, 21, 20, 62), (0, 0, 27, 83)):
        tank(m, x, y, 0, r+2, 4, CONCRETE)
        for i in range(16):
            a = i*math.tau/16
            m.box(x+r*.88*math.cos(a)-1, y+r*.88*math.sin(a)-1, 3, 2.5, 2.5, 10, TRIM)
        rings = m.lathe(x, y, [(10, r), (h*.27, r*.82), (h*.48, r*.69),
                               (h*.66, r*.64), (h*.82, r*.65), (h, r*.73)], CONCRETE, 26)
        m.face(rings[-1], DARK)
        m.lathe(x, y, [(h-1, r*.73), (h, r*.76), (h+1, r*.75)], TRIM, 26)
        for a in (3.5, 4.6, 5.7, 6.4):
            lx, ly = x+r*.74*math.cos(a), y+r*.74*math.sin(a)
            m.front(lx-.7, ly-.2, h+.6, 1.5, 1.45, OCHRE, BEACON)
        for dx in (-r*.6, -r*.28, r*.20, r*.57):
            m.front(x+dx, y-r-1.4, 5, 2.2, 1.35, OCHRE, SERVICE)
    facade(m, 22, -11, 2, 44, 14, 2, 5, 6)


def reactor(m):
    footing(m, -4, -4, 95, 52)
    tank(m, 45, 23, 5, 25, 33, CONCRETE)
    dome(m, 45, 23, 39, 25, 22)
    facade(m, 3, -1, 4, 79, 18, 4, 6, 9, CONCRETE)
    for x in (6, 23, 65, 79):
        m.box(x, -4, 4, 4, 6, 26, STEEL)
        m.front(x+1.2, -4.1, 7, 1.05, 17, OCHRE, SERVICE)
    tank(m, 80, 39, 4, 6, 39)
    m.antenna(43, 22, 61, 16)
    m.antenna(8, 12, 29, 11)
    bay(m, 43, -2.1, 4, 13, 10, True)


def refinery(m):
    footing(m, -3, -2, 105, 43)
    gantry(m, 1, -3, 0, 93, 19)
    for x, y, r, h in [(10, 12, 7, 49), (30, 10, 8, 68), (50, 19, 5, 61),
                       (68, 19, 8, 78), (86, 30, 4, 101)]:
        tank(m, x, y, 4, r, h)
        for z in (24, h*.67):
            m.lathe(x, y, [(z, r+.2), (z+.5, r+2.2), (z+1.5, r+2.2)], TRIM)
            m.front(x+r*.65, y-r, z+1.4, 1.5, 1.5, OCHRE, SERVICE)
        m.box(x+r+1, y-2, 6, 1.5, 2, h*.74, TRIM)
    for z in (12, 16, 31):
        m.box(7, 4, z, 69, 2.7, 2.4)
        m.box(73, 4, z, 2.7, 18, 2.4, TRIM)
    tank(m, 83, 2, 3, 11, 14)
    m.front(85.3, 25.95, 106, 2, 1.2, OCHRE, BEACON)


def pylon(m):
    for x in (-15, 12):
        footing(m, x, -2, 5, 6, 2)
    levels = [(0, 13), (19, 9), (39, 5), (62, 3), (79, 1)]
    for y in (0, 8):
        for (z, a), (zz, b) in zip(levels, levels[1:]):
            for s in (-1, 1):
                m.beam((s*a,y,z), (s*b,y,zz), 1.3)
                m.beam((s*a,y,z), (-s*b,y,zz), .65, STEEL)
        for z, w in [(37, 23), (52, 27), (65, 17)]:
            m.beam((-w,y,z), (w,y,z), .9)
            m.beam((-w,y,z), (0,y,z+8), .9)
            m.beam((0,y,z+8), (w,y,z), .9)
            for x in (-w, w):
                m.box(x-.4, y, z-4, .8, .9, 4, DARK)
    m.antenna(0, 3, 78, 8)


def radar(m):
    footing(m, -4, -3, 78, 43)
    facade(m, 0, 0, 4, 62, 32, 3, 6, 7)
    tank(m, 21, 17, 22, 13, 6)
    dome(m, 21, 17, 29, 13, 14)
    tank(m, 52, 14, 22, 6, 11)
    dish(m, 52, 15, 44, 12)
    m.antenna(8, 19, 22, 35)
    m.antenna(61, 26, 22, 18)


def mining(m):
    footing(m, -5, -5, 117, 43)
    m.box(4, 0, 3, 27, 18, 7, DARK)
    gantry(m, 45, 3, 0, 36, 44)
    for a, b in [((19,0,12),(58,0,44)), ((19,0,18),(58,0,50))]:
        m.beam(a, b, 2.2, TRIM)
    for i in range(6):
        x, z = 19+i*6, 12+i*5
        m.beam((x,0,z), (x+6,0,z+11), .85, STEEL)
    for y in (-4, 3):
        for i in range(16):
            a, b = i*math.tau/16, (i+1)*math.tau/16
            p = (18+12*math.cos(a), y, 17+12*math.sin(a))
            q = (18+12*math.cos(b), y, 17+12*math.sin(b))
            m.beam(p, q, 2.5, TRIM)
            if i%2==0:
                m.beam((18,y,17), p, 1.1, STEEL)
    facade(m, 52, 0, 43, 23, 16, 2, 6, 3)
    gantry(m, 75, 11, 0, 46, 27)
    m.antenna(61, 7, 55, 17)


def pressure(m):
    footing(m, -4, -4, 118, 45)
    facade(m, 0, 1, 4, 78, 39, 3, 6, 8)
    tank(m, 33, 23, 21, 26, 4, STEEL)
    dome(m, 33, 23, 25, 26, 23, True)
    facade(m, 58, 0, 5, 24, 43, 5, 6, 3, CONCRETE)
    bay(m, 20, -1.6, 3, 25, 16, True)
    sign(m, "UAC L03", 59, -1, 24, .72)
    gantry(m, 82, 12, 0, 39, 15)
    tank(m, 95, 27, 4, 6, 19)
    m.antenna(70, 25, 35, 25)
    m.antenna(76, 33, 35, 18)


def bridge(m):
    gantry(m, 0, 0, 0, 132, 22, 12)
    m.box(-1, 0, 22, 134, 12, 2, DARK)
    for x in (0, 61, 127):
        footing(m, x-2, -2, 9, 15, 4)
        m.box(x, 0, 4, 5, 12, 15, CONCRETE)
        m.antenna(x+2, 4, 24, 9)


def pipes(m):
    gantry(m, 0, 0, 0, 115, 17)
    for y, z in ((0, 16), (4, 18), (8, 16)):
        m.box(-2, y, z, 118, 2.9, 2.9, STEEL)
        for x in (0, 23, 51, 72, 103):
            m.box(x, y-.4, z-.4, 2, 3.7, 3.7, TRIM)
    tank(m, 16, 14, 2, 9, 27)
    tank(m, 89, 14, 2, 11, 36)


@dataclass(frozen=True)
class Model:
    build: object
    title: str
    profiles: tuple
    landmark: bool = False
    # Normalized sprite coordinates of the source for local haze or smoke.
    glow: tuple = (.50, .70, .34, .10)
    smoke: tuple = (0, 0)


# Profile IDs match the runtime configuration. Order supplies the stable atlas IDs.
MODELS = (
    Model(corporate, "Corporate megatower", (4,), True, (.72, .56, .08, .36)),
    Model(research, "Asymmetrical research skyscraper", (3, 4)),
    Model(laboratory, "Stepped brutalist laboratory", (3,), True),
    Model(quarantine, "Elevated quarantine station", (3,), True, (.49, .43, .32, .09)),
    Model(archive, "Archival complex", (4,), True, (.47, .43, .33, .10)),
    Model(starport, "Military starport terminal", (2,), True, (.53, .45, .35, .11)),
    Model(hangar, "Heavy cargo hangar", (2,), True, (.47, .61, .25, .12)),
    Model(habitat, "Habitat megablock", (4,)),
    Model(service, "Industrial service block", (2, 3, 4, 5, 6)),
    Model(cooling, "Cooling tower complex", (5,), True, (.40, .83, .28, .09), (.33, .22)),
    Model(reactor, "Reactor building", (5,), True),
    Model(refinery, "Refinery and smokestacks", (5,), True, (.47, .70, .31, .12), (.82, .12)),
    Model(pylon, "Transmission pylon", (5,)),
    Model(radar, "Radar and communications facility", (2, 3, 6), True),
    Model(mining, "Excavation and mining outpost", (2, 6), True),
    Model(pressure, "Pressure-sealed habitat", (6,), True, (.38, .73, .17, .13)),
    Model(bridge, "Elevated service corridor", (2, 3, 4, 6)),
    Model(pipes, "Industrial pipe rack", (2, 5)),
)
