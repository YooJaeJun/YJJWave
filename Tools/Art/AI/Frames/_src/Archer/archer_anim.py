"""궁수(손그림 원본) 애니 전부를 코드 변형으로 (Docs/Specs/13_Art_Audio.md 2-1, 쫄병 grunt_anim.py 방식).
다리 둘을 파츠로 떼어 번갈아 걷게 하고, 활(+활 쥔 주먹)·화살·뒷주먹을 파츠로 뗀다.
팔은 통째로 돌리지 않고 어깨 → 손 관을 코드로 그린다 (뗀 자리 몸 가장자리는 먹선으로 메움). 활시위도 코드로 그린다.
숨쉬기 4 · 걷기 8 · 공격 8(화살 걸기 → 당기기(길게) → 쏘기(5번째 = 피해 · 줄 튕김 · 펑) → 멈칫 → 탄성 복귀) · 맞기 2 · 기절 4 · 시체 1.
결과: frames/ (640 칸, 발 가운데 FOOT_X·바닥 FOOT_Y)"""
import math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'frames'); os.makedirs(OUT, exist_ok=True)
V, CHAR_H, FOOT_X, FOOT_Y = 640, 330, 330, 600
SS, PAD = 3, 330
INK = (20, 16, 18, 255)
t = Image.open(os.path.join(HERE, 'tone.png')).convert('RGBA'); W, H = t.size
k = CHAR_H / H
a = np.asarray(t).copy()
yy, xx = np.mgrid[0:H, 0:W]
BODY_C = tuple(int(v) for v in a[330, 420][:3]) + (255,)
SHAFT_C = tuple(int(v) for v in a[140, 140][:3]) + (255,)
lum = 0.3 * a[..., 0] + 0.59 * a[..., 1] + 0.11 * a[..., 2]
chroma = a[..., :3].max(-1).astype(int) - a[..., :3].min(-1)
opaque = a[..., 3] > 0

def poly(pts):
    m = Image.new('L', (W, H)); ImageDraw.Draw(m).polygon(pts, fill=255); return np.asarray(m) > 0

def seg_dist(p0, p1):
    p0, p1 = np.array(p0, float), np.array(p1, float); d = p1 - p0
    u = np.clip(((xx - p0[0]) * d[0] + (yy - p0[1]) * d[1]) / (d @ d), 0, 1)
    return np.hypot(xx - (p0[0] + u * d[0]), yy - (p0[1] + u * d[1])), u

def dilate(m, r):
    return np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(2 * r + 1))) > 0

def flood(seed, ok):
    """ok 인 이웃만 따라 번지는 칠하기 (활 안쪽에 갇힌 흰 바탕 지우기)"""
    from collections import deque
    m = np.zeros((H, W), bool); q = deque([seed])
    while q:
        x, y = q.popleft()
        if x < 0 or y < 0 or x >= W or y >= H or m[y, x] or not ok[y, x]: continue
        m[y, x] = True; q.extend(((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))
    return m

# 1) 활 안쪽 흰 바탕 지우기 (원화에서 줄과 활대 사이가 막혀 바탕 지우기가 못 들어갔다)
whiteish = opaque & (lum > 200) & (chroma < 14) & (xx >= 548) & (xx <= 650)
inner = np.zeros((H, W), bool)
for s in ((590, 250), (585, 500), (572, 160), (560, 580)):
    if whiteish[s[1], s[0]]: inner |= flood(s, whiteish)
a[inner, 3] = 0; opaque = a[..., 3] > 0

# 2) 활시위 (코드로 다시 그린다): 위 고리 → 아래 고리
STR_T, STR_B = (563.0, 128.0), (541.0, 612.0)
_sd, _ = seg_dist(STR_T, STR_B)
string_m = (_sd <= 6) & (yy > 140) & (yy < 602) & (lum < 215) & (chroma < 40) & opaque

# 3) 앞팔(활 팔): 몸 가장자리 ~ 활 주먹 사이 관 → 지우고 코드로
front_arm_m = poly([(509, 384), (606, 368), (614, 378), (614, 415), (560, 435), (509, 449)]) & opaque   # 몸 오른쪽 먹선(x 500~508)은 원화에 이어져 있다
FRONT_ROOT = (480.0, 412.0)        # 몸 뒤에 숨는 어깨 (관 시작)
BOW_C = (640.0, 386.0)             # 활 쥔 주먹 가운데 = 활을 돌리는 점
FRONT_HAND = (606.0, 392.0)        # 원화에서 팔이 활 주먹에 닿는 점

# 4) 활 파츠 = 활대 + 활 주먹 (x 520 오른쪽, 줄·팔 빼고)
bow_m = opaque & (xx >= 520) & ~string_m & ~front_arm_m
bow_m &= ~((lum > 185) & (chroma < 18) & ~((xx > 598) & (xx < 682) & (yy > 338) & (yy < 432)))   # 활 주먹 말고 흰 부스러기(줄 옆 바탕) 빼기
import cv2
_n, _lab, _st, _ = cv2.connectedComponentsWithStats(bow_m.astype(np.uint8), connectivity=8)
for _i in range(1, _n):
    if _st[_i, cv2.CC_STAT_AREA] < 400: bow_m[_lab == _i] = False      # 팔 먹선 조각·부스러기
BOW_IMG = np.zeros_like(a); BOW_IMG[bow_m] = a[bow_m]

# 5) 뒷팔: 주먹 ~ 어깨 관 (화살통 깃 위를 지나간다)
_bd, _bu = seg_dist((97.0, 292.0), (200.0, 412.0))
back_fist_m = poly([(50, 262), (62, 236), (88, 224), (112, 228), (122, 250), (120, 282), (104, 302), (70, 300), (52, 290)]) & opaque
_EDGE_T, _EDGE_B = (184.0, 372.0), (188.0, 446.0)    # 팔에 가렸던 몸 왼쪽 가장자리 (투구 아래 ~ 팔 밑 원래 선)
_ex = _EDGE_T[0] + (yy - _EDGE_T[1]) * (_EDGE_B[0] - _EDGE_T[0]) / (_EDGE_B[1] - _EDGE_T[1])
_band = (_bd <= 25) & opaque & ~back_fist_m & (yy >= 286)
back_arm_m = _band & (xx < _ex - 3.5) & ~((chroma >= 30) & (lum > 60))       # 화살통 깃(갈색)은 남긴다
back_edge_ink = _band & (np.abs(xx - _ex) <= 3.5) & (yy >= _EDGE_T[1]) & (yy <= _EDGE_B[1])
back_edge_shade = _band & (xx > _ex + 3.5) & (xx < _ex + 24)
SHADE_C = tuple(int(v) for v in a[460, 197][:3]) + (255,)
FIST_C = (85.0, 268.0)             # 뒷주먹 가운데 (화살대가 지나는 점)
BACK_HAND = (102.0, 296.0)         # 원화에서 팔이 뒷주먹에 닿는 점
BACK_ROOT = (199.0, 408.0)         # 몸 왼쪽 어깨 (쉬는 자세: 몸 앞에 그린다)
BACK_ROOT_HIDDEN = (430.0, 425.0)  # 시위 당길 때: 몸 뒤에서 나온다
FIST_IMG = np.zeros_like(a); FIST_IMG[back_fist_m] = a[back_fist_m]

# 6) 화살: 촉(160,112) ~ 오늬(30,415) 축, 주먹에 가린 대는 코드로 이어 그린다
ARW_TIP, ARW_NOCK = (154.0, 112.0), (19.0, 416.0)
ARW_ANG = math.degrees(math.atan2(ARW_NOCK[1] - ARW_TIP[1], ARW_TIP[0] - ARW_NOCK[0]))   # 오늬→촉 방향 (반시계 도)
ARW_LEN = math.hypot(ARW_TIP[0] - ARW_NOCK[0], ARW_TIP[1] - ARW_NOCK[1])
_ad, _au = seg_dist(ARW_TIP, ARW_NOCK)
arrow_m = opaque & ~back_fist_m & ~back_arm_m & (
    ((_ad <= 26) & (yy < 172) & ~((xx > 150) & (yy > 150))) | ((_ad <= 10) & (yy >= 172) & (yy < 336)) | ((_ad <= 34) & (yy >= 336) & (xx < 78)))
ARROW = np.zeros_like(a); ARROW[arrow_m] = a[arrow_m]
_ai = Image.fromarray(ARROW, 'RGBA'); _big = _ai.resize((W * SS, H * SS), Image.LANCZOS); _d = ImageDraw.Draw(_big)
_p = lambda y: ((ARW_TIP[0] + (y - ARW_TIP[1]) * (ARW_NOCK[0] - ARW_TIP[0]) / (ARW_NOCK[1] - ARW_TIP[1])) * SS, y * SS)
_d.line([_p(214), _p(318)], fill=INK, width=round(10 * SS)); _d.line([_p(210), _p(322)], fill=SHAFT_C, width=round(4.5 * SS))
ARROW = np.asarray(_big.resize((W, H), Image.LANCZOS)).copy()
_sh = (_ad <= 3) & (yy >= 214) & (yy <= 318); ARROW[_sh] = SHAFT_C   # 이음매 가운데 선을 또렷하게

# 7) 다리 (몸 아래 먹선 밑을 비스듬히 자른다)
LEGS = (((236, 290), ((236, 613), (290, 629)), (263.0, 616.0)),
        ((390, 452), ((390, 628), (452, 610)), (421.0, 616.0)))
FEET = (342.0, 671.0)

body = a.copy()
legs = []
for (x0, x1), ((cx0, cy0), (cx1, cy1)), hip in LEGS:
    cut = cy0 + (xx - cx0) * (cy1 - cy0) / (cx1 - cx0)
    m = (xx >= x0) & (xx <= x1) & (yy >= cut) & opaque
    leg = np.zeros_like(a); leg[m] = a[m]
    for x in range(x0, x1 + 1):   # 다리 위를 22px 늘려 몸 밑에 숨긴다 (돌려도 틈이 안 보이게)
        ys = np.nonzero(m[:, x])[0]
        if len(ys): leg[ys[0] - 22:ys[0], x] = a[ys[0], x]
    legs.append((Image.fromarray(leg, 'RGBA'), hip)); body[m, 3] = 0

def carve(img, hole, r=5):
    """구멍을 비우고, 구멍에 닿은 남은 그림 가장자리를 먹선으로 잇는다"""
    img[hole, 3] = 0
    edge = dilate(hole, r) & (img[..., 3] > 0) & ~hole
    img[edge, :3] = INK[:3]

for m in (bow_m, string_m, back_fist_m, arrow_m, xx >= 520): body[m, 3] = 0   # 몸은 x 510 안쪽 (활 쪽 부스러기까지 비운다)
body[front_arm_m, 3] = 0
body[back_edge_shade] = SHADE_C
body[back_edge_ink] = INK
carve(body, back_arm_m, 4)
import cv2
_n, _lab, _st, _ = cv2.connectedComponentsWithStats((body[..., 3] > 0).astype(np.uint8), connectivity=8)
for _i in range(1, _n):
    if _st[_i, cv2.CC_STAT_AREA] < 60: body[_lab == _i, 3] = 0       # 떼고 남은 부스러기
body = Image.fromarray(body, 'RGBA')
BOW_IMG, FIST_IMG, ARROW_IMG = (Image.fromarray(x, 'RGBA') for x in (BOW_IMG, FIST_IMG, ARROW))

def canvas(img):
    c = Image.new('RGBA', (W + 2 * PAD, H + 2 * PAD)); c.alpha_composite(img, (PAD, PAD)); return c
BOW_C_IMG, FIST_C_IMG, ARROW_C_IMG, BODY_C_IMG = map(canvas, (BOW_IMG, FIST_IMG, ARROW_IMG, body))

# 얼굴 (원화 좌표)
EYES = (((363, 329), 17, 20), ((475, 327), 12, 19))
BROWS = ((347, 266, 380, 292), (451, 268, 480, 294))

def layer():
    big = Image.new('RGBA', ((W + 2 * PAD) * SS, (H + 2 * PAD) * SS))
    return big, ImageDraw.Draw(big), (lambda p: ((p[0] + PAD) * SS, (p[1] + PAD) * SS))

def down(c, big): c.alpha_composite(big.resize(c.size, Image.LANCZOS))

def rot(pt, c, deg):
    q = math.radians(deg); x, y = pt[0] - c[0], pt[1] - c[1]
    return (c[0] + x * math.cos(q) + y * math.sin(q), c[1] - x * math.sin(q) + y * math.cos(q))

def move(pt, pivot, deg, to):
    q = rot(pt, pivot, deg); return (q[0] + to[0] - pivot[0], q[1] + to[1] - pivot[1])

def paste(c, part, pivot, deg, to):
    """파츠(캔버스 크기)를 pivot 둘레로 돌리고 pivot 을 to 로 옮겨 얹는다"""
    P = (pivot[0] + PAD, pivot[1] + PAD)
    c.alpha_composite(part.rotate(deg, resample=Image.BICUBIC, center=P, translate=(to[0] - pivot[0], to[1] - pivot[1])))

def tube(c, p0, p1):
    big, d, P = layer()
    for wdt, col in ((31, INK), (19, BODY_C)):
        d.line([P(p0), P(p1)], fill=col, width=round(wdt * SS))
        for pnt in (p0, p1): x, y = P(pnt); r = wdt * SS / 2; d.ellipse([x - r, y - r, x + r, y + r], fill=col)
    down(c, big)

def face(c, kind):
    if kind is None: return
    big, d, P = layer()
    if kind == 'angry':
        for x0, y0, x1, y1 in BROWS: d.rectangle([P((x0, y0)), P((x1, y1))], fill=BODY_C)
        d.line([P((344, 270)), P((384, 292))], fill=INK, width=round(8 * SS))
        d.line([P((490, 272)), P((452, 292))], fill=INK, width=round(7 * SS))
    else:
        for (x, y), rx, ry in EYES: d.ellipse([P((x - rx - 4, y - ry - 4)), P((x + rx + 4, y + ry + 4))], fill=BODY_C)
        for ((x, y), rx, ry), s in zip(EYES, (1, -1)):
            r = max(rx, 15); w = round(6 * SS)
            if kind == 'squeeze':
                d.line([P((x - r * s, y - r * 0.8)), P((x + r * 0.7 * s, y)), P((x - r * s, y + r * 0.8))], fill=INK, width=w, joint='curve')
            elif kind == 'swirl':
                pts = [P((x + math.cos(q) * q * r / 12.5, y + math.sin(q) * q * r / 12.5)) for q in np.linspace(0, 4 * math.pi, 48)]
                d.line(pts, fill=INK, width=round(4.5 * SS), joint='curve')
            elif kind == 'x':
                d.line([P((x - r, y - r)), P((x + r, y + r))], fill=INK, width=w); d.line([P((x - r, y + r)), P((x + r, y - r))], fill=INK, width=w)
    down(c, big)

def bow_layer(flex):
    """활을 당길수록 활대가 조금 휜다: 주먹 둘레로 가로 넓게·세로 짧게"""
    if not flex: return BOW_C_IMG
    sx, sy = 1 + 0.07 * flex, 1 - 0.05 * flex; cx, cy = BOW_C[0] + PAD, BOW_C[1] + PAD
    return BOW_C_IMG.transform(BOW_C_IMG.size, Image.AFFINE, (1 / sx, 0, cx - cx / sx, 0, 1 / sy, cy - cy / sy), resample=Image.BICUBIC)

def bow_pt(pt, flex, bh, ba):
    sx, sy = 1 + 0.07 * flex, 1 - 0.05 * flex
    p = (BOW_C[0] + (pt[0] - BOW_C[0]) * sx, BOW_C[1] + (pt[1] - BOW_C[1]) * sy)
    return move(p, BOW_C, ba, bh)

def bowstring(c, top, bot, pull=None, bend=0.0, ghost=0.0):
    """활시위: 당기면 손까지 꺾이고, 놓은 뒤엔 bend 만큼 휘어 떨린다 (ghost = 떨림 잔상)"""
    big, d, P = layer()
    if pull is not None: pts = [top, pull, bot]
    else:
        mx, my = (top[0] + bot[0]) / 2, (top[1] + bot[1]) / 2
        L = math.hypot(bot[0] - top[0], bot[1] - top[1]); nx, ny = (bot[1] - top[1]) / L, -(bot[0] - top[0]) / L
        pts = [(top[0] + (bot[0] - top[0]) * u + nx * bend * 4 * u * (1 - u), top[1] + (bot[1] - top[1]) * u + ny * bend * 4 * u * (1 - u)) for u in np.linspace(0, 1, 24)]
        if ghost:
            g = [(top[0] + (bot[0] - top[0]) * u - nx * bend * 3 * u * (1 - u), top[1] + (bot[1] - top[1]) * u - ny * bend * 3 * u * (1 - u)) for u in np.linspace(0, 1, 24)]
            d.line([P(p) for p in g], fill=INK[:3] + (round(140 * ghost),), width=round(4 * SS), joint='curve')
    d.line([P(p) for p in pts], fill=INK, width=round(6 * SS), joint='curve')
    down(c, big)

def release_fx(c, at, strength, bh):
    """쏘는 순간: 시위 자리 작은 펑 + 화살 나간 쪽 속도선"""
    big, d, P = layer()
    if True:
        for oy, ln, w in ((-26, 95, 11), (0, 135, 15), (26, 85, 11)):
            x0 = bh[0] + 42; y = at[1] + oy
            d.polygon([P((x0, y - w / 2)), P((x0 + ln, y)), P((x0, y + w / 2))], fill=(252, 248, 236, round(255 * strength)),
                      outline=INK[:3] + (round(255 * strength),), width=round(2.5 * SS))
    if strength >= 0.99:
        r = 50
        for rr, col in ((r, (255, 206, 64)), (r * 0.55, (255, 252, 236))):
            pts = [P((at[0] + (rr if j % 2 == 0 else rr * 0.5) * math.cos(j * math.pi / 6 + 0.3), at[1] + (rr if j % 2 == 0 else rr * 0.5) * math.sin(j * math.pi / 6 + 0.3))) for j in range(12)]
            d.polygon(pts, fill=col + (255,), outline=INK, width=round(2.5 * SS))
    down(c, big)

def stars(img, phase):
    big = Image.new('RGBA', (V * SS, V * SS)); d = ImageDraw.Draw(big)
    cx, cy = to640((360, 40), {})
    for n in range(3):
        q = phase + n * 2 * math.pi / 3; x, y = cx + 70 * math.cos(q), cy + 16 * math.sin(q); rr = 15 + 3 * math.sin(q)
        pts = [((x + (rr if j % 2 == 0 else rr * 0.45) * math.cos(math.pi / 2 + j * math.pi / 5)) * SS,
                (y - (rr if j % 2 == 0 else rr * 0.45) * math.sin(math.pi / 2 + j * math.pi / 5)) * SS) for j in range(10)]
        d.polygon(pts, fill=(255, 214, 70, 255), outline=INK, width=round(2.5 * SS))
    img.alpha_composite(big.resize(img.size, Image.LANCZOS))

def to640(pt, prm):
    f = (FEET[0] + PAD, FEET[1] + PAD); x, y = pt[0] + PAD, pt[1] + PAD
    x, y = f[0] + (x - f[0]) * prm.get('sx', 1), f[1] + (y - f[1]) * prm.get('sy', 1)
    x, y = rot((x, y), f, prm.get('lean', 0))
    return (FOOT_X + (x - f[0] + prm.get('dx', 0)) * k, FOOT_Y + (y - f[1] + prm.get('dy', 0)) * k)

def place(c, lean, sx, sy):
    f = (FEET[0] + PAD, FEET[1] + PAD)
    if sx != 1 or sy != 1:
        s2 = c.resize((round(c.width * sx), round(c.height * sy)), Image.LANCZOS)
        c2 = Image.new('RGBA', c.size); c2.alpha_composite(s2, (round(f[0] - f[0] * sx), round(f[1] - f[1] * sy))); c = c2
    if lean: c = c.rotate(lean, resample=Image.BICUBIC, center=f)
    return c.resize((round(c.width * k), round(c.height * k)), Image.LANCZOS)

def pose(lean=0.0, dx=0.0, dy=0.0, sx=1.0, sy=1.0, eyes=None, legs_q=(0, 0), lift=(0, 0), star=None, lying=False,
         bh=BOW_C, ba=0.0, flex=0.0, rest=(0.0, 0.0, 0.0), draw=None, arrow=True, bend=0.0, ghost=0.0, fx=None, loose=False, fr=0.0):
    """rest = 쉬는 뒷손 (dx, dy, 돌림): 화살을 들고 있다. draw = 시위 당기는 손 자리 (몸 뒤에서 나온 팔, 화살 걸림)
    loose = 시위를 놓은 뒤: 손은 draw 자리(몸 가장자리)에 남고 시위는 bend 만큼 떨린다"""
    c = Image.new('RGBA', (W + 2 * PAD, H + 2 * PAD))
    top, bot = bow_pt(STR_T, flex, bh, ba), bow_pt(STR_B, flex, bh, ba)
    if draw:   # 화살은 시위 손 → 활 주먹 쪽을 겨눈다 (뒷주먹은 화살대에 맞춰 같이 돈다)
        aim = math.degrees(math.atan2(-(bh[1] - draw[1]), bh[0] - draw[0]))
        fist_deg, fist_to = aim - ARW_ANG, draw
    else:
        fist_deg, fist_to = rest[2], (FIST_C[0] + rest[0], FIST_C[1] + rest[1])
    hand_end = move(BACK_HAND, FIST_C, fist_deg, fist_to)
    if draw: tube(c, BACK_ROOT_HIDDEN, hand_end)
    if loose: paste(c, FIST_C_IMG, FIST_C, fist_deg, draw)      # 놓은 손은 몸 뒤로 휙 젖혀 숨는다
    tube(c, (FRONT_ROOT[0], FRONT_ROOT[1] + fr), bow_pt(FRONT_HAND, 0, bh, ba))   # fr: 시위 당길 땐 활 팔을 낮춰 화살과 안 겹치게
    for (leg, hip), q, up in zip(legs, legs_q, lift):
        L = Image.new('RGBA', c.size); L.alpha_composite(leg, (PAD, PAD))
        c.alpha_composite(L.rotate(q, resample=Image.BICUBIC, center=(hip[0] + PAD, hip[1] + PAD), translate=(0, -up)))
    c.alpha_composite(BODY_C_IMG); face(c, eyes)
    paste(c, bow_layer(flex), BOW_C, ba, bh)
    if draw:
        if arrow: paste(c, ARROW_C_IMG, ARW_NOCK, fist_deg, draw)
        bowstring(c, top, bot, pull=None if loose else draw, bend=bend, ghost=ghost)
        if fx: release_fx(c, *fx, bh)
        if not loose: paste(c, FIST_C_IMG, FIST_C, fist_deg, draw)
    else:
        bowstring(c, top, bot, bend=bend, ghost=ghost)
        if fx: release_fx(c, *fx, bh)
        tube(c, BACK_ROOT, hand_end)
        if arrow: paste(c, ARROW_C_IMG, FIST_C, fist_deg, fist_to)
        paste(c, FIST_C_IMG, FIST_C, fist_deg, fist_to)
    f = (FEET[0] + PAD, FEET[1] + PAD)
    out = Image.new('RGBA', (V, V))
    if lying:
        s2 = place(c, 0, 1, 1); s2 = s2.crop(s2.getbbox()).rotate(90, expand=True, resample=Image.BICUBIC)
        out.alpha_composite(s2, (round(FOOT_X - s2.width / 2), FOOT_Y - s2.height)); return out
    at = (round(FOOT_X - f[0] * k + dx * k), round(FOOT_Y - f[1] * k + dy * k))
    out.alpha_composite(place(c, lean, sx, sy), at)
    if star is not None: stars(out, star)
    return out

frames = {}
frames['idle'] = [dict(sx=1 + 0.025 * s, sy=1 - 0.035 * s, rest=(0, 4 * s, 0), bh=(BOW_C[0], BOW_C[1] + 3 * s)) for s in (0, 0.5, 1, 0.5)]
walk = []
for i in range(8):
    p = i / 8 * 2 * math.pi
    # 발 앞뒤 F = 반시계 각(+면 발이 앞=오른쪽). 발이 앞으로 나가는 동안(dF>0)만 든다
    F = [-22 * math.sin(p + n * math.pi) for n in (0, 1)]
    up = [14 * max(0.0, -math.cos(p + n * math.pi)) for n in (0, 1)]
    walk.append(dict(legs_q=F, lift=up, dy=-10 * abs(math.sin(p)), lean=-2 * math.sin(p), sx=1 + 0.03 * abs(math.cos(p)), sy=1 - 0.04 * abs(math.cos(p)),
                     rest=(0, 6 * math.sin(p), 4 * math.sin(p)), ba=-3 * math.sin(p)))
frames['walk'] = walk
A = [dict(lean=3, dx=-2, sx=1.02, sy=0.985, rest=(10, 16, -8), bh=(646, 382), ba=3),                       # 0 화살 내리며 준비
     dict(lean=6, dx=-5, sx=1.04, sy=0.97, draw=(574, 376), bh=(662, 384), ba=2, fr=22),                          # 1 화살 걸기
     dict(lean=10, dx=-8, sx=1.07, sy=0.94, draw=(538, 376), bh=(684, 383), ba=3, flex=0.6, fr=26),                # 2 당기기
     dict(lean=12, dx=-10, sx=1.09, sy=0.92, draw=(516, 376), bh=(700, 382), ba=4, flex=1.0, fr=28),               # 3 끝까지 (버팀)
     dict(lean=-7, dx=16, sx=0.93, sy=1.07, eyes='angry', draw=(452, 352), loose=True, arrow=False, bh=(704, 380), ba=-2, bend=-16),   # 4 쏘기 = 피해
     dict(lean=-6, dx=14, sx=0.95, sy=1.05, eyes='angry', draw=(456, 362), loose=True, arrow=False, bh=(698, 381), ba=-1, bend=10, ghost=1.0),  # 5 멈칫
     dict(lean=4, dx=-4, sx=1.04, sy=0.97, rest=(18, 22, -12), bh=(652, 384), ba=2),                         # 6 탄성 복귀 (새 화살)
     dict(lean=-1, sx=0.99, sy=1.01, rest=(-3, -3, 2), bh=(638, 386))]                                       # 7
def nock_pt(prm, y=376.0):
    """그 자세에서 화살 높이(y)의 시위 자리 = 쏘는 이펙트 자리"""
    tp, bt = bow_pt(STR_T, prm.get('flex', 0), prm.get('bh', BOW_C), prm.get('ba', 0)), bow_pt(STR_B, prm.get('flex', 0), prm.get('bh', BOW_C), prm.get('ba', 0))
    u = (y - tp[1]) / (bt[1] - tp[1]); return (tp[0] + (bt[0] - tp[0]) * u, y)
A[4]['fx'] = (nock_pt(A[4]), 1.0)
A[5]['fx'] = (nock_pt(A[5]), 0.45)
frames['attack'] = A
frames['hit'] = [dict(lean=12, dx=-18, sx=1.1, sy=0.9, eyes='squeeze', rest=(-10, -14, 14), ba=12, bh=(632, 380)),
                 dict(lean=6, dx=-9, sx=1.04, sy=0.95, eyes='squeeze', rest=(-5, -7, 7), ba=6, bh=(636, 383))]
frames['dazed'] = [dict(lean=7 * math.sin(i * math.pi / 2), dx=6 * math.sin(i * math.pi / 2), eyes='swirl', star=i * math.pi / 2,
                        rest=(14, 40, -22 + 6 * math.sin(i * math.pi / 2)), ba=-14 - 5 * math.sin(i * math.pi / 2), bh=(630, 404)) for i in range(4)]
frames['corpse'] = [dict(eyes='x', lying=True)]

if __name__ == '__main__':
    import sys
    only = sys.argv[1:]
    for name, seq in frames.items():
        if only and name not in only: continue
        for i, prm in enumerate(seq):
            pose(**prm).save(os.path.join(OUT, f'{name}_{i}.png'))
    print('ok', 'arrow ang', round(ARW_ANG, 1), 'len', round(ARW_LEN))
