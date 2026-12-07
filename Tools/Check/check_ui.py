# -*- coding: utf-8 -*-
"""게임을 띄우지 않고 UI가 깨질 곳을 미리 찾는다.

검사하는 것
  1. 현지화: 코드·표에서 쓰는 글 키가 Localization.csv 에 있고 ko·en 둘 다 채워졌는지, {0} 자리 수가 같은지
  2. 그림 번호: 표의 Icon·IconCol·Portrait·AtlasCol, UILayout 의 UI 칸·Fx 칸이 아틀라스 칸 수 안인지
  3. 글자 폭: 실제 게임 글꼴(갈무리)로 ko·en 글자 폭을 재서 정해진 칸을 넘는지 (넘으면 깨짐, 자동 축소가 크면 경고)
  4. 배치: 전체 화면 창(영웅·주문·병영·도감) 목록 칸, 가운데 장착 칸, 오른쪽 설명 높이가 패널 안에 들어가는지

  python Tools/Check/check_ui.py          # 문제만 출력, 깨짐이 있으면 종료 코드 1
  python Tools/Check/check_ui.py -v       # 칸마다 여유까지 출력
"""
import csv
import math
import os
import re
import sys

from PIL import ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DATA = os.path.join(ROOT, "Content", "YJJWave", "Data")
ART = os.path.join(ROOT, "Content", "YJJWave", "Art")
FONTS = os.path.join(ROOT, "Content", "YJJWave", "Fonts")
SOURCE = os.path.join(ROOT, "Source", "YJJWave")
LANGS = ("ko", "en")
VIRTUAL_W = 1920.0
VIRTUAL_H = 1080.0
# Slate 글꼴 포인트 → 픽셀 (96 DPI)
POINT_TO_PIXEL = 96.0 / 72.0
# 자동 축소가 이보다 작아지면 경고 (글자가 눈에 띄게 작아짐)
SHRINK_WARN = 0.85
# 표 열 중 그림 칸 번호 → 아틀라스
ICON_COLUMNS = {"Icon": "UI", "IconCol": "UI", "Portrait": "UI", "AtlasCol": "Buildings"}
ATLAS_CELL_ROWS = {"UI": "UiCell", "Fx": "FxCell", "Buildings": "BuildingCell", "Units": "UnitCell"}
# UILayout 줄 이름 앞머리 + 설명 앞머리 → 아틀라스
LAYOUT_CELL_PREFIX = {("Ui", "UI 칸"): "UI", ("Fx", "Fx 칸"): "Fx"}
VERBOSE = "-v" in sys.argv

errors = []
warnings = []
notes = []


def read_csv(name):
    with open(os.path.join(DATA, name), encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def table(name):
    out = {}
    for row in read_csv(name):
        try:
            out[row["Name"]] = float(row["Value"])
        except ValueError:
            out[row["Name"]] = row["Value"]
    return out


L = table("UILayout.csv")
T = table("Tuning.csv")
LOC = {row["Key"]: row for row in read_csv("Localization.csv")}


def loc(key, lang):
    row = LOC.get(key)
    return row[lang] if row else ""


def fmt(text, *args):
    for i, a in enumerate(args):
        text = text.replace("{%d}" % i, str(a))
    return text


# ---------------------------------------------------------------- 글꼴
_fonts = {}


def font_for(lang, size):
    """게임의 MakeFont 와 같은 크기: 포인트 = 글자 크기 x FontPointScale (최소 MinFontSize)"""
    point = max(round(size * L["FontPointScale"]), round(L["MinFontSize"]))
    key = (lang, point)
    if key not in _fonts:
        file_name = loc("Font.File", lang) or "Galmuri11-Bold.ttf"
        _fonts[key] = ImageFont.truetype(os.path.join(FONTS, file_name), max(1, round(point * POINT_TO_PIXEL)))
    return _fonts[key]


def width(text, size, lang):
    outline = max(round(size * L["TextOutline"]), 1)
    return font_for(lang, size).getlength(text) + outline * 2


def wrap(text, size, max_w, lang):
    """게임 WrapText 와 같다: 줄 단위로 나누고 공백 단어를 이어 붙이다 넘으면 다음 줄"""
    out = []
    for para in text.split("\n"):
        line = ""
        for word in para.split():
            cand = word if not line else line + " " + word
            if width(cand, size, lang) > max_w and line:
                out.append(line)
                line = word
            else:
                line = cand
        if line:
            out.append(line)
    return out


def where(lang, place, key):
    return "[%s] %s: %s" % (lang, place, key)


def fit_line(place, key, text, size, max_w, lang, shrinks):
    """한 줄 글자. shrinks = 게임이 MaxWidth 로 줄여 주는 자리 (넘으면 경고), 아니면 넘치면 깨짐"""
    if not text:
        return
    w = width(text, size, lang)
    msg = "%s \"%s\" 폭 %.0f / 칸 %.0f" % (where(lang, place, key), text, w, max_w)
    if w <= max_w:
        if VERBOSE:
            notes.append("ok " + msg)
        return
    if shrinks:
        scale = max_w / w
        if scale < SHRINK_WARN:
            warnings.append("%s → %.0f%% 로 줄어듦" % (msg, scale * 100))
    else:
        errors.append(msg + " → 넘침")


def fit_wrap(place, key, text, size, max_w, lang, max_lines):
    if not text:
        return []
    lines = wrap(text, size, max_w, lang)
    for line in lines:
        if width(line, size, lang) > max_w:
            errors.append("%s 한 단어가 칸보다 김: \"%s\"" % (where(lang, place, key), line))
    if max_lines and len(lines) > max_lines:
        errors.append("%s %d줄 (최대 %d): \"%s\"" % (where(lang, place, key), len(lines), max_lines, text))
    elif VERBOSE:
        notes.append("ok %s %d줄" % (where(lang, place, key), len(lines)))
    return lines


# ---------------------------------------------------------------- 1. 현지화
def check_loc():
    used = set()
    pattern = re.compile(r'YJJLoc::(?:Get|Format)\(TEXT\("([A-Za-z0-9_]+\.[A-Za-z0-9_.]*[A-Za-z0-9_])"\)')
    for base, _, files in os.walk(SOURCE):
        for f in files:
            if f.endswith((".cpp", ".h")):
                with open(os.path.join(base, f), encoding="utf-8-sig", errors="ignore") as src:
                    used.update(pattern.findall(src.read()))
    for name in os.listdir(DATA):
        if not name.endswith(".csv") or name == "Localization.csv":
            continue
        for row in read_csv(name):
            for col, value in row.items():
                if col and col.endswith("Key") and value and "." in value and not value.endswith("."):
                    used.add(value)
    for row in read_csv("Spells.csv"):
        if row.get("Spell"):
            used.add("Spell." + row["Spell"])
            used.add("SpellDesc." + row["Spell"])
    placeholder = re.compile(r"\{\d+\}")
    for key in sorted(used):
        row = LOC.get(key)
        if not row:
            errors.append("현지화 키 없음: %s" % key)
            continue
        for lang in LANGS:
            if not row[lang].strip():
                errors.append("현지화 빈칸 [%s]: %s" % (lang, key))
        if set(placeholder.findall(row["ko"])) != set(placeholder.findall(row["en"])):
            errors.append("현지화 {n} 자리가 ko·en 다름: %s" % key)


# ---------------------------------------------------------------- 2. 그림 번호
def atlas_cells(name):
    from PIL import Image
    path = os.path.join(ART, name + ".png")
    if not os.path.exists(path):
        errors.append("아틀라스 파일 없음: %s.png" % name)
        return 0
    cell = L[ATLAS_CELL_ROWS[name]]
    w, h = Image.open(path).size
    return int(w // cell) * int(h // cell)


def check_icons():
    cells = {name: atlas_cells(name) for name in ATLAS_CELL_ROWS}
    for name in os.listdir(DATA):
        if not name.endswith(".csv"):
            continue
        for row in read_csv(name):
            for col, atlas in ICON_COLUMNS.items():
                value = (row.get(col) or "").strip()
                if not value or not re.fullmatch(r"-?\d+", value):
                    continue
                index = int(value)
                if index < 0:
                    continue  # -1 = 그림 없음
                if index >= cells[atlas]:
                    errors.append("그림 번호 범위 밖: %s %s.%s = %d (%s.png 칸 %d개)" % (name, row.get("Name"), col, index, atlas, cells[atlas]))
    with open(os.path.join(DATA, "UILayout.csv"), encoding="utf-8-sig", newline="") as f:
        for row in csv.DictReader(f):
            for (prefix, note), atlas in LAYOUT_CELL_PREFIX.items():
                if row["Name"].startswith(prefix) and row["Note"].startswith(note):
                    index = int(float(row["Value"]))
                    if index >= cells[atlas]:
                        errors.append("그림 번호 범위 밖: UILayout %s = %d (%s.png 칸 %d개)" % (row["Name"], index, atlas, cells[atlas]))
    for row in read_csv("Units.csv"):
        if row.get("BigRow", "").strip() not in ("", "-1") and not os.path.exists(os.path.join(ART, "Big_%s.png" % row["Name"])):
            warnings.append("큰 그림 파일 없음 (작은 그림을 키워 흐려짐): Big_%s.png" % row["Name"])


# ---------------------------------------------------------------- 3. 글자 폭
def check_text():
    heroes = read_csv("Heroes.csv")
    units = {r["Name"]: r for r in read_csv("Units.csv")}
    skills = {r["Name"]: r for r in read_csv("Skills.csv")}
    buildings = read_csv("Buildings.csv")
    recipes = read_csv("Recipes.csv")
    spells = sorted({r["Spell"] for r in read_csv("Spells.csv") if r.get("Spell")})
    pad = L["BookPad"]
    info_text_w = L["BookInfoW"] - pad * 2
    for lang in LANGS:
        # 월드맵 아이콘 버튼 글자 (버튼 아래 작은 판)
        for key in ("Map.Heroes", "Map.Spells", "Map.Perks", "Map.Barracks", "Map.Dex"):
            fit_line("월드맵 버튼", key, loc(key, lang), L["MidText"], L["MapButtonSize"], lang, True)
        fit_line("월드맵 타이틀로 버튼", "Map.Back", loc("Map.Back", lang), L["MidText"], L["TitleButtonW"] - L["PanelPad"], lang, True)
        # 전체 화면 창 버튼·목록 제목
        for key in ("Book.Equip", "Book.EquippedNow", "Book.Join", "Book.Leave"):
            fit_line("창 버튼", key, loc(key, lang), L["MidText"], info_text_w - L["PanelPad"], lang, True)
        for key in ("Book.Heroes", "Book.Spells", "Book.BarracksTitle", "Book.DexTitle"):
            fit_line("창 목록 제목", key, loc(key, lang), L["BigText"], L["BookListW"] - pad * 2, lang, False)
        # 오른쪽 큰 제목 (한 줄, 넘치면 게임이 줄인다)
        titles = [units[h["Name"]]["NameKey"] for h in heroes if h["Name"] in units]
        titles += ["Spell." + s for s in spells]
        titles += [b["NameKey"] for b in buildings] + [r["NameKey"] for r in recipes] + ["Book.DexUnknown"]
        for key in titles:
            fit_line("창 큰 제목", key, loc(key, lang), L["TitleText"], info_text_w, lang, True)
        # 설명 (줄 수)
        for h in heroes:
            fit_wrap("영웅 설명", h["DescKey"], loc(h["DescKey"], lang), L["SmallText"], info_text_w, lang, 3)
        for b in buildings:
            fit_wrap("병영 설명", b["DescKey"], loc(b["DescKey"], lang), L["SmallText"], info_text_w, lang, 3)
        for s in spells:
            fit_wrap("주문 설명", "SpellDesc." + s, loc("SpellDesc." + s, lang), L["SmallText"], info_text_w, lang, 3)
        # 영웅 잠긴 출전 칸 (칸 안 줄바꿈, 두 줄까지)
        slot_text = fmt(loc("UI.HeroSlotLocked", lang), int(T.get("HeroSlot2Stage", 3)))
        fit_wrap("영웅 잠긴 칸", "UI.HeroSlotLocked", slot_text, L["TinyText"], L["BookSlotSize"] - L["PanelPad"] * 2, lang, 2)
        fit_line("영웅 잠긴 칸", "Book.Locked", loc("Book.Locked", lang), L["SmallText"], L["BookSlotSize"] - L["PanelPad"] * 2, lang, False)
        # 영웅 스킬 줄: 이름 · 종류 (쿨타임 글자 자리 빼고)
        icon = L["TipLineH"] + pad * 0.5
        skill_w = L["BookInfoW"] - pad * 3 - icon - L["BookCooldownW"]
        for h in heroes:
            for col in ("Skill1", "Skill2", "Skill3"):
                s = skills.get(h.get(col, ""))
                if s:
                    text = loc(s["NameKey"], lang) + " · " + loc("SkillKind." + s["Kind"], lang)
                    fit_line("영웅 스킬 줄", s["NameKey"], text, L["SmallText"], skill_w, lang, True)


# ---------------------------------------------------------------- 4. 배치
def fit_book_tiles(count, avail):
    """게임 FitBookTiles 와 같은 계산"""
    width_ = L["BookListW"] - L["BookPad"] * 2
    gap = L["BookTileGap"]
    cols = max(1, math.floor((width_ + gap) / (L["BookTileSize"] + gap)))
    while True:
        rows = math.ceil(count / cols)
        size = min(L["BookTileSize"], (width_ - (cols - 1) * gap) / cols, (avail + gap) / rows - gap)
        if size >= L["BookTileMin"] or cols >= count:
            return cols, size
        cols += 1


def check_layout():
    pad = L["BookPad"]
    top = pad * 2 + L["BookCloseSize"]
    bottom = VIRTUAL_H - pad
    grid_top = top + pad * 2 + L["BigText"]
    avail = bottom - pad - grid_top
    lists = {"병영": len(read_csv("Buildings.csv")), "도감": len(read_csv("Recipes.csv"))}
    for name, count in lists.items():
        cols, size = fit_book_tiles(count, avail)
        need = math.ceil(count / cols) * (size + L["BookTileGap"]) - L["BookTileGap"]
        msg = "%s 목록 %d개 → %d열 칸 %.0f, 높이 %.0f / %.0f" % (name, count, cols, size, need, avail)
        if need > avail + 0.5 or size < L["BookTileMin"]:
            errors.append(msg + " → 넘침")
        elif VERBOSE:
            notes.append("ok " + msg)
    # 영웅·주문 목록은 칸 크기 고정
    cols = max(1, math.floor((L["BookListW"] - pad) / (L["BookTileSize"] + L["BookTileGap"])))
    spell_count = len({r["Spell"] for r in read_csv("Spells.csv") if r.get("Spell")})
    fixed_top = top + pad * 2 + L["BigText"]
    for name, count in (("영웅", len(read_csv("Heroes.csv"))), ("주문", spell_count)):
        need = math.ceil(count / cols) * (L["BookTileSize"] + L["BookTileGap"]) - L["BookTileGap"]
        if fixed_top + need > bottom - pad:
            errors.append("%s 목록 %d개가 패널 아래로 넘침 (%.0f > %.0f)" % (name, count, fixed_top + need, bottom - pad))
    # 가운데 장착 칸 줄
    center_w = VIRTUAL_W - pad - L["BookInfoW"] - (pad + L["BookListW"])
    for name, slots in (("병영 출전", int(T.get("LoadoutSlots", 4))), ("주문 장착", spell_count), ("영웅 출전", 2)):
        need = slots * L["BookSlotSize"] + (slots - 1) * L["BookTileGap"]
        if need > center_w:
            errors.append("%s 칸 %d개 폭 %.0f > 가운데 %.0f" % (name, slots, need, center_w))
    # 영웅 오른쪽 설명 높이 (제목·설명·능력치·스킬) 가 출전 버튼 위에서 끝나는지
    button_top = bottom - pad - L["ResultButtonH"]
    skills_per_hero = 3
    for lang in LANGS:
        for h in read_csv("Heroes.csv"):
            lines = wrap(loc(h["DescKey"], lang), L["SmallText"], L["BookInfoW"] - pad * 2, lang)
            icon = L["TipLineH"] + pad * 0.5
            y = top + pad + L["TitleText"] + L["BookTitleGap"] + len(lines) * L["TipLineH"] + pad * 0.5
            y += 3 * L["TipLineH"] + pad * 0.5 + L["MidText"] + pad * 0.5 + skills_per_hero * (icon + pad * 0.25)
            if y > button_top:
                errors.append("[%s] 영웅 %s 설명이 출전 버튼을 덮음 (%.0f > %.0f)" % (lang, h["Name"], y, button_top))


def main():
    check_loc()
    check_icons()
    check_text()
    check_layout()
    for n in notes:
        print("  " + n)
    for w in warnings:
        print("경고  " + w)
    for e in errors:
        print("깨짐  " + e)
    print("UI 검사: 깨짐 %d, 경고 %d" % (len(errors), len(warnings)))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
