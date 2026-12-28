"""확정한 몬스터 시안에서 움직일 조각을 얻는다: 팔·다리·무기를 뺀 몸, 무기만 (FLUX.2-klein-4B, Apache-2.0, HF_TOKEN).

  python Tools/Art/AI/monster_parts.py <시드> [이름 ...]     # Saved/PixelTest/MonsterAI/Parts/<이름>_{body,tool}_<시드>.webp
"""
import glob, os, shutil, sys
from gradio_client import Client, handle_file
from monster_order import OUT, SIDE

PICK = {"Boar": "kleinA", "Squirrel": "klein21", "Imp": "klein21", "Skeleton": "klein7", "BoneArcher": "klein7",
        "Necro": "klein7", "Fatty": "klein7", "BoarElite": "klein7", "SkelKnight": "klein7", "FattyElite": "klein7"}
KEEP = "Keep everything else exactly the same: same position, same size, same thick black outline, same flat colors, same face. Plain white background, no shadow, no text."
BODY = {
    "Boar": "Remove the arm, the red apple, all four legs and the shadow. Only the round body with head, snout, ears, bristles and tail remains, its outline closed.",
    "Squirrel": "Remove both arms, the acorn, both legs and the shadow. Only the body with the face and the curled tail remains, outline closed.",
    "Imp": "Erase the arms, sleeves and hands completely, and the wooden club, the legs and the shadow. The body becomes one simple limbless blue pear shape with smooth sides, with hair, horn, face and yellow striped loincloth, like a chess pawn. Outline closed.",
    "Skeleton": "Remove both arms, both hands, both legs and the shadow. Only the big skull and the small black body with ribs remain.",
    "BoneArcher": "Remove both arms, both hands, the bow, both legs and the shadow. Only the purple hood, the skull and the small black body with ribs remain.",
    "Necro": "Remove both arms, both hands, the staff with the green flame, both legs and the shadow. Only the purple hooded robe with the black face and green eyes remains, outline closed.",
    "Fatty": "Remove both arms, both hands, both legs and the shadow. Only the round grey body with the face, tongue and stitches remains, outline closed.",
    "BoarElite": "Erase both arms and hands completely, the spiked club, both legs, feet and the shadow. The body becomes one simple limbless brown egg shape with a smooth closed round bottom, with head, ears, snout, tusk, scar and a complete rope belt. No arm lines inside the body.",
    "SkelKnight": "Remove both arms, both hands, the sword, the shield, both legs and the shadow. Only the helmet with plume, the skull and the small black body remain.",
    "FattyElite": "Erase both arms and hands completely, the cleaver, both legs, feet and the shadow. The body becomes one simple limbless grey green pear shape with a smooth closed round bottom, with bucket, face, tongue and stitches. No arm lines inside the body.",
}
TOOL = {
    "Imp": "the spiked wooden club, standing upright, handle at the bottom", "BoneArcher": "the wooden bow with its string, upright",
    "Necro": "the wooden staff with the green flame on top, upright, complete in one piece", "BoarElite": "the spiked wooden club, standing upright, handle at the bottom, spiked head at the top",
    "SkelKnight": "the grey sword, upright, blade pointing up", "FattyElite": "one big grey kitchen cleaver with a wooden handle, upright, blade at the top, handle at the bottom",
    "Skeleton": "one single big cream colored cartoon leg bone, upright, with knobs at both ends", "Squirrel": "the brown acorn, upright, cap on top",
}

if __name__ == "__main__":
    seed, names = int(sys.argv[1]), sys.argv[2:] or list(PICK)
    parts = os.path.join(OUT, "Parts")
    os.makedirs(parts, exist_ok=True)
    client = Client("black-forest-labs/FLUX.2-klein-4B", token=os.environ.get("HF_TOKEN"), verbose=False)
    for name in names:
        src = glob.glob(os.path.join(OUT, "%s_%s.*" % (name, PICK[name])))[0]
        orders = [("body", BODY[name] + " " + KEEP)]
        if name in TOOL:
            orders.append(("tool", "Draw only %s, alone, large and centered, in exactly the same style as this image: thick black outline, flat color, no shading. No character, no hands. Plain white background, no text." % TOOL[name]))
        for kind, prompt in orders:
            try:
                res = client.predict(prompt=prompt, input_images=[{"image": handle_file(src), "caption": None}], mode_choice="Distilled (4 steps)", seed=seed, randomize_seed=False,
                                     width=SIDE, height=SIDE, num_inference_steps=4, guidance_scale=1.0, prompt_upsampling=False, api_name="/infer")[0]
            except Exception as error:
                print(name, kind, type(error).__name__, str(error)[:200], flush=True)
                continue
            path = res["path"] if isinstance(res, dict) else res
            shutil.copy(path, os.path.join(parts, "%s_%s_%d%s" % (name, kind, seed, os.path.splitext(path)[1])))
            print(name, kind, "ok", flush=True)
