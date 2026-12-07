# -*- coding: utf-8 -*-
"""난이도 흐름·밸런스를 숫자로 본다.

두 겹
  1. 정적 모델 (게임 없이 표만): 웨이브마다 적 수·적 체력/초·적 공격력/초·벌 수 있는 금화를 계산하고,
     압박 지수 = 적 체력/초 ÷ 그때까지 모은 금화. 웨이브 사이 압박이 갑자기 뛰거나 떨어지는 곳을 찾는다.
     (물결 압박·곰탕 단계·오늘의 적은 빼고 기본 난이도만)
  2. 실측 (봇 플레이 로그): RunGame.ps1 로그의 [Balance] 줄 = 웨이브마다 잃은 성벽, 적이 성문에 다가온 정도,
     번 금화, 끓기 단계 시간. Content/YJJWave/Data/BalanceTarget.csv 목표 곡선과 비교해 쉬움·어려움 표시.

  python Tools/Check/balance.py                         # 정적 모델만
  python Tools/Check/balance.py Saved/Logs/RunGameBalance.log   # 실측까지
  봇 실측: powershell -File Tools/RunGame.ps1 -Fresh -Time 3000 -Speed 4 -ShotInterval 0 -Tag Balance
결과: 콘솔 요약 + Saved/Balance/Report.md, Saved/Balance/Waves.csv
"""
import csv
import math
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DATA = os.path.join(ROOT, "Content", "YJJWave", "Data")
OUT = os.path.join(ROOT, "Saved", "Balance")
# 웨이브 사이 압박 지수가 이 배수보다 크게 뛰면 급등, 이보다 작으면 꺾임
SPIKE_RATIO = 2.2
DROP_RATIO = 0.9
BALANCE_LINE = re.compile(r"\[Balance\] (.*)$")


def read_csv(name):
    with open(os.path.join(DATA, name), encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def num(value, default=0.0):
    try:
        return float(value)
    except (TypeError, ValueError):
        return default


TUNE = {r["Name"]: num(r["Value"]) for r in read_csv("Tuning.csv")}
UNITS = {r["Name"]: r for r in read_csv("Units.csv")}
STAGES = sorted(read_csv("Stages.csv"), key=lambda r: num(r["Order"]))
TARGETS = {r["Name"]: r for r in read_csv("BalanceTarget.csv")}
LOC = {r["Key"]: r["ko"] for r in read_csv("Localization.csv")}


# ---------------------------------------------------------------- 정적 모델
def static_model():
    waves = {}
    for row in read_csv("Waves.csv"):
        waves.setdefault((row["Stage"], int(row["Wave"])), []).append(row)
    rows = []
    for stage in STAGES:
        sid = stage["Name"]
        hp_scale = num(stage["HPScale"], 1.0)
        gold = TUNE.get("StartGold", 0.0)
        count_waves = max(w for (s, w) in waves if s == sid) if any(s == sid for (s, _) in waves) else 0
        prev_pressure = None
        for wave in range(1, count_waves + 1):
            spawns = waves.get((sid, wave), [])
            duration = max(num(r["Duration"]) for r in spawns) if spawns else 0.0
            hp_growth = TUNE.get("LevelHPGrowth", 1.0) ** (wave - 1)
            dmg_growth = TUNE.get("LevelDamageGrowth", 1.0) ** (wave - 1)
            count = ehp = dps = bounty = 0.0
            boss = ""
            for r in spawns:
                unit = UNITS[r["Unit"]]
                n = num(r["Rate"]) * duration + num(r["Burst"])
                count += n
                ehp += n * num(unit["HP"]) * hp_scale * hp_growth
                dps += n * num(unit["Damage"]) / max(num(unit["AttackInterval"], 1.0), 1e-3) * dmg_growth
                bounty += n * num(unit["Bounty"])
                if unit.get("Boss", "").strip().lower() in ("1", "true"):
                    boss = r["Unit"]
            income = bounty + TUNE.get("PassiveGold", 0.0) * duration
            pressure = (ehp / max(duration, 1e-3)) / max(gold, 1.0)
            ratio = pressure / prev_pressure if prev_pressure else None
            flag = ""
            if ratio is not None and ratio > SPIKE_RATIO:
                flag = "급등"
            elif ratio is not None and ratio < DROP_RATIO:
                flag = "꺾임"
            rows.append({
                "stage": sid, "wave": wave, "waves": count_waves, "duration": duration, "boss": boss,
                "count": count, "ehp": ehp, "ehp_rate": ehp / max(duration, 1e-3), "dps": dps,
                "gold_before": gold, "income": income, "pressure": pressure, "ratio": ratio, "flag": flag,
            })
            gold += income
            prev_pressure = pressure
    return rows


# ---------------------------------------------------------------- 실측
def read_log(path):
    out = {}
    with open(path, encoding="utf-8", errors="ignore") as f:
        for line in f:
            m = BALANCE_LINE.search(line)
            if not m:
                continue
            fields = dict(kv.split("=", 1) for kv in m.group(1).split() if "=" in kv)
            out[(fields["stage"], int(fields["wave"]))] = fields
    return out


def phase_of(wave, waves):
    pos = (wave - 1) / (waves - 1) if waves > 1 else 1.0
    for name in ("Opening", "Middle", "Finale"):
        t = TARGETS[name]
        if num(t["From"]) <= pos <= num(t["To"]) + 1e-6:
            return name
    return "Middle"


def judge(value, low, high, low_word, high_word):
    if value < low:
        return low_word
    if value > high:
        return high_word
    return "적당"


def measured_verdicts(model, log):
    out = []
    for row in model:
        m = log.get((row["stage"], row["wave"]))
        if not m:
            continue
        phase = phase_of(row["wave"], row["waves"])
        t = TARGETS[phase]
        lost = num(m["lost"])
        front = num(m["front"])
        v_lost = judge(lost, num(t["LostMin"]), num(t["LostMax"]), "쉬움", "어려움")
        v_front = judge(front, num(t["FrontMin"]), num(t["FrontMax"]), "어려움", "쉬움")
        boil = [num(x) for x in m.get("boil", "").split("/") if x]
        dur = max(num(m["dur"]), 1e-3)
        out.append(dict(row, phase=phase, m=m, lost=lost, front=front, v_lost=v_lost, v_front=v_front,
                        fever_share=(boil[-1] / dur) if boil else 0.0, kill_rate=num(m["kills"]) / dur,
                        earned_rate=num(m["earned"]) / dur))
    return out


def stage_verdicts(log):
    out = []
    t = TARGETS["Stage"]
    for stage in STAGES:
        rows = [v for (s, _), v in log.items() if s == stage["Name"]]
        if not rows:
            continue
        last = max(rows, key=lambda r: int(r["wave"]))
        total = 1.0 - num(last["wall"])
        out.append({"stage": stage["Name"], "end": last["end"], "stars": last["stars"], "lost": total,
                    "verdict": judge(total, num(t["LostMin"]), num(t["LostMax"]), "쉬움", "어려움") if last["end"] == "win" else ("어려움" if last["end"] == "lose" else "중단"),
                    "time": num(last["time"])})
    return out


# ---------------------------------------------------------------- 출력
def stage_name(sid):
    for s in STAGES:
        if s["Name"] == sid:
            return LOC.get(s["NameKey"], sid)
    return sid


def main():
    model = static_model()
    log = read_log(sys.argv[1]) if len(sys.argv) > 1 and os.path.exists(sys.argv[1]) else {}
    verdicts = measured_verdicts(model, log) if log else []
    stages = stage_verdicts(log) if log else []
    os.makedirs(OUT, exist_ok=True)

    md = ["# 난이도 흐름 리포트", "",
          "압박 지수 = 적 체력/초 ÷ 그 웨이브 전까지 모은 금화 (정적 모델, 물결 압박·곰탕·오늘의 적 제외).",
          "실측 = 봇 플레이. 잃은 성벽·적 앞줄(0 성문 ~ 1 전장 끝)을 BalanceTarget.csv 목표와 비교.", ""]
    md += ["## 정적 모델", "", "| 스테이지 | 웨이브 | 적 수 | 적 체력/초 | 적 공격/초 | 모은 금화 | 압박 지수 | 전 웨이브 대비 | 표시 |", "|---|---|---|---|---|---|---|---|---|"]
    for r in model:
        md.append("| %s | %d/%d%s | %.0f | %.0f | %.0f | %.0f | %.3f | %s | %s |" % (
            stage_name(r["stage"]), r["wave"], r["waves"], " (보스)" if r["boss"] else "", r["count"], r["ehp_rate"], r["dps"],
            r["gold_before"], r["pressure"], "x%.2f" % r["ratio"] if r["ratio"] else "-", r["flag"]))
    if verdicts:
        md += ["", "## 실측 (봇)", "", "| 스테이지 | 웨이브 | 구간 | 잃은 성벽 | 적 앞줄 | 처치/초 | 금화/초 | 최대 적 | Fever 비율 | 판정 |", "|---|---|---|---|---|---|---|---|---|---|"]
        for v in verdicts:
            verdict = v["v_lost"] if v["v_lost"] != "적당" else v["v_front"]
            md.append("| %s | %d/%d | %s | %.1f%% | %.2f | %.1f | %.1f | %s | %.0f%% | %s |" % (
                stage_name(v["stage"]), v["wave"], v["waves"], v["phase"], v["lost"] * 100, v["front"], v["kill_rate"], v["earned_rate"],
                v["m"]["peakEnemy"], v["fever_share"] * 100, verdict))
        md += ["", "## 판 전체", "", "| 스테이지 | 결과 | 별 | 잃은 성벽 | 시간 | 판정 |", "|---|---|---|---|---|---|"]
        for s in stages:
            md.append("| %s | %s | %s | %.1f%% | %.0f초 | %s |" % (stage_name(s["stage"]), s["end"], s["stars"], s["lost"] * 100, s["time"], s["verdict"]))
    with open(os.path.join(OUT, "Report.md"), "w", encoding="utf-8") as f:
        f.write("\n".join(md) + "\n")
    with open(os.path.join(OUT, "Waves.csv"), "w", encoding="utf-8-sig", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Stage", "Wave", "Waves", "Enemies", "EnemyHPPerSec", "EnemyDPS", "GoldBefore", "Pressure", "Ratio", "Flag", "Lost", "Front", "KillsPerSec", "GoldPerSec", "FeverShare", "Verdict"])
        vmap = {(v["stage"], v["wave"]): v for v in verdicts}
        for r in model:
            v = vmap.get((r["stage"], r["wave"]))
            w.writerow([r["stage"], r["wave"], r["waves"], round(r["count"]), round(r["ehp_rate"]), round(r["dps"]), round(r["gold_before"]),
                        round(r["pressure"], 4), round(r["ratio"], 2) if r["ratio"] else "", r["flag"],
                        round(v["lost"], 3) if v else "", round(v["front"], 3) if v else "", round(v["kill_rate"], 2) if v else "",
                        round(v["earned_rate"], 2) if v else "", round(v["fever_share"], 2) if v else "",
                        (v["v_lost"] if v["v_lost"] != "적당" else v["v_front"]) if v else ""])

    # 콘솔 요약: 표시가 붙은 것만
    flags = [r for r in model if r["flag"]]
    for r in flags:
        print("정적  %s %d웨이브: 압박 x%.2f → %s" % (stage_name(r["stage"]), r["wave"], r["ratio"], r["flag"]))
    for v in verdicts:
        verdict = v["v_lost"] if v["v_lost"] != "적당" else v["v_front"]
        if verdict != "적당":
            print("실측  %s %d웨이브 (%s): 성벽 -%.1f%%, 앞줄 %.2f → %s" % (stage_name(v["stage"]), v["wave"], v["phase"], v["lost"] * 100, v["front"], verdict))
    for s in stages:
        print("판    %s: %s, 별 %s, 성벽 -%.1f%% → %s" % (stage_name(s["stage"]), s["end"], s["stars"], s["lost"] * 100, s["verdict"]))
    print("리포트: %s" % os.path.join(OUT, "Report.md"))


if __name__ == "__main__":
    main()
