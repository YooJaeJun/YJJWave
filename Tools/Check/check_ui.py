# -*- coding: utf-8 -*-
"""게임을 띄우지 않고 UI가 깨질 곳을 미리 찾는다 — 해상도·화면 비율마다 따로 계산한다.

게임 UI 규칙 (YJJWaveHUD)
  가상 화면 높이는 늘 1080, 가상 너비 = 1080 x 화면 비율 (4:3 이면 1440, 21:9 면 2520)
  배율 = 화면 높이 / 1080. 글꼴 포인트 = round(글자 크기 x 배율 x FontPointScale), 최소 MinFontSize
  → 작은 해상도에서는 최소 포인트 때문에 글자가 칸보다 상대적으로 커진다

검사하는 것 (해상도마다)
  1. 글자 폭: 실제 게임 글꼴(갈무리)로 ko·en 폭을 재서 칸을 넘는지 (자동 축소가 크면 경고, 축소해도 넘치면 깨짐)
  2. 전체 화면 창(주문·병영·도감·랭킹): 게임 LayoutBook·FitBoxGrid 와 같은 계산으로 식권 줄, 가운데 칸, 차림표 높이. 결과·양념·옵션 글자
  3. 월드맵: 동그라미와 이름표가 화면 밖으로 나가는지, 서로나 제목·창 식권과 겹치는지
  4. 특성: 별끼리 누를 만큼 벌어지는지
  5. 작은 글자가 화면 픽셀로 너무 작아지지 않는지
그리고 해상도와 상관없이: 현지화 키·빈칸·{n} 자리, 그림 번호가 아틀라스 안인지

  python Tools/Check/check_ui.py        # 문제만, 깨짐이 있으면 종료 코드 1
  python Tools/Check/check_ui.py -v     # 해상도별 배치 수치까지
"""
import csv
import glob
import math
import os
import re
import sys

from PIL import Image, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DATA = os.path.join(ROOT, "Content", "YJJWave", "Data")
ART = os.path.join(ROOT, "Content", "YJJWave", "Art")
FONTS = os.path.join(ROOT, "Content", "YJJWave", "Fonts")
SOURCE = os.path.join(ROOT, "Source", "YJJWave")
LANGS = ("ko", "en")
VIRTUAL_H = 1080.0
POINT_TO_PIXEL = 96.0 / 72.0          # Slate 포인트 → 화면 픽셀
SHRINK_WARN = 0.8                      # 자동 축소가 이보다 작으면 경고
TITLE_SHRINK_WARN = 0.65               # 큰 제목(54)은 이만큼 줄어도 충분히 크다
READABLE_PX = 11                       # 화면 픽셀로 이보다 작은 글자는 읽기 어렵다 (갈무리11 기준)
STAR_GAP_PX = 18                       # 특성 별 가운데 사이가 화면에서 이보다 좁으면 경고 (별을 누르기 어려움)
CELL_SHRINK_WARN = 0.6                 # 창 가운데 칸 이름은 이만큼 줄어도 읽힌다
DESIGN_W = 1920.0                      # 게임 DesignWidth
# 지원 해상도 (옵션 목록 + 흔한 모니터·창 비율): 여기서 깨지면 오류
RESOLUTIONS = [(1280, 720), (1366, 768), (1600, 900), (1920, 1080), (2560, 1440), (3840, 2160),
               (1280, 800), (1440, 900), (1680, 1050), (1920, 1200),
               (1024, 768), (1280, 1024), (2560, 1080), (3440, 1440)]
# 아주 작은 창: 깨지면 경고만
SMALL_WINDOWS = [(960, 540), (800, 600)]
ICON_COLUMNS = {"Icon": "UI", "IconCol": "UI", "Portrait": "UI", "AtlasCol": "Buildings"}
ATLAS_CELL_ROWS = {"UI": "UiCell", "Fx": "FxCell", "Buildings": "BuildingCell", "Units": "UnitCell"}
LAYOUT_CELL_PREFIX = {("Ui", "UI 칸"): "UI", ("Fx", "Fx 칸"): "Fx"}
VERBOSE = "-v" in sys.argv
ACCEPT = "--accept" in sys.argv
# 이 검사기가 따라 하는 게임 함수와 그 본문 지문. 게임 쪽이 바뀌면 검사기 계산도 맞춰 고친 뒤 --accept 로 새 지문을 적는다
# (2026-12-07: 게임 LayoutBook 이 자기 자신을 참조하는 버그가 있었는데 검사기는 의도한 식으로 계산해 통과시켰다)
# YJJWaveHUD.h RankColumns 와 같다 (순위·점수·처치·별·곰탕·영웅·시간·날짜)
RANK_COLUMNS = (0.08, 0.2, 0.14, 0.16, 0.1, 0.1, 0.1, 0.12)
RANK_HEADS = ("Rank.ColPlace", "Rank.ColScore", "Rank.ColKills", "Rank.ColStars", "Rank.ColHeat", "Rank.ColHero", "Rank.ColTime", "Rank.ColDate")
RESULT_BUTTONS = ("UI.WorldMap", "UI.Restart", "UI.NextStage")   # 게임 ResultButtonKeys

MIRRORED = {
    "LayoutBook": "a84275ae6828",
    "FitBoxGrid": "4a247d1e4940",
    "MapFit": "d86359ad6fcc",
    "TreeFitScale": "eecf022b989e",
    "MakeFont": "15741875aea5",
    "WrapText": "e4dac8f4c765",
}

errors, warnings, notes = [], [], []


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
HEROES = read_csv("Heroes.csv")
UNITS = {r["Name"]: r for r in read_csv("Units.csv")}
SKILLS = {r["Name"]: r for r in read_csv("Skills.csv")}
BUILDINGS = read_csv("Buildings.csv")
RECIPES = read_csv("Recipes.csv")
SPELLS = sorted({r["Spell"] for r in read_csv("Spells.csv") if r.get("Spell")})
REGIONS = read_csv("Regions.csv")
STAGES = read_csv("Stages.csv")
PERKS = read_csv("Perks.csv")
HALF = 0.5
QUARTER = 0.25


def loc(key, lang):
    row = LOC.get(key)
    return row[lang] if row else ""


def fmt(text, *args):
    for i, a in enumerate(args):
        text = text.replace("{%d}" % i, str(a))
    return text


# ---------------------------------------------------------------- 화면 한 장 (해상도 하나)
class Screen:
    def __init__(self, w, h, strict):
        self.w, self.h, self.strict = w, h, strict
        self.scale = h / VIRTUAL_H
        self.vw = w / self.scale
        self.tag = "%dx%d" % (w, h)
        self._fonts = {}
        self.shop = False   # 게임 bShopStyle: 국밥집 화면을 재는 중이면 글자 테두리가 없다

    def problem(self, msg):
        (errors if self.strict else warnings).append("[%s] %s" % (self.tag, msg))

    def warn(self, msg):
        warnings.append("[%s] %s" % (self.tag, msg))

    def point(self, size):
        return max(round(size * self.scale * L["FontPointScale"]), round(L["MinFontSize"]))

    def font(self, lang, point):
        key = (lang, point)
        if key not in self._fonts:
            name = loc("Font.File", lang) or "Galmuri11-Bold.ttf"
            self._fonts[key] = ImageFont.truetype(os.path.join(FONTS, name), max(1, round(point * POINT_TO_PIXEL)))
        return self._fonts[key]

    def width_at(self, text, size, lang, point):
        outline = 0 if self.shop else max(round(size * L["TextOutline"] * self.scale), 1)
        return (self.font(lang, point).getlength(text) + outline * 2) / self.scale

    def width(self, text, size, lang):
        return self.width_at(text, size, lang, self.point(size))

    def line_h(self, size):
        """글자 한 줄이 실제로 차지하는 높이 (가상 픽셀)"""
        return self.point(size) * POINT_TO_PIXEL / self.scale

    def fit_line(self, place, key, text, size, max_w, lang, shrinks, shrink_warn=SHRINK_WARN):
        """게임 MakeFont 와 같다: MaxWidth 가 있으면 포인트를 floor(비율) 로 줄이되 최소 포인트 아래로는 안 줄인다"""
        if not text:
            return
        point = self.point(size)
        w = self.width_at(text, size, lang, point)
        if w <= max_w:
            if VERBOSE:
                notes.append("[%s] ok [%s] %s %s 폭 %.0f/%.0f" % (self.tag, lang, place, key, w, max_w))
            return
        msg = "[%s] %s: %s \"%s\" 폭 %.0f / 칸 %.0f" % (lang, place, key, text, w, max_w)
        if not shrinks:
            self.problem(msg + " → 넘침")
            return
        small = max(math.floor(point * max_w / w), round(L["MinFontSize"]))
        w2 = self.width_at(text, size, lang, small)
        while w2 > max_w and small > round(L["MinFontSize"]):
            small -= 1
            w2 = self.width_at(text, size, lang, small)
        if w2 > max_w + 0.5:
            self.problem(msg + " → 최소 글꼴로 줄여도 %.0f 로 넘침" % w2)
        elif small / point < shrink_warn:
            self.warn(msg + " → %.0f%% 로 줄어듦" % (small / point * 100))

    def wrap(self, text, size, max_w, lang):
        out = []
        for para in text.split("\n"):
            line = ""
            for word in para.split():
                cand = word if not line else line + " " + word
                if self.width(cand, size, lang) > max_w and line:
                    out.append(line)
                    line = word
                else:
                    line = cand
            if line:
                out.append(line)
        return out

    def fit_wrap(self, place, key, text, size, max_w, lang):
        lines = self.wrap(text, size, max_w, lang) if text else []
        for line in lines:
            if self.width(line, size, lang) > max_w + 0.5:
                self.problem("[%s] %s: %s 한 단어가 칸보다 김 \"%s\" (%.0f > %.0f)" % (lang, place, key, line, self.width(line, size, lang), max_w))
        return lines


# ---------------------------------------------------------------- 게임 계산 따라 하기
def layout_book(s):
    """YJJWaveHUD_Menu.cpp LayoutBook 과 같다"""
    fit = min(max((s.vw - L["BookCenterMin"]) / (L["BookListW"] + L["BookInfoW"]), L["BookSideMin"]), 1.0)
    b = {"Fit": fit, "ListW": L["BookListW"] * fit, "InfoW": L["BookInfoW"] * fit}
    b["InfoX"] = s.vw - b["InfoW"]
    b["TextX"] = b["InfoX"] + L["WinInfoX"] * fit
    b["TextRight"] = s.vw - L["WinInfoX"] * fit
    b["TextW"] = b["TextRight"] - b["TextX"]
    b["CenterW"] = b["InfoX"] - b["ListW"]
    return b


def fit_box_grid(b, count):
    """FitBoxGrid 와 같다: 칸이 가장 커지는 열 수, 같으면 줄이 적은 쪽"""
    width = b["CenterW"] - L["WinGridX"] * b["Fit"] * 2
    tall = VIRTUAL_H - L["WinGridEnd"] - L["WinGridY"]
    best = (1, 0.0, 0)
    for cols in range(1, max(round(L["BoxCols"]), 1) + 1):
        rows = math.ceil(max(count, 1) / cols)
        cell = min(L["BoxCell"], (width - (cols - 1) * L["BoxGap"]) / cols, ((tall + L["BoxGap"]) / rows - L["BoxGap"]) / L["BoxTall"])
        if cell > best[1] or (cell == best[1] and rows < best[2]):
            best = (cols, cell, rows)
    return best[:2]


def check_side_cards(s):
    """전투 국밥집 화면: 식권·스킬 칸·솥 글자·꼬리표·다음 웨이브 식권. 게임 DrawTicket·DrawSkillTile·DrawPotPanel·DrawSpeedButton·DrawWaveButton 과 같은 식"""
    s.shop = True
    pad = L["ShopPad"]
    w = L["SidePanelW"] - pad * 2
    ticket_w = (w - L["ShopTicketGap"]) * HALF
    rows = math.ceil(max(int(T.get("LoadoutSlots", 4)), 1) / 2)
    pitch = (L["ShopSkillY"] - L["ShopRailY"]) / rows
    ticket_h = min(pitch - L["ShopTicketHang"] - L["ShopTicketGap"], L["ShopTicketH"])
    k = min(ticket_h / L["ShopTicketH"], 1)
    if ticket_h * (1 - (L["ShopTicketHead"] + L["ShopTicketFoot"]) / L["ShopTicketH"]) < L["ShopSkillIcon"] * HALF:
        s.problem("식권 %d줄: 그림 자리가 너무 낮음 (식권 높이 %.0f)" % (rows, ticket_h))
    tile_w = (w - L["ShopSkillGap"] * (len(SPELLS) - 1)) / max(len(SPELLS), 1)
    if L["ShopSkillY"] + L["ShopSkillH"] > L["ShopPotY"] or L["ShopPotY"] + L["ShopSlabY"] + L["ShopSlabH"] > VIRTUAL_H:
        s.problem("스킬 칸·솥 칸이 아래 칸이나 화면 끝을 넘음")
    pot_w = L["SidePanelW"] - pad - L["ShopPotTextX"]
    for lang in LANGS:
        name_w = ticket_w - L["ShopTicketNoW"] * k - pad
        for b in BUILDINGS:
            key = UNITS[b["Unit"]]["NameKey"] if b.get("Unit") else "Building." + b["Name"]
            s.fit_line("식권 이름", key, loc(key, lang), L["ShopTicketName"] * k, name_w, lang, True)
        gold_w = s.width(loc("Shop.Gold", lang), L["ShopTicketNote"] * k, lang)
        s.fit_line("식권 값", "9,999", "9,999", L["ShopTicketCost"] * k, ticket_w - pad * 1.5 - gold_w, lang, True)
        for sp in SPELLS:
            s.fit_line("스킬 칸 이름", "Spell." + sp, loc("Spell." + sp, lang), L["ShopSkillName"], tile_w - pad * HALF, lang, True)
        for r in STAGES:
            s.fit_line("간판 스테이지", r["NameKey"], loc(r["NameKey"], lang), L["ShopHeadName"], w - pad, lang, True)
        s.fit_line("솥 단추", "Shop.OpenPot", loc("Shop.OpenPot", lang), L["ShopSlabText"], w - L["ShopSlabKeyX"] * 3, lang, True)
        for r in read_csv("Broth.csv"):
            s.fit_line("국 이름", r["NameKey"], loc(r["NameKey"], lang), L["ShopPotName"], pot_w, lang, True)
        for r in read_csv("Boil.csv"):
            s.fit_line("끓기 이름", r["NameKey"], loc(r["NameKey"], lang), L["ShopBoilText"], pot_w * HALF, lang, True)
        s.fit_line("끓기 첫 설명", "Boil.Hint", loc("Boil.Hint", lang), L["SmallText"], w, lang, True)
        s.fit_line("옵션 꼬리표", "Shop.Options", loc("Shop.Options", lang), L["ShopTagText"], L["ShopTagW"] - pad, lang, True)
        s.fit_line("배속 꼬리표", "UI.Speed", fmt(loc("UI.Speed", lang), 2), L["ShopTagText"], L["ShopTagW"] - pad, lang, True)
        wave_w = L["ShopWaveW"] - L["ShopWaveNoW"] - pad * 2
        s.fit_line("다음 웨이브", "Shop.NextWave", loc("Shop.NextWave", lang), L["ShopWaveName"], wave_w, lang, True)
        s.fit_line("다음 웨이브 금화", "UI.CallWaveGold", fmt(loc("UI.CallWaveGold", lang), 999), L["ShopWaveNote"], wave_w, lang, True)
        for key in ("Ring.Upgrade", "Ring.Sell", "Ring.Max"):
            s.fit_line("막사 링 메뉴 버튼", key, loc(key, lang), L["SmallText"], L["RingButtonW"] - L["PanelPad"], lang, True)
    # 현황판이 오른쪽 위 꼬리표·식권과 겹치지 않는지
    mid = (L["SidePanelW"] + s.vw) * HALF
    right = s.vw - L["ShopTagRight"] - max(L["ShopTagW"] * 2 + L["ShopTagGap"], 0)
    if mid + L["ShopScoreW"] * HALF > right:
        s.problem("현황판이 배속·옵션 꼬리표와 겹침 (%.0f > %.0f)" % (mid + L["ShopScoreW"] * HALF, right))
    s.shop = False


def check_hero_menu(s):
    """영웅 창: 왼쪽 포스터 아래 영웅 식권, 오른쪽 차림표. 게임 DrawHeroPoster·DrawHeroLineup 과 같은 식"""
    s.shop = True
    pad = L["ShopPad"]
    left = s.vw * (1 - L["ShopMenuShare"])
    text_w = s.vw - left - L["ShopMenuPad"] * 2
    ticket_w = min(L["ShopHeroW"], (left - L["ShopHeroX"] * 2 - (len(HEROES) - 1) * L["ShopHeroGap"]) / len(HEROES))
    for lang in LANGS:
        souls_w = s.width(fmt(loc("Shop.Souls", lang), "99,999"), L["ShopSoul"], lang)
        s.fit_line("차림표 제목", "Shop.Menu", loc("Shop.Menu", lang), L["ShopTitle"], text_w - souls_w - L["ShopLeaderGap"], lang, True)
        s.fit_line("차림표 특선", "Shop.Special", loc("Shop.Special", lang), L["ShopSpecialText"], text_w * HALF, lang, True)
        s.fit_line("차림표 특선 옆", "Shop.Auto", loc("Shop.Auto", lang), L["ShopNoteText"], text_w * HALF - L["ShopLeaderGap"], lang, True)
        for key in ("Book.HP", "Book.Atk", "Book.Speed", "Shop.AtkSpeed"):
            s.fit_line("영웅 능력치", key, loc(key, lang), L["ShopStatText"], text_w - s.width("99,999", L["ShopStatText"], lang) - L["ShopLeaderGap"] * 3, lang, True)
        for i, h in enumerate(HEROES):
            soon = num(h.get("Soon")) > 0
            name_key = "Unit." + h["Name"] if soon else UNITS[h["Name"]]["NameKey"]
            for key in ("Shop.HeroSoon",) if soon else ("Book.EquippedNow", "Shop.HeroSwap", "Shop.HeroStage"):
                s.fit_line("영웅 식권 상태", key, fmt(loc(key, lang), i), L["ShopHeroNote"], ticket_w, lang, True)
            s.fit_line("영웅 식권 이름", name_key, loc(name_key, lang), L["ShopHeroName"], ticket_w - pad * 2, lang, True)
            if not loc("HeroTag." + h["Name"], lang):
                errors.append("현지화 키 없음: HeroTag.%s" % h["Name"])
            lines = s.fit_wrap("영웅 설명", h["DescKey"], loc(h["DescKey"], lang), L["ShopNoteText"], text_w, lang)
            if L["ShopDescY"] + len(lines) * L["ShopDescStep"] > L["ShopEquipY"]:
                s.problem("[%s] 영웅 %s 설명 %d줄이 출전 단추를 덮음" % (lang, h["Name"], len(lines)))
            for col in ("Skill1", "Skill2", "Skill3"):
                sk = SKILLS.get(h.get(col, ""))
                if sk:
                    cool_w = s.width(fmt(loc("UI.SkillCooldown", lang), round(num(sk["Cooldown"]))), L["ShopSkillRowText"], lang)
                    s.fit_line("특선 이름", sk["NameKey"], loc(sk["NameKey"], lang), L["ShopSkillRowText"], text_w - cool_w - L["ShopLeaderGap"] * 3, lang, True)
                    s.fit_line("특선 설명", sk["DescKey"], fmt(loc(sk["DescKey"], lang), sk["SummonCount"]), L["ShopNoteText"], text_w, lang, True)
            if soon:
                s.fit_line("특선 자리", "Shop.SoonSkill", loc("Shop.SoonSkill", lang), L["ShopNoteText"], text_w, lang, True)
            s.fit_line("영웅 합류 조건 단추", "UI.HeroSlotLocked", fmt(loc("UI.HeroSlotLocked", lang), i), L["ShopEquipText"], text_w - (L["ShopScrewX"] + L["ShopScrew"]) * 4, lang, True)
    s.shop = False


def map_fit(s):
    """MapFit 과 같다"""
    return min(max(s.vw / DESIGN_W, L["SpotMin"]), 1.0)


def tree_fit_scale(s, left):
    """TreeFitScale 과 같다: (배율, 별 네모의 화면 크기)"""
    xs, ys = [num(p["X"]) for p in PERKS], [num(p["Y"]) for p in PERKS]
    room = (s.vw - layout_book(s)["InfoW"] - L["TreeEdge"] * 2 - left, VIRTUAL_H - L["TreeEdge"] - L["TreeTop"])
    size = (max(max(xs) - min(xs), 1), max(max(ys) - min(ys), 1))
    return max(min(room[0] / size[0], room[1] / size[1]), 1e-6)


def num(value, default=0.0):
    try:
        return float(value)
    except (TypeError, ValueError):
        return default


# ---------------------------------------------------------------- 해상도마다 검사
def head_pair(s, place, b, x0, x1, key, note, lang):
    note_w = s.width(note, L["WinHeadNote"], lang) if note else 0
    s.fit_line(place + " 줄 제목", key, loc(key, lang), L["WinHead"], x1 - x0 - note_w - L["ShopLeaderGap"], lang, True)


def check_books(s):
    """전체 화면 창 (병영·주문·도감·랭킹·특성): 식권 줄 · 가운데 칸 · 차림표"""
    s.shop = True
    b = layout_book(s)
    fit = b["Fit"]
    if b["CenterW"] < L["BookCenterMin"] - 0.5:
        s.problem("창 가운데 폭 %.0f < 최소 %.0f (양옆이 %.0f%% 까지 줄었는데도 좁음)" % (b["CenterW"], L["BookCenterMin"], fit * 100))
    pad = L["ShopPad"] * HALF
    list_x = L["WinPadX"] * fit
    row_w = b["ListW"] - list_x * 2
    text_w = row_w * (1 - L["WinRowArt"]) - pad * 2
    slots = max(int(T.get("LoadoutSlots", 4)), 1)
    buildings = [("Building." + x["Name"], "") for x in BUILDINGS]
    spells = [("Spell." + x, "") for x in SPELLS]
    dishes = [(x["NameKey"], "") for x in RECIPES]
    stages = [(x["NameKey"], "") for x in STAGES]
    screens = (("병영", len(BUILDINGS), slots, buildings, "Shop.LoadoutHead", "Book.BarracksTitle"), ("주문", len(SPELLS), len(SPELLS), spells, "Shop.SpellHead", "Book.Spells"),
               ("도감", len(RECIPES), 1, dishes, "Book.Serving", "Shop.DexHead"), ("랭킹", 0, len(STAGES), stages, "Map.Ranking", ""))
    for name, count, rows, names, head, grid_head in screens:
        pitch = min(L["WinRowPitch"], (VIRTUAL_H - L["WinRowY"]) / max(rows, 1))
        row_h = min(L["WinRowH"], pitch - L["WinRowGap"])
        if row_h < L["WinRowName"] + L["WinRowValue"] * fit + pad * 4:
            s.problem("%s 창 식권 높이 %.0f 가 글자 두 줄보다 낮음" % (name, row_h))
        for lang in LANGS:
            head_pair(s, name + " 창", b, list_x, b["ListW"] - list_x, head, "4/4" if name in ("병영", "주문") else "", lang)
            for key, _ in names:
                if name in ("도감", "랭킹"):   # 값이 없는 식권은 이름을 두 줄로 나눈다
                    for line in s.wrap(loc(key, lang), L["WinRowName"], text_w, lang):
                        s.fit_line(name + " 창 식권 이름", key, line, L["WinRowName"], text_w, lang, True, TITLE_SHRINK_WARN)
                else:
                    s.fit_line(name + " 창 식권 이름", key, loc(key, lang), L["WinRowName"], text_w, lang, True, TITLE_SHRINK_WARN)
        if not count:
            continue
        cols, cell = fit_box_grid(b, count)
        if VERBOSE:
            notes.append("[%s] %s 창: 식권 줄 %.0f 가운데 %.0f 차림표 %.0f, %d열 칸 %.0f" % (s.tag, name, b["ListW"], b["CenterW"], b["InfoW"], cols, cell))
        if cell < L["BoxCell"] * HALF:
            s.problem("%s 창 칸이 %.0f 로 너무 작아짐 (디자인 %.0f)" % (name, cell, L["BoxCell"]))
        wide = cols * cell + (cols - 1) * L["BoxGap"]
        for lang in LANGS:
            head_pair(s, name + " 창 가운데", b, 0, wide, grid_head, "12/12", lang)
            for key, _ in names:
                s.fit_line(name + " 창 칸 이름", key, loc(key, lang), cell * L["WinCellName"], cell - cell * L["WinCellHead"] * HALF, lang, True, CELL_SHRINK_WARN)
            for key, _ in names:
                s.fit_line(name + " 창 제목", key, loc(key, lang), L["WinTitle"], b["TextW"], lang, True, TITLE_SHRINK_WARN)
    check_info_columns(s, b)
    s.shop = False


def info_text(s, place, key, text, y, size, w, lang):
    """DrawInfoText 와 같다: 다음 줄 높이"""
    return y + len(s.fit_wrap(place, key, text, size, w, lang)) * (size + L["ShopDescStep"] - L["ShopNoteText"])


def leader(s, place, name, value, size, w, lang):
    value_w = s.width(value, size, lang)
    s.fit_line(place, name, name, size, w - value_w - L["ShopLeaderGap"] * 3, lang, True)


def check_info_columns(s, b):
    w = b["TextW"]
    synergies = read_csv("Synergies.csv")
    names = {x["Name"]: x["NameKey"] for x in BUILDINGS}
    for lang in LANGS:
        for sp in SPELLS:
            y = info_text(s, "주문 설명", "SpellDesc." + sp, loc("SpellDesc." + sp, lang), L["WinDescY"], L["ShopNoteText"], w, lang)
            y += L["WinSectionGap"] * 2 + 6 * (L["ShopDescStep"] + L["CardLineGap"])
            if y > L["ShopBackY"] - L["ShopBackH"] * HALF:
                s.problem("[%s] 주문 %s 설명이 돌아가기 글자를 덮음 (%.0f)" % (lang, sp, y))
        for bd in BUILDINGS:
            y = info_text(s, "병영 설명", bd["DescKey"], loc(bd["DescKey"], lang), L["WinDescY"], L["ShopNoteText"], w, lang) + L["WinSectionGap"]
            y += (4 if bd.get("Unit") else 2) * L["WinRowStep"]
            mine = [x for x in synergies if x.get("Building") == bd["Name"]]
            if mine:
                y += L["WinSectionGap"] + L["WinRowStep"] + len(mine) * L["WinSmallStep"]
            if y - L["WinSmallStep"] * HALF > L["ShopEquipY"]:
                s.problem("[%s] 병영 %s 차림표가 단추를 덮음 (%.0f > %.0f)" % (lang, bd["Name"], y, L["ShopEquipY"]))
            for x in mine:
                leader(s, "병영 이웃", fmt(loc("Shop.NextTo", lang), loc(names[x["Neighbor"]], lang)), "+15% " + "체력", L["WinSmallRow"], w, lang)
        for key, value in (("Shop.BuildCost", fmt(loc("Shop.Coins", lang), "9,999")), ("Shop.Every", fmt(loc("Shop.EveryValue", lang), "12.5", 5))):
            leader(s, "병영 값", loc(key, lang), value, L["WinRow"], w, lang)
        for key in ("Book.Join", "Book.Leave", "Book.BarracksLocked", "Book.Serve", "Book.Serving", "Perk.Take", "Perk.Locked", "Perk.Taken", "Spell.Max"):
            s.fit_line("차림표 단추", key, loc(key, lang), L["ShopEquipText"], w - (L["ShopScrewX"] + L["ShopScrew"]) * 4, lang, True)
        for key in ("Perk.NeedSouls", "Spell.LevelUp"):
            s.fit_line("차림표 단추", key, fmt(loc(key, lang), "1,234"), L["ShopEquipText"], w - (L["ShopScrewX"] + L["ShopScrew"]) * 4, lang, True)
        for r in RECIPES:
            y = info_text(s, "요리 효과", r["DescKey"], loc(r["DescKey"], lang), L["WinArtY"] + L["WinSectionGap"], L["WinRow"], w, lang)
            y += L["WinSectionGap"] * 4 + L["WinSection"] + (L["WinArtH"] * HALF + L["ShopPad"]) * 2
            y = info_text(s, "도감 찾는 법", "Book.DexHint", loc("Book.DexHint", lang), y, L["ShopNoteText"], w, lang)
            if y > L["ShopEquipY"]:
                s.problem("[%s] 도감 %s 차림표가 단추를 덮음 (%.0f)" % (lang, r["NameKey"], y))
        for key in ("Book.Fallen", "Book.Aces"):
            s.fit_line("도감 기록", key, fmt(loc(key, lang), "123.4만"), L["ShopNoteText"], b["ListW"] - L["WinPadX"] * b["Fit"] * 2, lang, True)
        s.fit_line("도감 기록", "Book.Remember", loc("Book.Remember", lang), L["WinRowNote"], b["ListW"] - L["WinPadX"] * b["Fit"] * 2, lang, True)
        # 랭킹 장부
        board = b["TextRight"] - b["ListW"] - L["WinGridX"] * b["Fit"]
        for r in STAGES:
            s.fit_line("랭킹 제목", r["NameKey"], fmt(loc("Rank.BoardTitle", lang), loc(r["NameKey"], lang)), L["WinTitle"], board * HALF, lang, True, HALF)
        s.fit_line("랭킹 설명", "Rank.Hint", fmt(loc("Rank.Hint", lang), 25), L["WinRowNote"], board * HALF - L["ShopPad"], lang, True, TITLE_SHRINK_WARN)
        for key, share in zip(RANK_HEADS, RANK_COLUMNS):
            s.fit_line("랭킹 칸 머리", key, loc(key, lang), L["RankSmall"], board * share - L["ShopPad"] * HALF, lang, True, TITLE_SHRINK_WARN)
        s.fit_line("랭킹 진 판", "Rank.Lost", loc("Rank.Lost", lang), L["RankSmall"], board * RANK_COLUMNS[3] - L["ShopPad"] * HALF, lang, True)


def check_result(s):
    """결과 영수증 · 전리품 식권 · 양념 식권 · 옵션"""
    s.shop = True
    for won, room in ((True, L["ResRoom"]), (False, L["ResRoomLost"])):
        k = min((s.vw - L["ResEdge"] * 2) / room, 1)
        side = (room - L["ResW"] - L["ResGap"]) * k
        if side < L["ResSlabW"] * k * 0.8:
            s.problem("결과 창 오른쪽 자리 %.0f 가 단추 %.0f 보다 좁음" % (side, L["ResSlabW"] * k))
        for lang in LANGS:
            for key in RESULT_BUTTONS:
                s.fit_line("결과 단추", key, loc(key, lang), L["ResSlabText"] * k, min(L["ResSlabW"] * k, side) - (L["ShopScrewX"] + L["ShopScrew"]) * 4, lang, True)
            row_w = (L["ResW"] - L["ResPad"] * 2) * k
            for key, value in (("Shop.ResKills", fmt(loc("Shop.ResCount", lang), "9,999")), ("Shop.ResFallen", fmt(loc("Shop.ResHead", lang), "9,999")), ("Shop.ResScore", fmt(loc("Shop.ResPlace", lang), "1,234,567", 10)),
                               ("Shop.ResHeatUp", fmt(loc("Shop.ResHeatValue", lang), 3, 45, 45)), ("Shop.ResStock", "+99")):
                leader(s, "영수증 줄", loc(key, lang), value, L["ResRow"] * k, row_w, lang)
            for key in ("UI.NewBest", "Book.Remember"):
                s.fit_line("영수증 한 줄", key, loc(key, lang), L["ResSay"] * k, row_w, lang, True)
            if won:
                card = min(L["LootCardW"] * k, (side - 2 * L["LootGap"] * k) / 3)
                for x in read_csv("Loot.csv"):
                    if x.get("NameKey"):
                        s.fit_line("전리품 이름", x["NameKey"], fmt(loc(x["NameKey"], lang), loc(BUILDINGS[-1]["NameKey"], lang)), L["LootName"] * k, card - L["ShopPad"] * k * 2, lang, True, HALF)
    cards = 3
    total = cards * L["CardW"]   # 사이는 좁은 화면에서 0 까지 줄어든다
    if total + L["RailEnd"] * 2 > s.vw - L["SidePanelW"]:
        s.problem("양념 식권 %d장(%.0f)이 전장(%.0f)보다 넓음" % (cards, total, s.vw - L["SidePanelW"]))
    if L["CardRailY"] + L["ShopTicketHang"] + L["CardPickH"] > VIRTUAL_H:
        s.problem("양념 식권이 화면 아래로 넘침")
    for lang in LANGS:
        for c in read_csv("Cards.csv"):
            s.fit_line("양념 이름", c["NameKey"], loc(c["NameKey"], lang), L["CardName"], L["CardW"] - L["ShopPad"] * 2, lang, True)
        for key in ("UI.CardTitle", "UI.ScoopTitle"):
            s.fit_line("양념 제목", key, loc(key, lang), L["CardPlateText"], L["CardPlateW"] - L["ShopPad"] * 2, lang, True)
        for key in ("Option.Music", "Option.Sfx", "Option.Voice", "Option.Shake", "Option.Language", "Option.Resolution"):
            s.fit_line("옵션 이름", key, loc(key, lang), L["OptionsText"], L["OptionsLabelW"] - L["ShopPad"], lang, True)
        for key in ("Option.GiveUp", "Option.Close"):
            s.fit_line("옵션 단추", key, loc(key, lang), L["OptionsText"], L["OptionsCloseW"] - (L["ShopScrewX"] + L["ShopScrew"]) * 4, lang, True)
    s.shop = False


def check_map(s):
    """월드맵: 동그라미·이름표가 화면 밖으로 나가거나 서로, 걸이 식권, 제목과 겹치는지"""
    s.shop = True
    fit = map_fit(s)
    boxes = []
    for r in STAGES:
        x, y, rad = num(r["MapX"]) * s.vw, num(r["MapY"]) * VIRTUAL_H, L["SpotR"] * fit
        half_w = max(L["SpotSlipW"] * fit * HALF, rad)
        boxes.append((r["NameKey"], x - half_w, y - rad, x + half_w, y + rad - L["SpotSlipUp"] * fit + L["SpotSlipH"] * fit))
    for r in REGIONS:
        if num(r.get("Open")) == 0:
            x, y, rad = num(r["MapX"]) * s.vw, num(r["MapY"]) * VIRTUAL_H, L["SpotEmptyR"] * fit
            boxes.append((r["NameKey"], x - rad, y - rad, x + rad, y + rad))
    count = 6
    rail_w = count * L["RailTicketW"] + (count - 1) * L["RailTicketGap"] + L["RailEnd"] * 2
    rail = ("창 식권", s.vw - L["RailRight"] - rail_w, L["RailY"], s.vw, VIRTUAL_H)
    title_w = max(s.width(loc("Map.Title", l), L["MapTitle"], l) for l in LANGS)
    title = ("제목", L["MapTitleX"], L["MapTitleY"] - L["MapTitle"] * HALF, L["MapTitleX"] + title_w, L["MapHintY"] + L["MapHintText"] * HALF)
    if VERBOSE:
        notes.append("[%s] 월드맵: 동그라미 배율 %.2f, 창 식권 왼쪽 %.0f" % (s.tag, fit, rail[1]))
    if rail[1] < L["MapTitleX"] + s.width(loc("Shop.Back", "en"), L["ShopNoteText"], "en"):
        s.problem("월드맵 창 식권이 돌아가기 글자를 덮음")
    for i, (name, x0, y0, x1, y1) in enumerate(boxes):
        if x0 < 0 or y0 < 0 or x1 > s.vw or y1 > VIRTUAL_H:
            s.problem("월드맵 %s 가 화면 밖 (%.0f,%.0f ~ %.0f,%.0f)" % (name, x0, y0, x1, y1))
        for other, a0, b0, a1, b1 in boxes[i + 1:] + [rail, title]:
            if x0 < a1 and x1 > a0 and y0 < b1 and y1 > b0:
                s.warn("월드맵 %s 이(가) %s 와(과) 겹침" % (name, other))
    for lang in LANGS:
        for r in STAGES:
            s.fit_line("월드맵 이름표", r["NameKey"], loc(r["NameKey"], lang), L["SpotName"] * fit, (L["SpotSlipW"] - L["ShopPad"] * 2) * fit, lang, True)
        for r in REGIONS:
            s.fit_line("월드맵 지역", r["NameKey"], loc(r["NameKey"], lang), L["SpotEmptyName"] * fit, L["SpotEmptyR"] * fit * 2 - L["ShopPad"] * 2, lang, True)
        for key in ("Map.Heroes", "Map.Spells", "Map.Perks", "Map.Barracks", "Map.Dex", "Map.Ranking"):
            s.fit_line("월드맵 창 식권", key, loc(key, lang), L["RailText"], L["RailTicketW"] - L["ShopPad"], lang, True)
        for key in ("Title.Start", "Shop.Options", "Title.Quit"):
            s.fit_line("첫 화면 식권", key, loc(key, lang), L["SignTicketText"], L["SignTicketW"] - L["ShopPad"] * 2, lang, True)
        s.fit_line("첫 화면 간판", "Title.Name", loc("Title.Name", lang), L["SignName"], s.vw - L["SignScrewX"] * 4, lang, True, TITLE_SHRINK_WARN)
    s.shop = False


def check_tree(s):
    """특성: 별끼리 겹치지 않고 눌릴 만큼 벌어지는지"""
    pts = [(num(p["X"]), num(p["Y"]), p) for p in PERKS]
    near = min(math.hypot(a[0] - b[0], a[1] - b[1]) for i, a in enumerate(pts) for b in pts[i + 1:])
    for where, left in (("월드맵", 0.0), ("전장", L["SidePanelW"])):
        scale = tree_fit_scale(s, left)
        gap = near * scale * s.scale
        if VERBOSE:
            notes.append("[%s] %s 특성 배율 %.3f, 가장 가까운 별 사이 화면 %.0f픽셀" % (s.tag, where, scale, gap))
        if gap < STAR_GAP_PX:
            s.warn("%s 특성 별 사이가 화면 %.0f픽셀로 좁음" % (where, gap))


def check_readable(s):
    for name in ("TinyText", "SmallText"):
        px = s.point(L[name]) * POINT_TO_PIXEL
        if px < READABLE_PX:
            s.warn("%s 가 화면 %.0f픽셀로 작음" % (name, px))


# ---------------------------------------------------------------- 해상도와 무관
def function_body(name):
    """Source 에서 AYJJWaveHUD::이름( 의 본문을 찾아 주석·공백을 뺀 글"""
    import hashlib
    for base, _, files in os.walk(os.path.join(SOURCE, "UI")):
        for f in files:
            if not f.endswith(".cpp"):
                continue
            with open(os.path.join(base, f), encoding="utf-8-sig") as src:
                text = src.read()
            m = re.search(r"AYJJWaveHUD::%s\(" % name, text)
            if not m:
                continue
            start = text.index("{", m.end())
            depth = 0
            for i in range(start, len(text)):
                depth += {"{": 1, "}": -1}.get(text[i], 0)
                if depth == 0:
                    body = re.sub(r"//[^\n]*", "", text[start:i + 1])
                    return hashlib.sha1(re.sub(r"\s+", "", body).encode("utf-8")).hexdigest()[:12]
    return None


def check_mirror():
    for name, expected in MIRRORED.items():
        now = function_body(name)
        if ACCEPT:
            print('    "%s": "%s",' % (name, now))
        elif now is None:
            errors.append("게임 함수 %s 를 못 찾음 → 검사기 계산을 게임에 맞춰 고칠 것" % name)
        elif now != expected:
            errors.append("게임 함수 %s 가 바뀜 (지문 %s → %s) → 검사기 계산을 맞춘 뒤 --accept" % (name, expected, now))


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
    for sp in SPELLS:
        used.update(("Spell." + sp, "SpellDesc." + sp))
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


def check_icons():
    cells = {}
    for name, row in ATLAS_CELL_ROWS.items():
        path = os.path.join(ART, name + ".png")
        if not os.path.exists(path):
            errors.append("아틀라스 파일 없음: %s.png" % name)
            cells[name] = 0
            continue
        w, h = Image.open(path).size
        cells[name] = int(w // L[row]) * int(h // L[row])
    for name in os.listdir(DATA):
        if not name.endswith(".csv"):
            continue
        for row in read_csv(name):
            for col, atlas in ICON_COLUMNS.items():
                value = (row.get(col) or "").strip()
                if re.fullmatch(r"\d+", value) and int(value) >= cells[atlas]:
                    errors.append("그림 번호 범위 밖: %s %s.%s = %s (%s.png 칸 %d개)" % (name, row.get("Name"), col, value, atlas, cells[atlas]))
    with open(os.path.join(DATA, "UILayout.csv"), encoding="utf-8-sig", newline="") as f:
        for row in csv.DictReader(f):
            for (prefix, note), atlas in LAYOUT_CELL_PREFIX.items():
                if row["Name"].startswith(prefix) and row["Note"].startswith(note) and int(float(row["Value"])) >= cells[atlas]:
                    errors.append("그림 번호 범위 밖: UILayout %s = %s (%s.png 칸 %d개)" % (row["Name"], row["Value"], atlas, cells[atlas]))


def check_columns():
    """표 줄마다 칸 수가 첫 줄과 같은지 (설명에 쉼표를 그냥 쓰면 게임이 그 줄을 버린다)"""
    for path in sorted(glob.glob(os.path.join(DATA, "*.csv"))):
        with open(path, encoding="utf-8-sig", newline="") as f:
            rows = list(csv.reader(f))
        for number, row in enumerate(rows, 1):
            if row and len(row) != len(rows[0]):
                errors.append("칸 수가 다르다: %s %d째 줄 %s (%d칸, 원래 %d칸)" % (os.path.basename(path), number, row[0], len(row), len(rows[0])))


def main():
    check_mirror()
    if ACCEPT:
        return 0
    check_columns()
    check_loc()
    check_icons()
    for (w, h), strict in [(r, True) for r in RESOLUTIONS] + [(r, False) for r in SMALL_WINDOWS]:
        s = Screen(w, h, strict)
        check_books(s)
        check_result(s)
        check_side_cards(s)
        check_hero_menu(s)
        check_map(s)
        check_tree(s)
        check_readable(s)
    for n in notes:
        print("  " + n)
    # 같은 문구가 여러 해상도에서 나오면 해상도만 모아 한 줄로
    for title, items in (("경고", warnings), ("깨짐", errors)):
        merged = {}
        for item in items:
            m = re.match(r"\[(\d+x\d+)\] (.*)", item)
            key, res = (m.group(2), m.group(1)) if m else (item, "")
            if res not in merged.setdefault(key, []):
                merged[key].append(res)
        for msg, res in merged.items():
            res = [r for r in res if r]
            print("%s  %s%s" % (title, ("[" + ", ".join(res) + "] ") if res else "", msg))
    print("UI 검사 (해상도 %d종 + 작은 창 %d종): 깨짐 %d, 경고 %d" % (len(RESOLUTIONS), len(SMALL_WINDOWS), len(errors), len(warnings)))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
