"""나노바나나 동작 시트(이미 투명 PNG, 격자에 N장) → 게임 프레임 (AI/Frames/<유닛>/<동작>_<번호>.png).

쓰는 법: python nano_sheet.py <유닛> <시트.png> <격자 줄 수> <동작:장수> [<동작:장수> ...]
  예) python nano_sheet.py Veteran _src/Veteran/nano_rest.png 3 idle:4 hit:2 dazed:4 corpse:1
  --out=<폴더> 를 붙이면 게임 프레임 대신 그 폴더에 쓴다 (넣기 전 미리보기)

- 그림 픽셀은 손대지 않는다 (누끼를 다시 따지 않음). 오른쪽 아래 별 워터마크만 지운다.
- 장 나누기: 큰 덩어리(캐릭터)를 씨앗으로, 작은 덩어리(궤적·번쩍임·먼지)는 가장 가까운 캐릭터에 붙인다.
- 발: 캐릭터 덩어리의 흰 살에서 가장 아래 줄 (효과의 흰 번쩍임을 발로 읽지 않게, 몸통 가운데서 먼 흰 점은 뺀다).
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


def cut_sheet(path, rows, count):
    src = np.asarray(Image.open(path).convert('RGBA')).copy()
    H, W, _ = src.shape
    n, lab, st, cen = cv2.connectedComponentsWithStats((src[..., 3] > 0).astype(np.uint8), connectivity=8)
    for i in range(1, n):
        x, y = st[i, 0], st[i, 1]
        if x > W * 0.9 and y > H * 0.88 and st[i, cv2.CC_STAT_AREA] < SEED_AREA:
            src[lab == i, 3] = 0                                   # 별 워터마크
    src[..., :3][src[..., 3] == 0] = 0
    n, lab, st, cen = cv2.connectedComponentsWithStats((src[..., 3] > 0).astype(np.uint8), connectivity=8)
    seeds = sorted([i for i in range(1, n) if st[i, cv2.CC_STAT_AREA] > SEED_AREA],
                   key=lambda i: (int(cen[i][1] // (H / rows)), cen[i][0]))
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
        foot = (bx[by >= low - FOOT_BAND].mean(), low + 5)
        cuts.append(dict(rgba=rgba, foot=foot, width=body_width(rgba, rgba[..., 3] > 0)))
    return cuts


def main():
    opts = [a for a in sys.argv[1:] if a.startswith('--out=')]
    cell_opt = [a for a in sys.argv[1:] if a.startswith('--cell=')]   # --cell=256: 옛 도트 유닛을 매끈한 칸으로 옮길 때
    args = [a for a in sys.argv[1:] if a not in opts + cell_opt]
    unit, sheet, rows = args[0], args[1], int(args[2])
    actions = [(a.split(':')[0], int(a.split(':')[1])) for a in args[3:]]
    total = sum(c for _, c in actions)
    cuts = cut_sheet(sheet if os.path.isabs(sheet) else os.path.join(FRAMES, sheet), rows, total)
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
    for action, count in actions:
        for j in range(count):
            c = cuts[i]
            im = Image.fromarray(c['rgba'], 'RGBA')
            im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.LANCZOS)
            cv = Image.new('RGBA', (cell, cell), (0, 0, 0, 0))
            cv.alpha_composite(im, (round(fx - c['foot'][0] * k), round(fy - c['foot'][1] * k)))
            cv.save(os.path.join(out, f'{action}_{j}.png'))
            i += 1
    print(f'{unit} {os.path.basename(sheet)}: {total}장, 배율 {k:.3f}')


if __name__ == '__main__':
    main()
