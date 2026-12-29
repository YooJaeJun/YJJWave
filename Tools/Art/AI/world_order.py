"""전장 배경을 그림 AI 에 주문한다: 선도 얼굴도 없는 진지한 회화풍 (Hugging Face Space, Apache-2.0 모델, HF_TOKEN).

  python Tools/Art/AI/world_order.py klein|zimage <시드> [이름 ...]     # Saved/PixelTest/WorldUI/<이름>_<모델><시드>.*
병사는 굵은 먹선에 흰 몸이라, 배경은 먹선 없이 채도와 대비를 낮춰야 병사가 튀어나와 보인다. 남의 게임 그림은 보내지 않는다.
"""
import os, shutil, sys
from gradio_client import Client

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "..", "Saved", "PixelTest", "WorldUI")
STYLE = ("Hand painted 2D game battlefield background plate seen from a high angle looking down at the ground, no horizon and no sky. {what} "
         "One wide straight {road} runs horizontally across the whole middle third of the picture from the left edge to the right edge, the upper third and the lower third are {side}. "
         "Serious traditional gouache landscape painting, soft visible brush strokes, gentle natural light, calm even mid tones, low contrast, large quiet empty areas so that characters can stand on it. "
         "No black outlines, no cartoon, no cute shapes, no faces, no people, no animals, no buildings, no text, no user interface.")
PLACES = {
    "Forest": ("A quiet green meadow.", "worn sandy dirt road with faint wheel ruts", "short fresh green grass with subtle patches of lighter and darker grass, a few tiny wild flowers"),
    "Mountain": ("A dry high mountain pass in warm late afternoon light.", "pale dusty gravel road", "ochre and tan rocky ground with cracked earth, scattered small stones and sparse dry grass"),
    "Graveyard": ("A cold misty moonlit graveyard field at night, blue violet tones.", "pale grey ash dirt road", "dark blue green dead grass with drifting thin mist and a few fallen leaves"),
}

if __name__ == "__main__":
    model, seed, names = sys.argv[1], int(sys.argv[2]), sys.argv[3:] or list(PLACES)
    os.makedirs(OUT, exist_ok=True)
    client = Client({"klein": "black-forest-labs/FLUX.2-klein-4B", "zimage": "Tongyi-MAI/Z-Image-Turbo"}[model], token=os.environ.get("HF_TOKEN"), verbose=False)
    for name in names:
        what, road, side = PLACES[name]
        prompt = STYLE.format(what=what, road=road, side=side)
        try:
            if model == "klein":
                res = client.predict(prompt=prompt, input_images=[], mode_choice="Distilled (4 steps)", seed=seed, randomize_seed=False, width=1024, height=576,
                                     num_inference_steps=4, guidance_scale=1.0, prompt_upsampling=False, api_name="/infer")[0]
            else:
                res = client.predict(prompt=prompt, resolution="1280x720 ( 16:9 )", seed=seed, steps=8, shift=3, random_seed=False, gallery_images=[], api_name="/generate")[0]
        except Exception as error:   # 무료 한도가 차면 남은 것은 다음에
            print(model, seed, name, type(error).__name__, str(error)[:300], flush=True)
            if "quota" in str(error).lower():
                break
            continue
        res = res[0]["image"] if isinstance(res, list) else res
        path = res["path"] if isinstance(res, dict) else res
        shutil.copy(path, os.path.join(OUT, f"{name}_{model}{seed}{os.path.splitext(path)[1]}"))
        print(model, seed, name, "ok", flush=True)
