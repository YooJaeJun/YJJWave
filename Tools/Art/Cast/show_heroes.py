"""영웅 셋의 동작 시안을 한 장면으로. python show_heroes.py 나갈파일.gif [--still 장,장]"""
import copy, sys, time
from functools import lru_cache
from multiprocessing import Pool
import cv2, numpy as np
from PIL import Image, ImageDraw, ImageFont
import trio as T

NAMES = (("HeroCook", "설렁"), ("HeroPot", "가마"), ("HeroSpice", "청양"))
ORDER = ("Walk", "Walk", "Attack", "Idle", "Attack", "Hit", "Dazed", "Death")
ZOOM, REST, FACE = .37, 26, (150, 185, 110)
CW = int(1800 * ZOOM); TOP, BOT = 130, 1640
FONT = ImageFont.truetype("C:/Windows/Fonts/malgunbd.ttf", 22)


@lru_cache(None)
def acting(n, a): return T.states(n, a)


def cut(job):
    n, a, i = job
    im = T.frame(n, copy.deepcopy(acting(n, a)[i]))[TOP:BOT]
    return job, cv2.resize(im, (CW, int((BOT - TOP) * ZOOM)), interpolation=cv2.INTER_AREA).clip(0, 255).round().astype(np.uint8)


if __name__ == "__main__":
    cv2.setNumThreads(1); t = time.time()
    clock = [(a, i) for a in ORDER for i in range(len(T.states("HeroCook", a)))]; clock += [clock[-1]] * REST
    still = "--still" in sys.argv
    if still: clock = [clock[int(v)] for v in sys.argv[-1].split(",")]
    with Pool(14) as p: cell = dict(p.imap_unordered(cut, sorted({(n, a, i) for n, _ in NAMES for a, i in clock}), 6))
    CH = int((BOT - TOP) * ZOOM); back = Image.new("RGB", (CW * 3, CH + 20), FACE); d = ImageDraw.Draw(back)
    for k, (_, w) in enumerate(NAMES): d.text((k * CW + int((T.OX + 540) * ZOOM), int((T.OY + T.GY - TOP) * ZOOM) + 12), w, font=FONT, fill=(24, 40, 18), anchor="ma")
    back = np.asarray(back).astype(np.float32); out = []
    for a, i in clock:
        im = back.copy()
        for k, (n, _) in enumerate(NAMES): c = cell[n, a, i].astype(np.float32); q = im[:CH, k * CW:k * CW + CW]; q[:] = q * (1 - c[..., 3:] / 255) + c[..., :3]
        out.append(Image.fromarray(im.clip(0, 255).astype(np.uint8)))
    if still: [im.save(sys.argv[1].replace(".gif", "_%d.png" % k)) for k, im in enumerate(out)]
    else:
        w, h = out[0].size; pal = Image.new("RGB", (w, h * 5)); [pal.paste(out[v], (0, h * j)) for j, v in enumerate((5, 74, 78, 82, len(out) - 1))]
        pal = pal.quantize(128, dither=0); q = [f.quantize(palette=pal, dither=0) for f in out]
        q[0].save(sys.argv[1], save_all=True, append_images=q[1:], duration=[(40 if i % 3 == 2 else 30) for i in range(len(q))], loop=0, optimize=False)
    print(len(out), out[0].size, round(time.time() - t, 1))
