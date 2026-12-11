# 지금 하는 일 (인수인계)

마지막 고침: 2026-12-12

## 지금 (2026-12-12 밤)
- UI 검사 도구 완성·커밋: 게임이 스크린샷마다 그린 것 기록(UI/YJJWaveHUD_Audit.cpp) → Tools/Check/audit_ui.py. RunGame 끝에 자동. 깨짐 149 → 1.
- 남은 깨짐 1: WorldMap.png 도트 격자 없음 (그림 새로 그려야 함, 시안 먼저).
- Fable 눈검사 시험: 요금제에 사용량 크레딧이 꺼져 있어 못 돌림. 사용자 결정 기다림.
- 다음 할 일 (순서대로):
  1. 주문·영웅·병영 창 빈 공간 줄이기 (검사기 '빈 공간 많음' 경고: 영웅 23%·주문 21~35%·병영 33%). 계획: 책 창 높이를 내용에 맞추는 FitBookHeight, LayoutBook 은 check_ui 지문이라 건드리면 --accept.
  2. 그림 새로 그리기 목록 (시안 먼저): 월드맵 배경, 궁수(Dot 4 저해상도·작음), 궁수 초소(알아보기 힘듦), 정예(BoarElite·FattyElite·SkelKnight)·보스(BoneKing)·진지(BoneTent·BeastDen) 도트가 졸병보다 굵음.
  3. 대장(General, 빨간 깃털 기사) 그림도 옛날 톤인지 사용자에게 물어보기.
  4. 옆구리 터짐은 아직 한 번도 안 터짐.

## 최근 지시 (2026-12-12, 모두 넣음)
1. 두꺼운 길 + 사건 때 혼선, 기획대로 구현 (`Docs/Plans/TugOfWar.md`)
2. 엘리트·미니 보스·보스 등급 구현
   - 미니 보스: 몇 웨이브에 하나씩 나오는 상징적인 몬스터. **1·2·3 스테이지에는 아직 넣지 않는다.**
   - 보스: 스테이지의 보스. 잡아야 이긴다.
   - 엘리트: 지금 그림보다 크고 기운이 둘린 강한 잡몹. 1.8배 같은 확대는 도트가 깨지므로 **다시 그려야 한다** (시안 먼저).
3. 영웅 스킬 손질 (`Docs/Plans/CombatOverhaul.md` 1장)
4. 늘어짐 방지(적이 독해짐)는 하늘색·북소리와 함께 **시스템 메시지로도 알린다**.

## 두꺼운 길 결정 내용
- 진지 칸 6줄을 2줄씩 위·가운데·아래 길에 묶는다. 길은 전장 높이를 1/3씩 꽉 채운 보이지 않는 띠다 (흙길 그림 없음).
- 병사는 자기 길의 적을 노린다. 경계에서는 몸끼리 밀고 부딪친다.
- 혼선은 사건에서: 엘리트·산양 돌격이 옆 길로 날려 보냄, 한 길이 무너지면 적이 옆 길 측면으로 꺾여 듦, 반격 무리가 이웃 띠까지 번짐, 영웅 돌진·유성이 길을 가로지름.
- 모델 근거: 평소에 길이 섞이면 배치 위치가 의미를 잃고 판이 늘어진다 (`tug_model.py` 의 MIX 값).

## 들어간 것 (2026-12-12 커밋)
- 길 셋 줄다리기: 칸 줄 2개 = 길 하나, 길마다 성문, 자기 길 적만 쫓기, 밀리면 띠로 돌아가기, 방어선 3겹(진지 표 `유닛@x/y*체력배율`), 깬 겹 수로 웨이브 열기(Phases.csv), 반격, 체력 기준 물결 압박, 늘어짐(배너·붉은 하늘), 옆구리 터짐(그 길이 성벽 가까이 무너졌을 때만), 뚫린 길 병사는 옆 길로, 영웅이 위험한 길로, 승리 = 모든 길 뚫고 보스 없음.
- 등급: Units.csv `Rank`. 엘리트 3종(BoarElite·SkelKnight·FattyElite)은 지금 그림 임시 확대 + 발밑 붉은 기운 + 머리 위 게이지. 미니 보스는 Stages.csv `MiniBoss·MiniBossEvery` (1~3 스테이지 빈칸).
- 상성표 Counters.csv (산양이 없어 Charger 줄은 뺐다), 영웅 스킬 손질.
- 칸 여는 순서는 길마다 고르게, StartPlots 12, 시작 막사는 길마다 하나.

## 코드 지도 (길·등급)
- 시뮬 `Sim/YJJHorde`: `Lane` 배열, `LaneSteer`·`InLane`·`LaneOf`·`LaneCenter`, `CountLanes`(FYJJLaneStats), `MoveLane`, `FindNearestEnemy` 길 거르기, 상성은 `Hit` 과 화살 `SourceType`, 스킬 후딜 `Recover`.
- 전투 `Sim/YJJBattle`: `SetupLines`·`PropDown`(진지 유닛 쓰러진 자리로 소품 찾기), `TickEnemies`(길별 생산·체력 압박), `StartLevel`(반격 무리·미니 보스), `TickStall`·`TickFlank`·`TickHeroLane`, `CheckVictory`, 영웅 AI `TickHeroAI`(HeroSkillGap·위기).
- 데이터: Units.csv `Tag`·`Rank`, Counters.csv, Skills.csv `Recover`, Stages.csv `Camps`(`유닛@x/y*배율`)·`MiniBoss`·`MiniBossEvery`, Waves.csv `Lane`, Phases.csv(`At·Counter·Calm·Push`).
- 화면: `DrawWall`(성문 셋), `DrawStallTint`, `DrawEliteAuras`, 배너 `TakeEvents`(Stall·Flank·MiniBossAppear).
- 표 수치 원본: `Tools/Check/tug_model.py` 의 STAGES (Waves·Phases 는 거기서 뽑았다, 산양→멧돼지 ×2).
- 편집 요령: 여러 줄 바꾸기는 파이썬 스크립트로 정확히 바꾸고 바뀐 수를 확인한다 (scratchpad 의 edit_lib.py 는 세션마다 사라질 수 있다).

## 남은 것
- **밸런스 실측**: 수치는 모델값이다. 짧은 실행(해골 언덕)에서 방어선이 34·87·105·128초에 무너져 모델(68·76·210초)보다 훨씬 빠르다. 게임의 아군 수가 모델보다 훨씬 많다. 봇 판으로 방어선 체력·압박을 다시 맞춰야 한다.
- 옆구리 터짐·늘어짐은 실제로 터지는 장면을 아직 못 봤다.
- 엘리트 다시 그리기 시안, 박치기 산양 그림 시안 (그 뒤 Charger 상성 줄과 산양 웨이브).
- 방어선 소품은 지금 탑·굴·천막 그림을 쓴다 (CombatOverhaul 5-1 소품 그림은 시안 대기).

## 결정 대기
- `CombatOverhaul.md` 8장 중 남은 것: 칸 지형(언덕·샘·바위터·장작더미), 기술 자세 그림 미루기
- 엘리트 다시 그리기 시안
- 박치기 산양 새 그림 시안

## 예전부터 남은 것
- ThreeStages.md 결정, QualityPlan 우선순위, ArtToneAudit 수정
- 패키징, 저장 호환, 저사양, 아이콘
