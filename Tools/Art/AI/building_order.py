"""성벽·막사·적 진지 시안을 그림 AI 에 주문한다: 국밥집 물건으로 지은 진지한 건물 (Hugging Face Space, Apache-2.0 모델, HF_TOKEN).

  python Tools/Art/AI/building_order.py zimage|klein <시드> [이름 ...]     # Saved/PixelTest/WorldUI/Build/<이름>_<모델><시드>.*
얼굴은 절대 넣지 않는다 (사용자: 유아틱 금지). 바깥 선은 쫄병처럼 굵은 먹선, 바탕은 자홍. 남의 게임 그림은 보내지 않는다.
"""
import os, shutil, sys
from gradio_client import Client

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "..", "Saved", "PixelTest", "WorldUI", "Build")
STYLE = ("One single building game asset, seen from the front and slightly above. {what} "
         "Clean hand inked comic drawing: thick even solid black outer contour line, thin sparse inner black lines, flat matte colors with one simple hard shadow tone, no gradients, no gloss. "
         "Palette limited to off-white, warm grey, charcoal black and deep chili red{extra}. Serious, sturdy and matter of fact, no face, no eyes, no cute decoration, no characters, no letters, no text. "
         "The whole object is centered with empty margin all around on a perfectly flat solid pure magenta #FF00FF background, no ground, no cast shadow.")
THINGS = {
    "Kong": ("A small army barracks hut whose roof is one enormous upside down dented steel cooking pot with a round knob on top, thick off-white plaster walls, a dark open doorway in the middle, a wooden bat leaning beside the door.", ", steel grey, a little wood brown"),
    "Pa": ("A tall narrow archer watchtower: thick wooden legs with cross braces, a square railed platform on top, and a pointed roof thatched with long fresh green onion leaves, one round straw target hanging on the side.", ", leek green, a little wood brown"),
    "Tofu": ("A heavy square armory built of big plain off-white stone blocks like stacked tofu, flat roof covered by a huge blue enamel tray, a wide iron door, two round pot lid shields leaning against the wall.", ", enamel blue, steel grey"),
    "Mu": ("A blacksmith forge shed: thick charcoal brick furnace with glowing orange fire in the opening, tall brick chimney with a small tin cap, a red tin awning, a big wooden mallet and an iron anvil in front.", ", ember orange, a little wood brown"),
    "Tower": ("A round fortress gate tower made of a stack of three huge black iron rice cauldrons and off-white stone rings, with a wide black iron pot lid as the roof and a small red pennant on top, narrow arrow slit window.", ""),
    "Nest": ("An enemy beast watch nest: rough dark crooked logs tied with rope as a tall tripod stand, and on top a big messy thorny nest of black twigs with sharp stakes pointing outwards and a tattered red rag.", ", dark wood brown"),
    "Vet": ("A long veterans barracks: thick off-white plaster walls patched with charcoal boards, a roof made of one big worn upside down oval iron frying pan with its handle sticking out to the right, two crossed kitchen cleavers hung above a dark open doorway.", ", steel grey, a little wood brown"),
    "Gen": ("A two storey command hall: off-white plaster walls with charcoal timber beams, a roof made of a tall stack of three upside down black lacquer bowls, a long plain deep red banner hanging down the front, a wide dark doorway with two stone steps.", ""),
    "Depot": ("A squat treasury vault: a huge round brown glazed earthenware jar half sunk into a low off-white stone wall, a heavy charcoal iron strongroom door in the front of the jar with a round wheel lock, a few gold coins on the ground beside the door.", ", earthen brown, coin gold"),
    "Bone": ("An open field kitchen shed: four charcoal wooden posts with a grey slate roof, under it one big black iron cauldron on a stone hearth with a small orange fire, a neat stack of large plain white beef bones beside it.", ", ember orange, slate grey"),
    "Drum": ("A war drum tower: a stout off-white stone base with a dark doorway, a wooden open platform on top carrying one very large red barrel drum standing upright on its side facing the viewer, a small charcoal tiled roof above it, two drumsticks hanging.", ", a little wood brown"),
    "Cata": ("A wooden siege catapult on a low off-white stone platform, strong charcoal timber frame tied with rope, the long throwing arm ends in a giant steel soup ladle holding a glowing hot round coal.", ", steel grey, ember orange, a little wood brown"),
    "Den": ("An enemy beast den: a low wide dome shaped burrow built from black thorny twigs and rough dark logs, a wide pitch black cave opening in the middle, sharp wooden stakes pointing outwards around it, a tattered red rag tied to one stake.", ", dark wood brown"),
    "Tent": ("An enemy war tent: a low wide ragged charcoal black cloth tent held up by huge plain white bones as poles, a dark open entrance, sharp bone stakes around it, one tattered red rag hanging from the top pole.", ", bone white"),
    "Spire": ("An enemy watchtower: a tall narrow spire built only from huge plain white long bones and ribs stacked and tied with black rope, a small spiked platform at the top with a black iron fire bowl burning orange, a tattered red rag hanging.", ", bone white, ember orange"),
    "Plot": ("An empty building site seen from above at an angle: one flat wide oval patch of bare packed tan earth with a low broken ring of small off-white foundation stones around its rim, and one short plain wooden stake with a blank wooden board standing at the back left. Nothing is built on it.", ", tan earth, a little wood brown"),
    "Wall": ("A straight front view section of a low fortress wall made of off-white stone blocks with a row of square battlements on top, capped with flat dark charcoal roof tiles, same height from left edge to right edge.", ""),
}

if __name__ == "__main__":
    model, seed, names = sys.argv[1], int(sys.argv[2]), sys.argv[3:] or list(THINGS)
    os.makedirs(OUT, exist_ok=True)
    client = Client({"klein": "black-forest-labs/FLUX.2-klein-4B", "zimage": "Tongyi-MAI/Z-Image-Turbo"}[model], token=os.environ.get("HF_TOKEN"), verbose=False)
    for name in names:
        what, extra = THINGS[name]
        prompt = STYLE.format(what=what, extra=extra)
        try:
            if model == "klein":
                res = client.predict(prompt=prompt, input_images=[], mode_choice="Distilled (4 steps)", seed=seed, randomize_seed=False, width=1024, height=1024,
                                     num_inference_steps=4, guidance_scale=1.0, prompt_upsampling=False, api_name="/infer")[0]
            else:
                res = client.predict(prompt=prompt, resolution="1024x1024 ( 1:1 )", seed=seed, steps=8, shift=3, random_seed=False, gallery_images=[], api_name="/generate")[0]
        except Exception as error:   # 무료 한도가 차면 남은 것은 다음에
            print(model, seed, name, type(error).__name__, str(error)[:300], flush=True)
            if "quota" in str(error).lower():
                break
            continue
        res = res[0]["image"] if isinstance(res, list) else res
        path = res["path"] if isinstance(res, dict) else res
        shutil.copy(path, os.path.join(OUT, f"{name}_{model}{seed}{os.path.splitext(path)[1]}"))
        print(model, seed, name, "ok", flush=True)
