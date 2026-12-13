"""Buildings.png → BuildingShadows.png: 진지 막사마다 건물 모양을 눌러 만든 그림자와 밑동 어둡게(접지).

  python Tools/Art/make_building_shadows.py      (끝나면 compress_art.py 로 .dds 도 만든다)

둥근 그림자 얼룩만 깔면 건물이 그 위에 떠 보인다. 건물 실루엣을 바닥선에서 납작하게 누르고
오른쪽 뒤로 기울여(성벽 그림자와 같은 쪽) 밑동에 붙인 그림자를 만든다.

칸 배치 (반 해상도, 건물 칸 256px → 128px):
  (열, 강화 단계) 마다 가로 BLOCK_W(320) × 세로 HALF(128) 한 덩이
    x 0 ~ 191  : 그림자. 건물 칸 왼쪽 끝에서 시작해 건물 칸 1.5배 너비 (오른쪽으로 드리운다)
    x 192 ~ 319: 밑동 어둡게. 건물 칸과 같은 자리·크기 (건물 위에 덮는다)
  색은 검정, 진하기는 알파. 실제 진하기는 게임이 UILayout.csv 값으로 곱한다.
이 숫자들은 UILayout.csv (BuildingShadowCell·BuildingShadowWide) 와 약속이다.

적 진지도 같은 방식으로 CampShadows.png 를 만든다 (Big_<진지>.png 첫 칸 512px → 반 해상도 256px):
  열 = Units.csv 에서 Camp 가 0 이 아닌 줄의 순서 (게임도 같은 순서로 센다)
  줄 0 = 그림 그대로, 줄 1 = 좌우 뒤집은 그림 (적은 왼쪽을 봐서 뒤집혀 그려진다. 그림자는 늘 오른쪽 뒤로)
  한 덩이 = 그림자 384 + 밑동 어둡게 256. UILayout.csv CampShadowCell 과 약속이다.
"""
import csv
import os
import subprocess
import sys

import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "..", "..", "Content", "YJJWave", "Art")
SRC = os.path.join(ART, "Buildings.png")
OUT = os.path.join(ART, "BuildingShadows.png")
CAMP_OUT = os.path.join(ART, "CampShadows.png")
UNITS_CSV = os.path.join(HERE, "..", "..", "Content", "YJJWave", "Data", "Units.csv")
CAMP_CELL = 512       # Big_<진지>.png 칸
CAMP_FLIPS = 2        # 줄 0 그대로, 줄 1 좌우 뒤집음

CELL = 256            # Buildings.png 칸
HALF = CELL // 2      # 저장 해상도 (그림자는 부드러워 반이면 된다)
WIDE = 1.5            # 그림자 덩이 너비 (건물 칸 배수)
BLOCK_W = int(HALF * WIDE) + HALF   # 그림자 192 + 밑동 128
SQUASH = 0.3          # 그림자 높이 = 건물 높이 × 이만큼 (해가 높다)
SHEAR = 0.9           # 바닥선에서 한 줄 올라갈 때마다 오른쪽으로 밀리는 px
BLUR = 1.5            # 그림자 가장자리 흐림 (원래 해상도 px)
AO_PX = 14            # 밑동 어둡게 높이 (원래 해상도 px)
AO_POWER = 1.5        # 밑동 어둡게가 위로 옅어지는 굽기
MIN_ALPHA = 128       # 이보다 진한 픽셀부터 건물로 본다


def shadow_of(alpha, cell=CELL):
    """건물 알파 (cell×cell) → 그림자 알파 (cell×cell*WIDE). 바닥선이 같은 높이.
    큰 칸은 기울기·흐림을 칸 크기에 비례해 늘린다 (진지 시안 그대로)"""
    k = cell / CELL
    rows = np.where(alpha.max(1) > MIN_ALPHA)[0]
    out = np.zeros((cell, int(cell * WIDE)), np.float32)
    if len(rows) == 0:
        return out, None
    base = rows.max()
    height = max(int((base + 1) * SQUASH), 1)
    flat = np.asarray(Image.fromarray(alpha[:base + 1]).resize((cell, height), Image.LANCZOS), np.float32)
    for y in range(height):
        shift = int((height - 1 - y) * SHEAR * k)
        row = base - height + 1 + y
        width = min(cell, out.shape[1] - shift)
        out[row, shift:shift + width] = np.maximum(out[row, shift:shift + width], flat[y, :width])
    blurred = Image.fromarray(out.astype(np.uint8)).filter(ImageFilter.GaussianBlur(BLUR * k))
    return np.asarray(blurred, np.float32), base


def ao_of(alpha, base, cell=CELL):
    """밑동 어둡게: 건물 픽셀 안에서 바닥선이 가장 진하고 AO_PX 위로 옅어진다."""
    out = np.zeros((cell, cell), np.float32)
    if base is None:
        return out
    px = AO_PX * cell // CELL
    for y in range(max(base - px, 0), base + 1):
        k = ((y - (base - px)) / px) ** AO_POWER
        out[y] = alpha[y].astype(np.float32) * k
    return out


def to_half(values, width, height=HALF):
    img = Image.fromarray(np.clip(values, 0, 255).astype(np.uint8))
    return np.asarray(img.resize((width, height), Image.LANCZOS), np.uint8)


def camp_names():
    """Units.csv 에서 진지 (Camp 가 0 이 아닌 줄), 파일 순서"""
    with open(UNITS_CSV, encoding="utf-8-sig", newline="") as f:
        return [r["Name"] for r in csv.DictReader(f) if float(r["Camp"] or 0) != 0]


def camp_sheet():
    half = CAMP_CELL // 2
    shadow_w = int(half * WIDE)
    block_w = shadow_w + half
    names = camp_names()
    sheet = np.zeros((CAMP_FLIPS * half, len(names) * block_w), np.uint8)
    for col, name in enumerate(names):
        cell = np.asarray(Image.open(os.path.join(ART, "Big_%s.png" % name)).convert("RGBA").crop((0, 0, CAMP_CELL, CAMP_CELL)))[..., 3]
        for flip in range(CAMP_FLIPS):
            alpha = np.ascontiguousarray(cell[:, ::-1]) if flip else cell
            shadow, base = shadow_of(alpha, CAMP_CELL)
            x, y = col * block_w, flip * half
            sheet[y:y + half, x:x + shadow_w] = to_half(shadow, shadow_w, half)
            sheet[y:y + half, x + shadow_w:x + block_w] = to_half(ao_of(alpha, base, CAMP_CELL), half, half)
    rgba = np.zeros(sheet.shape + (4,), np.uint8)
    rgba[..., 3] = sheet
    Image.fromarray(rgba).save(CAMP_OUT)
    print(f"{CAMP_OUT} {rgba.shape[1]}x{rgba.shape[0]} ({', '.join(names)})")


def main():
    src = np.asarray(Image.open(SRC).convert("RGBA"))
    cols = src.shape[1] // CELL
    rows = src.shape[0] // CELL
    sheet = np.zeros((rows * HALF, cols * BLOCK_W), np.uint8)
    shadow_w = BLOCK_W - HALF
    for row in range(rows):
        for col in range(cols):
            alpha = src[row * CELL:(row + 1) * CELL, col * CELL:(col + 1) * CELL, 3]
            shadow, base = shadow_of(alpha)
            x = col * BLOCK_W
            y = row * HALF
            sheet[y:y + HALF, x:x + shadow_w] = to_half(shadow, shadow_w)
            sheet[y:y + HALF, x + shadow_w:x + BLOCK_W] = to_half(ao_of(alpha, base), HALF)
    rgba = np.zeros(sheet.shape + (4,), np.uint8)
    rgba[..., 3] = sheet
    Image.fromarray(rgba).save(OUT)
    print(f"{OUT} {rgba.shape[1]}x{rgba.shape[0]}")
    camp_sheet()
    subprocess.run([sys.executable, os.path.join(HERE, "compress_art.py"), "BuildingShadows.png", "CampShadows.png"], check=True)


if __name__ == "__main__":
    main()
