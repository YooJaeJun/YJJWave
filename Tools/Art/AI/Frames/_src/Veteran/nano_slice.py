"""nano_attack.png (나노바나나 시트, 이미 투명, 4×3 칸 공격 12장) → 발을 같은 자리에 맞춘 정사각 프레임 (nano_frames/). 다음은 nano_place.py.
그림 픽셀은 손대지 않는다 (키우지도, 다시 누끼 따지도 않음). 오른쪽 아래 별 워터마크만 뺀다."""
import os
import numpy as np, cv2
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
src = np.asarray(Image.open(os.path.join(HERE, 'nano_attack.png')).convert('RGBA')).copy()
H, W, _ = src.shape
a = src[..., 3]
n, lab, st, _ = cv2.connectedComponentsWithStats((a > 0).astype(np.uint8), connectivity=8)
for i in range(1, n):
    x, y, w, h, area = st[i]
    if x > W * 0.9 and y > H * 0.88: src[lab == i, 3] = 0          # 별 워터마크
src[..., :3][src[..., 3] == 0] = 0
# 장 나누기: 큰 덩어리(캐릭터) 12개를 씨앗으로, 작은 덩어리(궤적·번쩍임·떨어진 조각)는 가장 가까운 캐릭터에 붙인다
n, lab, st, cen = cv2.connectedComponentsWithStats((src[..., 3] > 0).astype(np.uint8), connectivity=8)
seeds = sorted([i for i in range(1, n) if st[i, cv2.CC_STAT_AREA] > 4000], key=lambda i: (int(cen[i][1] // (H / 3)), cen[i][0]))
assert len(seeds) == 12, len(seeds)
owner = {s_: s_ for s_ in seeds}
for i in range(1, n):
    if i in owner or st[i, cv2.CC_STAT_AREA] == 0: continue
    owner[i] = min(seeds, key=lambda s_: np.hypot(*(cen[i] - cen[s_])))
seed_ids = list(seeds)
masks = [np.isin(lab, [i for i, o in owner.items() if o == s_]) for s_ in seeds]
cells = []
for m_ in masks:
    ys, xs = np.where(m_); cells.append((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1, m_))
mn_all = src[..., :3].min(-1).astype(int); ch_all = src[..., :3].max(-1).astype(int) - mn_all
body_all = (ch_all >= 4) & (ch_all <= 30) & (mn_all >= 200) & (src[..., 3] > 200)   # 흰 살 (다리)
cuts = []
for (x0, y0, x1, y1, own) in cells:
    rgba = src[y0:y1, x0:x1].copy(); rgba[~own[y0:y1, x0:x1], 3] = 0; m = rgba[..., 3] > 0
    yy, xx = np.where(m)
    # 발은 캐릭터 덩어리(씨앗)의 흰 살에서만 찾는다: 번쩍임·먼지 같은 흰 효과가 발로 잡혀 한 장만 옆으로 밀리던 것 막기
    seed_m = (lab[y0:y1, x0:x1] == seed_ids[len(cuts)])
    by, bx = np.where(body_all[y0:y1, x0:x1] & seed_m)
    mid = np.median(bx); near = np.abs(bx - mid) < 75          # 몸통 가운데서 먼 흰 점(둔기 끝 번쩍임 등) 빼기
    by, bx = by[near], bx[near]
    low = by.max(); sel = by >= low - 22
    foot = (bx[sel].mean(), low + 5)
    cuts.append(dict(rgba=rgba, foot=foot, box=(xx.min(), yy.min(), xx.max(), yy.max())))
M = 16
left = max(c['foot'][0] - c['box'][0] for c in cuts) + M
right = max(c['box'][2] - c['foot'][0] for c in cuts) + M
up = max(c['foot'][1] - c['box'][1] for c in cuts) + M
down = max(c['box'][3] - c['foot'][1] for c in cuts) + M
S = int(np.ceil(max(left + right, up + down)))
fx = int(round((S - (left + right)) / 2 + left)); fy = int(round(S - down))
os.makedirs(os.path.join(HERE, 'nano_frames'), exist_ok=True)
frames = []
for i, c in enumerate(cuts):
    cv = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    cv.alpha_composite(Image.fromarray(c['rgba'], 'RGBA'), (int(round(fx - c['foot'][0])), int(round(fy - c['foot'][1]))))
    cv.save(os.path.join(HERE, 'nano_frames', f'attack_{i}.png')); frames.append(cv)
h0 = cuts[0]['foot'][1] - cuts[0]['box'][1]
print(f'cell {S} foot {fx},{fy} height {h0}')
