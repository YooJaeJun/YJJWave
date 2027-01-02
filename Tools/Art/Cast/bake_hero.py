"""코드로 움직이는 영웅(홍도)을 큰 유닛 그림 Big_이름.png 에 굽는다. bake.py 와 달리 붓 배율(draw.S)이 1 이라 따로 돈다.

  python Tools/Art/Cast/bake_hero.py [이름 ...]    # 굽고 Units.png 의 작은 줄과 .dds 까지 만든다. Anims.csv 가 다르면 멈추고 알려 준다

그림 한 단위 = 쫄병 그림 한 단위라 바깥 선 굵기가 쫄병과 같다 (Units.csv DrawSize = VIEW 넓이 x UNIT).
"""
import csv, os, subprocess, sys
from multiprocessing import Pool
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import numpy as np
from PIL import Image
Image.MAX_IMAGE_PIXELS = None

ROOT = os.path.join(HERE, "..", "..", "..")
ART = os.path.join(ROOT, "Content", "YJJWave", "Art")
DATA = os.path.join(ROOT, "Content", "YJJWave", "Data")
UNIT = 62 / 236                 # 그림 한 단위 = 월드 몇 (쫄병 키 236 = 62)
CELL, SHEET = 576, 12           # Units.csv BigCell, generate_art BIG_SHEET_COLS
VIEW = (84, 12, 1556)           # 도화지에서 한 칸에 담는 자리 (왼쪽, 위, 넓이)
FOOT = (500, 1096)              # 유닛 자리에 놓이는 점 (그림 좌표)
SMALL, SMALL_COLS = 128, 32     # Units.png 칸: 큰 그림을 읽는 동안만 쓰는 줄
SMALL_LAYOUT = (("Walk", 0, 8), ("Attack", 8, 6), ("Hit", 14, 2), ("Dazed", 16, 2), ("Corpse", 18, 1), ("Idle", 19, 4))   # generate_art ACTIONS
FPS = 30
CAST = {"Hero": "hongdo", "HeroBolt": "bolt"}       # Units.csv 이름 → 동작 파일


def gaps(pick, total):
    return [b - a for a, b in zip(pick, pick[1:] + [total])]


def attack_hold(pick, total):
    """피해는 동작 절반에 들어간다 (AttackStrikeShare): 때리는 장 앞뒤 시간을 같게. 모자란 시간은 치켜들고 떠는 장에"""
    hold = gaps(pick, total)
    hit = pick.index(22)
    more = sum(hold[hit:]) - sum(hold[:hit])
    tremble = [i for i, f in enumerate(pick) if 12 <= f <= 16]
    for n in range(more):
        hold[tremble[n % len(tremble)]] += 1
    return hold


PLAN = [("Walk", list(range(28)), gaps),
        ("Attack", [0, 2, 4, 6, 8, 10, 12, 14, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 34, 36, 38, 40, 41, 42, 44], attack_hold),
        ("Hit", [0, 1, 2, 4, 6, 8, 10, 12], gaps),
        ("Dazed", list(range(0, 30, 3)), gaps),
        ("Idle", list(range(0, 60, 3)), gaps),
        ("Death", [0, 4, 7, 10, 12, 14, 17, 20, 22, 24, 26, 28, 30, 32, 34, 37, 41, 46, 52, 65], gaps)]
# 그 영웅만 다른 장: 번개는 공중에 떠 있는 장(12~16)을 늘리고, 쓰러짐 뒤에 내달리기가 붙는다
OWN = {"HeroBolt": {"Attack": [0, 2, 4, 5, 6, 8, 10, 12, 14, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 27, 29, 31, 33, 35, 36, 37, 39, 40, 41, 42, 43, 44]}}
MORE = {"HeroBolt": [("Dash", list(range(12)), gaps)]}


def layout(name):
    """[(동작, 첫 칸, 칸 수, Hold)] 와 상태들. 시체 = 쓰러짐 마지막 칸"""
    motion = __import__(CAST[name])
    rows, states, first = [], [], 0
    for action, pick, hold in PLAN:
        pick = OWN.get(name, {}).get(action, pick)
        made = motion.ANIMS[action]()
        states += [made[f] for f in pick]
        rows.append((action, first, len(pick), hold(pick, len(made))))
        first += len(pick)
    rows.append(("Corpse", first - 1, 1, []))
    for action, pick, hold in MORE.get(name, []):
        made = motion.ANIMS[action]()
        states += [made[f] for f in pick]
        rows.append((action, first, len(pick), hold(pick, len(made))))
        first += len(pick)
    return rows, states


def cell(job):
    import cv2
    cv2.setNumThreads(1)
    name, state = job
    x, y, wide = VIEW
    img = __import__(CAST[name]).frame(state)
    img = img[y:y + wide, x:x + wide]
    img = np.pad(img, ((0, wide - img.shape[0]), (0, wide - img.shape[1]), (0, 0)))
    small = cv2.resize(img, (CELL, CELL), interpolation=cv2.INTER_AREA)      # 알파를 곱한 채 줄인다
    a = small[..., 3:]
    small[..., :3] = np.where(a > 0, small[..., :3] * 255 / np.maximum(a, 1e-3), 0)
    return np.clip(np.round(small), 0, 255).astype(np.uint8)


def table():
    with open(os.path.join(DATA, "Anims.csv"), encoding="utf-8-sig", newline="") as f:
        return {(r["Unit"], r["Action"]): (int(r["First"]), int(r["Frames"]), r["Hold"]) for r in csv.DictReader(f)}


def check_table(name):
    have, wrong = table(), []
    for action, first, count, hold in layout(name)[0]:
        want = (first, count, " ".join(map(str, hold)))
        if have.get((name, action)) != want:
            wrong.append("%s_%s,%s,%s,%d,%d,%s,%s" % (name, action, name, action, first, count, want[2], "" if action in ("Walk", "Attack", "Corpse") else FPS))
    return wrong


def small_row(name):
    """Units.png 한 줄: 큰 그림에서 고르게 골라 줄인 칸 (generate_art 도 쓴다)"""
    big = Image.open(os.path.join(ART, "Big_%s.png" % name)).convert("RGBa")
    out = Image.new("RGBA", (SMALL * SMALL_COLS, SMALL), (0, 0, 0, 0))
    for action, to, count in SMALL_LAYOUT:
        first, frames, _ = table()[(name, action)]
        for i in range(count):
            n = first + i * frames // count
            x, y = n % SHEET * CELL, n // SHEET * CELL
            out.paste(big.crop((x, y, x + CELL, y + CELL)).resize((SMALL, SMALL), Image.BOX).convert("RGBA"), ((to + i) * SMALL, 0))
    return out


def bake(name):
    _, states = layout(name)
    lines = -(-len(states) // SHEET)
    out = np.zeros((lines * CELL, SHEET * CELL, 4), np.uint8)
    with Pool(min(12, max(2, os.cpu_count() - 4))) as pool:
        for i, img in enumerate(pool.imap(cell, [(name, s) for s in states], 2)):
            y, x = i // SHEET * CELL, i % SHEET * CELL
            out[y:y + CELL, x:x + CELL] = img
    path = os.path.join(ART, "Big_%s.png" % name)
    Image.fromarray(out, "RGBA").save(path)
    x, y, wide = VIEW
    motion = __import__(CAST[name])
    print("%s: DrawSize %.0f BigCell %d FootX %.3f FootY %.3f Stride %.0f" % (name, wide * UNIT, CELL,
          (FOOT[0] + motion.OX - x) / wide, (FOOT[1] + motion.OY - y) / wide, motion.V * motion.WALK * UNIT))


if __name__ == "__main__":
    names = sys.argv[1:] or list(CAST)
    wrong = [line for name in names for line in check_table(name)]
    if wrong:
        sys.exit("Anims.csv 를 이렇게 고친다:\n" + "\n".join(wrong))
    with open(os.path.join(DATA, "Units.csv"), encoding="utf-8-sig", newline="") as f:
        rows = {r["Name"]: int(r["AtlasRow"]) for r in csv.DictReader(f)}
    units = Image.open(os.path.join(ART, "Units.png")).convert("RGBA")
    for name in names:
        bake(name)
        units.paste(small_row(name), (0, rows[name] * SMALL))
    units.save(os.path.join(ART, "Units.png"))
    subprocess.check_call([sys.executable, os.path.join(HERE, "..", "compress_art.py"), "Units.png"] + ["Big_%s.png" % n for n in names])
