"""국밥집 화면 틀 그림: Shop.png (강철 판·식권 톱니·도장 잉크·그림자·점선) 와 HeroPoster.png (영웅 포스터와 식권 그림 여섯).

  python Tools/Art/generate_art.py Shop.png HeroPoster.png
자리는 게임 UI/YJJUIStyle.h 의 Shop*Rect·Poster* 와 같게. 흰 조각은 게임이 색을 곱한다.
"""
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

APPROVED = os.path.join(os.path.dirname(os.path.abspath(__file__)), "AI", "Approved")
SIZE = 1024
STEEL = (0, 0, 420, 1024)          # 가로 결 스테인리스 판
RAIL = (440, 0, 480, 40)           # 식권 걸이 봉 (세로 명암만)
SHADOW = (500, 0, 564, 64)         # 번진 그림자 (9칸 늘리기, 모서리 24)
TEETH = (440, 80, 944, 90)         # 종이 아래 톱니 28개
DOTS = (440, 100, 944, 106)        # 차림표 점선 56개
WEAR = (440, 128, 952, 384)        # 잉크가 덜 묻은 자국
RING = (440, 400, 760, 720)        # 둥근 도장 테
DISC = (440, 740, 696, 996)        # 꽉 찬 동그라미 (별 도장·특성 별·지도 자리)
POSTER_CELL = 1024
TICKET = (512, 304)                # 영웅 식권 그림
POSTER_COLS = 3
CROPS = ((2.0, .47, .27), (1.9, .56, .20), (1.8, .5, .36), (1.8, .52, .33), (1.7, .42, .28), (2.0, .56, .30))   # 영웅마다 배율, 얼굴 가운데 x·y (Heroes.csv Order 순서)
PAPER, PAPER2 = (243, 235, 216), (228, 217, 192)
INK, DIM = (26, 23, 21), (136, 126, 110)
SPOT = 512                         # 지도 자리 칸 (게임에서 지름 360 짜리 자리)
SPOT_R, SPOT_LINE = 165, 7         # 지역 그림 반지름과 먹 테 (게임 단위)
SPOT_COLS, SPOT_ROWS = 4, 2
# 지역 차례 (Regions.csv Order) → 배경 그림, 오려 낼 왼쪽 자리(배경 높이 비율), 적 진지 그림, 진지 높이
SPOTS = (("PaintForest", .33, "Nest", 230), ("PaintMountain", .44, "Den", 170), ("PaintGraveyard", .16, "Spire", 230))


def _noise(rn, w, h, c):
    return np.asarray(Image.fromarray((rn.rand(h // c + 2, w // c + 2) * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)).astype(float) / 255


def _worn(rn, w, h):
    return np.clip((_noise(rn, w, h, 5) * .6 + _noise(rn, w, h, 60) * .8 - .2) * 6, 0, 1)


def _white(alpha):
    out = np.full(alpha.shape + (4,), 255, np.uint8)
    out[..., 3] = np.clip(alpha, 0, 255).astype(np.uint8)
    return Image.fromarray(out)


def shop():
    rn = np.random.RandomState(9)
    out = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    w, h = STEEL[2], STEEL[3]
    x = np.linspace(-1, 1, w)[None]
    grain = rn.normal(0, 1, (h, 1)) * 3.5 + np.asarray(Image.fromarray((rn.rand(h, 6) * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)).astype(float) / 255 * 7
    steel = np.array((62, 64, 66))[None, None] + (grain + 10 * np.exp(-((x + .25) / .35) ** 2))[..., None]
    out.paste(Image.fromarray(steel.clip(0, 255).astype(np.uint8)), STEEL[:2])
    t = np.linspace(0, 1, 40)[:, None, None]
    rail = np.array((214, 216, 218)) * (1 - t) + np.array((112, 114, 116)) * t
    out.paste(Image.fromarray(np.repeat(rail, 40, 1).astype(np.uint8)), RAIL[:2])
    sh = Image.new("L", (64, 64), 0)
    ImageDraw.Draw(sh).rectangle([14, 14, 49, 49], fill=255)
    a = np.asarray(sh.filter(ImageFilter.GaussianBlur(6))).astype(float)
    im = np.zeros((64, 64, 4), np.uint8)
    im[..., 3] = a
    out.paste(Image.fromarray(im), SHADOW[:2])
    w, h = TEETH[2] - TEETH[0], TEETH[3] - TEETH[1]
    teeth = Image.new("L", (w * 4, h * 4), 0)
    d = ImageDraw.Draw(teeth)
    for k in range(28):
        d.polygon([(k * 72, 0), (k * 72 + 72, 0), (k * 72 + 36, h * 4 - 1)], fill=255)
    out.paste(_white(np.asarray(teeth.resize((w, h), Image.LANCZOS)).astype(float)), TEETH[:2])
    w, h = DOTS[2] - DOTS[0], DOTS[3] - DOTS[1]
    dots = Image.new("L", (w * 4, h * 4), 0)
    d = ImageDraw.Draw(dots)
    for k in range(28):
        d.ellipse([k * 72 + 24, 1, k * 72 + 46, 22], fill=255)
    out.paste(_white(np.asarray(dots.resize((w, h), Image.LANCZOS)).astype(float)), DOTS[:2])
    w, h = WEAR[2] - WEAR[0], WEAR[3] - WEAR[1]
    out.paste(_white(255 * (1 - _worn(rn, w, h))), WEAR[:2])
    w = RING[2] - RING[0]
    ring = Image.new("L", (w * 2, w * 2), 0)
    ImageDraw.Draw(ring).ellipse([8, 8, w * 2 - 9, w * 2 - 9], outline=255, width=16)
    out.paste(_white(np.asarray(ring.resize((w, w), Image.LANCZOS)).astype(float) * _worn(rn, w, w)), RING[:2])
    w = DISC[2] - DISC[0]
    disc = Image.new("L", (w * 4, w * 4), 0)
    ImageDraw.Draw(disc).ellipse([8, 8, w * 4 - 9, w * 4 - 9], fill=255)
    out.paste(_white(np.asarray(disc.resize((w, w), Image.LANCZOS)).astype(float)), DISC[:2])
    return out


def map_spots():
    """배달 지도의 둥근 자리: 지역마다 배경 그림을 동그랗게 오리고 적 진지를 세운다. 마지막 칸은 아직 없는 곳"""
    k = 2
    n = SPOT * k
    q = n / 360
    out = Image.new("RGBA", (SPOT * SPOT_COLS, SPOT * SPOT_ROWS), (0, 0, 0, 0))

    def place(cell, index):
        small = cell.convert("RGBa").resize((SPOT, SPOT), Image.LANCZOS).convert("RGBA")
        out.paste(small, (index % SPOT_COLS * SPOT, index // SPOT_COLS * SPOT))

    def ellipse(d, r, **kw):
        d.ellipse([n / 2 - r * q, n / 2 - r * q, n / 2 + r * q, n / 2 + r * q], **kw)

    for index, (back, left, camp, tall) in enumerate(SPOTS):
        cell = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        ellipse(ImageDraw.Draw(cell), SPOT_R + SPOT_LINE, fill=INK + (255,))
        art = Image.open(os.path.join(APPROVED, back + ".png")).convert("RGB")
        side = round(SPOT_R * 2 * q)
        x = round(left * art.height)
        art = art.crop((x, 0, x + art.height, art.height)).resize((side, side), Image.LANCZOS)
        mask = Image.new("L", (side, side), 0)
        ImageDraw.Draw(mask).ellipse([0, 0, side - 1, side - 1], fill=255)
        cell.paste(art, (round(n / 2 - side / 2), round(n / 2 - side / 2)), mask)
        body = Image.open(os.path.join(APPROVED, "Build_%s.png" % camp)).convert("RGBA")
        body = body.crop(body.getchannel("A").getbbox())
        s = tall * q / body.height
        body = body.convert("RGBa").resize((round(body.width * s), round(tall * q)), Image.LANCZOS).convert("RGBA")
        cell.alpha_composite(body, (round(n / 2 - body.width / 2), round(n / 2 + (SPOT_R - 70) * q - body.height)))
        place(cell, index)
    cell = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    ellipse(ImageDraw.Draw(cell), SPOT_R + SPOT_LINE, fill=(204, 188, 154, 255), outline=DIM + (255,), width=round(6 * q))
    place(cell, SPOT_COLS * SPOT_ROWS - 1)
    return out


def hero_poster():
    C = POSTER_CELL
    out = Image.new("RGBA", (C * POSTER_COLS, C * 2 + TICKET[1]), (0, 0, 0, 0))
    for k, (zoom, cx, cy) in enumerate(CROPS):
        art = Image.open(os.path.join(APPROVED, "Poster_%d.png" % k)).convert("RGBA")
        body = art.crop(art.getchannel("A").getbbox())
        s = min((C - 16) / body.width, (C - 16) / body.height)
        big = body.convert("RGBa").resize((round(body.width * s), round(body.height * s)), Image.LANCZOS).convert("RGBA")
        out.alpha_composite(big, (k % POSTER_COLS * C + (C - big.width) // 2, k // POSTER_COLS * C + C - 8 - big.height))
        # 식권 그림: 얼굴 둘레를 종이 바탕에 불투명하게
        w, h = TICKET
        t = np.linspace(0, 1, h)[:, None, None]
        card = Image.fromarray(np.repeat(np.array(PAPER) * (1 - t) + np.array(PAPER2) * t, w, 1).astype(np.uint8)).convert("RGBA")
        z = w / body.width * zoom * .8
        face = body.convert("RGBa").resize((round(body.width * z), round(body.height * z)), Image.LANCZOS).convert("RGBA")
        layer = Image.new("RGBA", TICKET, (0, 0, 0, 0))
        layer.paste(face, (round(w / 2 - face.width * cx), round(h / 2 - face.height * cy)))
        card.alpha_composite(layer)
        out.paste(card, (k * w, C * 2))
    return out
