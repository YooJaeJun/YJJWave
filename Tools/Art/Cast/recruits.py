"""아직 게임에 없는 병사 열둘의 동작 시안: 베테랑급 열(ranks.py 의 정지 그림)과 쫄병 만두·멸치.

puppet.py 의 인형에 모자(따로 튀는 조각)·망토(천)·던지기·대포를 더했다. 굽기(bake.py)는 이 파일을 모른다 → 그림판은 그대로.
좌표는 정지 그림의 300 칸 좌표. 때리는 장은 쫄병과 같은 16번째.
"""
import math
import cv2, numpy as np
import draw as D
import drawn
import brawl
import kong_anim as K
import puppet as U
from drawn import *
from cast import stick
from puppet import GROUND, LINE, Puppet, key

sin, cos, pi, HIT = math.sin, math.cos, math.pi, K.HITAT
SOUPS = (236, 132, 58)
FAR = 1.           # 던지고 쏘는 것이 날아가는 거리 배율 (시안 1, 게임은 코앞의 적과 싸우므로 bake.py 가 줄인다)


def eyes(x, y, gap, r=7.5): return [(x - gap / 2, y, r), (x + gap / 2, y + 3, r)]


# ---------------------------------------------------------------- 몸과 모자
def scar(p):
    """포인트: 붙인 콧수염 한쪽이 떨어져 달랑거린다"""
    beanhead(p)
    p.dot(182, 166, 7.5); p.line([(118, 160), (132, 182)], w=5.5, curve=False, wob=0); p.line([(116, 176), (130, 166)], w=5.5, curve=False, wob=0)
    p.line([(140, 212), (152, 209), (163, 213)], w=6.5, wob=0)
    p.shape([(158, 192), (170, 184), (188, 188), (206, 198), (190, 203), (172, 203)], (120, 84, 56), w=6)
    p.shape([(158, 190), (164, 202), (156, 222), (141, 238), (139, 220), (146, 202)], (120, 84, 56), w=6)


def scar_hat(p):
    p.push(-.12, 140, 120); lid(p); p.line([(126, 53), (128, 38), (150, 37), (153, 52)], w=8)
    p.shape([(74, 112), (140, 122), (204, 112), (207, 130), (140, 140), (72, 132)], RED); p.line([(160, 74), (172, 86), (166, 98)], w=6)


def meju(p):
    """포인트: 새끼줄에 너무 꽉 묶여 얼굴이 가운데로 몰리고 볼이 삐져나온다"""
    meju_knot(p)
    p.shape([(76, 100), (112, 90), (148, 98), (186, 90), (220, 100), (232, 150), (218, 196), (230, 226), (214, 246), (148, 250), (82, 246), (66, 226), (78, 196), (64, 150)], MEJU)
    for x in (108, 190): p.line([(x, 94), (x + (149 - x) * .16, 168), (x, 247)], w=22, wob=0); p.line([(x, 94), (x + (149 - x) * .16, 168), (x, 247)], w=9, color=STRAW, wob=0)
    p.line([(76, 200), (148, 212), (222, 200)], w=22, wob=0); p.line([(76, 200), (148, 212), (222, 200)], w=9, color=STRAW, wob=0)
    for x, y, r in ((84, 126, 6), (212, 172, 5), (120, 232, 5)): p.dot(x, y, r, CREAM)
    p.dot(138, 146, 8); p.dot(163, 147, 8); p.line([(143, 176), (148, 168), (153, 175), (158, 168)], w=6.5, wob=0)


def meju_knot(p):
    q = [(98, 96), (116, 52), (148, 34), (180, 52), (200, 96)]; p.line(q, w=20, wob=0); p.line(q, w=8, color=STRAW, wob=0)
    p.shape([(128, 40), (108, 22), (128, 10), (148, 26), (168, 10), (190, 22), (168, 42), (148, 36)], STRAW)


def king(p):
    """포인트: 투구가 콩알만 해서 정수리에 겨우 얹혀 있다 (턱끈)"""
    p.shape([(76, 150), (92, 86), (146, 58), (200, 90), (216, 160), (200, 228), (148, 252), (92, 238), (72, 200)])
    p.line([(112, 68), (98, 140), (118, 200), (150, 214), (184, 200), (204, 140), (186, 68)], w=5.5, wob=0)
    face(p, 151, 148, 40, r=8)


def king_hat(p):
    p.push(.16, 146, 60)
    p.shape([(146, 8), (136, -16), (112, -34), (86, -26), (100, -12), (122, -2), (136, 14)], RED)
    p.shape([(110, 58), (114, 32), (134, 16), (156, 16), (176, 32), (182, 58), (146, 62)], POT); p.line([(98, 60), (146, 65), (194, 60)], w=10); p.line([(136, 16), (138, 6), (154, 6), (156, 16)], w=7.5)


def garlic(p):
    """포인트: 왕관이 너무 커서 눈까지 흘러내렸다. 뛰면 들썩이며 눈이 나온다"""
    p.shape([(146, -22), (162, -10), (160, 28), (174, 66), (212, 102), (232, 160), (216, 220), (148, 250), (80, 222), (62, 162), (82, 104), (120, 66), (134, 28), (130, -10)])
    p.line([(130, 40), (116, 80)], w=6.5); p.line([(163, 40), (180, 82)], w=6.5); p.line([(96, 190), (100, 216)], w=6)
    p.dot(146, 168, 8); p.dot(200, 172, 8); p.line([(166, 200), (178, 203), (192, 199)], w=7, wob=0)


def garlic_hat(p):
    p.push(.20, 150, 120)
    p.shape([(66, 142), (52, 66), (92, 104), (112, 44), (146, 98), (182, 42), (204, 102), (246, 62), (234, 142), (150, 158)], GOLD, curve=False); p.dot(150, 126, 9, RED)


def mushroom(p):
    """포인트: 갓이 눈을 다 덮어 앞이 안 보인다. 통통 튈 때만 눈이 드러난다"""
    p.shape([(98, 112), (90, 180), (94, 230), (146, 252), (200, 230), (204, 180), (196, 112), (146, 104)])
    p.dot(140, 146, 8); p.dot(186, 149, 8); p.dot(164, 186, 9.5); p.dot(164, 186, 3.5, WHITE)
    p.line([(112, 214), (128, 220)], w=5.5, wob=0)


def mushroom_hat(p):
    p.push(.05, 150, 100)
    p.shape([(118, 40), (112, 16), (92, -2), (108, -28), (138, -30), (152, -42), (178, -30), (202, -24), (204, 0), (184, 16), (180, 40)])
    p.shape([(34, 146), (46, 84), (92, 44), (150, 32), (208, 44), (250, 84), (262, 146), (208, 160), (150, 164), (88, 160)], SHROOM)
    for a, b in (((112, 72), (142, 94)), ((142, 70), (114, 96)), ((186, 66), (212, 86)), ((212, 64), (188, 90)), ((74, 98), (86, 112)), ((236, 98), (226, 112))): p.line([a, b], w=9, color=CREAM, curve=False, wob=0)


def egg(p):
    """포인트: 껍데기를 다 못 깨서, 깨진 구멍으로 한쪽 눈만 빼꼼"""
    p.shape([(88, 150), (102, 92), (146, 62), (190, 92), (206, 150), (212, 200), (194, 240), (148, 252), (102, 240), (82, 200)])
    p.dot(138, 150, 8); p.dot(184, 152, 8); p.line([(148, 214), (160, 209), (172, 214)], w=7, wob=0)


def egg_hat(p):
    p.shape([(100, 72), (92, 30), (66, 12), (78, -22), (112, -22), (134, -44), (166, -36), (188, -20), (220, -14), (222, 16), (198, 34), (194, 72), (146, 60)])
    p.shape([(118, 2), (128, -10), (150, -14), (172, -6), (174, 10), (150, 20), (126, 16)], CORN, w=6)
    p.push(-.06, 146, 120)
    p.shape([(76, 188), (82, 124), (104, 76), (146, 50), (190, 76), (212, 126), (218, 186), (196, 172), (178, 196), (156, 174), (134, 198), (112, 174), (94, 196)], EGG, curve=False)
    p.shape([(158, 132), (174, 118), (190, 126), (206, 122), (208, 146), (196, 164), (180, 158), (166, 164), (162, 148)], WHITE, curve=False, w=6); p.dot(186, 142, 8)
    p.line([(158, 132), (146, 120), (150, 106)], w=5, curve=False, wob=0)


def potato(p):
    """포인트: 제가 든 폭탄이 무서워 눈을 치뜨고 식은땀을 흘린다"""
    p.shape([(70, 184), (82, 132), (122, 108), (172, 102), (214, 124), (232, 174), (222, 226), (168, 252), (108, 248), (76, 224)], TAN)
    p.shape([(76, 134), (148, 122), (220, 128), (227, 146), (150, 142), (73, 154)], RED)
    for x in (142, 194): p.dot(x, 176, 21); p.dot(x, 176, 14.5, WHITE); p.dot(x + 1, 167, 6)
    p.line([(148, 216), (157, 209), (167, 216), (177, 209), (187, 215)], w=6.5, wob=0)
    p.shape([(98, 176), (106, 192), (98, 202), (89, 192)], (176, 214, 236), w=5.5)
    for x, y in ((104, 226), (212, 214)): p.line([(x - 4, y), (x + 4, y + 2)], w=5.5, wob=0)


def onion(p):
    """포인트: 제 매운 기에 늘 한쪽 눈물이 그렁그렁"""
    p.shape([(150, 70), (166, 96), (210, 122), (232, 172), (216, 226), (150, 252), (84, 226), (68, 172), (88, 122), (134, 96)], (222, 150, 92))
    p.line([(130, 104), (104, 140), (98, 186)], w=6); p.line([(170, 104), (202, 134)], w=6)
    p.dot(136, 166, 8); p.dot(190, 170, 8); p.line([(122, 148), (142, 142)], w=6, wob=0); p.line([(182, 145), (202, 154)], w=6, wob=0)
    p.line([(150, 206), (160, 199), (172, 206)], w=7, wob=0)
    p.shape([(196, 176), (212, 200), (208, 218), (194, 220), (185, 208), (187, 192)], (176, 214, 236), w=6)


def chili(p):
    """포인트: 매운 걸 입에 물고 한쪽 볼이 빵빵하다"""
    p.shape([(102, 88), (146, 66), (194, 82), (214, 124), (236, 142), (238, 170), (216, 186), (200, 206), (178, 236), (130, 258), (80, 256), (46, 232), (40, 214), (66, 226), (98, 216), (112, 180), (104, 132)], RED)
    p.dot(146, 128, 8); p.dot(194, 128, 8); p.line([(200, 148), (194, 162), (202, 176)], w=6, wob=0); p.dot(170, 158, 8)


def chili_hat(p):
    p.shape([(134, 58), (130, 30), (108, 8), (124, -4), (152, 22), (160, 56)], GREEN)
    p.shape([(94, 98), (106, 66), (146, 54), (190, 62), (208, 92), (184, 88), (172, 106), (150, 90), (128, 108), (116, 90)], GREEN)


def corn(p):
    """포인트: 앞니가 하나 빠졌다"""
    p.shape([(100, 232), (88, 170), (92, 104), (112, 56), (146, 30), (178, 56), (200, 104), (204, 170), (192, 232), (146, 250)], CORN)
    for y in (66, 90): p.line([(104 if y > 70 else 116, y), (146, y + 5), (190 if y > 70 else 178, y)], w=4.5)
    for x in (128, 146, 164): p.line([(x, 48), (x + (x - 146) * .25, 98)], w=4.5, wob=0)
    p.line([(146, 32), (138, 8), (120, -4)], w=6); p.line([(148, 32), (152, 4), (146, -14)], w=6); p.line([(152, 34), (166, 10), (182, 4)], w=6)
    p.dot(134, 124, 8); p.dot(184, 127, 8)
    p.shape([(128, 146), (160, 151), (194, 147), (188, 168), (160, 174), (134, 167)], INK, w=5)
    p.shape([(134, 148), (150, 150), (149, 163), (137, 161)], WHITE, curve=False, w=3); p.shape([(170, 151), (187, 149), (183, 162), (171, 164)], WHITE, curve=False, w=3)


def dumpling(p):
    """포인트: 만두피 앞머리가 흘러내려 한쪽 눈을 반쯤 덮는다. 김이 새면 들썩인다"""
    p.shape([(66, 206), (76, 154), (112, 118), (130, 88), (150, 74), (168, 88), (184, 116), (222, 152), (234, 206), (214, 242), (150, 252), (86, 242)])
    p.line([(138, 94), (128, 116), (108, 134)], w=6.5)
    p.dot(148, 184, 8.5); p.dot(204, 186, 8.5); p.line([(168, 209), (178, 206), (189, 209)], w=7, wob=0)


def dumpling_hat(p):
    p.shape([(144, 78), (152, 66), (166, 80), (186, 106), (220, 136), (234, 168), (226, 184), (200, 181), (178, 170), (164, 142), (150, 106)]); p.line([(166, 104), (180, 132), (200, 152)], w=6, wob=0)


def anchovy(p):
    """포인트: 눈은 왕방울인데 초점이 없고 입을 헤 벌렸다"""
    p.shape([(112, 216), (98, 150), (106, 84), (140, 32), (178, 36), (208, 70), (210, 92), (184, 104), (206, 122), (192, 138), (182, 170), (166, 222), (138, 236)])
    p.shape([(112, 214), (99, 150), (107, 86), (140, 36), (124, 96), (120, 160), (136, 232)], (176, 190, 204), w=6.5)
    p.dot(160, 80, 29); p.dot(160, 80, 21.5, WHITE); p.dot(152, 72, 7)
    p.line([(142, 128), (151, 140), (145, 154)], w=6)


# ---------------------------------------------------------------- 손에 든 것
def spoon(p):
    p.line([(262, 262), (262, 60)], w=19, curve=False, wob=.2); p.line([(262, 262), (262, 60)], w=7, color=GOLD, curve=False, wob=0)
    p.shape([(262, 70), (236, 44), (230, 2), (246, -34), (264, -42), (284, -32), (298, 2), (290, 46)], GOLD); p.line([(250, -8), (246, 16), (252, 34)], w=6)


def cleaver(p):
    p.shape([(232, 190), (231, 238), (249, 238), (248, 190)], WOOD, curve=False); p.shape([(222, 192), (218, 84), (262, 76), (272, 100), (270, 192)], STEEL, curve=False); p.dot(256, 96, 6)


def knife(p):
    p.shape([(249, 196), (248, 238), (266, 238), (266, 196)], WOOD, curve=False); p.shape([(246, 196), (238, 30), (262, -26), (276, 40), (272, 196)], STEEL, curve=False); p.line([(262, 10), (264, 176)], w=5, curve=False)


def ladle(p):
    p.line([(264, 262), (264, 96)], w=18, curve=False, wob=.3); p.line([(264, 262), (264, 96)], w=6, color=STEEL, curve=False, wob=0)
    p.shape([(232, 62), (264, 68), (296, 60), (292, 88), (266, 104), (238, 90)], STEEL); p.dot(264, 62, 30, INK, 10); p.dot(264, 62, 24, SOUP, 5.5)


def pan(p):
    p.line([(262, 250), (262, 118)], w=20, curve=False, wob=.2); p.line([(262, 250), (262, 150)], w=8, color=WOOD, curve=False, wob=0)
    p.dot(262, 66, 54); p.dot(262, 66, 46, DARK); p.dot(262, 66, 34, INK)


def friedegg(p):
    p.shape([(262 + r * cos(a), 66 + r * .9 * sin(a)) for a, r in zip(np.linspace(0, 2 * pi, 9)[:-1], (32, 27, 33, 28, 31, 26, 34, 28))], WHITE, w=6, wob=0); p.dot(265, 64, 13, INK); p.dot(265, 64, 9, CORN)


def bomb(p):
    p.shape([(82, 8), (96, -32), (150, -46), (206, -32), (220, 8), (202, 52), (150, 68), (98, 52)], DARK); p.line([(84, -8), (150, 4), (218, -8)], w=7)
    p.dot(118, -20, 8, (150, 156, 163), 5); p.line([(150, -46), (156, -62), (174, -64)], w=7)


def souppot(p, full=True):
    p.shape([(78, -8), (84, -44), (216, -44), (222, -8), (212, 46), (88, 46)], STEEL, curve=False); p.line([(70, -10), (230, -10)], w=12, curve=False)
    if full:
        p.shape([(92, -46), (98, -74), (126, -84), (146, -72), (170, -86), (200, -72), (210, -46)], SOUP); p.dot(122, -62, 6, CREAM); p.dot(176, -64, 6, CREAM)


def emptypot(p): souppot(p, False)


def cannon(p):
    p.shape([(66, 186), (44, 188), (34, 206), (44, 226), (66, 228)], STEEL); p.shape([(66, 180), (238, 180), (238, 232), (66, 232)], WOOD, curve=False)
    for x in (100, 204): p.line([(x, 182), (x, 230)], w=6, curve=False)
    p.shape([(238, 176), (296, 162), (300, 250), (238, 236)], WOOD, curve=False); p.dot(298, 206, 13, INK, 42)
    p.line([(50, 188), (48, 162), (30, 158)], w=7, curve=False); p.dot(28, 158, 8)


def popper(p):
    p.shape([(56, 180), (214, 180), (214, 233), (56, 233)], WOOD, curve=False); p.line([(118, 186), (118, 228)], w=6, curve=False)
    p.shape([(212, 176), (286, 166), (286, 248), (212, 238)], STEEL, curve=False); p.dot(286, 207, 11, INK, 41)


def crank(p): p.line([(44, 207), (24, 180)], w=8, curve=False); p.dot(22, 176, 10); p.dot(44, 207, 14)
def rolling(p): stick(p, 150, 262, 110)
def skewer(p): stick(p, 150, 262, 70)


CLOTH = [(0, 0), (-34, 14), (-66, 50), (-88, 86), (-52, 78), (-24, 88), (6, 64)]
at = lambda x, y, P: [(x + a, y + b) for a, b in P]
# 몸, 모자, 무기(쥐는 칸), 키, 가운데, 반 너비, 어깨, 눈, 모자 밑동, 공격, 천 조각 [(점들, 색)]
CASTING = {
    "Scar": dict(seed=4, body=scar, hat=scar_hat, tool=nail_tool, grip=(150, 200), h=108, cx=146, w=58, sh=192, eyes=[(182, 166, 7.5)], neck=146, style="butt",
                 cloth=[([(80, 118), (50, 108), (30, 112), (44, 122), (28, 138), (58, 140), (80, 134)], RED)]),
    "Meju": dict(seed=6, body=meju, tool=spoon, grip=(262, 198), h=122, cx=148, w=76, sh=192, eyes=[(138, 146, 8), (163, 147, 8)], hole=(148, 70), style="topple", cloth=[(at(86, 160, CLOTH), RED)]),
    "King": dict(seed=21, body=king, hat=king_hat, tool=cleaver, grip=(240, 214), h=124, cx=146, w=68, sh=196, eyes=eyes(151, 148, 40, 8), neck=62, style="roll",
                 cloth=[([(108, 178), (72, 190), (40, 226), (18, 262), (54, 254), (82, 264), (112, 236)], RED)]),
    "Garlic": dict(seed=41, body=garlic, hat=garlic_hat, tool=knife, grip=(257, 214), h=124, cx=148, w=80, sh=196, eyes=[(200, 172, 8)], neck=140, style="stab", cloth=[(at(96, 172, CLOTH), RED)]),
    "Mushroom": dict(seed=23, body=mushroom, hat=mushroom_hat, tool=ladle, grip=(264, 204), h=122, cx=147, w=56, sh=202, eyes=[(140, 146, 8), (186, 149, 8)], neck=150, style="scoop"),
    "Egg": dict(seed=43, body=egg, hat=egg_hat, tool=pan, grip=(262, 200), h=122, cx=147, w=62, sh=196, eyes=[(138, 150, 8), (184, 152, 8)], neck=180, style="serve"),
    "Potato": dict(seed=25, body=potato, hold=bomb, hub=(150, 6), h=80, cx=150, w=80, sh=194, eyes=[(142, 176, 21), (194, 176, 21)], scared=True, style="lob",
                   cloth=[([(84, 146), (52, 130), (34, 140), (48, 150), (30, 164), (60, 166), (84, 160)], RED)]),
    "Onion": dict(seed=45, body=onion, hold=souppot, hub=(150, 0), h=88, cx=150, w=80, sh=194, eyes=[(136, 166, 8), (190, 170, 8)], style="pour"),
    "Chili": dict(seed=27, body=chili, hat=chili_hat, hold=cannon, hub=(170, 206), h=112, cx=150, w=54, sh=196, eyes=[(146, 128, 8), (194, 128, 8)], neck=98, style="gun"),
    "Corn": dict(seed=47, body=corn, hold=popper, hub=(170, 207), h=112, cx=146, w=56, sh=200, eyes=[(134, 124, 8), (184, 127, 8)], style="burst",
                 cloth=[([(150, 248), (96, 240), (62, 196), (54, 126), (74, 150), (100, 186), (140, 210)], GREEN)]),
    "Dumpling": dict(seed=5, body=dumpling, hat=dumpling_hat, neck=120, cling=.25, tool=rolling, grip=(150, 206), h=60, cx=150, w=76, sh=204, eyes=[(148, 184, 8.5), (204, 186, 8.5)], style="flop"),
    "Anchovy": dict(seed=14, body=anchovy, tool=skewer, grip=(150, 196), h=72, cx=146, w=38, sh=166, eyes=[(160, 80, 29)], style="dart",
                    cloth=[([(124, 214), (84, 232), (62, 258), (98, 254), (136, 234)], (176, 190, 204))]),
}
KOR = {"Scar": "흉터 고참", "Meju": "메주", "King": "왕콩", "Garlic": "통마늘", "Mushroom": "표고버섯", "Egg": "달걀", "Potato": "감자", "Onion": "양파", "Chili": "고추", "Corn": "옥수수", "Dumpling": "만두", "Anchovy": "멸치"}


def crop(fn, seed=1):
    """조각 그림 → (흰 바탕 RGB, 왼쪽 위 픽셀)"""
    old, D.S = D.S, SCALE
    p = pen(seed); fn(p); a = flat(p); D.S = old
    on = np.where((a < 250).any(2))
    y0, x0 = max(0, on[0].min() - 2), max(0, on[1].min() - 2)
    return np.ascontiguousarray(a[y0:on[0].max() + 3, x0:on[1].max() + 3]), (x0, y0)


for n, c in CASTING.items():
    drawn.PARTS[n] = (c["seed"], c["body"], c.get("hat"), c.get("tool"))
    whole = drawn.part(n, "whole"); ys = np.where((whole < 250).any(2))[0]
    m = dict(h=c["h"], cx=drawn.px(c["cx"], 0)[0], sh=drawn.px(0, c["sh"])[1], w=c["w"] * SCALE, eyes=[(*drawn.px(x, y), round(r * SCALE)) for x, y, r in c["eyes"]], back=c["w"] + 4)
    if "neck" in c: m["neck"] = drawn.px(0, c["neck"])[1]
    if "tool" in c:
        t, (x0, y0) = crop(c["tool"])
        m["tool"] = (t.shape[0] * c["h"] / U.UNIT / (ys.max() - ys.min()), (drawn.px(0, c["grip"][1])[1] - y0) / t.shape[0])
    if "cling" in c: m["cling"] = c["cling"]
    if "hold" in c: m["attack"] = "bow"           # 두 손으로 든 것은 아래 shoot 가 그린다
    U.DRAWN[n] = U.CAST[n] = m


class Recruit(Puppet):
    def __init__(self, name):
        super().__init__(name)
        self.c, self.props = CASTING[name], {}
        self.q = self.k * SCALE                    # 300 칸 한 칸이 몇 단위
        self.S, self.size = 1, 1700; self.ox, self.oy = self.size * .42, self.size * .62      # 날아가는 것까지 담는다
        if "hole" in self.c:                       # 손잡이 안쪽은 뚫려 있다
            x, y = drawn.px(*self.c["hole"]); m = np.zeros((self.body.shape[0] + 2, self.body.shape[1] + 2), np.uint8)
            cv2.floodFill(np.ascontiguousarray(self.body[..., :3]), m, (x + self.pad, y + self.pad), 0, (60,) * 3, (60,) * 3, 4 | cv2.FLOODFILL_MASK_ONLY | cv2.FLOODFILL_FIXED_RANGE | (255 << 8))
            self.body[cv2.dilate(m[1:-1, 1:-1], np.ones((3, 3), np.uint8)) > 0] = 0

    def P(self, x, y):
        a, b = drawn.px(x, y)
        return self.ux(a), self.uy(b)

    def skin(self, which, eye, spin):
        """모자는 표정이 없고, 눈은 몸에 있다"""
        if which == "head":
            if "hat" not in self.face:
                pm = self.head.astype(np.float32); pm[..., :3] *= pm[..., 3:] / 255; self.face["hat"] = pm
            return self.face["hat"]
        neck = self.m.pop("neck", None)
        try:
            if eye == "spin" and (which, eye, spin) not in self.face:                 # 뱅글뱅글 눈은 쫄병만 하게 크게
                a = super().skin(which, "dot", 0).copy()
                for x, y, r_ in self.m["eyes"]:
                    x, y = x + self.pad, y + self.pad; tint = np.median(a[y + r_ + 8:y + r_ + 26, x - r_:x + r_ // 2, :3].reshape(-1, 3), axis=0)
                    cv2.circle(a, (x, y), int(max(r_ * 1.15, 17 / self.k)), (*map(float, tint), 255.), -1, cv2.LINE_AA)
                    t = np.linspace(0, 3.3 * pi, 80); R_ = 16 / self.k * t / t[-1]
                    cv2.polylines(a, [np.c_[x + R_ * np.cos(t + spin), y + R_ * np.sin(t + spin)].astype(np.int32)], False, (*map(float, INK), 255.), max(3, int(4.4 / self.k)), cv2.LINE_AA)
                self.face[which, eye, spin] = a
            return super().skin(which, eye, spin)
        finally:
            if neck is not None: self.m["neck"] = neck

    def prop(self, p, fn, pivot, x, y, a, k=1.):
        if fn not in self.props:
            t, (x0, y0) = crop(fn); pad = int(LINE / self.k) + 4
            t = U.inked(cv2.copyMakeBorder(t, pad, pad, pad, pad, cv2.BORDER_CONSTANT, value=(255,) * 3), self.k).astype(np.float32)
            t[..., :3] *= t[..., 3:] / 255; self.props[fn] = t, x0 - pad, y0 - pad
        t, x0, y0 = self.props[fn]; cx, cy = drawn.px(*pivot)
        if k > .04: self.put(p, t, self.k * k, cx - x0, cy - y0, x, y, a)

    # ---- 천: 뿌리에서 멀수록 늦게, 크게
    def flap(self, p, s):
        for pts, color in self.c.get("cloth", ()):
            A = np.array(self.P(*pts[0])); Q = np.array([self.P(*q) for q in pts])
            d = np.clip(np.hypot(*(Q - A).T) / (90 * self.q), 0, 1.3); z = s.get("wind", 0.)
            f = s.get("flap", .12)
            th = s.get("rise", 0.) * d ** .6 + f * np.sin(2 * pi * z - 2.6 * d) * d
            v = Q - A; c_, s_ = np.cos(th), np.sin(th)
            Q = A + np.c_[v[:, 0] * c_ - v[:, 1] * s_, v[:, 0] * s_ + v[:, 1] * c_]
            Q = self.B(s, Q); Q[:, 1] = np.minimum(Q[:, 1], GROUND + 1)
            p.shape(Q, color, wob=0)

    def hub(self, s):
        """두 손으로 든 것의 가운데와 각도"""
        X, Y = self.B(s, [self.P(*self.c["hub"])])[0]
        dx, dy, a = s.get("load", (0., 0., 0.))
        return np.array((X + dx * self.q, Y + dy * self.q)), a + s["lean"] * (.35 if self.c["style"] in ("lob", "pour") else .8)

    def grips(self, s):
        c, a = self.hub(s)
        if s.get("hands"):
            return [self.B(s, [self.P(*h)])[0] for h in s["hands"]]
        G = ((-68, 34), (70, 32)) if self.c["style"] in ("lob", "pour") else ((-34, 10), (26, 8))
        return [np.array(K.rot([(x * self.q, y * self.q)], a, 0, 0, *c)[0]) for x, y in G]

    def hand(self, h):
        """머리 위로 들 때 모자 높이까지는 따라가지 않는다"""
        x, y = super().hand(h)
        return x, y if h[1] >= 194 else self.sy + (y - self.sy) * .66

    def held(self, s):
        """무기를 쥔 손과 무기 끝"""
        H = self.B(s, [self.hand(s["hand"])])[0]
        return H, K.rot([(0, -self.m["tool"][0] * self.m["tool"][1])], s["ba"], 0, 0, *H)[0]

    def overhead(self, s):
        return "tool" in self.c and s["bat"] is None and s["hand"][1] < 150 and self.c["style"] != "stab"

    def arm(self, p, s, shoulder, H, elbow):
        if not (self.overhead(s) and not s.get("back")): super().arm(p, s, shoulder, H, elbow)

    def put_body(self, p, s, src):
        self.flap(p, s)
        if self.overhead(s):
            s["back"] = True
            for w in (-.62, .5): self.arm(p, s, (146 + self.w * w, self.sy), self.held(s)[0], -8 if w < 0 else 8)
            s["back"] = False
        if self.c["style"] in ("lob", "pour") and s["bat"] is None:      # 머리 위로 뻗은 두 팔은 몸 뒤에서 나온다
            for G, sx, e in zip(self.grips(s), (84, 218), (-1, 1)):
                C = self.B(s, [self.P(sx, 192)])[0]; d = G - C; n = np.array((-d[1], d[0])) / (np.hypot(*d) + 1e-6)
                p.line([C, (C + G) / 2 + n * e * -34 * self.q * -1, G], wob=0)
        super().put_body(p, s, src)

    def shoot(self, p, s):
        c, st = self.c, self.c["style"]
        fn = emptypot if st == "pour" and not s.get("full", True) else c["hold"]
        if s["bat"] is not None:
            x, y, a = s["bat"]; g = self.g
            X, Y = 146 + (x - 146) * max(g, self.w / 58 * .9), GROUND + (y - 268) * g
            low = (62 if st in ("lob", "pour") else 30) * self.q
            self.prop(p, fn, c["hub"], X, min(Y, GROUND - low), a if st in ("lob", "pour") else a - s["rest"])
            return
        H, a = self.hub(s)
        if st in ("gun", "burst"):
            if st == "burst":
                w = K.rot([(-126 * self.q, 0)], a, 0, 0, *H)[0]; self.prop(p, crank, (44, 207), w[0], w[1], a + s.get("crank", 0))
            b = s.get("bulge", 0)
            self.prop(p, fn, c["hub"], H[0], H[1], a, 1 + .16 * b)
        elif s.get("have", 1) > .04:
            self.prop(p, fn, c["hub"], H[0], H[1], a, s.get("have", 1))
        if st == "lob" and s.get("have", 1) > .6: self.fuse(p, *K.rot([(28 * self.q, -72 * self.q)], a, 0, 0, *H)[0], s["t"])
        for G in self.grips(s): self.fist(p, *G)

    def fuse(self, p, x, y, t): K.star(p, x, y, (15 + 5 * sin(t * 2.3)) * self.g ** .6, t * .7, w=6)

    def _frame(self, s):
        if self.head is not None and s["pot"] is None: s["plift"] /= .35
        c = super()._frame(s); g, q = self.g, self.q
        p = D.Pen(1, w=LINE, size=2); p.c = c; p.M = np.array([[1, 0, self.ox], [0, 1, self.oy], [0, 0, 1.]])
        if self.c["style"] == "serve" and s["bat"] is None:                 # 부침: 프라이팬 위, 뒤집을 때는 공중
            H = self.B(s, [self.hand(s["hand"])])[0]; C = K.rot([(0, -134 * q)], s["ba"], 0, 0, *H)[0]
            e = s.get("toss")
            if e: C = (C[0] * (1 - e[3]) + (146 + e[0] * q) * e[3], C[1] * (1 - e[3]) + (GROUND - e[1] * q) * e[3])
            self.prop(p, friedegg, (262, 66), C[0], C[1], e[2] if e else s["ba"] * .3)
        for f in s["fx"]:
            k, a = f[0], f[1:]
            if k in ("hitstar", "hitray"):                               # 무기 끝에서 터진다
                H, T = self.held(s); T = H + (T - H) * a[0]
                if k == "hitstar": K.star(p, *T, a[1] * g, a[2], WHITE, LINE, 11, .62); K.star(p, *T, a[1] * g * .58, a[2] + .2, a[3], LINE * .8, 9, .6)
                else: d = np.array((cos(a[1]), sin(a[1]))); p.line([T + d * a[2] * g, T + d * a[3] * g], w=a[4], curve=False, wob=0)
                continue
            X = lambda x, y: (146 + (x - 146) * g, GROUND + (y - 268) * g)
            if k == "drop": x, y = X(a[0], a[1]); p.dot(x, y, a[2] * g ** .7 + 7); p.dot(x, y, a[2] * g ** .7, a[3])
            elif k == "smoke": x, y = X(a[0], a[1]); r = a[2] * g ** .7; p.dot(x, y, r); p.dot(x, y, max(0, r - LINE * .8), a[3] if len(a) > 3 else (240, 232, 214))
            elif k == "wave": p.shape([X(*b) for b in a[0]], a[1], wob=0)
            elif k == "boom": x, y = X(a[0], a[1]); K.star(p, x, y, a[2] * g, a[3], WHITE, LINE, 11, .62); K.star(p, x, y, a[2] * g * .58, a[3] + .2, a[4], LINE * .8, 9, .6)
            elif k == "ray": p.line([X(*a[0]), X(*a[1])], w=a[2], curve=False, wob=0)
            elif k == "bomb":
                x, y = X(a[0], a[1]); self.prop(p, bomb, (150, 6), x, y, a[2]); self.fuse(p, *K.rot([(28 * q, -72 * q)], a[2], 0, 0, x, y)[0], s["t"])
            elif k == "ball": x, y = X(a[0], a[1]); p.dot(x, y, a[2] * g); p.dot(x, y, a[2] * g - LINE * .9, a[3]); p.dot(x - a[2] * g * .3, y - a[2] * g * .3, a[2] * g * .16, WHITE)
        return p.c


# ---------------------------------------------------------------- 동작
def cloth(st, loop, walk):
    """망토: 앞으로 튀어나가면 뒤로 날리고, 내려앉으면 부푼다"""
    n = len(st); l = v = 0.
    for r in range(3 if loop else 1):
        for i in range(n):
            a, b = st[i], st[(i + 1) % n if loop else min(i + 1, n - 1)]
            aim = .05 * (b["x"] - a["x"]) - .035 * (b["bob"] - a["bob"]) + (b["lean"] - a["lean"]) * .8 + (.22 if walk else .02)
            v += (float(np.clip(aim, -.9, .9)) - l) * .30 - v * .30; l += v; a["rise"] = l
    for i, s in enumerate(st):
        still = s.get("lie", 0.)
        s["wind"] = (2 if walk else 1) * i / n if loop else i / 20; s["flap"] = (.17 if walk else .11) * (1 - still * .9); s["rise"] *= 1 - still
        s["t"] = i
        if st[-1]["bat"] is not None: s["rest"] = st[-1]["bat"][2]
    return st


def blast(s, g, x, y, c, r=92, smoke=(240, 232, 214)):
    """터짐: 섬광 → 빛살 → 연기"""
    if 0 <= g < 4: s["fx"].append(("boom", x, y, r * (.8, 1.1, .95, .55)[g], g * .3, c))
    if 0 <= g < 7:
        for i in range(7):
            z = -pi + (i + .5) * pi / 7; a, b = r * 1.1 + 17 * g, r * 1.1 + 17 * g + (30, 34, 26, 18, 12, 8, 5)[g]
            s["fx"].append(("ray", (x + a * cos(z), y + a * sin(z)), (x + b * cos(z), y + b * sin(z)), (10, 10, 9, 8, 7, 6, 5)[g]))
    if 2 <= g < 15:
        e = 1 - (1 - (g - 2) / 13) ** 2
        for i, (dx, z) in enumerate(((-62, .8), (-30, 1.1), (4, 1.3), (36, 1.1), (66, .8))):
            s["fx"].insert(0, ("smoke", x + dx * (.6 + e), y + 26 - 46 * e * z, 30 * z * (1 - (g - 2) / 13) ** .8 + 1, smoke))


def splash(s, g, x, c, r=1.):
    if 0 <= g < 11:
        e = 1 - (1 - g / 11) ** 2.4; h = 96 * r * sin(pi * min(1, .3 + .7 * e)) * (1 - g / 11) ** .3; w = (54 + 46 * e) * r
        P = [(x - w * 1.1, 274)]
        T = ((-.95, .5), (-.5, .95), (0., .7), (.45, 1.1), (.95, .55))
        for i, (u, z) in enumerate(T):
            P.append((x + w * u, 268 - h * z))
            if i < 4: P.append((x + w * (u + T[i + 1][0]) / 2, 268 - h * .3))
        if h > 7: s["fx"].append(("wave", P + [(x + w * 1.1, 274)], c))
        for i, (vx, vy) in enumerate(((-210, -430), (-70, -560), (90, -520), (230, -400))):
            q = g / 30; y = 236 + vy * q + 1500 * q * q
            if y < 266: s["fx"].append(("drop", x + vx * q, y, max(2, 7 - g * .4), c))


def stand(t):
    s = K.base(); s["t"] = t; s["f1"], s["f2"] = (114., 268., 0.), (174., 268., 0.); return s


def stab(n=36):
    """뒤로 당겼다가 세 번 연달아 찌른다. 마지막은 온몸으로"""
    st = []
    for t in range(n):
        s = stand(t); k = lambda *a: key(t, *a)
        s["hand"] = tuple(k((0, (76, 206)), (4, (72, 200)), (9, (50, 190)), (10.5, (204, 188), "i"), (12, (120, 190)), (13.2, (212, 182), "i"), (14.6, (96, 190)), (16, (244, 190), "i"), (19, (240, 190)), (25, (150, 212)), (31, (72, 204)), (36, (76, 206))))
        s["ba"] = float(k((0, -.45), (4, -.2), (9, 1.48), (16, 1.55), (20, 1.5), (26, .7), (31, -.62), (36, -.45)))
        s["x"] = float(k((0, 0), (9, -14), (10.5, 2, "i"), (12, -4), (13.2, 8, "i"), (14.6, -4), (16, 40, "i"), (21, 38), (29, 0)))
        s["lean"] = float(k((0, 0), (9, -.2), (10.5, .08, "i"), (12, -.04), (13.2, .1, "i"), (14.6, -.14), (16, .30, "i"), (21, .27), (28, 0)))
        s["sy"] = float(k((0, 1), (4, 1.04), (9, .86), (10.5, 1.02), (12, .94), (13.2, 1.03), (14.6, .86), (16, .92, "i"), (18, .84, "o"), (24, 1.06), (30, .98), (36, 1)))
        s["f2"] = tuple(k((0, (174, 268, 0)), (14, (174, 268, 0)), (15, (210, 246, -.4)), (16, (224, 268, 0), "i"), (22, (224, 268, 0)), (25, (196, 254, .3)), (28, (174, 268, 0)))); s["f1"] = tuple(k((0, (114, 268, 0)), (14, (108, 268, 0)), (16, (112, 266, .7)), (22, (112, 266, .6)), (28, (114, 268, 0))))
        s["elbow"] = float(k((0, 6), (9, -14), (10.5, 2), (16, 2), (30, 6))); s["eye"] = "pinch" if 16 <= t < 21 else "dot"
        for a, y in ((10, 184), (13, 172), (16, 182)):
            g = t - a
            if 0 <= g < 3:
                for z in (-.6, 0, .6): s["fx"].append(("hitray", 1., z, 14 + 14 * g + (30 if a == HIT else 0), 44 + 12 * g + (34 if a == HIT else 0), 9 - 2 * g))
            if a == HIT and 0 <= g < 4: s["fx"].append(("hitstar", 1., (30, 42, 34, 18)[g], g * .35, (244, 196, 72)))
        if HIT <= t < 25:
            g = t - HIT
            for dx in (-30, 26): s["fx"].append(("puff", 214 + dx * (.5 + g / 8), 264 - g, 11 * (1 - g / 9) + 1))
        st.append(s)
    return K.physics(st, False, k=430, c=15, cap=820.)


def lob(pour=False, n=36):
    """머리 위의 솥을 뒤로 젖혔다가 던진다(감자). 양파는 솥은 쥐고 국만 끼얹는다"""
    st = []
    for t in range(n):
        s = stand(t); k = lambda *a: key(t, *a)
        s["lean"] = float(k((0, 0), (4, .04), (11, -.24), (13.5, -.27), (16, .30, "i"), (20, .27), (27, .02), (36, 0))); s["x"] = float(k((0, 0), (11, -10), (13.5, -12), (16, 22, "i"), (21, 22), (29, 0)))
        s["sy"] = float(k((0, 1), (4, 1.03), (11, .84), (13.5, .82), (15, 1.18, "o"), (16.5, .84, "i"), (21, .88), (27, .84), (31, 1.10, "o"), (36, 1))); s["bob"] = float(k((0, 0), (13.6, 0), (15, 20, "o"), (16.4, 0, "i")))
        s["f2"] = tuple(k((0, (174, 268, 0)), (9, (174, 268, 0)), (12.5, (180, 246, -.4)), (15, (204, 244, -.4)), (16.4, (212, 268, 0), "i"), (22, (212, 268, 0)), (25, (190, 256, .3)), (28, (174, 268, 0)))); s["f1"] = tuple(k((0, (114, 268, 0)), (14, (114, 268, 0)), (15, (118, 256, .7)), (16.4, (118, 266, .6)), (22, (118, 266, .5)), (27, (114, 268, 0))))
        s["eye"] = "pinch" if 16 <= t < 21 else "dot"
        if pour:
            s["load"] = tuple(k((0, (0, 0, 0)), (5, (0, 12, 0)), (12, (-50, 20, -.5)), (13.5, (-54, 18, -.56)), (16, (92, 26, 1.65), "i"), (18, (100, 34, 1.9), "o"), (21, (96, 32, 1.8)), (28, (4, 14, -.18)), (31, (0, -6, .10)), (36, (0, 0, 0)))); s["full"] = t < 15 or t >= 29
            for i in range(7):
                u = (t - 16 - i * .28) / 4.4
                if 0 < u < 1: s["fx"].append(("drop", 392 + 98 * FAR * u, 84 - 24 * sin(pi * min(1, .1 + u * .7)) + 176 * u * u, 21 - 2 * i, SOUPS))
            splash(s, t - 20, 392 + 98 * FAR, SOUPS, 1.35)
        else:
            s["load"] = tuple(k((0, (0, 0, 0)), (5, (0, 14, 0)), (12, (-54, 22, -.6)), (13.5, (-58, 20, -.66)), (15.6, (74, -4, .5), "i"), (18, (84, 80, 1.0), "o"), (22, (70, 112, .8)), (26, (0, 166, 0)), (31, (0, -20, 0), "o"), (36, (0, 0, 0))))
            s["have"] = 1. if t < 16 else float(key(t, (25.5, 0), (29, 1.12, "o"), (32, .98), (34, 1)))
            u = (t - 15) / 8
            if 0 < u <= 1: s["fx"].append(("bomb", 250 + 210 * FAR * u, 40 - 110 * sin(pi * min(1, .15 + .75 * u)) + 250 * u ** 2.2, .5 + 5.4 * u))
            blast(s, t - 24, 250 + 216 * FAR, 226, (250, 160, 60), 78)
        st.append(s)
    return K.physics(st, False)


def gun(n=36):
    """대포를 끌어안고 부풀렸다가 쏜다. 반동에 뒤로 주르륵 밀린다"""
    st = []
    for t in range(n):
        s = stand(t); k = lambda *a: key(t, *a); tr = (-1) ** t * 2.5 if 9 <= t < HIT else 0
        s["x"] = float(k((0, 0), (5, 6), (13, 12), (15.4, 14), (18, -44, "o"), (24, -42), (29, -20), (34, 0))) + tr; s["lean"] = float(k((0, 0), (5, .07), (14, .10), (15.4, .10), (17.5, -.40, "o"), (22, -.24), (26, .07), (31, 0)))
        s["sy"] = float(k((0, 1), (5, .93), (14, .82), (15.4, .80), (17, 1.16, "o"), (20, .92), (25, 1.04), (31, 1))); s["bob"] = float(k((0, 0), (15.4, 0), (17.4, 30, "o"), (19.6, 0, "i")))
        s["load"] = tuple(k((0, (0, 0, -.1)), (6, (-6, 4, .02)), (14, (-20, 4, .04)), (15.4, (-22, 4, .04)), (17, (-34, -16, -.50), "o"), (22, (-10, -4, -.22)), (27, (0, 4, .02)), (32, (0, 0, -.1)))); s["bulge"] = float(k((3, 0), (13, 1), (15.4, 1.3), (16.4, -.6, "l"), (20, .2), (24, 0)))
        slide = s["x"] - tr if t >= HIT else 0
        s["f1"], s["f2"] = (112. + slide * .9, 268. - (s["bob"] * .8), -.3 * (17 <= t < 20)), (178. + slide * .9, 268. - s["bob"] * .9, -.4 * (17 <= t < 20))
        s["eye"] = "pinch" if 5 <= t < 21 else "dot"; g = t - HIT; X, Y = 302., 204.
        if 0 <= g < 4: s["fx"].append(("boom", X, Y, (52, 74, 60, 34)[g], g * .3, (250, 160, 60)))
        if 0 <= g < 7: s["fx"].append(("ball", X + 34 + 42 * FAR * g, Y - 6 * g + 1.6 * g * g, 25, RED))
        if 0 <= g < 13:
            e = 1 - (1 - g / 13) ** 2.2
            for a, r, z in ((-.6, 56, 24), (-.2, 92, 29), (.2, 96, 28), (.6, 60, 22)): s["fx"].insert(0, ("smoke", X + r * e * cos(a) + 10, Y + r * e * sin(a) - 26 * e, z * (1 - g / 13) ** .7 + 1))
        if 1 <= g < 11:
            for i in range(3): s["fx"].append(("puff", 190 + slide * .9 + 15 * i + g * 3, 264 - g * 1.2, (12 - 3 * i) * (1 - g / 11) + 1))
        st.append(s)
    return K.physics(st, False, k=430, c=15, cap=820.)


SHOTS = (13, 15, 17, 19, 21, 23)


def burst(n=36):
    """손잡이를 마구 돌려 옥수수 알을 다다다 쏜다"""
    st = []
    for t in range(n):
        s = stand(t); k = lambda *a: key(t, *a); kick = 1. if t in SHOTS else .35 if t - 1 in SHOTS else 0
        s["x"] = float(k((0, 0), (6, 6), (12, 8), (24, -26, "l"), (32, 0))) - 7 * kick; s["lean"] = float(k((0, 0), (6, .08), (12, .06), (24, -.12, "l"), (29, .05), (34, 0))) - .07 * kick
        s["sy"] = float(k((0, 1), (6, .92), (12, .88), (24, .92), (27, 1.10, "o"), (31, .97), (36, 1))) + .05 * kick
        s["load"] = (-13 * kick, 3, float(k((0, -.1), (6, 0), (12, .02), (24, -.06), (32, -.1))) - .10 * kick); s["bulge"] = .7 * kick; s["crank"] = float(k((0, 0), (4, 0), (25, 10 * pi, "l"), (30, 11 * pi, "o"), (36, 12 * pi)))
        s["f1"], s["f2"] = (112. + min(0, s["x"]) * .8, 268., 0.), (178. + min(0, s["x"]) * .8, 268., 0.); s["eye"] = "pinch" if 12 <= t < 25 else "dot"
        X, Y = 286. + s["x"] * .6, 208.
        for i, a in enumerate(SHOTS):
            g = t - a; b = (-.10, .06, -.02, .10, -.07, .02)[i]
            if 0 <= g < 2: s["fx"].append(("boom", X + 4, Y, (40, 28)[g], i * .4, (250, 214, 92)))
            if 0 <= g < 6: s["fx"].append(("ball", X + 34 + 46 * FAR * g, Y + 46 * g * b + g * g, 15, CORN))
            if 0 <= g < 9: s["fx"].insert(0, ("smoke", X + 4 + 9 * g, Y - 8 - 7 * g, 14 * (1 - g / 9) + 1))
            q = g / 9
            if 0 <= g < 9: s["fx"].append(("drop", 214 + 34 * q, 188 - 170 * q + 250 * q * q, 5, CORN))
        st.append(s)
    return K.physics(st, False)


ATTACKS = {**brawl.STYLES, "swing": K.attack, "stab": stab, "lob": lob, "pour": lambda: lob(True), "gun": gun, "burst": burst}
_who = {}


def recruit(name):
    if name not in _who: _who[name] = Recruit(name)
    return _who[name]


def states(name, action, act=None):
    """act = 동작을 다른 것으로 (쫄병의 긴 숨쉬기)"""
    c, m = CASTING[name], U.CAST[name]; style = c["style"]
    st = ATTACKS[style]() if action == "Attack" else (act or U.ACTIONS[action])()
    plain = dict(m); plain.pop("attack", None)
    st = U.dress(plain, st, action)
    if action == "Attack" and style == "swing": U.swipe(st)
    n = len(st)
    for t, s in enumerate(st):
        u = 2 * pi * t / n
        if "hold" in c and action != "Attack":
            up = style in ("lob", "pour")
            if action == "Walk": s["load"] = (4 * sin(u - .6), 5 * cos(2 * u - 3.4), .10 * sin(u - .9)) if up else (3 * sin(u), 4 * cos(2 * u - 3.3), -.1 + .07 * sin(2 * u - .8))
            elif action == "Idle": s["load"] = (0, -3 * sin(u - .7), .035 * sin(u - 1.1)) if up else (0, -2 * sin(u - .7), -.1 + .03 * sin(u - 1.))
            elif action == "Hit": e = float(key(t, (0, 1), (3, .8), (9, -.25), (17, 0))); s["load"] = (-16 * e, 10 * e, -.30 * e) if up else (-10 * e, 4 * e, -.1 - .25 * e)
            elif action == "Dazed": s["load"] = (12 * sin(u), 4 * cos(2 * u), .24 * sin(u - .4)) if up else (4 * sin(u), 0, .12 * sin(u - .4))
            s["crank"] = 0. if action != "Walk" else .5 * sin(u)
        if style == "flop" and action in ("Walk", "Idle"):
            for i in range(2):
                z = (t / n + i / 2) % 1; s["fx"].append(("smoke", 152 + (8 if i else -8) + 10 * sin(z * 5 + i), 62 - 46 * z, 9 * sin(pi * z) + .5, WHITE))
    brawl.settle(recruit(name), st)
    return cloth(st, action in ("Walk", "Idle", "Dazed"), action == "Walk")
