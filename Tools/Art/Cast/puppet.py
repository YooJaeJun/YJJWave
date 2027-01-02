"""몬스터 인형: AI 그림 조각(Parts/<이름>_body·tool.png)에 냄비콩 쫄병의 동작(kong_anim)을 입힌다.

선으로 그린 배우(drawn.py)도 같은 인형을 쓴다: 조각을 그 자리에서 그리고, 자리는 정지 그림의 칸으로 적는다 (DRAWN).

몸은 그림을 눌리고 휘고 기울이고, 다리·팔·손은 쫄병과 같은 펜으로 그린다. 해골 머리와 양동이는 냄비처럼 따로 논다.
좌표는 쫄병과 같은 단위 (쫄병 키 236 = 전장 62). 동작 상태는 쫄병 몸 기준 숫자이고, 그릴 때 몬스터 몸 크기로 옮긴다.
"""
import math, os
import cv2, numpy as np
from PIL import Image
import brawl
import draw as D
import drawn
import kong_anim as K
from draw import INK, WHITE, WOOD

HERE = os.path.dirname(os.path.abspath(__file__))
UNIT = 62 / 236                 # 그림 단위 하나 = 전장 크기
LINE = 8.5                      # 선 굵기 (쫄병과 같다)
GROUND = 270.
sin, cos, pi, key = math.sin, math.cos, math.pi, K.key

# h 전장 키, cx·w 몸 가운데와 반 너비, sh 어깨 높이, cut 이 아래(다리·그림자)는 지움, neck 머리 조각 경계, eyes (x, y, 반지름) … 모두 1024 그림의 픽셀
# arm 팔 색 (None = 쫄병처럼 검은 선), tool (길이, 쥐는 곳 0 위 ~ 1 아래)
CAST = {
    "Boar": dict(h=52, cx=490, w=272, sh=600, eyes=[(689, 408, 26)], leg=(196, 160, 126), legs4=True, attack="charge"),
    "Squirrel": dict(h=70, cx=522, w=155, sh=585, eyes=[(520, 384, 52), (630, 376, 48)], swirl=True, teeth=(588, 462), tool=(50, 1.0), attack="acorn"),
    "Imp": dict(h=78, cx=512, w=175, sh=470, cut=808, eyes=[(574, 351, 17), (637, 338, 15)], arm=(174, 205, 232), tool=(120, .86)),
    "Skeleton": dict(h=66, cx=515, w=106, sh=540, cut=752, neck=492, eyes=[(547, 332, 38), (653, 332, 24)], bone=True, tool=(100, .82)),
    "BoneArcher": dict(h=72, cx=509, w=109, sh=590, cut=800, neck=566, eyes=[(542, 395, 30), (621, 387, 20)], bone=True, attack="bow"),
    "Necro": dict(h=84, cx=534, w=142, sh=520, cut=813, eyes=[(564, 335, 15), (621, 335, 13)], glow=(150, 214, 140), still=(391, 655), arm=(128, 100, 134), tool=(250, .55), attack="staff"),
    "Fatty": dict(h=84, cx=509, w=231, sh=440, eyes=[(588, 267, 36)], arm=(180, 186, 176), attack="slap"),
    "BoarElite": dict(h=130, cx=493, w=209, sh=500, cut=830, eyes=[(591, 322, 25)], arm=(118, 92, 78), leg=(118, 92, 78), tool=(250, .84)),
    "SkelKnight": dict(h=126, cx=536, w=120, sh=580, cut=785, neck=510, eyes=[(555, 400, 32), (640, 397, 22)], bone=True, tool=(270, .88), shield=True),
    "FattyElite": dict(h=140, cx=501, w=258, sh=480, cut=832, bucket=((409, 330), (656, 283)), eyes=[(538, 340, 20), (617, 333, 18)], arm=(152, 161, 146), tool=(210, .84)),
    # 조각은 newcomers.py 가 그린다 (임시 그림)
    "IronBoar": dict(h=150, cx=490, w=272, sh=600, eyes=[(676, 408, 26)], leg=(196, 160, 126), legs4=True, attack="charge"),
    "BoneGiant": dict(h=205, cx=512, w=165, sh=600, neck=520, eyes=[(474, 324, 58), (624, 318, 48)], bone=True, attack="slap"),
    "SnowFairy": dict(h=66, cx=520, w=172, sh=600, eyes=[(560, 500, 22), (654, 500, 19)], arm=(188, 218, 240), attack="slap"),
    "SandFairy": dict(h=66, cx=520, w=172, sh=600, eyes=[(560, 500, 22), (654, 500, 19)], arm=(238, 204, 132), attack="slap"),
}

# 선으로 그린 배우: 자리는 정지 그림의 칸 (drawn.px 로 픽셀이 된다). shield = 방패 크기, back = 누울 때 등 두께 (망토·꼬리 빼고)
DRAWN = {
    "Shield": dict(h=66, cx=154, w=76, sh=186, eyes=[(135, 168, 6.5), (185, 171, 6.5)], tool=(165, .72), shield=.95, hide=.62),
    "Brute": dict(h=100, cx=147, w=66, sh=176, eyes=[(112, 164, 8.5), (194, 160, 8.5)], tool=(190, .86)),
    "Veteran": dict(h=108, cx=146, w=58, sh=190, eyes=[(180, 168, 7.5)], tool=(165, .84), back=70),
    "General": dict(h=122, cx=147, w=62, sh=188, eyes=[(148, 162, 7.5), (192, 165, 7.5)], tool=(270, .84), shield=1.25, back=72),
    "BoneKing": dict(h=200, cx=150, w=84, sh=192, neck=184, eyes=[(134, 92, 25), (206, 94, 22)], bone=True, tool=(430, .86), attack=None),
    "BearChief": dict(h=184, cx=150, w=118, sh=176, eyes=[(110, 76, 8), (238, 80, 8)], arm=drawn.BROWN, leg=drawn.BROWN, tool=(400, .86)),
}
for _name, _m in DRAWN.items():
    _m["cx"], _m["sh"] = drawn.px(_m["cx"], 0)[0], drawn.px(0, _m["sh"])[1]
    _m["w"] *= drawn.SCALE
    _m["eyes"] = [(*drawn.px(x, y), round(r * drawn.SCALE)) for x, y, r in _m["eyes"]]
    if "neck" in _m:
        _m["neck"] = drawn.px(0, _m["neck"])[1]
CAST.update(DRAWN)


def load(name):
    who, kind = name.rsplit("_", 1)
    if who in DRAWN:
        return drawn.part(who, kind)
    return np.array(Image.open(os.path.join(HERE, "Parts", name + ".png")).convert("RGB"))


def ink_width(ink):
    d = cv2.distanceTransform(ink, cv2.DIST_L2, 5)
    peak = (d == cv2.dilate(d, np.ones((3, 3)))) & (d > 1.2)
    return 2 * float(np.median(d[peak]))


def ground(a):
    """흰 바탕"""
    m = np.zeros((a.shape[0] + 2, a.shape[1] + 2), np.uint8)
    cv2.floodFill(a.copy(), m, (0, 0), 0, (14,) * 3, (14,) * 3, 4 | cv2.FLOODFILL_MASK_ONLY | cv2.FLOODFILL_FIXED_RANGE | (255 << 8))
    return m[1:-1, 1:-1] > 0


def flatten(a, bg):
    """옅은 그늘을 없앤다: 넓은 색 몇 개로 모은다"""
    a, left = a.copy(), ~bg
    for _ in range(4):
        q = (a[left] // 10).astype(int)
        code, count = np.unique(q[:, 0] * 676 + q[:, 1] * 26 + q[:, 2], return_counts=True)
        if not len(count) or count.max() < 2500:
            break
        top = code[count.argmax()]
        main = np.median(a[left][(q[:, 0] * 676 + q[:, 1] * 26 + q[:, 2]) == top], axis=0)
        near = left & (np.abs(a.astype(int) - main).max(2) < 26)
        a[near] = main
        left &= ~near
    return a


def inked(a, scale, simple=False):
    """바탕을 지우고 선을 쫄병 굵기로. scale = 1픽셀이 몇 단위"""
    bg = ground(a)
    a = flatten(a, bg)
    raw = (a.astype(int).sum(2) < 240).astype(np.uint8)     # 끊긴 바깥 선은 윤곽을 따라 잇는다
    edge, _ = cv2.findContours((~bg).astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    a = np.ascontiguousarray(a)
    cv2.drawContours(a, [c for c in edge if len(c) > 60], -1, INK, max(2, int(ink_width(raw))))
    ink = (a.astype(int).sum(2) < 240).astype(np.uint8)
    if simple:                  # 작게 줄 그림은 안쪽 잔선을 지운다
        n, lab, st, _ = cv2.connectedComponentsWithStats(ink)
        fill = np.median(a[(ink == 0) & ~bg], axis=0)
        for i in range(1, n):
            if st[i][4] < st[1:, 4].max() * .5:
                a[cv2.dilate((lab == i).astype(np.uint8), np.ones((7, 7))) > 0] = fill
        ink = (a.astype(int).sum(2) < 240).astype(np.uint8)
    grow = max(0, (LINE / scale - ink_width(ink)) / 2)
    alpha = (~bg).astype(np.float32)
    if grow > .4:
        near = np.clip(grow - cv2.distanceTransform(1 - ink, cv2.DIST_L2, 5) + .5, 0, 1)
        a = (a * (1 - near[..., None]) + np.array(INK) * near[..., None]).astype(np.uint8)
        alpha = np.maximum(alpha, near)
    return np.dstack([a, (alpha * 255).astype(np.uint8)])


class Puppet:
    def __init__(self, name):
        m = self.m = CAST[name]
        self.name = name
        whole = ~ground(load(name + "_whole"))
        ys = np.where(whole)[0]
        self.k = k = m["h"] / UNIT / (ys.max() - ys.min())
        self.base = ys.max() - 5 / k                    # 땅 높이 (픽셀)
        pad = 60                                       # 굵힌 선이 잘리지 않게
        a = cv2.copyMakeBorder(load(name + "_body"), pad, pad, pad, pad, cv2.BORDER_CONSTANT, value=(255,) * 3)
        if "cut" in m:
            a[m["cut"] + pad:] = 255
        self.pad = pad
        self.g = (m["h"] / 62) ** .9                    # 움직이는 폭
        head = None
        if "bucket" in m:
            (x0, y0), (x1, y1) = m["bucket"]
            yy, xx = np.mgrid[0:a.shape[0], 0:a.shape[1]] - pad
            up = yy < y0 + (y1 - y0) * (xx - x0) / (x1 - x0)
            head = a.copy(); head[~up] = 255
            a[up] = 255
            dome = np.zeros(a.shape[:2], np.uint8)
            cv2.ellipse(dome, (536 + pad, 330 + pad), (112, 62), -10, 0, 360, 1, -1)
            line = int(2 * LINE / k)
            a[(cv2.dilate(dome, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (line, line))) > 0) & up] = INK
            a[(dome > 0) & (yy < y0 + (y1 - y0) * (xx - x0) / (x1 - x0) + 16)] = m["arm"]
            m["neck"] = (y0 + y1) / 2
        elif self.name in DRAWN and "neck" in m:        # 머리를 따로 그려 둔 배우
            head = cv2.copyMakeBorder(load(name + "_head"), pad, pad, pad, pad, cv2.BORDER_CONSTANT, value=(255,) * 3)
        elif "neck" in m:
            head = a.copy(); head[m["neck"] + pad:] = 255
            a[:m["neck"] + pad] = 255
        self.body = inked(a, k)
        rows = np.where(self.body[..., 3] > 128)[0]
        self.by = self.uy(rows.max() - pad)            # 몸 바닥
        self.top = self.uy(rows.min() - pad)
        self.w = m["w"] * k
        self.back = 146 - self.ux(np.where(self.body[..., 3] > 128)[1].min() - pad)   # 등에서 가운데까지 (꼬리 포함)
        if "back" in m:
            self.back = m["back"] * drawn.SCALE * k
        self.sy = self.uy(m["sh"])
        self.head = inked(head, k) if head is not None else None
        self.face = {}
        self.high = self.top
        if self.head is not None:
            self.high = self.uy(np.where(self.head[..., 3] > 128)[0].min() - pad)
        if "tool" in m:
            t = load(name + "_tool")
            on = np.where(~ground(t))
            t = t[on[0].min():on[0].max() + 1, on[1].min():on[1].max() + 1]
            length = m["tool"][0]
            self.kt = length / t.shape[0]
            pt = self.pt = int(LINE / self.kt) + 4
            self.tool = inked(cv2.copyMakeBorder(t, pt, pt, pt, pt, cv2.BORDER_CONSTANT, value=(255,) * 3), self.kt, simple=self.kt < .2)
            self.tw, self.tl = t.shape[1], t.shape[0]
        # 조각 그림은 색에 알파를 곱해 둔다 (가장자리 흰 테 방지)
        self.S = 2 if m["h"] < 100 else 1
        self.size = 1000 if m["h"] < 100 else 1700 if m["h"] < 150 else 2600
        self.ox, self.oy = self.size * .42, self.size * .62

    def ux(self, px): return 146 + (px - self.m["cx"]) * self.k
    def uy(self, py): return GROUND + (py - self.base) * self.k

    # ---- 몸 변형 (kong_anim.B 와 같은 식, 몸 크기만 다르다)
    def lift(self, s):
        """몸을 띄운 높이. 누운 뒤에는 몸이 땅에 닿게"""
        if "lie" in s:
            return s["bob"] * self.g * (1 - s["lie"]) + self.rest_bob() * s["lie"] + max(0, s["bob"] - 37) * self.g * s["lie"]
        return s["bob"] * self.g + s.get("tip", 0) * self.w

    def rest_bob(self):
        return (self.by + (self.by - self.top) - GROUND - 2) if self.m.get("legs4") else self.by + self.back - GROUND

    def B(self, s, P):
        P = np.atleast_2d(np.array(P, float))
        sy, H = s["sy"], self.by - self.top
        sx = s["sx"] or 1 / sy ** .8
        h = (self.by - P[:, 1]) / H
        x = (P[:, 0] - 146) * sx + s["bend"] * np.sign(h) * h * h * 46 * H / 150
        y = -(self.by - P[:, 1]) * sy
        c, q = cos(s["lean"]), sin(s["lean"])
        return np.c_[146 + s["x"] * self.g + c * x - q * y, self.by - self.lift(s) + q * x + c * y]

    def skin(self, which, eye, spin):
        """표정을 바꾼 그림 (픽셀에 직접 그리고 기억해 둔다)"""
        code = (which, eye, spin)
        if code in self.face:
            return self.face[code]
        src = (self.head if which == "head" else self.body).copy()
        m = self.m
        has = m["eyes"] if ("neck" not in m or "bucket" in m) == (which == "body") else []
        w = max(3, int(7 / self.k))
        for i, (x, y, r) in enumerate(has):
            x, y = x + self.pad, y + self.pad
            if m.get("bone"):
                patch, ink = INK, (246, 243, 226)
            elif "glow" in m:
                patch, ink = tuple(int(v) for v in src[y - r - 12, x - r][:3]), m["glow"]
            else:
                patch, ink = tuple(int(v) for v in np.median(src[y + r + 8:y + r + 26, x - r:x + r // 2, :3].reshape(-1, 3), axis=0)), INK
            if m.get("swirl"):
                cv2.circle(src, (x, y), r + w // 2, INK + (255,), -1, cv2.LINE_AA)
                cv2.circle(src, (x, y), r - w // 2, WHITE + (255,), -1, cv2.LINE_AA)
                if eye in ("dot", "spin"):
                    q = np.linspace(0, 3.6 * pi, 60)
                    P = np.c_[x + (r - w) * q / q[-1] * np.cos(q + spin), y + (r - w) * q / q[-1] * np.sin(q + spin)]
                    cv2.polylines(src, [P.astype(np.int32)], False, INK + (255,), max(3, int(4 / self.k)), cv2.LINE_AA)
                    continue
                patch = WHITE
            if eye == "dot":
                continue
            if not m.get("bone"):
                cv2.circle(src, (x, y), int(r * 1.12) if not m.get("swirl") else r - w // 2, patch + (255,), -1, cv2.LINE_AA)
            e = int(max(r * .62, 7 / self.k)) if not m.get("bone") else int(r * .55)
            ew = w if not m.get("bone") else max(3, int(5 / self.k))
            L = lambda *P: cv2.polylines(src, [np.array(P, np.int32)], False, ink + (255,), ew, cv2.LINE_AA)
            if eye == "pinch":
                d = -1 if i == 0 and len(has) > 1 else 1
                L((x + e * d, y - e), (x - e * d, y), (x + e * d, y + e))
            elif eye == "dead":
                L((x - e, y - e), (x + e, y + e)); L((x - e, y + e), (x + e, y - e))
            elif eye == "closed":
                L((x - e, y), (x + e, y))
            elif eye == "spin":
                q = np.linspace(0, 3.6 * pi, 60)
                L(*np.c_[x + e * 1.2 * q / q[-1] * np.cos(q + spin), y + e * 1.2 * q / q[-1] * np.sin(q + spin)])
        if "teeth" in m:
            x, y = m["teeth"][0] + self.pad, m["teeth"][1] + self.pad
            for dx in (-15, 15):
                cv2.rectangle(src, (x + dx - 15, y - 14), (x + dx + 15, y + 26), WHITE + (255,), -1)
                cv2.rectangle(src, (x + dx - 15, y - 14), (x + dx + 15, y + 26), INK + (255,), int(5 / self.k), cv2.LINE_AA)
        pm = src.astype(np.float32)
        pm[..., :3] *= pm[..., 3:] / 255
        self.face[code] = pm
        return pm

    # ---- 그림 붙이기
    def over(self, p, img, x0, y0):
        h, w = img.shape[:2]
        dst = p.c[y0:y0 + h, x0:x0 + w].astype(np.float32)
        a = img[..., 3:] / 255
        da = dst[..., 3:] / 255
        rgb = img[..., :3] + dst[..., :3] * da * (1 - a)
        al = a + da * (1 - a)
        p.c[y0:y0 + h, x0:x0 + w] = np.dstack([rgb / np.maximum(al, 1e-4), al * 255]).round().clip(0, 255).astype(np.uint8)

    def region(self, P):
        S = self.S
        lo = np.floor((P.min(0) + [self.ox, self.oy]) * S).astype(int) - 12
        hi = np.ceil((P.max(0) + [self.ox, self.oy]) * S).astype(int) + 12
        lo, hi = np.maximum(lo, 0), np.minimum(hi, self.size * S)
        yy, xx = np.mgrid[lo[1]:hi[1], lo[0]:hi[0]].astype(np.float32)
        return lo, xx / S - self.ox, yy / S - self.oy

    def put_body(self, p, s, src):
        """B 의 역으로 픽셀을 찾는다"""
        h, w = src.shape[:2]
        gx, gy = np.meshgrid(np.linspace(0, w, 9), np.linspace(0, h, 9))
        on = np.where(src[..., 3] > 0)
        gx, gy = np.clip(gx, on[1].min(), on[1].max()), np.clip(gy, on[0].min(), on[0].max())
        P = self.B(s, np.c_[self.ux(gx.ravel() - self.pad), self.uy(gy.ravel() - self.pad)])
        lo, X, Y = self.region(P)
        sy, H = s["sy"], self.by - self.top
        sx = s["sx"] or 1 / sy ** .8
        X = X - (146 + s["x"] * self.g); Y = Y - (self.by - self.lift(s))
        c, q = cos(s["lean"]), sin(s["lean"])
        x, y = c * X + q * Y, -q * X + c * Y
        hh = -y / sy / H
        x = (x - s["bend"] * np.sign(hh) * hh * hh * 46 * H / 150) / sx
        px = (x / self.k + self.m["cx"] + self.pad).astype(np.float32)
        py = ((self.by - hh * H - GROUND) / self.k + self.base + self.pad).astype(np.float32)
        self.over(p, cv2.remap(src, px, py, cv2.INTER_LINEAR), *lo)

    def put(self, p, src, scale, cx, cy, x, y, a, sq=1.):
        """그림을 (cx, cy) 픽셀을 중심으로 돌려 (x, y) 에"""
        h, w = src.shape[:2]
        c, q = cos(a), sin(a)
        C = (np.array([(0, 0), (w, 0), (0, h), (w, h)], float) - [cx, cy]) * scale
        P = np.c_[c * C[:, 0] - q * C[:, 1] + x, q * C[:, 0] + c * C[:, 1] + y]
        lo, X, Y = self.region(P)
        X, Y = X - x, Y - y
        self.over(p, cv2.remap(src, ((c * X + q * Y) / scale * sq ** .5 + cx).astype(np.float32), ((-q * X + c * Y) / scale / sq + cy).astype(np.float32), cv2.INTER_LINEAR), *lo)

    # ---- 쫄병 숫자를 이 몸으로
    def hand(self, h):
        """쫄병 손 자리(몸 좌표) → 이 몸의 손 자리. 위로 들면 머리 위까지"""
        x, y = h
        up = (self.sy - self.high) / 104 if y < 194 else max(.6, (self.by - self.sy) / 56 * .8)
        return 146 + (x - 146) * max(self.w, 40 * self.g ** .5) / 58, self.sy + (y - 194) * up

    def foot(self, s, f):
        x, y, a = f
        return 146 + (x - 146) * self.spread(), GROUND - 2 + (y - 268) * self.g, a

    def spread(self):
        return max(.62, self.w / 58 * (.62 if self.w > 90 else .85))

    def limb(self, p, pts, color, width):
        if color is None:
            p.line(pts, wob=0)
        else:
            p.line(pts, w=width + LINE * 1.8, wob=0)
            p.line(pts, w=width, color=color, wob=0)

    def leg(self, p, s, hip, f, dx=0):
        x, y, a = self.foot(s, f)
        x += dx
        c, q = cos(a), sin(a)
        h = self.B(s, [(146 + (hip - 146) * self.spread() + dx, self.by - 14 * self.g ** .5)])[0]
        if s["flocal"]:
            x, y = self.B(s, [(x, y)])[0]
            c, q = cos(a + s["lean"]), sin(a + s["lean"])
        color = self.m.get("leg")
        if color:
            t = 10 * self.g if not self.m.get("legs4") else 9
            self.limb(p, [h, ((h[0] + x) / 2, (h[1] + y) / 2), (x, y - 3)], color, t * 1.6)
            p.line([(x - 6 * c, y - 6 * q), (x + (6 + t) * c, y + (6 + t) * q)], w=LINE * 1.2, curve=False, wob=0)
            return
        bent = max(0, (GROUND - self.by) + 14 - math.hypot(x - h[0], y - h[1])) * .4
        w = LINE * self.g ** .5
        p.line([h, ((h[0] + x) / 2 + bent, (h[1] + y) / 2), (x, y)], w=w, wob=0)
        t = 10 * self.g ** .7
        p.line([(x, y), (x + t * c, y + t * q)], w=w, curve=False, wob=0)

    def fist(self, p, x, y):
        D.fist(p, x, y, 9 * self.g ** .75)

    def arm(self, p, s, shoulder, H, elbow):
        C = self.B(s, [shoulder])[0]
        d = np.array(H) - C
        n = np.array([-d[1], d[0]]) / (np.hypot(*d) + 1e-6)
        self.limb(p, [C, (C + H) / 2 + n * elbow, H], self.m.get("arm"), 11 * self.g)

    def swing_tool(self, p, x, y, a):
        length, grip = self.m["tool"]
        t = self.tool.astype(np.float32)
        t[..., :3] *= t[..., 3:] / 255
        self.put(p, t, self.kt, self.tw / 2 + self.pt, self.tl * grip + self.pt, x, y, a)

    def frame(self, s):
        D.S, old = self.S, D.S
        try:
            return self._frame(s)
        finally:
            D.S = old

    def _frame(self, s):
        m, g = self.m, self.g
        p = D.Pen(1, w=LINE, size=self.size)
        p.M = np.array([[1, 0, self.ox], [0, 1, self.oy], [0, 0, 1.]])
        fx = lambda x, y: (146 + (x - 146) * max(g, self.w / 58 * .9), GROUND + (y - 268) * g)
        wide = max(self.w * 1.06, 44) * s["shw"] * max(.45, 1 - max(0, s["bob"]) / 170)
        if s.get("shw"):
            p.dot(146 + (s["x"] + s.get("shx", 0)) * g, GROUND + 2, wide, INK, 4.5 * g ** .5)
        flying = s["pot"] is not None
        if flying and self.head is not None:
            hx, hy = fx(*s["pot"][:2])
            p.dot(hx, GROUND + 2, s.get("potsh", 40) * g * .7, INK, 4.5)
        for f in s["fx"]:
            if f[0] == "starb":
                self.star(p, s, f)
        hold = m.get("attack")
        eye = "closed" if s["eye"] == "dot" and s["lid"] < .3 else s["eye"]
        spin = round(s.get("spin", 0) / (pi / 4)) * pi / 4 % (2 * pi) if eye == "spin" or m.get("swirl") else 0
        # 뒤쪽 팔
        if hold == "slap":
            self.reach(p, s, s["h2"], .55, 10)
        elif hold == "bow":
            pass
        elif not m.get("shield") and hold != "staff" and "legs4" not in m:
            swing = s["hand"][0] - 76
            H = self.B(s, [(146 + self.w * 1.12 - swing * .25 * g, self.sy + 34 * g)])[0]
            if s["two"] and hold is None:
                H = None
            if H is not None:
                self.arm(p, s, (146 + self.w * .72, self.sy + 4), H, 5)
                self.fist(p, *H)
        behind = hold == "acorn" and s["bat"] is None and s["grab"][1] < self.sy - 20
        if behind:
            self.armed(p, s, fx)
        # 다리
        hips = s.get("hips", (122, 164))
        if m.get("legs4"):
            r = self.w * .52
            for hip, f, dx in ((hips[1], s["f1"], r), (hips[0], s["f2"], -r), (hips[1], s["f2"], r * .8), (hips[0], s["f1"], -r * 1.15)):
                self.leg(p, s, 146 + (hip - 146) * .3, (146 + (f[0] - 146) * .5, f[1], f[2]), dx)
        else:
            self.leg(p, s, hips[1], s["f2"]); self.leg(p, s, hips[0], s["f1"])
        self.put_body(p, s, self.skin("body", eye, spin))
        if "still" in m:
            self.fist(p, *self.B(s, [(self.ux(m["still"][0]), self.uy(m["still"][1]))])[0])
        # 머리 조각
        if self.head is not None:
            nx, ny = m["cx"] + self.pad, m["neck"] + self.pad
            src = self.skin("head", eye, spin)
            if flying:
                x, y, a = s["pot"]
                X, Y = fx(x, y)
                tall = (m["neck"] - np.where(self.head[..., 3] > 128)[0].min() + self.pad) / 2
                rest = GROUND - tall * self.k
                Y = min(Y, rest) if s.get("rolled", 0) < 1 else rest
                self.put(p, src, self.k, nx, ny - tall, X, Y, a)
            else:
                A = self.B(s, [(146, self.uy(m["neck"]))])[0]
                self.put(p, src, self.k, nx, ny, A[0], A[1] - s["plift"] * g * .35, s["lean"] + s["bend"] * .5 + s["pang"] * .7, .5 + .5 * s["sy"])
        if m.get("shield"):
            X, Y = self.B(s, [(146 + self.w * (.95 - m.get("hide", 0) * s.get("guard", 1.)), self.sy + 42 + 14 * bool(m.get("hide")) * s.get("guard", 1.))])[0]
            q = np.linspace(0, 2 * pi, 25)[:-1]
            c, t = cos(s["lean"] * .6), sin(s["lean"] * .6)
            big = float(m["shield"])
            E = lambda r: np.c_[X + r * big * (56 * c * np.cos(q) - 78 * t * np.sin(q)), Y + r * big * (56 * t * np.cos(q) + 78 * c * np.sin(q))]
            p.shape(E(1.), (150, 150, 154), wob=0)
            p.shape(E(.74), (150, 150, 154), w=LINE * .6, wob=0)
        # 앞쪽 팔과 무기
        if hold == "bow":
            self.shoot(p, s)
        elif hold == "slap":
            self.reach(p, s, s["h1"], -.35, -10)
        elif "tool" in m and not behind:
            self.armed(p, s, fx)
        for f in s["fx"]:
            if f[0] == "star":
                self.star(p, s, f)
            elif f[0] == "puff":
                x, y = fx(f[1], f[2]); r = f[3] * g ** .7
                p.dot(x, y, r, INK); p.dot(x, y, max(0, r - 4), (240, 232, 214))
            elif f[0] == "line":
                p.line([fx(*f[1]), fx(*f[2])], w=f[3], curve=False, wob=0)
        return p.c

    def armed(self, p, s, fx):
        """무기와 그 팔"""
        m, g, hold = self.m, self.g, self.m.get("attack")
        if s["bat"] is not None:
            x, y, a = s["bat"]
            X, Y = fx(x, y)
            self.swing_tool(p, X, min(Y, GROUND - self.tw * self.kt / 2), a)
            if hold is None:
                H = self.B(s, [(146 - self.w * .5, self.sy + 34 * g)])[0]
                self.arm(p, s, (146 - self.w * .7, self.sy), H, 6); self.fist(p, *H)
        else:
            H = np.array(s["grab"]) if "grab" in s else self.hand(s["hand"])
            H = self.B(s, [H])[0]
            sm = s.get("swipe")
            if sm:
                self.smear(p, s, sm)
            right = hold in ("staff", "acorn")
            v = min(1, max(0, (s["hand"][0] - 90) / 120))
            C = (146 + self.w * (.7 if right else -.72 + 1.3 * v), self.sy + 6)
            self.swing_tool(p, H[0], H[1], s["ba"])
            self.arm(p, s, C, H, s["elbow"] * g * (-1 if right else 1))
            self.fist(p, *H)
            if right and hold == "staff" and s.get("flare"):
                top = K.rot([(0, -m["tool"][0] * m["tool"][1])], s["ba"], 0, 0, *H)[0]
                K.star(p, top[0], top[1], s["flare"], .2, (172, 232, 140), 6, 8, .5)

    def star(self, p, s, f):
        _, x, y, r, a = f[:5]
        if s.get("orbit"):                             # 기절: 별은 이 몸의 머리 위를 돈다
            A = self.B(s, [(146, self.high)])[0]
            dx, dy = s["orbit"].pop(0)
            x, y = A[0] + dx * max(1, self.w / 58) * .9, A[1] + dy - 8
        else:
            x, y = 146 + (x - 146) * max(self.g, self.w / 58 * .9), GROUND + (y - 268) * self.g
        K.star(p, x, y, r * self.g ** .6, a)

    def reach(self, p, s, h, side, elbow):
        H = self.B(s, [(146 + h[0] * self.w, self.sy + h[1])])[0]
        self.arm(p, s, (146 + self.w * side, self.sy + 14), H, elbow)
        self.fist(p, *H)

    def smear(self, p, s, path):
        """휘두른 자국"""
        out, inn = [], []
        length = self.m["tool"][0] * self.m["tool"][1]
        for i, (h, a) in enumerate(path):
            H = self.B(s, [self.hand(h)])[0]
            u = i / (len(path) - 1)
            out.append(K.rot([(0, -length)], a, 0, 0, *H)[0])
            inn.append(K.rot([(0, -length * (1 - .7 * min(1, u * 1.1)))], a, 0, 0, *H)[0])
        p.shape(np.array(out + inn[::-1][1:]), (238, 206, 160), w=5, curve=False, wob=0)

    def shoot(self, p, s):
        """활: 당긴 만큼 시위가 접힌다"""
        if s["bat"] is not None:
            x, y, a = s["bat"]
            X, Y, a = 146 + (x - 146) * self.g, min(GROUND + (y - 268) * self.g, GROUND - 14), a
            pull, G = 0, (X, Y)
        else:
            G = self.B(s, [(146 + self.w * s["bowx"], self.sy + s["bowy"])])[0]
            a, pull = s["bowa"] + s["lean"] * .6, s["pull"]
        T = lambda P: K.rot(P, a, 0, 0, *G)
        limb = T([(-22 - pull * .10, -60 + pull * .12), (-2, -34), (4, 0), (-2, 34), (-22 - pull * .10, 60 - pull * .12)])
        nock = T([(-22 - pull, 0)])[0]
        p.line([limb[0], nock, limb[-1]], w=4, curve=False, wob=0)
        if s["bat"] is None and s.get("arrow"):
            q = T([(-22 - pull, 0), (52 - pull * .3, 0)])
            p.line(q, w=6, curve=False, wob=0)
            p.shape(T([(66 - pull * .3, 0), (46 - pull * .3, -9), (46 - pull * .3, 9)]), (200, 200, 204), w=5, curve=False, wob=0)
        p.line(limb, w=15, wob=0); p.line(limb, w=5.5, color=WOOD, wob=0)
        if s["bat"] is None:
            self.arm(p, s, (146 + self.w * .6, self.sy + 6), np.array(G), 5); self.fist(p, *G)
            H = nock if s.get("nocked") else self.B(s, [(146 - self.w * 1.25, self.sy + 40)])[0]
            self.arm(p, s, (146 - self.w * .55, self.sy + 6), np.array(H), 8); self.fist(p, *H)


# ---------------------------------------------------------------- 동작: 쫄병 것을 가져와 몬스터마다 손만 바꾼다
HIT = K.HITAT


def dress(m, st, action):
    """쫄병 상태에 몬스터 전용 손 자리를 얹는다"""
    kind, n = m.get("attack"), len(st)
    for t, s in enumerate(st):
        ph = t / n
        loop = 2 * pi * ph
        s["fx"] = [f for f in s["fx"] if f[0] != "burst"]
        if action == "Dazed":
            a = lambda i: loop * 2 / 1 + i * 2 * pi / 3
            s["orbit"] = [(74 * cos(loop + i * 2 * pi / 3), 16 * sin(loop + i * 2 * pi / 3)) for i in range(3) if sin(loop + i * 2 * pi / 3) <= 0] + \
                         [(74 * cos(loop + i * 2 * pi / 3), 16 * sin(loop + i * 2 * pi / 3)) for i in range(3) if sin(loop + i * 2 * pi / 3) > 0]
        if m.get("swirl"):
            s["spin"] = -loop * (2 if action in ("Walk", "Dazed") else 1)
        if action == "Death":
            s["lie"] = float(key(t, (0, 0), (6, 0), (13, 1)))
            if m.get("legs4"):                          # 네 발 짐승은 뒤집혀 다리를 든다
                s["lean"] *= 2
                s["sx"] = None if t < 13 else s["sx"]
        bob = 5 * sin(loop * (2 if action == "Walk" else 1) - .8) if action in ("Walk", "Idle") else 0
        if kind == "acorn":
            if action == "Attack":
                P = key(t, (0, (180, -26, .1)), (9, (120, -34, -.5)), (13, (112, -30, -.7), "o"), (15.2, (214, 30, .8), "l"), (16, (236, 96, 1.5), "l"), (21, (232, 92, 1.45)), (29, (180, -20, 0)), (36, (180, -26, .1)))
            elif action in ("Hit", "Dazed"):
                P = (176 + 8 * sin(loop), -12, .5 * sin(loop + 1))
            else:
                P = (180, -26 + bob * .8, .1 + .12 * sin(loop))
            s["grab"], s["ba"], s["elbow"] = ("rel", P[0], P[1]), P[2], 6
        if kind == "staff":
            if action == "Attack":
                y = float(key(t, (0, 0), (4, 4), (12, -52, "s"), (13.4, -56), (16, -6, "i"), (22, -6), (30, 0)))
                P = (1.28 + float(key(t, (0, 0), (13, -.1), (16, .16, "i"), (24, .16), (32, 0))), 26 + y, float(key(t, (0, 0), (12, -.12), (16, .10, "i"), (24, .08), (32, 0))))
                s["lean"] *= .4; s["x"] *= .35; s["bob"] *= .5
                s["f1"], s["f2"] = (118., 268., 0.), (168., 268., 0.)
                s["flare"] = float(key(t, (4, 0), (13, 26), (15, 20), (16, 62, "l"), (19, 48), (25, 0)))
            else:
                P = (1.28, 26 + bob * .5, .05 * sin(loop) + (.25 * sin(loop) if action == "Dazed" else 0))
            s["grab"], s["ba"], s["elbow"] = ("side", P[0], P[1]), P[2], -4
        if kind == "slap":
            if action == "Attack":
                a = key(t, (0, (1.5, 6)), (5, (1.3, 14)), (11, (.2, -120)), (13, (.05, -128), "o"), (14.6, (1.2, -90), "l"), (16, (1.75, 34), "l"), (21, (1.72, 30)), (29, (1.5, 2)), (36, (1.5, 6)))
                b = key(t, (0, (-1.45, 14)), (5, (-1.3, 18)), (11, (-.35, -116)), (13, (-.45, -124), "o"), (14.6, (.8, -96), "l"), (16, (1.45, 42), "l"), (21, (1.42, 38)), (29, (-1.1, 24)), (36, (-1.45, 14)))
            elif action == "Walk":                      # 좀비 걸음: 두 팔을 앞으로
                a, b = (1.62, -6 + 9 * sin(loop)), (1.34, 6 - 9 * sin(loop))
            elif action == "Death":
                a, b = (1.4, -30), (.8, -96)
            else:
                a, b = (1.5, 6 + bob + 10 * sin(loop + 1) * (action == "Dazed")), (-1.45, 14 - bob)
            s["h2"], s["h1"] = tuple(a), tuple(b)
        if kind == "bow":
            s.update(bowx=1.75, bowy=20 + bob * .5, bowa=.12, pull=0, nocked=False, arrow=False)
            if action == "Attack":
                s["lean"] = float(key(t, (0, 0), (6, -.05), (13, -.16, "s"), (15, -.16), (16.5, .06, "o"), (20, -.03), (28, 0)))
                s["x"] = float(key(t, (0, 0), (13, -5), (15.5, -5), (17, 6, "o"), (24, 0))); s["bob"] = 0
                s["sy"] = float(key(t, (0, 1), (6, .95), (13, 1.03), (15.5, 1.02), (17, .93, "o"), (21, 1.03), (26, 1)))
                s["f1"], s["f2"] = (114., 268., 0.), (174., 268., 0.)
                s.update(bowx=float(key(t, (0, 1.75), (6, 2.0), (30, 2.0), (36, 1.75))), bowy=float(key(t, (0, 20), (6, 2), (28, 2), (36, 20))), bowa=float(key(t, (0, .12), (6, 0), (28, 0), (36, .12))))
                s["pull"] = float(key(t, (0, 0), (4, 0), (12, 44, "s"), (15.4, 47), (16, -10, "l"), (17, 7), (18, -4), (19, 0)))
                s["nocked"] = 3 <= t < 16; s["arrow"] = 2 <= t < 16
                s["eye"], s["fx"] = "dot", []
                s["two"] = False
        if kind == "charge" and action == "Attack":
            s["x"] = float(key(t, (0, 0), (4, -6), (10, -30), (13, -34, "o"), (16, 58, "i"), (18, 48, "o"), (24, 30), (33, 0)))
            s["lean"] = float(key(t, (0, 0), (10, -.13), (13, -.15), (14.6, -.05), (16, .20, "i"), (19, .02, "o"), (24, .05), (30, 0)))
            s["bob"] = float(key(t, (0, 0), (13, 0), (14.7, 26, "o"), (16, 4, "i"), (18, 12, "o"), (20, 0, "i")))
            up = .5 if 14 <= t <= 17 else 0
            hop = s["bob"]
            s["f1"] = (118 + s["x"] * .9, 268 - hop * .8, up); s["f2"] = (168 + s["x"] * .9, 268 - hop * .8, up)
            if t in (4, 6, 8, 10):                      # 뒷발로 땅을 긁는다
                s["f1"] = (s["f1"][0] - 14, 258, .5)
                s["fx"].append(("puff", 70, 262, 9))
    return st


def swipe(st):
    """내려치는 동안 지나온 자리"""
    for t in (14, 15, 16):
        path = []
        for i in range(10):
            u = max(12.9, t - 1.7) + i / 9 * (t - max(12.9, t - 1.7))
            a, b = int(u), min(int(u) + 1, len(st) - 1)
            f = u - a
            path.append((np.array(st[a]["hand"]) * (1 - f) + np.array(st[b]["hand"]) * f, st[a]["ba"] * (1 - f) + st[b]["ba"] * f))
        st[t]["swipe"] = path
    return st


def idle(n=48):
    st = []
    for t in range(n):
        s = K.base(); u = 2 * pi * t / n
        s["sy"] = 1 + .03 * sin(u); s["bend"] = .05 * sin(u - .9)
        s["hand"] = (76 + 1.5 * sin(u - .7), 206 - 3 * sin(u - .7)); s["ba"] = -.45 + .07 * sin(u - 1.2)
        s["pang"] = .06 * sin(u - 1.4)
        s["lid"] = .1 if 30 <= t < 33 else 1
        st.append(s)
    return st


ACTIONS = {"Walk": K.walk, "Attack": K.attack, "Hit": K.hit, "Dazed": K.dazed, "Idle": idle, "Death": K.death}
_puppets = {}


def puppet(name):
    if name not in _puppets:
        _puppets[name] = Puppet(name)
    return _puppets[name]


def states(name, action):
    m = CAST[name]
    own = brawl.MOVES.get(name) if action == "Attack" else None
    st = dress(m, own() if own else ACTIONS[action](), action)
    if action == "Attack" and m.get("attack") is None and name in brawl.SMEAR:
        swipe(st)
    who = puppet(name)
    brawl.settle(who, st)
    for s in st:
        if isinstance(s.get("grab"), tuple) and s["grab"][0] == "rel":   # 도토리: 머리 위 (몸 비례)
            _, x, y = s["grab"]
            s["grab"] = (146 + (x - 146) * who.w / 40, who.high + y)
        elif isinstance(s.get("grab"), tuple) and s["grab"][0] == "side":
            _, x, y = s["grab"]
            s["grab"] = (146 + x * who.w, who.sy + y)
    return st
