"""영웅의 인물만 그림 AI 에 주문한다: 납작한 흑백 선화 (Hugging Face Space, Apache-2.0 모델, HF_TOKEN).

  python Tools/Art/AI/hero_order.py klein|zimage <시드> [이름 ...]     # Saved/PixelTest/HeroAI/<이름>_<모델><시드>.*
큰 고리·국자·솥·쫄병 같은 도형과 소품은 주문하지 않고 쫄병 펜으로 따로 그려 합친다.
갑옷·근육·금속 음영으로 채운 첫 주문은 "AI 슬롭" 이라 폐기 (2026-12-29). 남의 게임 그림은 보내지 않는다.
"""
import os, shutil, sys
from gradio_client import Client

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "..", "Saved", "PixelTest", "HeroAI")
SIDE = 1024
STYLE = ("{what} Hand-inked black and white manga illustration of a mysterious fantasy game character, stylized cute proportions with a slightly large head and big expressive eyes with thick upper lashes, "
         "slim body, lavish flowing silhouette: long hair in many separate sweeping pointed locks and layered cloth with elegant long curved folds that trail far out and curl at the tips. "
         "Bold black contour lines with lively tapered inner ink lines, fills are only flat white, {dark}, and one glowing accent color {color} in the eyes and at the tips of the hair and cloth. "
         "Flat cel coloring with one crisp shadow tone, no soft gradient, no texture, no metal, no armor plates, no muscles, no background. "
         "One adult character, full body from head to feet with margin, plain flat white background, no text, no other objects.")
# 귀여운 쪽: 머리가 몸만 한 꼬마 요정
CUTE = ("{what} Crude deadpan doodle in thick black marker, funny because it is so awkward and pathetic, like a goofy sticker character drawn in ten seconds. Huge lumpy head bigger than the body, tiny limp potato body, stubby noodle arms and legs, "
        "face features very small, low on the face and too far apart: two tiny plain black dot eyes staring blankly, small wobbly crooked mouth. No eyelashes, no big sparkling eyes, no pretty anime face, no doll. "
        "One uniform bold black outline, almost no inner lines, fills only flat white and {dark}, and one accent color {color} used sparingly. No gradient, no texture, no background. "
        "One character, full body with margin, plain flat white background, no text, no other objects.")
CUTE_NAMES = ("HeroTteok", "HeroOnion")
HEROES = {
    "Captain": ("A proud slim lady general standing on one leg with the other knee raised, arms crossed, wearing a round plain cooking pot turned upside down as a helmet with a tiny knob on top, an enormous long crimson ponytail plume that streams to the left in many pointed locks, short white general's coat with tall collar, a huge torn white cape blowing far to the left with crimson tips, black leggings and pointed boots.", "light grey, solid black", "crimson red"),
    "HeroCook": ("A serene tall goddess of soup with closed eyes and a faint smile, a tall pleated white chef hat worn like a crown, extremely long wavy white hair whose locks turn into curling steam, off the shoulder layered white draped gown with a very long trailing skirt and floating ribbons that swirl around her like steam from a bowl, both hands spread gracefully to the sides.", "light warm grey", "golden yellow"),
    "HeroPot": ("A slim mysterious young man with pale white skin sitting sideways in the air with crossed legs, wearing a wide black Korean gat hat, extremely long black hair flowing down in many pointed locks with violet tips, layered black hanbok robe with huge wide sleeves and long torn trailing hems with violet flame shaped tips, sleepy glowing violet eyes, one hand raised with the palm up.", "dark charcoal grey, solid black", "violet"),
    "HeroSpice": ("A cool tall lady sharpshooter with one eye closed, a crown of small chili pepper stems in her hair, one gigantic high ponytail made of many long curved pointed locks like chili peppers with emerald tips sweeping to the left, a long white split coat with tall collar whose tails fly far to the left, black gloves and boots, leaning back in a sideways stance, both arms stretched forward to the right with open hands.", "light grey, solid black", "emerald green"),
    "HeroTteok": ("A timid clumsy loser rice cake kid sitting slumped with both short legs dangling, pigeon toed, arms hanging down gripping the seat edge in fear, wearing a far too big saggy white mochi shaped hat that has slid crookedly over the forehead with one drooping pink flower on top, uneven bowl cut bangs, one big sweat drop, a drip of snot under the nose, a lopsided pink ribbon bow, one sock missing.", "light grey", "cherry blossom pink"),
    "HeroOnion": ("A tiny crybaby little girl with a plain white round face, straight blunt bangs, and big puffy white hair that swells out round on both sides like an onion and is tied at the very top into one small sprouting ponytail with a sky blue ribbon, three thin curved strands drawn on the hair. She stands pigeon toed and hunched, holding both arms up to her cheeks inside sleeves far too long that flop over, tiny dot eyes with a big round teardrop welling under each, small trembling wavy frown about to burst into tears, oversized white dress with a sky blue ribbon at the collar, short bare white legs, one small sky blue shoe and one white sock. She is a girl, not a vegetable.", "light grey", "sky blue"),
}

if __name__ == "__main__":
    model, seed, names = sys.argv[1], int(sys.argv[2]), sys.argv[3:] or list(HEROES)
    os.makedirs(OUT, exist_ok=True)
    client = Client({"klein": "black-forest-labs/FLUX.2-klein-4B", "zimage": "Tongyi-MAI/Z-Image-Turbo"}[model], token=os.environ.get("HF_TOKEN"), verbose=False)
    for name in names:
        what, dark, color = HEROES[name]
        prompt = (CUTE if name in CUTE_NAMES else STYLE).format(what=what, dark=dark, color=color)
        try:
            if model == "klein":
                res = client.predict(prompt=prompt, input_images=[], mode_choice="Distilled (4 steps)", seed=seed, randomize_seed=False, width=SIDE, height=SIDE,
                                     num_inference_steps=4, guidance_scale=1.0, prompt_upsampling=False, api_name="/infer")[0]
            else:
                res = client.predict(prompt=prompt, resolution="1024x1024 ( 1:1 )", seed=seed, steps=8, shift=3, random_seed=False, gallery_images=[], api_name="/generate")[0]
        except Exception as error:   # 무료 한도가 차면 남은 것은 다음에
            print(model, seed, name, type(error).__name__, str(error)[:200], flush=True)
            if "quota" in str(error).lower():
                break
            continue
        res = res[0]["image"] if isinstance(res, list) else res
        path = res["path"] if isinstance(res, dict) else res
        shutil.copy(path, os.path.join(OUT, f"{name}_{model}{seed}{os.path.splitext(path)[1]}"))
        print(model, seed, name, "ok", flush=True)
