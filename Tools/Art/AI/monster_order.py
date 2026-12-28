"""몬스터 시안을 그림 AI 에 주문한다: 우리 쫄병 여섯을 참고 그림으로 보여 주고 같은 그림체로 (Hugging Face Space, Apache-2.0 모델, HF_TOKEN).

  python Tools/Art/AI/monster_order.py klein|qwen <시드> [이름 ...]     # Saved/PixelTest/MonsterAI/<이름>_<모델><시드>.*
글로만 주문하면 선 굵기와 그림체가 쫄병과 달라진다 (2026-12-29 Z-Image 시안이 그래서 퇴짜). 앞 시안을 같이 보여 줘도 가는 선이 남는다.
"""
import os, shutil, sys
from PIL import Image
from gradio_client import Client, handle_file

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "Cast"))
OUT = os.path.join(HERE, "..", "..", "..", "Saved", "PixelTest", "MonsterAI")
SIDE = 1024
STYLE = ("The image shows six characters drawn by one artist. Draw one new enemy character for the same game, exactly in that artist's style, as if it stood in the same line-up: {what} "
         "Copy the style precisely: the same very thick, even black outline (as thick as in the image relative to the body), one simple rounded body shape, "
         "the same small solid black dot eyes and short flat deadpan mouth, the same short black stick legs, the same tiny white circle hands on thin black line arms, "
         "flat plain muted colors, no shading, no gradient, no texture, almost no inner detail, thin flat black shadow under the feet. "
         "Only this one new character, large, centered, full body, facing right, plain white background, no text. Do not include the characters of the image.")
MONSTERS = {
    "Boar": "a fat wild boar on all fours with tiny short stick legs, two small tusks, a few bristles on its back, holding one red apple in its mouth.",
    "Squirrel": "a crazy squirrel standing upright, simple rounded light orange body, one huge curled tail, white round eyes with black spirals inside, two square buck teeth, holding one acorn above its head.",
    "Imp": "a Korean goblin: a simple rounded pale blue body, one short white horn on top of the head, messy black tuft of hair, a yellow loincloth with a few black stripes, a spiked wooden club in one hand.",
    "Skeleton": "a skeleton: one big round cream colored skull with solid black eye sockets and a few teeth, a very tiny black body with three simple cream ribs, holding a bone as a club.",
    "BoneArcher": "a skeleton archer: one big round cream colored skull with solid black eye sockets, a drooping pointed dusty purple hood, a very tiny black body with simple cream ribs, holding a bow.",
    "Necro": "a necromancer: one simple dusty purple hooded robe shape with a drooping pointed hood, a black face with only two small round pale green eyes, holding a wooden staff with a small green flame on top.",
    "Fatty": "a very fat zombie: one big round pale grey green body with a stitched scar on the belly, one eye bigger than the other, pink tongue hanging out, both arms stretched forward.",
    "BoarElite": "a big wild boar chief standing upright on two short legs: one big round dark brown body, pink snout, two large white tusks, thick angry eyebrows, a scar over one eye, a rope belt, holding a huge spiked wooden club.",
    "SkelKnight": "a skeleton knight: one big round cream colored skull with solid black eye sockets inside a simple grey iron helmet with one dusty purple plume, a tiny black body, holding a long grey sword and a round grey shield.",
    "FattyElite": "an enormous fat zombie butcher: one huge round grey green body with a stitched scar, an upside down grey iron bucket on his head, pink tongue hanging out, holding a big grey kitchen cleaver.",
}


def soldiers():
    """쫄병 여섯을 한 장에 (참고 그림)"""
    from cast import CAST
    sheet = Image.new("RGB", (SIDE, SIDE), "white")
    for i, (_, draw) in enumerate(CAST):
        img = Image.fromarray(draw().out(), "RGBA").resize((330, 330), Image.LANCZOS)
        sheet.paste(img, (i % 3 * 341 + 5, i // 3 * 480 + 90), img)
    path = os.path.join(OUT, "_soldiers_%d.png" % os.getpid())
    sheet.save(path)
    return path


if __name__ == "__main__":
    model, seed, names = sys.argv[1], int(sys.argv[2]), sys.argv[3:] or list(MONSTERS)
    os.makedirs(OUT, exist_ok=True)
    ref = soldiers()
    client = Client({"klein": "black-forest-labs/FLUX.2-klein-4B", "qwen": "Qwen/Qwen-Image-Edit-2511"}[model], token=os.environ.get("HF_TOKEN"), verbose=False)
    images = [{"image": handle_file(ref), "caption": None}]
    for name in names:
        prompt = STYLE.format(what=MONSTERS[name])
        try:
            if model == "klein":
                res = client.predict(prompt=prompt, input_images=images, mode_choice="Distilled (4 steps)", seed=seed, randomize_seed=False, width=SIDE, height=SIDE,
                                     num_inference_steps=4, guidance_scale=1.0, prompt_upsampling=False, api_name="/infer")[0]
            else:
                res = client.predict(images=images, prompt=prompt, seed=seed, randomize_seed=False, true_guidance_scale=4.0, num_inference_steps=30,
                                     height=SIDE, width=SIDE, rewrite_prompt=False, api_name="/infer")[0]
        except Exception as error:   # 무료 한도가 차면 남은 것은 다음에
            print(name, type(error).__name__, str(error)[:200], flush=True)
            if "quota" in str(error).lower():
                break
            continue
        res = res[0]["image"] if isinstance(res, list) else res
        path = res["path"] if isinstance(res, dict) else res
        shutil.copy(path, os.path.join(OUT, f"{name}_{model}{seed}{os.path.splitext(path)[1]}"))
        print(name, "ok", flush=True)
    os.remove(ref)
