"""코드로 그린 배우들(Cast)을 게임 그림판 SmoothUnits.png 의 자기 줄에 굽는다.

  python Tools/Art/Cast/bake.py [이름 ...]   # 굽고 .dds 까지 만든다 (이름을 주면 그 배우만). Anims.csv 가 아래 칸 배치와 다르면 멈추고 알려 준다

키가 커서 256 칸이 모자란 배우(BIG)는 Big_이름.png 한 장에 따로 굽는다 (Units.csv SmoothRow -1, 칸 = BigCell).

한 유닛이 여러 줄을 쓴다 (한 줄 32칸을 넘으면 다음 줄로 이어짐). Units.csv SmoothRow = 첫 줄.
동작은 30장/초로 만들고, 여기서 눈에 덜 띄는 장만 솎는다. 솎은 만큼 옆 장을 오래 보여 준다 (Anims.csv Hold).
"""
import csv, os, subprocess, sys
from multiprocessing import Pool
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from PIL import Image
import kong_anim as K
import pa_anim as P
import puppet
import bear
import boneking
import general
import veteran

ROOT = os.path.join(HERE, "..", "..", "..")
ART = os.path.join(ROOT, "Content", "YJJWave", "Art")
DATA = os.path.join(ROOT, "Content", "YJJWave", "Data")
CELL, COLS = 256, 32            # UILayout SmoothCell, UnitColumns
VIEW = 500                      # 한 칸에 담는 넓이 (그림 좌표)
VIEW_X, VIEW_Y = -102, -200      # 그 왼쪽 위
PA_VIEW = (-154, -199, 506)     # 대파 궁수: 뒤로 날아가고 화살이 앞으로 나가 칸이 왼쪽으로 치우친다 (왼쪽, 위, 넓이)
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


def even_strike(motion):
    """때리는 장이 꼭 절반에 오게: 모자란 쪽은 가장 오래 멈추는 자세(들고 버티기, 다 휘두른 뒤)를 늘린다"""
    def hold(pick, total):
        out = gaps(pick, total)
        hit = pick.index(motion.HIT)
        more = sum(out[hit:]) - sum(out[:hit])
        side = range(hit - 6, hit - 2) if more > 0 else range(len(pick) - 5, len(pick) - 1)
        for n in range(abs(more)):
            out[side[n % len(side)]] += 1
        return out
    return hold


def soldier(A):
    """손으로 짠 병사 동작 (kong_anim·pa_anim 은 동작 길이가 같다)"""
    return [
        ("Walk", A.walk, steps((0, 24, 1)), gaps),
        ("Attack", A.attack, steps((0, 8, 2), (8, 19, 1), (19, 31, 2), (31, 36, 3)), attack_hold),
        ("Hit", A.hit, steps((0, 6, 1), (6, 18, 3)), gaps),
        ("Dazed", A.dazed, steps((0, 42, 3)), gaps),
        ("Idle", A.idle, steps((0, 48, 4), (48, 54, 2), (54, 64, 1), (64, 70, 2), (70, 84, 5)), gaps),
        ("Death", A.death, steps((0, 4, 1), (4, 28, 2), (28, 49, 3), (49, 72, 8)), gaps),
    ]


CAST = {"Grunt": soldier(K), "Archer": soldier(P)}


BIG = ("Veteran", "General", "BoneKing", "BearChief", "IronBoar", "BoneGiant")
SHEET = 12                      # 큰 그림 한 줄 칸 수 (generate_art BIG_SHEET_COLS)
WIDE = {"Veteran": 32}          # 여러 모습을 한 장에 담는 큰 그림의 한 줄 칸 수
# 본래 유닛 → 그림만 다른 모습들 (Looks.csv). 동작 칸 배치는 본래 유닛과 같다. 큰 유닛은 한 장(Big_이름.png)에 차례로 잇는다
LOOKS = {"Veteran": ("Scar", "Meju", "King", "Garlic", "Mushroom", "Egg", "Potato", "Onion", "Chili", "Corn"), "Grunt": ("Dumpling", "Anchovy")}
SMALL, SMALL_COLS = 128, 32     # Units.png 칸: 그림판을 읽는 동안만 쓰는 줄
SMALL_LAYOUT = (("Walk", 0, 8), ("Attack", 8, 6), ("Hit", 14, 2), ("Dazed", 16, 2), ("Corpse", 18, 1), ("Idle", 19, 4))   # generate_art ACTIONS
MONSTER = (("Walk", steps((0, 24, 1)), gaps), ("Attack", steps((0, 6, 3), (5, 19, 1), (19, 35, 2)), attack_hold),
           ("Hit", [0, 1, 2, 4, 6, 8, 11, 14], gaps), ("Dazed", [0, 5, 10, 16, 21, 26, 31, 37], gaps), ("Idle", [0, 4, 8, 12, 16, 20, 24, 28, 31, 34, 39, 44], gaps),
           ("Death", [0, 1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 23, 26, 29, 32, 36, 41, 48, 71], gaps))
for monster in puppet.CAST:         # 몬스터: 인형(puppet.py) 하나에 세 줄 (96칸)
    CAST[monster] = [(action, (lambda n, a: lambda: puppet.states(n, a))(monster, action), pick, hold) for action, pick, hold in MONSTER]
BOSSES = {"BearChief": bear, "BoneKing": boneking, "Veteran": veteran, "General": general}      # 승인받은 그림을 관절마다 나눠 움직이는 배우
for boss, motion in BOSSES.items():
    CAST[boss] = [(action, make, motion.PICK[action], even_strike(motion) if action == "Attack" and hasattr(motion, "HIT") else gaps) for action, make in motion.STATES.items()]
import recruits                     # noqa: E402  (불러오면 puppet.CAST 에 병사 열둘이 더해진다: 위 줄보다 뒤에)
recruits.FAR = .45                  # 던지고 쏘는 것은 코앞의 적에게 떨어진다
for base, looks in LOOKS.items():
    for look in looks:
        CAST[look] = [(action, (lambda n, a: lambda: recruits.states(n, a, K.idle if base == "Grunt" and a == "Idle" else None))(look, action), pick, hold) for action, pick, hold in (MONSTER if base in BOSSES else [(a, p, h) for a, _, p, h in CAST[base]])]


def actor(name):
    if name in BOSSES:
        return BOSSES[name].Actor()
    return recruits.recruit(name) if name in recruits.CASTING else puppet.puppet(name)


def monster_image(job):
    """몬스터 한 장과 그려진 자리 (그림 좌표)"""
    name, state = job
    who = actor(name)
    img = Image.fromarray(who.frame(state), "RGBA")
    box = img.getbbox()
    x, y = box[0] / who.S - who.ox, box[1] / who.S - who.oy
    return img.crop(box), (x, y, box[2] / who.S - who.ox, box[3] / who.S - who.oy), who.S


def monster_view(boxes):
    """모든 장이 들어가는 정사각 칸 (왼쪽, 위, 넓이). 발은 가로 가운데 근처"""
    edge = 6
    x0, y0 = min(b[0] for b in boxes) - edge, min(b[1] for b in boxes) - edge
    x1, y1 = max(b[2] for b in boxes) + edge, max(b[3] for b in boxes) + edge
    view = max(x1 - x0, y1 - y0)
    return (x0 + x1 - view) / 2, y1 - view, view


def monster_cell(img, box, scale, view, cell=CELL):
    vx, vy, wide = view
    unit = wide * scale / cell                # 칸 한 픽셀 = 그림 몇 픽셀
    big = img.convert("RGBa")
    left, top = (box[0] - vx) * scale, (box[1] - vy) * scale
    return big.transform((cell * 4, cell * 4), Image.AFFINE, (unit / 4, 0, -left, 0, unit / 4, -top), Image.BILINEAR).resize((cell, cell), Image.BOX).convert("RGBA")


def cell(job):
    """그림 좌표 VIEW 넓이를 칸 하나로. 맞는 번쩍임·별은 게임 효과가 따로 그리므로 뺀다"""
    name, state = job
    motion = P if name == "Archer" else K
    left, top, wide = PA_VIEW if name == "Archer" else (VIEW_X, VIEW_Y, VIEW)
    img = Image.fromarray(motion.frame(state))
    x, y = motion.OX + left, motion.OY + top
    big = img.crop((x, y, x + wide, y + wide))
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
            if name in puppet.CAST:
                states.append(s)
                continue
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
    """유닛 한 덩어리 그림 (COLS 칸 너비, 필요한 줄 수). 큰 배우는 SHEET 칸 너비"""
    _, states = layout(name)
    owner = next((b for b, looks in LOOKS.items() if name in looks), name)
    size, cols = (int(float(units()[owner]["BigCell"])), WIDE.get(owner, SHEET)) if owner in BIG else (CELL, COLS)
    out = Image.new("RGBA", (cols * size, -(-len(states) // cols) * size), (0, 0, 0, 0))
    if name in puppet.CAST:
        made = pool.map(monster_image, [(name, s) for s in states], 4)
        view = monster_view([b for _, b, _ in made])
        who = actor(name)
        print("%s: ArtSize %.1f FootX %.3f FootY %.3f ShadowW %.2f Stride %.0f" % (name, view[2] * puppet.UNIT, (146 - view[0]) / view[2], (270 - view[1]) / view[2],
              1.86 * max(who.w * 1.06, 44) / view[2], 40 * who.spread() * (.5 if who.m.get("legs4") else 1)))
        images = [monster_cell(*m, view, size) for m in made]
    else:
        images = pool.map(cell, [(name, s) for s in states])
    for i, img in enumerate(images):
        out.paste(img, ((i % cols) * size, (i // cols) * size))
    return out


def units():
    with open(os.path.join(DATA, "Units.csv"), encoding="utf-8-sig", newline="") as f:
        return {r["Name"]: r for r in csv.DictReader(f)}


def looks():
    with open(os.path.join(DATA, "Looks.csv"), encoding="utf-8-sig", newline="") as f:
        return {r["Name"]: r for r in csv.DictReader(f)}


def bake_big(name):
    """큰 배우 한 장 (Big_이름.png)"""
    with Pool(12) as pool:
        parts = [bake(n, pool) for n in (name, *LOOKS.get(name, ()))]
    out = Image.new("RGBA", (parts[0].size[0], sum(p.size[1] for p in parts)), (0, 0, 0, 0))
    for i, part in enumerate(parts):
        out.paste(part, (0, i * parts[0].size[1]))
    return out


def small_row(name):
    """Units.png 한 줄: 큰 그림에서 고르게 골라 줄인 칸"""
    size = int(float(units()[name]["BigCell"]))
    big = Image.open(os.path.join(ART, "Big_%s.png" % name)).convert("RGBa")
    where = {action: (first, count) for action, first, count, _ in layout(name)[0]}
    out = Image.new("RGBA", (SMALL * SMALL_COLS, SMALL), (0, 0, 0, 0))
    for action, to, count in SMALL_LAYOUT:
        first, frames = where[action]
        for i in range(count):
            n = first + i * frames // count
            x, y = n % WIDE.get(name, SHEET) * size, n // WIDE.get(name, SHEET) * size
            out.paste(big.crop((x, y, x + size, y + size)).resize((SMALL, SMALL), Image.BOX).convert("RGBA"), ((to + i) * SMALL, 0))
    return out


def paste_all(atlas, only=None):
    """그림판에 배우들을 붙인다 (모자라면 아래로 늘린다)"""
    rows = {name: int(r["SmoothRow"]) for name, r in [*units().items(), *looks().items()]}
    with Pool(12) as pool:
        for name in only or [n for n in CAST if n not in BIG and n not in LOOKS["Veteran"]]:
            strip = bake(name, pool)
            top = rows[name] * CELL
            if atlas.size[1] < top + strip.size[1]:
                taller = Image.new("RGBA", (atlas.size[0], top + strip.size[1]), (0, 0, 0, 0))
                taller.paste(atlas, (0, 0))
                atlas = taller
            atlas.paste(strip, (0, top))
    return atlas


def check_table(only=None):
    with open(os.path.join(DATA, "Anims.csv"), encoding="utf-8-sig", newline="") as f:
        table = {(r["Unit"], r["Action"]): (int(r["First"]), int(r["Frames"]), r["Hold"]) for r in csv.DictReader(f)}
    wrong = []
    for name in only or CAST:
        if name in recruits.CASTING:        # 모습은 본래 유닛의 줄을 쓴다
            continue
        for action, first, count, hold in layout(name)[0]:
            want = (first, count, " ".join(map(str, hold)))
            if table.get((name, action)) != want:
                wrong.append("%s_%s,%s,%s,%d,%d,%s,%s" % (name, action, name, action, first, count, want[2], "" if action in ("Walk", "Attack", "Corpse") else FPS))
    return wrong


if __name__ == "__main__":
    only = sys.argv[1:] or [n for n in CAST if n not in LOOKS["Veteran"]]
    wrong = check_table(only)
    if wrong:
        sys.exit("Anims.csv 를 이렇게 고친다:\n" + "\n".join(wrong))
    Image.MAX_IMAGE_PIXELS = None
    made, small = [], [n for n in only if n not in BIG]
    if small:
        path = os.path.join(ART, "SmoothUnits.png")
        paste_all(Image.open(path).convert("RGBA"), small).save(path)
        made.append("SmoothUnits.png")
    big = [n for n in only if n in BIG]
    if big:
        path = os.path.join(ART, "Units.png")
        sheet = Image.open(path).convert("RGBA")
        for name in big:
            bake_big(name).save(os.path.join(ART, "Big_%s.png" % name))
            sheet.paste(small_row(name), (0, int(units()[name]["AtlasRow"]) * SMALL))
            made.append("Big_%s.png" % name)
        sheet.save(path)
        made.append("Units.png")
    subprocess.check_call([sys.executable, os.path.join(HERE, "..", "compress_art.py")] + made)
