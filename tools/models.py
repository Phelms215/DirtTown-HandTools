"""Makes the models and the store items. usage: models.py <mod folder> <folder of the SDK example>
hand_tools_models/ gets what the mod draws, official/hand_tools/ the two items for the game's own store. Metres, +x left, +y up, +z forward."""
import math, os, sys
import numpy as np
from meshkit import Part, write_mesh
WOOD, STEEL, DARK, BLACK, TRAY, YELLOW, TREAD = (170, 128, 78), (178, 184, 188), (52, 54, 58), (28, 28, 30), (38, 104, 72), (246, 196, 40), (40, 40, 42)
V = lambda *a: np.array(a, float); R = .20
SOIL = dict(
    sand=(.88, .78, .51), gravel=(.56, .56, .55), clay=(.59, .38, .28),
    snow=(.93, .95, .98), duff=(.36, .25, .17), topsoil=(.36, .25, .17), moraine=(.45, .38, .29),
    dirt=(.59, .38, .28), quartz_gravel=(.88, .88, .88), rusty_ore=(.66, .27, .13), rusty_ore_2=(.66, .27, .13),
    blue_ore_2=(.22, .40, .68), asphalt=(.22, .22, .22), wet_concrete=(.44, .45, .45))

def shovel(p, up=0):
    """Along z, the blade ahead, its middle at 0: 1.42 m from the grip to the point."""
    at = lambda t, x=0, o=0: V(x, o + up, t - .15)
    p.tube(at(-.42), at(.50), .017, WOOD, 10); p.tube(at(.44), at(.62), .022, DARK, 10, .016)
    for e in (1, -1): p.tube(at(-.42), at(-.50, e * .055), .012, DARK, 8); p.tube(at(-.50, e * .055), at(-.545, e * .055), .012, DARK, 8)
    p.tube(at(-.54, -.065), at(-.54, .065), .015, BLACK, 10)
    prof = [(.56, .10), (.62, .115), (.74, .115), (.80, .085), (.845, .02)]
    for (t0, w0), (t1, w1) in zip(prof, prof[1:]):
        for e in (1, -1):
            a = [at(t0, 0, -.022), at(t0, e * w0, .008), at(t1, e * w1, .008), at(t1, 0, -.018)]; o = [v - V(0, .005, 0) for v in a]
            p.convex([a, o] + [[a[i], a[(i + 1) % 4], o[(i + 1) % 4], o[i]] for i in range(4)], STEEL)
def heap(p, col):
    at = lambda t, x=0, o=0: V(x, o, t - .15)
    L = [at(.58, -.09, .0), at(.58, .09, .0), at(.80, .07, .0), at(.80, -.07, .0)]
    top = [at(.63, -.045, .085), at(.63, .045, .085), at(.74, .04, .075), at(.74, -.04, .075)]
    p.convex([L, top] + [[L[i], L[(i + 1) % 4], top[(i + 1) % 4], top[i]] for i in range(4)], col)
F = [V(x, .36, z - .55) for x, z in ((.20, -.24), (.20, .36), (-.20, .36), (-.20, -.24))]
T = [V(x, .66, z - .55) for x, z in ((.34, -.36), (.34, .70), (-.34, .70), (-.34, -.36))]
GRIP = V(.28, .6257, -1.6735)
def barrow(g):
    """Stands on its legs, the wheel's foot at 0, the handles toward -z."""
    def sheet(loop, inward):
        n = np.cross(loop[1] - loop[0], loop[2] - loop[0]); n /= np.linalg.norm(n); n = n if np.dot(n, inward) > 0 else -n
        o = [v - n * .006 for v in loop]; g.convex([loop, o] + [[loop[i], loop[(i + 1) % 4], o[(i + 1) % 4], o[i]] for i in range(4)], TRAY)
    mid = V(0, .6, -.45); sheet(F, V(0, 1, 0)); A = V(0, R, 0)
    for i in range(4): j = (i + 1) % 4; sheet([F[i], F[j], T[j], T[i]], mid - (F[i] + F[j] + T[i] + T[j]) / 4); g.tube(T[i], T[j], .012, TRAY, 8)
    for s in (1, -1):
        k = V(s * .24, .34, -.37)
        e = GRIP * (s, 1, 1)
        u = e - k
        u /= np.linalg.norm(u)
        g.tube((s * .085, R, 0), k, .020, WOOD, 8)
        g.tube(k, e - u * .07, .022, WOOD, 8)
        g.tube(e - u * .07, e + u * .09, .026, BLACK, 10)
        at = lambda z: k + (e - k) * ((-.37 - z) / (-.37 - e[2]))
        g.tube(at(-.65), (s * .25, .02, -.77), .014, DARK, 8)
        g.tube((s * .25, .02, -.77), at(-.97), .014, DARK, 8)
        g.box((s * .25, .012, -.77), (.035, .012, .05), DARK)
        g.tube((s * .085, R, 0), (s * .13, .355, -.15), .012, DARK, 8)
    g.tube((-.25, .16, -.805), (.25, .16, -.805), .010, DARK, 8); g.tube((-.10, R, 0), (.10, R, 0), .012, STEEL, 8)
def wheel(w):
    w.tube((-.042, 0, 0), (.042, 0, 0), R - .012, BLACK, 28); w.tube((-.046, 0, 0), (.046, 0, 0), .11, YELLOW, 20)
    for s in (1, -1): w.box((s * .047, 0, 0), (.003, .075, .012), DARK); w.box((s * .047, 0, 0), (.0025, .012, .075), DARK)
    for i in range(20):
        t = i * math.pi / 10
        y, z = (R - .012) * math.sin(t), (R - .012) * math.cos(t)
        w.tube((-.038, y, z), (.038, y, z), .010, TREAD, 5)
def load(p, col):
    """A full tray: its floor is at 0 0 0."""
    o = V(0, .365, -.49)
    at = lambda i, k: F[i] + (T[i] - F[i]) * k
    L = [at(i, .9) * (.97, 1, 1) - o for i in range(4)]
    low = [at(i, .02) * (.97, 1, 1) - o for i in range(4)]
    c = sum(L) / 4; top = [c + (v - c) * (.45, 1, .5) + V(0, .11, 0) for v in L]
    p.convex([low, top] + [[low[i], low[(i + 1) % 4], L[(i + 1) % 4], L[i]] for i in range(4)] + [[L[i], L[(i + 1) % 4], top[(i + 1) % 4], top[i]] for i in range(4)], col)

def ring(p):                                                         # where the shovel is aimed
    at = [V(.24 * math.cos(t), 0, .24 * math.sin(t)) for t in (i * math.pi / 10 for i in range(21))]
    for a, b in zip(at, at[1:]): p.tube(a, b, .010, (90, 225, 255), 5)
def lump(p):                                                         # a broken piece of concrete, 24 x 20 x 34 cm
    low = [V(-.10, -.10, -.15), V(.11, -.10, -.13), V(.10, -.10, .15), V(-.11, -.10, .12)]
    top = [V(-.07, .08, -.13), V(.08, .10, -.15), V(.11, .06, .11), V(-.06, .09, .16)]
    sides = [[a, b, d] for i in range(4) for a, b, d in ((low[i], low[(i + 1) % 4], top[(i + 1) % 4]), (low[i], top[(i + 1) % 4], top[i]))]
    p.convex([low, [top[0], top[1], top[2]], [top[0], top[2], top[3]]] + sides, (150, 151, 150))
def bucket(p):                                                       # of the SDK's example, its middle at 0
    p.tube((0, -.16, 0), (0, .14, 0), .11, STEEL, 20, .145); p.tube((0, .14, 0), (0, .15, 0), .13, (138, 139, 138), 20)
    at = [V(.145 * math.cos(t), .14 + .13 * math.sin(t), 0) for t in (i * math.pi / 10 for i in range(11))]
    for a, b in zip(at, at[1:]): p.tube(a, b, .005, DARK, 6)
def standing(p):                                                     # the store's barrow, its wheel on it
    barrow(p); p.tube((-.042, R, 0), (.042, R, 0), R, BLACK, 24); p.tube((-.046, R, 0), (.046, R, 0), .11, YELLOW, 20)

# An item in the game's own format. Bodies: what is solid, as (half size, middle)
ITEM = '''# Written by tools/models.py. +x left, +y up, +z forward, the ground at y = 0.
name = "{title}"

[model]
file = "{name}.mesh"
color = [0.62, 0.65, 0.67]

[hooks]
bar = [0, 0.8, 0]
ear_x = 0.5
seat_radius = 0.05

[[body]]
name = "thing"
part = "body"
mass = {kg}
center_of_mass = {middle}
inertia_box = {inertia}
friction = 1.0
damping = {{ linear = 0.05, angular = 0.35 }}
shape = [
  {{ box = {box}, at = {at} }},
]

[[recovery]]
body = "thing"
side = "left"
at = {eye}
through = [1.0, 0.0, 0.0]
drawn = false
name = "lifting eye"
'''
MOD = '''format = 2
id = "hand_tools"
name = "Hand Tools"
author = "Phelms215"
version = 1
'''

def main(mod, example):
    models, store = os.path.join(mod, 'hand_tools_models'), os.path.join(mod, 'official', 'hand_tools')
    for d in (models, store): os.makedirs(d, exist_ok=True)
    def save(folder, name, shape, *a):
        p = Part('body'); shape(p, *a); return write_mesh(os.path.join(folder, name + '.mesh'), [p])
    save(models, 'shovel', shovel); save(models, 'barrow', barrow); save(models, 'barrow_wheel', wheel)
    save(models, 'aim', ring); save(models, 'lump', lump); save(models, 'load_concrete', load, (138, 139, 138))
    save(models, 'nothing', lambda p: p.box((0, 0, 0), (.0005,) * 3, DARK))
    for name, c in SOIL.items():
        color = tuple(int(255 * v) for v in c)
        save(models, 'load_' + name, load, color)
        if name not in ('asphalt', 'wet_concrete'): save(models, 'heap_' + name, heap, color)
    os.makedirs(example, exist_ok=True); save(example, 'bucket', bucket)
    items = ''
    def item(name, title, shape, **k):
        nonlocal items
        save(store, name, *shape); items += f'\n[[item]]\nid = "{name}"\nfile = "{name}.toml"\n'
        with open(os.path.join(store, name + '.toml'), 'w') as f: f.write(ITEM.format(name=name, title=title, **k))
    item('hand_tools_shovel', 'Shovel', (shovel, .06), kg=5, middle=[0, .06, 0], inertia=[.1, .3, .1], box=[.11, .05, .7], at=[0, .05, 0], eye=[.05, .1, 0])
    item('hand_tools_wheelbarrow', 'Wheelbarrow', (standing,), kg=28, middle=[0, .33, -.7], inertia=[.4, .4, .4], box=[.33, .33, .86], at=[0, .33, -.8], eye=[.3, .66, 0])
    with open(os.path.join(store, 'mod.toml'), 'w') as f: f.write(MOD + items)

if __name__ == '__main__': main(*sys.argv[1:3])
