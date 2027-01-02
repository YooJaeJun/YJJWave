"""전투 효과(Fx.png)를 먹과 붓으로 그린다.

테두리 두른 스티커가 아니라: 까만 먹 연기는 점으로 부서지고, 타격은 얇고 고르지 않은 조각으로 튀고, 큰 공격은 땅이 갈라지며 빛이 솟는다.
색은 먹·흰색·국물 빨강에 노랑 조금. 좌표는 -1..1, 여섯 장짜리는 0..5 장.
  python fx.py 시안.png
  python fx.py --bake 20 21 22 23 30   # Fx.png 의 그 칸만 다시 굽는다 (칸 번호 = UILayout Fx…)
"""
import math, os, subprocess, sys
from multiprocessing import Pool
import cv2
import numpy as np
from PIL import Image

N = 768
INK, SMOKE, ASH, WHITE, HOT, RED, DEEP = (22, 18, 18), (66, 60, 60), (128, 120, 116), (255, 255, 252), (255, 226, 120), (222, 52, 34), (128, 20, 20)
Y, X = (np.mgrid[0:N, 0:N] + .5) / N * 2 - 1
sin, cos, pi = math.sin, math.cos, math.pi


def noise(seed, *freq):
    r = np.random.RandomState(seed); o = np.zeros((N, N), np.float32)
    for i, f in enumerate(freq): o += cv2.resize(r.rand(f + 3, f + 3).astype(np.float32), (N, N), interpolation=cv2.INTER_CUBIC) / 2 ** i
    return (o - o.min()) / (o.max() - o.min())


GRIT, LUMP = noise(3, 70, 150), noise(8, 9, 22, 50)


class Sheet:
    def __init__(s): s.c = np.zeros((N, N, 4), np.float32)
    def put(s, mask, color):
        m = np.clip(mask, 0, 1).astype(np.float32)[..., None]; s.c = np.dstack([np.asarray(color, np.float32) * np.ones((N, N, 3), np.float32) * m, m * 255]) + s.c * (1 - m)
    def poly(s, P, color, dry=0.):
        """dry: 마른 붓처럼 군데군데 비는 만큼"""
        m = np.zeros((N, N), np.uint8); cv2.fillPoly(m, [np.round((np.asarray(P) + 1) / 2 * N * 16).astype(np.int32)], 255, cv2.LINE_AA, 4); m = m / 255.
        s.put(m * (GRIT > dry) if dry else m, color)
    def image(s, z):
        im = cv2.resize(s.c, (z, z), interpolation=cv2.INTER_AREA); im[..., :3] /= np.maximum(im[..., 3:], 1) / 255
        return Image.fromarray(im.clip(0, 255).round().astype(np.uint8), "RGBA")


def shard(s, x, y, a, l, w, color, bend=0.):
    """한쪽이 뾰족한 조각. a 쪽을 향한다"""
    u, v = np.array((cos(a), sin(a))), np.array((-sin(a), cos(a))); o = np.array((x, y))
    s.poly([o + u * l + v * bend, o + v * w + u * l * .22, o - u * l * .30, o - v * w * .8 + u * l * .1], color)


def spikes(s, r, n, seed, inner, color, w=.10, sq=1., x=0., y=0.):
    """길이가 제각각인 가시. 별 모양이 되지 않게 각도도 흔든다"""
    q = np.random.RandomState(seed); P = []
    for i in range(n):
        a = 2 * pi * (i + q.uniform(-.32, .32)) / n; l = r * q.choice((.55, .72, 1.)) * q.uniform(.85, 1.)
        P += [(x + inner * cos(a - pi / n), y + inner * sq * sin(a - pi / n)), (x + l * cos(a), y + l * sq * sin(a))]
    s.poly(P, color)


def smoke(s, B, cut, seed=0, dark=INK, mid=SMOKE, light=ASH):
    """먹 연기 덩어리. cut 이 커지면 점으로 부서진다"""
    f = np.zeros((N, N), np.float32)
    for x, y, r in B: f = np.maximum(f, 1 - np.hypot(X - x, Y - y) / r)
    lump, grit = np.roll(LUMP, seed * 97, (0, 1)), np.roll(GRIT, seed * 61, (0, 1)); g = f * 1.25 + (lump - .5) * .55 + (grit - .5) * (.18 + cut * 1.5) + (np.roll(LUMP, 211, (0, 1)) - .5) * cut * 1.9
    on = (f > 0) * np.clip((g - .16 - cut) * 24, 0, 1); s.put(on, dark); up = np.roll(g, (int(N * .035), int(N * .02)), (0, 1))
    s.put(on * np.clip((up - .42 - cut + (grit - .5) * .7) * 14, 0, 1), mid); s.put(on * np.clip((up - .72 - cut + (grit - .5) * .9) * 14, 0, 1), light)


def specks(s, n, r0, r1, size, seed, colors, sq=1., x=0., y=0., drop=0.):
    q = np.random.RandomState(seed)
    for i in range(n):
        a, r = 2.4 * i + seed + q.uniform(-.4, .4), q.uniform(r0, r1); shard(s, x + r * cos(a), y + r * sq * sin(a) + drop * r * r, a + q.uniform(-.5, .5), size * q.uniform(.5, 1.3), size * q.uniform(.12, .3), colors[i % len(colors)])


# ---------------------------------------------------------------- 여섯 장
def dust(s, f):
    """땅을 찬 먹 먼지: 낮게 깔려 퍼지며 점으로 부서진다"""
    d, r, cut = ((.05, .20, 0), (.30, .30, .02), (.48, .34, .12), (.62, .34, .27), (.74, .33, .42), (.84, .32, .56))[f]
    smoke(s, [(x * d, .52 - h * d, r * k) for x, h, k in ((-1, .10, .8), (-.55, .42, 1.), (.02, .62, 1.12), (.58, .36, .95), (1, .06, .74), (-.2, .05, .9), (.3, .02, .8))], cut, 1)


def impact(s, f):
    """맞은 자리: 하얗게 번쩍, 다음 장에 벌써 조각이 되어 튄다"""
    if f == 0: spikes(s, .62, 9, 5, .20, INK); spikes(s, .54, 9, 5, .15, WHITE)
    elif f == 1:
        specks(s, 7, .5, .7, .30, 11, (INK, RED)); spikes(s, .98, 11, 5, .25, INK); spikes(s, .90, 11, 5, .19, HOT); spikes(s, .70, 11, 5, .15, WHITE)
    else:
        k = f - 2; r = .52 + .13 * k; specks(s, 13 - 2 * k, r * .75, r * 1.12, .34 - .075 * k, 21, (INK, WHITE, INK, RED, HOT)); specks(s, 14, r * .5, r * 1.1, .07 - .012 * k, 31, (INK, SMOKE))
        if f == 2: smoke(s, [(0, 0, .34), (.16, -.1, .24), (-.17, .06, .24)], .22, 2)


def slash(s, f):
    """붓을 휙 그은 자국: 앞날은 희고 꼬리는 마른 먹, 가운데 빨강 한 줄"""
    a0, a1, t = ((-1.55, -1.05, .10), (-1.65, .10, .26), (-1.55, .95, .34), (-.75, 1.25, .26), (.25, 1.38, .15), (.95, 1.42, .06))[f]; A = np.linspace(a0, a1, 40); u = np.linspace(0, 1, 40)
    def band(o, i, color, dry=0.):
        w = np.sin(pi * u ** 1.6) ** .7; R = lambda k: [(-.27 + (1.10 - t * k * v) * cos(a), (.96 - t * k * v) * sin(a)) for a, v in zip(A, w)]; s.poly(R(o) + R(i)[::-1], color, dry)
    band(-.16, 1.5, INK, .40); band(-.10, 1.06, INK); band(0, .92, WHITE); band(.60, .80, RED); band(.92, 1.25, INK, .5)
    if f > 1: specks(s, 9, .80, 1.0, .10, 40 + f, (INK, INK, RED), x=-.2)


def blast(s, f):
    """유성·폭탄: 흰 섬광 → 불덩이가 먹 연기에 먹힌다 → 연기만 부서진다"""
    B = [(.40 * cos(a) * k, .34 * sin(a) * k - .04, .36 * k2) for a, k, k2 in ((.3, 1, 1), (1.3, 1, .9), (2.4, 1.05, 1), (3.5, .95, 1.1), (4.5, 1.1, 1), (5.5, 1, 1.05), (0, 0, 1.5))]; grow = (.5, .9, 1.12, 1.26, 1.36, 1.44)[f]; B = [(x * grow, y * grow, r * min(grow, 1.2)) for x, y, r in B]
    if f == 0: spikes(s, .92, 13, 9, .34, INK); spikes(s, .86, 13, 9, .29, WHITE); return
    if f < 4: specks(s, 18 - 3 * f, .62 + .08 * f, .80 + .07 * f, .24 - .035 * f, 51, (INK, RED, INK, HOT))
    smoke(s, B, (0, 0, .03, .14, .30, .46)[f], 3)
    if f == 1: spikes(s, .80, 13, 9, .34, RED); spikes(s, .66, 13, 9, .28, HOT); spikes(s, .50, 13, 9, .22, WHITE)
    if f == 2: smoke(s, [(.05, .02, .46), (-.26, .1, .26), (.26, -.14, .26)], .10, 5, RED, HOT, WHITE)
    if f == 3: smoke(s, [(.02, .10, .34), (.2, -.05, .2)], .26, 5, DEEP, RED, RED)


def pillar(s, f):
    """궁극기: 땅이 갈라지고 그 틈에서 들쭉날쭉한 빛이 솟는다. 바닥은 y=.6"""
    q = np.random.RandomState(4); h, w = ((1.54, 1.04), (1.48, 1.), (1.30, .86), (.92, .60), (.5, .30), (.2, .12))[f]; g = .60
    for i in range(11):                      # 갈라진 틈
        a = 2 * pi * (i + q.uniform(-.3, .3)) / 11; L = min(1., .55 + .2 * f) * q.uniform(.7, 1.); m = (L * .5 * cos(a) + .04 * sin(a), g + L * .17 * sin(a) + q.uniform(-.03, .03)); s.poly([(0, g - .03), (m[0], m[1] - .03), (L * .97 * cos(a), g + L * .33 * sin(a)), (m[0], m[1] + .025), (0, g + .03)], INK)
    def light(k, kh, color):
        P = [(-.62 * w * k, g + .03)]; r = np.random.RandomState(14)
        for i in range(13):
            x = -.60 + 1.2 * i / 12; e = 1 - (abs(x) / .66) ** 1.7; P += [((x - .04) * w * k, g - h * kh * e * r.uniform(.28, .5)), ((x + r.uniform(-.03, .03)) * w * k, g - h * kh * e * r.uniform(.66, 1.04))]
        s.poly(P + [(.62 * w * k, g + .03), (0, g + .12)], color)
    light(1.1, 1.05, INK); light(1., 1., RED); light(.78, .93, HOT); light(.56, .86, WHITE)
    if f: specks(s, 16 - 2 * f, .5 + .06 * f, .72 + .07 * f, .17 - .02 * f, 61, (INK, WHITE, INK, RED), y=.05)
    smoke(s, [(x * (.5 + .055 * f), g + .06 - abs(y) * .06 * f - .05 * y, .13 + .07 * y) for x, y in ((-1, 0), (-.7, .8), (.55, .2), (.86, 1), (1.05, .1), (-.3, .1), (.12, 0))], (.05, .06, .1, .2, .34, .5)[f], 6)


def fire(s, f):
    """땅에서 타는 불 (네 장이 돈다): 혀마다 따로 널름거리고, 밑동은 숯 더미와 그을음에 묻힌다. 바닥은 y=.62"""
    t, g = 2 * pi * f / 4, .62; T = ((-.42, .50, .15, 0.), (-.22, .92, .19, 2.1), (.04, 1.30, .23, 4.0), (.27, .84, .19, 1.0), (.46, .46, .14, 3.1))
    smoke(s, [(x, g + .06, r) for x, r in ((-.66, .20), (-.3, .26), (.1, .28), (.45, .26), (.74, .18))], .20, 4, (40, 28, 26), (52, 34, 30), (52, 34, 30))
    for o, k, c in ((.030, 1., INK), (0, 1., RED), (0, .64, HOT), (-.01, .34, WHITE)):
        for x, h, w, p in T:
            h = h * (1 + .16 * sin(t + p)); v = np.linspace(0, 1, 26); m = x + (.13 * np.sin(4.4 * v - t + p) + .05 * sin(t + p)) * v ** 1.2 * (.4 + h * .7) * k ** .5; e = (w * k + o) * (1 - v) ** .75 * (1 + .42 * np.sin(v * 5.4 + .3)); y = g + .05 - (h * k + 2.2 * o) * v
            s.poly(list(zip(m - e, y)) + list(zip(m + e, y))[::-1], c)
    for x, h, p in ((-.16, 1.06, 0), (.20, 1.22, 2), (.02, 1.42, 3)):      # 떨어져 나가는 불씨
        k = (f + p) % 4 / 3; r = .075 * (1 - k * .7); y = g - h + .22 - .22 * k; x += .05 * sin(t + p)
        for o, c in ((.022, INK), (0, RED), (-.03, HOT)):
            if r + o > .012: shard(s, x, y, -pi / 2 + .5 * sin(t + p), (r + o) * 1.9, (r + o) * .6, c)
    smoke(s, [(x, g + .05 + .03 * d, .105 + .04 * d) for x, d in ((-.60, .2), (-.40, 1), (-.16, .5), (.08, 1.3), (.33, .7), (.55, 1.1), (.70, 0))], .04, 6)
    for x, y, r in ((-.37, .02, .05), (.10, .05, .06), (.52, .03, .05)):      # 벌겋게 단 숯
        s.poly([(x - r, g + y), (x - r * .2, g + y - r * .55), (x + r, g + y - r * .1), (x + r * .3, g + y + r * .5)], RED); s.poly([(x - r * .5, g + y), (x, g + y - r * .3), (x + r * .6, g + y)], HOT)


def focus(s, f):
    """진급: 사방에서 몸으로 모여드는 만화 집중선. 가운데는 비워 둔다"""
    q = np.random.RandomState(20 + min(f, 2)); n, near, far, w = ((26, .74, .98, .016), (44, .40, .99, .026), (40, .46, .99, .022), (30, .60, .99, .016), (22, .74, .98, .011), (14, .86, .98, .007))[f]
    for i in range(n):
        a = 2 * pi * (i + q.uniform(-.4, .4)) / n; r0, r1 = near * q.uniform(.92, 1.3), far * q.uniform(.86, 1.); c = (INK, INK, WHITE, INK, RED)[i % 5]; k = w * q.uniform(.5, 1.5)
        if r1 - r0 > .03: u, v = np.array((cos(a), sin(a))), np.array((-sin(a), cos(a))); s.poly([u * r0, u * (r0 * .3 + r1 * .7) + v * k, u * r1, u * (r0 * .3 + r1 * .7) - v * k], c)


# ---------------------------------------------------------------- 한 장
def soot(s): smoke(s, [(x, y, r) for x, y, r in ((0, 0, .5), (-.45, .06, .34), (.46, -.04, .36), (-.2, -.2, .3), (.2, .2, .3))], .10, 7, (52, 42, 38), (40, 32, 30), (34, 28, 26)); specks(s, 16, .62, .95, .10, 71, ((52, 42, 38),), sq=.55)
def ring(s):
    """붓으로 한 번에 돌린 고리: 굵기가 흔들리고 끝이 갈라진다"""
    r, a = np.hypot(X, Y), np.arctan2(Y, X); u = ((a + 2.2) % (2 * pi)) / (2 * pi); w = (.012 + .040 * np.sin(pi * u) ** .6) * (1 + .18 * np.sin(9 * a)); hair = np.interp((r - .93) / .05 * 6 + 1.5 * np.sin(3 * a), np.arange(-12, 13), np.random.RandomState(2).rand(25))
    s.put(np.clip((w - np.abs(r - .93)) * N / 2, 0, 1) * (hair + .75 * np.sin(pi * u) > .52), WHITE)
def fall(s):
    """유성: 머리가 오른쪽. 까만 돌과 붓으로 그은 꼬리"""
    for y0, w, l, c, d in ((0, .30, 1.42, INK, .35), (0, .24, 1.30, RED, 0), (.02, .15, 1.0, HOT, 0), (.02, .07, .7, WHITE, 0)): s.poly([(.62, y0 - w), (.62, y0 + w), (.1, y0 + w * .82), (.62 - l * .8, y0 + w * .5), (.62 - l * .62, y0 + w * .16), (.62 - l, y0 + .02), (.62 - l * .6, y0 - w * .24), (.62 - l * .86, y0 - w * .6), (.1, y0 - w * .86)], c, d)
    spikes(s, .34, 9, 3, .27, INK, x=.62); s.poly([(.52, -.17), (.72, -.19), (.66, -.06), (.50, -.05)], ASH); s.poly([(.74, .02), (.80, .10), (.68, .15)], SMOKE)
def crack(s): pillar(s, 5)
def embers(s):
    """불바다 밑에 깔리는 달아오른 땅: 까맣게 탄 자리에 벌건 금 (게임이 납작하게 눌러 깐다)"""
    smoke(s, [(0, 0, .62), (-.46, .10, .44), (.46, -.08, .46), (-.14, -.42, .40), (.20, .44, .42), (-.40, -.34, .34), (.44, .36, .34)], .06, 7, (40, 28, 26), (52, 34, 30), (64, 40, 34)); q = np.random.RandomState(12)
    for i in range(9):
        a = 2 * pi * (i + q.uniform(-.3, .3)) / 9; L = q.uniform(.46, .80); P = [np.zeros(2)]
        for k in range(4): a += q.uniform(-.55, .55); P.append(P[-1] + L / 4 * np.array((cos(a), sin(a))))
        for w, c in ((.040, DEEP), (.026, RED), (.011, HOT)):
            E = [w * (1 - k / 4.) + .002 for k in range(5)]; D = [P[min(k + 1, 4)] - P[max(k - 1, 0)] for k in range(5)]; V = [np.array((-d[1], d[0])) / max(np.hypot(*d), 1e-6) for d in D]; s.poly([p + v * e for p, v, e in zip(P, V, E)] + [p - v * e for p, v, e in zip(P, V, E)][::-1], c)
def bone(s):
    for k, c in ((.05, INK), (0, (240, 234, 218))):
        s.poly([(-.6, -.07 - k), (.6, -.07 - k), (.6, .07 + k), (-.6, .07 + k)], c)
        for x in (-.64, .64):
            for y in (-.1, .1): s.put(np.clip((.13 + k - np.hypot(X - x, Y - y)) * N / 2, 0, 1), c)
def steam(s): smoke(s, [(-.34, .22, .40), (.02, -.06, .50), (.34, .20, .40), (.12, -.38, .30)], .10, 2, (236, 232, 226), (248, 246, 242), WHITE)
def rays(s):
    """전설 카드 뒤로 퍼지는 빛줄기 (게임이 등급 색을 입힌다)"""
    q = np.random.RandomState(9)
    for i in range(13): a, h, l = 2 * pi * (i + q.uniform(-.25, .25)) / 13, q.uniform(.05, .13), q.uniform(.78, .98); s.poly([(0, 0), (l * cos(a - h), l * sin(a - h)), (l * cos(a + h), l * sin(a + h))], WHITE)
def splash(s):
    """날아가는 국물 덩어리"""
    q = np.random.RandomState(6); A = np.linspace(0, 2 * pi, 60)[:-1]; R = .44 + .07 * np.sin(3 * A + 1) + .05 * np.sin(7 * A)
    for k, c in ((1.10, INK), (1., (196, 50, 24)), (.66, (240, 120, 44))): s.poly([(r * k * cos(a), r * k * sin(a)) for a, r in zip(A, R)], c)
    for i in range(9): a, r = q.uniform(0, 2 * pi), q.uniform(.6, .9); d = q.uniform(.04, .1); [s.put(np.clip((d + k - np.hypot(X - r * cos(a), Y - r * sin(a))) * N / 2, 0, 1), c) for k, c in ((.03, INK), (0, (196, 50, 24)))]
    s.poly([(-.2, -.22), (.02, -.28), (-.08, -.18)], WHITE)


ONE = {5: soot, 7: ring, 8: fall, 10: crack, 13: bone, 14: steam, 15: rays, 19: splash, 30: embers}
MOVE = {24: dust, 32: impact, 40: slash, 48: blast, 56: pillar, 64: focus}
STILL = {6: (dust, 2), 9: (blast, 1), 17: (slash, 2), 18: (impact, 1)}
CELLS = [(c, f, None) for c, f in ONE.items()] + [(c, f, i) for c, (f, i) in STILL.items()] + [(c + i, f, i) for c, f in MOVE.items() for i in range(6)] + [(20 + i, fire, i) for i in range(4)]


def render(job):
    f, i, z = job; s = Sheet(); f(s) if i is None else f(s, i); return s.image(z)


def bake(cells):
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "Content", "YJJWave", "Art", "Fx.png"); sheet = Image.open(path).convert("RGBA"); z = sheet.width // 8
    with Pool(6) as p: made = p.map(render, [(f, i, z) for c, f, i in CELLS if c in cells])
    for c, im in zip([c for c, _, _ in CELLS if c in cells], made): sheet.paste(im, (c % 8 * z, c // 8 * z))
    sheet.save(path); subprocess.check_call([sys.executable, os.path.join(os.path.dirname(path), "..", "..", "..", "Tools", "Art", "compress_art.py"), "Fx.png"])


if __name__ == "__main__":
    if sys.argv[1] == "--bake":
        bake(set(map(int, sys.argv[2:]))); sys.exit()
    Z = 200; jobs = [(f, i, Z) for f in MOVE.values() for i in range(6)] + [(f, None, Z) for f in ONE.values()]
    with Pool(6) as p: P = p.map(render, jobs)
    o = Image.new("RGB", (Z * 9, Z * 6), (150, 178, 104))
    for k, im in enumerate(P[:36]): o.paste(im, (k % 6 * Z, k // 6 * Z), im)
    for k, im in enumerate(P[36:]): o.paste(im, ((6 + k % 3) * Z, k // 3 * Z), im)
    o.save(sys.argv[1])
