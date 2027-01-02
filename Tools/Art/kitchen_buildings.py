"""국밥집 물건으로 지은 건물 (사용자 승인 2026-12-29): 병영 열, 빈 터, 우리 성, 적 진지 넷.

그림 재료는 AI/Approved/Build_<이름>.png (승인된 시안) 또는 drawn_props.py 의 손그림.
금 간 성과 무너진 성은 이 파일이 성 그림에서 만든다. generate_art.py 의 buildings_atlas 와 big_atlas 가 불러 쓴다.
"""
import os
import random

from PIL import Image, ImageDraw

import drawn_props

APPROVED = os.path.join(os.path.dirname(os.path.abspath(__file__)), "AI", "Approved")
# Buildings.png 칸 (Buildings.csv AtlasCol) → 그림
COLUMNS = {0: "Kong", 1: "Pa", 2: "Tofu", 3: "Mu", 8: "Vet", 9: "Gen", 10: "Depot", 11: "Bone", 12: "Drum", 13: "Cata", 16: "Chili", 17: "Garlic", 18: "Bean", 19: "Onion"}
PLAIN = {5: "Pour"}      # 깃발 없는 칸: 하늘에서 붓는 솥
CAMPS = {"BeastDen": "Den", "BeastTower": "Nest", "BoneTent": "Tent", "BoneTower": "Spire"}
INK = (22, 19, 18, 255)
RED = (208, 38, 28, 255)
SUPER = 4              # 이만큼 크게 그려 줄인다 (선이 매끈하게)
PENNANT = 0.13         # 강화 깃발 크기 (칸 비율)
CAMP_FILL = {"BeastDen": 0.92, "BeastTower": 0.7, "BoneTent": 0.92, "BoneTower": 0.6}   # 칸 안 그림 너비 상한


_drawn = {}


def source(name):
    if name in drawn_props.BUILDINGS:      # 손그림 붓으로 그린 건물
        if name not in _drawn:
            _drawn[name] = drawn_props.drawn(drawn_props.BUILDINGS[name])
        return _drawn[name].copy()
    return Image.open(os.path.join(APPROVED, "Build_%s.png" % name)).convert("RGBA")


def pennants(cell, tier, size):
    """강화 단계: 지붕 위 빨간 깃발 tier 개"""
    if not tier:
        return cell
    k, box = SUPER, cell.getbbox()
    layer = Image.new("RGBA", (size * k, size * k), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    s = size * PENNANT * k
    line = max(int(size * k * 0.012), 1)
    alpha = cell.getchannel("A")
    for i in range(tier):
        x = size * k / 2 + (i - (tier - 1) / 2 - 0.35) * s * 1.05
        column = alpha.crop((int(x / k) - 2, 0, int(x / k) + 3, size)).point(lambda v: 255 if v > 128 else 0).getbbox()
        y0 = max((column or box)[1] * k - s * 0.55, line)   # 그 자리 지붕 높이에 꽂는다
        d.line([(x, y0), (x, y0 + s * 1.25)], fill=INK, width=int(line * 1.5))
        d.polygon([(x, y0), (x + s * 0.85, y0 + s * 0.32), (x, y0 + s * 0.66)], fill=RED)
        d.line([(x, y0), (x + s * 0.85, y0 + s * 0.32), (x, y0 + s * 0.66), (x, y0)], fill=INK, width=line, joint="curve")
    cell.alpha_composite(layer.convert("RGBa").resize((size, size), Image.LANCZOS).convert("RGBA"))
    return cell


def _foot(name):
    """Units.csv 에 적힌 발 자리 (칸 비율)"""
    import csv
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content", "YJJWave", "Data", "Units.csv")
    with open(path, encoding="utf-8-sig", newline="") as f:
        row = next(r for r in csv.DictReader(f) if r["Name"] == name)
    return float(row["FootX"]), float(row["FootY"])


def camp_cell(name, cell):
    """적 진지 한 칸: 밑동 가운데를 Units.csv 의 발 자리에"""
    from generate_art import _place_grounded
    foot_x, foot_y = _foot(name)
    img = _place_grounded(source(CAMPS[name]), cell, CAMP_FILL[name], foot_y - 0.02, foot_y)
    out = Image.new("RGBA", (cell, cell), (0, 0, 0, 0))
    out.paste(img, (round((foot_x - 0.5) * cell), 0))
    return out


CASTLE_CELL = (820, 1024)     # Castle.png 한 칸 (UILayout CastleAspect = 너비/높이)
CASTLE_FILL, CASTLE_FOOT = 0.94, 0.965   # 성 높이 (칸 비율), 바닥 자리 (UILayout CastleAnchor)


def _jagged(rng, points, rough):
    """꺾인 선: 점 사이를 잘게 나눠 흔든다"""
    out = []
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        n = max(int(max(abs(x1 - x0), abs(y1 - y0)) / 26), 1)
        out += [(x0 + (x1 - x0) * i / n + (rng.uniform(-rough, rough) if i else 0), y0 + (y1 - y0) * i / n + (rng.uniform(-rough, rough) if i else 0)) for i in range(n)]
    return out + [points[-1]]


def _stone(d, rng, x, y, w, h, fill, line):
    """떨어진 돌 하나: 모서리가 이지러진 네모 + 아래 그늘"""
    pts = [(x - w / 2 + rng.uniform(0, w * .12), y - h), (x + w / 2 - rng.uniform(0, w * .2), y - h + rng.uniform(0, h * .2)), (x + w / 2, y - h * .1), (x - w / 2, y)]
    d.polygon(pts, fill=fill)
    dark = tuple(int(c * .78) for c in fill[:3]) + (255,)
    d.polygon([(pts[3][0], y - h * .28), (pts[2][0], y - h * .36), pts[2], pts[3]], fill=dark)
    d.line(pts + pts[:2], fill=INK, width=line, joint="curve")


def castle():
    """우리 성 세 칸: 성함 · 금 감 · 무너짐"""
    art = source("Castle")
    art = art.crop(art.getbbox())
    w, h = art.size
    stone, slate = (236, 228, 208, 255), (84, 84, 86, 255)
    # 금 감: 성벽과 탑에 굵은 금, 성가퀴 몇 개가 빠지고 아래에 돌이 떨어져 있다
    rng = random.Random(7)
    hurt = art.copy()
    hole = Image.new("L", (w, h), 255)
    hd = ImageDraw.Draw(hole)
    bites = [_jagged(rng, [(590, 680), (606, 742), (668, 756), (735, 738), (752, 680)], 7), _jagged(rng, [(112, 680), (120, 728), (186, 744), (200, 680)], 6)]
    for bite in bites:
        hd.polygon(bite, fill=0)
    hurt.putalpha(Image.composite(hurt.getchannel("A"), Image.new("L", (w, h), 0), hole))
    d = ImageDraw.Draw(hurt)
    for bite in bites:
        d.line([p for p in bite if p[1] > 704], fill=INK, width=7, joint="curve")
    for points, width in (([(640, 752), (612, 830), (660, 905), (628, 990), (652, 1060)], 10), ([(612, 830), (560, 868)], 6), ([(660, 905), (716, 940)], 6),
                          ([(150, 742), (176, 820), (128, 900), (160, 985)], 9), ([(176, 820), (226, 856)], 6),
                          ([(420, 392), (388, 470), (436, 540), (404, 640)], 9), ([(388, 470), (330, 500)], 6), ([(436, 540), (492, 566)], 6)):
        d.line(_jagged(rng, points, 6), fill=INK, width=width, joint="curve")
    for x, size, fill in ((600, 74, stone), (676, 92, slate), (742, 60, stone), (120, 78, stone), (190, 56, slate)):
        _stone(d, rng, x, h - 2, size, size * .62, fill, 6)
    # 무너짐: 아래 벽만 들쭉날쭉 남고 돌무더기 위에 솥뚜껑과 깃발이 쓰러져 있다
    rng = random.Random(21)
    ruin = art.copy()
    edge = _jagged(rng, [(0, 860), (70, 832), (150, 950), (250, 1000), (400, 1040), (520, 1010), (620, 960), (690, 850), (760, 812), (w, 850)], 14)
    keep = Image.new("L", (w, h), 0)
    ImageDraw.Draw(keep).polygon(edge + [(w, h), (0, h)], fill=255)
    ruin.putalpha(Image.composite(ruin.getchannel("A"), Image.new("L", (w, h), 0), keep))
    d = ImageDraw.Draw(ruin)
    inside = [p for p in edge if 18 < p[0] < w - 18]
    d.line(inside, fill=INK, width=9, joint="curve")
    for row, (y, n, size) in enumerate(((h - 96, 5, 96), (h - 48, 7, 104), (h - 2, 9, 110))):
        for i in range(n):
            x = w / 2 + (i - (n - 1) / 2) * size * .84 + rng.uniform(-14, 14)
            x = min(max(x, size * .56), w - size * .56)
            _stone(d, rng, x, y + rng.uniform(-8, 0), size * rng.uniform(.8, 1.05), size * rng.uniform(.5, .68), slate if (i * 3 + row) % 5 == 0 else stone, 7)
    lid = art.crop((150, 150, w - 150, 352))
    px = lid.load()
    for y in range(145, lid.height):      # 뚜껑 아래로 딸려 온 밝은 탑 돌은 어두운 속으로
        for x in range(lid.width):
            inner = 196 - 40 * (x / lid.width * 2 - 1) ** 2
            if y > inner:
                px[x, y] = (0, 0, 0, 0)
            elif px[x, y][3] and min(px[x, y][:3]) > 105:
                px[x, y] = (38, 36, 36, 255)
    lid = lid.rotate(-17, resample=Image.BICUBIC, expand=True)
    ruin.alpha_composite(lid, (int(w / 2 - lid.width / 2 + 10), h - 120 - lid.height + 46))
    cw, ch = CASTLE_CELL
    k = ch * CASTLE_FILL / h
    sheet = Image.new("RGBA", (cw * 3, ch), (0, 0, 0, 0))
    for i, img in enumerate((art, hurt, ruin)):
        small = img.convert("RGBa").resize((round(w * k), round(h * k)), Image.LANCZOS).convert("RGBA")
        sheet.alpha_composite(small, (i * cw + (cw - small.width) // 2, round(ch * CASTLE_FOOT) - small.height))
    return sheet
