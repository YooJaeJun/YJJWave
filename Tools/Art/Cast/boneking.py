"""보스 해골 왕: 등이 굽고 팔이 땅에 끌리는 뿔 달린 거대 해골. 검은 덩어리에 흰 뼈, 강조색은 푸른 불 하나.

승인받은 시안(AI/Approved/Cast_BoneKing.png)을 그린 붓 그대로 관절마다 나누어 움직인다.
팔은 두 마디 역관절, 왕관·불꽃·갈기·턱은 용수철로 늦게 따라온다. 좌표 1 = 시안 좌표 1, 오른쪽을 본다.
"""
import math

import cv2
import numpy as np

from bear import key, spring, steps

pi, sin, cos = math.pi, math.sin, math.cos
S = 2                                       # 판은 좌표의 두 배로 그린다 (굽는 쪽이 줄인다)
X0, Y0, VW, VH = -460, -640, 1900, 1410     # 그리는 판 (왼쪽 위, 크기)
UNIT = .205                                 # 좌표 1 = 전장 크기
GROUND, FOOTX = 684., 430.
HIT = 26                                    # 공격이 맞는 장 (전체 52 장의 절반)
STRIDE = 270.                               # 걸음 한 바퀴에 나아가는 거리
INK, WHITE, IRON, IRONH = (20, 18, 20), (255, 255, 255), (58, 60, 68), (104, 108, 118)
FIRE, BONE, BONES, DUST = (96, 214, 222), (250, 248, 240), (196, 198, 200), (238, 226, 198)


# ---- 붓: 점 (x, y, 1) 은 뾰족한 모서리

def cat(P,n=18):
    P=np.array(P,float); m=len(P); out=[]
    for i in range(m-1):
        a,b,c,d=P[max(i-1,0)],P[i],P[i+1],P[min(i+2,m-1)]; t=np.linspace(0,1,n,endpoint=False)[:,None]
        out.append(.5*(2*b+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3))
    return np.r_[np.concatenate(out),P[-1:]]
def path(P,closed=True):
    K=[i for i,p in enumerate(P) if len(p)>2 and p[2]]; X=[p[:2] for p in P]
    if closed:
        if not K:
            n=len(X); q=cat([X[i%n] for i in range(-2,n+3)]); return q[36:36+18*n]
        P=P[K[0]:]+P[:K[0]]+[P[K[0]]]; X=[p[:2] for p in P]; K=[i for i,p in enumerate(P) if len(p)>2 and p[2]]
    else: K=sorted(set([0]+K+[len(P)-1]))
    return np.concatenate([cat(X[a:b+1]) for a,b in zip(K,K[1:])])
def ell(x,y,rx,ry=None,a=0,n=60,t0=0,t1=2*math.pi):
    t=np.linspace(t0,t1,n,endpoint=t1-t0<6.28); c,s=math.cos(a),math.sin(a); u,v=rx*np.cos(t),(ry or rx)*np.sin(t)
    return np.c_[x+u*c-v*s,y+u*s+v*c]
def lock(C,w,tip=0,root=.5,bulge=.35,e=1.5):
    """머리카락·불꽃·찢어진 천 한 가닥: 가운데 줄 C 를 따라 w 만큼 부풀었다가 끝에서 뾰족"""
    q=cat(C,24); t=np.linspace(0,1,len(q)); d=np.gradient(q,axis=0); d/=np.maximum(np.hypot(*d.T),1e-6)[:,None]; nn=np.c_[-d[:,1],d[:,0]]
    k=np.where(t<bulge,root+(1-root)*np.sin(t/bulge*math.pi/2),tip+(1-tip)*(1-np.clip((t-bulge)/(1-bulge),0,1)**e)); r=(w/2*k)[:,None]
    return np.r_[q+nn*r,(q-nn*r)[::-1]]


def Tr(x, y):
    return np.array([[1, 0, x], [0, 1, y], [0, 0, 1.]])


def Ro(a, at=None):
    c, q = cos(a), sin(a)
    m = np.array([[c, -q, 0], [q, c, 0], [0, 0, 1.]])
    return m if at is None else Tr(*at) @ m @ Tr(-at[0], -at[1])


def Sc(a, b):
    return np.diag([a, b, 1.])


EYE = np.eye(3)


class Pen:
    def __init__(s):
        s.c = np.zeros((VH * S, VW * S, 4), np.uint8)
        s.to(EYE)

    def to(s, M):
        s.M = Tr(-X0, -Y0) @ M
        return s

    def tf(s, p):
        p = np.asarray(p, float)
        return np.c_[p, np.ones(len(p))] @ s.M.T[:, :2]

    def px(s, p):
        return np.round(s.tf(p) * S).astype(np.int32)

    def poly(s, p, col):
        cv2.fillPoly(s.c, [s.px(p)], col + (255,))

    def dot(s, x, y, r, ry=None, col=INK):
        s.poly(ell(x, y, r, ry), col)

    def trail(s, q, w):
        z = np.round(q * S).astype(int)
        keep = [0]
        for i in range(1, len(z)):
            if abs(z[i] - z[keep[-1]]).max() > 2 or i == len(z) - 1:
                keep.append(i)
        for i, j in zip(keep, keep[1:]):
            cv2.line(s.c, tuple(map(int, z[i])), tuple(map(int, z[j])), s.col + (255,), max(1, int(round((w[i] + w[j]) / 2 * S))))

    def edge(s, p, w):
        """아래·오른쪽은 굵게, 위·왼쪽은 가늘게"""
        q = s.tf(p)
        q = np.r_[q, q[:1]]
        d = np.gradient(q, axis=0)
        d /= np.maximum(np.hypot(*d.T), 1e-6)[:, None]
        side = 1 if np.sum(q[:-1, 0] * q[1:, 1] - q[1:, 0] * q[:-1, 1]) > 0 else -1
        s.col = INK
        s.trail(q, w * (1 + .28 * (np.c_[d[:, 1], -d[:, 0]] * side @ np.array([.35, .94]))))

    def line(s, P, w, col=INK, a=.35, b=.35):
        """양끝이 가늘어지는 붓질"""
        q = s.tf(path(P, False))
        t = np.linspace(0, 1, len(q))
        s.col = col
        s.trail(q, w * np.minimum(1, np.minimum(a + (1 - a) * t / .25, b + (1 - b) * (1 - t) / .25)))

    def shape(s, P, fill=WHITE, w=9, shade=(), sc=BONES):
        """shade: 안에만 칠해지는 그림자 덩어리들"""
        p = P if isinstance(P, np.ndarray) else path(P)
        s.poly(p, fill)
        q = s.px(p)
        x0, y0 = np.maximum(q.min(0) - 2, 0)
        x1, y1 = q.max(0) + 3
        for h in shade:
            h = h if isinstance(h, np.ndarray) else path(h)
            roi = s.c[y0:y1, x0:x1]
            if roi.size == 0:
                continue
            a = np.zeros(roi.shape[:2], np.uint8)
            b = a.copy()
            o = np.array([x0, y0], np.int32)
            cv2.fillPoly(a, [q - o], 255)
            cv2.fillPoly(b, [s.px(h) - o], 255)
            roi[(a & b) > 0] = sc + (255,)
        s.edge(p, w)


# ---- 뼈

def bone(p, a, b, w, k=.62):
    """마디 두 쌍과 대 하나: 겉선을 먼저 한꺼번에 긋고 속을 채워 이음매가 없다"""
    a, b = np.array(a, float), np.array(b, float)
    d = (b - a) / max(np.hypot(*(b - a)), 1e-6)
    n = np.array([-d[1], d[0]])
    r = w * k
    p.to(EYE)
    ends = [a + n * r * .72, a - n * r * .72, b + n * r * .72, b - n * r * .72]
    rod = [(*a, 1), (*b, 1)]
    for q in ends:
        p.dot(*q, r + 10)
    p.line(rod, w + 20, a=1, b=1)
    for q in ends:
        p.dot(*q, r, col=BONE)
    p.line(rod, w, BONE, 1, 1)
    g = n if n[1] > 0 else -n
    p.line([(*(a + g * w * .32 + d * r), 1), (*(b + g * w * .32 - d * r), 1)], w * .36, BONES, 1, 1)
    for q in (a, b):
        p.dot(*(q + g * r * .95), r * .55, r * .5, col=BONES)


def hand(p, x, y, a, z=1.):
    """마디뼈 넷과 굵은 발톱. 각도 0 = 발톱이 땅을 찍는다"""
    M = Tr(x, y) @ Ro(a) @ Sc(z, z)
    for i, (dx, da) in enumerate(((-58, .10), (-18, -.06), (24, -.24), (62, -.46))):
        L, w = 74 - 4 * i, 17
        p.to(M @ Tr(dx, 8 + abs(i - 1.2) * 5) @ Ro(da))
        p.shape([(-w, -6, 1), (-w * 1.05, L * .45), (-w * .1, L, 1), (w * .95, L * .4), (w, -6, 1)], BONE, 8, [[(-w * 1.4, -10), (-w * .2, -10), (-w * .3, L * .5), (-w * .1, L + 4), (-w * 1.6, L * .6)]])
    p.to(M)
    for dx, dy in ((-56, 0), (-18, -12), (22, -10), (58, 2)):
        p.shape(ell(dx, dy, 27, 25), BONE, 9, [ell(dx - 16, dy + 16, 27, 22)])


def joint(A, B, l1, l2, side):
    """두 마디 관절 자리. 손이 멀면 뼈가 조금 늘어난다"""
    d = B - A
    L = max(np.hypot(*d), 1e-6)
    k = max(1., L / (l1 + l2 - 1))
    l1, l2 = l1 * k, l2 * k
    q = min(max(L, abs(l1 - l2) + 1), l1 + l2 - .5)
    u = d / L
    a = (l1 * l1 - l2 * l2 + q * q) / (2 * q)
    return A + u * a + side * math.sqrt(max(0, l1 * l1 - a * a)) * np.array([-u[1], u[0]])


def wrist(h, z):
    """손등에서 팔뚝이 붙는 자리"""
    x, y, a = h
    return np.array([x + sin(a) * 26 * z - cos(a) * 16 * z, y - cos(a) * 26 * z - sin(a) * 16 * z])


def flame(p, x, y, w, h, seed, ph, dx=0., inner=True):
    """불꽃: 혀끝마다 다르게 널름거리고, 움직이면 뒤로 눕는다 (dx)"""
    if h < 34:
        return
    f = lambda i, c: 1 + .13 * sin(ph * c + seed * 2.1 + i * 1.9)
    j = lambda i: .07 * w * sin(ph + seed + i * 2.4)
    at = lambda u, v, c=0: (x + w * u + dx * max(v, 0) ** 1.6, y - h * v, c)
    p.shape([at(-.5, .12), at(-.55, .42), at(-.34 + j(0) / w, .72 * f(0, 1), 1), at(-.2, .48), at(j(1) / w, f(1, 2), 1), at(.2, .52), at(.38 + j(2) / w, .78 * f(2, 1), 1), at(.54, .36), at(.46, .08), at(0, -.06)], FIRE, 8)
    if inner:
        p.poly(path([at(-.24, .08), at(-.2, .3), at(.02, .56 * f(1, 2), 1), at(.22, .28), at(.2, .06), at(0, 0)]), WHITE)


def jag(a, b, n, d, bulge=0, seed=1):
    """a 에서 b 로 가며 삐죽삐죽한 털끝"""
    r = np.random.RandomState(seed)
    a, b = np.array(a, float), np.array(b, float)
    u = (b - a) / np.hypot(*(b - a))
    m = np.array([u[1], -u[0]])
    o = []
    for i in range(n):
        o.append((*(a + (b - a) * i / n + m * bulge * sin(pi * i / n)), 1))
        t = (i + .72) / n
        o.append((*(a + (b - a) * t + m * (bulge * sin(pi * t) + d * r.uniform(.7, 1.3))), 1))
    return o


MANE = [(560, 150, 1), (430, 70), (280, 60), (140, 130)] + jag((110, 160), (-70, 430), 5, 56, 18, 3) + jag((-80, 450), (-40, 640), 3, 40, 6, 5) + jag((-30, 640), (470, 640), 9, -36, 0, 7) + [(560, 600, 1), (640, 440), (650, 300)]
SPIKES = ((420, 104, .16, 104), (318, 84, -.06, 128), (218, 104, -.32, 132), (138, 160, -.62, 122), (74, 244, -.9, 104), (34, 340, -1.1, 86))


def skull(p, M, s):
    horn = lambda P, D: p.shape(P, BONE, 12, [D])
    p.to(M)
    horn([(70, -150, 1), (150, -210), (250, -240), (330, -330), (352, -430, 1), (400, -310), (360, -190), (250, -110), (140, -70, 1)], [(90, -90), (250, -150), (350, -240), (372, -400), (430, -300), (360, -100), (150, -30)])
    # 아래턱: 쩍 벌어진 주걱턱과 엄니
    J = M @ Tr(-90, 70) @ Ro(.20 * s["jaw"]) @ Tr(90, -70)
    a = lambda *q: tuple((np.linalg.inv(M) @ J @ [*q, 1.])[:2])
    p.to(M).poly(path([(-60, 40, 1), (240, 30, 1), (*a(232, 100), 1), a(180, 150), a(20, 140), a(-60, 90)]), INK)
    p.to(J)
    p.shape([(-120, 40, 1), (-104, 120), (-40, 196), (90, 226), (214, 206), (268, 150), (262, 96, 1), (214, 112), (120, 128), (10, 116), (-50, 60, 1)], BONE, 12, [[(-130, 40), (-70, 130), (60, 186), (200, 170), (290, 120), (280, 240), (0, 270), (-160, 160)]])
    p.poly(path([(-60, 64, 1), (110, 52 if s["jaw"] > .4 else 90), (250, 40 if s["jaw"] > .4 else 86, 1), (236, 116), (200, 140), (60, 150), (-40, 90)]), INK)
    for x, y, w, h, b in ((232, 112, 22, 128, .10), (178, 126, 17, 62, -.02), (132, 134, 16, 54, -.05), (86, 134, 16, 58, -.04), (40, 126, 15, 46, -.06)):
        p.to(J @ Tr(x, y) @ Ro(b)).shape([(-w, 8, 1), (-w * .9, -h * .4), (0, -h, 1), (w * .9, -h * .4), (w, 8, 1)], BONE, 8)
    # 머리통: 이마가 낮고 주둥이가 앞으로 나온 짐승 해골
    p.to(M)
    p.shape([(-190, -20), (-196, -120), (-130, -206), (0, -236), (120, -206), (186, -138), (216, -84, 1), (262, -60), (292, -6), (284, 52, 1), (236, 62), (150, 70), (60, 66), (0, 84), (-50, 112, 1), (-96, 84), (-150, 60)],
            BONE, 13, [[(-230, -80), (-150, -40), (-96, 40), (-20, 44), (70, 30), (180, 44), (300, 24), (300, 120), (-240, 140)]])
    for x, w, h, b in ((262, 19, 58, .06), (216, 18, 76, .03), (170, 17, 58, 0), (126, 17, 70, 0), (82, 16, 52, 0), (42, 15, 48, .05)):
        p.to(M @ Tr(x, 56) @ Ro(b)).shape([(-w, -8, 1), (-w * .9, h * .4), (0, h, 1), (w * .9, h * .4), (w, -8, 1)], BONE, 8)
    # 눈구멍 속 불꽃
    p.to(M)
    p.shape([(-46, -96, 1), (20, -66), (96, -36, 1), (92, 16), (44, 42), (-16, 26), (-52, -30)], INK, 6)
    p.shape([(158, -62, 1), (196, -46), (214, -22), (200, 8), (168, 6), (150, -26)], INK, 6)
    e, (lx, ly) = s["eye"], s["look"]
    if e > .05:
        flat = min(e, 1.)
        size = max(e, 1.)
        p.dot(34 + lx, -8 + ly, 21 * size, 21 * size * flat, FIRE)
        p.dot(184 + lx * .5, -20 + ly * .5, 10 * size, 11 * size * flat, FIRE)
        if flat > .5:
            p.dot(38 + lx, -8 + ly, 9, 9, WHITE)
    p.shape([(236, -22, 1), (254, -6), (250, 22, 1), (232, 12)], INK, 5)
    p.line([(-66, -112, 1), (20, -82), (112, -44, 1)], 15, a=.6, b=.5)
    p.line([(-90, -196, 1), (-64, -160, 1), (-84, -132, 1), (-52, -100, 1)], 8, a=.9, b=.3)
    p.line([(-64, -160, 1), (-34, -150, 1)], 7, a=.8, b=.3)
    p.line([(-120, 20), (-90, 36), (-66, 74)], 8, a=.4, b=.4)
    horn([(-150, -96, 1), (-236, -136), (-300, -230), (-292, -350), (-204, -460, 1), (-226, -330), (-196, -236), (-120, -190), (-52, -206, 1), (-70, -120)], [(-130, -80), (-230, -130), (-306, -240), (-290, -360), (-400, -300), (-300, -60)])
    for a, b in (((-262, -166), (-196, -214)), ((-292, -226), (-216, -260)), ((-298, -292), (-224, -306))):
        p.line([a, ((a[0] + b[0]) / 2 + 4, (a[1] + b[1]) / 2 + 12), b], 8, a=.5, b=.3)


def crown(p, M, s):
    """불타는 왕관: 이마에 박힌 쇠 왕관에서 푸른 불이 솟는다"""
    if s["fallen"] is not None:
        x, y, a = s["fallen"]
        p.to(Tr(x, y) @ Ro(a))
    else:
        p.to(M @ Tr(40, -196 - max(0., s["Lhop"])) @ Ro(.10 + s["Ltip"]))
    for x, w, h, seed in ((-62, 64, 104, 1), (0, 78, 146, 2), (64, 60, 100, 3)):
        flame(p, x, -30, w, h * s["fire"], seed, s["ph"], s["Lfire"])
    p.shape([(-104, 34, 1), (-116, -62, 1), (-62, -18, 1), (-40, -84, 1), (0, -24, 1), (42, -84, 1), (62, -18, 1), (116, -60, 1), (104, 34, 1), (0, 52)], IRON, 10, [[(-96, -20), (-84, -16), (-82, 30), (-94, 26)], [(60, 0), (96, -20), (94, -8), (60, 10)]], IRONH)
    for x in (-58, 0, 58):
        p.dot(x, 16 - abs(x) * .04, 10, col=FIRE if s["fire"] > .05 else INK)


# ---- 자세

NEAR, FAR = (440., 590., -.06), (800., 602., 0.)
FEET = ((130., 606., -.1), (272., 606., -.1))
HIPS = ((60., 500.), (190., 500.))
NECK = (560., 290.)
PIVOT = (160., 590.)


def rest(**k):
    """x·bob 옮김, lean 기울기(- 앞몸이 들린다), sy 눌림, near·far 손 (x, y, 각도), feet 발 둘, hx·hy·ha 머리, jaw 턱 (1 = 시안만큼 벌림), eye 눈불 크기, fire 불 세기"""
    s = dict(x=0., bob=0., lean=0., sy=1., near=NEAR, far=FAR, feet=FEET, hx=0., hy=0., ha=0., jaw=1., eye=1., look=(0., 0.), fire=1., ember=1., fallen=None, smear=None, dust=None, crack=None, pillar=None, ph=0.)
    s.update(k)
    return s


def body_matrix(s):
    return Tr(s["x"], -s["bob"]) @ Ro(s["lean"], PIVOT) @ Tr(300, 640) @ Sc(s["sy"] ** -.6, s["sy"]) @ Tr(-300, -640)


def head_matrix(s):
    B = body_matrix(s)
    at = (B @ [*NECK, 1])[:2]
    f = .6 + .4 * s["sy"]
    return Tr(at[0] + s["hx"], at[1] + s["hy"]) @ Ro(s["lean"] + s["ha"]) @ Sc(f ** -.6, f) @ Tr(-NECK[0], -NECK[1]) @ Tr(640, 210) @ Ro(.10) @ Sc(.98, .98)


def follow(st, loop):
    """불꽃·왕관·갈기의 뒤따름을 미리 센다"""
    M = [head_matrix(s) for s in st]
    top = np.array([(m @ [40, -260, 1])[:2] for m in M])
    turn = [math.atan2(m[1, 0], m[0, 0]) for m in M]
    tail = np.array([(body_matrix(s) @ [-20, 420, 1])[:2] for s in st])
    fire = spring(top[:, 0], loop, 240, .5, 110)
    hop, tip = -spring(top[:, 1], loop, 520, .3, 60), spring(turn, loop, 380, .22, .35)
    sway, flap = spring(tail[:, 0], loop, 230, .24, 70), spring(tail[:, 1], loop, 260, .24, 60)
    lag = spring([s["jaw"] for s in st], loop, 900, .25, .5)
    n = len(st)
    for i, s in enumerate(st):
        s.update(Lfire=fire[i], Lhop=hop[i] - 6, Ltip=tip[i], Lsway=sway[i], Lflap=flap[i], ph=2 * pi * i * max(1, round(n / 12)) / n)
        s["jaw"] = max(-.35, s["jaw"] + lag[i])
    return st


def frame(s):
    p = Pen()
    B, M = body_matrix(s), head_matrix(s)
    at = lambda q: (B @ [*q, 1])[:2]
    if s["dust"]:
        dust(p, *s["dust"])
    if s["crack"]:
        crack(p, *s["crack"])
    if s["pillar"]:
        pillar(p, *s["pillar"], s["ph"])
    # 먼 팔
    p.to(B).shape([(560, 260), (700, 330), (760, 420), (740, 470, 1), (640, 430), (540, 380)], INK, 6)
    A, W = at((690, 380)), wrist(s["far"], .86)
    E = joint(A, W, 160, 92, -1)
    bone(p, E + (W - E) * .08, W, 40)
    bone(p, A, E, 46)
    hand(p, *s["far"], .86)
    # 등의 검은 누더기: 산처럼 굽은 등, 꼬리로 갈수록 늦게 따라온다
    wind = lambda k, x, y: 7 * k * sin(s["ph"] * .5 * 2 + x * .013 + y * .021)
    I = np.linalg.inv(B)
    mane = []
    for q in MANE:
        k = min(max((470 - q[0]) / 520, 0), 1) ** 1.2
        x, y = at(q[:2])
        x, y = x + s["Lsway"] * k + wind(k, *q[:2]), min(y + s["Lflap"] * k * .7 + wind(k, q[1], q[0]), GROUND - 4 + 4 * sin(q[0]))
        mane.append((*(I @ [x, y, 1])[:2], *q[2:]))
    p.to(B).shape(mane, INK, 8)
    for i, (x, y, a, L) in enumerate(SPIKES):
        k = min(max((470 - x) / 520, 0), 1) ** 1.2
        p.to(Tr(s["Lsway"] * k, s["Lflap"] * k * .7) @ B @ Tr(x, y) @ Ro(a + s["Lsway"] * .0016 - s["Lflap"] * .0022))
        p.shape([(-30, 22, 1), (-24, -L * .35), (-4, -L, 1), (20, -L * .35), (32, 22, 1), (0, 34)], BONE, 10, [[(-40, 30), (-6, 20), (-6, -L * .5), (-4, -L - 6), (-50, -L * .4)]])
        p.poly(ell(0, 34, 36, 18), INK)
    for hip, foot in zip(HIPS, s["feet"]):
        bone(p, at(hip), wrist(foot, .5), 46)
        hand(p, *foot, .72)
    # 갈비 우리 속의 불
    p.to(B).shape([(420, 250), (560, 270), (640, 360), (640, 470), (560, 560), (440, 560), (370, 460), (370, 340)], INK, 6)
    flame(p, 516, 540, 190, 250 * s["ember"], 8, s["ph"], s["Lfire"] * .5)
    for y, w in ((330, 150), (388, 164), (446, 158), (502, 128)):
        for rib in ([(516 - w * .98, y - 44), (516 - w * .9, y + 14), (516 - w * .42, y + 34), (506, y + 16)], [(516 + w * .86, y - 44), (516 + w * .84, y + 10), (516 + w * .4, y + 32), (526, y + 16)]):
            p.line(rib, 34, a=.8, b=.7)
            p.line(rib, 17, BONE, .7, .6)
    p.line([(516, 300, 1), (516, 540, 1)], 40, a=1, b=.7)
    p.line([(516, 300, 1), (516, 534, 1)], 22, BONE, 1, .6)
    skull(p, M, s)
    if s["fallen"] is None:
        crown(p, M, s)
    # 가까운 팔: 땅에 끌리는 긴 팔
    p.to(B).shape([(230, 190), (340, 170), (440, 230), (440, 330)] + jag((430, 350), (210, 400), 4, -44, 0, 9) + [(190, 300)], INK, 6)
    A, W = at((338, 290)), wrist(s["near"], 1.)
    E = joint(A, W, 172, 186, 1)
    d = (W - E) / max(np.hypot(*(W - E)), 1e-6)
    n = np.array([d[1], -d[0]])
    bone(p, E + n * 34 + d * 14, W + n * 30 + d * 6, 34)
    bone(p, E + d * 6, W, 44)
    bone(p, A, E, 60)
    hand(p, *s["near"], 1.12)
    if s["fallen"] is not None:
        crown(p, M, s)
    if s["smear"]:
        smear(p, *s["smear"])
    return p.c


# ---- 효과

def dust(p, x, g, big):
    """바닥 먼지: 양옆으로 퍼지며 사라진다"""
    e = 1 - (1 - g) ** 2.2
    puffs = []
    for side in (-1, 1):
        for i in range(5):
            z = 1 - i * .18
            puffs.append((x + side * (30 + big * 1.9 * e * z), GROUND - 10 - (18 + 30 * (i % 2)) * e * z, big * .40 * z * (1 - g) ** .8))
    p.to(EYE)
    for x, y, r in puffs:
        p.dot(x, y, r + 7)
    for x, y, r in puffs:
        p.dot(x, y, max(r, .5), col=DUST)


def crack(p, x, g):
    w = 20 * (1 - g) + 3
    p.to(EYE)
    for P in (((0, 4), (-90, -8), (-190, 12)), ((0, 4), (110, 14), (240, 0), (330, 12)), ((-90, -8), (-140, -34)), ((110, 14), (160, 34))):
        q = np.array(P, float) * min(1, .5 + g * 4) + (x, GROUND)
        p.line([(*v, 1) for v in q], w, a=.8, b=.3)


def pillar(p, x, g, ph):
    """갈라진 땅에서 앞으로 차례차례 솟는 푸른 불"""
    p.to(EYE)
    for i, (dx, w, h) in enumerate(((-30, 120, 190), (96, 150, 300), (214, 110, 210))):
        u = (g * 1.35 - i * .12) / .9
        if 0 < u < 1:
            up = min(1, u * 5) * (1 - max(0, u - .45) / .55) ** .7
            flame(p, x + dx, GROUND, w * (.55 + .45 * up), h * up, i + 4, ph, 14)


def smear(p, at, r0, r1, a0, a1):
    """한 장짜리 휘두른 자국: 발톱 셋이 지나간 흰 초승달"""
    a = np.linspace(a0, a1, 30)
    k = np.linspace(0, 1, 30) ** .8
    p.to(EYE)
    for i in range(3):
        r = r0 + (r1 - r0) * i / 2
        w = (r1 - r0) * .40 * k
        p.shape(np.r_[np.c_[at[0] + r * np.sin(a), at[1] - r * np.cos(a)], np.c_[at[0] + (r - w) * np.sin(a), at[1] - (r - w) * np.cos(a)][::-1]], WHITE, 8)


# ---- 동작

def gait(u, base, lift, reach=STRIDE, stand=.6):
    """한 발의 걸음: 디딘 동안 뒤로 밀리고, 들어서 앞으로 옮긴다"""
    u %= 1
    if u < stand:
        return (base[0] + reach * (stand / 2 - u), base[1], base[2])
    q = (u - stand) / (1 - stand)
    e = q * q * (3 - 2 * q)
    return (base[0] - reach * stand / 2 + reach * stand * e, base[1] - lift * sin(pi * q) ** .8, base[2] + .55 * sin(pi * min(1, q * 1.3)) - .25 * sin(pi * max(0, q - .55) / .45))


def walk(n=24):
    """주먹으로 땅을 짚으며 걷는다: 앞발을 찍을 때마다 어깨가 내려앉고 머리와 턱이 늦게 덜컥인다"""
    st = []
    for i in range(n):
        u = i / n
        roll = sin(2 * pi * u)
        step = sin(4 * pi * u - .6)
        land = max(0., cos(4 * pi * (u - .03))) ** 4
        st.append(rest(x=8 * roll, bob=8 + 11 * step - 9 * land, lean=.022 * roll - .012, sy=1 - .03 * land, ha=-.03 * roll + .04 * land, hy=10 * land, jaw=.75 + .3 * step,
                       near=gait(u, NEAR, 92), far=gait(u + .5, FAR, 70), feet=(gait(u + .5, FEET[0], 44, STRIDE), gait(u, FEET[1], 44, STRIDE)), fire=1 + .08 * step, ember=1 + .06 * roll))
    return follow(st, True)


def idle(n=48):
    """갈비 속 불이 커졌다 잦아드는 숨. 가끔 눈불이 깜빡, 턱이 딱"""
    st = []
    for i in range(n):
        b = .5 - .5 * cos(2 * pi * i / n)
        st.append(rest(bob=9 * b, sy=1 + .022 * b, ha=-.035 * b, hy=-4 * b, jaw=.7 + .45 * b - .5 * key(i, (40, 0), (42, 1, "l"), (45, 0)), ember=.9 + .28 * b, fire=.95 + .15 * b, eye=.15 if i in (34, 35) else 1.))
    return follow(st, True)


def attack(n=52):
    """뒷다리로 일어서 두 팔을 머리 뒤로 젖히고 포효하다가, 온몸으로 땅을 내리찍는다. 갈라진 금에서 푸른 불이 앞으로 솟는다"""
    st = []
    h = HIT
    for i in range(n):
        shake = sin(i * 2.9) * 5 if 12 <= i <= 21 else 0
        x = key(i, (0, 0), (5, -16), (13, -34, "out"), (21, -46), (h, 200, "in"), (h + 9, 200), (42, 40), (51, 0))
        lean = key(i, (0, 0), (5, .05), (13, -.48, "out"), (21, -.54), (h, .10, "in"), (h + 3, .03, "out"), (h + 6, .08), (h + 10, .06), (43, -.04), (51, 0))
        sy = key(i, (0, 1), (5, .88), (13, 1.06, "out"), (21, 1.08), (h - 1, 1.12), (h, .78, "l"), (h + 3, 1.02), (h + 6, .94), (h + 10, .97), (43, 1.03), (51, 1))
        bob = key(i, (0, 0), (5, 0), (13, 10, "out"), (21, 14), (h - 2, 74, "out"), (h, 0, "in"), (h + 3, 20, "out"), (h + 6, 0, "in"), (51, 0))
        near = (key(i, (0, 440), (5, 430), (9, 400), (14, 10, "out"), (21, -26), (h - 2, 250, "in"), (h - 1, 760, "l"), (h, 920, "l"), (h + 11, 920), (43, 540), (48, 440), (51, 440)),
                key(i, (0, 590), (5, 590), (9, 380), (14, -40, "out"), (21, -66), (h - 2, -170), (h - 1, 70, "l"), (h, 592, "l"), (h + 11, 592), (38, 560), (43, 470), (48, 590, "in"), (51, 590)),
                key(i, (0, -.06), (5, -.06), (9, .5), (14, 2.5, "out"), (21, 2.75), (h - 2, 3.3), (h - 1, 1.4 + pi, "l"), (h, 2 * pi - .1, "l"), (51, 2 * pi - .06)))
        far = (key(i, (0, 800), (6, 790), (14, 690, "out"), (21, 670), (h - 2, 800, "in"), (h - 1, 1060, "l"), (h, 1130, "l"), (h + 10, 1130), (40, 900), (45, 800), (51, 800)),
               key(i, (0, 602), (6, 602), (14, -90, "out"), (21, -116), (h - 2, -130), (h - 1, 130, "l"), (h, 602, "l"), (h + 10, 602), (40, 520), (45, 602, "in"), (51, 602)),
               key(i, (0, 0), (6, 0), (14, -2.6, "out"), (21, -2.8), (h - 2, -2.5), (h, 0, "l"), (51, 0)))
        hop = key(i, (h - 4, 0), (h - 2, 56, "out"), (h, 0, "in"), (39, 0), (42, 34), (46, 0))
        go = key(i, (h - 4, 0), (h, 130, "in"), (39, 130), (46, 0))
        feet = tuple((a + go, y - hop, b + hop * .006) for a, y, b in FEET)
        s = rest(x=x + shake, lean=lean, sy=sy, bob=bob, near=(near[0] + shake, near[1], near[2] % (2 * pi)), far=(far[0] + shake, *far[1:]), feet=feet,
                 ha=key(i, (0, 0), (5, .10), (13, .24, "out"), (21, .20), (h, .02, "in"), (h + 3, -.14), (h + 8, -.05), (43, -.03), (51, 0)), hy=key(i, (h - 1, 0), (h, 6, "l"), (h + 4, -44), (h + 8, -30), (h + 12, -28), (42, 0)), hx=key(i, (21, 0), (h, -80, "in"), (h + 10, -76), (42, 0)),
                 jaw=key(i, (0, 1), (5, .1), (12, 2.1, "out"), (22, 2.3), (h - 1, 2.0), (h, -.2, "l"), (h + 5, .9), (51, 1)), fire=key(i, (0, 1), (5, .7), (13, 1.35, "out"), (22, 1.5), (h, .8), (h + 6, 1.2), (51, 1)),
                 ember=key(i, (0, 1), (5, .8), (16, 1.35), (22, 1.45), (h, .7), (h + 8, 1), (51, 1)), eye=key(i, (5, 1), (12, 1.3), (h + 6, 1.3), (40, 1)))
        if i == h:
            s["smear"] = ((470, 300), 450, 640, .25, 2.05)
        if h <= i < h + 13:
            s["dust"] = (1010, (i - h) / 13, 150)
        if h <= i < h + 12:
            s["crack"] = (1000, (i - h) / 12)
        if h + 1 <= i < h + 20:
            s["pillar"] = (1130, (i - h) / 20)
        st.append(s)
    return follow(st, False)


def hit(n=18):
    """맞으면 뼈가 덜컥: 머리가 젖혀지고 불이 뒤로 눕는다"""
    st = []
    for i in range(n):
        k = key(i, (0, .6), (1, 1, "l"), (6, .5), (12, -.12), (17, 0))
        st.append(rest(x=-46 * k, lean=-.09 * k, sy=1 - .06 * k, ha=-.20 * k, hx=-10 * k, jaw=1 + 1.1 * k, eye=.15 if i < 7 else 1., fire=1 - .35 * k, ember=1 - .3 * k))
    return follow(st, False)


def dazed(n=42):
    """휘청휘청: 눈불이 눈구멍 안을 빙빙 돌고 턱이 풀린다"""
    st = []
    for i in range(n):
        a = 2 * pi * i / n
        st.append(rest(x=20 * sin(a), lean=.045 * sin(a), sy=.97 + .018 * cos(2 * a), ha=.15 * sin(a - .9) + .05, hx=16 * sin(a - .5), hy=14 + 8 * cos(2 * a), jaw=1.5 + .35 * sin(2 * a), look=(19 * cos(3 * a), 13 * sin(3 * a)), fire=.6 + .12 * sin(2 * a), ember=.6 + .1 * cos(2 * a)))
    return follow(st, True)


def death(n=72):
    """벌떡 젖혀져 마지막 불을 뿜고, 불이 꺼지며 팔이 풀려 턱부터 무너진다. 왕관은 튀어 올랐다가 뒤늦게 떨어져 빙글 눕는다"""
    st = []
    fall = 22
    for i in range(n):
        lean = key(i, (0, 0), (5, -.22, "out"), (11, -.27), (16, -.16), (fall, .05, "in"), (71, .05))
        sy = key(i, (0, .95), (5, 1.05), (16, 1), (fall - 1, 1.04), (fall + 1, .60, "l"), (fall + 5, .74, "out"), (fall + 9, .66, "in"), (fall + 13, .68), (71, .68))
        x = key(i, (0, 0), (5, -46, "out"), (11, -54), (fall, 10, "in"), (71, 10))
        near = (key(i, (0, 440), (5, 380, "out"), (11, 350), (16, 380), (fall, 560, "in"), (fall + 4, 600, "out"), (71, 600)), key(i, (0, 590), (5, 470, "out"), (11, 430), (16, 470), (fall, 606, "in"), (71, 606)), key(i, (0, 0), (5, .7), (11, .9), (fall, -.55, "in"), (71, -.62)))
        far = (key(i, (0, 800), (5, 770, "out"), (11, 760), (fall, 940, "in"), (71, 960)), key(i, (0, 602), (5, 480, "out"), (11, 450), (16, 480), (fall, 616, "in"), (71, 616)), key(i, (0, 0), (5, -.5), (11, -.7), (fall, -.6, "in"), (71, -.66)))
        out = key(i, (0, 1), (5, 1.5, "out"), (10, 1.2), (14, .55), (16, .8), (fall, .18), (fall + 6, 0), (71, 0))
        hy = key(i, (16, 0), (fall, 112, "in"), (fall + 4, 76, "out"), (fall + 8, 112, "in"), (fall + 11, 104, "out"), (fall + 14, 112, "in"), (71, 112))
        s = rest(x=x, lean=lean, sy=sy, near=near, far=far, hy=hy, hx=key(i, (16, 0), (fall, 50, "in"), (71, 50)), ha=key(i, (0, 0), (5, -.20, "out"), (11, -.14), (16, .05), (fall, .10, "in"), (fall + 4, -.06), (fall + 8, .06), (71, .06)),
                 jaw=key(i, (0, 1), (5, 2.3, "out"), (14, 2.1), (fall - 1, 1.6), (fall, -.3, "l"), (fall + 4, .5), (fall + 8, -.3, "in"), (71, -.3)), eye=key(i, (0, 1.2), (12, 1.2), (fall + 1, .8), (fall + 5, .0), (71, 0)), fire=out, ember=out)
        if i >= fall:
            head = (head_matrix(st[fall - 1]) @ [40, -196, 1])[:2]
            s["fallen"] = (key(i, (fall, head[0] + 10), (fall + 15, 1170, "l"), (fall + 21, 1236, "out"), (71, 1236)),
                           key(i, (fall, head[1]), (fall + 6, head[1] - 150, "out"), (fall + 15, 628, "in"), (fall + 18, 590, "out"), (fall + 21, 640, "in"), (71, 640)),
                           key(i, (fall, .1), (fall + 15, 2 * pi + .3, "l"), (fall + 18, 2 * pi + .1), (fall + 21, 2 * pi - .3), (fall + 24, 2 * pi + .16), (fall + 27, 2 * pi - .04), (71, 2 * pi)))
        if fall <= i < fall + 14:
            s["dust"] = (620, (i - fall) / 14, 170)
        st.append(s)
    return follow(st, False)


STATES = dict(Walk=walk, Attack=attack, Hit=hit, Dazed=dazed, Idle=idle, Death=death)
PICK = dict(Walk=steps((0, 24, 1)), Attack=[0, 3, 5, 7, 9, 11, 13, 16, 19, 21, 23, 24, 25, 26, 27, 28, 30, 32, 34, 37, 40, 43, 46, 49], Hit=[0, 1, 2, 4, 6, 8, 11, 14],
            Dazed=[0, 5, 10, 16, 21, 26, 31, 37], Idle=[0, 4, 8, 12, 16, 20, 24, 28, 32, 34, 36, 42], Death=[0, 1, 3, 5, 8, 11, 14, 17, 19, 20, 21, 22, 23, 25, 27, 30, 34, 38, 44, 71])


class Actor:
    """bake.py 가 인형처럼 다루게: 그림 좌표 (땅 y 270, 가운데 x 146) 로 읽히는 자리와 배율"""
    WORLD = 62 / 236            # puppet.UNIT
    S = WORLD / UNIT * S        # 그림 좌표 1 = 이 판의 몇 픽셀
    ox = (FOOTX - X0) * UNIT / WORLD - 146
    oy = (GROUND - Y0) * UNIT / WORLD - 270
    w = 400 * UNIT / WORLD
    m = {}
    frame = staticmethod(frame)

    def spread(self):
        return STRIDE * UNIT / 40
