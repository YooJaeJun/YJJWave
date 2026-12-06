"""손그림 승인 원화(AI/Approved/<이름>.png) → 같은 구도의 도트판(AI/Pixel/<이름>.png). 손그림 원본은 그대로 둔다 (백업).
generate_art.py 는 Pixel 폴더에 같은 이름이 있으면 그것을 쓴다 (폴더를 치우면 손그림으로 돌아간다).

  python Tools/Art/AI/pixel_src.py <이름> [시드] [도트 한 칸 px]
1) FLUX.2-klein-4B (Apache-2.0, Hugging Face Space, HF_TOKEN) 로 원화를 같은 구도의 도트 그림으로 다시 그리고
2) 도트 한 칸(기본 4px) 격자에 맞춰 칸마다 가운데값 + 색 수를 줄여 원본 크기로 되돌린다 (가장자리 흐림 없음).
"""
import os, sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SRC_DIR = os.path.join(HERE, "Approved")
OUT_DIR = os.path.join(HERE, "Pixel")
STEP = 16                      # 생성기 가로·세로 단위
MAX_SIDE = 1024                # 생성기 한 변 최대
PALETTE = 48                   # 줄인 뒤 색 수
STYLE = ("Clean up this blocky image into polished 16-bit SNES-style pixel art. Keep the exact same layout, composition and colors, "
         "every object in the same place. Every pixel is a big crisp square block on a strict grid, no anti-aliasing, no blur, no gradients, "
         "dark pixel outlines on objects, flat 2-3 tone shading, limited palette. No new objects, no text, no watermark.")
KIND = {
    "Ground": "This is a top-down 2D game battlefield ground: grass fields with tufts and flowers above and below a long dirt road.",
    "Rocks": "These are grey boulder piles for a 2D game on a plain white background; keep the white background plain.",
    "Camp": "This is a 2D game building on a plain white background; keep the white background plain.",
    "Map": "This is a cartoon world map for a 2D game with regions, paths, mountains, forest and graveyard.",
    "UI": "This is a sheet of separate 2D game UI icons and wooden frame pieces on a plain white background; keep the white background plain and every piece separate in its place.",
}
UI_SHEETS = ("UIKit", "UIIconsA", "UIIconsB", "PerkIcons", "StageFlags")
KIND["Unit"] = ("This is a single 2D game character on a plain white background, same pose and proportions, thick dark outline, "
                "blank dumb dot-eyed face; keep the white background plain.")
UNIT_SOURCES = ("Hero", "BossBlonde", "Skeleton", "Archer", "Shield", "Brute", "Imp", "Fatty", "BoneArcher", "Necro",
                "General", "GruntHero", "HeroCook", "HeroPot", "Squirrel", "Veteran1", "Boar", "BearChief", "Grunt")


def kind_of(name):
    if name.startswith("Ground"):
        return "Ground"
    if name == "Rocks":
        return "Rocks"
    if name in UI_SHEETS:
        return "UI"
    if name in UNIT_SOURCES:
        return "Unit"
    if name.startswith("WorldMap"):
        return "Map"
    return "Camp"


INK_LUMA = 70                  # 이보다 어두우면 먹선
INK_SHARE = 0.18               # 칸 안 먹선 비율이 이 이상이면 칸을 먹선으로 (가는 선이 지워지지 않게)


def snap(img, cell, palette):
    """도트 격자 맞추기: 칸마다 먹선이 조금이라도 지나가면 먹선색, 아니면 가운데값. 색은 서로 먼 색부터 씨앗으로 잡아 줄인다 (드문 꽃 색이 살아남게)"""
    import numpy as np
    a = np.asarray(img.convert("RGB")).astype(np.float32)
    h, w = a.shape[:2]
    gh, gw = h // cell, w // cell
    blocks = a[:gh * cell, :gw * cell].reshape(gh, cell, gw, cell, 3).transpose(0, 2, 1, 3, 4).reshape(gh, gw, -1, 3)
    luma = blocks @ np.array([0.3, 0.59, 0.11], np.float32)
    ink = luma < INK_LUMA
    share = ink.mean(-1)
    ink_color = (blocks * ink[..., None]).sum(2) / np.maximum(ink.sum(-1, keepdims=True), 1)
    plain = np.where(ink[..., None], np.nan, blocks)
    body = np.nanmedian(np.where(np.isnan(plain).all(2, keepdims=True), blocks, plain), axis=2)
    small = np.where((share >= INK_SHARE)[..., None], ink_color, body)
    px = small.reshape(-1, 3)
    uniq = np.unique(np.round(px / 4) * 4, axis=0)
    seeds = [uniq[np.argmin(uniq.sum(1))]]
    dist = ((uniq - seeds[0]) ** 2).sum(1)
    for _ in range(palette - 1):
        seeds.append(uniq[dist.argmax()])
        dist = np.minimum(dist, ((uniq - seeds[-1]) ** 2).sum(1))
    cen = np.array(seeds)
    for _ in range(8):
        lab = np.argmin(((px[:, None] - cen[None]) ** 2).sum(-1), 1)
        cen = np.array([px[lab == k].mean(0) if (lab == k).any() else cen[k] for k in range(len(cen))])
    out = cen[lab].reshape(gh, gw, 3).round().astype(np.uint8)
    return Image.fromarray(out).resize((gw * cell, gh * cell), Image.NEAREST).resize((w, h), Image.NEAREST)


TONE_BLUR = 24                 # 밝기 흐름을 보는 넓이 (px): 이보다 큰 밝기 흐름은 원화, 작은 도트 명암은 AI
COLOR_BLUR = 3                 # 색(채도·색상)은 원화를 거의 그대로 (물체 색이 AI 가 바꾼 색으로 물들지 않게)


def keep_tone(ai, original):
    """AI 가 바꾼 색을 원화로 되돌린다: 밝기 = AI 도트 명암(AI - 흐린 AI) + 흐린 원화 밝기, 색 = 원화 (YCbCr)"""
    import numpy as np
    from PIL import ImageFilter
    o_img = original.convert("RGB").resize(ai.size, Image.LANCZOS)
    a = np.asarray(ai.convert("YCbCr")).astype(np.float32)
    blur_a = np.asarray(ai.filter(ImageFilter.GaussianBlur(TONE_BLUR)).convert("YCbCr")).astype(np.float32)
    blur_o = np.asarray(o_img.filter(ImageFilter.GaussianBlur(TONE_BLUR)).convert("YCbCr")).astype(np.float32)
    col_o = np.asarray(o_img.filter(ImageFilter.GaussianBlur(COLOR_BLUR)).convert("YCbCr")).astype(np.float32)
    out = col_o.copy()
    out[..., 0] = a[..., 0] - blur_a[..., 0] + blur_o[..., 0]
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "YCbCr").convert("RGB")


def main():
    name = sys.argv[1]
    seed = int(sys.argv[2]) if len(sys.argv) > 2 else 7
    cell = int(sys.argv[3]) if len(sys.argv) > 3 else 4
    src_path = os.path.join(SRC_DIR, name + ".png")
    src = Image.open(src_path).convert("RGB")
    W, H = src.size
    os.makedirs(OUT_DIR, exist_ok=True)
    raw_path = os.path.join(OUT_DIR, "_raw_%s_%d.png" % (name, seed))
    if not os.path.exists(raw_path):
        # 1) AI 다시 그리기 (gradio_client 가 있는 파이썬, GPU 한도를 쓴다)
        fit = min(1.0, MAX_SIDE / max(W, H))
        w, h = max(STEP, round(W * fit / STEP) * STEP), max(STEP, round(H * fit / STEP) * STEP)
        tmp = os.path.join(OUT_DIR, "_in_%s.png" % name)
        # 원화를 도트 한 칸(cell) 격자 크기로 줄였다가 깍두기로 키워 넣는다: 손그림을 그대로 주면 AI 가 손그림으로 돌려준다
        src.resize((W // cell, H // cell), Image.LANCZOS).resize((w, h), Image.NEAREST).save(tmp)
        from gradio_client import Client, handle_file
        client = Client("black-forest-labs/FLUX.2-klein-4B", token=os.environ.get("HF_TOKEN"), verbose=False)
        res = client.predict(prompt=KIND[kind_of(name)] + " " + STYLE, input_images=[{"image": handle_file(tmp), "caption": None}],
                             mode_choice="Distilled (4 steps)", seed=seed, randomize_seed=False, width=w, height=h,
                             num_inference_steps=4, guidance_scale=1.0, prompt_upsampling=False, api_name="/infer")
        os.remove(tmp)
        r = res[0]
        Image.open(r["path"] if isinstance(r, dict) else r).convert("RGB").resize((W, H), Image.LANCZOS).save(raw_path)
        print("wrote", raw_path)
    try:
        import numpy  # noqa: F401  2) 격자 맞추기 (numpy 가 있는 파이썬: Tools/Art/.venv)
    except ImportError:
        print("격자 맞추기는 Tools/Art/.venv 파이썬으로 같은 명령을 한 번 더 (AI 결과는 다시 만들지 않는다)")
        return
    out = snap(keep_tone(Image.open(raw_path).convert("RGB"), src), cell, PALETTE)
    out.save(os.path.join(OUT_DIR, name + ".png"))
    print("wrote", os.path.join(OUT_DIR, name + ".png"), out.size)


if __name__ == "__main__":
    main()
