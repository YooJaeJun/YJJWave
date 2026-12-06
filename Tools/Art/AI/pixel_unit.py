"""도트 규칙 시범: 원본 도트 한 칸 = 기본 확대에서 화면 2픽셀 (MGD 영상 규칙).
게임 기본 확대에서 월드 1 = 화면 약 0.546px → 도트 한 칸 = 월드 약 3.66. 유닛 칸 = DrawSize / 3.66 칸.

  python Tools/Art/AI/pixel_unit.py <유닛> <프레임 png> [시드]
   A: 프레임을 칸 수로 줄이고 색을 줄인 것 (기계적)
   B: A 를 깍두기로 키워 AI(FLUX.2-klein-4B)가 도트로 다듬게 하고, 다시 같은 칸 격자에 맞춰 색을 줄인 것
  AI 단계는 gradio_client 파이썬, 나머지는 Tools/Art/.venv 파이썬 (같은 명령을 두 번)
"""
import os, sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "Pixel", "Units")
SCREEN_PER_WORLD = 0.546     # 기본 확대(ZoomDefault 0.7)에서 월드 1 이 화면 몇 px (바닥 흙길 크기로 잰 값)
SCREEN_PER_DOT = 2           # 규칙: 도트 한 칸 = 화면 2px
UP = 32                      # AI 에 넣을 때 깍두기 배율 (생성기 16 단위에 맞게)
COLORS = 8                   # 유닛 하나 색 수 (투명 빼고)
INK = (24, 18, 26)
PROMPT = ("Clean up this tiny blocky image into a polished low-resolution pixel art game sprite of the same character, same pose, same colors: "
          "a white egg-shaped creature wearing a dented grey cooking pot helmet, holding a big brown wooden club with both hands, a grey pot lid on its back, "
          "two black dot eyes and a tiny mouth. Keep exactly the same pixel grid: every big square block is one pixel, crisp hard edges, no anti-aliasing, "
          "no blur, no gradients, a one-pixel dark outline around the character, flat 2-tone shading, very few colors. Plain flat magenta background.")


def dots_for(unit):
    import csv
    path = os.path.join(HERE, "..", "..", "..", "Content", "YJJWave", "Data", "Units.csv")
    with open(path, encoding="utf-8-sig", newline="") as f:
        row = next(r for r in csv.DictReader(f) if r["Name"] == unit)
    return max(8, round(float(row["DrawSize"]) * SCREEN_PER_WORLD / SCREEN_PER_DOT))


def reduce(img, n, colors, mode_blocks=None):
    """n×n 칸으로: 칸마다 투명 여부는 다수결, 색은 칸에서 가장 많은 색(가장자리는 진한 먹선 우선), 그리고 색 수를 줄인다"""
    import numpy as np
    a = np.asarray(img.convert("RGBA")).astype(np.int32)
    H, W = a.shape[:2]
    out = np.zeros((n, n, 4), np.uint8)
    for gy in range(n):
        for gx in range(n):
            blk = a[gy * H // n:(gy + 1) * H // n, gx * W // n:(gx + 1) * W // n].reshape(-1, 4)
            solid = blk[blk[:, 3] > 128]
            if len(solid) * 2 < len(blk):
                continue
            q = (solid[:, :3] // 16) * 16 + 8
            keys, counts = np.unique(q, axis=0, return_counts=True)
            dark = keys.sum(1) < 200
            if dark.any() and counts[dark].sum() * 4 >= len(solid):   # 칸의 1/4 이상이 먹선이면 먹선
                pick = keys[dark][counts[dark].argmax()]
            else:
                pick = keys[counts.argmax()]
            out[gy, gx, :3] = pick
            out[gy, gx, 3] = 255
    im = Image.fromarray(out, "RGBA")
    rgb = im.convert("RGB").quantize(colors, method=Image.Quantize.MAXCOVERAGE, dither=Image.Dither.NONE).convert("RGB")
    res = Image.new("RGBA", im.size, (0, 0, 0, 0))
    res.paste(rgb, (0, 0), im.split()[3])
    return res


def outline(img):
    """도트 1칸 먹선: 캐릭터 바깥 테두리 칸을 먹선색으로"""
    import numpy as np
    a = np.array(img)
    solid = a[..., 3] > 0
    pad = np.pad(solid, 1)
    edge = solid & ~(pad[:-2, 1:-1] & pad[2:, 1:-1] & pad[1:-1, :-2] & pad[1:-1, 2:])
    a[edge, :3] = INK
    return Image.fromarray(a, "RGBA")


def main():
    unit, frame = sys.argv[1], sys.argv[2]
    seed = int(sys.argv[3]) if len(sys.argv) > 3 else 7
    os.makedirs(OUT, exist_ok=True)
    n = dots_for(unit)
    name = os.path.splitext(os.path.basename(frame))[0]
    src = Image.open(frame).convert("RGBA")
    a_path = os.path.join(OUT, "%s_%s_A.png" % (unit, name))
    raw_path = os.path.join(OUT, "_ai_%s_%s_%d.png" % (unit, name, seed))
    try:
        import numpy  # noqa: F401
        have_np = True
    except ImportError:
        have_np = False
    if have_np:
        A = outline(reduce(src, n, COLORS))
        A.save(a_path)
        print("A", a_path, "칸", n)
    if not os.path.exists(raw_path):
        if have_np:
            print("AI 단계는 gradio_client 파이썬으로 같은 명령을")
            return
        from gradio_client import Client, handle_file
        A = Image.open(a_path)
        bg = Image.new("RGBA", A.size, (255, 0, 255, 255))
        bg.alpha_composite(A)
        side = n * UP
        side16 = (side + 15) // 16 * 16
        inp = Image.new("RGB", (side16, side16), (255, 0, 255))
        inp.paste(bg.convert("RGB").resize((side, side), Image.NEAREST), (0, 0))
        tmp = os.path.join(OUT, "_in.png")
        inp.save(tmp)
        client = Client("black-forest-labs/FLUX.2-klein-4B", token=os.environ.get("HF_TOKEN"), verbose=False)
        res = client.predict(prompt=PROMPT, input_images=[{"image": handle_file(tmp), "caption": None}], mode_choice="Distilled (4 steps)",
                             seed=seed, randomize_seed=False, width=side16, height=side16, num_inference_steps=4, guidance_scale=1.0,
                             prompt_upsampling=False, api_name="/infer")
        os.remove(tmp)
        r = res[0]
        Image.open(r["path"] if isinstance(r, dict) else r).convert("RGB").crop((0, 0, side, side)).save(raw_path)
        print("AI", raw_path)
        return
    import numpy as np
    raw = np.array(Image.open(raw_path).convert("RGB")).astype(np.int32)
    mag = (raw[..., 0] > 180) & (raw[..., 2] > 180) & (raw[..., 1] < 110)       # 자홍 바탕
    rgba = np.dstack([raw, np.where(mag, 0, 255)]).astype(np.uint8)
    B = outline(reduce(Image.fromarray(rgba, "RGBA"), n, COLORS))
    B.save(os.path.join(OUT, "%s_%s_B.png" % (unit, name)))
    print("B", os.path.join(OUT, "%s_%s_B.png" % (unit, name)))


if __name__ == "__main__":
    main()
