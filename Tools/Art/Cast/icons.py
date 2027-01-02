"""아이콘(UI.png)·날아가는 것(Units.png 투사체 줄)을 쫄병과 같은 펜으로 그린다.

굵기가 고른 검은 선에, 오른쪽 아래를 먹으로 눌러 칠한 거친 그늘. 번짐·반짝이 없음. 물건에는 얼굴이 없고, 웃긴 것은 우리 병사가 맡는다.
300 칸 좌표. 번호는 게임 그림판의 칸 번호 그대로.
  python icons.py 시안.png      # 한 장으로 보기
  python icons.py --game        # UI.png·Fx.png·Units.png 의 그 칸만 바꾸고 .dds 까지 (generate_art.py 도 install 을 부른다)
"""
import math, os, subprocess, sys
from multiprocessing import Pool
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import fx
from ranks import *
from kong_anim import star
import bolt_draw

sin, cos, pi = math.sin, math.cos, math.pi
W = 11                                    # 128 픽셀 칸에서 쫄병 선만큼 보이는 굵기
OR, YL, SOULC, PAPER, SKY, ROCK, ROCK2 = (232, 112, 44), (244, 200, 88), (196, 220, 176), (244, 236, 214), (150, 196, 232), (128, 118, 112), (92, 84, 82)
CLAY, LEAF, STRAWC, MEAT = (164, 92, 60), (84, 142, 76), (212, 178, 120), (206, 96, 84)
ring = lambda x, y, r, n=14, ry=None, a=0: [(x + r * cos(a + 2 * pi * i / n), y + (ry or r) * sin(a + 2 * pi * i / n)) for i in range(n)]


def L(p, *P, w=W * .72, c=INK, curve=True): p.line(P, w=w, color=c, curve=curve, wob=.3)
def band(p, P, w, c, curve=True): p.line(P, w=w + 2 * W, curve=curve, wob=0); p.line(P, w=w, color=c, curve=curve, wob=0)


def kong(p, x, y, k=.6, a=0., look=0, mouth="flat", pot=True, eye=True, col=WHITE):
    """쫄병 얼굴과 몸 (팔다리 없음). (x, y) = 몸 가운데"""
    o = p.push(a, 146, 180, x - 146, y - 180, k, k)
    p.shape([(92, 150), (110, 108), (152, 98), (190, 122), (202, 172), (188, 226), (146, 250), (104, 240), (86, 202)], col, w=W * .85)
    if eye:
        for ex in (138, 184): p.dot(ex + look, 170 + (3 if ex > 150 else 0), 9.5)
        if mouth == "flat": p.line([(150 + look, 200), (174 + look, 200)], w=6, wob=0)
        elif mouth == "o": p.dot(162 + look, 204, 9, INK, 12)
        elif mouth == "yell": p.shape([(148 + look, 192), (180 + look, 190), (176 + look, 218), (154 + look, 218)], INK, w=3, wob=0)
    if pot:
        q = p.push(-.12, 140, 120); p.shape([(72, 140), (80, 84), (112, 56), (152, 52), (188, 74), (202, 112), (206, 138), (140, 146)], POT, w=W * .85)
        p.line([(56, 143), (140, 149), (222, 140)], w=W); p.line([(126, 53), (128, 38), (150, 37), (153, 52)], w=W * .75); p.M = q
    p.M = o


# ---------------------------------------------------------------- 물건
def rock(p, x, y, r, c=ROCK):
    P = [(x + r * m * cos(a), y + r * m * sin(a)) for a, m in zip(np.linspace(0, 2 * pi, 9)[:-1], (1, .92, 1.04, .9, 1.02, .95, 1.03, .9))]
    p.shape(P, c, w=W, curve=False); L(p, (x - r * .45, y - r * .2), (x - r * .1, y - r * .38), (x + r * .1, y - r * .1)); L(p, (x + r * .15, y + r * .5), (x + r * .45, y + r * .35))


def comet(p, x, y, r):
    """왼쪽 아래로 떨어지는 돌: 붓으로 그은 뾰족한 꼬리"""
    f = lambda d, s: (x + (d * .707 + s * .707) * r, y + (-d * .707 + s * .707) * r)
    for g, k, c in ((.16, 1., INK), (0, 1., RED), (0, .66, YL), (0, .36, WHITE)): p.shape([f(d * (k if d > 0 else 1) + (g * 2.2 if d > 1 else 0), s * k * (1 + g)) for d, s in ((-.6, .98), (-.6, -.98), (2.5, -.92), (1.5, -.42), (3.5, -.08), (1.7, .30), (2.8, .80))], c, w=0, curve=False, wob=0)
    p.shape([f(d * 1.04, s * 1.04) for d, s in ((-1, .2), (-.8, -.6), (-.1, -1), (.7, -.7), (.95, .1), (.5, .8), (-.4, 1))], INK, w=0, curve=False, wob=0); p.shape([f(-.55, -.45), f(.05, -.62), f(.1, -.2), f(-.45, -.08)], ROCK, w=0, curve=False, wob=0); p.shape([f(.1, .3), f(.5, .2), f(.25, .6)], ROCK2, w=0, curve=False, wob=0)


def heart(p, x, y, k, c=RED): p.shape([(x + a * k, y + b * k) for a, b in ((0, -48), (34, -84), (80, -78), (102, -36), (88, 14), (44, 62), (0, 96), (-44, 62), (-90, 14), (-102, -36), (-80, -78), (-34, -84))], c, w=W)


def plus(p, x, y, r=34):
    t = r * .36; p.shape([(x - t, y - r), (x + t, y - r), (x + t, y - t), (x + r, y - t), (x + r, y + t), (x + t, y + t), (x + t, y + r), (x - t, y + r), (x - t, y + t), (x - r, y + t), (x - r, y - t), (x - t, y - t)], LEAF, w=W * .8, curve=False, wob=0)


def skull(p, c=BONE):
    p.shape([(46, 128), (62, 70), (112, 36), (172, 34), (230, 66), (252, 126), (236, 176), (208, 196), (206, 244), (150, 254), (96, 246), (94, 196), (62, 176)], c, w=W)
    p.dot(112, 138, 27, INK, 32); p.dot(192, 140, 24, INK, 30); p.shape([(152, 170), (143, 188), (163, 188)], INK, w=3, curve=False)
    for x in (124, 151, 178): L(p, (x, 220), (x, 248), curve=False)


def arrow(p, x, y, a, l=210, bone=False):
    o = p.push(a, 0, 0, x, y); h = l / 2
    band(p, [(-h, 0), (h - 26, 0)], 9, BONE if bone else WOOD, False)
    if bone: p.shape([(-h - 8, 0), (-h - 28, -22), (-h + 14, -24), (-h + 34, 0), (-h + 14, 24), (-h - 28, 22)], WHITE, w=W * .85)
    else:
        for e in (-1, 1): p.shape([(-h + 40, 0), (-h + 14, e * 30), (-h - 32, e * 36), (-h - 12, e * 4)], LEAF, w=W * .85)
    p.shape([(h + 18, 0), (h - 34, -28), (h - 24, 0), (h - 34, 28)], BONE if bone else STEEL, w=W * .85, curve=False); p.M = o


def bone(p, x, y, a, l=150, k=1.):
    o = p.push(a, 0, 0, x, y); h, t, r = l / 2, 15 * k, 27 * k
    p.shape([(-h, -t), (h, -t), (h + r * .3, -r * 1.5), (h + r * 1.5, -r * 1.2), (h + r * 1.1, 0), (h + r * 1.5, r * 1.2), (h + r * .3, r * 1.5), (h, t), (-h, t), (-h - r * .3, r * 1.5), (-h - r * 1.5, r * 1.2), (-h - r * 1.1, 0), (-h - r * 1.5, -r * 1.2), (-h - r * .3, -r * 1.5)], BONE, w=W); p.M = o


def horn(p, x, y, a=0., k=1.):
    """(x, y) = 부는 곳. 오른쪽으로 벌어진다"""
    o = p.push(a, 0, 0, x, y, k, k)
    p.shape([(0, -9), (70, -14), (120, -26), (158, -62), (178, -52), (178, 52), (158, 62), (120, 26), (70, 14), (0, 9)], GOLD, w=W); p.dot(174, 0, 17, INK, 56); L(p, (62, -14), (62, 14), curve=False); p.shape([(-12, -15), (4, -15), (4, 15), (-12, 15)], GOLD, w=W * .8, curve=False); p.M = o


def noise(p, x, y, r0=30, r1=62, c=INK):
    for a in (-.6, 0, .6): L(p, (x + r0 * cos(a), y + r0 * 1.3 * sin(a)), (x + r1 * cos(a), y + r1 * 1.3 * sin(a)), w=W, c=c, curve=False)


def spoonicon(p, x, y, a, c=STEEL):
    o = p.push(a, 0, 0, x, y); band(p, [(0, -20), (0, 120)], 13, c, False); p.shape(ring(0, -70, 40, 10, 54), c, w=W); L(p, (-16, -84), (-18, -66), (-10, -48)); p.M = o


def knifeicon(p, x, y, a):
    o = p.push(a, 0, 0, x, y); p.shape([(-20, 34), (-24, -96), (6, -128), (22, -84), (20, 34)], STEEL, w=W, curve=False); band(p, [(0, 50), (0, 112)], 16, WOOD, False); L(p, (-34, 40), (34, 40), w=W * 1.7, curve=False); p.M = o


def ladleicon(p, x=150, y=150, a=.6):
    o = p.push(a, 0, 0, x, y); band(p, [(0, 40), (0, -96), (16, -122), (36, -112)], 13, WOOD); p.shape([(-62, 40), (62, 40), (54, 86), (0, 112), (-54, 86)], WOOD, w=W); p.dot(0, 40, 66, INK, 21); p.dot(0, 40, 55, OR, 11); p.M = o


def potsoup(p, stir=True):
    if stir: band(p, [(180, 120), (232, 44)], 13, WOOD, False)
    p.shape([(52, 124), (44, 176), (70, 234), (150, 258), (230, 234), (256, 176), (248, 124)], DARK, w=W)
    for e in (-1, 1): L(p, (150 + e * 106, 148), (150 + e * 134, 150), (150 + e * 132, 180), (150 + e * 104, 182), w=W * 1.2)
    p.dot(150, 122, 114, INK, 37); p.dot(150, 122, 98, OR, 24)
    for x, y, r in ((112, 122, 9), (178, 128, 8), (146, 112, 6)): p.dot(x, y, r, YL, r * .6)


def jar(p, c, lid=None):
    p.shape([(96, 96), (62, 140), (62, 206), (100, 256), (200, 256), (238, 206), (238, 140), (204, 96)], c, w=W); p.shape([(84, 74), (216, 74), (210, 102), (90, 102)], c, w=W, curve=False)


def flame(p, x, y, k=1., c=OR, i=YL):
    p.shape([(x + a * k, y + b * k) for a, b in ((-62, -10), (-78, -66), (-50, -112), (-40, -78), (-20, -150), (10, -196), (22, -132), (48, -150), (50, -104), (80, -62), (64, -8), (0, 14))], c, w=W)
    p.shape([(x + a * k, y + b * k) for a, b in ((-28, -4), (-36, -44), (-8, -90), (8, -60), (30, -74), (34, -24), (22, 0))], i, w=0, wob=0)


def ghost(p, x=150, y=150, k=1.):
    o = p.push(0, 0, 0, x, y, k, k)
    p.shape([(-66, -20), (-50, -84), (4, -110), (56, -84), (70, -20), (66, 34), (84, 86), (46, 66), (32, 112), (0, 74), (-34, 110), (-44, 64), (-82, 82), (-66, 30)], SOULC, w=W)
    for ex in (-16, 32): p.dot(ex, -30, 11)
    p.line([(-4, 2), (22, 2)], w=8, wob=0); p.M = o


def lidround(p, x=150, y=150, r=100): p.dot(x, y, r + W * .5); p.dot(x, y, r - W * .5, POT); p.dot(x, y, r * .72); p.dot(x, y, r * .72 - W * .7, POT)


# ---------------------------------------------------------------- 아이콘
def coin(p): p.shape(ring(150, 150, 116, 16), GOLD, w=W); L(p, *ring(150, 150, 88, 16), ring(150, 150, 88, 16)[0], w=W * .7); p.shape([(120, 120), (180, 120), (180, 180), (120, 180)], ROCK2, w=W, curve=False)
def soul(p): ghost(p, 150, 156, 1.12)
def fight(p): knifeicon(p, 150, 150, .72); spoonicon(p, 146, 150, -.72)
def meteor(p): comet(p, 108, 196, 62)
def meteors(p): comet(p, 206, 226, 34); comet(p, 92, 168, 52)
def trumpet(p): kong(p, 82, 172, .74, -.1, 22, None); horn(p, 128, 184, -.16, .82); D_fist(p, 162, 192); noise(p, 262, 158, 12, 34)
def trumpetplus(p): kong(p, 82, 192, .70, -.1, 22, None); horn(p, 126, 202, -.16, .8); D_fist(p, 158, 210); plus(p, 226, 70, 40)
def D_fist(p, x, y): p.shape(ring(x, y, 14, 8), WHITE, w=W * .75, wob=0)
def whitestar(p): star(p, 150, 158, 128, 0, WHITE, W, 5, .5)
def brightstar(p): star(p, 150, 160, 104, 0, WHITE, W, 5, .5); [L(p, (150 + 112 * cos(a), 150 + 112 * sin(a)), (150 + 138 * cos(a), 150 + 138 * sin(a)), w=W, curve=False) for a in (-2.2, -.94, .3, pi / 2, 2.84)]


def quake(p):
    p.shape([(24, 214), (52, 108), (110, 82), (136, 128), (112, 164), (146, 236)], ROCK, w=W, curve=False); p.shape([(166, 238), (150, 176), (182, 134), (166, 92), (232, 76), (274, 196), (250, 232)], ROCK, w=W, curve=False)
    for x, y, r in ((146, 52, 14), (86, 44, 11), (208, 40, 12)): rockbit(p, x, y, r)
    L(p, (62, 140), (84, 152), (78, 180)); L(p, (222, 120), (212, 150), (236, 172))


def rockbit(p, x, y, r): p.shape([(x - r, y + r * .6), (x - r * .3, y - r), (x + r, y - r * .2), (x + r * .5, y + r)], ROCK, w=W * .8, curve=False)
def disc(p): p.shape(ring(150, 150, 134, 24), WHITE, w=W, wob=0)
def healheart(p): heart(p, 150, 152, 1.18); [band(p, [(150 - 40, 146 - 36 * e), (150 + 40, 146 + 36 * e)], 24, PAPER, False) for e in (1, -1)]; [p.dot(150 + x, 146 + y, 4) for x, y in ((-7, 0), (7, 0), (0, -7), (0, 7))]


def climb(p):
    kong(p, 198, 104, .80, .10, 10, "o"); p.shape([(40, 250), (40, 124), (66, 84), (106, 74), (146, 86), (170, 124), (170, 250)], ROCK, w=W); L(p, (104, 112), (104, 186), w=W * 1.1, curve=False); L(p, (78, 138), (130, 138), w=W * 1.1, curve=False)
    D_fist(p, 170, 128); p.line([(240, 150), (270, 122), (266, 74)], w=W * .8, wob=0); D_fist(p, 266, 68); p.shape([(18, 256), (54, 236), (110, 246), (176, 232), (238, 240), (282, 258), (150, 270)], CLAY, w=W)


def breath(p):
    heart(p, 122, 140, .98, (120, 200, 100))
    band(p, [(66, 196), (130, 180), (196, 190), (250, 176), (268, 140), (240, 116), (214, 136), (228, 154)], 15, WHITE); band(p, [(108, 246), (170, 232), (222, 244), (252, 232)], 13, WHITE)


def rage(p):
    for a in range(4): o = p.push(a * pi / 2 + .12, 150, 150); p.shape([(166, 30), (196, 38), (200, 84), (218, 104), (264, 106), (270, 136), (216, 140), (176, 124), (162, 84)], RED, w=W); p.M = o


def bombshape(p, x, y, r):
    L(p, (x + r * .5, y - r * .8), (x + r * .8, y - r * 1.35), (x + r * 1.25, y - r * 1.3), w=W); p.shape(ring(x, y, r, 12), DARK, w=W); p.dot(x - r * .35, y - r * .38, r * .2, WHITE, r * .15); star(p, x + r * 1.4, y - r * 1.35, r * .5, .2, YL, W * .7, 7, .5)


def bombarrow(p): arrow(p, 146, 166, -.72, 220); bombshape(p, 124, 130, 50)
def twoarrows(p): arrow(p, 142, 98, -.18, 200); arrow(p, 154, 198, -.18, 200)
def goldskull(p): skull(p, GOLD)
def soulburst(p): star(p, 150, 150, 142, .1, SOULC, W, 11, .66); ghost(p, 150, 158, .72)


def shock(p):
    for r in (128, 88): p.dot(142, 238, r + 5, INK, r * .3 + 5); p.dot(142, 238, r - 6, PAPER, r * .3 - 6)
    o = p.push(.62, 140, 180); band(p, [(140, 130), (140, -6)], 14, WOOD, False); p.shape([(74, 130), (206, 126), (210, 204), (72, 208)], STEEL, w=W, curve=False); p.M = o


def anvil(p): p.shape([(24, 112), (92, 96), (236, 96), (236, 142), (188, 158), (180, 196), (214, 226), (214, 252), (78, 252), (78, 226), (112, 196), (104, 158), (56, 146)], ROCK2, w=W, curve=False); plus(p, 226, 70, 42)
def spikes(p): [p.shape([(150 + 92 * cos(a - .17), 150 + 92 * sin(a - .17)), (150 + 138 * cos(a), 150 + 138 * sin(a)), (150 + 92 * cos(a + .17), 150 + 92 * sin(a + .17))], WHITE, w=W, curve=False, wob=0) for a in np.arange(8) * pi / 4 + .2]; lidround(p, r=92); p.dot(150, 150, 22); p.dot(150, 150, 12, STEEL)
def ironwill(p): p.shape([(48, 60), (150, 30), (252, 60), (246, 160), (206, 222), (150, 264), (94, 222), (54, 160)], POT, w=W); heart(p, 150, 142, .62)


def leech(p):
    p.shape([(150, 24), (196, 100), (226, 170), (206, 236), (150, 264), (94, 236), (74, 170), (104, 100)], RED, w=W)
    p.shape([(98, 164), (150, 154), (202, 164), (188, 204), (150, 214), (112, 204)], INK, w=W * .7); [p.shape([(x - 13, 163), (x + 13, 161), (x, 198)], WHITE, w=4, curve=False, wob=0) for x in (124, 176)]


def bigbone(p): bone(p, 150, 150, -.75, 150, 1.15)
def ladle1(p): ladleicon(p, 158, 146, .5)


def rice(p):
    p.shape([(74, 112), (44, 184), (56, 250), (150, 266), (244, 250), (256, 184), (226, 112)], STRAWC, w=W); p.shape([(70, 106), (92, 58), (150, 36), (208, 58), (232, 106), (150, 122)], WHITE, w=W)
    p.shape([(58, 100), (150, 120), (242, 100), (246, 124), (150, 146), (54, 124)], STRAWC, w=W * .9)
    for x, y in ((120, 74), (152, 60), (178, 80), (146, 92)): L(p, (x, y), (x + 9, y - 3), w=7, curve=False)
    for y in (180, 214): L(p, (72, y), (150, y + 12), (228, y), w=5)


def chilipowder(p): p.shape([(78, 88), (112, 44), (160, 30), (204, 54), (222, 88)], RED, w=W); jar(p, CLAY); chiliicon(p, 150, 172, .5, .1, RED)


def chiliicon(p, x, y, k, a, c):
    o = p.push(a, 0, 0, x, y, k, k); p.shape([(-40, -66), (0, -80), (42, -62), (46, 0), (20, 70), (-34, 112), (-70, 118), (-34, 66), (-34, 0)], c, w=W); p.shape([(-52, -56), (-28, -92), (0, -100), (32, -90), (52, -52), (24, -62), (2, -46), (-22, -62)], LEAF if c != LEAF else (70, 130, 62), w=W * .85); L(p, (0, -98), (10, -128), (30, -138), w=W * 1.2); p.M = o


def marrow(p): bone(p, 150, 160, -.6, 150, 1.25); p.shape([(56, 150), (92, 98), (162, 88), (216, 120), (218, 188), (160, 228), (86, 216)], MEAT, w=W); p.dot(140, 158, 42); p.dot(140, 158, 32, BONE); p.dot(140, 158, 15, MEAT)
def garlicicon(p): p.shape([(140, 26), (166, 32), (164, 74), (188, 104), (238, 142), (256, 200), (222, 252), (150, 264), (78, 252), (44, 200), (62, 142), (114, 104), (134, 70)], WHITE, w=W); L(p, (134, 104), (104, 160), (112, 244)); L(p, (166, 104), (196, 160), (188, 244)); [L(p, (x, 264), (x + (x - 150) * .3, 280), curve=False) for x in (132, 150, 168)]


def mill(p):
    o = p.push(.2, 150, 150); p.shape([(104, 270), (92, 214), (116, 164), (116, 118), (184, 118), (184, 164), (208, 214), (196, 270)], WOOD, w=W); p.shape([(108, 112), (102, 74), (150, 48), (198, 74), (192, 112)], WOOD, w=W); p.dot(150, 34, 16); p.dot(150, 34, 7, GOLD); L(p, (104, 216), (150, 226), (196, 216)); p.M = o
    for x, y in ((52, 236), (70, 262), (34, 264), (232, 262)): p.dot(x, y, 8)


def blood(p):
    for x, y in ((106, 114), (158, 96), (200, 120), (142, 134)): p.shape([(x - 30, y - 24), (x + 28, y - 28), (x + 32, y + 26), (x - 26, y + 28)], (150, 34, 40), w=W, curve=False)
    p.shape([(30, 140), (150, 158), (270, 140), (244, 214), (196, 252), (104, 252), (56, 214)], WHITE, w=W); [p.dot(x, y, 8, RED) for x, y in ((78, 184), (114, 194), (150, 198), (186, 194), (222, 184))]


def ginseng(p):
    for d in (-.34, .02, .36): o = p.push(d, 152, 84); p.shape([(130, 72), (112, 30), (152, 6), (190, 34), (172, 74)], LEAF, w=W * .9); p.M = o
    L(p, (152, 66), (152, 100), w=W * 1.4, curve=False)
    p.shape([(122, 104), (150, 92), (182, 104), (190, 144), (232, 176), (246, 212), (204, 192), (188, 188), (196, 230), (180, 278), (162, 232), (150, 208), (132, 240), (104, 280), (104, 230), (114, 186), (92, 190), (50, 206), (72, 168), (112, 140)], STRAWC, w=W); L(p, (136, 122), (160, 124)); L(p, (134, 148), (154, 150))


def goldbag(p): p.shape([(98, 108), (44, 176), (52, 244), (134, 266), (214, 244), (224, 178), (170, 108)], CLAY, w=W); p.shape([(94, 104), (72, 58), (112, 72), (136, 44), (158, 72), (200, 56), (176, 106)], CLAY, w=W); L(p, (92, 108), (134, 118), (178, 106), w=W * 1.5); p.dot(134, 188, 36); p.dot(134, 188, 25, GOLD); [star(p, x, y, r, .2, GOLD, W * .7, 4, .42) for x, y, r in ((244, 110, 28), (262, 238, 20), (232, 48, 16))]
def greenchili(p): chiliicon(p, 126, 152, .92, .42, LEAF); chiliicon(p, 204, 164, .84, .1, LEAF)


def scallion(p):
    o = p.push(.5, 150, 150, -4, 4, .9, .9)
    for d in (-24, 22, 0): p.shape([(150 + d * .5 - 16, 190), (150 + d - 22, 90), (150 + d * 1.7 - 16, 8), (150 + d * 1.7 + 12, 14), (150 + d + 20, 90), (150 + d * .5 + 16, 190)], LEAF, w=W * .9)
    p.shape([(118, 180), (182, 180), (190, 236), (150, 262), (110, 236)], WHITE, w=W); L(p, (116, 190), (150, 198), (184, 190), w=W * 1.4, c=RED); [L(p, (x, 260), (x + (x - 150) * .6, 288), curve=False) for x in (130, 150, 170)]; p.M = o


def flag(p): L(p, (92, 262), (86, 34), w=W * 2.1, curve=False); L(p, (92, 262), (86, 34), w=W * .7, c=WOOD, curve=False); p.shape([(92, 44), (150, 58), (212, 40), (262, 56), (242, 98), (266, 142), (208, 132), (150, 150), (94, 138)], RED, w=W); p.shape([(132, 86), (206, 84), (196, 122), (142, 124)], WHITE, w=W * .8); p.shape([(46, 268), (78, 246), (120, 250), (142, 268), (94, 276)], CLAY, w=W)
def oil(p): p.shape([(118, 112), (84, 144), (80, 262), (220, 262), (216, 144), (182, 112), (180, 74), (120, 74)], (214, 142, 50), w=W, curve=False); p.shape([(112, 34), (188, 34), (188, 74), (112, 74)], RED, w=W, curve=False); p.shape([(82, 166), (218, 166), (219, 226), (81, 226)], PAPER, w=W * .85, curve=False); p.shape([(150, 176), (164, 198), (150, 214), (136, 198)], (214, 142, 50), w=W * .6)
def doenjang(p): p.shape([(78, 88), (106, 48), (152, 34), (200, 52), (222, 88)], MEJU, w=W); jar(p, ROCK2); L(p, (76, 166), (150, 178), (224, 166)); L(p, (74, 190), (150, 202), (226, 190))


def acestar(p): p.shape([(92, 170), (128, 180), (112, 268), (92, 240), (62, 252)], RED, w=W, curve=False); p.shape([(208, 170), (172, 180), (188, 268), (208, 240), (238, 252)], RED, w=W, curve=False); star(p, 150, 130, 122, 0, GOLD, W * 1.25, 5, .50)

def bigbowlicon(p): bolt_draw.bigbowl(p)
def puddle(p): bolt_draw.puddle(p)
def inkblast(p, f):
    """그릇이 떨어진 자리의 먹 기둥 여섯 장 (Z-Image 그림, bolt_fx_parts.py). 바닥 = 높이 .8"""
    return f
def boxdash(p):
    """철가방이 오른쪽으로 내달린다"""
    for y, x0, x1 in ((118, 10, 62), (160, 2, 50), (204, 14, 60)): L(p, (x0, y), (x1, y), w=W, curve=False)
    o = p.push(-.10, 170, 170); p.line([(92, 140), (66, 140), (66, 192), (92, 192)], w=W * 1.9, curve=False, wob=0); p.shape([(88, 112), (118, 84), (292, 84), (264, 112)], WHITE, w=W, curve=False); p.shape([(264, 112), (292, 84), (292, 192), (264, 222)], ROCK, w=W, curve=False); p.shape([(88, 112), (264, 112), (264, 222), (88, 222)], STEEL, w=W, curve=False)
    p.dot(146, 166, 36); p.dot(146, 166, 27, GOLD); p.shape([(126, 168), (166, 168), (158, 184), (134, 184)], WHITE, w=W * .6); p.M = o
def dumplings(p):
    """냄비를 쓴 만두 둘"""
    for x, y, k in ((204, 166, .74), (116, 178, 1.)):
        o = p.push(0, 0, 0, x, y, k, k); p.shape([(-92, 46), (-84, 4), (-46, -34), (0, -48), (48, -34), (86, 6), (92, 48), (50, 74), (0, 80), (-52, 74)], WHITE, w=W)
        for q in (-58, -30, 0, 30, 58): L(p, (q, 76 - abs(q) * .12), (q * .86, 52), w=W * .7)
        p.dot(-4, 12, 9); p.dot(38, 14, 9); L(p, (6, 36), (30, 36), w=W * .6); p.shape([(-62, -18), (-54, -66), (-22, -92), (26, -92), (58, -64), (64, -18), (0, -10)], POT, w=W); L(p, (-82, -16), (0, -8), (84, -18), w=W); p.line([(-14, -92), (-12, -108), (14, -108), (16, -92)], w=W * .8, wob=0); p.M = o


ICONS = {0: (coin, "돈"), 1: (soul, "영혼"), 2: (fight, "공격"), 3: (skull, "해골"), 4: (meteor, "유성"), 5: (trumpet, "나팔"), 6: (whitestar, "별"), 7: (brightstar, "빛나는 별"), 16: (quake, "땅 내려찍기"), 17: (disc, "바탕"), 18: (healheart, "응급 처치"), 19: (climb, "다시 서기"),
         20: (breath, "숨결"), 21: (rage, "분노"), 22: (bombarrow, "폭발 화살"), 23: (twoarrows, "두 발 쏘기"), 24: (goldskull, "황금 해골"), 25: (soulburst, "영혼 폭발"), 26: (shock, "충격파"), 27: (anvil, "대장장이"), 28: (meteors, "유성 연쇄"), 29: (trumpetplus, "치유 함성"), 30: (spikes, "가시 방패"), 31: (ironwill, "철벽"), 32: (leech, "흡혈"),
         33: (bigbone, "뼈"), 34: (potsoup, "솥"), 35: (ladle1, "국자"), 36: (rice, "쌀"), 37: (chilipowder, "고춧가루"), 38: (marrow, "사골"), 39: (garlicicon, "마늘"), 40: (mill, "후추"), 41: (blood, "선지"), 42: (ginseng, "인삼"), 43: (goldbag, "금가루"), 44: (greenchili, "청양고추"), 45: (scallion, "대파"), 46: (acestar, "에이스"), 49: (flag, "깃발"), 58: (oil, "참기름"), 59: (doenjang, "된장"),
         50: (boxdash, "총알 배달"), 51: (bigbowlicon, "곱빼기 투하"), 52: (dumplings, "서비스 군만두")}


# 날아가는 것 (오른쪽이 앞)
def shot0(p): arrow(p, 146, 150, 0, 220)
def shot1(p): arrow(p, 152, 150, 0, 200, True)
def shot2(p): o = p.push(pi / 2, 150, 150); p.shape([(92, 126), (106, 74), (150, 52), (194, 74), (208, 126), (196, 166), (212, 212), (178, 200), (168, 268), (144, 208), (118, 240), (112, 196), (90, 206), (104, 166)], (196, 160, 236), w=W); p.M = o; p.dot(206, 134, 10); p.dot(206, 170, 10); p.dot(228, 152, 7, INK, 11)
def shot3(p): bombshape(p, 138, 172, 84)
def shot4(p): p.shape(ring(150, 150, 70, 12), RED, w=W); p.dot(126, 128, 14, WHITE, 10); [L(p, (20, y), (62, y), w=W, curve=False) for y in (118, 150, 182)]


SHOTS = [(shot0, "대파 화살"), (shot1, "뼈 화살"), (shot2, "강령술사 혼"), (shot3, "냄비 폭탄"), (shot4, "고추 탄")]


PLAIN = ("disc", "whitestar", "brightstar")      # 게임이 색을 입히는 것은 그늘 없이


def shade(a, d=46):
    """오른쪽 아래 그늘: 먹 붓으로 눌러 칠해 가장자리가 거칠다. 왼쪽 위에는 가는 빛"""
    on = (a[..., 3] > 0).astype(np.float32); near = cv2.GaussianBlur(np.roll(on, (-d, -d), (0, 1)), (0, 0), 10); far = cv2.GaussianBlur(np.roll(on, (-d * 2, -d * 2), (0, 1)), (0, 0), 14)
    grit = cv2.resize(fx.GRIT, a.shape[1::-1]) - .5; c = a[..., :3].astype(np.float32); paint = c.max(-1, keepdims=True) > 60
    k = np.where(near + grit * .5 < .5, .50, np.where(far + grit * 1.1 < .42, .78, 1.))[..., None]; a[..., :3] = np.where(paint, c * k * (1 - (1 - k) * np.array((0, .10, .12))), c).astype(np.uint8)


def render(job):
    fn, f, z = job
    if fn is inkblast: return bolt_draw.blastcell(f, z)
    p = Pen(7, w=W); (fn(p) if f is None else fn(p, f)); a = p.c
    if fn.__name__ not in PLAIN: shade(a)
    b = a.astype(np.float32); b[..., :3] *= b[..., 3:] / 255
    im = cv2.resize(b, (z, z), interpolation=cv2.INTER_AREA); im[..., :3] /= np.maximum(im[..., 3:], 1) / 255
    return Image.fromarray(im.clip(0, 255).round().astype(np.uint8), "RGBA")


# 게임 그림판: 파일 → (칸 크기, 줄당 칸, 줄 수, [(칸 번호, 그리는 함수, 장)]). 효과는 fx.py 가 그린다
SHOT_ROW = 24                             # UILayout ProjectileRow
GAME = {"UI.png": (128, 8, 8, [(i, f, None) for i, (f, _) in ICONS.items()]),
        "Fx.png": (256, 8, 10, fx.CELLS + [(16, ladle1, None), (70, bigbowlicon, None), (71, puddle, None)] + [(72 + k, inkblast, k) for k in range(6)]),
        "Units.png": (128, 32, 0, [(SHOT_ROW * 32 + i, f, None) for i, (f, _) in enumerate(SHOTS[:4])])}


def install(name, sheet):
    """그림판에서 자기 칸만 바꾼다"""
    z, cols, rows, cells = GAME[name]
    if sheet.height < rows * z: tall = Image.new("RGBA", (sheet.width, rows * z)); tall.paste(sheet, (0, 0)); sheet = tall
    for i, f, k in cells: sheet.paste(sys.modules[f.__module__].render((f, k, z)), (i % cols * z, i // cols * z))
    return sheet


if __name__ == "__main__" and sys.argv[1] == "--game":
    Image.MAX_IMAGE_PIXELS = None; art = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "Content", "YJJWave", "Art")
    for name in GAME: path = os.path.join(art, name); install(name, Image.open(path).convert("RGBA")).save(path)
    subprocess.check_call([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "compress_art.py")] + list(GAME))
elif __name__ == "__main__":
    Z = 118; groups = [("아이콘", [(f, None, n) for f, n in ICONS.values()]), ("날아가는 것", [(f, None, n) for f, n in SHOTS])]
    F = ImageFont.truetype("C:/Windows/Fonts/malgunbd.ttf", 15); G = ImageFont.truetype("C:/Windows/Fonts/malgunbd.ttf", 22)
    with Pool(12) as pool: pics = pool.map(render, [(f, i, Z) for _, g in groups for f, i, _ in g], 3)
    COL, cw, ch = 12, 132, 150; H_ = sum(44 + -(-len(g) // COL) * ch for k, (_, g) in enumerate(groups))
    o = Image.new("RGB", (COL * cw + 24, H_), (244, 236, 214)); d = ImageDraw.Draw(o); y, k = 0, 0
    for gi, (title, g) in enumerate(groups):
        n = -(-len(g) // COL); field = gi > 0
        if field: d.rectangle((0, y, o.width, y + 44 + n * ch), fill=(150, 185, 110))
        d.text((16, y + 10), title, font=G, fill=(30, 26, 22)); y += 44
        for i, (_, _, name) in enumerate(g):
            x, yy = 12 + i % COL * cw, y + i // COL * ch; o.paste(pics[k], (x + 7, yy), pics[k]); d.text((x + cw // 2, yy + Z + 5), name, font=F, fill=(30, 26, 22), anchor="ma"); k += 1
        y += n * ch
    o.save(sys.argv[1]); print(o.size)
