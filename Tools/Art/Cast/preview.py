"""게임 그림판(SmoothUnits.png)에서 그대로 잘라, 한 캐릭터가 차례로 움직이는 GIF 하나를 만든다.

  python Tools/Art/Cast/preview.py Grunt        # Saved/PixelTest/Grunt_ingame.gif
걷기 → 공격 → 숨쉬기 → 공격 → 맞기 → 기절 → 쓰러짐. 칸 시간은 Anims.csv Hold (1박자 = 1/30초)
"""
import csv, os, sys
from PIL import Image
import bake
Image.MAX_IMAGE_PIXELS = None
ORDER = ("Walk", "Walk", "Walk", "Attack", "Idle", "Attack", "Hit", "Dazed", "Dazed", "Death")
GROUND = (150, 185, 110)
REST = 1200                      # 쓰러진 뒤 머무는 시간 (ms)

name = sys.argv[1]
with open(os.path.join(bake.DATA, "Anims.csv"), encoding="utf-8-sig", newline="") as f:
    rows = {r["Action"]: r for r in csv.DictReader(f) if r["Unit"] == name}
atlas = Image.open(os.path.join(bake.ART, "SmoothUnits.png")).convert("RGBA")
top = bake.smooth_rows()[name]
frames, times, clock = [], [], 0
for action in ORDER:
    first, count = int(rows[action]["First"]), int(rows[action]["Frames"])
    hold = [float(h) for h in rows[action]["Hold"].split()] or [1] * count
    for i in range(count):
        x, y = (first + i) % bake.COLS * bake.CELL, (top + (first + i) // bake.COLS) * bake.CELL
        img = atlas.crop((x, y, x + bake.CELL, y + bake.CELL))
        back = Image.new("RGB", img.size, GROUND)
        back.paste(img, (0, 0), img)
        frames.append(back)
        start, clock = clock, clock + hold[i] * 100 / 30     # GIF 시간은 1/100초 단위: 어긋남이 쌓이지 않게
        times.append((round(clock) - round(start)) * 10)
times[-1] += REST
sheet = Image.new("RGB", (bake.CELL * 8, bake.CELL))
for i in range(8):
    sheet.paste(frames[i * (len(frames) - 1) // 7], (i * bake.CELL, 0))
palette = sheet.quantize(255, dither=0)
out = [f.quantize(palette=palette, dither=0) for f in frames]
path = os.path.join(bake.ROOT, "Saved", "PixelTest", name + "_ingame.gif")
out[0].save(path, save_all=True, append_images=out[1:], duration=times, loop=0, optimize=False)
print(os.path.abspath(path), len(out), sum(times) / 1000)
