"""동작 시안을 한 장면으로: 여러 캐릭터가 같은 순서로 움직이는 GIF 하나.

  python show.py 나갈파일.gif [--still 장,장,…]     # 장 번호를 주면 그 순간들을 PNG 로
"""
import copy, sys, time
from functools import lru_cache
from multiprocessing import Pool
import cv2, numpy as np
from PIL import Image, ImageDraw, ImageFont
import recruits as R

ORDER = ("Walk", "Walk", "Attack", "Attack", "Idle", "Hit", "Dazed", "Attack", "Death")
ZOOM, CW, CH, COLS, REST = 1.1, 392, 262, 4, 26
GX, GY, W, H = 210, 236, 520, 300          # 한 캐릭터 조각에서 발 자리와 크기 (옆 칸으로 조금 넘어가도 된다)
FACE = (150, 185, 110)
FONT = ImageFont.truetype("C:/Windows/Fonts/malgunbd.ttf", 19)


@lru_cache(None)
def acting(name, action): return R.states(name, action)


def cut(job):
    name, action, i = job
    w = R.recruit(name); c = w.frame(copy.deepcopy(acting(name, action)[i])); z = R.U.UNIT * ZOOM / w.S
    x0, y0 = int((w.ox + 146) * w.S - GX / z), int((w.oy + 270) * w.S - GY / z); x1, y1 = x0 + int(W / z), y0 + int(H / z)
    a = np.zeros((y1 - y0, x1 - x0, 4), np.float32); X0, Y0 = max(0, x0), max(0, y0)
    b = c[Y0:y1, X0:x1]; a[Y0 - y0:Y0 - y0 + b.shape[0], X0 - x0:X0 - x0 + b.shape[1]] = b      # 볼 곳만
    a[..., :3] *= a[..., 3:] / 255
    o = cv2.resize(a, (W, H), interpolation=cv2.INTER_AREA).round().astype(np.uint8)
    return job, o


def main():
    names = list(R.CASTING); long = {a: len(R.states(names[0], a)) for a in set(ORDER)}
    clock = [(a, i) for a in ORDER for i in range(long[a])]; clock += [clock[-1]] * REST
    if "--still" in sys.argv: clock = [clock[int(v)] for v in sys.argv[sys.argv.index("--still") + 1].split(",")]
    jobs = sorted({(n, a, i) for n in names for a, i in clock}); t = time.time()
    with Pool(14) as p: cell = dict(p.imap_unordered(cut, jobs, 12))
    rows = -(-len(names) // COLS); SW, SH = CW * COLS, CH * rows + 26
    back = Image.new("RGB", (SW, SH), FACE); d = ImageDraw.Draw(back)
    for k, n in enumerate(names):
        x, y = k % COLS * CW + 132, k // COLS * CH + 236
        d.text((x, y + 9), R.KOR[n], font=FONT, fill=(24, 40, 18), anchor="ma")
    back = np.asarray(back).astype(np.float32); out = []
    for a, i in clock:
        im = back.copy()
        for k, n in enumerate(names):
            c = cell[n, a, i].astype(np.float32); x, y = k % COLS * CW + 132 - GX, k // COLS * CH + 236 - GY
            x0, y0, x1, y1 = max(0, x), max(0, y), min(SW, x + W), min(SH, y + H); c = c[y0 - y:y1 - y, x0 - x:x1 - x]
            im[y0:y1, x0:x1] = im[y0:y1, x0:x1] * (1 - c[..., 3:] / 255) + c[..., :3]
        out.append(Image.fromarray(im.clip(0, 255).astype(np.uint8)))
    if "--still" in sys.argv:
        for k, im in enumerate(out): im.save(sys.argv[1].replace(".gif", "_%d.png" % k))
    else:
        pal = Image.new("RGB", (SW, SH * 6)); [pal.paste(out[v], (0, SH * j)) for j, v in enumerate((5, 64, 67, 72, 90, len(out) - 1))]
        pal = pal.quantize(128, dither=0); q = [f.quantize(palette=pal, dither=0) for f in out]
        q[0].save(sys.argv[1], save_all=True, append_images=q[1:], duration=[(40 if i % 3 == 2 else 30) for i in range(len(q))], loop=0, optimize=False)
    print(len(out), out[0].size, round(time.time() - t, 1))


if __name__ == "__main__": main()
