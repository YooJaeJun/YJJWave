# -*- coding: utf-8 -*-
"""게임을 띄우지 않고 UI가 깨질 곳을 미리 찾는다 — 해상도·화면 비율마다 따로 계산한다.

게임 UI 규칙 (YJJWaveHUD)
  가상 화면 높이는 늘 1080, 가상 너비 = 1080 x 화면 비율 (4:3 이면 1440, 21:9 면 2520)
  배율 = 화면 높이 / 1080. 글꼴 포인트 = round(글자 크기 x 배율 x FontPointScale), 최소 MinFontSize
  → 작은 해상도에서는 최소 포인트 때문에 글자가 칸보다 상대적으로 커진다

검사하는 것 (해상도마다)
  1. 글자 폭: 실제 게임 글꼴(갈무리)로 ko·en 폭을 재서 칸을 넘는지 (자동 축소가 크면 경고, 축소해도 넘치면 깨짐)
  2. 전체 화면 창(영웅·주문·병영·도감): 게임 LayoutBook 과 같은 계산으로 목록 칸, 가운데 그림·장착 칸, 오른쪽 설명 높이
  3. 월드맵: 그림 맞춤(MapFit)에서 지역·스테이지 이름 띠가 화면 밖으로 나가는지, 버튼과 겹치는지
  4. 특성 성좌: 화면에 맞춘 배율이 너무 작아지지 않는지
  5. 작은 글자가 화면 픽셀로 너무 작아지지 않는지
그리고 해상도와 상관없이: 현지화 키·빈칸·{n} 자리, 그림 번호가 아틀라스 안인지

  python Tools/Check/check_ui.py        # 문제만, 깨짐이 있으면 종료 코드 1
  python Tools/Check/check_ui.py -v     # 해상도별 배치 수치까지
"""
import csv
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
TREE_MIN_SHARE = 0.6                   # 성좌가 디자인 배율의 이 비율보다 작아지면 경고 (별을 누르기 어려움)
HERO_MIN_SHARE = 0.55                  # 가운데 큰 그림이 디자인 크기의 이 비율보다 작아지면 경고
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

MIRRORED = {
    "LayoutBook": "1c432551573d",
    "FitBookTiles": "4fb1285f5750",
    "FitBoxGrid": "a59413a6c73c",
    "MapFit": "02f0abb0760e",
    "TreeFitScale": "eadf6c629f54",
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
def layout_book(s, center_slots):
    """YJJWaveHUD_Menu.cpp LayoutBook 과 같다"""
    pad = L["BookPad"]
    b = {"Top": pad * 2 + L["BookCloseSize"], "Bottom": VIRTUAL_H - pad}
    fit = min(max((s.vw - pad * 2 - L["BookCenterMin"]) / (L["BookListW"] + L["BookInfoW"]), L["BookSideMin"]), 1.0)
    b["ListX"] = pad
    b["ListW"] = L["BookListW"] * fit
    b["InfoW"] = L["BookInfoW"] * fit
    b["InfoX"] = s.vw - pad - b["InfoW"]
    b["CenterW"] = b["InfoX"] - (b["ListX"] + b["ListW"])
    b["CenterX"] = b["ListX"] + b["ListW"] + b["CenterW"] * HALF
    slots = max(center_slots, 1)
    b["SlotSize"] = min(L["BookSlotSize"], (b["CenterW"] - pad - (slots - 1) * L["BookTileGap"]) / slots)
    slot_top = b["Bottom"] - pad - b["SlotSize"] - L["MidText"] - pad
    b["HeroSize"] = min(L["BookHeroSize"], b["CenterW"] - pad, (slot_top - b["Top"]) / max(L["FootAnchor"], 1e-6))
    b["Fit"] = fit
    return b


def fit_book_tiles(b, count, avail):
    """FitBookTiles 와 같다"""
    width = b["ListW"] - L["BookPad"] * 2
    gap = L["BookTileGap"]
    cols = max(1, math.floor((width + gap) / (L["BookTileSize"] + gap)))
    while True:
        rows = math.ceil(count / cols)
        size = min(L["BookTileSize"], (width - (cols - 1) * gap) / cols, (avail + gap) / rows - gap)
        if size >= L["BookTileMin"] or cols >= count:
            return cols, size
        cols += 1


def fit_box_grid(b, count, cell, avail):
    """FitBoxGrid 와 같다"""
    width = b["CenterW"] - L["BookPad"] * 2
    gap = L["BoxGap"]
    cols = min(max(math.floor((width + gap) / (cell + gap)), 1), max(round(L["BoxCols"]), 1))
    rows = math.ceil(max(count, 1) / cols)
    return cols, min(cell, (width - (cols - 1) * gap) / cols, (avail + gap) / rows - gap)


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
            name_key = UNITS[h["Name"]]["NameKey"]
            for key in ("Book.EquippedNow", "Shop.HeroSwap", "Shop.HeroStage"):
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
            s.fit_line("영웅 합류 조건 단추", "UI.HeroSlotLocked", fmt(loc("UI.HeroSlotLocked", lang), i), L["ShopEquipText"], text_w - (L["ShopScrewX"] + L["ShopScrew"]) * 4, lang, True)
    s.shop = False


def check_box_books(s):
    """병영 창: 왼쪽 출전 줄 + 가운데 상자 (포켓몬 상자식)"""
    pad = L["BookPad"]
    tune_slots = max(int(T.get("LoadoutSlots", 4)), 1)
    for name, count, cell, slots, row_h, title in (("병영", len(BUILDINGS), L["BoxCell"], tune_slots, L["PartyRowH"], "Book.BarracksTitle"),):
        b = layout_book(s, slots)
        top = b["Top"] + pad * 2 + L["BigText"]
        avail = b["Bottom"] - pad - top
        cols, size = fit_box_grid(b, count, cell, avail)
        if VERBOSE:
            notes.append("[%s] %s 상자: %d열 칸 %.0f (디자인 %.0f)" % (s.tag, name, cols, size, cell))
        if size < cell * HALF:
            s.problem("%s 상자 칸이 %.0f 로 너무 작아짐 (디자인 %.0f)" % (name, size, cell))
        row = min(row_h, (avail + L["BookTileGap"]) / slots - L["BookTileGap"])
        if row < L["MidText"] + L["SmallText"] + L["PanelPad"] * 2:
            s.problem("%s 출전 줄 높이 %.0f 가 글자 두 줄보다 작음" % (name, row))
        row_w = b["ListW"] - pad * 2
        text_w = row_w - L["PanelPad"] * 3 - min(row - L["PanelPad"] * 2, row_w * L["PartySpriteShare"])
        for lang in LANGS:
            s.fit_line(name + " 상자 제목", title, loc(title, lang), L["BigText"], b["CenterW"] - pad * 2, lang, True)
            head = "Book.Loadout"
            s.fit_line(name + " 출전 줄 제목", head, loc(head, lang).replace("{0}", "4").replace("{1}", "4"), L["BigText"], b["ListW"] - pad * 2, lang, True)
            for key in ["Building." + x["Name"] for x in BUILDINGS]:
                s.fit_line(name + " 출전 줄 이름", key, loc(key, lang), L["MidText"], text_w, lang, True)


def map_fit(s):
    """MapFit 과 같다"""
    art_w, art_h = Image.open(os.path.join(ART, "WorldMap.png")).size
    pts = [(num(r["MapX"]), num(r["MapY"])) for r in REGIONS] + [(num(r["MapX"]), num(r["MapY"])) for r in STAGES]
    mn = (min(p[0] for p in pts), min(p[1] for p in pts))
    mx = (max(p[0] for p in pts), max(p[1] for p in pts))
    span = (max(mx[0] - mn[0] + L["MapSafeX"] * 2, 1e-6), max(mx[1] - mn[1] + L["MapSafeY"] * 2, 1e-6))
    contain = min(s.vw / art_w, VIRTUAL_H / art_h)
    cover = max(s.vw / art_w, VIRTUAL_H / art_h)
    safe = min(s.vw / (art_w * min(span[0], 1)), VIRTUAL_H / (art_h * min(span[1], 1)))
    scale = max(contain, min(cover, safe))
    size = (art_w * scale, art_h * scale)
    mid = ((mn[0] + mx[0]) * HALF, (mn[1] + mx[1]) * HALF)
    ox = s.vw * HALF - mid[0] * size[0]
    oy = VIRTUAL_H * HALF - mid[1] * size[1]
    ox = min(max(ox, s.vw - size[0]), 0) if size[0] >= s.vw else (s.vw - size[0]) * HALF
    oy = min(max(oy, VIRTUAL_H - size[1]), 0) if size[1] >= VIRTUAL_H else (VIRTUAL_H - size[1]) * HALF
    return (ox, oy), size


def tree_fit_scale(s, left):
    reach = max(abs(num(p["X"])) for p in PERKS)
    up = max(-num(p["Y"]) for p in PERKS)
    down = max(num(p["Y"]) for p in PERKS)
    edge = L["PerkKeystone"] * L["PerkHoverScale"] + L["PanelPad"]
    fx = ((s.vw - left) * HALF - edge) / max(reach, 1)
    fu = (L["TreeCenterY"] - L["TreeTop"] - edge) / max(up, 1)
    fd = (VIRTUAL_H - L["TreeCenterY"] - edge) / max(down, 1)
    return max(min(L["TreeScale"], fx, fu, fd), 1e-6)


def num(value, default=0.0):
    try:
        return float(value)
    except (TypeError, ValueError):
        return default


# ---------------------------------------------------------------- 해상도마다 검사
def check_books(s):
    pad = L["BookPad"]
    tune_slots = int(T.get("LoadoutSlots", 4))
    # 병영 창은 상자식 (check_box_books), 영웅 창은 차림표 (check_hero_menu)
    screens = (("주문", len(SPELLS), len(SPELLS)), ("도감", len(RECIPES), 1))
    for name, count, slots in screens:
        b = layout_book(s, slots)
        grid_top = b["Top"] + pad * 2 + L["BigText"]
        avail = b["Bottom"] - pad - grid_top
        cols, tile = fit_book_tiles(b, count, avail)
        need = math.ceil(count / cols) * (tile + L["BookTileGap"]) - L["BookTileGap"]
        grid_w = cols * tile + (cols - 1) * L["BookTileGap"]
        if VERBOSE:
            notes.append("[%s] %s 창: 목록 %.0f 설명 %.0f 가운데 %.0f, 목록 %d열 칸 %.0f, 큰 그림 %.0f, 장착 칸 %.0f" % (
                s.tag, name, b["ListW"], b["InfoW"], b["CenterW"], cols, tile, b["HeroSize"], b["SlotSize"]))
        for part in ("ListW", "InfoW", "CenterW", "SlotSize", "HeroSize"):
            if b[part] <= 0:
                s.problem("%s 창 %s 가 %.0f (0 이하)" % (name, part, b[part]))
        if tile <= 0:
            s.problem("%s 창 목록 칸 크기 %.0f (0 이하)" % (name, tile))
        if need > avail + 0.5 or grid_w > b["ListW"] - pad + 0.5:
            s.problem("%s 창 목록 %d개가 패널을 넘침 (%d열 칸 %.0f, 높이 %.0f/%.0f, 폭 %.0f/%.0f)" % (name, count, cols, tile, need, avail, grid_w, b["ListW"]))
        if b["CenterW"] < L["BookCenterMin"] - 0.5:
            s.problem("%s 창 가운데 폭 %.0f < 최소 %.0f (목록·설명이 %.0f%% 까지 줄었는데도 좁음)" % (name, b["CenterW"], L["BookCenterMin"], b["Fit"] * 100))
        slot_row = slots * b["SlotSize"] + (slots - 1) * L["BookTileGap"]
        if slot_row > b["CenterW"] + 0.5 or b["SlotSize"] < L["BookSlotSize"] * HALF:
            s.problem("%s 창 장착 칸 %d개가 가운데(%.0f)에 안 들어감 (칸 %.0f)" % (name, slots, b["CenterW"], b["SlotSize"]))
        if b["HeroSize"] < L["BookHeroSize"] * HERO_MIN_SHARE:
            s.warn("%s 창 가운데 큰 그림이 %.0f 로 작아짐 (디자인 %.0f)" % (name, b["HeroSize"], L["BookHeroSize"]))
        for lang in LANGS:
            key = {"주문": "Book.Spells", "병영": "Book.BarracksTitle", "도감": "Book.DexTitle"}[name]
            s.fit_line(name + " 창 목록 제목", key, loc(key, lang), L["BigText"], b["ListW"] - pad * 2, lang, True)
            s.fit_line(name + " 창 장착 줄 제목", key, loc({"주문": "Book.EquippedSpells", "병영": "Book.Loadout", "도감": "Book.Serving"}[name], lang).replace("{0}", "4").replace("{1}", "4"),
                       L["MidText"], b["CenterW"], lang, False)
    check_info_columns(s)


def check_info_columns(s):
    pad = L["BookPad"]
    for lang in LANGS:
        # 주문
        b = layout_book(s, len(SPELLS))
        text_w = b["InfoW"] - pad * 2
        for sp in SPELLS:
            s.fit_line("주문 이름", "Spell." + sp, loc("Spell." + sp, lang), L["TitleText"], text_w, lang, True, TITLE_SHRINK_WARN)
            lines = s.fit_wrap("주문 설명", "SpellDesc." + sp, loc("SpellDesc." + sp, lang), L["SmallText"], text_w, lang)
            y = b["Top"] + pad + L["TitleText"] + L["BookTitleGap"] + (len(lines) + 5) * L["TipLineH"] + pad * HALF
            if y > b["Bottom"] - pad:
                s.problem("[%s] 주문 %s 설명이 패널 아래로 넘침" % (lang, sp))
        # 병영
        b = layout_book(s, int(T.get("LoadoutSlots", 4)))
        text_w = b["InfoW"] - pad * 2
        button_top = b["Bottom"] - pad - L["ResultButtonH"]
        synergies = read_csv("Synergies.csv")
        for bd in BUILDINGS:
            s.fit_line("병영 이름", bd["NameKey"], loc(bd["NameKey"], lang), L["TitleText"], text_w, lang, True, TITLE_SHRINK_WARN)
            lines = s.fit_wrap("병영 설명", bd["DescKey"], loc(bd["DescKey"], lang), L["SmallText"], text_w, lang)
            mine = [x for x in synergies if x.get("Building") == bd["Name"]]
            y = b["Top"] + pad + L["TitleText"] + L["BookTitleGap"] + len(lines) * L["TipLineH"] + pad * HALF
            y += 3 * L["TipLineH"] + pad * HALF + len(mine) * L["TipLineH"]
            if y > button_top:
                s.problem("[%s] 병영 %s 설명이 버튼을 덮음 (%.0f > %.0f)" % (lang, bd["Name"], y, button_top))
        for key in ("Book.Join", "Book.Leave"):
            s.fit_line("병영 버튼", key, loc(key, lang), L["MidText"], text_w - L["PanelPad"], lang, True)
        s.fit_line("병영 잠김 글", "Book.BarracksLocked", loc("Book.BarracksLocked", lang), L["MidText"], text_w, lang, True)
        # 도감
        b = layout_book(s, 1)
        text_w = b["InfoW"] - pad * 2
        for r in RECIPES:
            s.fit_line("요리 이름", r["NameKey"], loc(r["NameKey"], lang), L["TitleText"], text_w, lang, True, TITLE_SHRINK_WARN)
            s.fit_line("요리 효과", r["DescKey"], loc(r["DescKey"], lang), L["MidText"], text_w, lang, True)
        # 랭킹 (YJJWaveHUD_Meta.cpp DrawRankingBook): 왼쪽 스테이지 줄, 오른쪽 기록판 칸
        b = layout_book(s, 1)
        row_w = b["ListW"] - pad * 2 - L["PanelPad"] * 2
        list_top = b["Top"] + pad * 2 + L["BigText"]
        row_h = min(L["RankStageRowH"], (b["Bottom"] - pad - list_top + L["BookTileGap"]) / max(len(STAGES), 1) - L["BookTileGap"])
        if row_h < L["MidText"] + L["PanelPad"]:
            s.problem("[%s] 랭킹 스테이지 줄이 글자보다 낮음 (%.0f)" % (lang, row_h))
        for r in STAGES:
            s.fit_line("랭킹 스테이지", r["NameKey"], loc(r["NameKey"], lang), L["MidText"], row_w, lang, True)
        board_w = s.vw - pad - (b["ListX"] + b["ListW"] + pad) - pad * 2
        s.fit_line("랭킹 제목", "Rank.BoardTitle", fmt(loc("Rank.BoardTitle", lang), loc(STAGES[0]["NameKey"], lang)), L["TitleText"], board_w, lang, True, TITLE_SHRINK_WARN)
        s.fit_line("랭킹 설명", "Rank.Hint", loc("Rank.Hint", lang), L["SmallText"], board_w, lang, True)
        for key, share in zip(RANK_HEADS, RANK_COLUMNS):
            s.fit_line("랭킹 칸 머리", key, loc(key, lang), L["SmallText"], board_w * share, lang, True)
        s.fit_line("랭킹 진 판", "Rank.Lost", loc("Rank.Lost", lang), L["SmallText"], board_w * RANK_COLUMNS[3], lang, True)
        s.fit_line("랭킹 빈 판", "Rank.Empty", loc("Rank.Empty", lang), L["MidText"], board_w, lang, True)
        for key in ("UI.RankBest", "UI.RankPlace", "UI.RankOut"):
            s.fit_line("결과 창 랭킹", key, fmt(loc(key, lang), "1,234,567", 10), L["SmallText"], L["GameOverW"] - L["PanelPad"] * 4, lang, True)


def check_map(s):
    origin, size = map_fit(s)
    pad = L["PanelPad"]
    if VERBOSE:
        notes.append("[%s] 월드맵: 그림 %.0fx%.0f, 시작 (%.0f, %.0f), 가상 너비 %.0f" % (s.tag, size[0], size[1], origin[0], origin[1], s.vw))
    # 오른쪽 아래 버튼 여섯 + 왼쪽 위 머리글 + 오른쪽 위 타이틀로 버튼
    count = 6
    btn = L["MapButtonSize"]
    buttons_x = s.vw - L["MapButtonMargin"] - count * btn - (count - 1) * L["MapButtonGap"]
    buttons_y = VIRTUAL_H - L["MapButtonMargin"] - btn - (L["MidText"] + pad)
    header = (pad, pad, pad + L["MapHeaderW"], pad + L["TitleText"] + L["SmallText"] + L["TextPad"] * 2 + pad)
    back = (s.vw - pad - L["TitleButtonW"], pad, s.vw - pad, pad + L["TitleButtonH"])
    if back[0] < header[2] + pad:
        s.problem("월드맵 머리글과 타이틀로 버튼이 겹침")
    if buttons_x < 0:
        s.problem("월드맵 버튼 줄이 화면보다 넓음")
    for lang in LANGS:
        for key in ("Map.Heroes", "Map.Spells", "Map.Perks", "Map.Barracks", "Map.Dex", "Map.Ranking"):
            s.fit_line("월드맵 버튼", key, loc(key, lang), L["MidText"], btn, lang, True)
        s.fit_line("월드맵 타이틀로", "Map.Back", loc("Map.Back", lang), L["MidText"], L["TitleButtonW"] - pad, lang, True)
        s.fit_line("월드맵 머리글", "Map.Hint", loc("Map.Hint", lang), L["SmallText"], L["MapHeaderW"] - L["TextPad"] * 2, lang, True)
        bands = []
        for r in REGIONS:
            x = origin[0] + num(r["MapX"]) * size[0]
            y = origin[1] + num(r["MapY"]) * size[1]
            w = s.width(loc(r["NameKey"], lang), L["BigText"], lang) + pad * 2
            top = y - L["RegionLabelLift"] - L["BigText"] * HALF - pad * HALF
            bands.append(("지역 " + r["Name"], x - w * HALF, top, x + w * HALF, top + L["BigText"] + pad))
        for r in STAGES:
            x = origin[0] + num(r["MapX"]) * size[0]
            y = origin[1] + num(r["MapY"]) * size[1]
            w = max(s.width(loc(r["NameKey"], lang), L["SmallText"], lang), L["ResultStarCount"] * L["StageStarSize"]) + pad * 2
            top = y + L["StageNameGap"]
            bands.append(("스테이지 " + r["Name"], x - w * HALF, y - L["StageFlagSize"], x + w * HALF, top + L["SmallText"] + L["StageStarSize"] + pad))
        for name, x0, y0, x1, y1 in bands:
            if x0 < 0 or y0 < 0 or x1 > s.vw or y1 > VIRTUAL_H:
                s.problem("[%s] 월드맵 %s 이름 띠가 화면 밖 (%.0f,%.0f ~ %.0f,%.0f)" % (lang, name, x0, y0, x1, y1))
            for other, rx0, ry0, rx1, ry1 in (("머리글", *header), ("타이틀로 버튼", *back), ("창 버튼", buttons_x, buttons_y, s.vw, VIRTUAL_H)):
                if x0 < rx1 and x1 > rx0 and y0 < ry1 and y1 > ry0:
                    s.warn("[%s] 월드맵 %s 이(가) %s 에 가림" % (lang, name, other))


def check_tree(s):
    for where, left in (("월드맵", 0.0), ("전장", L["SidePanelW"])):
        scale = tree_fit_scale(s, left)
        if VERBOSE:
            notes.append("[%s] %s 성좌 배율 %.3f (디자인 %.3f)" % (s.tag, where, scale, L["TreeScale"]))
        if scale < L["TreeScale"] * TREE_MIN_SHARE:
            s.problem("%s 특성 성좌가 %.0f%% 로 작아짐 (별 누르기 어려움)" % (where, scale / L["TreeScale"] * 100))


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


def main():
    check_mirror()
    if ACCEPT:
        return 0
    check_loc()
    check_icons()
    for (w, h), strict in [(r, True) for r in RESOLUTIONS] + [(r, False) for r in SMALL_WINDOWS]:
        s = Screen(w, h, strict)
        check_books(s)
        check_box_books(s)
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
