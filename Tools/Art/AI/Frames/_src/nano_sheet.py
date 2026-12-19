"""나노바나나 동작 시트(이미 투명 PNG, 격자에 N장) → 게임 프레임 (AI/Frames/<유닛>/<동작>_<번호>.png).

쓰는 법: python nano_sheet.py <유닛> <시트.png> <격자 줄 수> <동작:장수> [<동작:장수> ...]
  예) python nano_sheet.py Veteran _src/Veteran/nano_rest.png 3 idle:4 hit:2 dazed:4 corpse:1
  --out=<폴더> 를 붙이면 게임 프레임 대신 그 폴더에 쓴다 (넣기 전 미리보기)

- 그림 픽셀은 손대지 않는다 (누끼를 다시 따지 않음). 오른쪽 아래 별 워터마크와 그려진 바닥 그림자(납작한 회색 타원, 게임이 따로 그린다)만 지운다.
- 장 나누기: 큰 덩어리(캐릭터)를 씨앗으로, 작은 덩어리(궤적·번쩍임·먼지)는 가장 가까운 캐릭터에 붙인다.
- 발: 높이는 캐릭터 덩어리의 가장 아래 줄, 가로는 흰 살 가장 아래 줄의 가운데 (몸통 가운데서 먼 흰 점은 뺀다).
  걷기는 앞발·뒷발이 번갈아 가장 아래가 되어 가로가 튀므로, 몸통 줄 모양을 첫 장과 맞대어 좌우를 맞춘다.
- 칸 밖으로 잘리는 장이 있으면 알린다 (키우지도 옮기지도 않으니 몸통 너비 기준을 줄여 다시 자를 것).
- 크기: 시트마다 그린 크기가 달라서, 흰 몸통 너비(장들의 중앙값)를 게임 공격 프레임과 같게 줄인다. 키우지 않는다.
- 칸 크기·발 자리는 Units.csv 의 BigCell(없으면 SmoothCell 대신 원본 칸)·FootX·FootY.
"""
import csv
import os
import sys

import cv2
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
FRAMES = os.path.dirname(HERE)
DATA = os.path.join(FRAMES, '..', '..', '..', '..', 'Content', 'YJJWave', 'Data')
UNITS_CSV = os.path.join(DATA, 'Units.csv')
UI_CSV = os.path.join(DATA, 'UILayout.csv')
SEED_AREA = 4000          # 이보다 큰 덩어리가 캐릭터 한 장
FOOT_BAND = 22            # 가장 아래 흰 살에서 이만큼 위까지를 발로 본다
FOOT_SPREAD = 75          # 몸통 가운데서 이보다 먼 흰 점은 발 후보에서 뺀다
WATERMARK_X, WATERMARK_Y = 0.85, 0.75   # 시트 오른쪽 아래 이 비율 너머의 작은 덩어리 = 반짝이 워터마크
SHADOW_FLAT = 5           # 폭이 키의 이 배 넘는 회색 덩어리 = 그려진 바닥 그림자
SHADOW_MAX_H = 32
SHADOW_GREY = (90, 215, 20)   # 그림자 색: 밝기 범위, 채도(최대-최소) 한도
SHADOW_GROW = 3           # 그림자 테두리의 반투명 번짐까지 지우는 px
TORSO_BAND = (0.35, 0.75) # 몸통 줄: 캐릭터 키에서 이 비율 사이
TORSO_SHIFT = 90          # 몸통 맞대기로 찾는 좌우 어긋남 한도 (시트 px)
SPECK_ALPHA = 16          # 이보다 투명한 픽셀과
SPECK_AREA = 30           # 이보다 작은 덩어리는 눈에 안 보이는 잔티: 지운다 (장 크기·발 자리를 흔들지 않게)
BODY_REF = 'body_width.txt'   # _src/<유닛>/ 에 칸(unit_cell) 기준 몸통 너비를 적어 둔다


def unit_row(name):
    with open(UNITS_CSV, encoding='utf-8-sig', newline='') as f:
        return next(r for r in csv.DictReader(f) if r['Name'] == name)


def ui_value(name):
    with open(UI_CSV, encoding='utf-8-sig', newline='') as f:
        return float(next(r for r in csv.reader(f) if r and r[0] == name)[1])


def unit_cell(unit, row):
    """큰 유닛은 BigCell, 매끈한 작은 유닛은 SmoothUnits.png 칸(SmoothCell), 그 밖은 지금 프레임 칸"""
    if int(row['BigRow']) >= 0:
        return int(float(row['BigCell']))
    if int(row['SmoothRow']) >= 0:
        return int(ui_value('SmoothCell'))
    return Image.open(os.path.join(FRAMES, unit, 'idle_0.png')).width


def white_body(rgba):
    mn = rgba[..., :3].min(-1).astype(int)
    ch = rgba[..., :3].max(-1).astype(int) - mn
    return (ch >= 4) & (ch <= 30) & (mn >= 200) & (rgba[..., 3] > 200)


def body_width(rgba, mask):
    """흰 몸통 너비: 흰 살이 있는 줄들의 너비 90번째 백분위 (팔·발 끝 튐에 덜 흔들리게)"""
    b = white_body(rgba) & mask
    widths = [np.ptp(np.where(r)[0]) for r in b if r.any()]
    return float(np.percentile(widths, 90)) if widths else 0.0


def drop_shadows(src):
    """그려진 바닥 그림자: 납작한(폭 > 키 x SHADOW_FLAT) 회색 덩어리와 그 테두리 번짐"""
    rgb = src[..., :3].astype(int)
    lo, hi, chroma = SHADOW_GREY
    grey = (src[..., 3] > 0) & (rgb.max(-1) - rgb.min(-1) <= chroma) & (rgb.min(-1) >= lo) & (rgb.max(-1) <= hi)
    n, lab, st, _ = cv2.connectedComponentsWithStats(grey.astype(np.uint8), connectivity=8)
    flat = [i for i in range(1, n) if st[i, 3] < SHADOW_MAX_H and st[i, 2] > SHADOW_FLAT * st[i, 3] and st[i, 4] > SEED_AREA // 4]
    if flat:
        m = np.isin(lab, flat).astype(np.uint8)
        m = cv2.dilate(m, np.ones((2 * SHADOW_GROW + 1,) * 2, np.uint8)) > 0
        edge = m & ((src[..., 3] < 250) | grey)
        src[edge, 3] = 0
    return len(flat)


def torso_profile(rgba):
    a = rgba[..., 3] > 0
    ys = np.where(a.any(1))[0]
    y0, y1 = ys.min(), ys.max()
    band = a[y0 + int((y1 - y0) * TORSO_BAND[0]):y0 + int((y1 - y0) * TORSO_BAND[1])]
    return band.sum(0).astype(float)


def torso_shift(ref, prof):
    """prof 를 몇 px 옮기면 ref 와 가장 잘 겹치나 (각 장 왼쪽 끝 기준)"""
    best, best_dx = -1.0, 0
    for dx in range(-TORSO_SHIFT, TORSO_SHIFT + 1):
        a0, b0 = max(0, dx), max(0, -dx)
        n = min(len(ref) - a0, len(prof) - b0)
        if n <= 0:
            continue
        score = float(np.dot(ref[a0:a0 + n], prof[b0:b0 + n]))
        if score > best:
            best, best_dx = score, dx
    return best_dx


def cut_sheet(path, rows, count, walk=False):
    src = np.asarray(Image.open(path).convert('RGBA')).copy()
    H, W, _ = src.shape
    src[src[..., 3] < SPECK_ALPHA, 3] = 0
    n, lab, st, cen = cv2.connectedComponentsWithStats((src[..., 3] > 0).astype(np.uint8), connectivity=8)
    for i in range(1, n):
        x, y = st[i, 0], st[i, 1]
        if st[i, cv2.CC_STAT_AREA] < SPECK_AREA:
            src[lab == i, 3] = 0
        elif x > W * WATERMARK_X and y > H * WATERMARK_Y and st[i, cv2.CC_STAT_AREA] < SEED_AREA:
            src[lab == i, 3] = 0                                   # 별 워터마크
    shadows = drop_shadows(src)
    src[..., :3][src[..., 3] == 0] = 0
    n, lab, st, cen = cv2.connectedComponentsWithStats((src[..., 3] > 0).astype(np.uint8), connectivity=8)
    cols = -(-count // rows)
    per_cell = {}   # 한 칸에 큰 덩어리가 여럿이면 (쓰러진 몸 옆에 떨어진 방패) 가장 큰 것만 캐릭터, 나머지는 딸린 조각
    for i in range(1, n):
        if st[i, cv2.CC_STAT_AREA] > SEED_AREA:
            key = (int(cen[i][1] // (H / rows)), int(cen[i][0] // (W / cols)))
            if key not in per_cell or st[i, cv2.CC_STAT_AREA] > st[per_cell[key], cv2.CC_STAT_AREA]:
                per_cell[key] = i
    seeds = sorted(per_cell.values(), key=lambda i: (int(cen[i][1] // (H / rows)), cen[i][0]))
    assert len(seeds) == count, f'{path}: 캐릭터 {len(seeds)}개, {count}개여야 한다'
    owner = {}
    for i in range(1, n):
        if st[i, cv2.CC_STAT_AREA] == 0:
            continue
        owner[i] = i if i in seeds else min(seeds, key=lambda s: np.hypot(*(cen[i] - cen[s])))
    body = white_body(src)
    cuts = []
    for s in seeds:
        own = np.isin(lab, [i for i, o in owner.items() if o == s])
        ys, xs = np.where(own)
        x0, y0, x1, y1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
        rgba = src[y0:y1, x0:x1].copy()
        rgba[~own[y0:y1, x0:x1], 3] = 0
        by, bx = np.where(body[y0:y1, x0:x1] & (lab[y0:y1, x0:x1] == s))
        near = np.abs(bx - np.median(bx)) < FOOT_SPREAD
        by, bx = by[near], bx[near]
        low = by.max()
        ground = np.where((lab[y0:y1, x0:x1] == s).any(1))[0].max()   # 캐릭터 덩어리 가장 아래 줄 (먼지·궤적 덩어리 말고)
        foot = [bx[by >= low - FOOT_BAND].mean(), ground]
        cuts.append(dict(rgba=rgba, foot=foot, width=body_width(rgba, rgba[..., 3] > 0)))
    if walk:
        ref = torso_profile(cuts[0]['rgba'])
        shifts = [torso_shift(ref, torso_profile(c['rgba'])) for c in cuts]
        anchor = float(np.median([c['foot'][0] + d for c, d in zip(cuts, shifts)]))
        for c, d in zip(cuts, shifts):
            c['foot'][0] = anchor - d
    return cuts, shadows


def main():
    opts = [a for a in sys.argv[1:] if a.startswith('--out=')]
    cell_opt = [a for a in sys.argv[1:] if a.startswith('--cell=')]   # --cell=256: 옛 도트 유닛을 매끈한 칸으로 옮길 때
    args = [a for a in sys.argv[1:] if a not in opts + cell_opt]
    unit, sheet, rows = args[0], args[1], int(args[2])
    actions = [(a.split(':')[0], int(a.split(':')[1])) for a in args[3:]]
    total = sum(c for _, c in actions)
    walk = [a for a, _ in actions] == ['walk']
    cuts, shadows = cut_sheet(sheet if os.path.isabs(sheet) else os.path.join(FRAMES, sheet), rows, total, walk)
    row = unit_row(unit)
    cell = int(cell_opt[0][len('--cell='):]) if cell_opt else unit_cell(unit, row)
    foot_y = float(row['FootY']) if float(row['FootY']) > 0 else ui_value('FootAnchor')   # 게임 FootYFor 와 같게
    fx, fy = float(row['FootX']) * cell, foot_y * cell
    ref_path = os.path.join(HERE, unit, BODY_REF)
    target = float(open(ref_path).read())
    k = target / float(np.median([c['width'] for c in cuts]))
    assert k <= 1.0 + 1e-6, f'키우면 안 된다 (배율 {k:.3f}): 더 크게 다시 주문할 것'
    out = opts[0][len('--out='):] if opts else os.path.join(FRAMES, unit)   # --out=폴더: 게임 프레임 대신 시험 폴더에
    os.makedirs(out, exist_ok=True)
    i = 0
    clipped = []
    for action, count in actions:
        for j in range(count):
            c = cuts[i]
            im = Image.fromarray(c['rgba'], 'RGBA')
            im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.LANCZOS)
            cv = Image.new('RGBA', (cell, cell), (0, 0, 0, 0))
            ground = c['rgba'].shape[0] - 1 if action == 'corpse' else c['foot'][1]   # 쓰러짐은 누운 몸 옆 무기까지 바닥
            px, py = round(fx - c['foot'][0] * k), round(fy - ground * k)
            ys, xs = np.where(np.asarray(im)[..., 3] > 0)
            if px + xs.min() < 0 or py + ys.min() < 0 or px + xs.max() >= cell or py + ys.max() >= cell:
                clipped.append(f'{action}_{j}')
            sx, sy = max(0, -px), max(0, -py)   # 칸 밖으로 나간 부분은 잘라 내고 얹는다
            cv.alpha_composite(im, (px + sx, py + sy), (sx, sy))
            cv.save(os.path.join(out, f'{action}_{j}.png'))
            i += 1
    print(f'{unit} {os.path.basename(sheet)}: {total}장, 배율 {k:.3f}, 그림자 {shadows}개 지움'
          + (f', 칸 밖으로 잘림: {" ".join(clipped)}' if clipped else ''))


if __name__ == '__main__':
    main()
