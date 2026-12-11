# 지금 하는 일 (인수인계)

마지막 고침: 2026-12-12

## 지금 (2026-12-12 저녁) — 답 기다림: UI 검증 도구 기획
사용자 지시 1~11 중 상태:
- 끝·커밋(5998a94·다음 커밋): 1 판 크기(Stages.csv EnemyCap·AllyCap, 압박은 수 기준) 2 바위 빼기 5 방어선(탑 체력↑·탑이 쏨, 1스테 218초에 깸, 늘어짐 60초에 1번 터짐, 옆구리는 아직 안 터짐) 4-웨이브 규칙(Phases.csv Duration 게이지, Tuning WaveCallAfter 15·WaveCallGold 2, Battle CanCallWave·CallWave, 깨기는 반격만) 8 진급 영웅 삭제 9 영웅 DrawSize 216 10-궁수 DrawSize 68.
- **커밋 안 한 UI (작업 중, 사용자가 "총체적 난국"이라 함)**: 다음 웨이브 버튼·길별 적 정보(World.cpp DrawWaveButton·DrawWaveInfo), 끓기 줄을 솥 판 아래로(DrawBoilRow, 오른쪽 끓기 판 삭제), 아래 유닛 정보는 누를 때만(bUnitInfoOpen), 성벽+금화 한 칸, 병영 카드에 막사(2배)+병사, 패널·카드 안쪽 줄 지움(UI.png 13·15칸), 웨이브 배너, 양념 없음 글자 폭 제한.
- 사용자 불만: 이미지·글자가 칸 밖으로 튀어나옴, 영웅 대비 졸병 도트 깨짐, 궁수 초소 그림 알아보기 어려움, 월드맵 배경 등 해상도 깨진 곳 다수, "스스로 검증 못하나".
- 남은 지시: 3 주문·영웅·병영 창 빈 공간(내용 높이에 맞추기 계획: FitBookHeight), 7 카드(시안 먼저), 11 UI 검증 도구.
- 제안한 검증 도구: 게임이 그리는 모든 칸·글자·그림의 사각형과 도트 배율을 기록(yjj.UIAudit) → 파이썬 검사기가 튀어나옴·여백·간격·가운데 정렬·도트 배율(정수 아님/섞임)·배경 확대를 화면마다 검사. RunGame 이 모든 화면을 돌 때 같이.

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
