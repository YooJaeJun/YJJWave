"""전장 소품 시트 만들기: 나노바나나 소품 그림 한 장 → Content/YJJWave/Art/Decor_<지역>.png (+ .dds)

  python decor_sheet.py forest

- 받은 그림은 소품이 격자(SRC_COLS x SRC_ROWS)로 떨어져 있다. 칸마다 덩어리를 모아 소품 하나로 자른다.
- 게임 칸: 한 칸 CELL x CELL (UILayout.csv DecorCellPixels 와 같게), 왼쪽 위부터 가로로 0,1,2… 번호.
  칸마다 소품 하나, 발(그림 맨 아래)은 칸 아래 가운데. 그림은 키우지 않는다 (칸보다 크면 멈춘다).
- 색은 쫄병 톤에 맞춰 조금 어둡고 덜 진하게. 흰 동물은 쫄병 흰 몸보다 밝지 않게 더 낮춘다.
- 투명 PNG 로 받은 그림이라 누끼는 다시 따지 않는다 (거의 안 보이는 잔티·작은 조각만 지운다).
"""
import os
import sys

import cv2
import numpy as np
from PIL import Image

import compress_art

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
SRC_DIR = os.path.join(ROOT, 'Tools', 'Art', 'AI', 'Decor')
OUT_DIR = os.path.join(ROOT, 'Content', 'YJJWave', 'Art')

CELL = 256            # 게임 칸 크기 (UILayout.csv DecorCellPixels)
OUT_COLS = 6          # 게임 시트 가로 칸 수
SPECK_ALPHA = 16      # 이보다 옅은 픽셀은 지운다
SPECK_AREA = 30       # 이보다 작은 조각은 지운다
VALUE_MUL = 0.93      # 밝기 (쫄병 톤으로 조금 어둡게)
SAT_MUL = 0.90        # 진하기
WHITE_VALUE_MUL = 0.86   # 흰 동물 밝기 (쫄병 흰 몸 밝기에 맞춤)

# 지역마다: 받은 그림, 받은 그림의 격자, 받은 칸 순서대로 이름 (None 은 빼는 칸), 흰 동물
REGIONS = {
    'forest': dict(
        src='forest_v1.png', out='Decor_Forest.png', cols=6, rows=3,
        names=['bush_big', 'bush_small', 'hay', 'scarecrow', 'well', 'fence_long',
               'fence_short', 'sheep', 'sheep_graze', 'chicken', 'flowers', 'stump',
               'cart', 'rock_big', 'rocks_small', 'apple_tree', 'grass',
               None],   # 장작 더미: 나노바나나 워터마크 별이 겹쳐 뺀다
        white=['sheep', 'sheep_graze', 'chicken']),
}


def cut(src, cols, rows):
    """받은 칸마다 덩어리를 모아 (잘라낸 RGBA) 목록, 칸 순서대로"""
    src = src.copy()
    H, W, _ = src.shape
    src[src[..., 3] < SPECK_ALPHA, 3] = 0
    n, lab, st, cen = cv2.connectedComponentsWithStats((src[..., 3] > 0).astype(np.uint8), connectivity=8)
    cells = {}
    for i in range(1, n):
        if st[i, cv2.CC_STAT_AREA] < SPECK_AREA:
            continue
        key = int(cen[i][1] // (H / rows)) * cols + int(cen[i][0] // (W / cols))
        cells.setdefault(key, []).append(i)
    out = []
    for k in range(cols * rows):
        own = np.isin(lab, cells.get(k, []))
        ys, xs = np.where(own)
        x0, y0, x1, y1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
        rgba = src[y0:y1, x0:x1].copy()
        rgba[~own[y0:y1, x0:x1], 3] = 0
        out.append(rgba)
    return out


def tone(rgba, value_mul):
    alpha = rgba[..., 3].copy()
    hsv = np.asarray(Image.fromarray(rgba[..., :3]).convert('HSV')).astype(float)
    hsv[..., 1] *= SAT_MUL
    hsv[..., 2] *= value_mul
    rgb = np.asarray(Image.fromarray(np.clip(hsv, 0, 255).astype(np.uint8), 'HSV').convert('RGB'))
    return np.dstack([rgb, alpha])


def main():
    region = REGIONS[sys.argv[1]]
    src = np.asarray(Image.open(os.path.join(SRC_DIR, region['src'])).convert('RGBA'))
    parts = cut(src, region['cols'], region['rows'])
    kept = [(name, part) for name, part in zip(region['names'], parts) if name]
    rows = -(-len(kept) // OUT_COLS)
    sheet = Image.new('RGBA', (OUT_COLS * CELL, rows * CELL), (0, 0, 0, 0))
    for index, (name, part) in enumerate(kept):
        h, w = part.shape[:2]
        assert w <= CELL and h <= CELL, f'{name} {w}x{h}: 칸보다 크다 (키우거나 줄이지 말고 칸을 키울 것)'
        part = tone(part, WHITE_VALUE_MUL if name in region['white'] else VALUE_MUL)
        cx, cy = (index % OUT_COLS) * CELL, (index // OUT_COLS) * CELL
        sheet.alpha_composite(Image.fromarray(part), (cx + (CELL - w) // 2, cy + CELL - h))
        print(f'{index:2d} {name:12s} {w}x{h}')
    path = os.path.join(OUT_DIR, region['out'])
    sheet.save(path)
    compress_art.compress_file(path)
    print('wrote', region['out'], '(+ .dds)')


if __name__ == '__main__':
    main()
