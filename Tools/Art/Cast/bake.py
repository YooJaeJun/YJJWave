"""코드로 그린 배우들(Cast)을 게임 그림판 SmoothUnits.png 의 자기 줄에 굽는다.

  python Tools/Art/Cast/bake.py          # 굽고 .dds 까지 만든다. Anims.csv 가 아래 칸 배치와 다르면 멈추고 알려 준다

한 유닛이 여러 줄을 쓴다 (한 줄 32칸을 넘으면 다음 줄로 이어짐). Units.csv SmoothRow = 첫 줄.
동작은 30장/초로 만들고, 여기서 눈에 덜 띄는 장만 솎는다. 솎은 만큼 옆 장을 오래 보여 준다 (Anims.csv Hold).
"""
import csv, os, subprocess, sys
from multiprocessing import Pool
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from PIL import Image
import kong_anim as K

ROOT = os.path.join(HERE, "..", "..", "..")
ART = os.path.join(ROOT, "Content", "YJJWave", "Art")
DATA = os.path.join(ROOT, "Content", "YJJWave", "Data")
CELL, COLS = 256, 32            # UILayout SmoothCell, UnitColumns
VIEW = 500                      # 한 칸에 담는 넓이 (그림 좌표)
VIEW_X, VIEW_Y = -102, -200      # 그 왼쪽 위
FPS = 30


def steps(*parts):
    out = []
    for a, b, s in parts:
        out += range(a, b, s)
    return out


# 유닛 → [(Anims.csv 동작, 만드는 함수, 남길 장, 보이는 시간 바꾸기)]
def attack_hold(pick, total):
    """피해는 동작 절반에 들어간다 (AttackStrikeShare): 때리는 장 앞뒤 시간을 같게. 늘리는 시간은 부들부들 떠는 장에"""
    hold = gaps(pick, total)
    hit = pick.index(K.HITAT)
    more = sum(hold[hit:]) - sum(hold[:hit])
    tremble = [i for i, f in enumerate(pick) if 8 <= f <= 12]
    for n in range(more):
        hold[tremble[n % len(tremble)]] += 1
    return hold


def gaps(pick, total):
    return [b - a for a, b in zip(pick, pick[1:] + [total])]


CAST = {"Grunt": [
    ("Walk", K.walk, steps((0, 24, 1)), gaps),
    ("Attack", K.attack, steps((0, 8, 2), (8, 19, 1), (19, 31, 2), (31, 36, 3)), attack_hold),
    ("Hit", K.hit, steps((0, 6, 1), (6, 18, 3)), gaps),
    ("Dazed", K.dazed, steps((0, 42, 3)), gaps),
    ("Idle", K.idle, steps((0, 48, 4), (48, 54, 2), (54, 64, 1), (64, 70, 2), (70, 84, 5)), gaps),
    ("Death", K.death, steps((0, 4, 1), (4, 28, 2), (28, 49, 3), (49, 72, 8)), gaps),
]}


def cell(state):
    """그림 좌표 VIEW 넓이를 칸 하나로. 맞는 번쩍임·별은 게임 효과가 따로 그리므로 뺀다"""
    img = Image.fromarray(K.frame(state))
    x, y = K.OX + VIEW_X, K.OY + VIEW_Y
    big = img.crop((x, y, x + VIEW, y + VIEW))
    # 가장자리 색이 검게 번지지 않게 알파를 곱한 채 줄인다
    return big.convert("RGBa").resize((CELL, CELL), Image.LANCZOS).convert("RGBA")


def layout(name):
    """[(동작, 첫 칸, 칸 수, Hold)] 와 상태들. 시체(Corpse) = 쓰러짐 마지막 칸"""
    rows, states, first = [], [], 0
    for action, make, pick, hold in CAST[name]:
        all_states = make()
        total = len(all_states)
        for f in pick:
            s = all_states[f]
            keep = ("star", "starb", "puff", "line") if action in ("Dazed", "Death") else ("puff",)
            s["fx"] = [fx for fx in s["fx"] if fx[0] in keep]
            if action == "Dazed":
                s["shw"] = 0        # 밀려 떠오르는 동안 그림자는 땅에 남아야 한다 (게임이 그린다)
            states.append(s)
        rows.append((action, first, len(pick), hold(pick, total)))
        first += len(pick)
    if rows[-1][0] == "Death":
        rows.append(("Corpse", first - 1, 1, []))
    return rows, states


def bake(name, pool):
    """유닛 한 덩어리 그림 (COLS 칸 너비, 필요한 줄 수)"""
    _, states = layout(name)
    lines = -(-len(states) // COLS)
    out = Image.new("RGBA", (COLS * CELL, lines * CELL), (0, 0, 0, 0))
    for i, img in enumerate(pool.map(cell, states)):
        out.paste(img, ((i % COLS) * CELL, (i // COLS) * CELL))
    return out


def smooth_rows():
    with open(os.path.join(DATA, "Units.csv"), encoding="utf-8-sig", newline="") as f:
        return {r["Name"]: int(r["SmoothRow"]) for r in csv.DictReader(f)}


def paste_all(atlas):
    """그림판에 배우들을 붙인다 (모자라면 아래로 늘린다)"""
    rows = smooth_rows()
    with Pool(8) as pool:
        for name in CAST:
            strip = bake(name, pool)
            top = rows[name] * CELL
            if atlas.size[1] < top + strip.size[1]:
                taller = Image.new("RGBA", (atlas.size[0], top + strip.size[1]), (0, 0, 0, 0))
                taller.paste(atlas, (0, 0))
                atlas = taller
            atlas.paste(strip, (0, top))
    return atlas


def check_table():
    with open(os.path.join(DATA, "Anims.csv"), encoding="utf-8-sig", newline="") as f:
        table = {(r["Unit"], r["Action"]): (int(r["First"]), int(r["Frames"]), r["Hold"]) for r in csv.DictReader(f)}
    wrong = []
    for name in CAST:
        for action, first, count, hold in layout(name)[0]:
            want = (first, count, " ".join(map(str, hold)))
            if table.get((name, action)) != want:
                wrong.append("%s_%s,%s,%s,%d,%d,%s,%s" % (name, action, name, action, first, count, want[2], "" if action in ("Walk", "Attack", "Corpse") else FPS))
    return wrong


if __name__ == "__main__":
    wrong = check_table()
    if wrong:
        sys.exit("Anims.csv 를 이렇게 고친다:\n" + "\n".join(wrong))
    path = os.path.join(ART, "SmoothUnits.png")
    paste_all(Image.open(path).convert("RGBA")).save(path)
    subprocess.check_call([sys.executable, os.path.join(HERE, "..", "compress_art.py"), "SmoothUnits.png"])
