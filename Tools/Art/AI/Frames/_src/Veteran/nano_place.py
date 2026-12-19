"""나노바나나 베테랑 공격 12장(nano_slice.py → nano_frames/, 340 칸 · 발 134,309) 을 게임 베테랑 칸(384, 발 FootX 0.42 · FootY 0.958)에 넣는다.
키는 지금 베테랑 숨쉬기와 같게 맞춘다 (228 / 273 = 줄이기만, 키우지 않음). 결과: ../../Veteran/attack_0..11.png"""
import os
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
DST = os.path.join(HERE, '..', '..', 'Veteran')
SRC_FOOT, SRC_H = (134, 309), 273        # nano_slice.py 출력: 발 자리, 첫 장 키
CELL, FOOT_X, FOOT_Y, OLD_H = 384, 0.42, 0.958, 228   # Units.csv Veteran BigCell·FootX·FootY, 지금 베테랑 idle_0 키
k = OLD_H / SRC_H
assert k <= 1, '키우면 안 된다'
for i in range(12):
    f = Image.open(os.path.join(HERE, 'nano_frames', f'attack_{i}.png'))
    f = f.resize((round(f.width * k), round(f.height * k)), Image.LANCZOS)
    cv = Image.new('RGBA', (CELL, CELL), (0, 0, 0, 0))
    cv.alpha_composite(f, (round(CELL * FOOT_X - SRC_FOOT[0] * k), round(CELL * FOOT_Y - SRC_FOOT[1] * k)))
    cv.save(os.path.join(DST, f'attack_{i}.png'))
print('scale', round(k, 3))
