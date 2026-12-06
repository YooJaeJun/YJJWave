"""완성된 바닥 그림(Content/YJJWave/Art/<이름>.png)을 화면에서 보이는 크기로 줄여 AI 가 도트로 다시 그리게 한 뒤
깍두기로 키워 AI/Pixel/<이름>.png 로 둔다 (generate_art.py 는 Pixel 에 같은 이름이 있으면 바닥을 새로 만들지 않고 그것을 쓴다).

  python Tools/Art/AI/pixel_ground.py <Ground 이름> [시드]      # 1) AI (gradio_client 파이썬, GPU 한도)
  python Tools/Art/AI/pixel_ground.py <Ground 이름> [시드]      # 2) 같은 명령을 Tools/Art/.venv 파이썬으로: 격자 맞추기·합치기

기본 확대에서 바닥 그림 1px ≈ 화면 0.32px → 1/3 로 줄이면 거의 화면 크기. AI 가 그 크기에서 도트를 그리고(칸 ≈ 화면 3px),
도트 한 칸을 3px 격자에 맞춘 뒤 3배 깍두기로 되돌린다. 가로로 두 조각 (생성기 한 변 최대 1024).
"""
import os, sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "..", "..", "..", "Content", "YJJWave", "Art")
OUT_DIR = os.path.join(HERE, "Pixel")
SHRINK = 3            # 화면 크기로 줄이는 배율 (되돌릴 때 같은 배율로 깍두기)
TILE_W = 1024         # 생성기 한 변 최대
STEP = 16             # 생성기 가로·세로 단위
DOT = 3               # 줄인 그림에서 도트 한 칸 (px)
PALETTE = 48
PROMPT = ("Redraw this exact 2D game battlefield ground as polished 16-bit SNES-style pixel art. Keep the same layout, the dirt road in the "
          "same place and the same colors. Every pixel is a crisp square block on a strict grid, no anti-aliasing, no blur, no gradients, "
          "dark pixel outlines on grass tufts, pebbles and graves, flat 2-3 tone shading, limited palette. No new objects, no text.")


def main():
    name, seed = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 7
    src = Image.open(os.path.join(ART, name + ".png")).convert("RGB")
    W, H = src.size
    small = src.resize((W // SHRINK, H // SHRINK), Image.LANCZOS)
    sw, sh = small.size
    tiles = (sw + TILE_W - 1) // TILE_W
    th = sh // STEP * STEP
    os.makedirs(OUT_DIR, exist_ok=True)
    raws = [os.path.join(OUT_DIR, "_tile_%s_%d_%d.png" % (name, seed, k)) for k in range(tiles)]
    if not all(os.path.exists(r) for r in raws):
        from gradio_client import Client, handle_file
        client = Client("black-forest-labs/FLUX.2-klein-4B", token=os.environ.get("HF_TOKEN"), verbose=False)
        for k, raw in enumerate(raws):
            if os.path.exists(raw):
                continue
            x0 = k * sw // tiles
            x1 = (k + 1) * sw // tiles
            tw = (x1 - x0) // STEP * STEP
            piece = small.crop((x0, 0, x0 + tw, th))
            tmp = os.path.join(OUT_DIR, "_in.png")
            piece.save(tmp)
            res = client.predict(prompt=PROMPT, input_images=[{"image": handle_file(tmp), "caption": None}], mode_choice="Distilled (4 steps)",
                                 seed=seed, randomize_seed=False, width=tw, height=th, num_inference_steps=4, guidance_scale=1.0,
                                 prompt_upsampling=False, api_name="/infer")
            os.remove(tmp)
            r = res[0]
            Image.open(r["path"] if isinstance(r, dict) else r).convert("RGB").resize((x1 - x0, sh), Image.LANCZOS).save(raw)
            print("wrote", raw, flush=True)
    try:
        import numpy  # noqa: F401
    except ImportError:
        print("격자 맞추기는 Tools/Art/.venv 파이썬으로 같은 명령을 한 번 더")
        return
    sys.path.insert(0, HERE)
    from pixel_src import snap
    whole = Image.new("RGB", (sw, sh))
    for k, raw in enumerate(raws):
        whole.paste(Image.open(raw), (k * sw // tiles, 0))
    whole = snap(whole, DOT, PALETTE)
    big = whole.resize((sw * SHRINK, sh * SHRINK), Image.NEAREST)
    out = Image.new("RGB", (W, H))
    out.paste(big, (0, 0))
    # 나누어떨어지지 않은 끝줄·끝칸은 마지막 줄·칸을 되풀이
    if H > big.height:
        out.paste(big.crop((0, big.height - 1, big.width, big.height)).resize((big.width, H - big.height)), (0, big.height))
    if W > big.width:
        out.paste(out.crop((big.width - 1, 0, big.width, H)).resize((W - big.width, H)), (big.width, 0))
    out.save(os.path.join(OUT_DIR, name + ".png"))
    print("wrote", os.path.join(OUT_DIR, name + ".png"), out.size)


if __name__ == "__main__":
    main()
