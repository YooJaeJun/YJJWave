"""영웅 시안을 그림 AI 에 주문한다: 단순한 쫄병과 정반대로 아주 화려하게 (Hugging Face Space, Apache-2.0 모델, HF_TOKEN).

  python Tools/Art/AI/hero_order.py klein|zimage <시드> [wild] [이름 ...]     # Saved/PixelTest/HeroAI/<이름>_<모델><시드>.*
A = 얼굴은 쫄병처럼 무표정한 콩, 나머지만 화려하게. B = 얼굴까지 신·괴물. klein 에는 우리 쫄병을 참고 그림으로 같이 보낸다.
남의 게임 그림은 보내지 않는다.
"""
import os, shutil, sys
from gradio_client import Client, handle_file
import monster_order

OUT = os.path.join(monster_order.HERE, "..", "..", "..", "Saved", "PixelTest", "HeroAI")
SIDE = 1024
STYLE = ("Legendary boss-rank hero character for a 2D mobile game, extremely ornate and spectacular, overwhelming dramatic silhouette. {what} "
         "Style: hand-inked cartoon in black ink, very thick bold black outlines of even heavy weight everywhere, solid black shadow shapes, body and armor in flat white and two flat greys, "
         "and only one vivid accent color family: {color}. Crisp cel shading with hard edges, rich ornament, no soft gradients, no blur, no texture. "
         "One single character, full body, three-quarter side view facing right, {pose}, whole figure and weapon completely inside the picture with margin, plain flat white background, no text, no logo, no frame.")
POSE = ("standing on short legs", "hunched forward in a wild exaggerated battle pose with a massive upper body, huge hands and short bent legs, the weapon enormous and swung out to the side, hair, cloth and flames streaming far behind")
LINEUP = "The image shows the plain foot soldiers of this game. Draw their supreme hero: same artist, same very thick even black ink line, but a hundred times more elaborate. "
BEAN = "The face stays funny and simple: a smooth white bean head with two small solid black dot eyes set wide apart and one short flat deadpan mouth. Everything around it is absurdly magnificent: "
HEROES = {
    "Captain_A": (BEAN + "a supreme Korean war general in layered dragon-scale lamellar armor forged from black iron cauldron lids, an iron pot helmet with a gigantic streaming crimson plume like a mane, two iron dragon heads as shoulder guards, four war banners fanned out behind the back, a huge torn crimson cape, holding one colossal kitchen cleaver taller than himself with a dragon engraved on the blade.", "crimson red with small gold trims"),
    "Captain_B": ("A towering armored tiger warlord, supreme general of the kitchen war: white tiger head with a fierce snarl and golden eyes, layered dragon-scale armor forged from black iron cauldron lids, a gigantic streaming crimson plume and mane, iron dragon heads as shoulder guards, war banners fanned out behind the back, holding one colossal jagged kitchen cleaver taller than himself.", "crimson red with small gold trims"),
    "HeroCook_A": (BEAN + "a celestial chef god in flowing white layered robes, an enormously tall pleated chef hat shaped like a temple crown, a great golden halo behind the back made of dozens of radiating golden knives, spoons and forks, golden phoenix feathers, swirling steam clouds around the feet, holding a long golden ladle staff with blazing soup in it.", "bright gold"),
    "HeroCook_B": ("A celestial phoenix chef god: a proud noble bird-headed deity with a curved beak and calm eyes, flowing white layered robes, a tall pleated chef hat shaped like a temple crown, huge spread wings whose feathers are golden knives and spoons, long phoenix tail plumes, swirling steam clouds around the feet, holding a long golden ladle staff with blazing soup in it.", "bright gold"),
    "HeroPot_A": (BEAN + "a cursed cauldron sorcerer with six long arms, each hand juggling a round black iron pot bomb with a burning ghost flame fuse, the lower body rising out of a giant cracked iron cauldron with a roaring demon face and fangs, heavy chains wrapped around it, violet ghost fire pouring out of the cauldron behind him.", "vivid violet and purple ghost fire"),
    "HeroPot_B": ("A six-armed cauldron demon king: a horned iron mask face with glowing violet eyes and fangs, muscular white arms with iron bracers, each hand holding a round black iron pot bomb with a burning ghost flame fuse, a giant iron cauldron with a roaring demon face as the belly armor, heavy chains, a wild mane of violet ghost fire streaming up from the head.", "vivid violet and purple ghost fire"),
    "HeroSpice_A": (BEAN + "a dragon cannoneer riding low behind one colossal ornate siege cannon shaped like a roaring dragon head, a long serpentine dragon made of green chili peppers coiling around him and the cannon, belts of chili pepper shells across the chest, a wide spiky crown of chili peppers, emerald fire bursting from the dragon cannon mouth.", "vivid emerald green"),
    "HeroSpice_B": ("A dragon-man cannoneer: a fierce horned dragon head with long whiskers, spiky mane made of green chili peppers, heavy black iron armor with claws, belts of chili pepper shells across the chest, a long spiked tail, carrying on the shoulder one colossal ornate siege cannon shaped like a roaring dragon head with emerald fire bursting from its mouth.", "vivid emerald green"),
}

if __name__ == "__main__":
    wild = "wild" in sys.argv               # 자세와 무기를 더 과장
    args = [a for a in sys.argv[1:] if a != "wild"]
    model, seed, names = args[0], int(args[1]), args[2:] or list(HEROES)
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(monster_order.OUT, exist_ok=True)
    client = Client({"klein": "black-forest-labs/FLUX.2-klein-4B", "zimage": "Tongyi-MAI/Z-Image-Turbo"}[model], token=os.environ.get("HF_TOKEN"), verbose=False)
    ref = monster_order.soldiers() if model == "klein" else None
    for name in names:
        what, color = HEROES[name]
        prompt = STYLE.format(what=what, color=color, pose=POSE[wild])
        try:
            if model == "klein":
                res = client.predict(prompt=LINEUP + prompt, input_images=[{"image": handle_file(ref), "caption": None}], mode_choice="Distilled (4 steps)", seed=seed, randomize_seed=False,
                                     width=SIDE, height=SIDE, num_inference_steps=4, guidance_scale=1.0, prompt_upsampling=False, api_name="/infer")[0]
            else:
                res = client.predict(prompt=prompt, resolution="1024x1024 ( 1:1 )", seed=seed, steps=8, shift=3, random_seed=False, gallery_images=[], api_name="/generate")[0]
        except Exception as error:   # 무료 한도가 차면 남은 것은 다음에
            print(name, type(error).__name__, str(error)[:200], flush=True)
            if "quota" in str(error).lower():
                break
            continue
        res = res[0]["image"] if isinstance(res, list) else res
        path = res["path"] if isinstance(res, dict) else res
        shutil.copy(path, os.path.join(OUT, f"{name}_{model}{seed}{os.path.splitext(path)[1]}"))
        print(name, "ok", flush=True)
    if ref:
        os.remove(ref)
