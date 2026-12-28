"""대파 궁수 애니메이션: 뿌리로 종종걸음, 머리 잎에서 화살을 뽑아 쏜다. 잎 셋은 물리로 따로 논다 (그림은 cast.pa 와 같다)"""
import math, numpy as np
import cv2
import draw as D
import kong_anim as K
from draw import INK, WHITE, WOOD, GREEN, POT, S
from kong_anim import key, rot, seed, FPS
sin, cos, pi = math.sin, math.cos, math.pi
SIZE, OX, OY = 640, 190, 250
BX, BY, TALL, HALF = 146., 252., 166., 36.
FLOOR = 270.
LEAVES = (([(122, 96), (96, 66), (82, 20), (104, 30), (130, 62), (142, 88)], (131, 96), -1.),
          ([(150, 92), (158, 48), (186, 8), (192, 34), (182, 68), (168, 98)], (161, 96), 1.),
          ([(128, 98), (130, 44), (144, 12), (158, 40), (162, 98)], (146, 98), .15))
ROOTS = (122, 137, 153, 168)
GRIP, REST = (240., 180.), (98., 216.)
HITAT = 16


def base():
    s = K.base()
    s.update(bow=(GRIP, .06), pull=0., arrow=0, back=REST, onstring=False, leaf=[0., 0., 0.], roots=None, loose=None, wink=False, air=0.)
    return s


def B(s, P):
    P = np.atleast_2d(np.array(P, float))
    sy = s["sy"]
    sx = s["sx"] or 1 / sy ** .8
    h = (BY - P[:, 1]) / TALL
    x = (P[:, 0] - BX) * sx + s["bend"] * np.sign(h) * h * h * 58
    y = -(BY - P[:, 1]) * sy
    c, q = cos(s["lean"]), sin(s["lean"])
    return np.c_[BX + s["x"] + c * x - q * y, BY - s["bob"] + q * x + c * y]


def leaf_shape(i, a):
    """잎 하나: 끝으로 갈수록 더 휜다"""
    P, root, _ = LEAVES[i]
    P = np.array(P, float)
    d = np.clip((root[1] - P[:, 1]) / 85, 0, 1)
    return np.vstack([rot([q], a * (.35 + .9 * u), *root) for q, u in zip(P, d)])


def draw_arrow(p, tail, a, long=112):
    T = lambda P: rot(P, a, 0, 0, *tail)
    p.line(T([(0, 0), (long, 0)]), w=7, curve=False, wob=0)
    p.shape(T([(long + 16, 0), (long - 6, -10), (long - 6, 10)]), POT, w=5.5, curve=False, wob=0)
    p.shape(T([(-6, -10), (20, -8), (28, 0), (20, 8), (-6, 10), (2, 0)]), GREEN, w=5, curve=False, wob=0)


def draw_bow(p, G, a, pull):
    """활 (손 = 활대 가운데). 시위를 잡은 자리를 돌려준다"""
    T = lambda P: rot(P, a, 0, 0, *G)
    f = pull * .13
    limb = T([(-32 - f, -58 + f), (-6, -31), (0, 0), (-6, 31), (-32 - f, 58 - f)])
    nock = T([(-32 - pull, 0)])[0]
    p.line([limb[0], nock, limb[-1]], w=4.5, curve=False, wob=0)
    p.line(limb, w=16, wob=0)
    p.line(limb, w=6, color=WOOD, wob=0)
    return nock


def arm(p, s, shoulder, H, elbow):
    C = B(s, [shoulder])[0]
    d = np.array(H) - C
    n = np.array([-d[1], d[0]]) / (np.hypot(*d) + 1e-6)
    p.line([C, (C + H) / 2 + n * elbow, H], wob=0)
    D.fist(p, *H)


def face(p, s):
    lx, ly = s["look"]
    for i, (ex, ey) in enumerate(((135 + lx, 152 + ly), (169 + lx, 155 + ly))):
        eye = "shut" if s["wink"] and i == 0 else s["eye"]
        L = lambda *P: p.line(B(s, P), w=6, curve=False, wob=0)
        if eye == "dot":
            q = np.linspace(0, 2 * pi, 24)[:-1]
            P = B(s, np.c_[ex + 6.5 * np.cos(q) * (1 + .25 * (1 - s["lid"])), ey + max(.28, s["lid"]) * 6.5 * np.sin(q)])
            cv2.fillPoly(p.c, [(p.tf(P) * S).astype(np.int32)], INK + (255,))
        elif eye == "shut":
            L((ex - 7, ey + 1), (ex + 7, ey + 1))
        elif eye == "pinch":
            d = -1 if i == 0 else 1
            L((ex + 7 * d, ey - 7), (ex - 5 * d, ey), (ex + 7 * d, ey + 7))
        elif eye == "dead":
            L((ex - 6, ey - 6), (ex + 6, ey + 6)); L((ex - 6, ey + 6), (ex + 6, ey - 6))
        elif eye == "spin":
            a = s.get("spin", 0)
            p.line(B(s, [(ex + (1 + r) * cos(a + r), ey + (1 + r) * sin(a + r)) for r in np.linspace(0, 8.5, 16)]), w=4, wob=0)
    mx, my = 154 + lx * .7, 174 + ly * .7
    if s["mouth"] == "flat":
        p.line(B(s, [(mx - 9, my), (mx + 1, my - 1), (mx + 10, my + 1)]), w=6.5, wob=0)
    elif s["mouth"] == "grit":
        p.line(B(s, [(mx - 12, my + 3), (mx - 6, my - 3), (mx, my + 3), (mx + 6, my - 3), (mx + 12, my + 3)]), w=6, curve=False, wob=0)
    elif s["mouth"] == "open":
        p.shape(B(s, [(mx - 8, my - 5), (mx + 9, my - 5), (mx + 11, my + 10), (mx + 1, my + 15), (mx - 9, my + 9)]), INK, w=4, wob=0)
    elif s["mouth"] == "wave":
        p.line(B(s, [(mx - 13, my), (mx - 6, my - 4), (mx, my + 1), (mx + 6, my + 4), (mx + 13, my)]), w=6, wob=0)


def frame(s):
    p = D.Pen(1, size=SIZE)
    p.M = np.array([[1, 0, OX], [0, 1, OY], [0, 0, 1.]])
    wide = 52 * s["shw"] * max(.45, 1 - max(0, s["bob"]) / 170)
    p.dot(BX + s["x"] + s.get("shx", 0), 272, wide, INK, 4.5)
    for f in s["fx"]:
        if f[0] == "starb":
            K.star(p, *f[1:])
    # 뿌리 넷
    for i, x in enumerate(ROOTS):
        h = B(s, [(x, 244)])[0]
        if s["flocal"]:
            k = s.get("kick", 0)
            e = B(s, [(x + (x - 145) * .5 + k * (6 if i % 2 else -6), 274 - 3 * abs(k))])[0]
        else:
            e = np.array(s["roots"][i] if s["roots"] else (x + (x - 145) * .38 + s["x"] * .55, FLOOR - 1 - s["air"]))
        m = (h + e) / 2 + [-(x - 145) * .10, 2]
        p.line([h, m, e], w=6.5, wob=0)
    hidden = s["arrow"] > 0                            # 화살을 뽑고 당기는 팔은 몸 뒤로: 얼굴을 가리지 않는다
    if hidden:
        G = B(s, [s["bow"][0]])[0]
        hand = rot([(-32 - s["pull"], 0)], s["bow"][1] + s["lean"] * .5, 0, 0, *G)[0] if s["onstring"] else B(s, [s["back"]])[0]
        arm(p, s, (128, 176), hand, -14)
    # 잎 (몸 뒤)
    for i in range(3):
        if i == 2 and s["loose"] is not None:
            x, y, a = s["loose"]
            seed(p, 20 + i)
            p.shape(rot(LEAVES[2][0], a, 146, 55, x - 146, y - 55), GREEN, wob=.5)
            continue
        seed(p, 20 + i)
        p.shape(B(s, leaf_shape(i, s["leaf"][i])), GREEN, wob=.5)
    seed(p, 3)
    p.shape(B(s, [(114, 92), (146, 86), (178, 92), (181, 130), (182, 170), (186, 228), (148, 254), (110, 230), (112, 170), (113, 130)]))
    seed(p, 4)
    p.line(B(s, [(114, 112), (146, 120), (178, 110)]), w=6)
    face(p, s)
    if s["bat"] is not None:                       # 놓친 활
        draw_bow(p, s["bat"][:2], s["bat"][2], 0)
        for sh, h in (((178, 186), (196, 214)), ((116, 190), (104, 150))):
            arm(p, s, sh, B(s, [h])[0], 5)
    else:
        G, a = s["bow"]
        G = B(s, [G])[0]
        a += s["lean"] * .5
        back = B(s, [s["back"]])[0]
        if s["arrow"] == 2:                          # 시위에 건 화살
            tail = rot([(-32 - s["pull"], 0)], a, 0, 0, *G)[0]
            draw_arrow(p, tail, a)
        nock = draw_bow(p, G, a, s["pull"])
        arm(p, s, (180, 184), G, 7)
        if s["onstring"]:
            back = nock
        if s["arrow"] == 1:                          # 손에 든 화살
            draw_arrow(p, back, s["aa"])
        if hidden:
            D.fist(p, *back)
        else:
            arm(p, s, (118, 188), back, s["elbow"])
    for f in s["fx"]:
        if f[0] == "star":
            K.star(p, *f[1:])
        elif f[0] == "puff":
            p.dot(f[1], f[2], f[3], INK); p.dot(f[1], f[2], max(0, f[3] - 4), (240, 232, 214))
        elif f[0] == "line":
            p.line([f[1], f[2]], w=f[3], curve=False, wob=0)
    return p.out()


def leaves(st, loop, k=(300., 260., 210.), c=(9., 8., 6.5), push=1.):
    """잎 = 머리에 꽂힌 용수철. 머리가 움직이면 뒤늦게 따라오고, 쿵 내려앉으면 바깥으로 벌어진다"""
    n = len(st)
    H = np.array([B(s, [(146, 88)])[0] for s in st])
    A = [s["lean"] + s["bend"] * .7 for s in st]
    sub, dt = 10, 1 / FPS / 10
    a, v = [0.] * 3, [0.] * 3
    for r in range(4 if loop else 1):
        out = []
        for i in range(n):
            j, h = ((i + 1) % n, (i - 1) % n) if loop else (min(i + 1, n - 1), max(i - 1, 0))
            acc = (H[j] - 2 * H[i] + H[h]) * FPS * FPS
            aa = (A[j] - 2 * A[i] + A[h]) * FPS * FPS
            for z in range(3):
                side = LEAVES[z][2]
                drive = -.011 * acc[0] * push - .30 * aa * push + side * .006 * -acc[1] * push
                drive = float(np.clip(drive, -260, 260))
                for _ in range(sub):
                    v[z] += (-k[z] * a[z] - c[z] * v[z] + drive) * dt
                    a[z] += v[z] * dt
            out.append([float(np.clip(q, -1.0, 1.0)) for q in a])
    for i, (s, o) in enumerate(zip(st, out)):
        f = 1 if loop else min(1, (n - 1 - i) / 4)
        s["leaf"] = [q + w * f for q, w in zip(s["leaf"], o)]
        s["x"] += s.get("shake", 0)
    return st


def walk(n=24):
    """종종걸음: 뿌리 넷이 차례로 물결친다. 걸음마다 몸이 통통"""
    st = []
    for t in range(n):
        ph = t / n
        s = base(); w = 4 * pi * ph
        s["bob"] = 7 + 6 * cos(w - 1.0); s["sy"] = 1 + .055 * cos(w - .8)
        s["lean"] = .09 + .05 * sin(2 * pi * ph + .4); s["bend"] = .10 * sin(2 * pi * ph - .7); s["x"] = 2.5 * sin(2 * pi * ph + .3)
        s["roots"] = []
        for i, x in enumerate(ROOTS):
            fx, fy, _ = K.step(ph + (0, .5, .06, .56)[i], 0, 27, 17)
            s["roots"].append((x + (x - 145) * .22 + fx, fy + 1))
        s["bow"] = ((GRIP[0] + 4 * sin(2 * pi * ph - .4), GRIP[1] + 5 * cos(w - 1.6)), .06 + .10 * sin(2 * pi * ph - .9))
        s["back"] = (REST[0] - 12 * sin(2 * pi * ph - .3), REST[1] - 8 * abs(sin(2 * pi * ph - .3)))
        st.append(s)
    return leaves(st, True)


def attack(n=36):
    """잎에서 화살을 뽑아 → 걸고 → 몸째 휘어 당기고 → 부들부들 → 핑"""
    st = []
    for t in range(n):
        s = base()
        s["lean"] = float(key(t, (0, 0), (3, .05), (7, -.02), (13, -.20, "s"), (15.4, -.23), (16.6, .16, "o"), (19, .04), (22, .07), (30, 0)))
        s["bend"] = float(key(t, (0, 0), (7, 0), (13, -.42, "s"), (15.4, -.46), (16.5, .40, "o"), (18.5, -.16), (21, .08), (24, 0)))
        s["sy"] = float(key(t, (0, 1), (2.5, .92), (4.5, 1.06, "o"), (8, .97), (13, 1.05), (15.4, 1.06), (16.6, .84, "o"), (19, 1.06), (22, .98), (26, 1)))
        s["x"] = float(key(t, (0, 0), (13, -7, "s"), (15.4, -8), (17, -20, "o"), (22, -18), (30, 0)))
        hop = float(key(t, (15.8, 0), (17.2, 11, "o"), (19, 0, "i")))
        s["bob"] = s["air"] = hop
        tr = float(key(t, (9, 0), (12, 1), (15, 1), (15.6, 0)))
        s["shake"] = tr * 1.8 * (1 if t % 2 else -1)
        G = key(t, (0, GRIP), (5, (238, 176)), (9, (258, 162), "s"), (13, (284, 158)), (15.4, (288, 157)), (16.4, (258, 162), "o"), (19, (244, 160)), (27, (240, 170)), (34, GRIP))
        s["bow"] = (tuple(G), float(key(t, (0, .06), (4, .22), (9, -.03), (15.6, -.02), (16.6, .30, "o"), (19, -.05), (22, .05), (30, .06))))
        s["pull"] = float(key(t, (0, 0), (7.6, 0), (13, 58, "s"), (15.5, 63), (16, -14, "l"), (17, 10), (18, -7), (19, 4), (20, 0)))
        s["back"] = key(t, (0, REST), (3, (134, 66), "s"), (4, (134, 62)), (6.4, (150, 96), "o"), (7.6, (206, 158)), (15.8, (150, 158)), (16.6, (70, 142), "o"), (20, (72, 150)), (28, (96, 206)), (34, REST))
        s["onstring"] = 7.6 <= t < 16
        s["elbow"] = float(key(t, (0, 5), (3, 16), (8, -12), (15, -16), (17, 8), (30, 5)))
        s["arrow"] = 1 if 3 <= t < 7.6 else 2 if 7.6 <= t < 16 else 0
        s["aa"] = float(key(t, (3, -1.35), (4.5, -1.2), (7.5, -.05)))
        s["wink"] = 9 <= t < 16
        s["look"] = (float(key(t, (0, 0), (2, -4), (4, -4), (8, 5), (30, 0))), float(key(t, (0, 0), (2, -6), (4, -6), (7, 0))))
        s["mouth"] = "grit" if 10 <= t < 16 else "open" if 16 <= t < 20 else "flat"
        s["lid"] = float(key(t, (23, 1), (24.5, .1), (26, 1)))
        if 1 <= t <= 6:                                # 가운데 잎을 헤집는다
            s["leaf"] = [-.28 * sin(pi * (t - 1) / 6), .20 * sin(pi * (t - 1) / 6), .5 * sin((t - 1) * 1.9) * (1 - (t - 1) / 7)]
        if t >= HITAT and t - HITAT < 5:
            g = t - HITAT
            c = B(s, [(262, 158)])[0]
            for z in (-.75, 0., .75):
                r0, r1 = 26 + 9 * g, 26 + 9 * g + [22, 24, 16, 9, 4][g]
                s["fx"].append(("line", (c[0] + r0 * cos(z), c[1] + r0 * sin(z)), (c[0] + r1 * cos(z), c[1] + r1 * sin(z)), [6, 6, 5, 4.5, 4][g]))
        if 19 <= t < 25:
            g = (t - 19) / 6
            s["fx"] += [("puff", 98 - 18 * g, 266 - 5 * g, 8 * (1 - g) + 1), ("puff", 168 + 18 * g, 266 - 5 * g, 8 * (1 - g) + 1)]
        st.append(s)
    return leaves(st, False)


def hit(n=18):
    st = []
    for t in range(n):
        s = base()
        s["x"] = float(key(t, (0, -6), (2.5, -24, "o"), (6, -22), (14, 0), (18, 0)))
        s["lean"] = float(key(t, (0, -.12), (2.5, -.34, "o"), (9, .12), (13, -.03), (18, 0)))
        s["sy"] = float(key(t, (0, .74), (3, 1.10, "o"), (6, 1.), (8.5, .88), (12, 1.04), (18, 1)))
        s["bend"] = float(key(t, (0, .6), (3, -.55, "o"), (7, .34), (11, -.12), (15, 0)))
        s["eye"] = "pinch" if t < 9 else "dot"; s["lid"] = float(key(t, (9, .1), (11, 1))); s["mouth"] = "open" if t < 9 else "flat"
        s["back"] = key(t, (0, (92, 206)), (3, (66, 150), "o"), (9, (96, 220)), (18, REST))
        s["bow"] = (tuple(key(t, (0, (236, 176)), (3, (246, 138), "o"), (9, (238, 188)), (18, GRIP))), float(key(t, (0, .1), (3, -.5, "o"), (9, .2), (18, .06))))
        st.append(s)
    return leaves(st, False)


def dazed(n=42):
    st = []
    for t in range(n):
        u = 2 * pi * t / n
        s = base()
        s["lean"] = .15 * sin(u) + .03 * sin(2 * u + .6); s["x"] = 8 * sin(u - .35); s["bend"] = .42 * sin(u - 1.); s["sy"] = .965 + .035 * cos(2 * u)
        s["eye"] = "spin"; s["spin"] = -2 * u; s["mouth"] = "wave"
        s["leaf"] = [-.75 + .10 * sin(u), .75 + .10 * sin(u), .30 * sin(u - 1.2)]       # 시든 것처럼 축 처진다
        s["back"] = (102 + 5 * sin(u - .6), 226); s["bow"] = ((228 + 6 * sin(u - .8), 214), .55 + .12 * sin(u - 1.2))
        A = B(s, [(146, 26)])[0]
        for i in range(3):
            a = u + i * 2 * pi / 3; d = sin(a)
            s["fx"].append(("star" if d > 0 else "starb", A[0] + 70 * cos(a), A[1] + 15 * d, 11 + 3 * d, .4 * sin(a)))
        st.append(s)
    return leaves(st, True)


def idle(n=84):
    """숨쉬다 가운데 잎이 눈앞으로 흘러내리고, 머리를 털어 넘긴다"""
    st = []
    for t in range(n):
        s = base(); u = 2 * pi * t / 42
        shake = float(key(t, (52, 0), (54, 1), (63, 1), (67, 0)))
        s["sy"] = (1 + .022 * sin(u)) * float(key(t, (0, 1), (48, 1), (52, .93), (56, 1.04), (66, .97), (72, 1)))
        s["bend"] = .04 * sin(u - .8) + shake * .34 * sin((t - 52) * 1.55); s["lean"] = shake * .05 * sin((t - 52) * 1.55 - .6)
        droop = float(key(t, (0, 0), (12, 0), (42, 1), (52, 1), (56, 0, "o")))
        s["leaf"] = [-.10 * droop, .22 * droop, 1.0 * droop]
        s["look"] = (float(key(t, (0, 0), (20, 0), (24, 4), (52, 4), (56, 0))), float(key(t, (0, 0), (30, 0), (36, -5), (50, -5), (54, 0))))
        s["lid"] = float(key(t, (0, 1), (8, 1), (10, .1), (12, 1), (72, 1), (74, .1), (76, 1)))
        s["eye"] = "shut" if 53 <= t < 65 else "dot"
        s["back"] = (REST[0] + 1.5 * sin(u - .7), REST[1] - 2.5 * sin(u - .7) - 6 * shake); s["bow"] = ((GRIP[0], GRIP[1] - 2 * sin(u - .6)), .06 + .03 * sin(u - 1.1))
        st.append(s)
    return leaves(st, True)


def death(n=72):
    """뒤로 날아가 통 튀고, 활은 달그락, 뽑힌 잎 하나가 팔랑팔랑 늦게 내려앉는다"""
    st = []
    down = BY + HALF - FLOOR
    for t in range(n):
        s = base()
        s["lean"] = float(key(t, (0, -.15), (2, -.35, "o"), (13, -1.62, "l"), (17, -1.50), (20, -1.60), (24, -pi / 2)))
        s["x"] = float(key(t, (0, -6), (13, -30, "l"), (20, -40, "l"), (27, -44, "o")))
        s["bob"] = float(key(t, (0, 0), (6, 58, "o"), (13, down, "i"), (16.5, down + 15, "o"), (20, down, "i"), (22, down + 3, "o"), (24, down, "i")))
        s["sy"] = float(key(t, (0, .76), (3, 1.12, "o"), (10, 1.03), (13, 1.))); s["sx"] = float(key(t, (0, 1.24), (3, .92, "o"), (12.4, .98), (13.6, .78, "o"), (17, 1.08), (20, .88, "i"), (24, 1.)))
        s["bend"] = float(key(t, (0, .4), (4, -.4, "o"), (12, .25), (14, -.35, "o"), (18, .2), (21, -.1), (25, 0)))
        s["flocal"] = True; s["kick"] = float(key(t, (0, 0), (4, 1), (8, -1), (13, .8), (17, -.5), (22, .3), (30, 0)))
        s["eye"] = "pinch" if t < 13 else "dead"; s["mouth"] = "open" if t < 20 else "wave"
        lay = float(key(t, (6, 0), (13, 1)))           # 누우면 아래쪽 잎이 땅을 따라 눕는다
        s["leaf"] = [.62 * lay, .10 * lay, 0.]
        T, land = t / FPS, .8
        G = 1400.; vy = -(G * land / 2 - (258 - 178) / land)
        if T < land:
            s["bat"] = (240 + 18 * T / land, 178 + vy * T + .5 * G * T * T, .06 + (2 * pi - pi / 2 - .06) * T / land)
        else:
            q = T - land; b = .26
            h = 4 * 22 * (q / b) * (1 - q / b) if q < b else 0
            s["bat"] = (258 + 8 * min(1, q / .4), 258 - h, 1.5 * pi + .30 * math.exp(-5 * q) * sin(17 * q))
        if t >= 3:                                     # 잎 하나
            q = (t - 3) / FPS; fall = min(1, q / 1.75)
            y = -8 - 95 * sin(pi * min(1, q / .5) / 2) if q < .5 else -103 + 361 * min(1, (q - .5) / 1.25)
            sway = (1 - max(0, (fall - .85) / .15)) if fall > .85 else 1
            s["loose"] = (126 + 46 * sin(q * 5.2) * min(1, q * 2) * sway + 40 * fall, y, (1.15 * cos(q * 5.2) * sway - .3) * (1 - fall) - pi / 2 * fall ** 3)
        s["shx"] = float(key(t, (0, 0), (13, -72))); s["shw"] = 1.35 if t > 13 else 1.1
        for g0, r in ((13, 12), (20, 7)):
            g = t - g0
            if 0 <= g < 8:
                e = 1 - (1 - g / 8) ** 2
                for d in (-1, 1):
                    s["fx"].append(("puff", 36 + d * (62 + 34 * e), 266 - 9 * e, r * (1 - g / 8) + 1))
        st.append(s)
    return leaves(st, False, push=.7)


ANIMS = {"Walk": walk, "Attack": attack, "Hit": hit, "Dazed": dazed, "Idle": idle, "Death": death}
