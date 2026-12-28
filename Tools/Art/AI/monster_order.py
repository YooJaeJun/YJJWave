"""몬스터 시안을 그림 AI 에 주문한다 (Hugging Face Space, Apache-2.0 모델, HF_TOKEN).

  python Tools/Art/AI/monster_order.py <시드> [이름 ...]     # Saved/PixelTest/MonsterAI/<이름>_<시드>.png
Z-Image 를 쓴다. Qwen-Image Space 는 2026-12-29 에 서버 오류였다.
"""
import os, shutil, sys
from gradio_client import Client

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "Saved", "PixelTest", "MonsterAI")
STYLE = ("Deadpan Japanese gag manga doodle for a silly 2D side-scrolling defense game. Pure white body, one clean thin black outline of even weight, "
         "completely flat, no shading, no gradient, no texture. Almost no color, only one or two small patches of light grey or a muted accent color. "
         "Simple believable silhouette seen from the side, facing right, slightly awkward realistic posture. Tiny black dot eyes, blank serious expression, small plain mouth. "
         "The humor comes from the dull face and the odd pose. Full body, one single character centered with empty margin around it, "
         "small flat black oval shadow under the feet, plain solid white background, no text.")
BAD = ("cute mascot, chibi, kawaii, big shiny eyes, smile, blush, thick sticker outline, 3d, realistic rendering, shading, gradient, highlights, texture, "
       "crosshatching, sketch lines, colorful, background scenery, text, letters, watermark, multiple characters, frame")
MONSTERS = {
    "Boar": "A wild boar on all fours seen from the side with a long heavy body on four absurdly thin short legs, small tusks, a few stiff bristles on its back, biting one red apple, bored stare.",
    "Squirrel": "A crazy squirrel standing upright on two legs with a huge fluffy tail, two big round eyes with black hypnotic spirals inside, two long buck teeth, blank face, lifting one acorn above its head with both paws.",
    "Imp": "A Korean goblin dokkaebi: a pot-bellied half naked man-like creature with messy black hair, one short horn pointing straight up on top of his head and a striped loincloth, one hand resting a knobbly wooden club on his shoulder, looking bored.",
    "Skeleton": "A small skeleton with an oversized round cracked skull and solid black eye sockets, tiny ribcage body, walking slouched, one hand holding up a big leg bone as a club.",
    "BoneArcher": "A small skeleton archer with an oversized round skull with solid black eye sockets, wearing a drooping pointed dusty purple hood, thin bone arms drawing a bow made of bone with an arrow aimed to the right.",
    "Necro": "A hunched necromancer in a long dusty muted purple hooded robe with a drooping pointed hood, his face is pitch black with only two small round pale green eyes, holding upright a tall crooked wooden staff with a small pale green flame at the top end.",
    "Fatty": "A very fat bald zombie with a tiny head, a huge sagging round belly with one long stitched scar, short legs, mismatched eyes, tongue hanging out, both limp arms stretched forward, whole body pale grey green.",
    "BoarElite": "A huge muscular wild boar chief standing upright on two short legs with arms crossed, one scarred eye, one broken tusk, a thick rope belt, very serious.",
    "SkelKnight": "A skeleton knight with an oversized round skull and solid black eye sockets under a dented iron helmet with one drooping dusty purple plume, thin bone body, holding a long sword upright and a small round shield.",
    "FattyElite": "An enormous fat zombie butcher with a tiny head under an upside down iron bucket, tongue hanging out, huge stitched belly, raising one huge kitchen cleaver, whole body pale grey green.",
}

if __name__ == "__main__":
    seed, names = int(sys.argv[1]), sys.argv[2:] or list(MONSTERS)
    os.makedirs(OUT, exist_ok=True)
    client = Client("Tongyi-MAI/Z-Image", token=os.environ.get("HF_TOKEN"), verbose=False)
    for name in names:
        prompt = MONSTERS[name] + " " + STYLE
        try:
            res = client.predict(prompt=prompt, negative_prompt=BAD, resolution="1024x1024 ( 1:1 )", seed=seed, num_inference_steps=30,
                                 guidance_scale=4.0, cfg_normalization=False, random_seed=False, gallery_images=[], api_name="/generate")[0][0]["image"]
        except Exception as error:   # 무료 한도가 차면 남은 것은 다음에
            print(name, type(error).__name__, str(error)[:200], flush=True)
            if "quota" in str(error).lower():
                break
            continue
        path = res if isinstance(res, str) else res["path"]
        shutil.copy(path, os.path.join(OUT, f"{name}_{seed}{os.path.splitext(path)[1]}"))
        print(name, "ok", flush=True)
