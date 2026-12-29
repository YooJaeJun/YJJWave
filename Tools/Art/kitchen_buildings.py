"""국밥집 물건으로 지은 건물 (사용자 승인 2026-12-29): 병영 열, 빈 터, 성문 탑, 세로 성벽, 적 진지 넷.

그림 재료는 AI/Approved/Build_<이름>.png (Tools/Art/AI/building_order.py 로 주문한 뒤 바탕을 걷은 것).
세로 성벽은 이 파일이 코드로 그린다. generate_art.py 의 buildings_atlas 와 big_atlas 가 불러 쓴다.
"""
import os
import random

from PIL import Image, ImageDraw

APPROVED = os.path.join(os.path.dirname(os.path.abspath(__file__)), "AI", "Approved")
# Buildings.png 칸 (Buildings.csv AtlasCol) → 그림
COLUMNS = {0: "Kong", 1: "Pa", 2: "Tofu", 3: "Mu", 8: "Vet", 9: "Gen", 10: "Depot", 11: "Bone", 12: "Drum", 13: "Cata"}
CAMPS = {"BeastDen": "Den", "BeastTower": "Nest", "BoneTent": "Tent", "BoneTower": "Spire"}
INK = (22, 19, 18, 255)
RED = (208, 38, 28, 255)
CREAM, SLATE, SLATE_DARK, FLOOR, SEAM = (250, 244, 224, 255), (96, 98, 102, 255), (66, 68, 72, 255), (176, 168, 150, 255), (116, 108, 94, 255)
SUPER = 4              # 이만큼 크게 그려 줄인다 (선이 매끈하게)
PENNANT = 0.13         # 강화 깃발 크기 (칸 비율)
CAMP_FILL = {"BeastDen": 0.92, "BeastTower": 0.7, "BoneTent": 0.92, "BoneTower": 0.6}   # 칸 안 그림 너비 상한


def source(name):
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
    y0 = max(box[1] * k - s * 0.55, line)
    for i in range(tier):
        x = size * k / 2 + (i - (tier - 1) / 2 - 0.35) * s * 1.05
        d.line([(x, y0), (x, y0 + s * 1.25)], fill=INK, width=int(line * 1.5))
        d.polygon([(x, y0), (x + s * 0.85, y0 + s * 0.32), (x, y0 + s * 0.66)], fill=RED)
        d.line([(x, y0), (x + s * 0.85, y0 + s * 0.32), (x, y0 + s * 0.66), (x, y0)], fill=INK, width=line, joint="curve")
    cell.alpha_composite(layer.convert("RGBa").resize((size, size), Image.LANCZOS).convert("RGBA"))
    return cell


def _merlons(d, k, x0, x1, y0, y1, first, period, tall, line):
    """양옆 성가퀴 줄: 미색 돌 위에 먹회색 이가 일정하게"""
    d.rectangle([x0, y0, x1, y1], fill=CREAM)
    y = first
    while y < y1:
        a, b = max(y, y0), min(y + tall, y1)
        if b > a:
            d.rectangle([x0, a, x1, b], fill=SLATE)
            d.rectangle([x0, max(b - tall * 0.2, a), x1, b], fill=SLATE_DARK)
            for edge in (y, y + tall):
                if y0 <= edge <= y1:
                    d.line([(x0, edge), (x1, edge)], fill=INK, width=line)
        y += period
    for x in (x0 + line // 2, x1 - line // 2):
        d.line([(x, y0), (x, y1)], fill=INK, width=line)


def wall_strip(size, top_h, bottom_h, ground, face):
    """세로 성벽 칸 셋: 몸통 (위아래 이음매 없음) · 아래 끝 (정면이 보인다) · 위 끝 (닫힌 끝). 숫자는 UILayout WallStrip* 과 같게"""
    k = SUPER
    n = size * k
    line = round(n * 0.024)
    side = round(n * 0.165)
    period, tall = n // 2, round(n * 0.25)
    rnd = random.Random(2)
    floor = Image.new("RGBA", (n, n), FLOOR)
    d = ImageDraw.Draw(floor)
    courses = 4
    for i in range(courses):
        y = round((i + 0.5) * n / courses)
        x = round(n * rnd.uniform(0.35, 0.65))
        d.line([(side, y), (n - side, y)], fill=SEAM, width=line // 2)
        d.line([(x, y), (x, min(y + n // courses, n))], fill=SEAM, width=line // 2)
        if y + n // courses > n:
            d.line([(x, 0), (x, y + n // courses - n)], fill=SEAM, width=line // 2)
    d.rectangle([side, 0, side + round(n * 0.05), n], fill=(136, 129, 114, 255))
    middle = floor.copy()
    d = ImageDraw.Draw(middle)
    for x0 in (0, n - side):
        _merlons(d, k, x0, x0 + side, 0, n, n // 8, period, tall, line)

    def bricks(d, y0, y1):
        d.rectangle([0, y0, n - 1, y1], fill=CREAM)
        rows = 4
        h = (y1 - y0) / rows
        for r in range(rows):
            if r % 2:
                d.rectangle([0, y0 + r * h, n - 1, y0 + (r + 1) * h], fill=SLATE)
            for c in range(4):
                x = (c + (0.5 if r % 2 else 0)) * n / 3.5
                d.line([(x, y0 + r * h), (x, y0 + (r + 1) * h)], fill=INK, width=line // 2)
            d.line([(0, y0 + r * h), (n, y0 + r * h)], fill=INK, width=line // 2 if r else line)

    def teeth(d, y0, y1):
        # 정면 성가퀴: 이 셋
        d.rectangle([0, (y0 + y1) / 2, n - 1, y1], fill=SLATE)
        w = n / 5
        for c in range(3):
            d.rectangle([c * 2 * w, y0, (c * 2 + 1) * w - 1, y1], fill=SLATE, outline=INK, width=line)
        d.line([(0, y1), (n, y1)], fill=INK, width=line)

    bottom = middle.copy()
    d = ImageDraw.Draw(bottom)
    gy = round(n * ground)
    top = gy - round(n * face)
    bricks(d, top, gy)
    teeth(d, top - round(n * 0.11), top + round(n * 0.05))
    d.rectangle([0, top, n - 1, gy], outline=INK, width=line)
    bottom.paste((0, 0, 0, 0), (0, gy + 1, n, n))
    head = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    h = round(n * top_h)
    # 위 끝은 아래에서 몸통과 무늬가 이어져야 한다: 몸통의 아래쪽을 그대로 쓴다
    head.paste(middle.crop((0, n - h, n, n)), (0, 0))
    teeth(ImageDraw.Draw(head), 0, round(n * 0.17))
    ImageDraw.Draw(head).line([(0, line // 2), (0, line // 2)], fill=INK, width=line)
    return [im.convert("RGBa").resize((size, size), Image.LANCZOS).convert("RGBA") for im in (middle, bottom, head)]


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
