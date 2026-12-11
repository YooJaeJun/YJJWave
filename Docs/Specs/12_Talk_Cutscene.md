# 12. 컷씬 · 말풍선 대사

> 근거 코드: `YJJWaveGameMode.cpp` (StartCutscene·NextCutsceneLine·SkipCutscene), `UI/YJJWaveHUD_Cutscene.cpp`, `UI/YJJWaveHUD_Talk.cpp`, `Sim/YJJBattle.cpp AddEvent`
> 근거 표: `Cutscenes.csv`, `Dialogues.csv`, `Localization.csv Cut.*·Talk.*`, `UILayout.csv Cut*·Bubble*`
> 대사 말투: 짧은 엄숙체 ("투구가 없으면 냄비를 써라.").

## 1. 기획 의도
- 세계관(마지막 남은 쇠붙이는 냄비뿐)을 짧게 전한다. 진지한 말투로 우스운 상황을 말한다.
- 전투 중 대사는 화면을 막지 않게 유닛 머리 위 말풍선으로만.

## 2. 컷씬 (판 시작 전)
- 스테이지를 시작하면 그 스테이지 컷씬 줄을 차례로 보여 준다. 전투는 그동안 멈춰 있다.
- 줄마다: 말하는 이(`Speaker`), 글(`TextKey`), 시간(`Duration`), 카메라 자리·확대(`CamX`·`CamY`·`Zoom`), 목소리(`Voice`).
- `Speaker=Title` 줄은 **장 제목 카드**: 전장을 어둡게, 가운데 큰 제목 + 줄 + 아래 글이 늦게 나온다.
- 다른 줄: 위아래 검은 띠, 아래 대사 상자 + 초상화, 글자가 한 자씩(`CutTypeSpeed` 22자/초). 카메라가 그 자리로 부드럽게 간다.
- 시간이 지나거나 Space·Enter·클릭이면 다음 줄, ESC 는 전부 건너뛴다.
| 스테이지 | 줄 | 말하는 이 |
|---|---|---|
| 숲 어귀 | M1~M6 | 제목 카드 "제1장 · 마지막 냄비", 대장, 졸병 |
| 해골 언덕 | S1~S6 | 제목 카드 "제2장 · 뼈의 언덕", 졸병, 대장, 강령술사, 해골 왕 |
| 바위 고개 | 없음 | |

## 3. 말풍선 대사 (판 중)
- 전투에서 사건이 나면(`EYJJTalkTrigger`) 맞는 대사 묶음(`Talk`)을 찾는다.
- 조건: 스테이지(`Stage`, 비면 모두), 웨이브(`Wave`) 또는 최소 웨이브(`MinWave`), 매개값(`Param`, 예: 진급한 유닛 이름), 확률(`Chance`).
- 한 묶음은 **한 판에 한 번만**. 묶음 안 줄은 `Order` 순서로 `Delay` 를 두고 이어진다.
- 말하는 이(`Speaker`) 유닛 중 화면 가운데에 가장 가까운 것 머리 위에 말풍선.
- 그 유닛이 아직 없으면 첫 영웅(`Heroes.csv` 첫 줄 = 대장) 머리 위에, 그것도 없으면 전장 위 가운데에 이름을 달고 띄운다.
- 컷씬 중·성좌 화면에서는 말풍선을 띄우지 않는다.
| 묶음 | 사건 | 스테이지 | 말하는 이 |
|---|---|---|---|
| Start | 판 시작 | 숲 어귀 | 대장, 졸병 |
| Overflow | 국 끓어 넘침 | 모두 | 졸병, 대장 |
| Veteran · General · GruntHero | 진급 | 모두 | 진급한 유닛 |
| Boss | 보스 등장 | 해골 언덕 | 해골 왕, 대장 |
| BearBoss | 보스 등장 | 바위 고개 | 곰 족장, 대장 |
| Deep | 웨이브 시작 (4웨이브부터) | 해골 언덕 | 졸병, 대장 |
| HeroLow | 성벽 35% 아래 | 모두 | 대장 |
| PotReady | 냄비 단계 오름 | 모두 | 대장, 졸병 |
| BossDown · BearDown | 보스 처치 | 해골 언덕 · 바위 고개 | 대장 |

## 4. 사건 종류 (EYJJTalkTrigger)
StageStart, WaveStart, BossAppear, Promote, PotOpen, PotOverflow, HeroLow, PotReady, BossDown, CampDown, ChokePassed, RecipeFound.
- CampDown · ChokePassed · RecipeFound · BossDown · PotOverflow 는 배너도 띄운다 (→ 11 4절).

## 5. 다른 시스템과의 연결
- 사건은 전투 시뮬이 `AddEvent` 로 쌓고, HUD 가 매 프레임 꺼내 배너·말풍선으로 바꾼다.
- 목소리는 `Sounds.csv` 키가 있을 때만 낸다 (→ 13).

## 6. 알려진 한계
- **말하는 이가 "Hero"(대장)로 고정되어 있다.** 다른 영웅(요리사 대장 등)을 고르면 전장에 대장이 없어, 대장 대사가 "대장" 이름으로 전장 위 가운데에 떠 있다. 고른 영웅으로 바꿔 주는 처리가 없다.
- PotOpen · CampDown · ChokePassed · RecipeFound 사건에는 대사 묶음이 없다.
- 모든 대사의 `Voice` 열이 비어 있어 목소리가 없다. Design.md·Tools/README 가 말하는 `generate_voice.py` 는 저장소에 없다.
- `HeroLow` 는 이름과 달리 성벽 체력을 본다 (→ 01).
- 바위 고개는 컷씬이 없어 장 번호가 1장 → 2장(해골 언덕)으로 건너뛴다.
