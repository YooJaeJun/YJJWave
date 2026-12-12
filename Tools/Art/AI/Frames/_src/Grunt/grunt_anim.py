"""쫄병(손그림 원본 A) 애니 전부를 코드 변형으로 (Docs/Specs/13_Art_Audio.md 2-1, 기본 유닛 = 통짜 그림 + 코드).
다리 둘만 파츠로 떼어 번갈아 걷게 하고, 몽둥이·뚜껑은 몸과 함께 기울인다.
숨쉬기 4 · 걷기 8 · 공격 8(예비 → 타격: 몽둥이 끝 궤적 트레일 + 쾅 이펙트 → 멈칫 → 탄성 복귀) · 맞기 2 · 기절 4 · 시체 1.
결과: frames/ (640 칸, 발 가운데 FOOT_X·바닥 FOOT_Y)"""
import math, os
import numpy as np
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'frames'); os.makedirs(OUT, exist_ok=True)
V, CHAR_H, FOOT_X, FOOT_Y = 640, 330, 330, 600
SS, PAD = 4, 420
INK = (20, 16, 18, 255)
t = Image.open(os.path.join(HERE, 'tone.png')).convert('RGBA'); W, H = t.size
k = CHAR_H / H
a = np.asarray(t).copy()
BODY_C = tuple(int(v) for v in a[400, 330][:3]) + (255,)
EYES = (((372, 260), 19), ((485, 259), 15))
BROWS = ((360, 386, 200, 223), (462, 485, 202, 223))
LEG_TOP = 558
LEGS = (((240, 300), (272, 554)), ((400, 460), (430, 554)))     # x 구간, 엉덩이(돌리는 점)
FEET = (351.0, 604.0)
yy, xx = np.mgrid[0:H, 0:W]
legs, body = [], a.copy()
for (x0, x1), hip in LEGS:
    m = (xx >= x0) & (xx <= x1) & (yy >= LEG_TOP)
    leg = np.zeros_like(a); leg[m] = a[m]
    # 다리 위를 20px 늘려 몸 밑에 숨긴다 (돌려도 틈이 안 보이게)
    for dy in range(1, 21): leg[LEG_TOP - dy, x0:x1 + 1] = a[LEG_TOP, x0:x1 + 1] * (a[LEG_TOP, x0:x1 + 1, 3:4] > 0)
    legs.append((Image.fromarray(leg, 'RGBA'), hip)); body[m, 3] = 0
# 몽둥이 팔 파츠 (몽둥이·주먹·팔): 몽둥이 축 띠 + 손·팔 다각형. 떼어 낸 자리 가장자리는 먹선으로 다시 두른다
from PIL import ImageFilter
SHOULDER = (206.0, 336.0)
CLUB_HALF = 19     # 몽둥이 반폭 (먹선 포함). 더 넓으면 투구·몸이 같이 떨어져 나간다
_ax0, _ax1 = np.array([7.0, 48.0]), np.array([170.0, 335.0])
_d = _ax1 - _ax0; _u = np.clip(((xx - _ax0[0]) * _d[0] + (yy - _ax0[1]) * _d[1]) / (_d @ _d), 0, 1)
_dist = np.hypot(xx - (_ax0[0] + _u * _d[0]), yy - (_ax0[1] + _u * _d[1]))
_poly = Image.new('L', (W, H)); ImageDraw.Draw(_poly).polygon([(118, 266), (182, 268), (214, 304), (209, 352), (168, 352), (116, 330)], fill=255)
_lum = 0.3 * a[..., 0] + 0.59 * a[..., 1] + 0.11 * a[..., 2]
_dark = _lum < 90
_brown = (a[..., 0].astype(int) - a[..., 2] > 40) & (a[..., 0] > a[..., 1])
club_m = ((_dist <= CLUB_HALF) | ((_dist <= CLUB_HALF + 9) & (_dark | _brown)) | (np.asarray(_poly) > 0)) & (a[..., 3] > 0) & ~((xx > 232) & (yy < 330))
CLUB_IMG = np.zeros_like(a); CLUB_IMG[club_m] = a[club_m]; CLUB_IMG = Image.fromarray(CLUB_IMG, 'RGBA')
body[club_m, 3] = 0
_edge = np.asarray(Image.fromarray((club_m * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(9))) > 0
_edge = np.asarray(Image.fromarray((club_m * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5))) > 0
_fix = _edge & (body[..., 3] > 0) & ~club_m & (_dist <= CLUB_HALF + 16) & (yy < 262)
body[_fix, :3] = INK[:3]
body = Image.fromarray(body, 'RGBA')
_al = a[..., 3] > 128
_cy, _cx = np.nonzero(_al[:150, :120]); _i = np.argmin(_cx + _cy)
CLUB_TIP = (float(_cx[_i]), float(_cy[_i]))
HAND = (152.0, 298.0)
CLUB_BASE = (CLUB_TIP[0] + (HAND[0] - CLUB_TIP[0]) * 0.45, CLUB_TIP[1] + (HAND[1] - CLUB_TIP[1]) * 0.45)

def layer():
    big = Image.new('RGBA', ((W + 2 * PAD) * SS, (H + 2 * PAD) * SS))
    return big, ImageDraw.Draw(big), (lambda p: ((p[0] + PAD) * SS, (p[1] + PAD) * SS))

def down(c, big): c.alpha_composite(big.resize(c.size, Image.LANCZOS))

def face(c, kind):
    if kind is None: return
    big, d, P = layer()
    if kind in ('angry',):
        for x0, x1, y0, y1 in BROWS: d.rectangle([P((x0 - 3, y0 - 3)), P((x1 + 3, y1 + 3))], fill=BODY_C)
        d.line([P((350, 206)), P((392, 228))], fill=INK, width=round(8 * SS))
        d.line([P((500, 208)), P((466, 228))], fill=INK, width=round(7 * SS))
    else:
        for (x, y), r in EYES: d.ellipse([P((x - r - 3, y - r - 3)), P((x + r + 3, y + r + 3))], fill=BODY_C)
        for ((x, y), r), s in zip(EYES, (1, -1)):
            w = round(6 * SS)
            if kind == 'squeeze':
                d.line([P((x - r * s, y - r * 0.8)), P((x + r * 0.7 * s, y)), P((x - r * s, y + r * 0.8))], fill=INK, width=w, joint='curve')
            elif kind == 'swirl':
                pts = [P((x + math.cos(q) * q * r / 12.5, y + math.sin(q) * q * r / 12.5)) for q in np.linspace(0, 4 * math.pi, 48)]
                d.line(pts, fill=INK, width=round(4.5 * SS), joint='curve')
            elif kind == 'x':
                d.line([P((x - r, y - r)), P((x + r, y + r))], fill=INK, width=w); d.line([P((x - r, y + r)), P((x + r, y - r))], fill=INK, width=w)
    down(c, big)

def rot(pt, c, deg):
    q = math.radians(deg); x, y = pt[0] - c[0], pt[1] - c[1]
    return (c[0] + x * math.cos(q) + y * math.sin(q), c[1] - x * math.sin(q) + y * math.cos(q))

def to640(pt, prm):
    pt = rot(pt, SHOULDER, prm.get('club', 0)) if prm.get('on_club') else pt
    """원화 좌표 점 → 그 자세의 640 칸 좌표 (pose 와 같은 변형 순서: 발 기준 늘이기 → 기울이기 → 앞뒤·위아래)"""
    f = (FEET[0] + PAD, FEET[1] + PAD); x, y = pt[0] + PAD, pt[1] + PAD
    x, y = f[0] + (x - f[0]) * prm.get('sx', 1), f[1] + (y - f[1]) * prm.get('sy', 1)
    x, y = rot((x, y), f, prm.get('lean', 0))
    return (FOOT_X + (x - f[0] + prm.get('dx', 0)) * k, FOOT_Y + (y - f[1] + prm.get('dy', 0)) * k)

def lerp(p, q, u):
    keys = (('lean', 0), ('dx', 0), ('dy', 0), ('sx', 1), ('sy', 1), ('club', 0))
    return {kk: p.get(kk, dv) + (q.get(kk, dv) - p.get(kk, dv)) * u for kk, dv in keys}

def trail(img, frm, to, strength, tail=0.0):
    """몽둥이 끝이 지나간 궤적: 몽둥이 쪽이 넓고 꼬리가 가늘다"""
    big = Image.new('RGBA', (V * SS, V * SS)); d = ImageDraw.Draw(big); o, i = [], []
    for u in np.linspace(tail, 1, 36):
        prm = lerp(frm, to, u); prm['on_club'] = True; tp, bp = to640(CLUB_TIP, prm), to640(CLUB_BASE, prm)
        w = 0.7 * ((u - tail) / max(1 - tail, 1e-3)) ** 0.8
        o.append((tp[0] * SS, tp[1] * SS)); i.append(((tp[0] + (bp[0] - tp[0]) * w) * SS, (tp[1] + (bp[1] - tp[1]) * w) * SS))
    d.polygon(o + i[::-1], fill=(250, 244, 228, round(205 * strength)), outline=(20, 16, 18, round(255 * strength)), width=round(2.2 * SS))
    img.alpha_composite(big.resize(img.size, Image.LANCZOS))

def burst(img, at, r, strength):
    """쾅: 뾰족한 노란 별 + 흰 속 (먹 테두리)"""
    big = Image.new('RGBA', (V * SS, V * SS)); d = ImageDraw.Draw(big)
    for rr, col in ((r, (255, 206, 64)), (r * 0.55, (255, 252, 236))):
        pts = [((at[0] + (rr if j % 2 == 0 else rr * 0.5) * math.cos(j * math.pi / 8 + 0.2)) * SS,
                (at[1] + (rr if j % 2 == 0 else rr * 0.5) * math.sin(j * math.pi / 8 + 0.2)) * SS) for j in range(16)]
        d.polygon(pts, fill=col + (round(255 * strength),), outline=(20, 16, 18, round(255 * strength)), width=round(2.5 * SS))
    img.alpha_composite(big.resize(img.size, Image.LANCZOS))

def stars(img, phase):
    big = Image.new('RGBA', (V * SS, V * SS)); d = ImageDraw.Draw(big)
    cx, cy = to640((400, 10), {})
    for n in range(3):
        q = phase + n * 2 * math.pi / 3; x, y = cx + 70 * math.cos(q), cy + 16 * math.sin(q); rr = 15 + 3 * math.sin(q)
        pts = [((x + (rr if j % 2 == 0 else rr * 0.45) * math.cos(math.pi / 2 + j * math.pi / 5)) * SS,
                (y - (rr if j % 2 == 0 else rr * 0.45) * math.sin(math.pi / 2 + j * math.pi / 5)) * SS) for j in range(10)]
        d.polygon(pts, fill=(255, 214, 70, 255), outline=INK, width=round(2.5 * SS))
    img.alpha_composite(big.resize(img.size, Image.LANCZOS))

def place(c, lean, sx, sy):
    f = (FEET[0] + PAD, FEET[1] + PAD)
    if sx != 1 or sy != 1:
        s2 = c.resize((round(c.width * sx), round(c.height * sy)), Image.LANCZOS)
        c2 = Image.new('RGBA', c.size); c2.alpha_composite(s2, (round(f[0] - f[0] * sx), round(f[1] - f[1] * sy))); c = c2
    if lean: c = c.rotate(lean, resample=Image.BICUBIC, center=f)
    return c.resize((round(c.width * k), round(c.height * k)), Image.LANCZOS)

def pose(lean=0.0, dx=0.0, dy=0.0, sx=1.0, sy=1.0, eyes=None, legs_q=(0, 0), lift=(0, 0), fx=None, star=None, lying=False, club=0.0):
    c = Image.new('RGBA', (W + 2 * PAD, H + 2 * PAD))
    for (leg, hip), q, up in zip(legs, legs_q, lift):
        L = Image.new('RGBA', c.size); L.alpha_composite(leg, (PAD, PAD))
        L = L.rotate(q, resample=Image.BICUBIC, center=(hip[0] + PAD, hip[1] + PAD), translate=(0, -up)); c.alpha_composite(L)
    c.alpha_composite(body, (PAD, PAD)); face(c, eyes)
    C = Image.new('RGBA', c.size); C.alpha_composite(CLUB_IMG, (PAD, PAD))
    if club: C = C.rotate(club, resample=Image.BICUBIC, center=(SHOULDER[0] + PAD, SHOULDER[1] + PAD))
    f = (FEET[0] + PAD, FEET[1] + PAD)
    at = (round(FOOT_X - f[0] * k + dx * k), round(FOOT_Y - f[1] * k + dy * k))
    out = Image.new('RGBA', (V, V))
    if lying:
        c.alpha_composite(C); s2 = place(c, 0, 1, 1); s2 = s2.crop(s2.getbbox()).rotate(90, expand=True, resample=Image.BICUBIC)
        out.alpha_composite(s2, (round(FOOT_X - s2.width / 2), FOOT_Y - s2.height)); return out
    out.alpha_composite(place(c, lean, sx, sy), at)
    if fx and 'trail' in fx: trail(out, *fx['trail'])
    out.alpha_composite(place(C, lean, sx, sy), at)
    if fx and 'burst' in fx: burst(out, *fx['burst'])
    if star is not None: stars(out, star)
    return out

frames = {}
frames['idle'] = [dict(sx=1 + 0.025 * s, sy=1 - 0.035 * s) for s in (0, 0.5, 1, 0.5)]
walk = []
for i in range(8):
    p = i / 8 * 2 * math.pi
    # 발 앞뒤 F = 반시계 각(+면 발이 앞=오른쪽). 발이 앞으로 나가는 동안(dF>0)만 든다
    F = [-22 * math.sin(p + n * math.pi) for n in (0, 1)]
    up = [14 * max(0.0, -math.cos(p + n * math.pi)) for n in (0, 1)]
    walk.append(dict(club=4 * math.sin(p), legs_q=F, lift=up, dy=-10 * abs(math.sin(p)), lean=-2 * math.sin(p), sx=1 + 0.03 * abs(math.cos(p)), sy=1 - 0.04 * abs(math.cos(p))))
frames['walk'] = walk
A = [dict(),
     dict(lean=7, dx=-4, sx=1.04, sy=0.97, club=6),
     dict(lean=14, dx=-10, sx=1.09, sy=0.93, eyes='angry', club=12),
     dict(lean=16, dx=-12, sx=1.11, sy=0.91, eyes='angry', club=14),
     dict(lean=-20, dx=30, sx=0.92, sy=1.08, eyes='angry', club=-116),
     dict(lean=-22, dx=32, sx=0.95, sy=1.04, eyes='angry', club=-119),
     dict(lean=4, dx=8, sx=1.04, sy=0.97, club=-14),
     dict(lean=-1, club=2)]
A[4]['fx'] = dict(trail=(A[3], A[4], 1.0), burst=(to640(CLUB_TIP, dict(A[4], on_club=True)), 46, 1.0))
A[5]['fx'] = dict(trail=(A[3], A[5], 0.7, 0.45), burst=(to640(CLUB_TIP, dict(A[5], on_club=True)), 30, 0.6))
frames['attack'] = A
frames['hit'] = [dict(lean=12, dx=-18, sx=1.1, sy=0.9, eyes='squeeze', club=18), dict(lean=6, dx=-9, sx=1.04, sy=0.95, eyes='squeeze', club=9)]
frames['dazed'] = [dict(lean=7 * math.sin(i * math.pi / 2), dx=6 * math.sin(i * math.pi / 2), eyes='swirl', star=i * math.pi / 2, club=40 + 6 * math.sin(i * math.pi / 2)) for i in range(4)]
frames['corpse'] = [dict(eyes='x', lying=True)]
for name, seq in frames.items():
    for i, prm in enumerate(seq):
        pose(**prm).save(os.path.join(OUT, f'{name}_{i}.png'))
print('ok tip', CLUB_TIP)
