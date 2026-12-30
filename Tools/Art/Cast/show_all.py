"""게임에 구워 넣은 그림 그대로, 모든 캐릭터의 공격을 한 화면에 보는 GIF.

  python show_all.py 나갈파일.gif [동작,동작,…]
"""
import csv, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
Image.MAX_IMAGE_PIXELS = None
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "Content", "YJJWave")
read = lambda n: list(csv.DictReader(open(os.path.join(ROOT, "Data", n), encoding="utf-8-sig")))
KOR = dict(Grunt="졸병", Dumpling="만두", Anchovy="멸치", Archer="궁수", Shield="방패병", Brute="망치 대장", Veteran="베테랑", Scar="흉터 고참", Meju="메주", King="왕콩", Garlic="통마늘", Mushroom="표고버섯", Egg="달걀", Potato="감자", Onion="양파", Chili="고추", Corn="옥수수", General="장군",
           Skeleton="해골", BoneArcher="해골 궁수", SkelKnight="해골 기사", Necro="강령술사", Imp="임프", Fatty="뚱보", FattyElite="뚱보 우두머리", Squirrel="다람쥐", Boar="멧돼지", BoarElite="큰 멧돼지", BoneKing="해골 왕", BearChief="곰 족장")
COLS, CW, CH, ZOOM = 6, 214, 196, 1.4
FACE = (150, 185, 110)


def main(out, order):
    U, A = {r["Name"]: r for r in read("Units.csv")}, {(r["Unit"], r["Action"]): r for r in read("Anims.csv")}; K = {r["Name"]: r for r in read("Looks.csv")}; sheets = {}
    def strip(name):
        look = K.get(name); u = U[look["Unit"] if look else name]; r = look or u; row = int(r["SmoothRow"]); big = row < 0
        file = "Big_%s.png" % u["Name"] if big else "SmoothUnits.png"
        if file not in sheets: sheets[file] = Image.open(os.path.join(ROOT, "Art", file)).convert("RGBA")
        z = int(u["BigCell"]) if big else 256; cols = sheets[file].width // z; first = int(look["First"]) if look else 0; zoom = ZOOM * (.52 if name in ("BoneKing", "BearChief") else .74 if u["Name"] in ("BoarElite", "FattyElite", "General", "Veteran", "SkelKnight") else 1)
        size = round(float(u["DrawSize"]) * float(r["ArtScale"]) * zoom); o = []
        for act in order:
            a = A[u["Name"], act]; hold = [int(v) for v in a["Hold"].split()] or [2] * int(a["Frames"])
            for i, h in enumerate(hold):
                c = first + int(a["First"]) + i + (0 if big else row * cols); im = sheets[file].crop((c % cols * z, c // cols * z, c % cols * z + z, c // cols * z + z)).resize((size, size), Image.LANCZOS); o += [im] * h
        return o, round(size * float(r["FootX"])), round(size * float(r["FootY"]))
    S = {n: strip(n) for n in KOR}; n = min(len(s[0]) for s in S.values()); rows = -(-len(KOR) // COLS); W, H = COLS * CW, rows * CH + 8
    F = ImageFont.truetype("C:/Windows/Fonts/malgunbd.ttf", 15); back = Image.new("RGB", (W, H), FACE); d = ImageDraw.Draw(back)
    for k, v in enumerate(KOR.values()): d.text((k % COLS * CW + 104, k // COLS * CH + 174), v, font=F, fill=(24, 40, 18), anchor="ma")
    Q = []
    for t in range(n):
        im = back.copy()
        for k, (o, fx, fy) in enumerate(S.values()): im.paste(o[t], (k % COLS * CW + 104 - fx, k // COLS * CH + 168 - fy), o[t])
        Q.append(im)
    pal = Image.new("RGB", (W, H * 3)); [pal.paste(Q[int(n * v)], (0, H * j)) for j, v in enumerate((.1, .45, .7))]; pal = pal.quantize(160, dither=0); G = [q.quantize(palette=pal, dither=0) for q in Q]
    G[0].save(out, save_all=True, append_images=G[1:], duration=[40 if i % 3 == 2 else 30 for i in range(n)], loop=0, optimize=False)
    [Q[i].save(out.replace(".gif", "_%02d.png" % i)) for i in (10, 16)]; print(n, W, H, os.path.getsize(out) >> 10, "KB")


if __name__ == "__main__": main(sys.argv[1], (sys.argv[2] if len(sys.argv) > 2 else "Attack,Attack,Idle").split(","))
