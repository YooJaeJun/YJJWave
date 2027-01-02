# 15. 데이터 표 · 자동 플레이 봇 · 검사 도구 · 콘솔 명령

> 근거 코드: `Data/YJJGameData.*`, `Data/YJJLoc.*`, `Data/YJJTuning.h`, `Game/YJJAutoPilot.*`, `YJJWaveGameMode.cpp` (CVar)
> 근거 도구: `Tools/Build.ps1`, `Tools/RunGame.ps1`, `Tools/Check/balance.py`, `Tools/Check/check_ui.py`, `Tools/Data/gen_tables.py`, `Tools/Data/gen_perks.py`

## 1. 기획 의도
- 숫자·글자는 코드가 아니라 표(CSV)에 둔다 → 빌드 없이 밸런스를 바꾼다.
- 사람이 매번 10웨이브를 플레이하지 않아도 되게, 봇이 대신 돌고 숫자로 보고한다.
- UI 깨짐은 게임을 띄우기 전에 정적 검사로 먼저 찾는다.

## 2. 데이터 표 (Content/YJJWave/Data/*.csv)
| 표 | 내용 | 문서 |
|---|---|---|
| Tuning.csv | 게임 규칙 숫자 전부 (이름, 값, 설명) | 전부 |
| UILayout.csv | 화면 배치·크기·시간 | 11 |
| Localization.csv | 화면 글자 (키, ko, en) | 11 |
| Units · Buildings · Synergies | 유닛·병영·이웃 효과 | 01, 02 |
| Stages · Waves · Regions | 스테이지·웨이브·지역 | 01, 10 |
| Broth · Boil | 냄비·끓기 단계 | 03 |
| Spells | 주문 Lv 표 | 04 |
| Heroes · Skills | 영웅·스킬 | 05 |
| Perks | 특성 성좌 (gen_perks.py 가 만든다) | 06 |
| Cards · CardGrades · Recipes | 양념·등급·요리 | 07 |
| Loot · Modifiers | 전리품·오늘의 적 | 08 |
| Dialogues · Cutscenes | 대사 | 12 |
| Sounds · Anims | 소리·애니 | 13 |
| BalanceTarget | 밸런스 목표 곡선 | 이 문서 |
- 읽을 때 이름이 틀리거나 빠진 값은 로그에 `[Data]` 오류로 남긴다 (게임은 계속 뜬다).
- `Tuning.csv`·`UILayout.csv` 이름을 늘릴 때는 `gen_tables.py` 가 CSV 와 `YJJTuning.h` 구조체를 함께 만든다 (값은 덮어쓰지 않음).
- 게임 중 `yjj.ReloadData` 로 표를 다시 읽는다 (판을 다시 시작해야 다 반영).

## 3. 자동 플레이 봇 (AutoPilot)
- `yjj.AutoPlay 1` 이면 봇이 판을 한다. `BotThinkInterval`(0.5초)마다 생각한다.
- 하는 일:
  - 짓기: 병영 `BotWeight` 비율대로, 없으면 가장 싼 강화.
  - 금화 `BotBuyGold`(500) 이상이면 x10 구매.
  - 특성: 큰 별(중간·쐐기)을 먼저 노려 찍는다.
  - 주문: 유성은 적 앞줄 뒤, 함성은 적이 아군의 `BotRallyRatio`(1.2)배를 넘으면, 국자는 적 앞줄 근처.
  - 냄비: `BotPotStage`(1단계 = 진국) 이상이면 연다.
  - 양념·전리품: 무작위 / 첫 번째.
  - 판이 끝나면 다음 스테이지로. 스테이지마다 영웅을 돌려 쓴다.
  - 카메라가 전선을 따라가고 `yjj.ShotInterval` 마다 화면을 찍는다 (국자·냄비·양념 장면도).
- 로그: 웨이브마다 `[Balance]` 줄 (잃은 성벽, 적이 성문에 다가온 정도, 번 금화, 건물 수, 별 수, 끓기 단계 시간).

## 4. 실행·빌드 도구
- `Tools/Build.ps1`: 게임 빌드. 기본은 우리 모듈만, `-Full` 이면 엔진까지 확인한다.
- `Tools/RunGame.ps1`: 게임을 띄워 봇으로 돌린다.
  - 주요 인자: `-Time`(게임 초), `-Speed`, `-ShotInterval`, `-ResX/-ResY`, `-Lang`, `-Tag`(로그 이름), `-Exec`(콘솔 명령), `-Fresh`(빈 저장 칸), `-Sound`, `-Bench`(성능 측정).
  - 빠르게: `-Fast`(한 프레임 = 게임 1/30초로 못 박고 기다리지 않는다), `-NoDraw`(거기에 화면도 안 그린다), `-Stage`(시작 스테이지), `-Seed`(난수 씨앗), `-Limit`(실제 초 상한). 이때 fps 는 뜻이 없다.
  - 창은 안 뜬다 (화면 밖에서 그린다). `-Show` 면 보조 모니터에 띄운다.
  - 시험 명령 (`-Exec`): `yjj.TestBreach N`(성 앞에 적 N마리), `yjj.TestUnit N`(그 적의 유닛 번호), `yjj.TestWallHP N`(두 성 체력의 합), `yjj.TestAce 0.3`(에이스가 나올 확률).
  - 봇 저장(AutoPilot.sav)의 사본으로 돌려서 진짜 진행도 봇 저장도 바뀌지 않는다.

## 5. 검사 도구
- `balance.py`
  - 정적 모델: 웨이브마다 적 수·적 체력/초·벌 수 있는 금화 → 압박 지수. 2.2배 넘게 뛰거나 0.9배 아래로 꺾이는 곳 표시.
  - 실측: 봇 로그 `[Balance]` 줄을 `BalanceTarget.csv` 와 비교.
    | 구간 | 판 진행 | 웨이브당 잃는 성벽 | 적 접근 최소 |
    |---|---|---|---|
    | Opening | 0~30% | 0~4% | 35% |
    | Middle | 30~95% | 1~12% | 15% |
    | Finale | 95~100% | 4~30% | 0 |
    | Stage (판 전체) | | 8~45% | |
  - 결과: `Saved/Balance/Report.md`, `Waves.csv`.
- `check_ui.py`: 해상도·화면 비율마다 글자 넘침(실제 갈무리 글꼴로 폭 측정), 책 창 배치, 월드맵 이름 띠, 성좌 배율, 너무 작은 글자, 현지화 키·`{n}` 자리, 아틀라스 번호를 검사. 깨짐이 있으면 종료 코드 1.

## 6. 콘솔 명령 (yjj.*)
| 명령 | 하는 일 |
|---|---|
| yjj.AutoPlay · AutoPlayTime · AutoPlaySpeed | 봇 켜기 · 몇 초 돌지 · 배속 |
| yjj.ShotInterval · yjj.ShotCam | 화면 찍기 간격 · 찍기 카메라 |
| yjj.Bench | 성능 측정 (유닛 수를 깊이 `BenchDepth` 만큼 채운다) |
| yjj.TestBreach | 성문 앞에 적을 바로 내어 성벽 공격을 시험 |
| yjj.AsyncSim | 시뮬을 작업 스레드에서 돌리기 |
| yjj.ReloadData | 표 다시 읽기 |
| yjj.Lang | 화면 언어 |

## 7. 알려진 한계
- 정적 모델은 물결 압박·곰탕·오늘의 적을 빼고 계산한다. 실측과 차이가 크다.
- 봇은 정비 시간 할인·즉시 구매 타이밍·출전 병영 고르기를 깊게 판단하지 않는다. 사람보다 약하거나 다른 길로 간다.
- `Tools/README.md` 의 일부 항목(`generate_voice.py`, `BuildArt.ps1`, F3 대지 가르기, T 키 성좌)은 지금 저장소와 맞지 않는다.
