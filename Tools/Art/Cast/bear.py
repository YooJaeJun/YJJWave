"""곰 족장: 승인받은 그림 한 장(AI/Approved/Cast_BearChief.png)을 조각내어 움직인다.

몸·머리·깃 부채·나무·발은 그림 그대로, 팔과 다리는 검은 붓으로 이어 그린다 (온몸이 검어 이음매가 없다).
깃 부채와 나뭇잎, 배의 털은 용수철로 늦게 따라온다. 좌표는 원화 픽셀 (왼쪽을 본다), 마지막에 뒤집어 오른쪽을 보게 한다.
"""
import math
import os

import cv2
import numpy as np
from PIL import Image

cv2.setNumThreads(1)            # 여러 장을 나란히 굽는다
HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "..", "AI", "Approved", "Cast_BearChief.png")
UNIT = 184 / 908                # 원화 1픽셀 = 전장 크기 (키 184)
GROUND, FOOTX = 948., 540.
VX, VY, VW, VH = -560, -420, 1900, 1480     # 그리는 판 (원화 좌표 왼쪽 위, 크기)
FPS = 30
HIT = 26                        # 공격이 맞는 장 (전체 52 장의 절반)
INK = (0, 0, 0, 255)
FIST, CROWN = (268., 562.), (200., 300.)
NECK, FAN = (525., 430.), (528., 305.)
SHOULDER = (425., 500.)
HIPS, FEET = ((430., 820.), (645., 820.)), ((425., 940.), (652., 948.))
LEAF = ((92, 166, 78), (58, 122, 58))
pi, sin, cos = math.pi, math.sin, math.cos


def T(x, y):
    return np.array([[1, 0, x], [0, 1, y], [0, 0, 1.]])


def R(a, at=(0, 0)):
    c, s = cos(a), sin(a)
    return T(*at) @ np.array([[c, -s, 0], [s, c, 0], [0, 0, 1.]]) @ T(-at[0], -at[1])


def Z(x, y, at=(0, 0)):
    return T(*at) @ np.diag([x, y, 1.]) @ T(-at[0], -at[1])


def ease(u, k):
    u = min(max(u, 0.), 1.)
    return {"s": u * u * (3 - 2 * u), "in": u ** 3, "out": 1 - (1 - u) ** 3, "l": u}[k]


def key(t, *ks):
    """(때, 값, 들어가는 방식) 사이를 잇는다"""
    if t <= ks[0][0]:
        return ks[0][1]
    for a, b in zip(ks, ks[1:]):
        if t <= b[0]:
            return a[1] + (b[1] - a[1]) * ease((t - a[0]) / (b[0] - a[0]), b[2] if len(b) > 2 else "s")
    return ks[-1][1]


_parts = {}


def parts():
    """원화를 조각으로: 나무(주먹까지), 깃 부채, 머리, 몸, 발 둘. 알파를 곱한 RGBA"""
    if _parts:
        return _parts
    art = np.array(Image.open(SOURCE).convert("RGBA"))
    H, W = art.shape[:2]
    alpha = art[..., 3] > 20
    yy, xx = np.mgrid[:H, :W]

    def area(*pts):
        m = np.zeros((H, W), np.uint8)
        cv2.fillPoly(m, [np.array(pts, np.int32)], 1)
        return m > 0
    # 나무: 깃 끝과 맞닿은 자리를 따라 오려 낸다
    tree = alpha & area((0, 0), (306, 125), (308, 205), (324, 240), (333, 262), (338, 283), (344, 300), (352, 365), (330, 420), (280, 470), (303, 515), (301, 596), (318, 655), (335, 708), (337, 735), (200, 745), (0, 600))
    rest = alpha & ~tree & ~(area((296, 500), (352, 528), (385, 470), (400, 470), (372, 606), (352, 614), (296, 620)))
    feet = [rest & (yy > 893) & (xx < 540), rest & (yy > 893) & (xx >= 540)]
    legs = rest & (yy > 840) & (area((386, 840), (486, 840), (498, 1000), (340, 1000)) | area((598, 840), (712, 840), (716, 1000), (580, 1000)))
    r, g, b = (art[..., i].astype(int) for i in range(3))
    green = (g > r + 14) & (g > b + 14)
    fan = rest & (yy < 352) & (cv2.dilate(green.astype(np.uint8), np.ones((15, 15))) > 0) & (green | ~area((436, 252), (500, 248), (552, 258), (618, 300), (614, 352), (436, 352)))
    head = rest & ~fan & area((400, 240), (640, 240), (640, 330), (652, 372), (580, 420), (540, 452), (466, 462), (414, 426), (400, 380))
    body = rest & ~fan & ~head & ~legs & (yy > 340) & (yy < 900)
    _, lab, size, _ = cv2.connectedComponentsWithStats(body.astype(np.uint8), connectivity=8)
    body = lab == 1 + size[1:, cv2.CC_STAT_AREA].argmax()       # 떨어져 남은 티는 버린다
    masks = dict(tree=tree, fan=fan, head=head, body=body, foot0=feet[0], foot1=feet[1])
    for name, m in masks.items():
        im = art.astype(np.float32)
        im[..., 3] *= m
        im[..., :3] *= im[..., 3:] / 255
        _parts[name] = im
    # 머리가 흔들려도 목이 비지 않게, 다리가 벌어져도 배 밑이 비지 않게 검게 채운다
    fill = np.zeros((H, W, 4), np.uint8)
    cv2.ellipse(fill, (530, 420), (104, 78), 0, 0, 360, INK, -1, cv2.LINE_AA)
    under = _parts["body"]
    f = fill.astype(np.float32)
    _parts["body"] = under + f * (1 - under[..., 3:] / 255)
    return _parts


def over(out, layer):
    a = layer[..., 3:] / 255
    out *= 1 - a
    out += layer


def warp(out, part, M, disp=None):
    """조각을 행렬 M 으로 옮긴다. disp(x, y) = 조각 안에서 더 흔들리는 만큼 (원화 좌표)"""
    I = np.linalg.inv(M @ T(0, 0))
    yy, xx = np.mgrid[:VH, :VW].astype(np.float32)
    X, Y = xx + VX, yy + VY
    px, py = (I[0, 0] * X + I[0, 1] * Y + I[0, 2]).astype(np.float32), (I[1, 0] * X + I[1, 1] * Y + I[1, 2]).astype(np.float32)
    if disp is not None:
        dx, dy = disp(px, py)
        px, py = px - dx.astype(np.float32), py - dy.astype(np.float32)
    over(out, cv2.remap(parts()[part], px, py, cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT, borderValue=0))


def shrink(out, img):
    """두 배 판에서 그려진 자리만 줄여 얹는다"""
    x, y, w, h = cv2.boundingRect(img[..., 3])
    if not w:
        return
    x0, y0, x1, y1 = x // 2, y // 2, (x + w + 1) // 2, (y + h + 1) // 2
    im = img[y0 * 2:y1 * 2, x0 * 2:x1 * 2].astype(np.float32)
    im[..., :3] *= im[..., 3:] / 255
    over(out[y0:y1, x0:x1], cv2.resize(im, (x1 - x0, y1 - y0), interpolation=cv2.INTER_AREA))


def stroke(out, pts, widths, col=INK):
    """굵기가 변하는 붓 한 획 (검은 팔·다리)"""
    img = np.zeros((VH * 2, VW * 2, 4), np.uint8)
    p = np.array(pts, float)
    t = np.linspace(0, 1, 40)[:, None]
    q = (1 - t) ** 2 * p[0] + 2 * t * (1 - t) * p[1] + t ** 2 * p[2] if len(p) == 3 else p[0] + (p[1] - p[0]) * t
    for (x, y), u in zip(q, t[:, 0]):
        w = np.interp(u, np.linspace(0, 1, len(widths)), widths)
        cv2.circle(img, (int((x - VX) * 2), int((y - VY) * 2)), int(w), col, -1)
    shrink(out, img)


def brush(out, draw):
    """효과: 두 배 판에 그려 줄인다"""
    img = np.zeros((VH * 2, VW * 2, 4), np.uint8)
    draw(img)
    shrink(out, img)


def P2(pts):
    return np.round((np.array(pts, float) - (VX, VY)) * 2).astype(np.int32)


def rest(**k):
    """x·bob 옮김, lean 기울기(+ 뒤로), sy 눌림, hand 주먹 자리, ta 나무 각도(+ 뒤로), head 고개, feet 발 둘 (x, 든 높이, 각도)"""
    s = dict(x=0., bob=0., lean=0., sy=1., hand=FIST, ta=0., head=0., hx=0., hy=0., feet=((0., 0., 0.), (0., 0., 0.)), pivot=None, fan=1., smear=None, leaves=None, dust=None, crack=None, eyes=0., down=0.)
    s.update(k)
    return s


def body_matrix(s):
    at = s["pivot"] or (FOOTX, GROUND - 60)
    return T(s["x"], -s["bob"]) @ R(s["lean"], at) @ Z(s["sy"] ** -.75, s["sy"], (FOOTX, GROUND))


def head_matrix(s):
    return body_matrix(s) @ T(s["hx"], s["hy"]) @ R(s["head"], NECK)


def tree_matrix(s):
    return T(s["hand"][0] - FIST[0] + s["x"], s["hand"][1] - FIST[1]) @ R(s["ta"], FIST)


def spring(v, loop, k, z, lim):
    """값이 급히 변하면 늦게 따라와 출렁인다: 뒤처진 만큼을 돌려준다"""
    v = np.array(v, float)
    n, sub, dt = len(v), 8, 1 / FPS / 8
    x, d, out = v[0], 0., np.zeros(n)
    c = 2 * z * math.sqrt(k)
    for lap in range(4 if loop else 1):
        for i in range(n):
            j = (i + 1) % n if loop else min(i + 1, n - 1)
            out[i] = x - v[i]
            for q in range(sub):
                to = v[i] + (v[j] - v[i]) * q / sub
                d += (k * (to - x) - c * d) * dt
                x += d * dt
    return np.clip(out, -lim, lim)


def follow(st, loop):
    """깃·나뭇잎·배의 뒤따름을 미리 센다"""
    head = [head_matrix(s) for s in st]
    top = np.array([(m @ [*FAN, 1])[:2] for m in head])
    turn = [math.atan2(m[1, 0], m[0, 0]) for m in head]
    crown = np.array([(tree_matrix(s) @ [*CROWN, 1])[:2] for s in st])
    belly = np.array([(body_matrix(s) @ [FOOTX, 640, 1])[:2] for s in st])
    fan = spring(np.array(turn) + top[:, 0] * .0022, loop, 230, .22, .5)
    flap = spring(top[:, 1], loop, 260, .2, 90)
    tree = spring([s["ta"] + c[0] * .0006 for s, c in zip(st, crown)], loop, 420, .22, .42)
    sway, jump = spring(belly[:, 0], loop, 300, .2, 46), spring(belly[:, 1] + [(1 - s["sy"]) * 420 for s in st], loop, 330, .2, 46)
    for i, s in enumerate(st):
        s.update(Lfan=fan[i], Lflap=flap[i], Ltree=tree[i], Lsway=sway[i], Ljump=jump[i], t=i / len(st))
    return st


def frame(s):
    out = np.zeros((VH, VW, 4), np.float32)
    B, Hd, W = body_matrix(s), head_matrix(s), tree_matrix(s)
    t = s["t"]

    def fan(x, y):      # 부채꼴: 끝으로 갈수록 늦게, 위아래 충격에는 벌어졌다 오므라든다
        dx, dy = x - FAN[0], y - FAN[1]
        r = np.hypot(dx, dy)
        a = np.arctan2(dx, -dy)
        k = np.clip(r / 250, 0, 1.2) ** 1.4
        d = s["Lfan"] * k + (-s["Lflap"] * .0042 + (s["fan"] - 1)) * a * k + .022 * np.sin(2 * pi * t - 2.2 * a) * k
        return dx - (dx * np.cos(d) + dy * np.sin(d)), dy - (-dx * np.sin(d) + dy * np.cos(d))

    def leaves(x, y):   # 나무: 줄기에서 멀수록 휘고 잎은 잘게 떤다
        dx, dy = x - FIST[0], y - FIST[1]
        k = np.clip(-dy / 300, 0, 1.4) ** 1.6
        d = s["Ltree"] * k
        ruffle = np.clip((-dy - 120) / 120, 0, 1) * (2.5 + 26 * abs(s["Ltree"]))
        return dx - (dx * np.cos(d) + dy * np.sin(d)) + ruffle * np.sin(y * .05 + 2 * pi * t), dy - (-dx * np.sin(d) + dy * np.cos(d)) + ruffle * np.cos(x * .05 + 4 * pi * t) * .7

    def belly(x, y):    # 배와 털: 아래로 갈수록 출렁
        k = np.clip((y - 430) / 420, 0, 1.1) ** 1.5
        mid = np.exp(-((y - 660) / 190) ** 2)
        swell = 1 + np.abs(s["Ljump"]) * .0006
        return s["Lsway"] * k + (x - FOOTX) * (swell - 1) * mid, s["Ljump"] * (k * .8 + .25 * mid)
    if s["dust"]:
        brush(out, lambda im: dust(im, *s["dust"]))
    for i in (0, 1):
        fx, up, a = s["feet"][i]
        hip = (B @ [*HIPS[i], 1])[:2]
        at = np.array(FEET[i]) + (fx, -up)
        ankle = at + np.array([sin(a) * 42 + (8 if i == 0 else 2), -cos(a) * 42])
        knee = (hip + ankle) / 2 + (-16 - up * .35, 0)
        stroke(out, (hip, knee, ankle), (136, 108, 90))
        warp(out, "foot%d" % i, T(fx, -up) @ R(a, FEET[i]))
    hand = (W @ [*FIST, 1])[:2]
    shoulder = (B @ [*SHOULDER, 1])[:2]
    bend = (shoulder + hand) / 2
    d = hand - shoulder
    n = np.array([d[1], -d[0]]) / (np.hypot(*d) + 1e-6)
    bend = bend + n * (-26 if d[1] > -60 else 40)
    stroke(out, (shoulder, bend, hand + d / (np.hypot(*d) + 1e-6) * -14), (104, 78, 66))
    warp(out, "fan", Hd, fan)
    warp(out, "body", B, belly)
    warp(out, "head", Hd)
    if s["eyes"]:
        brush(out, lambda im: shut(im, Hd, s["eyes"]))
    warp(out, "tree", W, leaves)
    for name, draw in (("smear", smear), ("crack", crack), ("leaves", flying)):
        if s[name]:
            brush(out, lambda im: draw(im, *s[name]))
    a = np.maximum(out[..., 3:], 1e-3)
    rgb = np.clip(out[..., :3] / a * 255, 0, 255)
    return np.dstack([rgb, np.clip(out[..., 3], 0, 255)]).astype(np.uint8)[:, ::-1].copy()


# ---- 효과

def shut(im, M, k):
    """눈을 감는다 (k 1) / 눈이 휘둥그레진다 (k 2)"""
    for x, y in ((489, 345), (425, 346)):
        at = (M @ [x, y, 1])[:2]
        if k == 2:
            cv2.circle(im, tuple(P2(at)), 30 if x > 450 else 20, (255, 255, 255, 255), -1, cv2.LINE_AA)
            cv2.circle(im, tuple(P2(at)), 8, INK, -1, cv2.LINE_AA)
            continue
        cv2.circle(im, tuple(P2(at)), 20 if x > 450 else 15, INK, -1, cv2.LINE_AA)
        if x > 450:
            cv2.line(im, tuple(P2(at - (11, 0))), tuple(P2(at + (11, 1))), (255, 255, 255, 255), 9, cv2.LINE_AA)


def dust(im, x, g, big):
    """바닥 먼지: 양옆으로 퍼지며 사라진다"""
    e = 1 - (1 - g) ** 2.2
    for side in (-1, 1):
        for i in range(5):
            z = 1 - i * .18
            at = (x + side * (30 + big * 1.9 * e * z), GROUND - 10 - (18 + 30 * (i % 2)) * e * z)
            r = big * .40 * z * (1 - g) ** .8
            if r > 1:
                cv2.circle(im, tuple(P2(at)), int(r * 2 + 8), INK, -1, cv2.LINE_AA)
    for side in (-1, 1):
        for i in range(5):
            z = 1 - i * .18
            at = (x + side * (30 + big * 1.9 * e * z), GROUND - 10 - (18 + 30 * (i % 2)) * e * z)
            r = big * .40 * z * (1 - g) ** .8
            if r > 1:
                cv2.circle(im, tuple(P2(at)), int(r * 2), (238, 226, 198, 255), -1, cv2.LINE_AA)


def smear(im, at, r0, r1, a0, a1):
    """한 장짜리 휘두른 자국: 나무가 지나간 초록 초승달"""
    a = np.linspace(a0, a1, 40)
    k = np.linspace(0, 1, 40) ** .8          # 지나온 쪽은 가늘게
    outer = np.c_[at[0] + r1 * np.sin(a), at[1] - r1 * np.cos(a)]
    inner = np.c_[at[0] + (r1 - (r1 - r0) * k) * np.sin(a), at[1] - (r1 - (r1 - r0) * k) * np.cos(a)]
    p = P2(np.r_[outer, inner[::-1]])
    cv2.fillPoly(im, [p], LEAF[0] + (255,), cv2.LINE_AA)
    cv2.polylines(im, [p], True, INK, 12, cv2.LINE_AA)
    for f in (.3, .62):
        q = P2(np.c_[at[0] + (r1 - (r1 - r0) * k * f) * np.sin(a), at[1] - (r1 - (r1 - r0) * k * f) * np.cos(a)][5:-5])
        cv2.polylines(im, [q], False, LEAF[1] + (255,), 9, cv2.LINE_AA)


def crack(im, x, g):
    w = max(int(20 * (1 - g)) + 3, 3)
    for line in (((0, 4), (-90, -10), (-190, 14)), ((0, 4), (80, 16), (170, 0)), ((-90, -10), (-140, -44)), ((80, 16), (120, 42))):
        cv2.polylines(im, [P2(np.array(line, float) * min(1, .5 + g * 4) + (x, GROUND + 4))], False, INK, w, cv2.LINE_AA)


def flying(im, x, y, g, n, seed):
    """부딪힌 나무에서 튀는 잎"""
    rng = np.random.RandomState(seed)
    for i in range(n):
        a, v, turn = rng.uniform(-1.35, 1.35), rng.uniform(260, 620), rng.uniform(-9, 9)
        z = rng.uniform(.7, 1.3)
        at = np.array([x + v * sin(a) * g, y - v * cos(a) * g + 760 * g * g])
        if at[1] > GROUND - 6:
            at[1] = GROUND - 6
        c = np.array([cos(turn * g + i), sin(turn * g + i)])
        m = np.array([-c[1], c[0]])
        L = 30 * z * (1 - max(g - .7, 0) / .3)
        if L < 3:
            continue
        p = P2([at + c * L, at + m * L * .42, at - c * L, at - m * L * .42])
        cv2.fillPoly(im, [p], LEAF[i % 2] + (255,), cv2.LINE_AA)
        cv2.polylines(im, [p], True, INK, 8, cv2.LINE_AA)


# ---- 동작

STRIDE = 250.                   # 한 걸음 바퀴에 나아가는 거리 (원화 픽셀)


def walk(n=24):
    """어기적어기적: 발을 디딜 때마다 배가 내려앉고 고개와 깃이 늦게 끄덕인다"""
    st = []
    for i in range(n):
        u = i / n
        feet = []
        for j in (0, 1):
            p = (u + j * .5) % 1
            stand = .58
            if p < stand:
                x, up, a = -STRIDE * stand / 2 + STRIDE * p, 0., 0.
            else:
                q = (p - stand) / (1 - stand)
                x, up = STRIDE * stand / 2 - STRIDE * stand * ease(q, "s"), 66 * sin(pi * q) ** .8
                a = .5 * sin(pi * min(q * 1.4, 1)) - .28 * sin(pi * max(q - .5, 0) * 2)
            feet.append((x, up, a))
        step = sin(4 * pi * u - .5)
        roll = sin(2 * pi * u)
        drop = max(0., cos(4 * pi * (u - .04))) ** 3
        st.append(rest(x=10 * roll, bob=13 + 13 * step - 10 * drop, lean=-.03 + .055 * roll, sy=1 + .022 * step - .035 * drop, head=-.05 * roll - .035 * drop, hy=8 * drop, feet=tuple(feet),
                       hand=(FIST[0] + 8 * roll, FIST[1] - 16 - 12 * step), ta=-.05 - .07 * roll))
    return follow(st, True)


def idle(n=48):
    """큰 숨: 배가 부풀고, 나무를 지팡이처럼 짚고, 가끔 눈을 깜빡"""
    st = []
    for i in range(n):
        u = i / n
        b = .5 - .5 * cos(2 * pi * u)
        st.append(rest(sy=1 + .026 * b, lean=.012 * sin(2 * pi * u), head=-.03 * b + .03 * key(i, (26, 0), (30, 1), (38, 1), (43, 0)), hy=-3 * b, hand=(FIST[0], FIST[1] - 15 * b), ta=-.03 * b, eyes=1. if i in (34, 35) else 0.))
    return follow(st, True)


def attack(n=52):
    """나무를 머리 뒤로 한껏 젖혀 발끝으로 서서 떨다가, 온몸이 앞으로 넘어지며 나무로 땅을 내리찍는다. 배로 한 번 튕기고 나무를 뽑아 일어선다"""
    st = []
    for i in range(n):
        tremble = (sin(i * 2.9) * 5 if 11 <= i <= 21 else 0)
        h = HIT
        x = key(i, (0, 0), (8, 30), (13, 74, "out"), (22, 86), (h, -150, "in"), (h + 8, -150), (40, -60), (51, 0))
        lean = key(i, (0, 0), (6, -.07), (14, .19, "out"), (22, .24), (h, -.46, "in"), (h + 3, -.38), (h + 6, -.44), (h + 10, -.42), (42, -.06), (47, .04), (51, 0))
        sy = key(i, (0, 1), (6, .90), (14, 1.07, "out"), (22, 1.10), (h - 1, 1.12), (h, .80, "l"), (h + 3, 1.03), (h + 6, .94), (h + 10, .96), (41, 1.04), (46, .97), (51, 1))
        bob = key(i, (0, 0), (6, 0), (14, 26, "out"), (22, 34), (h - 2, 78, "out"), (h, 0, "in"), (h + 3, 26), (h + 6, 0, "in"), (51, 0))
        ta = key(i, (0, 0), (6, -.22), (15, .50, "out"), (22, .66), (h - 2, .72), (h - 1, .1, "l"), (h, -1.22, "l"), (h + 10, -1.20), (37, -1.26), (41, -.35, "out"), (46, .10), (51, 0))
        hand = (key(i, (0, 268), (6, 250), (15, 352, "out"), (22, 366), (h - 1, 300, "in"), (h, 232, "l"), (h + 10, 232), (40, 210), (51, 268)),
                key(i, (0, 562), (6, 600), (15, 236, "out"), (22, 206), (h - 1, 170), (h, 838, "l"), (h + 10, 834), (37, 846), (41, 600, "out"), (46, 548), (51, 562)))
        toe = key(i, (0, 0), (8, 0), (15, .34, "out"), (22, .40), (h, 0, "in"))
        back = key(i, (h - 3, 0), (h, 1, "in"), (h + 10, 1), (41, 0))
        front = key(i, (h - 5, 0), (h - 1, -130, "out"), (h + 11, -130), (42, 0))
        lift = key(i, (h - 5, 0), (h - 3, 60), (h, 0, "in"))
        up = 20 * toe
        feet = ((x * 0 + 14 * (toe > 0) + front + (40 * toe), up + lift, -toe * .9), (20 * toe, up + 26 * back, -toe * .9 + .5 * back))
        s = rest(x=x + tremble, lean=lean, sy=sy, bob=bob, ta=ta + tremble * .006, hand=hand, feet=feet, head=key(i, (0, 0), (6, .08), (15, -.14), (22, -.18), (h, .16, "in"), (h + 10, .10), (41, -.05), (51, 0)),
                 hy=key(i, (h - 1, 0), (h, 26, "l"), (h + 3, -8), (h + 7, 0)), fan=key(i, (8, 1), (20, .86), (h - 1, .78), (h + 1, 1.16, "l"), (h + 6, .97), (h + 11, 1)), eyes=1. if 27 <= i <= 29 or i == 43 else 0.)
        gx = -130.
        if i == h:
            s["smear"] = ((70, 700), 170, 440, .35, -1.38)
        if h <= i < h + 13:
            s["dust"] = (gx - 60, (i - h) / 13, 150)
            s["crack"] = (gx - 60, (i - h) / 13)
        if h <= i < h + 20:
            s["leaves"] = (gx - 60, 830, (i - h + .6) / 20, 15, 4)
        st.append(s)
    return follow(st, False)


def hit(n=18):
    """맞으면 배가 출렁, 깃이 뒤로 젖혀진다"""
    st = []
    for i in range(n):
        k = key(i, (0, .6), (1, 1, "l"), (6, .55), (12, -.12), (17, 0))
        st.append(rest(x=46 * k, lean=.10 * k, sy=1 - .05 * k, head=.16 * k, ta=.20 * k, hand=(FIST[0] + 50 * k, FIST[1] - 24 * k), eyes=1. if i < 9 else 0., feet=((0, 0, 0), (26 * max(k, 0), 0, 0))))
    return follow(st, False)


def dazed(n=42):
    """휘청휘청: 눈이 휘둥그레 커지고 온몸이 한 바퀴 돈다"""
    st = []
    for i in range(n):
        a = 2 * pi * i / n
        st.append(rest(x=26 * sin(a), lean=.085 * sin(a), sy=.985 + .02 * cos(2 * a), head=.16 * sin(a - .9), hy=7 * cos(a * 2), ta=.16 * sin(a - .6), hand=(FIST[0] + 22 * sin(a), FIST[1] + 26), eyes=2.))
    return follow(st, True)


def death(n=72):
    """뒤로 비틀 → 버티다 → 앞으로 통나무처럼 쓰러져 배로 두 번 튕긴다. 나무는 놓쳐 뒤늦게 눕고 잎이 떨어진다"""
    st = []
    for i in range(n):
        fall = 22
        x = key(i, (0, 0), (4, 60, "out"), (10, 84), (15, 60), (fall, -60, "in"), (fall + 8, -96), (71, -96))
        lean = key(i, (0, 0), (4, .17, "out"), (10, .21), (15, .06), (fall, -1.50, "in"), (fall + 4, -1.40, "out"), (fall + 8, -1.52, "in"), (fall + 11, -1.47), (fall + 14, -1.52), (71, -1.52))
        sy = key(i, (0, .95), (4, 1.04), (15, .97), (fall - 1, 1.05), (fall + 1, .92, "l"), (fall + 5, 1.03), (fall + 9, .97), (fall + 14, 1), (71, 1))
        bob = key(i, (15, 0), (fall, 150, "in"), (fall + 4, 214, "out"), (fall + 8, 150, "in"), (fall + 11, 168, "out"), (fall + 14, 150, "in"), (71, 150))
        ta = key(i, (0, 0), (4, .3, "out"), (12, .36), (fall, -.5, "in"), (fall + 10, -1.36, "in"), (fall + 13, -1.26, "out"), (fall + 16, -1.36, "in"), (71, -1.36))
        hand = (key(i, (0, 268), (4, 330), (14, 320), (fall, 120, "in"), (fall + 10, 40), (71, 40)), key(i, (0, 562), (4, 520), (14, 540), (fall, 770, "in"), (fall + 10, 880, "in"), (71, 880)))
        a = key(i, (15, 0), (fall, -1.1, "in"), (71, -1.1))
        feet = ((key(i, (15, 0), (fall, 60, "in"), (71, 60)), key(i, (15, 0), (fall, 24, "in"), (71, 24)), a), (key(i, (3, 0), (8, 40), (15, 40), (fall, 10, "in"), (71, 10)), key(i, (15, 0), (fall, 34, "in"), (71, 34)), a))
        s = rest(x=x, lean=lean, sy=sy, bob=bob, ta=ta, hand=hand, feet=feet, pivot=(FOOTX, GROUND - 40), head=key(i, (0, 0), (4, .2), (15, -.08), (fall, .1), (fall + 4, -.08), (fall + 9, .04), (71, .04)), eyes=2. if i < fall else 1., fan=key(i, (fall - 1, 1), (fall + 1, .8, "l"), (fall + 7, 1)))
        if fall <= i < fall + 14:
            s["dust"] = (80, (i - fall) / 14, 150)
        if fall + 2 <= i < fall + 32:
            s["leaves"] = (-140, 760, (i - fall - 1) / 31, 12, 9)
        st.append(s)
    return follow(st, False)


STATES = dict(Walk=walk, Attack=attack, Hit=hit, Dazed=dazed, Idle=idle, Death=death)


def steps(*ps):
    return [f for a, b, s in ps for f in range(a, b, s)]


PICK = dict(Walk=steps((0, 24, 1)), Attack=[0, 3, 6, 9, 12, 15, 17, 19, 21, 23, 24, 25, 26, 27, 28, 30, 32, 34, 37, 39, 41, 44, 47, 50], Hit=[0, 1, 2, 4, 6, 8, 11, 14],
            Dazed=[0, 5, 10, 16, 21, 26, 31, 37], Idle=[0, 4, 8, 12, 16, 20, 24, 28, 32, 34, 36, 42], Death=[0, 1, 2, 4, 7, 10, 13, 16, 18, 20, 21, 22, 24, 26, 28, 30, 33, 37, 44, 71])


def holds(action):
    pick, total = PICK[action], len(STATES[action]())
    return [b - a for a, b in zip(pick, pick[1:] + [total])]


class Actor:
    """bake.py 가 인형처럼 다루게: 그림 좌표 (땅 y 270, 가운데 x 146) 로 읽히는 자리와 배율"""
    WORLD = 62 / 236            # puppet.UNIT
    S = WORLD / UNIT            # 그림 좌표 1 = 이 판의 몇 픽셀
    ox = (VW - (FOOTX - VX)) / S - 146
    oy = (GROUND - VY) / S - 270
    w = 300 / S
    m = {}
    frame = staticmethod(frame)

    def spread(self):
        return STRIDE * UNIT / 40
