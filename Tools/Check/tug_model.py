# -*- coding: utf-8 -*-
"""줄다리기 기획 검증 모델 (게임 없이, 길 3개 · 상성 · 방어선 · 반격 · 엘리트 · 보스).

게임 시뮬이 아니라 기획 숫자가 "의도한 흐름"을 내는지 보는 거친 모델이다.
  - 길(위·가운데·아래)마다 앞줄 위치 F (0 = 우리 성벽, 1 = 적 진지 끝)
  - 그 길로 들어오는 아군 = 그 줄 칸에 지은 병영, 적 = 단계표의 그 길 구성
  - 싸움: 길마다 아군·적 전체가 서로 친다 (상성 배율 · 범위 공격 · 큰 놈 둘레 제한)
  - 앞줄 속도: 양쪽 힘(체력 합 x 초당 피해 합)의 비
  - 방어선: 앞줄이 닿으면 멈추고 소품 체력을 깎는다. 깨지면 반격·다음 단계
  - 물결 압박: 적 수를 아군 수 x 비율 까지 채운다 (단계마다 비율이 다르다)

  python Tools/Check/tug_model.py            # 모든 배치 x 모든 스테이지 표
  python Tools/Check/tug_model.py Mountain S2  # 한 판 자세히 (앞줄 곡선)
"""
import math
import sys

FIELD = 3600.0
DT = 0.5
TIME_LIMIT = 900.0
PASSIVE_GOLD = 4.0
START_GOLD = 200.0
HP_GROWTH = 1.12          # 단계마다 적 체력 (웨이브 성장 대신)
DMG_GROWTH = 1.06
SPEED_SCALE = 0.55        # 앞줄이 움직이는 속도 = 유닛 걸음 x 이것 x 힘 차이
FRONTAGE = 45.0           # 한 길 앞줄에 붙어 싸우는 근접 수 (나머지는 뒤에서 기다린다)
BIG_HP = 500.0            # 이보다 질기면 "큰 놈": 근접은 둘레에 몇만 붙는다
BIG_RING = 12.0           # 큰 놈 하나에 붙는 근접 수
SPLASH_SPACING = 18.0     # 범위 공격 반경 / 이것 = 한 번에 맞는 수 (떼에게만)
STALL_TIME = 60.0         # 방어선을 이만큼 못 깨면 적이 독해진다
STALL_STEP = 0.1          # 30초마다 적 체력·생산 +10%
LEAK_RATE = 0.04          # 날쌘 적 한 마리가 초당 성벽까지 새는 비율 (궁수가 없을 때)
LANES = ("top", "mid", "bot")
CAP_PER_LANE = 4          # 길마다 지을 수 있는 칸 (모델: 24칸 중 판 중반에 쓰는 12칸)

# 아군 병영 (Buildings.csv + Units.csv 지금 값, 제안 수치는 PROPOSED 로 덮는다)
BUILD = {
    "Barracks":   dict(unit="Grunt",   cost=40,  grow=1.15, interval=3.6,  count=6),
    "ArcherPost": dict(unit="Archer",  cost=90,  grow=1.18, interval=5.4,  count=3),
    "ShieldHall": dict(unit="Shield",  cost=120, grow=1.2,  interval=6.0,  count=1),
    "Forge":      dict(unit="Brute",   cost=300, grow=1.25, interval=10.8, count=1),
}
UNIT = {
    # 이름: 체력, 공격, 간격, 범위공격, 걸음, 현상금, 꼬리표
    "Grunt":   dict(hp=40,   dmg=8,  ai=0.9, splash=0,   speed=55, bounty=0, tag="보병"),
    "Archer":  dict(hp=25,   dmg=7,  ai=1.4, splash=0,   speed=50, bounty=0, tag="원거리"),
    "Shield":  dict(hp=180,  dmg=6,  ai=1.2, splash=0,   speed=40, bounty=0, tag="방패"),
    "Brute":   dict(hp=220,  dmg=30, ai=1.8, splash=34,  speed=45, bounty=0, tag="중장"),
    "Hero":    dict(hp=2500, dmg=72, ai=1.6, splash=120, speed=80, bounty=0, tag="영웅"),
    # 적
    "Boar":     dict(hp=30,   dmg=7,  ai=1.0, splash=0,   speed=48, bounty=2,   tag="떼"),
    "Squirrel": dict(hp=11,   dmg=4,  ai=0.6, splash=0,   speed=110, bounty=1,  tag="날쌘"),
    "Ram":      dict(hp=120,  dmg=14, ai=1.6, splash=40,  speed=60, bounty=6,   tag="돌격"),
    "Skeleton": dict(hp=32,   dmg=6,  ai=1.0, splash=0,   speed=48, bounty=2,   tag="떼"),
    "Imp":      dict(hp=18,   dmg=4,  ai=0.6, splash=0,   speed=90, bounty=1,   tag="날쌘"),
    "BoneArcher": dict(hp=22, dmg=6,  ai=1.6, splash=0,   speed=46, bounty=3,   tag="원거리"),
    "Fatty":    dict(hp=160,  dmg=12, ai=1.5, splash=0,   speed=30, bounty=6,   tag="거구"),
    "Necro":    dict(hp=90,   dmg=8,  ai=1.6, splash=0,   speed=36, bounty=8,   tag="원거리"),
    # 엘리트 (지금 그림을 1.8배 + 붉은 기운) · 보스
    "BoarElite":  dict(hp=1800, dmg=60, ai=1.4, splash=70, speed=40, bounty=60,  tag="거구"),
    "RamElite":   dict(hp=1400, dmg=50, ai=1.6, splash=70, speed=50, bounty=80,  tag="돌격"),
    "SkelKnight": dict(hp=1600, dmg=45, ai=1.3, splash=60, speed=36, bounty=90,  tag="거구"),
    "FattyElite": dict(hp=3000, dmg=40, ai=1.8, splash=70, speed=26, bounty=120, tag="거구"),
    "BearChief":  dict(hp=6000, dmg=60, ai=2.2, splash=150, speed=22, bounty=300, tag="보스"),
    "BoneKing":   dict(hp=6000, dmg=60, ai=2.2, splash=150, speed=22, bounty=300, tag="보스"),
}
# 상성: 치는 쪽 꼬리표 → 맞는 쪽 꼬리표 → 피해 배율 (없으면 1)
COUNTER = {
    "보병":   {"돌격": 0.7, "원거리": 1.2, "거구": 0.6, "보스": 0.5},
    "원거리": {"날쌘": 2.0, "원거리": 1.5, "돌격": 0.8, "거구": 0.5, "보스": 0.5},
    "방패":   {"떼": 0.8, "날쌘": 0.7, "돌격": 1.5, "원거리": 0.8},
    "중장":   {"날쌘": 0.6, "돌격": 1.2, "거구": 2.0, "보스": 1.5},
    "영웅":   {"거구": 1.5, "보스": 1.2},
    "돌격":   {"보병": 1.0, "원거리": 1.5, "방패": 0.4},
    "원거리e": {"방패": 0.4, "원거리": 1.2},
    "거구":   {"방패": 0.6, "중장": 0.7},
    "보스":   {"방패": 0.7, "중장": 0.8},
}
# 앞에 서는 것 (적의 근접 피해를 주로 받는다). 원거리 아군은 뒤
FRONT_WEIGHT = {"보병": 1.0, "방패": 2.0, "중장": 1.2, "원거리": 0.25, "영웅": 0.6}

# 스테이지: 체력 배율, 성벽, 방어선 자리·체력, 단계표
# 단계 = 무엇이 단계를 여는가(깬 방어선 수), 길마다 (적, 초당, 한꺼번에), 물결 압박 비율, 반격 시간
STAGES = {
    "Meadow": dict(
        hp_scale=1.0, wall=3000, enemy_scale=0.5, line_scale=4, ratio_scale=0.8, counter_boost=2.0, lines=[(0.50, 400), (0.65, 700), (0.80, 1600)],
        phases=[
            dict(at=0, ratio=0.55, lanes={"top": [("Boar", 1.0, 10)], "mid": [("Boar", 1.2, 10)], "bot": [("Boar", 1.0, 10)]}),
            dict(at=1, counter=20, ratio=1.2, burst={"*": [("Boar", 0, 60)]},
                 lanes={"top": [("Boar", 1.3, 0), ("Squirrel", 0.4, 0)], "mid": [("Boar", 1.5, 0)], "bot": [("Boar", 1.3, 0), ("Squirrel", 0.4, 0)]}),
            dict(at=3, counter=25, ratio=1.3, burst={"mid": [("BoarElite", 0, 1)], "*": [("Boar", 0, 80)]},
                 lanes={"top": [("Boar", 1.8, 0), ("Squirrel", 0.6, 0)], "mid": [("Boar", 2.0, 0)], "bot": [("Boar", 1.8, 0), ("Squirrel", 0.6, 0)]}),
            dict(at=6, counter=30, ratio=1.4, burst={"top": [("BoarElite", 0, 1)], "mid": [("BoarElite", 0, 1)], "bot": [("BoarElite", 0, 1)], "*": [("Boar", 0, 100)]},
                 lanes={"top": [("Boar", 2.4, 0)], "mid": [("Boar", 2.6, 0), ("Squirrel", 0.8, 0)], "bot": [("Boar", 2.4, 0)]}),
        ]),
    "Mountain": dict(
        hp_scale=1.6, wall=6000, enemy_scale=0.5, line_scale=8, ratio_scale=0.5, counter_boost=2.0, lines=[(0.48, 900), (0.63, 1500), (0.78, 3200)],
        # 위 길: 산양 돌격 (방패로), 가운데: 멧돼지 떼 (졸병으로), 아래 길: 다람쥐 떼 (궁수로)
        phases=[
            dict(at=0, ratio=0.7, lanes={"top": [("Boar", 0.8, 8), ("Ram", 0.25, 2)], "mid": [("Boar", 1.4, 12)], "bot": [("Squirrel", 1.6, 15)]}),
            dict(at=1, counter=25, ratio=1.4, burst={"top": [("Ram", 0, 8)], "bot": [("Squirrel", 0, 40)], "mid": [("Boar", 0, 30)]},
                 lanes={"top": [("Boar", 1.0, 0), ("Ram", 0.4, 0)], "mid": [("Boar", 2.0, 0)], "bot": [("Squirrel", 2.4, 0), ("Boar", 0.5, 0)]}),
            dict(at=3, counter=30, ratio=1.5, burst={"top": [("RamElite", 0, 1), ("Ram", 0, 6)], "bot": [("Squirrel", 0, 60)], "mid": [("BoarElite", 0, 1)]},
                 lanes={"top": [("Boar", 1.2, 0), ("Ram", 0.55, 0)], "mid": [("Boar", 2.6, 0), ("Ram", 0.15, 0)], "bot": [("Squirrel", 3.2, 0), ("Boar", 0.6, 0)]}),
            dict(at=6, counter=40, ratio=1.6, burst={"mid": [("BearChief", 0, 1), ("Boar", 0, 40)], "top": [("RamElite", 0, 1)], "bot": [("Squirrel", 0, 80)]},
                 lanes={"top": [("Boar", 1.4, 0), ("Ram", 0.6, 0)], "mid": [("Boar", 3.0, 0)], "bot": [("Squirrel", 3.6, 0), ("Boar", 0.8, 0)]}),
        ]),
    "SkullHill": dict(
        hp_scale=2.4, wall=9000, enemy_scale=0.5, line_scale=2, ratio_scale=0.7, counter_boost=3.0, lines=[(0.45, 1600), (0.60, 2600), (0.76, 5000)],
        # 위: 강령술사 + 해골 떼 (궁수·투석), 가운데: 뚱보 + 해골 궁수 (방패 앞·망치), 아래: 도깨비 날쌘 떼 (궁수)
        phases=[
            dict(at=0, ratio=0.8, lanes={"top": [("Skeleton", 1.2, 10), ("Necro", 0.06, 1)], "mid": [("Fatty", 0.15, 2), ("BoneArcher", 0.5, 4)], "bot": [("Imp", 1.5, 15)]}),
            dict(at=1, counter=30, ratio=1.5, burst={"top": [("Skeleton", 0, 40), ("Necro", 0, 2)], "mid": [("SkelKnight", 0, 1)], "bot": [("Imp", 0, 40)]},
                 lanes={"top": [("Skeleton", 1.8, 0), ("Necro", 0.1, 0)], "mid": [("Fatty", 0.25, 0), ("BoneArcher", 0.8, 0), ("Skeleton", 0.8, 0)], "bot": [("Imp", 2.2, 0), ("Skeleton", 0.6, 0)]}),
            dict(at=3, counter=35, ratio=1.6, burst={"mid": [("FattyElite", 0, 1), ("BoneArcher", 0, 12)], "top": [("SkelKnight", 0, 1)], "bot": [("Imp", 0, 60)]},
                 lanes={"top": [("Skeleton", 2.4, 0), ("Necro", 0.14, 0)], "mid": [("Fatty", 0.35, 0), ("BoneArcher", 1.1, 0), ("Skeleton", 1.0, 0)], "bot": [("Imp", 3.0, 0), ("Skeleton", 0.8, 0)]}),
            dict(at=6, counter=45, ratio=1.7, burst={"top": [("BoneKing", 0, 1)], "bot": [("BoneKing", 0, 1)], "mid": [("FattyElite", 0, 1)]},
                 lanes={"top": [("Skeleton", 2.8, 0), ("Necro", 0.16, 0)], "mid": [("Fatty", 0.4, 0), ("BoneArcher", 1.3, 0)], "bot": [("Imp", 3.4, 0), ("Skeleton", 1.0, 0)]}),
        ]),
}

# 배치: 길마다 짓는 순서 (칸이 차면 강화)
BUILDS = {
    "무지성": {"top": ["Barracks"] * 4, "mid": ["Barracks"] * 4, "bot": ["Barracks"] * 4},
    "S1정답": {"top": ["Barracks", "Barracks", "Barracks", "ArcherPost"], "mid": ["Barracks"] * 4, "bot": ["Barracks", "Barracks", "Barracks", "ArcherPost"]},
    "S2정답": {"top": ["ShieldHall", "Barracks", "ShieldHall", "Forge"], "mid": ["Barracks", "Barracks", "Barracks", "Forge"], "bot": ["ArcherPost", "Barracks", "ArcherPost", "ArcherPost"]},
    "S3정답": {"top": ["ArcherPost", "Barracks", "ArcherPost", "Barracks"], "mid": ["ShieldHall", "Forge", "ShieldHall", "Forge"], "bot": ["ArcherPost", "Barracks", "ArcherPost", "Barracks"]},
    "궁수방패": {"top": ["ShieldHall", "ArcherPost"] * 2, "mid": ["ShieldHall", "ArcherPost"] * 2, "bot": ["ShieldHall", "ArcherPost"] * 2},
}


MIX = 0.0  # 이웃 길 섞임 (초당 비율)
MIX_EVENT = 0.0  # 반격 중에만 더 넘치는 섞임


def counter(a_tag, d_tag, enemy_side):
    key = "원거리e" if enemy_side and a_tag == "원거리" else a_tag
    return COUNTER.get(key, {}).get(d_tag, 1.0)


class Lane:
    def __init__(self):
        self.f = 0.15
        self.ally = {}
        self.enemy = {}
        self.queue = []          # (도착 시각, 편, 유닛, 수)
        self.line = 0
        self.line_hp = None
        self.leaks = 0.0


def run(stage_name, build_name, hero_lane="mid", verbose=False, enemy_scale=None, line_scale=None, ratio_scale=None, counter_boost=None):
    st = STAGES[stage_name]
    es = enemy_scale if enemy_scale is not None else st.get("enemy_scale", 1.0)
    ls = line_scale if line_scale is not None else st.get("line_scale", 1.0)
    rs = ratio_scale if ratio_scale is not None else st.get("ratio_scale", 1.0)
    cb = counter_boost if counter_boost is not None else st.get("counter_boost", 1.0)
    build = BUILDS[build_name]
    lanes = {n: Lane() for n in LANES}
    for lane in lanes.values():
        lane.line_hp = st["lines"][0][1] * st["hp_scale"] * ls
    gold = START_GOLD
    wall = st["wall"]
    # 길마다 첫 칸에 졸병 막사를 지어 둔 채 시작 (제안 규칙). 배치표는 그 다음 칸부터
    built = {n: [["Barracks", 1, 1.0]] for n in LANES}     # [건물, Lv, 다음 생산까지]
    total_built = {b: 0 for b in BUILD}
    broken = 0
    phase_i = 0
    counter_left = 0.0
    stall = 0.0
    last_break = 0.0
    t = 0.0
    curve = []
    min_f = 1.0
    hero_cd = 0.0
    meteor_cd = 6.0
    METEOR_POWER, METEOR_CD, METEOR_TARGETS = 560.0, 12.0, 25
    phase_times = [0.0]

    def phase():
        return st["phases"][phase_i]

    def spawn_enemy(lane, unit, n, scaled=True):
        n = n * es if scaled and UNIT[unit]["tag"] != "보스" and UNIT[unit]["hp"] < BIG_HP else n
        if n <= 0:
            return
        travel = (1.0 - lanes[lane].f) * FIELD * 0.25 / UNIT[unit]["speed"]   # 진지가 앞줄 가까이 (집결점이 물러나도 멀지 않다)
        lanes[lane].queue.append((t + travel, "enemy", unit, n))

    def do_burst(p):
        for key, items in p.get("burst", {}).items():
            targets = LANES if key == "*" else (key,)
            for lane in targets:
                for unit, _, n in items:
                    spawn_enemy(lane, unit, n, scaled=False)

    do_burst(phase())
    for lane, items in phase()["lanes"].items():
        for unit, _, n in items:
            spawn_enemy(lane, unit, n)

    while t < TIME_LIMIT:
        p = phase()
        lines_left = any(lane.line < len(st["lines"]) for lane in lanes.values())
        stalled = lines_left and t - last_break > STALL_TIME
        grow = HP_GROWTH ** phase_i * ((1 + STALL_STEP * (math.floor((t - last_break - STALL_TIME) / 30) + 1)) if stalled else 1.0)
        # 금화: 기본 + 짓기·강화
        gold += PASSIVE_GOLD * DT
        # 칸 번호 순서로 길을 번갈아 짓는다 (위 1번 → 가운데 1번 → 아래 1번 → 위 2번 ...)
        for slot in range(CAP_PER_LANE):
            pending = [n for n in LANES if len(built[n]) == slot + 1 and slot < len(build[n])]
            if not pending:
                continue
            for lane_name in pending:
                b = build[lane_name][slot]
                cost = BUILD[b]["cost"] * BUILD[b]["grow"] ** total_built[b]
                if gold >= cost:
                    gold -= cost
                    total_built[b] += 1
                    built[lane_name].append([b, 1, BUILD[b]["interval"]])
            break
        if all(len(built[n]) >= min(len(build[n]), CAP_PER_LANE) + 1 for n in LANES):
            # 다 지었으면 가장 싼 강화 (Lv 4까지, 비용 = 짓기값 x 2^Lv)
            cands = [(BUILD[e[0]]["cost"] * 2 ** e[1], n, i) for n in LANES for i, e in enumerate(built[n]) if e[1] < 4]
            if cands:
                cost, n, i = min(cands)
                if gold >= cost:
                    gold -= cost
                    built[n][i][1] += 1
        # 생산
        for lane_name in LANES:
            lane = lanes[lane_name]
            for entry in built[lane_name]:
                b, lv, left = entry
                left -= DT
                if left <= 0:
                    d = BUILD[b]
                    left += d["interval"] * (0.9 ** (lv - 1))
                    n = d["count"] + (lv - 1)
                    travel = lane.f * FIELD / UNIT[d["unit"]]["speed"]
                    lane.queue.append((t + travel, "ally", d["unit"], n))
                entry[2] = left
        if t == 0:
            lanes[hero_lane].ally["Hero"] = 1
        # 적 생산 + 물결 압박
        ratio = rs * (p["ratio"] * cb if counter_left > 0 else st["phases"][phase_i].get("calm", 0.6 + 0.1 * phase_i))
        for lane_name, items in p["lanes"].items():
            for unit, rate, _ in items:
                spawn_enemy(lane_name, unit, rate * DT * (1 + (grow - 1)))
            lane = lanes[lane_name]
            # 물결 압박 (제안): 적 체력 합을 아군 체력 합 x 비율까지 채운다 (수가 아니라 힘으로)
            hp_mul = st["hp_scale"] * grow
            a = sum(ac * UNIT[au]["hp"] for au, ac in lane.ally.items() if au != "Hero")
            e = sum(ec * UNIT[eu]["hp"] * hp_mul for eu, ec in lane.enemy.items()) + sum(q[3] * UNIT[q[2]]["hp"] * hp_mul for q in lane.queue if q[1] == "enemy")
            if e < a * ratio:
                main = items[0][0]
                spawn_enemy(lane_name, main, (a * ratio - e) / (UNIT[main]["hp"] * hp_mul) * 0.25 * DT, scaled=False)
        counter_left = max(0.0, counter_left - DT)
        # 도착
        for lane in lanes.values():
            keep = []
            for q in lane.queue:
                if q[0] <= t:
                    side = lane.ally if q[1] == "ally" else lane.enemy
                    side[q[2]] = side.get(q[2], 0.0) + q[3]
                else:
                    keep.append(q)
            lane.queue = keep
        # 플레이어: 영웅은 가장 밀린 길로 (10초마다 다시 본다), 유성은 가장 밀린 길의 큰 놈 또는 떼에
        def threat(n):
            boss = sum(c for u, c in lanes[n].enemy.items() if UNIT[u]["tag"] == "보스")
            return (-boss, lanes[n].f)
        if int(t / DT) % int(10 / DT) == 0:
            worst = min(LANES, key=threat)
            if worst != hero_lane:
                lanes[hero_lane].ally.pop("Hero", None)
                hero_lane = worst
                lanes[hero_lane].ally["Hero"] = 1
        meteor_cd -= DT
        if meteor_cd <= 0:
            worst = lanes[min(LANES, key=threat)]
            if worst.enemy:
                meteor_cd = METEOR_CD
                dmg = METEOR_POWER * st["hp_scale"]
                big = [u for u, c in worst.enemy.items() if UNIT[u]["hp"] >= BIG_HP and c > 0.05]
                if big:
                    u = big[0]
                    worst.enemy[u] -= min(worst.enemy[u], dmg / (UNIT[u]["hp"] * st["hp_scale"] * grow))
                else:
                    left = METEOR_TARGETS
                    for u, c in sorted(worst.enemy.items(), key=lambda x: -x[1]):
                        n = min(c, left, dmg / (UNIT[u]["hp"] * st["hp_scale"] * grow) * c if False else min(c, left))
                        if dmg >= UNIT[u]["hp"] * st["hp_scale"] * grow:
                            worst.enemy[u] -= n
                            gold += n * UNIT[u]["bounty"]
                        left -= n
                        if left <= 0:
                            break
        # 섞임: 이웃 길끼리 초당 MIX 비율만큼 아군·적이 넘나든다 (0 = 칼같은 길, 클수록 한 판 난전)
        mix = MIX + (MIX_EVENT if counter_left > 0 else 0.0)
        if mix > 0:
            for a_name, b_name in (("top", "mid"), ("mid", "bot")):
                for side in ("ally", "enemy"):
                    A = getattr(lanes[a_name], side)
                    B = getattr(lanes[b_name], side)
                    for u in set(A) | set(B):
                        flow = (A.get(u, 0) - B.get(u, 0)) * mix * DT
                        A[u] = A.get(u, 0) - flow
                        B[u] = B.get(u, 0) + flow
        # 싸움
        for lane_name in LANES:
            lane = lanes[lane_name]
            hp_mul = st["hp_scale"] * grow
            dmg_mul = DMG_GROWTH ** phase_i
            dmg_to_enemy = {}
            dmg_to_ally = {}
            # 전선 폭: 근접은 앞줄에 붙은 만큼만 싸운다 (원거리는 뒤에서 다 쏜다)
            def engaged(side, tag_of):
                melee = sum(c for u, c in side.items() if tag_of(u) != "원거리")
                return min(1.0, FRONTAGE / melee) if melee > 0 else 1.0
            fa = engaged(lane.ally, lambda u: UNIT[u]["tag"])
            fe = engaged(lane.enemy, lambda u: UNIT[u]["tag"])
            def eng(u, c, f):
                return c if UNIT[u]["tag"] == "원거리" else c * f
            # 아군 → 적
            e_total = sum(lane.enemy.values())
            if e_total > 0.01:
                for au, ac in lane.ally.items():
                    if ac <= 0.01:
                        continue
                    a = UNIT[au]
                    for eu, ec in lane.enemy.items():
                        share = ec / e_total
                        d = UNIT[eu]
                        attackers = eng(au, ac, fa) * share
                        if d["hp"] >= BIG_HP and a["tag"] not in ("원거리",):
                            attackers = min(attackers, BIG_RING * ec)
                        hits = 1.0 + (a["splash"] / SPLASH_SPACING if d["hp"] < BIG_HP else 0.0)
                        dps = attackers * a["dmg"] / a["ai"] * hits * counter(a["tag"], d["tag"], False)
                        dmg_to_enemy[eu] = dmg_to_enemy.get(eu, 0.0) + dps * DT
            # 적 → 아군 (앞에 선 것이 더 맞는다)
            a_weight = sum(ac * FRONT_WEIGHT[UNIT[au]["tag"]] for au, ac in lane.ally.items())
            ally_count = sum(lane.ally.values())
            for eu, ec in lane.enemy.items():
                if ec <= 0.01:
                    continue
                e = UNIT[eu]
                if a_weight > 0.01:
                    for au, ac in lane.ally.items():
                        a = UNIT[au]
                        w = ac * (FRONT_WEIGHT[a["tag"]] if e["tag"] != "원거리" else 1.0) / (a_weight if e["tag"] != "원거리" else max(ally_count, 0.01))
                        hits = 1.0 + (e["splash"] / SPLASH_SPACING if a["hp"] < BIG_HP and not (e["tag"] == "돌격" and a["tag"] == "방패") else 0.0)
                        tag = "원거리e" if e["tag"] == "원거리" else e["tag"]
                        dps = eng(eu, ec, fe) * w * e["dmg"] * dmg_mul / e["ai"] * hits * COUNTER.get(tag, {}).get(a["tag"], 1.0)
                        dmg_to_ally[au] = dmg_to_ally.get(au, 0.0) + dps * DT
            # 영웅 스킬: 22초마다 둘레 25마리까지 큰 피해 (가장 많은 적 종류에)
            if lane_name == hero_lane and lane.ally.get("Hero", 0) > 0:
                hero_cd -= DT
                if hero_cd <= 0 and e_total >= 25:
                    hero_cd = 22.0
                    for eu, ec in lane.enemy.items():
                        dmg_to_enemy[eu] = dmg_to_enemy.get(eu, 0.0) + 2.2 * 72 * 3 * min(25, ec)
            # 반영
            for eu, dmg in dmg_to_enemy.items():
                hp = UNIT[eu]["hp"] * hp_mul
                killed = min(lane.enemy[eu], dmg / hp)
                lane.enemy[eu] -= killed
                gold += killed * UNIT[eu]["bounty"] * (1 + 0.25 * 0)
            for au, dmg in dmg_to_ally.items():
                if au == "Hero":
                    continue   # 영웅은 죽지 않는 것으로 (부활)
                killed = min(lane.ally[au], dmg / UNIT[au]["hp"])
                lane.ally[au] -= killed
            # 날쌘 적이 샌다 (궁수가 잡는다)
            archers = lane.ally.get("Archer", 0.0)
            for eu, ec in lane.enemy.items():
                if UNIT[eu]["tag"] == "날쌘" and ec > 0:
                    leak = ec * LEAK_RATE * DT * max(0.0, 1.0 - archers / max(ec * 0.35, 1.0))
                    lane.enemy[eu] -= leak
                    lane.leaks += leak
                    wall -= leak * UNIT[eu]["dmg"] * 6   # 성벽에 붙어 몇 번 친다
            # 앞줄
            # 앞줄을 미는 힘 = 붙어 싸우는 쪽의 (체력 합 x 초당 피해 합). 뒤에서 기다리는 수는 버티는 힘으로 조금만
            def power(side, f, hp_m, dmg_m, ally):
                hp = sum(eng(u, c, f) * UNIT[u]["hp"] * hp_m for u, c in side.items()) + 0.15 * sum(c * UNIT[u]["hp"] * hp_m for u, c in side.items())
                dps = sum(eng(u, c, f) * UNIT[u]["dmg"] * dmg_m / UNIT[u]["ai"] * (1 + UNIT[u]["splash"] / SPLASH_SPACING) for u, c in side.items())
                return hp * dps
            sa = power(lane.ally, fa, 1.0, 1.0, True)
            se = power(lane.enemy, fe, hp_mul, dmg_mul, False)
            if sa + se > 0:
                lean = math.tanh(0.6 * math.log((sa + 1) / (se + 1)))
                v = lean * 50.0 * SPEED_SCALE / FIELD
                new_f = lane.f + v * DT
                if lane.line < len(st["lines"]):
                    pos, _ = st["lines"][lane.line]
                    if new_f >= pos:
                        new_f = pos
                        ally_dps = sum(ac * UNIT[au]["dmg"] / UNIT[au]["ai"] for au, ac in lane.ally.items())
                        lane.line_hp -= ally_dps * 0.5 * DT * (1 if se < sa else 0.3)
                        if lane.line_hp <= 0:
                            lane.line += 1
                            broken += 1
                            last_break = t
                            if lane.line < len(st["lines"]):
                                lane.line_hp = st["lines"][lane.line][1] * st["hp_scale"] * ls
                lane.f = max(0.0, min(1.0, new_f))
            if lane.f <= 0.01:
                wall -= se ** 0.5 * 0.0 + sum(ec * UNIT[eu]["dmg"] * dmg_mul / UNIT[eu]["ai"] for eu, ec in lane.enemy.items()) * 0.3 * DT
            min_f = min(min_f, lane.f)
        # 단계 넘기기
        while phase_i + 1 < len(st["phases"]) and broken >= st["phases"][phase_i + 1]["at"]:
            phase_i += 1
            counter_left = st["phases"][phase_i].get("counter", 0)
            phase_times.append(t)
            do_burst(st["phases"][phase_i])
        # 이기기: 모든 길이 마지막 방어선(진지)을 깨고 보스가 없다
        bosses = sum(ec for lane in lanes.values() for eu, ec in lane.enemy.items() if UNIT[eu]["tag"] == "보스") + sum(q[3] for lane in lanes.values() for q in lane.queue if q[1] == "enemy" and UNIT[q[2]]["tag"] == "보스")
        if all(lane.line >= len(st["lines"]) for lane in lanes.values()) and bosses < 0.05:
            return dict(win=True, time=t, wall=1 - wall / st["wall"], min_f=min_f, curve=curve, phases=phase_times, leaks=sum(l.leaks for l in lanes.values()))
        if wall <= 0:
            return dict(win=False, time=t, wall=1.0, min_f=min_f, curve=curve, phases=phase_times, leaks=sum(l.leaks for l in lanes.values()))
        if int(t / DT) % int(10 / DT) == 0:
            curve.append((t, {n: lanes[n].f for n in LANES}, {n: lanes[n].line for n in LANES}))
        t += DT
    return dict(win=False, time=t, wall=1 - wall / st["wall"], min_f=min_f, curve=curve, phases=phase_times, leaks=sum(l.leaks for l in lanes.values()), timeout=True)


def swings(curve):
    """앞줄이 0.05 넘게 밀렸다가 다시 나아간 횟수 (길 평균)"""
    total = 0
    for lane in LANES:
        peak = None
        down = False
        for _, f, _ in curve:
            x = f[lane]
            if peak is None or x > peak:
                if down:
                    total += 1
                    down = False
                peak = x
            elif peak - x > 0.05:
                down = True
                peak = x
    return total / len(LANES)


TARGET = {"Meadow": ("무지성", 0.0, 0.10, 180, 330), "Mountain": ("S2정답", 0.10, 0.25, 300, 480), "SkullHill": ("S3정답", 0.20, 0.40, 400, 600)}


def calibrate():
    """스테이지마다 정답 배치가 목표(성벽 손실·시간)에 드는 적 물량·방어선 배율을 찾는다"""
    for stage, (build, lo, hi, tmin, tmax) in TARGET.items():
        best = None
        for es in (0.5, 0.8, 1.2):
            for ls in (1, 2, 4, 8):
                for rs in (0.4, 0.5, 0.6, 0.7, 0.8, 1.0):
                    for cb in (1.0, 1.5, 2.0, 3.0):
                        r = run(stage, build, enemy_scale=es, line_scale=ls, ratio_scale=rs, counter_boost=cb)
                        if not r["win"]:
                            continue
                        sw = swings(r["curve"])
                        score = abs(r["wall"] - (lo + hi) / 2) / max(hi - lo, 0.01) + abs(r["time"] - (tmin + tmax) / 2) / (tmax - tmin) + max(0.0, 2.0 - sw)
                        if best is None or score < best[0]:
                            best = (score, es, ls, rs, cb, r)
        if best is None:
            print(stage, "정답 배치로 이기는 배율이 없음")
            continue
        _, es, ls, rs, cb, r = best
        print("%s: 적 물량 x%.1f, 방어선 x%d, 물결 압박 x%.1f, 반격 x%.1f → %s %.0f초 성벽 %.0f%% 출렁임 %.1f" % (stage, es, ls, rs, cb, build, r["time"], r["wall"] * 100, swings(r["curve"])))
        for other in BUILDS:
            o = run(stage, other, enemy_scale=es, line_scale=ls, ratio_scale=rs, counter_boost=cb)
            print("    %-8s %s %.0f초 성벽 %.0f%% 출렁임 %.1f" % (other, "승" if o["win"] else "패", o["time"], o["wall"] * 100, swings(o["curve"])))


def main():
    if len(sys.argv) >= 2 and sys.argv[1] == "cal":
        calibrate()
        return
    if len(sys.argv) >= 3:
        r = run(sys.argv[1], sys.argv[2])
        for t, f, lines in r["curve"]:
            print("%4.0f초  " % t + "  ".join("%s %.2f(%d겹)" % (n, f[n], lines[n]) for n in LANES))
        print(r["win"], "%.0f초" % r["time"], "성벽 %.0f%%" % (r["wall"] * 100), "단계", ["%.0f" % x for x in r["phases"]])
        return
    print("%-10s %-8s %-6s %6s %7s %6s %6s %s" % ("스테이지", "배치", "결과", "시간", "성벽손실", "최저F", "출렁임", "단계 시작(초)"))
    for stage in STAGES:
        for build in BUILDS:
            r = run(stage, build)
            res = "승" if r["win"] else ("시간끝" if r.get("timeout") else "패")
            print("%-10s %-8s %-6s %5.0f초 %6.0f%% %6.2f %6.1f %s" % (stage, build, res, r["time"], r["wall"] * 100, r["min_f"], swings(r["curve"]), " ".join("%.0f" % x for x in r["phases"])))


if __name__ == "__main__":
    main()
