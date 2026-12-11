"""유닛 그림 검사 (그림을 만들 때 통과시키는 검사, 화면 검사가 아님).

기준은 쫄병(Grunt). 숫자를 바꿔 맞추지 말고, 탈락한 그림은 그 크기로 새로 그린다.

  python Tools/Check/check_sprites.py                 # Units.png / Big_*.png 에 들어간 유닛 전부
  python Tools/Check/check_sprites.py --draft a.png   # 넣기 전 시안 (1px = 도트 하나, 투명 배경)

시안은 자홍(#FF00FF) 배경으로 생성한다. 흰 배경으로 받으면 흰 몸과 남은 배경을 숫자로 가를 수 없다
(활·팔 사이에 갇힌 흰 배경이 그대로 남는다 — 옛 궁수). 자홍이면 남은 배경을 색으로 바로 잡는다.

검사 (탈락 = 고쳐야 넣는다, 경고 = 사람이 미리보기로 본다)
  탈락  도트 크기: 전장에서 도트 한 칸 크기가 쫄병과 다르다 (그림을 늘리거나 줄인 것)
  탈락  믹셀: 도트 칸 안에서 색이 갈린다 (도트 격자가 무너짐)
  탈락  반투명 픽셀
  탈락  배경 남음: 시안에 생성 배경색(자홍 계열)이 남았다 (--draft)
  경고  외곽선: 테두리 중 어두운 선 비율·선 두께가 쫄병과 많이 다르다
  경고  색: 공용 팔레트 밖 색, 색 수·밝기·채도가 쫄병과 많이 다르다
        (시안은 게임에 넣을 때 공용 팔레트로 바뀌므로, 바꾼 뒤 모습으로 보고 색이 얼마나 바뀌는지 알린다)
미리보기: Saved/SpriteCheck/ 에 전장 바닥 위 쫄병 옆에 실제 크기로 놓은 그림 (어울리는지는 사람이 본다)
"""
import argparse
import csv
import os
import sys
from collections import deque

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
ART = os.path.join(ROOT, "Content", "YJJWave", "Art")
UNITS_CSV = os.path.join(ROOT, "Content", "YJJWave", "Data", "Units.csv")
OUT_DIR = os.path.join(ROOT, "Saved", "SpriteCheck")
REFERENCE = "Grunt"
UNIT_CELL = 128                 # Units.png 한 칸 (generate_art UNIT_CELL)

DOT_SIZE_TOLERANCE = 0.05       # 전장 도트 크기가 쫄병과 이 비율 넘게 다르면 탈락
MIXEL_MAX_SHARE = 0.01          # 도트 칸 안에서 색이 갈린 칸 비율
SEMI_ALPHA_MAX = 0              # 반투명 픽셀 허용 개수
BG_KEY_MIN_DOTS = 1             # 시안에 남은 자홍 계열 도트가 이 수 이상이면 탈락
BG_KEY_RED_OVER_GREEN = 90      # 자홍 계열: 빨강 - 초록, 파랑 - 초록 이 이만큼 넘는다
BG_KEY_BLUE_OVER_GREEN = 60
PALETTE_SHIFT_WARN = 30         # 시안을 공용 팔레트로 바꿀 때 평균 색 변화(RGB 합)가 이보다 크면 경고
INK_LUMA = 70                   # 이보다 어두우면 외곽선 먹색
OUTLINE_COVER_DIFF = 0.25       # 테두리 중 먹선 비율이 쫄병과 이만큼 넘게 다르면 경고
OUTLINE_THICK_RATIO = 1.6       # 먹선 두께가 쫄병의 이 배 넘게 다르면 경고
PALETTE_DIST = 24               # 공용 팔레트 색과 이 거리(RGB 합) 넘게 떨어진 색은 팔레트 밖
PALETTE_OUT_MAX_SHARE = 0.02
COLOR_COUNT_RATIO = 2.0         # 색 수가 쫄병의 이 배를 넘으면 경고
TONE_DIFF = 0.18                # 평균 밝기·채도가 쫄병과 이만큼(0~1) 넘게 다르면 경고
PREVIEW_DOT_PX = 3              # 미리보기에서 쫄병 도트 하나 크기 (px)
PREVIEW_FONT = 26
PREVIEW_GAP = 16
PREVIEW_WIDTH = 2400            # 미리보기 한 줄 최대 너비
PREVIEW_GROUND = "Ground_Graveyard.png"

FAIL, WARN = "탈락", "경고"


def load_units():
    with open(UNITS_CSV, encoding="utf-8-sig", newline="") as f:
        return {r["Name"]: r for r in csv.DictReader(f)}


def world_dot(r):
    """전장에서 도트 한 칸 크기 (전장 단위). 큰 그림이 있으면 큰 그림 기준"""
    if int(r["BigRow"]) >= 0 and int(r["BigCell"]) > 0:
        return float(r["DrawSize"]) * int(r["BigDot"]) / int(r["BigCell"])
    return float(r["DrawSize"]) * int(r["Dot"]) / UNIT_CELL


def unit_cell(r):
    """유닛의 첫 칸 그림 (RGBA 배열)과 도트 크기(px)"""
    if int(r["BigRow"]) >= 0 and int(r["BigCell"]) > 0:
        path, cell, dot = os.path.join(ART, "Big_%s.png" % r["Name"]), int(r["BigCell"]), int(r["BigDot"])
        a = np.asarray(Image.open(path).convert("RGBA"))
        return a[0:cell, 0:cell], dot
    a = _units_png()
    row = int(r["AtlasRow"])
    strip = a[row * UNIT_CELL:(row + 1) * UNIT_CELL]
    for col in range(strip.shape[1] // UNIT_CELL):
        c = strip[:, col * UNIT_CELL:(col + 1) * UNIT_CELL]
        if c[..., 3].any():
            return c, int(r["Dot"])
    return strip[:, :UNIT_CELL], int(r["Dot"])


_units_cache = []


def _units_png():
    if not _units_cache:
        _units_cache.append(np.asarray(Image.open(os.path.join(ART, "Units.png")).convert("RGBA")))
    return _units_cache[0]


def to_dots(cell, dot):
    """dot px 칸마다 왼쪽 위 픽셀 → 도트 그림 (1px = 도트 하나)과 믹셀 비율"""
    H, W = cell.shape[0] // dot * dot, cell.shape[1] // dot * dot
    c = cell[:H, :W].astype(int)
    blocks = c.reshape(H // dot, dot, W // dot, dot, 4).transpose(0, 2, 1, 3, 4).reshape(H // dot, W // dot, dot * dot, 4)
    first = blocks[:, :, :1]
    split = (np.abs(blocks - first).sum(-1) > 0).any(-1)
    used = blocks[..., 3].max(-1) > 0
    share = split[used].mean() if used.any() else 0.0
    return blocks[:, :, 0].astype(np.uint8), float(share)


def components(mask):
    H, W = mask.shape
    lab = np.full((H, W), -1, int)
    sizes = []
    for y in range(H):
        for x in range(W):
            if mask[y, x] and lab[y, x] < 0:
                k = len(sizes)
                q = deque([(y, x)])
                lab[y, x] = k
                n = 0
                while q:
                    cy, cx = q.popleft()
                    n += 1
                    for ny, nx in ((cy + 1, cx), (cy - 1, cx), (cy, cx + 1), (cy, cx - 1)):
                        if 0 <= ny < H and 0 <= nx < W and mask[ny, nx] and lab[ny, nx] < 0:
                            lab[ny, nx] = k
                            q.append((ny, nx))
                sizes.append(n)
    return lab, sizes


def luma(rgb):
    return rgb[..., 0] * 0.3 + rgb[..., 1] * 0.59 + rgb[..., 2] * 0.11


def measure(d):
    """도트 그림 지표: 외곽선 먹선 비율·두께, 색 수, 밝기·채도, 흰 덩어리"""
    solid = d[..., 3] == 255
    rgb = d[..., :3].astype(int)
    p = np.pad(solid, 1)
    inner = p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]
    edge = solid & ~inner
    ink = (luma(rgb) < INK_LUMA) & solid
    cover = ink[edge].mean() if edge.any() else 0.0
    # 먹선 두께: 테두리 먹선 도트에서 안쪽으로 이어진 먹선 길이 (가로·세로 중 짧은 쪽)
    th = []
    for y, x in zip(*np.nonzero(edge & ink)):
        runs = []
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            ny, nx, n = y, x, 0
            while 0 <= ny < d.shape[0] and 0 <= nx < d.shape[1] and ink[ny, nx]:
                n += 1
                ny += dy
                nx += dx
            if n and not (0 <= y - dy < d.shape[0] and 0 <= x - dx < d.shape[1] and solid[y - dy, x - dx]):
                runs.append(n)
        if runs:
            th.append(min(runs))
    px = rgb[solid]
    colors = len({tuple(c) for c in px})
    mx, mn = px.max(-1), px.min(-1)
    sat = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1), 0).mean() if len(px) else 0.0
    val = (mx / 255.0).mean() if len(px) else 0.0
    return dict(cover=float(cover), thick=float(np.median(th)) if th else 0.0, colors=colors, sat=float(sat), val=float(val),
                height=int(solid.any(1).sum()))


def palette():
    sys.path.insert(0, os.path.join(ROOT, "Tools", "Art"))
    argv = sys.argv
    sys.argv = [argv[0]]
    try:
        import generate_art
        return np.asarray(generate_art.cached_palette(), float)
    finally:
        sys.argv = argv


def palette_out(d, pal):
    px = d[..., :3][d[..., 3] == 255].astype(float)
    if not len(px):
        return 0.0
    dist = np.abs(px[:, None] - pal[None]).sum(-1).min(1)
    return float((dist > PALETTE_DIST).mean())


def bg_key_left(d):
    """시안에 남은 자홍 계열 도트 수"""
    rgb = d[..., :3].astype(int)
    key = (rgb[..., 0] - rgb[..., 1] > BG_KEY_RED_OVER_GREEN) & (rgb[..., 2] - rgb[..., 1] > BG_KEY_BLUE_OVER_GREEN)
    return int((key & (d[..., 3] > 0)).sum())


def to_palette(d, pal):
    """게임에 넣을 때처럼 공용 팔레트로 (가장 가까운 색). 바뀐 그림과 평균 색 변화"""
    out = d.copy()
    solid = d[..., 3] > 0
    px = d[..., :3][solid].astype(float)
    if not len(px):
        return out, 0.0
    near = pal[np.abs(px[:, None] - pal[None]).sum(-1).argmin(1)]
    out[..., :3][solid] = np.clip(near, 0, 255).astype(np.uint8)
    return out, float(np.abs(near - px).sum(-1).mean())


def judge(name, d, mixel, ref, pal, dot_ratio=None, semi=0, key_left=0):
    out = []
    if dot_ratio is not None and abs(dot_ratio - 1) > DOT_SIZE_TOLERANCE:
        out.append((FAIL, "전장 도트 한 칸이 쫄병의 %.2f배 (%s)" % (dot_ratio, "도트가 굵다: 늘린 그림" if dot_ratio > 1 else "도트가 잘다: 쫄병보다 해상도가 높다")))
    if mixel > MIXEL_MAX_SHARE:
        out.append((FAIL, "믹셀: 도트 칸 %.0f%% 에서 색이 갈림" % (mixel * 100)))
    if semi > SEMI_ALPHA_MAX:
        out.append((FAIL, "반투명 픽셀 %d개" % semi))
    if key_left >= BG_KEY_MIN_DOTS:
        out.append((FAIL, "배경색(자홍 계열)이 %d 도트 남음" % key_left))
    m = measure(d)
    if abs(m["cover"] - ref["cover"]) > OUTLINE_COVER_DIFF:
        out.append((WARN, "외곽선 먹선 비율 %.0f%% (쫄병 %.0f%%)" % (m["cover"] * 100, ref["cover"] * 100)))
    if ref["thick"] and m["thick"] and max(m["thick"], ref["thick"]) / min(m["thick"], ref["thick"]) > OUTLINE_THICK_RATIO:
        out.append((WARN, "외곽선 두께 %.1f 도트 (쫄병 %.1f)" % (m["thick"], ref["thick"])))
    po = palette_out(d, pal)
    if po > PALETTE_OUT_MAX_SHARE:
        out.append((WARN, "공용 팔레트 밖 색 %.0f%%" % (po * 100)))
    if m["colors"] > ref["colors"] * COLOR_COUNT_RATIO:
        out.append((WARN, "색 %d개 (쫄병 %d개)" % (m["colors"], ref["colors"])))
    for key, label in (("val", "밝기"), ("sat", "채도")):
        if abs(m[key] - ref[key]) > TONE_DIFF:
            out.append((WARN, "평균 %s %.2f (쫄병 %.2f)" % (label, m[key], ref[key])))
    return out, m


def preview(items, ref_d, path):
    """전장 바닥 위에 쫄병과 나란히, 전장에서 그려지는 실제 크기 비율로 (쫄병 도트 하나 = PREVIEW_DOT_PX px).
    도트가 쫄병과 다른 그림은 게임처럼 정수배가 아닌 배율로 그려져 깨져 보인다 — 그게 탈락 사유다"""
    font = ImageFont.truetype(r"C:\Windows\Fonts\malgun.ttf", PREVIEW_FONT)
    ground = Image.open(os.path.join(ART, PREVIEW_GROUND)).convert("RGBA")

    def crop(img):
        ys = np.nonzero(img[..., 3].any(1))[0]
        xs = np.nonzero(img[..., 3].any(0))[0]
        return Image.fromarray(img[ys[0]:ys[-1] + 1, xs[0]:xs[-1] + 1] if len(ys) else img, "RGBA")

    ref = crop(ref_d)
    ref = ref.resize((ref.width * PREVIEW_DOT_PX, ref.height * PREVIEW_DOT_PX), Image.NEAREST)
    tiles = []
    for name, d, verdict, ratio in items:
        im = crop(d)
        k = PREVIEW_DOT_PX * ratio
        im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.NEAREST)
        w = ref.width + im.width + PREVIEW_GAP * 3
        h = max(ref.height, im.height) + PREVIEW_GAP * 2 + PREVIEW_FONT + PREVIEW_GAP
        tile = Image.new("RGBA", (w, h))
        tile.alpha_composite(ground.crop((0, 0, min(w, ground.width), min(h, ground.height))).resize((w, h), Image.NEAREST))
        floor = h - PREVIEW_GAP
        tile.alpha_composite(ref, (PREVIEW_GAP, floor - ref.height))
        tile.alpha_composite(im, (ref.width + PREVIEW_GAP * 2, floor - im.height))
        color = {"탈락": (255, 120, 110), "경고": (255, 220, 120)}.get(verdict, (160, 255, 160))
        ImageDraw.Draw(tile).text((PREVIEW_GAP, PREVIEW_GAP // 2), "%s  %s" % (name, verdict), font=font, fill=color,
                                  stroke_width=3, stroke_fill=(0, 0, 0))
        tiles.append(tile)
    # 줄 바꿈 배치
    rows, row, x = [], [], 0
    for t in tiles:
        if row and x + t.width > PREVIEW_WIDTH:
            rows.append(row)
            row, x = [], 0
        row.append(t)
        x += t.width + PREVIEW_GAP
    rows.append(row)
    W = max(sum(t.width + PREVIEW_GAP for t in r) for r in rows)
    H = sum(max(t.height for t in r) + PREVIEW_GAP for r in rows)
    sheet = Image.new("RGBA", (W, H), (30, 26, 22, 255))
    y = 0
    for r in rows:
        x = 0
        for t in r:
            sheet.alpha_composite(t, (x, y + max(u.height for u in r) - t.height))
            x += t.width + PREVIEW_GAP
        y += max(t.height for t in r) + PREVIEW_GAP
    sheet.save(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--draft", help="넣기 전 시안 (1px = 도트 하나)")
    ap.add_argument("--units", nargs="*", help="이 유닛만")
    ap.add_argument("--art", help="다른 Art 폴더 (예전 그림과 비교할 때)")
    ap.add_argument("--csv", help="다른 Units.csv")
    args = ap.parse_args()
    global ART, UNITS_CSV
    ART = args.art or ART
    UNITS_CSV = args.csv or UNITS_CSV
    os.makedirs(OUT_DIR, exist_ok=True)
    units = load_units()
    pal = palette()
    ref_cell, ref_dot = unit_cell(units[REFERENCE])
    ref_d, _ = to_dots(ref_cell, ref_dot)
    ref = measure(ref_d)
    ref_world = world_dot(units[REFERENCE])
    fails = 0
    items = []
    if args.draft:
        d = np.asarray(Image.open(args.draft).convert("RGBA"))
        semi = int(((d[..., 3] > 0) & (d[..., 3] < 255)).sum())
        _, mixel = to_dots(d, 1)
        key_left = bg_key_left(d)
        d, shift = to_palette(d, pal)
        res, m = judge("시안", d, mixel, ref, pal, semi=semi, key_left=key_left)
        res.insert(0, ("정보", "키 %d 도트 (쫄병 %d), 공용 팔레트로 바꾼 뒤 기준" % (m["height"], ref["height"])))
        if shift > PALETTE_SHIFT_WARN:
            res.append((WARN, "공용 팔레트로 바꾸면 색이 평균 %.0f 만큼 바뀜 (톤이 달라 보일 수 있다)" % shift))
        targets = [(os.path.basename(args.draft), d, res, 1.0)]
    else:
        targets = []
        for name, r in units.items():
            if args.units and name not in args.units:
                continue
            cell, dot = unit_cell(r)
            d, mixel = to_dots(cell, dot)
            semi = int(((cell[..., 3] > 0) & (cell[..., 3] < 255)).sum())
            ratio = world_dot(r) / ref_world
            res, _ = judge(name, d, mixel, ref, pal, dot_ratio=ratio, semi=semi)
            targets.append((name, d, res, ratio))
    for name, d, res, ratio in targets:
        bad = [x for x in res if x[0] == FAIL]
        verdict = "탈락" if bad else ("경고" if any(x[0] == WARN for x in res) else "통과")
        fails += bool(bad)
        print("== %s: %s" % (name, verdict))
        for kind, text in res:
            print("   [%s] %s" % (kind, text))
        items.append((name, d, verdict, ratio))
    path = os.path.join(OUT_DIR, "preview.png")
    preview(items, ref_d, path)
    print("\n그림 검사: 탈락 %d / %d  미리보기 %s" % (fails, len(items), path))
    sys.exit(1 if fails else 0)


if __name__ == "__main__":
    main()
