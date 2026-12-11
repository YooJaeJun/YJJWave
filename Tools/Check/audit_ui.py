# -*- coding: utf-8 -*-
"""게임이 스크린샷과 같이 남긴 그리기 기록(Saved/Screenshots/*.json)으로 화면을 검사한다.

  python Tools/Check/audit_ui.py            # 기록 전부 검사, 표시한 사진은 Saved/Screenshots/Audit/
  python Tools/Check/audit_ui.py Play_Pot   # 이름에 이 글자가 든 화면만
  python Tools/Check/audit_ui.py --art      # 그림 파일 자체의 도트 격자도 검사

깨짐(빨강): 화면 밖, 칸 밖으로 튀어나옴, 글자끼리 겹침, 도트가 정수배가 아님, 찌그러짐, 격자 없는 배경
경고(노랑): 여백 좁음, 나란한 칸 간격 다름, 가운데 정렬 어긋남, 빈 공간 많음, 전장 유닛 도트 크기 다름, 흐릿한 확대
기준 수치는 아래 상수 한 곳에 모아 둔다.
"""
import csv
import glob
import json
import os
import sys

from PIL import Image, ImageDraw

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SHOTS = os.path.join(ROOT, "Saved", "Screenshots")
OUT = os.path.join(SHOTS, "Audit")
DATA = os.path.join(ROOT, "Content", "YJJWave", "Data")
ART = os.path.join(ROOT, "Content", "YJJWave", "Art")

# ---- 기준 (화면 1080 줄 기준 px, 화면 크기에 비례해 늘린다) ----
OVERFLOW_PX = 2.0          # 이만큼 넘게 칸 밖이면 튀어나옴
MIN_PAD_PX = 6.0           # 칸 테두리와 내용 사이 최소 여백
GAP_TOLERANCE_PX = 2.0     # 나란한 칸 간격 차이 허용
CENTER_MIN_PX = 3.0        # 가운데 정렬 어긋남으로 볼 최소 차이
CENTER_MAX_RATIO = 0.12    # 칸 너비의 이 비율보다 크게 어긋나면 일부러 다른 곳 가운데로 본다
EMPTY_RATIO = 0.40         # 내용이 칸 안쪽의 이 비율보다 적으면 빈 공간 많음
EMPTY_MIN_SCREEN = 0.04    # 화면의 이 비율보다 큰 칸만 빈 공간 검사
TEXT_TRIM_TOP = 0.22       # 글자 측정 상자에서 위 줄간격 몫 (실제 글자 몸통만 본다)
TEXT_TRIM_BOTTOM = 0.20
TEXT_OVERLAP = 0.10        # 글자끼리 작은 쪽 넓이의 이 비율 넘게 겹치면 깨짐
TEXT_ON_ICON = 0.30        # 글자가 그림과 이 비율 넘게 겹치면 경고
DOT_EPS = 0.06             # 도트 px 가 정수에서 이만큼 넘게 벗어나면 정수배 아님
STRETCH_EPS = 0.03         # 가로·세로 배율 차이 허용
BLUR_DOT = 1.25            # 점 샘플링 없이 도트 하나가 이보다 크면 흐릿함
UNIT_DOT_RANGE = (0.85, 1.18)  # 전장 유닛 도트 / 졸병 도트 허용 범위
BASE_UNIT = "Grunt"
GRID_EDGE = 24             # 도트 격자 추정: 이웃 색 차이
GRID_MIN_EDGES = 40
GRID_SCORE = 0.8
GRID_MAX_DOT = 8
SKIP_TEXTURES = {"Fx"}     # 빛·연기 효과는 칸 검사에서 뺀다
RED = (255, 40, 40)
YELLOW = (255, 210, 0)
BREAK = "깨짐"
WARN = "경고"


def read_kv(name):
    with open(os.path.join(DATA, name), encoding="utf-8-sig") as f:
        return {r[0]: r[1] for r in csv.reader(f) if len(r) > 1}


def num(text, default=0.0):
    try:
        return float(text)
    except (TypeError, ValueError):
        return default


LAYOUT = read_kv("UILayout.csv")
with open(os.path.join(DATA, "Units.csv"), encoding="utf-8-sig") as f:
    UNITS = list(csv.DictReader(f))
TEX_SIZE = {}


def tex_size(name):
    if name not in TEX_SIZE:
        path = os.path.join(ART, name + ".png")
        TEX_SIZE[name] = Image.open(path).size if os.path.exists(path) else None
    return TEX_SIZE[name]


def unit_dot_for_row(row):
    for u in UNITS:
        if num(u["AtlasRow"], -1) == row:
            return num(u["Dot"], 1) or 1
    return None


def art_dot(item):
    """그림 한 도트가 텍스처 몇 칸인지 (모르면 None)"""
    name = item.get("name", "")
    if name == "UI":
        return num(LAYOUT.get("UiDot"), 1)
    if name == "Buildings":
        return num(LAYOUT.get("BuildingDot"), 1)
    if name == "Units":
        size = tex_size("Units")
        cell = num(LAYOUT.get("UnitCell"), 128)
        if size:
            return unit_dot_for_row(int(round(item["uv"][1] * size[1] / cell)))
    if name.startswith("Big_"):
        for u in UNITS:
            if "Big_" + u["Name"] == name:
                return num(u["BigDot"], 1) or 1
    return GRID_CACHE.get(name)


# ---- 그림 파일 도트 격자 추정 (구역마다 색이 바뀌는 자리가 몇 칸 간격인지) ----
GRID_CACHE = {}


def grid_blocks(path):
    import numpy as np
    a = np.asarray(Image.open(path).convert("RGBA")).astype(np.int16)
    h, w, _ = a.shape
    block = max(w // 16, 32)
    dx = (np.abs(a[:, 1:, :3] - a[:, :-1, :3]).sum(2) > GRID_EDGE) & (a[:, 1:, 3] > 0)
    dy = (np.abs(a[1:, :, :3] - a[:-1, :, :3]).sum(2) > GRID_EDGE) & (a[1:, :, 3] > 0)
    out = []
    for y in range(0, h - block + 1, block):
        row = []
        for x in range(0, w - block + 1, block):
            cx = np.nonzero(dx[y:y + block, x:x + block - 1])[1] + x + 1
            cy = np.nonzero(dy[y:y + block - 1, x:x + block])[0] + y + 1
            if len(cx) + len(cy) < GRID_MIN_EDGES:
                row.append(0)
                continue
            best = 1
            for n in range(2, GRID_MAX_DOT + 1):
                sx = np.bincount(cx % n, minlength=n).max() / max(len(cx), 1)
                sy = np.bincount(cy % n, minlength=n).max() / max(len(cy), 1)
                if min(sx, sy) > GRID_SCORE:
                    best = n
            row.append(best)
        out.append(row)
    return out, block


def check_art(names):
    """배경 같은 큰 그림: 도트 격자가 없거나 구역마다 다르면 깨짐"""
    issues = []
    for name in names:
        path = os.path.join(ART, name + ".png")
        if not os.path.exists(path):
            continue
        blocks, size = grid_blocks(path)
        found = [v for r in blocks for v in r if v]
        if not found:
            continue
        common = max(set(found), key=found.count)
        GRID_CACHE[name] = common if common > 1 else None
        odd = sum(1 for v in found if v != common)
        if common == 1:
            issues.append((BREAK, f"{name}.png: 도트 격자가 없음 (늘리거나 줄여 찍어 도트가 뭉개진 그림)"))
        elif odd > len(found) * 0.1:
            issues.append((BREAK, f"{name}.png: 구역 {odd}/{len(found)} 곳이 도트 {common} 이 아님 (해상도 섞임)"))
    return issues


# ---- 화면 검사 ----
TEX_IMAGE = {}
VISIBLE = {}


def visible_rect(item):
    """그림 칸 중 실제로 보이는(투명 아닌) 부분의 화면 사각형. 모르면 칸 전체"""
    name = item.get("name")
    x0, y0 = item["min"]
    x1, y1 = item["max"]
    tx, ty = item.get("texel", (0, 0))
    if not name or tx <= 0 or ty <= 0:
        return x0, y0, x1, y1
    if name not in TEX_IMAGE:
        path = os.path.join(ART, name + ".png")
        TEX_IMAGE[name] = Image.open(path).convert("RGBA") if os.path.exists(path) else None
    im = TEX_IMAGE[name]
    if im is None:
        return x0, y0, x1, y1
    u = round(item["uv"][0] * im.size[0])
    v = round(item["uv"][1] * im.size[1])
    cw = round((x1 - x0) / tx)
    ch = round((y1 - y0) / ty)
    key = (name, u, v, cw, ch)
    if key not in VISIBLE:
        VISIBLE[key] = im.crop((u, v, u + cw, v + ch)).getchannel("A").point(lambda a: 255 if a > 24 else 0).getbbox()
    box = VISIBLE[key]
    if not box:
        return x0, y0, x0, y0
    # 좌우 뒤집힘은 기록에 없으니 가로는 양쪽 여백 중 작은 쪽으로 넉넉히 잡는다
    left, right = box[0], cw - box[2]
    side = min(left, right)
    return x0 + side * tx, y0 + box[1] * ty, x1 - side * tx, y0 + box[3] * ty


def rect(item, text_trim=True):
    if item["k"] == "quad" and text_trim:
        return visible_rect(item)
    x0, y0 = item["min"]
    x1, y1 = item["max"]
    if text_trim and item["k"] == "text":
        h = y1 - y0
        y0 += h * TEXT_TRIM_TOP
        y1 -= h * TEXT_TRIM_BOTTOM
    return x0, y0, x1, y1


def area(r):
    return max(r[2] - r[0], 0) * max(r[3] - r[1], 0)


def inter(a, b):
    return (max(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), min(a[3], b[3]))


def contains_point(r, x, y):
    return r[0] <= x <= r[2] and r[1] <= y <= r[3]


def label(item):
    at = "(%d,%d)" % (round(item["min"][0]), round(item["min"][1]))
    if item["k"] == "text":
        return "글자 '" + item.get("text", "")[:16] + "'" + at
    if item["k"] == "unit":
        return "유닛 " + item.get("name", "")
    if item["k"] == "panel":
        return "칸%s %dx%d" % (at, round(item["max"][0] - item["min"][0]), round(item["max"][1] - item["min"][1]))
    if item["k"] == "box":
        return "막대" + at
    return "그림 " + item.get("name", "") + at


def audit(path):
    with open(path, encoding="utf-8") as f:
        data = json.load(f)
    w, h = data["screen"]
    s = h / 1080.0
    items = data["items"]
    ui = [i for i in items if not i.get("world")]
    issues = []

    def add(kind, msg, *its):
        issues.append((kind, msg, [rect(i) for i in its]))

    # 부모 칸: 먼저 그려졌고 가운데를 품는 가장 작은 칸
    panels = [(n, i) for n, i in enumerate(items) if i["k"] == "panel" and not i.get("world")]
    parent = {}
    for n, i in enumerate(items):
        if i.get("world"):
            continue
        r = rect(i)
        cx, cy = (r[0] + r[2]) / 2, (r[1] + r[3]) / 2
        best = None
        for pn, p in panels:
            if pn >= n or p is i:
                continue
            pr = rect(p)
            if contains_point(pr, cx, cy) and area(pr) > area(r) and (best is None or area(pr) < area(rect(best))):
                best = p
        if best is not None:
            parent[id(i)] = best

    for i in ui:
        if i.get("name") in SKIP_TEXTURES:
            continue
        r = rect(i)
        # 화면 밖
        if r[0] < -OVERFLOW_PX * s or r[1] < -OVERFLOW_PX * s or r[2] > w + OVERFLOW_PX * s or r[3] > h + OVERFLOW_PX * s:
            if area(r) < w * h * 0.9:
                add(BREAK, f"{label(i)} 가 화면 밖으로 나감", i)
        p = parent.get(id(i))
        if p is None:
            continue
        pr = rect(p)
        over = max(pr[0] - r[0], pr[1] - r[1], r[2] - pr[2], r[3] - pr[3])
        if over > OVERFLOW_PX * s:
            add(BREAK, f"{label(i)} 가 칸 밖으로 {over:.0f}px 튀어나옴", i, p)
            continue
        pad = min(r[0] - pr[0], r[1] - pr[1], pr[2] - r[2], pr[3] - r[3])
        if i["k"] != "panel" and pad < MIN_PAD_PX * s:
            add(WARN, f"{label(i)} 와 칸 테두리 여백 {max(pad, 0):.0f}px (최소 {MIN_PAD_PX * s:.0f})", i)
        # 가운데 정렬
        if i["k"] == "text" and abs(i.get("align", -1) - 0.5) < 1e-3:
            d = (r[0] + r[2]) / 2 - (pr[0] + pr[2]) / 2
            if CENTER_MIN_PX * s < abs(d) < (pr[2] - pr[0]) * CENTER_MAX_RATIO:
                add(WARN, f"{label(i)} 가 칸 가운데에서 {d:+.0f}px 어긋남", i)

    # 글자끼리 겹침, 글자와 그림 겹침
    texts = [i for i in ui if i["k"] == "text"]
    for a_i, a in enumerate(texts):
        ra = rect(a)
        for b in texts[a_i + 1:]:
            rb = rect(b)
            if a.get("text") == b.get("text") and abs(ra[0] - rb[0]) < 2 and abs(ra[1] - rb[1]) < 2:
                continue
            ov = area(inter(ra, rb))
            if ov > TEXT_OVERLAP * min(area(ra), area(rb)):
                add(BREAK, f"{label(a)} 와 {label(b)} 가 겹침", a, b)
    sprites = [i for i in ui if i["k"] == "quad" and i.get("name") not in SKIP_TEXTURES and area(rect(i)) < w * h * 0.25]
    for t in texts:
        rt = rect(t)
        for q in sprites:
            if area(inter(rt, rect(q))) > TEXT_ON_ICON * area(rt):
                add(WARN, f"{label(t)} 가 {label(q)} 위에 겹침", t, q)
                break

    # 나란한 칸 간격
    groups = {}
    for pn, p in panels:
        key = id(parent.get(id(p)))
        groups.setdefault(key, []).append(p)
    for sibs in groups.values():
        for axis in (0, 1):
            other = 1 - axis
            lines = {}
            for p in sibs:
                r = rect(p)
                k = (round(r[other] / 2), round((r[other + 2] - r[other]) / 2))
                lines.setdefault(k, []).append(r)
            for rs in lines.values():
                if len(rs) < 3:
                    continue
                rs.sort(key=lambda r: r[axis])
                gaps = [b[axis] - a[axis + 2] for a, b in zip(rs, rs[1:])]
                if max(gaps) - min(gaps) > GAP_TOLERANCE_PX * s:
                    issues.append((WARN, f"나란한 칸 {len(rs)}개 간격이 다름: " + ", ".join(f"{g:.0f}" for g in gaps), rs))

    # 빈 공간
    children = {}
    for i in ui:
        p = parent.get(id(i))
        if p is not None and i.get("name") not in SKIP_TEXTURES:
            children.setdefault(id(p), []).append(rect(i))
    for pn, p in panels:
        pr = rect(p)
        if area(pr) < w * h * EMPTY_MIN_SCREEN or id(p) not in children:
            continue
        rs = children[id(p)]
        used = area((min(r[0] for r in rs), min(r[1] for r in rs), max(r[2] for r in rs), max(r[3] for r in rs)))
        if used < area(pr) * EMPTY_RATIO:
            add(WARN, f"칸 안 내용이 {used / area(pr) * 100:.0f}% 만 차지 (빈 공간 많음)", p)

    # 도트
    for i in items:
        if i["k"] != "quad" or i.get("name") in SKIP_TEXTURES or "texel" not in i:
            continue
        tx, ty = i["texel"]
        if tx <= 0 or ty <= 0:
            continue
        if not i.get("world") and area(rect(i)) > 4 * s * s and abs(tx - ty) / max(tx, ty) > STRETCH_EPS:
            add(BREAK, f"{label(i)} 가로·세로 배율 다름 {tx:.2f}/{ty:.2f} (찌그러짐)", i)
            continue
        dot = art_dot(i)
        if not dot:
            continue
        px = tx * dot
        if i.get("point") and px >= 1 and abs(px - round(px)) > DOT_EPS:
            add(BREAK, f"{label(i)} 도트 하나가 {px:.2f}px (정수배 아님)", i)
        elif not i.get("point") and px > BLUR_DOT and not i.get("world"):
            add(WARN, f"{label(i)} 도트 하나가 {px:.2f}px 로 흐릿하게 확대", i)
    for p in (p for _, p in panels):
        if "texel" in p:
            px = p["texel"][0] * num(LAYOUT.get("UiDot"), 1)
            if px >= 1 and abs(px - round(px)) > DOT_EPS:
                add(BREAK, f"칸 테두리 도트 하나가 {px:.2f}px (정수배 아님)", p)
                break
    units = {i["name"]: i for i in items if i["k"] == "unit"}
    base = units.get(BASE_UNIT)
    if base:
        for name, u in units.items():
            ratio = u["dot"] / base["dot"]
            if not UNIT_DOT_RANGE[0] <= ratio <= UNIT_DOT_RANGE[1]:
                add(WARN, f"유닛 {name} 도트 {u['dot']:.2f}px, 졸병 {base['dot']:.2f}px 의 {ratio:.2f}배", u)
    return data, issues


def draw(png, issues, out):
    im = Image.open(png).convert("RGB")
    d = ImageDraw.Draw(im)
    for n, (kind, msg, rs) in enumerate(issues, 1):
        color = RED if kind == BREAK else YELLOW
        for r in rs[:1]:
            d.rectangle([r[0], r[1], r[2], r[3]], outline=color, width=3)
            d.text((r[0] + 2, r[1] + 2), str(n), fill=color)
    im.save(out)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    os.makedirs(OUT, exist_ok=True)
    art_issues = check_art(["WorldMap", "Ground", "Ground_Graveyard", "Ground_Mountain", "Title"])
    total = {BREAK: 0, WARN: 0}
    for kind, msg in art_issues:
        total[kind] += 1
        print(f"[{kind}] {msg}")
    for path in sorted(glob.glob(os.path.join(SHOTS, "*.json"))):
        name = os.path.splitext(os.path.basename(path))[0]
        if args and not any(a in name for a in args):
            continue
        _, issues = audit(path)
        # 같은 문장은 한 번만
        seen, uniq = set(), []
        for it in issues:
            if it[1] not in seen:
                seen.add(it[1])
                uniq.append(it)
        uniq.sort(key=lambda it: it[0] != BREAK)
        b = sum(1 for it in uniq if it[0] == BREAK)
        total[BREAK] += b
        total[WARN] += len(uniq) - b
        print(f"\n== {name}: 깨짐 {b}, 경고 {len(uniq) - b}")
        for n, (kind, msg, _) in enumerate(uniq, 1):
            print(f"  {n:2d} [{kind}] {msg}")
        png = os.path.join(SHOTS, name + ".png")
        if os.path.exists(png) and uniq:
            draw(png, uniq, os.path.join(OUT, name + ".png"))
    print(f"\nUI 검사(실제 화면): 깨짐 {total[BREAK]}, 경고 {total[WARN]}  표시한 사진: {OUT}")
    return 1 if total[BREAK] else 0


if __name__ == "__main__":
    sys.exit(main())
