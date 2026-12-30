"""설렁(국물 여신)·가마(가마솥 도사)·청양(고추 포수): 인물은 정지 그림을 천처럼 물결치고, 소품과 쫄병은 쫄병 펜으로 그려 크게 움직인다.

인물 그림은 Parts/Seolleong·Gama·Cheongyang_whole.png (홍도와 같은 단위: 1픽셀 = 쫄병 그림 단위 1).
동작 이름과 길이는 홍도(hongdo.py)와 같다: 걷기 28 · 공격 46(22번째에 때림) · 맞기 14 · 기절 30 · 숨쉬기 60 · 쓰러짐 66장
"""
import hongdo_draw as H
from hongdo_draw import *
H.W = W = 1800
HIT, N, WALK = 22, 46, 28
GLD, VIO, GRN = (250, 190, 44), (124, 40, 226), (34, 176, 62)
MID, POTC = (150, 154, 160), POT
PURPLE_PALE, CREAM = (214, 190, 250), (240, 232, 214)
osc = lambda i, n, k=1, p=0.: sin(2 * pi * (k * i / n - p))


@lru_cache(None)
def art(name):
    a = np.asarray(Image.open(os.path.join(HERE, "Parts", name + "_whole.png"))).astype(np.float32)
    a = a.copy()
    a[..., :3] *= a[..., 3:] / 255
    return a


def warp(im, s, field, foot):
    """화면 자리 → 그림 자리. 기울기·눌림은 발(foot) 둘레로, 천 물결은 field 가 준다"""
    yy, xx = np.mgrid[0:W, 0:W].astype(np.float32)
    x, y = xx - OX - foot[0] - s["bx"], yy - OY - foot[1] - s["by"]
    c, q = cos(s["lean"]), sin(s["lean"])
    X = (c * x + q * y) * s["sy"] ** .6 / s["flat"] + foot[0]
    Y = (-q * x + c * y) / s["sy"] + foot[1]
    X, Y = field(X, Y, s)
    return cv2.remap(im, X.astype(np.float32), Y.astype(np.float32), cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT)


def turn(X, Y, w, a, cx, cy):
    """w 만큼 (cx, cy) 둘레로 a 돌린 자리를 되짚는다"""
    b = -a * w
    dx, dy = X - cx, Y - cy
    return cx + dx * np.cos(b) - dy * np.sin(b), cy + dx * np.sin(b) + dy * np.cos(b)


# ---------------------------------------------------------------- 쫄병
def bean(p, x, y, b, hat, sit=True):
    """(x, y) = 엉덩이. b = 쫄병 상태"""
    o = p.push(b["rot"], 146, 250, x - 146 + b["dx"], y - 250 + b["dy"], b["sy"] ** -.7, b["sy"])
    k = b["kick"]
    if sit:
        for i, lx in enumerate((126, 164)):
            z = k * sin(b["t"] * 1.9 + i * 2.6)
            p.line([(lx, 238), (lx + 8 + 10 * z, 268 - 8 * abs(z)), (lx + 20 + 14 * z, 268 - 12 * abs(z))], curve=False, wob=0)
    K.seed(p, 3)
    p.shape([(92, 150), (110, 108), (152, 98), (190, 122), (202, 172), (188, 226), (146, 250), (104, 240), (86, 202)])
    lx, ly = b["look"]
    L = lambda *P: p.line(P, w=6, curve=False, wob=0)
    for ex, ey in ((142 + lx, 164 + ly), (186 + lx, 167 + ly)):
        e = b["eye"]
        if e == "dot": p.dot(ex, ey, 7)
        elif e == "wide": p.dot(ex, ey, 13); p.dot(ex, ey, 7.5, WHITE); p.dot(ex + 1, ey, 3)
        elif e == "pinch": d = 1 if ex < 164 else -1; L((ex - 7 * d, ey - 7), (ex + 5 * d, ey), (ex - 7 * d, ey + 7))
        elif e == "dead": L((ex - 7, ey - 7), (ex + 7, ey + 7)); L((ex - 7, ey + 7), (ex + 7, ey - 7))
        elif e == "spin": p.line([(ex + (1 + r) * cos(b["t"] * .42 + r), ey + (1 + r) * sin(b["t"] * .42 + r)) for r in np.linspace(0, 8.5, 16)], w=4, wob=0)
    mx, my, m = 166 + lx * .7, 188 + ly * .7, b["mouth"]
    if m == "flat": p.line([(mx - 9, my), (mx + 2, my - 1), (mx + 12, my + 1)], w=6.5, wob=0)
    elif m == "grit": p.line([(mx - 13, my + 3), (mx - 6, my - 3), (mx, my + 3), (mx + 6, my - 3), (mx + 13, my + 3)], w=6, curve=False, wob=0)
    elif m == "open": p.shape([(mx - 8, my - 4), (mx + 10, my - 4), (mx + 12, my + 12), (mx + 1, my + 17), (mx - 9, my + 11)], INK, w=4, wob=0)
    q = p.push(b["hrot"], 146, 118, 0, -b["hat"])
    K.seed(p, 6)
    if hat == "chef":
        p.shape([(108, 118), (100, 78), (82, 62), (92, 34), (122, 34), (146, 16), (172, 28), (196, 34), (206, 62), (190, 80), (188, 120), (148, 128)])
        p.line([(107, 103), (148, 111), (188, 103)], w=6.5, wob=0)
    elif hat == "gat":
        p.shape([(110, 112), (118, 48), (146, 42), (174, 48), (182, 112), (146, 120)], DARK)
        p.shape([(52, 116), (96, 102), (146, 98), (196, 102), (240, 116), (196, 128), (146, 132), (96, 128)], DARK)
    else:
        p.shape([(98, 124), (118, 104), (150, 96), (182, 108), (196, 128), (150, 118)], GRN)
        p.shape([(134, 102), (138, 74), (124, 54), (140, 46), (158, 66), (162, 102)], GRN)
    p.M = q
    for sh, h, e in zip(((94, 194), (200, 190)), b["hands"], (-1, 1)):
        if h is not None:
            p.line([sh, ((sh[0] + h[0]) / 2 + 10 * e, (sh[1] + h[1]) / 2 + 6), h], wob=0)
            D.fist(p, *h)
    p.M = o


def pal(t, **k):
    b = dict(rot=0., dx=0., dy=0., sy=1., kick=0., t=t, eye="dot", mouth="flat", look=(0, 0), hat=0., hrot=0., hands=(None, None))
    b.update(k)
    return b


def base(t):
    return dict(t=t, bx=0., by=0., lean=0., sy=1., flat=1., wind=t / 28, amp=9., lift=0., hem=8., nod=0., hand=0., ring=0., rr=1., sun=1., drop=0.,
                fx=[], pal=pal(t), shake=(0, 0))


def foot(ph, L, up=40.):
    """걷는 발: 반은 땅에 붙어 뒤로, 반은 들려 앞으로 → (x, y)"""
    ph %= 1
    if ph < .5: return L - 4 * L * ph, 0.
    u = (ph - .5) * 2
    return -L + 2 * L * u * u * (3 - 2 * u), -up * sin(pi * u) ** .9


def effects(p, s):
    for f in s["fx"]:
        k, a = f[0], f[1:]
        if k == "puff": p.dot(a[0], a[1], a[2]); p.dot(a[0], a[1], max(0, a[2] - LINE * .8), a[3] if len(a) > 3 else CREAM)
        elif k == "line": p.line([a[0], a[1]], w=a[2], color=a[3] if len(a) > 3 else INK, curve=False, wob=0)
        elif k == "star": K.star(p, *a[:5], w=6)
        elif k == "boom": K.star(p, a[0], a[1], a[2], a[3], WHITE, LINE, 11, .62); K.star(p, a[0], a[1], a[2] * .58, a[3] + .2, a[4], LINE * .8, 9, .6)
        elif k == "blob": p.shape(a[0], a[1], wob=0)
        elif k == "flag":
            x, y, z = a
            X, Y = x + 10 * sin(z), y - 92
            p.line([(x, y), (X, Y)], w=8, curve=False, wob=0)
            p.shape([(X, Y), (X + 34, Y + 8 + 8 * sin(z * 3)), (X + 66, Y - 2 + 10 * sin(z * 3 + 1)), (X + 64, Y + 36 + 10 * sin(z * 3 + 1)), (X + 32, Y + 46 + 8 * sin(z * 3)), (X, Y + 38)], WHITE, w=6.5, curve=False, wob=0)
            D.fist(p, x, y)


def rays(s, g, x, y, c, angles, r0=170., grow=44.):
    if 0 <= g < 7:
        for k, z in enumerate(angles):
            a, b = r0 + grow * g, r0 + grow * g + [74, 90, 70, 50, 32, 18, 8][g]
            s["fx"].append(("line", (x + a * cos(z), y + a * sin(z)), (x + b * cos(z), y + b * sin(z)), [13, 13, 12, 10, 8, 7, 6][g], c if k % 2 else INK))


def dust(s, g, n, x, far, r, c=CREAM, one=0):
    if 0 <= g < n:
        e = 1 - (1 - g / n) ** 2.2
        for d in ((one,) if one else (-1, 1)):
            for m, z in ((1, 1.), (.55, .72)):
                s["fx"].append(("puff", x + d * far * m * (.4 + .6 * e), GY - 8 - 24 * e * z, r * z * (1 - g / n) ** .8 + 2, c))


def flame(p, x, y, k, c, t, inner=WHITE):
    f = lambda i: 9 * sin(t * 1.3 + i * 2.1 + x)
    P = [(-34, 0), (-46, -34), (-26 + f(1) * .4, -58), (-30 + f(2), -92 + f(3)), (-4, -70), (10 + f(4), -128 + f(5)), (28, -78), (48 + f(6), -88 + f(7)), (40, -44), (48, -20), (32, 4), (0, 10)]
    p.shape([(x + a * k, y + b * k) for a, b in P], c, wob=0)
    p.shape([(x + a * k * .45 + 2, y + b * k * .45 - 3) for a, b in P], inner, w=0, wob=0)


def compose(back, im, front, s):
    cv = over(over(pm(back), im), pm(front))
    dx, dy = s["shake"]
    if dx or dy:
        cv = cv2.warpAffine(cv, np.float32([[1, 0, dx], [0, 1, dy]]), (W, W))
    return cv


# ================================================================ 설렁
EGG = [(430, 140), (452, 70), (520, 46), (566, 22), (640, 48), (690, 96), (676, 162), (612, 196), (548, 184), (486, 204)]
LADLES = ((120, 500, 1.), (232, 800, .72), (900, 860, .72), (1010, 470, 1.05))      # (자리, 국자 높이, 크기). 마지막 = 쫄병 국자


def soup_field(X, Y, s):
    r = X - 560
    e = np.sign(r)
    d = np.clip((np.abs(r) - 70) / 260, 0, 1.2) * smooth(Y, 400, 560) * (1 - smooth(Y, 740, 1010))
    z = 2 * pi * (1.1 * d - s["wind"]) + Y * .007
    Y = Y - s["amp"] * d * np.sin(z) + s["lift"] * d ** 1.2
    X = X - e * s["amp"] * .7 * d * np.cos(z) + e * s["lift"] * .22 * d
    h = smooth(Y, 960, 1040) * np.clip((np.abs(X - 560) - 60) / 230, 0, 1.2)
    Y = Y + min(s["hem"], 15.) * h * (1 + np.sin(2 * pi * (1.2 * h - s["wind"])))
    return turn(X, Y, 1 - smooth(Y, 520, 570), s["nod"], 560, 560)


def ladle(p, s, i, person=False):
    x, top, k = LADLES[i]
    fx, fy = s["feet"][i]
    b = s["bend"][i]
    length = GY - top + s["reach"][i]
    A = np.array((x + fx, GY + fy))
    T = A + length * np.array((sin(b), -cos(b)))
    m = b if s["stiff"] else b * .22; M = A + length * .52 * np.array((sin(m), -cos(m)))
    band(p, [A, M, T - 14 * k * np.array((sin(b * 1.5), -cos(b * 1.5)))], 10, WHITE)
    o = p.push(b * 1.5 + s["tip"][i], 0, 0, *T)
    w, h = 92 * k, 86 * k
    if person:
        if s["in"]: bean(p, 0, -44, s["pal"], "chef", sit=False)
    else:
        p.dot(0, -h + 8, w, INK, 18 * k)
        p.dot(0, -h + 8, w - LINE, GLD, 18 * k - LINE * .7)
    p.shape([(-w, -h + 6), (-w * .86, -h * .35), (-w * .4, 8), (w * .4, 8), (w * .86, -h * .35), (w, -h + 6), (w * .5, -h + 20), (0, -h + 25), (-w * .5, -h + 20)], WHITE, wob=0)
    if person and s["in"]:
        for q in (-46, 46): D.fist(p, q, -h + 14)
    p.M = o
    return T


def seolleong_frame(s):
    b, f = pen(3), pen(4)
    cx, cy = 560 + s["rx"], 520 + s["ry"] + s["drop"]
    b.dot(cx, GY + 6, 430 * s["shade"], INK, 10)
    a0 = s["ring"]
    R = 376 * s["rr"]
    if s["drop"] < 1000:
        for i in range(12):
            a = i * 30 + 15 + a0
            if 62 < a % 360 < 118 and s["drop"] == 0: continue
            q, r_ = arc(cx, cy, R + 16, a, a + 1)[0], arc(cx, cy, R + (76 if i % 2 else 56), a, a + 1)[0]
            band(b, [q, r_], 13, GLD if i % 2 else WHITE, curve=False)
        band(b, arc(cx, cy, R, 128, 412), 22, WHITE)
        k = s["sun"]
        o = b.push(s["eggr"], 560, 118, cx - 560, cy - R - 26 - 118, k, k * s["eggs"])
        b.shape(EGG, WHITE, wob=0)
        b.dot(560, 118, 52); b.dot(560, 118, 43.5, GLD); b.dot(544, 102, 9, WHITE)
        b.M = o
        if s["drop"]: b.c[OY + GY + 8:] = 0
    for i in (0, 1): ladle(b, s, i)
    im = warp(art("Seolleong"), s, soup_field, (560., 1086.))
    ladle(f, s, 3, True); ladle(f, s, 2)
    if not s["in"]: bean(f, s["px"], s["py"], s["pal"], "chef")
    effects(f, s)
    return compose(b, im, f, s)


def soup_base(t):
    s = base(t)
    s.update(feet=[(0., 0.)] * 4, bend=[0.] * 4, tip=[0.] * 4, reach=[0.] * 4, rx=0., ry=0., shade=1., eggr=0., eggs=1., px=0., py=0., stiff=False)
    s["in"] = True
    return s


def soup_walk():
    out = []
    for i in range(WALK):
        s = soup_base(i)
        ph = i / WALK * 2
        s["feet"] = [foot(ph + o, 34, 46) for o in (0, .5, .0, .5)]
        s["bend"] = [.05 * osc(i, WALK, 2, .1 + .13 * k) - (s["feet"][k][0] / 900) for k in range(4)]
        s["tip"] = [.09 * osc(i, WALK, 2, .3 + .13 * k) for k in range(4)]
        s["by"] = -12 + 4 * osc(i, WALK, 4, .1); s["ry"] = -6 + 5 * osc(i, WALK, 4, .25); s["ring"] = 3 * osc(i, WALK, 2, .2)
        s["wind"] = 2 * i / WALK; s["amp"] = 12; s["hem"] = 13; s["nod"] = .015 * osc(i, WALK, 2)
        s["eggr"] = .06 * osc(i, WALK, 2, .3); s["eggs"] = 1 + .03 * osc(i, WALK, 4)
        s["pal"] = pal(i, rot=.10 * osc(i, WALK, 2, .35), sy=1 + .07 * osc(i, WALK, 4, .2), mouth="grit", hat=7 * max(0, osc(i, WALK, 4, .45)), hrot=-.12 * osc(i, WALK, 2, .5), look=(3, 0))
        for e in range(0, WALK, 7):
            g = (i - e) % WALK
            if g < 9:
                x = LADLES[(e // 7) % 4][0] - 4 * g
                s["fx"].append(("puff", x, GY - 6 - 2 * g, 13 * sin(pi * min(1, .3 + g / 12)) + 2))
        out.append(s)
    return out


def soup_attack():
    """쫄병 국자가 낚싯대처럼 뒤로 휘었다가 튕겨 끓는 국을 퍼붓는다. 쫄병은 같이 날아갔다 다시 국자로 떨어진다"""
    out = []
    for t in range(N):
        s = soup_base(t)
        K_ = lambda *k: float(key(t, *k))
        b = K_((0, 0), (4, .10), (14, -.30), (17, -.27), (20, .52, "i"), (HIT, .62, "o"), (26, .20), (31, -.13), (36, .07), (41, -.03), (45, 0))
        s["bend"] = [K_((0, 0), (14, .06), (19, .05), (22, -.10), (28, .05), (36, 0)), K_((0, 0), (15, .05), (23, -.09), (29, .04), (37, 0)), K_((0, 0), (14, -.05), (22, .10), (28, -.05), (36, 0)), b]
        s["tip"] = [K_((HIT, 0), (24, -.18), (29, .10), (35, 0)), K_((HIT, 0), (25, -.16), (30, .08), (36, 0)), K_((HIT, 0), (24, .18), (29, -.10), (35, 0)), K_((14, 0), (17, -.12), (20, .5, "i"), (23, .62), (29, 0), (34, -.1), (40, 0))]
        s["reach"] = [0, 0, 0, K_((0, 0), (4, -46), (14, 10), (19, 64), (25, 0), (45, 0))]
        if 14 <= t < 18: s["bend"][3] += .012 * (-1) ** t
        s["lift"] = K_((0, 0), (5, -14), (15, 66), (19, 74), (23, -24, "o"), (30, 12), (38, 0)); s["amp"] = K_((0, 9), (14, 17), (HIT, 24), (45, 9))
        s["wind"] = t / 23; s["hem"] = K_((0, 8), (17, 14), (23, 40, "o"), (34, 12), (45, 8)); s["nod"] = K_((0, 0), (15, -.05), (22, .06), (32, 0))
        s["by"] = K_((0, 0), (4, 5), (15, -16), (18, -16), (22, 5, "i"), (28, -3), (36, 0)); s["ry"] = s["by"] * .6; s["sy"] = K_((0, 1), (4, .985), (15, 1.015), (22, .98, "i"), (29, 1.01), (36, 1))
        s["ring"] = K_((0, 0), (17, -34), (24, 62, "i"), (45, 60, "o")); s["rr"] = K_((0, 1), (16, .93), (HIT, 1.10, "o"), (32, 1)); s["sun"] = K_((0, 1), (16, 1.18), (20, .9), (24, 1.28, "o"), (34, 1))
        s["eggr"] = K_((0, 0), (15, -.2), (24, .25), (36, 0)); s["eggs"] = K_((16, 1), (20, .84), (23, 1.1), (29, .96), (36, 1))
        s["shake"] = ((-1) ** t * (HIT + 5 - t) * 2, (HIT + 5 - t) * 2 * (-1) ** (t // 2)) if HIT <= t < HIT + 5 else (0, 0)
        # 쫄병: 겁먹음 → 날아감 → 떨어져 들어감
        fly = 19 <= t < 35
        if fly:
            u = (t - 19) / 16
            s["in"] = False
            s["px"] = 1010 + 330 * sin(.52) + 120 * sin(pi * u) - 165 * u; s["py"] = 470 + 60 - 470 * sin(pi * u) ** .8 - 20 * u
            s["pal"] = pal(t, rot=2 * pi * u * 1.0, eye="wide", mouth="open", kick=1.4, hat=float(key(t, (19, 0), (25, 56, "o"), (34, 0, "i"))), hands=((58, 130 + 14 * sin(t * 2)), (240, 126 - 14 * sin(t * 2))))
        else:
            s["pal"] = pal(t, sy=K_((0, 1), (4, .84), (9, 1.04), (18, .94), (35, 1), (37, .70, "o"), (41, 1.08), (45, 1)), rot=K_((4, 0), (14, .25), (18, .2), (35, 0)), eye="pinch" if 5 <= t < 12 or 35 <= t < 41 else "wide" if 12 <= t < 19 else "dot",
                           mouth="grit" if 4 <= t < 41 else "flat", hat=K_((35, 0), (38, 26, "o"), (42, 0, "i")), dy=K_((35, -8), (37, 14), (41, 0)) if t >= 35 else 0.)
        # 국물 덩어리 → 튀김
        X, Y = 1330., GY - 10.
        if 19 <= t < HIT:
            u = (t - 18) / 4
            A = np.array((1010 + 300, 500.)); C = np.array((X, Y - 40)); m = A + (C - A) * u + (0, -120 * sin(pi * u))
            d = np.array((.35 + .1 * u, .94)); n = np.array((-d[1], d[0])); r = 74 + 26 * u
            s["fx"].append(("blob", [tuple(m + d * r * a * 1.5 + n * r * w_) for a, w_ in ((1, 0), (.7, .62), (0, .8), (-.8, .5), (-1.9, .1), (-1.1, -.3), (-.7, -.62), (0, -.84), (.7, -.6))], GLD))
            for k, (a, c) in enumerate(((-150, 60), (-210, -50), (-110, -110))): s["fx"].append(("puff", m[0] + c, m[1] + a, 17 - 3 * k, GLD))
        g = t - HIT
        if 0 <= g < 15:
            e = 1 - (1 - g / 15) ** 2.6
            h = 250 * sin(pi * min(1, .28 + e * .72)) * (1 - g / 15) ** .35; w_ = 150 + 135 * e
            tips = [(-1.05, .50), (-.72, .85), (-.36, .62), (0., 1.08), (.34, .66), (.7, .92), (1.05, .5)]
            P = [(X - w_ * 1.12, Y + 14)]
            for k, (c, z) in enumerate(tips):
                P.append((X + w_ * c, Y - h * z))
                if k < 6: P.append((X + w_ * (c + tips[k + 1][0]) / 2, Y - h * .28))
            P.append((X + w_ * 1.12, Y + 14))
            if h > 16: s["fx"].append(("blob", P + [(X, Y + 22)], GLD))
            for k, (vx, vy) in enumerate(((-560, -980), (-300, -1300), (40, -1160), (330, -1320), (600, -900))):
                q = g / FPS; y = Y - 60 + vy * q + 1900 * q * q
                if y < GY and g < 13: s["fx"].append(("puff", X + vx * q, y, 20 - g * .8, GLD))
        rays(s, g, X, Y - 40, GLD, (-2.8, -2.35, -1.95, -1.55, -1.15, -.75, -.32), 210)
        if 15 <= g < 24: s["fx"].insert(0, ("puff", X, Y + 2, 0, GLD))
        out.append(s)
    return out


# ================================================================ 가마
def gama_field(X, Y, s):
    d = np.clip((X - 640) / 280, 0, 1.2) * smooth(Y, 330, 480)
    z = 2 * pi * (1.1 * d - s["wind"]) + Y * .006
    X, Y = X - s["amp"] * .8 * d * np.cos(z), Y - s["amp"] * 1.5 * d ** 1.2 * np.sin(z) + s["lift"] * d
    e = smooth(Y, 830, 960) * np.clip(np.abs(X - 460) / 260, 0, 1.2) * (1 - smooth(X, 640, 700))
    X = X - s["hem"] * 1.2 * e * np.cos(2 * pi * (e - s["wind"])); Y = Y - s["hem"] * e * np.sin(2 * pi * (e - s["wind"]) + 1)
    return turn(X, Y, (1 - smooth(Y, 400, 460)) * (1 - smooth(X, 690, 800)) * smooth(X, 388, 412), s["nod"], 555, 440)


FOREARM = [(318, 362), (340, 346), (372, 350), (398, 368), (412, 398), (424, 470), (440, 520), (446, 556), (418, 566), (398, 556), (386, 500), (372, 440), (340, 420), (318, 392)]


@lru_cache(None)
def gama_layers():
    """몸과, 소매 뒤에서 도는 팔뚝"""
    a = art("Gama"); m = np.zeros(a.shape[:2], np.uint8); cv2.fillPoly(m, [np.array(FOREARM, np.int32)], 1)
    body_, arm_ = a.copy(), a.copy()
    body_[m > 0] = 0; arm_[m == 0] = 0
    n, lab, st, _ = cv2.connectedComponentsWithStats((body_[..., 3] > 40).astype(np.uint8))      # 소매 밖에 남은 팔 조각
    for i in range(1, n):
        x, y, w, h, size = st[i]
        if size < 2500 and 290 < x < 470 and 320 < y < 620: body_[lab == i] = 0
    return body_, arm_


def arm_field(X, Y, s):
    return turn(X, Y, np.ones_like(X), s["hand"], 428, 548)


def chain(p, A, B, whole=True):
    A, B = np.array(A, float), np.array(B, float)
    n = max(1, int(np.hypot(*(B - A)) / 17)); u = (B - A) / max(1e-6, np.hypot(*(B - A)))
    for i in range(n):
        q = A + u * 17 * i
        if i % 2: p.line([q, q + u * 20], w=8, curve=False, wob=0)
        else: p.dot(*(q + u * 9), 9, INK, 12); p.dot(*(q + u * 9), 3.8, WHITE, 5.5)


def hangpot(p, x, y, k, a, t, fire=1., person=None, handle=True):
    """매달린 냄비. (x, y) = 손잡이 꼭대기"""
    o = p.push(a, 0, 0, x, y)
    h = 112 * k if person is None else 298
    if fire > 0: flame(p, 0, h + 2, .66 * k * fire, VIO, t)
    if handle: p.line([(-62 * k, h), (-46 * k, h * .22), (0, 0), (46 * k, h * .22), (62 * k, h)], w=LINE, wob=0)
    if person is not None: bean(p, 0, h + 36, person, "gat", sit=False)
    p.shape([(-66 * k, h), (-76 * k, h + 42 * k), (-46 * k, h + 84 * k), (46 * k, h + 84 * k), (76 * k, h + 42 * k), (66 * k, h), (0, h + 8)], DARK, wob=0)
    p.line([(-80 * k, h), (0, h + 8), (80 * k, h)], w=13, wob=0)
    if person is not None:
        for q in (-54, 54): D.fist(p, q, h + 2)
    p.M = o


POLE = (540., 76.)
HANG = ((-422, 240., 1.), (-308, 40., .7), (478, 92., 1.45))         # 막대 가운데에서 옆으로, 사슬 길이, 크기


def gama_frame(s):
    b, f = pen(5), pen(6)
    cx = 540
    b.dot(cx + s["bx"] * .5, GY + 8, 330, INK, 10)
    y0 = s["by"] + s["drop"]
    if s["drop"] < 1000:
        a0, R = s["ring"], 388 * s["rr"]
        for u, v in ((-30, 18), (40, 140), (162, 250), (262, 318)): band(b, arc(cx + s["bx"], 470 + y0, R, u + a0, v + a0), 20, VIO)
        for a in (-38, 29, 151, 256):
            q = arc(cx + s["bx"], 470 + y0, R, a + a0, a + 1 + a0)[0]; b.dot(*q, 19); b.dot(*q, 9, WHITE)
    c, q = cos(s["pole"]), sin(s["pole"])
    at = lambda x: np.array((POLE[0] + s["bx"] + x * c, POLE[1] + y0 + x * q))
    if s["drop"] < 1000:
        band(b, [at(-470), at(530)], 15, WHITE, curve=False)
        for e in (-470, 530): b.dot(*at(e), 21); b.dot(*at(e), 11.5, VIO)
        b.dot(*at(0), 25); b.dot(*at(0), 15.5, WHITE)
    if s["drop"]: b.c[OY + GY + 8:] = 0
    # 솥 다리와 불, 솥
    for i, (x, z) in enumerate(((330, 1.), (430, 1.25), (560, 1.4), (680, 1.2), (770, .95))):
        if s["fire"] > .05: flame(b, x + s["bx"] * .7, GY - 2, z * s["fire"] * (1 + .08 * sin(s["t"] * 1.7 + i)), VIO, s["t"] + i)
    o = b.push(s["rock"], cx, GY, s["bx"] * .7, s["potup"])
    hips = b.tf([(cx - 150, 960), (cx + 150, 960)]) - (OX, OY); b.M = o
    for h, (fx, fy), e in zip(hips, s["legs"], (-1, 1)): band(b, [h, (cx + e * 176 + fx, GY - 4 + fy)], 16, WHITE, curve=False)
    b.push(s["rock"], cx, GY, s["bx"] * .7, s["potup"]); b.M = b.M @ np.array([[1.12, 0, cx], [0, 1.12 * s["psy"], 800 + 240 * (1 - s["psy"])], [0, 0, 1.]])
    b.shape([(-200, 0), (-214, 80), (-170, 170), (-80, 214), (80, 214), (170, 170), (214, 80), (200, 0)], WHITE, wob=0)
    b.shape([(-206, 96), (-90, 126), (90, 126), (206, 96), (170, 170), (80, 214), (-80, 214), (-170, 170)], GREY, w=5, wob=0)
    band(b, [(-222, 0), (0, 12), (222, 0)], 14, WHITE); b.M = o
    for i in (0, 1):
        x, l, k = HANG[i]
        A = at(x); w = s["swing"][i]; B = A + l * np.array((-sin(w), cos(w)))
        if s["drop"]: B[1] = min(B[1], GY - 190 * k)
        if s["drop"] < 1000 and not s["drop"]: chain(b, A, B)
        if s["have"][i] > .05: hangpot(b, *B, k * s["have"][i], w * 1.2, s["t"] + i * 5, s["fire"])
    body_, arm_ = gama_layers()
    im = over(warp(arm_, s, arm_field, (560., 1010.)), warp(body_, s, gama_field, (560., 1010.)))
    x, l, k = HANG[2]
    A = at(x); w = s["swing"][2]; B = A + l * np.array((-sin(w), cos(w)))
    if s["drop"]: B[1] = min(B[1], GY - 415)
    else: chain(f, A, B)
    hangpot(f, *B, k, w * 1.1, s["t"], 0, s["pal"], handle=not s["drop"])
    effects(f, s)
    if s["bomb"]: hangpot(f, *s["bomb"][:2], 1., s["bomb"][2], s["t"], 1.6)
    return compose(b, im, f, s)


def gama_base(t):
    s = base(t)
    s.update(pole=0., swing=[0., 0., 0.], have=[1., 1.], fire=1., rock=0., potup=0., psy=1., legs=[(0., 0.), (0., 0.)], bomb=None)
    return s


def gama_walk():
    out = []
    for i in range(WALK):
        s = gama_base(i)
        ph = i / WALK * 2
        s["legs"] = [foot(ph + o, 34, 40) for o in (0, .5)]
        s["rock"] = .035 * osc(i, WALK, 2, .02); s["potup"] = -10 - 8 * abs(osc(i, WALK, 2, .12)); s["psy"] = 1 + .025 * osc(i, WALK, 4, .3)
        s["by"] = s["potup"] + 2; s["bx"] = 5 * osc(i, WALK, 2, .02); s["lean"] = .012 * osc(i, WALK, 2, .02)
        s["pole"] = .035 * osc(i, WALK, 2, .2); s["swing"] = [.17 * osc(i, WALK, 2, .3), .24 * osc(i, WALK, 2, .2), .12 * osc(i, WALK, 2, .34)]
        s["wind"] = 2 * i / WALK; s["amp"] = 10; s["hem"] = 9; s["hand"] = .04 * osc(i, WALK, 2, .3); s["nod"] = .012 * osc(i, WALK, 2, .3); s["ring"] = 4 * osc(i, WALK, 1)
        s["pal"] = pal(i, rot=-.08 * osc(i, WALK, 2, .4), sy=1 + .05 * osc(i, WALK, 4, .1), hat=6 * max(0, osc(i, WALK, 4, .4)), hrot=.10 * osc(i, WALK, 2, .5), look=(-5 * osc(i, WALK, 2, .4), 0), eye="spin" if 0 else "dot")
        for e in range(0, WALK, 7):
            g = (i - e) % WALK
            if g < 9: s["fx"].append(("puff", (364 if (e // 7) % 2 else 716) - 5 * g, GY - 6 - 3 * g, 15 * sin(pi * min(1, .3 + g / 12)) + 2))
        out.append(s)
    return out


def gama_attack():
    """손가락을 까딱하면 막대가 저울처럼 기울고, 뒤쪽 불 냄비가 머리 위로 돌아 앞에 떨어져 터진다. 쫄병 냄비는 대롱대롱 튕긴다"""
    out = []
    path = lambda t: key(t, (12, (118., 316.)), (15, (-30., 200.), "s"), (18, (170., -110.), "l"), (20, (760., -170.), "l"), (HIT, (1350., GY - 250.), "i"))
    for t in range(N):
        s = gama_base(t)
        K_ = lambda *k: float(key(t, *k))
        s["hand"] = K_((0, 0), (5, .10), (14, -.42), (17, -.38), (20, .42, "i"), (26, .30), (36, 0)); s["nod"] = K_((0, 0), (14, -.06), (22, .07), (32, 0))
        s["pole"] = K_((0, 0), (5, .04), (14, -.17), (17, -.15), (21, .26, "i"), (26, -.10), (31, .06), (36, -.03), (41, 0))
        s["swing"] = [K_((0, 0), (12, .45)), K_((0, 0), (13, .30), (21, -.75), (27, .42), (33, -.22), (39, .1), (45, 0)), K_((0, 0), (13, -.18), (20, .10), (24, -.52), (30, .34), (36, -.18), (41, .08), (45, 0))]
        s["have"] = [1. if t <= 12 else K_((36, 0), (40, 1.18, "o"), (43, .96), (45, 1)), 1.]
        if t > 30: s["swing"][0] = K_((30, 0), (45, 0))
        elif t > 12: s["swing"][0] = K_((12, .45), (16, -.9), (21, .8), (26, -.3), (30, 0))
        if 12 < t < HIT:
            m = path(t); v = path(min(t + .5, HIT)) - path(max(t - .5, 12)); s["bomb"] = (m[0], m[1], float(key(t, (12, .5), (HIT, 2 * pi + .2, "l"))))
            for q in range(1, 6):
                if t - q * .45 > 12.4: z = path(t - q * .45); s["fx"].append(("puff", z[0] + 20, z[1] + 130, 46 - 7 * q, VIO))
        s["fire"] = K_((0, 1), (4, .8), (16, 1.55), (HIT, .6, "i"), (27, 1.25), (36, 1)); s["psy"] = K_((0, 1), (4, .95), (15, 1.04), (22, .92, "i"), (27, 1.04), (33, 1))
        s["by"] = K_((0, 0), (4, 8), (15, -12), (22, 11, "i"), (27, -8), (33, 0)); s["potup"] = K_((15, 0), (22, 0), (24, -16, "o"), (28, 0, "i"), (45, 0))
        s["lift"] = K_((0, 0), (15, 34), (22, -30, "i"), (29, 12), (38, 0)); s["amp"] = K_((0, 9), (15, 15), (23, 24), (40, 9)); s["hem"] = K_((0, 8), (23, 22), (40, 8)); s["wind"] = t / 23
        s["ring"] = K_((0, 0), (17, 30), (24, -60, "i"), (45, -90 + 90 * 0, "o")) if t < 45 else -90.; s["rr"] = K_((0, 1), (16, .94), (23, 1.08, "o"), (32, 1))
        s["pal"] = pal(t, eye="wide" if 6 <= t < 24 else "pinch" if 24 <= t < 34 else "dot", mouth="open" if 18 <= t < 30 else "grit" if 5 <= t < 38 else "flat", dy=K_((20, 0), (24, 46, "o"), (32, 46), (38, -6), (42, 0)), rot=K_((0, 0), (14, .12), (24, -.18), (31, .14), (40, 0)),
                       hat=K_((19, 0), (23, 46, "o"), (28, 6, "i"), (31, 14), (35, 0)), hrot=K_((19, 0), (23, -.3), (30, .1), (36, 0)), look=(K_((0, 0), (12, -7), (20, -7), (23, 7), (36, 0)), K_((0, 0), (15, -6), (20, 0))))
        s["shake"] = ((-1) ** t * (HIT + 6 - t) * 2.4, (HIT + 6 - t) * 2.4 * (-1) ** (t // 2)) if HIT <= t < HIT + 6 else (0, 0)
        g, X = t - HIT, 1350.
        if 0 <= g < 4: s["fx"].append(("boom", X, GY - 150, [190, 235, 205, 130][g], .25 * g, VIO))
        rays(s, g, X, GY - 60, VIO, (-2.95, -2.5, -2.05, -1.6, -1.15, -.7, -.25), 220)
        if 2 <= g < 17:
            e = (g - 2) / 15
            for k, (x, z) in enumerate(((-190, .9), (-95, 1.5), (0, 2.1), (95, 1.6), (185, 1.))):
                h = z * sin(pi * min(1, .3 + .7 * e)) ** .7
                if h > .12: s["fx"].append(("flame", X + x * (.7 + .4 * e), GY - 2, h, t + k))
        if 0 <= g < 16:
            for k, (vx, vy) in enumerate(((-520, -900), (-240, -1260), (120, -1100), (380, -1240), (600, -780))):
                q = g / FPS; y = GY - 60 + vy * q + 1700 * q * q
                if y < GY: s["fx"].append(("blob", [(X + vx * q + a, y + b_) for a, b_ in D_rot([(-15, -12), (16, -8), (6, 17)], k + g * .5, 0, 0)], DARK))
        dust(s, g, 15, X, 250, 44, PURPLE_PALE)
        if 36 <= t < 43: dust(s, 0, 1, 0, 0, 0); s["fx"].append(("star", 118 + 70 * sin(t), 390 + 40 * cos(t * 2), 20, t, PURPLE_PALE))
        out.append(s)
    return out


# ================================================================ 청양
LINING = [(588, 672), (612, 690), (650, 760), (688, 860), (708, 955), (712, 1130), (290, 1130), (318, 985), (395, 915), (470, 850), (540, 762)]


@lru_cache(None)
def gunner_layers():
    """코트 안감까지의 몸(다리를 안감색으로 메움)과, 다리 앞을 덮는 겉옷"""
    a = art("Cheongyang").copy()
    m = np.zeros(a.shape[:2], np.uint8); cv2.fillPoly(m, [np.array(LINING, np.int32)], 1)
    legs_ = np.zeros_like(m)
    for P in ([(560, 690), (606, 720), (590, 800), (520, 900), (450, 1000), (410, 1110), (290, 1120), (300, 1040), (340, 940), (420, 855), (500, 800)], [(575, 700), (625, 700), (655, 800), (672, 930), (712, 1000), (760, 1060), (760, 1100), (640, 1100), (628, 940), (590, 800)]):
        cv2.fillPoly(legs_, [np.array(P, np.int32)], 1)
    dark = (a[..., :3].sum(2) < 90) & (a[..., 3] > 60)
    yy, xx = np.mgrid[0:a.shape[0], 0:a.shape[1]]
    hem = 948 + 8 * np.sin(xx * .021)
    ink = legs_.astype(bool) & dark & (m > 0)
    ink = cv2.dilate(ink.astype(np.uint8), np.ones((5, 5), np.uint8)).astype(bool) & (legs_ > 0) & (m > 0)
    a[ink & (yy < hem)] = GREY + (255,)
    a[(legs_ > 0) & (yy >= hem)] = 0
    line = (legs_ > 0) & (np.abs(yy - hem) < LINE / 2 + 1) & (xx < 706) & (xx > 330)
    a[line] = INK + (255,)
    a[985:] = 0
    front = a.copy(); front[m > 0] = 0
    return a, front


def gun_field(X, Y, s):
    d = np.clip((455 - X) / 320, 0, 1.25) * (1 - smooth(Y, 610, 690))
    z = 2 * pi * (1. * d - s["wind"]) + Y * .004
    Y = Y - s["amp"] * 1.5 * d ** 1.2 * np.sin(z) + s["lift"] * d; X = X - s["amp"] * .8 * d * np.cos(z)
    e = np.clip((470 - X) / 400, 0, 1.2) * smooth(Y, 660, 760)
    Y = Y - s["hem"] * 1.6 * e * np.sin(2 * pi * (e - s["wind"]) + 1) + s["tail"] * e
    X, Y = turn(X, Y, smooth(X, 575, 625) * (1 - smooth(Y, 545, 600)) * (1 - smooth(Y, 400, 380 + 1e-3) * 0), s["hand"], 545, 505)
    return turn(X, Y, 1 - smooth(Y - np.clip(X - 580, 0, 60) * 9, 450, 492), s["nod"], 505, 480)


def chili(p, x, y, a, c, k=1.):
    o = p.push(a, 0, 0, x, y, k, k)
    p.shape([(-17, -34), (0, -40), (17, -34), (20, -4), (12, 30), (-6, 62), (-8, 26), (-18, 0)], c, wob=0)
    p.line([(0, -40), (4, -58)], w=9, wob=0); p.M = o


def cannon(p, s):
    """대포와 받침 다리 → 쫄병이 앉는 자리"""
    o = p.push(-.10 + s["ga"], 560, 860, 38 + s["gx"], s["gy"], s["gsx"], s["gsy"])
    P = lambda Q, c, **k: p.shape(Q, c, curve=False, wob=0, **k)
    T = lambda x, y: p.tf([(x, y)])[0] - (OX, OY)
    back, fr, seat = T(236, 930), T(925, 896), T(790, 822)
    m = p.M
    p.M = o
    for (hx, hy), pts in ((fr, s["trestle"][:2]), (back, s["trestle"][2:])):
        for fx, fy in pts: band(p, [(hx, hy), (fx, GY - 2 + fy)], 12, DARK, curve=False)
    p.M = m
    P([(60, 770), (128, 776), (128, 944), (60, 950), (34, 900), (34, 820)], DARK)
    q = p.push(s["crank"], 34, 860)
    p.line([(34, 860), (-6, 860), (-6, 800)], w=13, curve=False, wob=0); p.dot(-6, 792, 17); p.M = q
    P([(128, 790), (330, 800), (330, 920), (128, 930)], WHITE); P([(330, 788), (384, 788), (384, 932), (330, 932)], GRN)
    P([(384, 812), (930, 824), (930, 896), (384, 908)], WHITE)
    b = s["bulge"]
    if b > 0:
        x = 384 + 560 * s["bpos"]
        p.shape([(max(388, x - 130), 822), (x - 50, 816 - 34 * b), (x + 50, 816 - 34 * b), (min(926, x + 130), 828), (min(926, x + 130), 894), (x + 50, 904 + 34 * b), (x - 50, 904 + 34 * b), (max(388, x - 130), 902)], WHITE, wob=0)
    for x in (520, 660, 800): p.line([(x, 822), (x, 900)], w=7, curve=False, wob=0)
    g = s["mouth"]
    P([(930, 806 - 10 * g), (1066 + 20 * g, 776 - 26 * g), (1066 + 20 * g, 944 + 26 * g), (930, 914 + 10 * g)], DARK)
    p.dot(1068 + 20 * g, 860, 17 + 5 * g, INK, 84 + 26 * g); p.dot(1070 + 20 * g, 860, 7 + 4 * g, GRN, 56 + 24 * g)
    muzzle = T(1080, 860)
    p.M = o
    return seat, muzzle


def cheong_frame(s):
    b, f = pen(7), pen(8)
    cx, cy = 540 + s["rx"], 440 + s["ry"] + s["drop"]
    if s["drop"] < 1100:
        b.line(arc(cx, cy, 350 * s["rr"], 0, 360), w=LINE, wob=0)
        for i in range(20):
            a = i * 18 + 9 + s["ring"]
            x, y = arc(cx, cy, 350 * s["rr"], a, a + 1)[0]
            chili(b, x, y, math.radians(a - 90) + (.25 if i % 2 else -.25) + s["jig"] * sin(i * 2.4 + s["t"]), GRN if i % 2 else WHITE, .92 * s["sun"])
        if s["drop"]: b.c[OY + GY + 8:] = 0
    b.dot(540, GY + 6, 430, INK, 10)
    seat, muzzle = cannon(b, s)
    back, front = gunner_layers()
    cv = over(pm(b), warp(back, s, gun_field, (510., 1086.)))
    # 다리: 엉덩이 두 자리에서 땅 위 두 발로
    p = pen(2)
    if s["legs"] is not None:
        c, q = cos(s["lean"]), sin(s["lean"])
        hip = lambda x, y: np.array((510 + s["bx"] + (x - 510) * c - (y - 1086) * s["sy"] * q, 1086 + s["by"] + (x - 510) * q + (y - 1086) * s["sy"] * c))
        for (hx, hy), (fx, fy, fa), side in (((566, 712), s["legs"][0], 1), ((604, 712), s["legs"][1], 1)):
            h, an = hip(hx, hy), np.array((fx, fy - 74))
            k = ik(h, an, 184, 168, -side); limb(p, h, k, 34, 24); limb(p, k, an, 24, 14)
            boot(p, an, fa)
    cv = over(cv, pm(p)); cv = over(cv, warp(front, s, gun_field, (510., 1086.)))
    x, y = (seat + (0, -6)) if s["on"] else (s["px"], s["py"])
    bean(f, x, y, s["pal"], "chili")
    for k in s["shots"]: chili(f, *k)
    effects(f, s)
    cv = over(cv, pm(f))
    dx, dy = s["shake"]
    return cv2.warpAffine(cv, np.float32([[1, 0, dx], [0, 1, dy]]), (W, W)) if dx or dy else cv


STAND = [(352., GY - 4, 0.), (706., GY - 8, 0.)]
TRES = [(852., 0.), (1000., 0.), (206., 0.)]


def gun_base(t):
    s = base(t)
    s.update(ga=0., gx=0., gy=0., gsx=1., gsy=1., trestle=list(TRES), crank=0., bulge=0., bpos=0., mouth=0., rx=0., ry=0., jig=0., legs=list(STAND), on=True, px=0., py=0., shots=[], tail=0.)
    s["pal"] = pal(t, hands=((74, 242), (232, 214)))
    return s


def gun_walk():
    out = []
    for i in range(WALK):
        s = gun_base(i)
        ph = i / WALK * 2
        A, B = foot(ph, 62, 46), foot(ph + .5, 62, 46)
        s["legs"] = [(505 + A[0], GY - 4 + A[1], -.35 * min(0, A[1]) / -46 if A[1] < 0 else 0.), (585 + B[0], GY - 8 + B[1], -.35 * min(0, B[1]) / -46 if B[1] < 0 else 0.)]
        s["by"] = -4 - 7 * abs(osc(i, WALK, 2, .0)); s["sy"] = 1 + .006 * osc(i, WALK, 4); s["lean"] = .010 * osc(i, WALK, 2, .1)
        F = [foot(ph + o, 34, 40) for o in (.5, 0, .25)]
        s["trestle"] = [(x + a, b_) for (x, _), (a, b_) in zip(TRES, F)]
        s["ga"] = .022 * osc(i, WALK, 2, .2); s["gy"] = -8 - 8 * abs(osc(i, WALK, 2, .15)); s["gx"] = 4 * osc(i, WALK, 2, .3); s["crank"] = .25 * osc(i, WALK, 4, .2)
        s["wind"] = 2 * i / WALK; s["amp"] = 13; s["hem"] = 11; s["tail"] = 8; s["hand"] = .025 * osc(i, WALK, 2, .3); s["nod"] = .012 * osc(i, WALK, 2, .25)
        s["ring"] = 18 * i / WALK * 2; s["ry"] = -4 + 4 * osc(i, WALK, 4, .3)
        s["pal"] = pal(i, dy=-9 * max(0, osc(i, WALK, 4, .32)), sy=1 + .08 * osc(i, WALK, 4, .1), rot=.09 * osc(i, WALK, 2, .4), kick=.6, mouth="grit", hat=8 * max(0, osc(i, WALK, 4, .5)), hrot=-.1 * osc(i, WALK, 2, .5),
                       hands=((74, 242), (236 + 6 * osc(i, WALK, 2), 150 + 10 * osc(i, WALK, 4))))
        for e in range(0, WALK, 7):
            g = (i - e) % WALK
            if g < 9: s["fx"].append(("puff", (206 if (e // 7) % 2 else 860) - 5 * g, GY - 6 - 3 * g, 14 * sin(pi * min(1, .3 + g / 12)) + 2))
        out.append(s)
    return out


def gun_attack():
    """쫄병이 대포를 꾹 눌러 고추를 밀어 넣고, 청양이 가리키면 터진다. 반동에 대포가 밀리고 쫄병은 위로 튕겼다 다시 앉는다"""
    out = []
    for t in range(N):
        s = gun_base(t)
        K_ = lambda *k: float(key(t, *k))
        s["hand"] = K_((0, 0), (5, .08), (14, -.50), (17, -.46), (20, .10, "i"), (HIT, .02), (24, -.10), (30, .03), (36, 0)); s["nod"] = K_((0, 0), (14, -.05), (21, .05), (24, -.05), (32, 0))
        s["bx"] = K_((0, 0), (15, 8), (21, 4), (24, -26, "o"), (32, -20), (42, 0)); s["lean"] = K_((0, 0), (15, .02), (24, -.045, "o"), (34, 0)); s["sy"] = K_((0, 1), (5, .985), (15, 1.01), (22, .985), (28, 1))
        s["legs"] = [(352 + s["bx"] * .9, GY - 4, 0.), (706 + s["bx"] * .9, GY - 8, 0.)]
        s["gx"] = K_((0, 0), (6, 6), (17, 26), (20, 30), (24, -78, "o"), (33, -60), (43, 0)); s["ga"] = K_((0, 0), (15, .035), (20, .05), (24, -.13, "o"), (30, .02), (34, 0)); s["gsx"] = K_((0, 1), (16, .93), (21, .90), (HIT + 1, 1.08, "o"), (28, .97), (34, 1)); s["gsy"] = 1 / s["gsx"] ** .8
        if 14 <= t < HIT: s["gx"] += 4 * (-1) ** t
        s["trestle"] = [(x + s["gx"] * .85, -abs(K_((HIT, 0), (24, 26, "o"), (28, 0, "i"), (45, 0))) * (.4 + .3 * k)) for k, (x, _) in enumerate(TRES)]
        s["crank"] = K_((0, 0), (5, 0), (17, 2 * pi * 2, "l"), (45, 2 * pi * 2)); s["bulge"] = K_((5, 0), (9, 1), (19, 1.35), (21, 1.2), (HIT, 0)); s["bpos"] = K_((6, .05), (17, .35), (21, .92, "i"))
        s["mouth"] = K_((0, 0), (12, -.3), (20, -.4), (HIT, 1.5, "o"), (27, -.2), (33, 0))
        s["wind"] = t / 23; s["amp"] = K_((0, 9), (20, 12), (24, 30, "o"), (42, 9)); s["lift"] = K_((0, 0), (17, -14), (25, 46, "o"), (36, -8), (44, 0)); s["hem"] = K_((0, 8), (20, 10), (24, 24, "o"), (42, 8)); s["tail"] = K_((0, 0), (17, -10), (25, 70, "o"), (36, -8), (44, 0))
        s["ring"] = K_((0, 0), (17, -28), (25, 54, "o"), (45, 36)); s["rr"] = K_((0, 1), (17, .94), (23, 1.10, "o"), (32, 1)); s["jig"] = K_((21, 0), (23, .5), (36, 0)); s["sun"] = K_((20, 1), (23, 1.16), (32, 1))
        s["shake"] = ((-1) ** t * (HIT + 6 - t) * 2.4, (HIT + 6 - t) * 2.2 * (-1) ** (t // 2)) if HIT <= t < HIT + 6 else (0, 0)
        if HIT + 1 <= t < 36:
            u = (t - HIT - 1) / 13; s["on"] = False
            s["px"] = 860 - 70 * u + 20 * sin(pi * u); s["py"] = 790 - 520 * sin(pi * u) ** .85
            s["pal"] = pal(t, rot=-2 * pi * u, eye="wide", mouth="open", kick=1.4, hat=float(key(t, (HIT, 0), (28, 60, "o"), (35, 0, "i"))), hands=((52, 128 + 14 * sin(t * 2)), (242, 122 - 14 * sin(t * 2))))
        else:
            push = K_((0, 0), (5, 0), (9, 1), (HIT, 1), (HIT + 1, 0))
            s["pal"] = pal(t, sy=K_((0, 1), (4, 1.10), (9, .80), (12, .90), (17, .76), (21, .82), (36, .66), (40, 1.10), (45, 1)), rot=.10 * push + .05 * push * (-1) ** t * (t > 12), eye="pinch" if 5 <= t < HIT + 1 or 36 <= t < 41 else "dot", mouth="grit" if 4 <= t < 42 else "flat",
                           hat=K_((36, 0), (39, 26, "o"), (43, 0, "i")), hands=((74 + 20 * push, 242), (232 - 20 * push, 214 + 28 * push)))
        g = t - HIT; X, Y = 1190. + s["gx"] * .4, 800.
        if 0 <= g < 4: s["fx"].append(("boom", X + 60 + 18 * g, Y, [190, 240, 205, 120][g], .25 * g, GRN))
        rays(s, g, X + 40, Y, GRN, (-.95, -.62, -.32, 0., .32, .62, .95), 220, 60)
        for k, (a, v) in enumerate(((-.30, 1.), (-.12, 1.25), (.05, 1.35), (.22, 1.15), (.38, .9))):
            if 0 <= g < 5:
                r = 130 + 78 * g * v; s["shots"].append((X + r * cos(a), Y + r * sin(a), a - pi / 2 + .5 * g * (.3 if k % 2 else -.3), GRN if k % 2 == 0 else WHITE, 1.15))
        if 0 <= g < 16:
            e = 1 - (1 - g / 16) ** 2.4
            for k, (a, r, z) in enumerate(((-.75, 150, 74), (-.38, 235, 92), (0., 290, 104), (.34, 240, 88), (.7, 160, 72))):
                s["fx"].insert(0, ("puff", X + (60 + r * e) * cos(a), Y + (60 + r * e) * sin(a) - 40 * e, z * (1 - g / 16) ** .7 + 2, (198, 236, 176)))
        dust(s, g, 13, 540, 420, 26)
        out.append(s)
    return out


# ================================================================ 셋이 같이 쓰는 동작
SUN = {"HeroCook": (soup_base, seolleong_frame, soup_walk, soup_attack), "HeroPot": (gama_base, gama_frame, gama_walk, gama_attack), "HeroSpice": (gun_base, cheong_frame, gun_walk, gun_attack)}


def sway(name, s, i, n, k=1.):
    """숨쉬기 흔들림 한 바퀴 (n 장)"""
    w = lambda m=1, p=0.: osc(i, n, m, p) * k
    s["wind"] = i / n * (2 if n > 40 else 1); s["by"] += -3 + 3 * w(2); s["sy"] = 1 + .005 * w(2, .1); s["nod"] += .012 * w(1, .2); s["amp"] = 9
    b = s["pal"]; b["sy"] = 1 + .025 * w(2, .1); b["rot"] = .03 * w(1, .2)
    if name == "HeroCook": s["ry"] = 5 * w(1, .3); s["ring"] = 3 * w(); s["bend"] = [.018 * w(1, .1 * q) for q in range(4)]; s["eggr"] = .04 * w(1, .3)
    elif name == "HeroPot": s["swing"] = [.06 * w(1, .1), .08 * w(1, .25), .045 * w(1, .2)]; s["pole"] = .012 * w(); s["ring"] = 3 * w(1, .2); s["hand"] = .03 * w(1, .3); s["psy"] = 1 + .01 * w(2)
    else: s["ring"] = 3 * w(1, .2); s["ry"] = 4 * w(1, .3); s["gsy"] = 1 + .012 * w(2, .1); s["hand"] = .015 * w(1, .3)
    return s


def idle(name, n=60):
    out = []
    for i in range(n):
        s = sway(name, SUN[name][0](i), i, n)
        s["pal"]["look"] = (-6, 0) if 14 <= i < 26 else (6, 0) if 32 <= i < 46 else (0, 0)
        s["pal"]["hat"] = float(key(i, (48, 0), (51, 12, "o"), (55, 0, "i"), (59, 0)))
        out.append(s)
    return out


def hurt(name, n=14):
    out = []
    for i in range(n):
        s = sway(name, SUN[name][0](i), 0, 60)
        k = float(key(i, (0, .7), (2, 1, "o"), (8, -.15), (13, 0)))
        s["bx"] = -26 * k; s["lean"] = -.05 * k; s["nod"] = -.08 * k; s["lift"] = 34 * k; s["amp"] = 9 + 12 * abs(k); s["wind"] = i / 14; s["ring"] = -10 * k
        b = s["pal"]; b.update(eye="pinch" if i < 9 else "dot", mouth="grit" if i < 9 else "flat", sy=1 - .22 * max(0, k), rot=-.18 * k, hat=float(key(i, (0, 6), (3, 34, "o"), (8, 0, "i"), (13, 0))), hrot=-.15 * k)
        if name == "HeroCook": s["bend"] = [-.10 * k, -.08 * k, -.09 * k, -.15 * k]; s["tip"] = [-.1 * k] * 4; s["rx"] = -14 * k
        elif name == "HeroPot": s["swing"] = [-.30 * k, -.40 * k, -.26 * k]; s["rock"] = -.05 * k; s["pole"] = -.05 * k; s["psy"] = 1 - .06 * max(0, k)
        else: s["gx"] = -30 * k; s["ga"] = -.05 * k; s["jig"] = .3 * k; s["rx"] = -12 * k; s["legs"] = [(352 - 10 * k, GY - 4, 0.), (706 - 10 * k, GY - 8, 0.)]
        out.append(s)
    return out


def dazed(name, n=30):
    out = []
    for i in range(n):
        s = sway(name, SUN[name][0](i), i, n, 1.6)
        s["lean"] = .035 * osc(i, n, 1, .1); s["nod"] = .10 * osc(i, n, 1, .25)
        s["pal"].update(eye="spin", mouth="open", rot=.14 * osc(i, n, 1, .1), hrot=.14 * osc(i, n, 1, .3))
        x, y = {"HeroCook": (1010, 178), "HeroPot": (1018, 210), "HeroSpice": (836, 545)}[name]
        for q in range(3):
            a = 2 * pi * (i / n + q / 3); s["fx"].append(("star", x + 92 * cos(a), y + 17 * sin(a), 15 + 3 * sin(a), .4 * sin(a), (244, 196, 72)))
        if name == "HeroSpice": s["legs"] = list(STAND)
        out.append(s)
    return out


def death(name, n=66):
    """고리와 매단 것이 떨어지고, 영웅은 눈을 감은 채 앞으로 넘어간다. 쫄병만 남아 흰 깃발을 든다"""
    out = []
    for i in range(n):
        s = sway(name, SUN[name][0](i), 0, 60)
        f = max(0, i - 8) / FPS; s["drop"] = min(1500., 1500 * f * f)
        u = float(key(i, (10, 0), (28, 1, "i"), (31, .95, "o"), (35, 1, "i")))
        s["lean"] = float(key(i, (0, -.04), (6, .02), (10, 0))) * (1 - u) + 1.46 * u; s["flat"] = 1 - .52 * u
        s["lift"] = float(key(i, (0, 0), (9, 34), (22, 90), (31, -20, "i"), (40, 0))); s["amp"] = 9 * (1 - u) + 3; s["wind"] = min(i, 40) / 28
        b = s["pal"]; b.update(eye="pinch" if i < 24 else "dead", mouth="open" if i < 30 else "flat", hat=float(key(i, (0, 0), (6, 30, "o"), (14, 0, "i"), (26, 0), (30, 40, "o"), (36, 0, "i"))))
        land = 0
        if name == "HeroCook":
            s["bx"] = -330 * u; s["by"] = -60 * u; g = float(key(i, (6, 0), (24, 1, "i"), (27, .93, "o"), (31, 1, "i")))
            s["stiff"] = True; s["bend"] = [-1.46 * g, -1.42 * g, 1.40 * g, .05 * sin(i * .5) * (1 - g)]; s["reach"] = [0, 0, 0, -420 * g]; s["feet"] = [(500 * g, -16 * g), (240 * g, -14 * g), (60 * g, -14 * g), (130 * g, 0)]; s["shade"] = 1.; land = (1130, GY - 330)
        elif name == "HeroPot":
            s["by"] = -20 - 30 * u; s["bx"] = -240 * u; s["fire"] = max(0., 1 - i / 26); s["psy"] = float(key(i, (0, 1), (12, 1), (30, .80, "i"), (34, .9), (40, .84))); s["swing"] = [0, 0, float(key(i, (8, 0), (20, .2), (30, 0)))]
            s["have"] = [1, 1]; s["drop"] = min(1500., s["drop"]); land = (1018, GY - 250)
        else:
            s["bx"] = -250 * u; s["by"] = -46 * u; s["legs"] = [(352 - 90 * u, GY - 4 - 26 * u, .8 * u), (706 - 470 * u, GY - 8 - 60 * u * sin(pi * u) - 16 * u, .9 * u)]; s["rx"] = 0
            g = float(key(i, (12, 0), (26, 1, "i"), (29, .9, "o"), (33, 1, "i"))); s["gy"] = 118 * g; s["ga"] = .10 * g; s["trestle"] = [(x + e * g, -10 * g) for (x, _), e in zip(TRES, (-150, 170, -120))]; land = None
        s["legs"] = s.get("legs", None)
        if i >= 40:
            h = float(key(i, (40, 0), (47, 1, "o")))
            if name == "HeroSpice": b["hands"] = ((74, 242), (236, 190 - 60 * h)); b["flag"] = True
            s["flagup"] = h
        for g0, r, x0, far in ((22, 26, 760, 420), (30, 22, 560, 520)): dust(s, i - g0, 13, x0, far, r)
        out.append(s)
    return out


def finish(name, st):
    """머리카락·옷·고리가 한 박자 늦게 따라오는 것은 동작 열쇠에 이미 들어 있다. 깃발만 여기서 얹는다"""
    for s in st:
        if s.get("flagup"):
            x, y = {"HeroCook": (1192, GY - 288), "HeroPot": (1104, GY - 130), "HeroSpice": (956, GY - 230)}[name]
            s["fx"].append(("flag", x, y + 70 * (1 - s["flagup"]), .12 * sin(s["t"] * .55)))
    return st


def states(name, action):
    _, _, walk, attack = SUN[name]
    made = {"Walk": walk, "Attack": attack, "Hit": lambda: hurt(name), "Dazed": lambda: dazed(name), "Idle": lambda: idle(name), "Death": lambda: death(name)}[action]()
    return finish(name, made)


def frame(name, s):
    return SUN[name][1](s)


_effects = effects


def effects(p, s):      # 불꽃은 시간에 따라 흔들려 따로 그린다
    for f in s["fx"]:
        if f[0] == "flame": flame(p, f[1], f[2], f[3], VIO, f[4])
    _effects(p, s)
