"""돌격 엘리트 둘과 요정 둘의 인형 조각(Parts/<이름>_body·whole.png)을 그린다. 임시 그림: 승인 그림이 오면 조각만 바꾸면 된다.

  python newcomers.py           # 조각을 다시 그린다. 그다음 bake.py IronBoar BoneGiant SnowFairy SandFairy
무쇠 멧돼지는 멧돼지 조각 위에 쇠판을 덧댄다. 나머지는 몬스터 조각과 같은 굵은 펜·납작한 색으로 처음부터 그린다.
"""
import os
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Parts")
K, N = 3, 1024                       # 크게 그려 줄인다
INK, WHITE = (12, 12, 12), (255, 255, 255)
IRON, IRONL, IROND, RUST = (134, 138, 146), (176, 181, 188), (92, 96, 104), (168, 92, 58)
BONE, BONED, RED = (243, 238, 218), (210, 200, 172), (206, 44, 36)
ICE, ICEL, ICED = (188, 218, 240), (232, 244, 252), (134, 176, 214)
SAND, SANDL, SANDD, TEAL = (238, 204, 132), (250, 230, 180), (204, 158, 86), (58, 150, 150)


def smooth(points, closed=True, n=16):
    p = np.array(points, float)
    m = len(p)
    out = []
    for i in range(m if closed else m - 1):
        a, b, c, d = (p[(i + j) % m] if closed else p[min(max(i + j, 0), m - 1)] for j in (-1, 0, 1, 2))
        t = np.linspace(0, 1, n, endpoint=False)[:, None]
        out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    out = np.concatenate(out)
    return out if closed else np.r_[out, p[-1:]]


class Pen:
    def __init__(s, base=None):
        s.im = (base or Image.new("RGB", (N, N), WHITE)).resize((N * K, N * K), Image.LANCZOS)
        s.d = ImageDraw.Draw(s.im)

    def line(s, points, w=13, c=INK, curve=True):
        q = [tuple(v * K) for v in (smooth(points, False) if curve else np.array(points, float))]
        s.d.line(q, fill=c, width=int(w * K), joint="curve")
        for x, y in (q[0], q[-1]):
            r = w * K / 2
            s.d.ellipse((x - r, y - r, x + r, y + r), fill=c)

    def shape(s, points, c, w=13, curve=True):
        q = smooth(points) if curve else np.array(points, float)
        s.d.polygon([tuple(v * K) for v in q], fill=c)
        if w:
            s.line(list(q) + [q[0]], w, curve=False)

    def dot(s, x, y, rx, ry=None, c=INK, w=0):
        ry = ry or rx
        if w:
            s.d.ellipse([(x - rx - w / 2) * K, (y - ry - w / 2) * K, (x + rx + w / 2) * K, (y + ry + w / 2) * K], fill=INK)
            rx, ry = rx - w / 2, ry - w / 2
        s.d.ellipse([(x - rx) * K, (y - ry) * K, (x + rx) * K, (y + ry) * K], fill=c)

    def save(s, name):
        body = s.im.resize((N, N), Image.LANCZOS)
        body.save(os.path.join(HERE, name + "_body.png"))
        body.save(os.path.join(HERE, name + "_whole.png"))


def rivets(p, points):
    for x, y in points:
        p.dot(x, y, 11, c=IRONL, w=7)


def iron_boar():
    """무쇠 멧돼지: 등과 이마를 쇠판으로 덮은 커다란 멧돼지. 앞에 들이받는 뿔 하나"""
    p = Pen(Image.open(os.path.join(HERE, "Boar_body.png")).convert("RGB"))
    p.shape([(224, 560), (252, 400), (352, 270), (498, 214), (600, 232), (606, 330), (560, 470), (440, 560), (330, 600)], IRON)
    for a, b, c in (((330, 290), (392, 410), (352, 590)), ((470, 218), (528, 330), (480, 530))):
        p.line([a, b, c], 12)
    p.line([(272, 430), (330, 350), (420, 290)], 16, IRONL)
    p.line([(262, 560), (350, 570), (440, 530)], 12, IROND)
    for x, y, k in ((300, 322, 1.), (408, 232, 1.15), (536, 206, 1.)):          # 등판 가시
        p.shape([(x - 34 * k, y + 22 * k), (x - 30 * k, y - 78 * k), (x + 40 * k, y - 2 * k)], IRONL, curve=False)
    rivets(p, ((284, 486), (372, 520), (414, 330), (504, 290), (540, 420), (456, 470)))
    p.shape([(600, 240), (700, 268), (790, 352), (800, 410), (728, 384), (660, 372), (606, 336)], IRON)   # 이마 판
    p.line([(640, 284), (712, 322)], 14, IRONL)
    p.shape([(742, 318), (884, 214), (806, 392)], BONE, curve=False)                 # 이마 뿔
    p.line([(778, 322), (806, 356)], 9)
    p.line([(646, 384), (716, 402)], 17)                                            # 화난 눈썹
    p.shape([(820, 604), (900, 560), (918, 466), (872, 520), (808, 560)], WHITE)     # 엄니
    p.save("IronBoar")


def bone_giant():
    """뼈갑옷 거인: 커다란 해골이 남의 뼈를 갑옷처럼 둘렀다"""
    p = Pen()
    p.shape([(372, 556), (348, 700), (392, 830), (512, 862), (636, 830), (678, 700), (652, 556), (512, 536)], (26, 26, 28))
    for y, w in ((612, 132), (676, 148), (740, 140), (800, 110)):                    # 갈비 갑옷
        p.shape([(512 - w, y - 18), (512, y - 2), (512 + w, y - 18), (512 + w - 8, y + 16), (512, y + 34), (512 - w + 8, y + 16)], BONE, 11)
    p.shape([(486, 570), (538, 570), (532, 836), (492, 836)], BONED, 11, False)
    for k in (-1, 1):                                                              # 어깨 위 작은 해골
        x = 512 + k * 186
        p.shape([(x - 78, 636), (x - 80, 572), (x - 30, 534), (x + 36, 536), (x + 80, 576), (x + 74, 638), (x + 30, 662), (x - 36, 662)], BONE)
        p.dot(x - 24, 596, 18); p.dot(x + 32, 596, 16)
        p.line([(x - 22, 640), (x + 26, 640)], 8)
    p.shape([(318, 330), (330, 196), (430, 112), (560, 100), (680, 170), (716, 300), (690, 410), (640, 452), (620, 502), (440, 502), (420, 452), (344, 420)], BONE)
    p.line([(364, 300), (372, 226), (430, 166)], 18, WHITE)
    p.dot(474, 324, 58, 64); p.dot(624, 318, 48, 54)
    p.dot(486, 326, 13, c=RED); p.dot(630, 320, 12, c=RED)
    p.shape([(556, 384), (534, 424), (578, 424)], INK, 4, False)
    for x in (478, 520, 562, 602):
        p.line([(x, 456), (x, 500)], 9, curve=False)
    for x0, y0, x1, y1 in ((386, 150, 300, 24), (520, 104, 528, -20 + 30), (646, 148, 742, 36)):   # 머리의 뼈 뿔
        d = np.array((x1 - x0, y1 - y0), float); n = np.array((-d[1], d[0])) / np.hypot(*d)
        p.shape([tuple(np.array((x0, y0)) + n * 34), (x1, y1), tuple(np.array((x0, y0)) - n * 34)], BONED, curve=False)
    p.line([(420, 244), (530, 276)], 20); p.line([(580, 274), (668, 240)], 20)
    p.save("BoneGiant")


def fairy(name, col, light, dark, hat):
    """요정: 물방울 몸에 작은 날개. 멍한 점 눈"""
    p = Pen()
    for a, b, c, d in (((420, 520), (236, 360), (150, 420), (210, 560)), ((410, 590), (230, 590), (190, 690), (330, 690))):
        p.shape([a, b, c, d], light)
    p.line([(250, 440), (370, 520)], 8, dark)
    p.shape([(512, 240), (610, 330), (680, 470), (700, 640), (640, 790), (512, 830), (390, 790), (336, 640), (360, 470), (430, 330)], col)
    p.line([(404, 520), (392, 610), (410, 700)], 20, light)
    p.dot(560, 500, 20, 24); p.dot(654, 500, 17, 22)
    p.dot(606, 572, 16, 22)
    p.dot(508, 560, 24, 12, c=(240, 150, 140)); p.dot(684, 556, 14, 11, c=(240, 150, 140))
    hat(p)
    p.save(name)


def icicle(p):
    for x, y, h, w in ((430, 330, 120, 40), (516, 262, 190, 50), (604, 332, 130, 40)):
        p.shape([(x - w, y + 20), (x, y - h), (x + w, y + 20)], ICEL, curve=False)
        p.line([(x - 8, y - h * .5), (x - 14, y)], 8, ICED)


def turban(p):
    p.shape([(390, 370), (404, 270), (500, 206), (606, 232), (660, 320), (652, 384), (520, 410)], TEAL)
    p.line([(396, 356), (520, 300), (640, 266)], 11); p.line([(420, 270), (540, 340), (652, 366)], 11)
    p.dot(540, 318, 26, c=(244, 200, 64), w=12)


if __name__ == "__main__":
    iron_boar()
    bone_giant()
    fairy("SnowFairy", ICE, ICEL, ICED, icicle)
    fairy("SandFairy", SAND, SANDL, SANDD, turban)
