# 13. 그림 · 그리기 · 소리 (제작 흐름과 실행 중 처리)

> 근거 코드: `Render/*` (YJJTextureLoader·YJJPointTexture·그리기 묶음), `Audio/YJJAudio.*`, `Tools/Art/*`, `Tools/Audio/*`
> 근거 표: `Units.csv` (AtlasRow·DrawSize·BigRow·Dot…), `Anims.csv`, `Sounds.csv`
> 비밀 값(HF 토큰 등)은 환경 변수에만 있고 저장소·문서에 적지 않는다.

## A. 그림

### 1. 기획 의도
- 냥코 대전쟁 + 졸라맨 느낌의 병맛 도트 그림. 수만 마리를 한 번에 그려도 느려지지 않아야 한다.
- 그림은 에셋으로 가져오지 않고 실행 중에 PNG/DDS 를 읽는다 → 도구로 다시 만들면 바로 반영.

### 2. 만드는 흐름
```
AI 원화 (gen2d.py: FLUX.1-schnell, HF Space)
   → 사람이 고름 → Tools/Art/AI/Approved/*.png
   → 도트 정리 (pixel_src.py · pixel_unit.py · pixel_ground.py: FLUX.2-klein 4B + 격자 맞춤 + 색 줄이기) → AI/Pixel/*.png
   → 움직임: AI 동영상(Wan 2.2) 프레임 → AI/Frames/<유닛>/ (drawn_frames.py 가 그림 판을 칸으로 자른다)
   → generate_art.py 가 모아서 아틀라스로 → Content/YJJWave/Art/*.png
   → compress_art.py 가 BC7 + 밉맵 .dds 로
```
- `generate_art.py`: Pixel 판이 있으면 그것, 없으면 Approved 판을 쓴다. 없는 그림은 Pillow 로 직접 그린다(테두리 1도트 등).
- `rig.py`: 부위를 나눈 그림을 뼈대처럼 움직여 프레임을 만든다 (AI 프레임이 없는 유닛).
- `Cast/`: 선으로 그린 배우와 동작 (→ `bake.py` 가 SmoothUnits.png·Big_*.png 에 굽는다). 정지 그림을 조각으로 나누는 것은 `drawn.py`. `kitchen_buildings.py`: 건물·성벽·적 진지 놓기. `face_samples.py`: 얼굴 시안 모음.

### 2-1. 애니메이션 원칙 (2026-12-13 사용자 지시, 냥코 대전쟁 수준)
- **그림과 움직임을 나눈다.** AI 는 정지 그림 1장(또는 몸통·팔·다리·무기·표정 파츠를 투명 바탕으로 따로)만 만든다. 움직임은 코드로 회전·이동·크기 변형을 준다. AI 영상은 프레임마다 그림체·선 굵기가 흔들리고 다리 하나만 움직이는 등 동작이 틀리므로 보조로만 쓴다.
- **기본 유닛**: 통짜 그림 1장 + 코드 변형 (눌림·늘어남, 기울기, 튀기). **보스·고급 유닛**: 파츠를 관절로 이어 움직인다 (관절 겹치는 곳은 둥글게 여유 있게 그린다).
- **공격 3단계**: 예비 동작(길게, 뒤로 젖히며 가로로 부풂) → 타격(아주 짧게, 앞으로 확 쏠리며 전진·이펙트) → 복귀(탄성 있게 돌아옴). 완급을 극단적으로 준다.
- **움직임**: 등속 금지, 가속·감속 커브. 맞는 순간 히트스톱 0.05~0.08초. 중간 프레임을 아껴 툭툭 끊기게 (부드러운 60fps 보다 타격감·코믹함이 산다).
- **슬롯 교체**: 공격 순간만 화난 표정, 베기·폭발 이펙트는 2~3 프레임만 켠다.
- **그림 규칙**: 굵고 일정한 검은 외곽선, 단순한 셀 채색, 단색 바탕으로 1장 생성 뒤 배경 제거 (BiRefNet = MIT. RMBG-2.0 은 비상업 라이선스라 쓰지 않는다). 무료 이펙트 에셋은 라이선스(CC0 등)를 먼저 확인한다.
- 우리 게임은 프레임을 아틀라스로 굽는다: 코드 변형은 프레임 만드는 스크립트에서 굽거나, 실행 중 `UnitRect`(맞을 때 찌그러짐 등)에서 건다.

### 3. 결과 파일 (Content/YJJWave/Art)
| 파일 | 내용 |
|---|---|
| Units.png | 유닛 아틀라스. 한 칸 128px, 가로 32칸. 줄 = `Units.csv AtlasRow` |
| Big_<유닛>.png | 큰 유닛(장군·진급 영웅·보스·진지 등) 따로. 스테이지마다 나오는 것만 뒤에서 읽는다 |
| Buildings.png | 병영·진지 (칸 256px) |
| Fx.png / UI.png | 효과·아이콘 |
| SmoothUnits.png | 매끈한 작은 유닛 (칸 256px, 가로 32칸, 유닛 하나가 두 줄 이상) |
| BuildingShadows.png / CampShadows.png | 건물과 적 진지 그림자 (`Tools/Art/make_building_shadows.py`) |
| MapSpots.png | 월드맵 접시 속 그림 (`Tools/Art/shop_ui.py`) |
| Shop.png / HeroPoster.png | 국밥집 화면 부품, 영웅 포스터와 식권 그림 (`Tools/Art/shop_ui.py`) |
| Ground*.png / Props.png | 땅 (`Tools/Art/ground_paint.py`) ·바위 |
- `Anims.csv`: 유닛별 동작(걷기·공격·맞음·어지러움·시체·서 있기) 프레임 수와 빠르기. 예) 졸병 걷기 10, 공격 10, 맞음 2, 어지러움 4, 시체 1, 서 있기 5.

### 4. 실행 중 그리기
- 같은 그림 판을 쓰는 사각형을 모아 한 번에 그린다 (유닛 수만큼 그리기 호출이 늘지 않는다).
- 쓰러진 유닛은 날아가 눕는 연출 뒤 **땅 그림(렌더 타깃)에 새겨** 더 이상 그리지 않는다. 날아가는 시체 최대 `MaxDying` 1500.
- PNG 는 밉맵을 직접 만든다(알파를 곱한 평균). 같은 이름 .dds 가 더 새것이면 그것을 올린다 (메모리 1/4).
- 메뉴에서 도트 그림을 크게 그릴 때는 점 샘플링 + 정수 배 (`DotSnap*`) 로 번지지 않게 한다. 전장은 보간.
- 그림 읽기는 여러 코어에서 동시에 풀고, 텍스처 만들기만 게임 스레드에서.

### 5. 알려진 한계
- `generate_art.py` 설명의 실행 파일 `Tools/Art/BuildArt.ps1` 은 저장소에 없다. 지금은 파이썬을 직접 돌린다.
- AI 도구는 Hugging Face 토큰(사용자 환경 변수)이 있어야 돌아간다. 없으면 Approved/Pixel 에 있는 그림만 쓴다.
- `AI/Approved` 에 게임에서 쓰지 않는 시안 파일(MiniBoss1·2, BossBlack 등)이 남아 있다.
- 병영·영웅 창의 상자 그림은 큰 유닛도 `Units.png` 작은 그림을 쓴다 (`Big_*.png` 는 전장에서만).

## B. 소리

### 1. 기획 의도
- 물량 게임이라 같은 소리가 겹치면 시끄럽다. 소리마다 쉬는 시간과 목소리 초당 상한을 둔다.
- 유닛마다 짧은 "웅얼" 목소리로 캐릭터를 준다.

### 2. 규칙 (Sounds.csv)
- 열: 이름, 파일들(공백으로 여러 개 → 무작위), 볼륨, 종류(Music/Sfx/Voice), 쉬는 시간, 음높이 최소·최대.
- 실제 볼륨 = 표 볼륨 x 옵션의 그 종류 볼륨.
- 목소리는 초당 `VoicesPerSecond`(4)개까지.
- 유닛 목소리 키 = `Voice_<유닛 이름>` (생산·소환·함성 때).
- 배경음 3개: 메뉴 / 전투 / 보스 (보스가 살아 있는 동안). 바뀔 때 1.2초 페이드.
- 소리 54개 모두 파일이 있다.

### 3. 만드는 흐름 (Tools/Audio)
- `generate_audio.py`: 배경음·효과음·웅얼 목소리를 파형으로 합성 → `Generated/`.
- `apply_sfx_pack.py`: Kenney CC0 효과음 묶음(`Packs/`)에서 골라 덮어쓴다.
- `import_audio.py`: 에디터 파이썬으로 사운드 에셋 가져오기. `BuildAudio.ps1` 이 위를 차례로 돌린다.

### 4. 알려진 한계
- 대사 목소리 생성기 `generate_voice.py` 는 Design.md·Tools/README·DevLog 에 나오지만 저장소에 없다. 대사 `Voice` 열도 모두 비어 있다.
- 새 영웅·보스(요리사 대장·곰 족장 등) 목소리는 파형 합성 웅얼이다.
