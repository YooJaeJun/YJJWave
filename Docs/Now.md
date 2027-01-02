# 지금 하는 일 (인수인계)

마지막 고침: 2027-01-02

## 지금 (2027-01-02) ← 여기부터 읽기
- **성벽이 성 두 채로 바뀌었다** (사용자: "성 1번. 적군은 성 목표로 깨부수기. 두 개 다 부수면 패배"). 길 사이에 한 채씩, 체력은 스테이지 값의 반씩, 지나갈 수 없다. 적은 기본이 성으로 직진이고, 가는 쪽 앞에 병사가 있거나 누가 저를 치면 그 병사부터 상대한다 (사용자, Tuning `FoeAheadRange`·`FoeAheadAngle`·`GrudgeTime`, 코드 `FindFoeAhead`). 규칙은 Specs/01_Battle.md 3절, 코드 `YJJCastle`, 표 Tuning `Castle*`, UILayout `Castle*`. 체력표는 종이표 "나".
- **건물·소품·날아가는 것을 새 그림으로 바꿨다** (시안 승인). `Tools/Art/drawn_props.py` 가 선으로 그리고 `kitchen_buildings.py` 가 성과 건물을 놓는다. 승인받은 그림은 Approved/Build_*.png, Decor_*.png. 옛 `decor_sheet.py` 는 이제 안 쓴다.
- **요리사 대장·냄비 투척꾼·양념 포수를 게임에서 뺐다** (사용자). 영웅 창에는 "준비 중" 으로 남긴다 (Heroes.csv `Soon` = 1). 해골 왕도 준비 중. 저장해 둔 영웅이 못 나가면 첫 영웅으로 바뀐다.
- **곰 족장은 승인받은 그림을 조각내 움직인다**: `Tools/Art/Cast/bear.py` (걷기·나무로 내리찍기·맞기·어질·대기·쓰러짐), `bake.py BearChief` 가 굽는다. 움직임은 사용자가 아직 평가 안 함.
- **보스 해골 왕은 뿔 달린 거대 해골 괴물이다** (시안 승인): `Tools/Art/Cast/boneking.py` 가 붓으로 그리고 움직인다 (주먹으로 짚으며 걷기, 일어서서 두 팔로 내리찍고 푸른 불이 솟기, 맞기·어질·대기, 불이 꺼지며 무너지고 왕관이 떨어지기). `bake.py BoneKing` 이 굽는다. 대검이 없어져 기술 이름은 "푸른 불 내리찍기". 세기와 기술 범위는 그대로.
- **홍도의 빨간 원이 화투 해와 구름이 됐다** (사용자: "화투 해와 구름이 제일 좋다. 애니 모두 수정"). `hongdo_draw.py` 의 `sun`, 구름이 늦게 따라오는 것은 `hongdo.py` 의 `clouds`. 영웅 창 포스터(Approved/Poster_0.png)도 같은 해.
- **시험이 빨라지고 창이 안 뜬다** (사용자: "테스트 과정이 지금 너무 느리다", "나 게임중이니까 … cmd 띄우면서"). 세 스테이지 한 판 7~8분 → 약 50초, 빌드 108초 → 37초. 쓰는 법은 CLAUDE.md 빌드·실행. 씨앗이 같으면 판이 똑같이 되풀이된다.
  - 확인: 성 무너짐·한 채 남음·패배, 씨앗 셋으로 세 스테이지 모두 돌파 (첫 스테이지 312·409·728초, 씨앗 없이 돌린 판 하나는 1,334초). 성은 한 번도 안 다쳤다 = 봇에게 너무 쉽다.
  - 벤치는 다시 재야 한다: 사용자가 게임을 켜 둔 채라 138·133fps 로 나왔다 (시뮬 틱 4.87ms 는 예전 범위 4.3~5.8ms).
- **베테랑과 장군이 새 그림과 동작으로 바뀌었다** (채용): `Tools/Art/Cast/` 의 ink.py 붓, bones.py 뼈대와 용수철, veteran.py, general.py. `bake.py General Veteran` 이 굽는다 (약 20분, 베테랑 판에 모습 열하나가 같이 있다). 크기·발 자리는 Units.csv. 장군은 홍도보다 작게 보이도록 줄였다.
- **나머지 베테랑 모습 열의 시안** (사용자: "베테랑 잘 만들었고 애니는 토큰 많이 드니까 나중에"): Saved/PixelTest/Next/looks10.py → Looks10.png. 게임에는 아직 옛 그림. 시키면 그때 동작을 만든다.
- **별 눈 영웅 "번개" 가 전장에 나간다** (사용자: "내보내"). Heroes.csv 둘째라 첫 스테이지를 깨면 열린다. 홍도보다 빠르고 체력이 낮다. 스킬 셋 (Skills.csv): 총알 배달 = `DashSpeed` 로 내달리며 밀치기, 곱빼기 투하 = 그릇이 떨어지고 `SlowTime`·`SlowScale` 웅덩이 (밟은 적은 이동·공격이 느려짐), 서비스 군만두 = `SummonLook` 만두 모습 졸병.
  - 그림: 인물은 Z-Image (Approved/HeroBolt_raw.png) 를 `bolt_parts.py` 가 조각내고 `bolt_draw.py` 가 그리고 `bolt.py` 가 움직인다. 동작 일곱 (내달리기 `Dash` 포함). 굽기 `bake_hero.py HeroBolt`.
  - **공격 효과는 Z-Image 먹 폭발** (사용자: "이펙트가 너무 허접한데 그 AI 한테 공격모션 하나 만들어달라고 해봐"). Approved/BoltFx_raw.png·BoltHit_raw.png 를 `bolt_fx_parts.py` 가 일곱 조각으로 자르고, 차례·크기·기울기는 `bolt.py` 가. 공격 그림에 폭발이 있어 Units.csv `SwingFx` = -1. 그릇이 떨어진 자리의 먹 기둥은 Fx.png 72~77칸.
  - 세기: 씨앗 5·6 으로 세 스테이지를 번개 462/379/475초·401/371/266초, 홍도 414/354/263초·390/482/305초에 돌파 (홍도와 비슷, 씨앗마다 오르내림). 쓴 스킬은 기록에 `[Hero] 스킬` 로 남는다. 한 영웅만 시험하려면 `-Exec "yjj.TestHero HeroBolt"`.
- **재미 기획안** `Docs/Plans/Fun.md` (2027-01-02, 승인 전): 뚜껑을 열면 국물 병사가 쏟아지고, 진지를 부수면 양념을 뜨고, 마지막에 총공세. 1단계(국물 병사)만 먼저 만들어 보고 판단.
- **진지 하나가 오래 남는 판이 아직 있다** (버그 13, 여덟 판 중 하나, 바위 고개 1056초).
- **뒤에 남은 진지를 되돌아가 부순다** (버그 13): 전선이 한 진지를 한참 지나치면 아무도 안 돌아와 1스테이지가 끝나지 않았다 (번개 세 판 모두). 이제 아군 앞줄이 `LeftBehindGap` 600 넘게 지나치면 싸울 적이 없는 병사와 영웅이 돌아가 부순다 (`TickLeftBehind`).
- **튕김**: 기록 셋을 다 봤다 (Docs/QA/Bugs.md 14~16). 가장 최근 것은 텅 빈 3D 장면을 엔진이 뒷정리하다 난 것이라 그 장면을 아예 안 그린다 (HUD `BeginPlay`). 게임 셋을 동시에 돌려 다시 안 남. 사용자가 본 튕김이 이것인지는 모른다.
- **불바다가 땅에서 탄다**: 불꽃 네 장(`fx.py` fire, 밑동은 숯)을 유닛과 앞뒤를 맞춰 세우고 (`DrawBurnGround` → `DrawUnits`), 밑에 달아오른 땅(`embers`)을 깐다. 효과 칸만 다시 굽기: `fx.py --bake 20 21 22 23 30`. **에이스 별은 왼쪽 발치에 작게** (UILayout AceStar…).
- 캐릭터는 그림 생성기로 만들지 않고 코드로 직접 그린다 (제미나이 그림은 "AI 느낌남"). 예외: 사람 모습 영웅은 홍도처럼 인물만 Z-Image, 나머지는 직접.
- 게임을 강제로 끄면 껍데기 UnrealEditor (스레드 하나) 가 재부팅 때까지 남아 dll 을 잡는 일이 있다. 우리 dll 이 잡히면 이름을 바꾸고 (`.stuck`) 빌드한다. 엔진 dll 이 잡히면 `-Full` 빌드와 다른 프로젝트 빌드가 막히니 재부팅해야 한다.

## 2026-12-29: 그림체를 통째로 바꾸는 중
- 사용자: "지금 쫄병들은 AI 티가 너무 많이 난다". 냥코 대전쟁은 그리는 법만 참고 (굵고 일정한 검은 선·단색·명암 없음·점 눈·멍한 입). 고양이 귀·X자 입·몸 모양은 따라 하지 않는다.
- 그림은 생성기가 아니라 코드로 그린다: `Tools/Art/Cast/` (draw.py 붓·얼굴·무기, cast.py 병사 여섯, boss.py 영웅·보스). 시안 그림은 Saved/PixelTest/NewGrunt.
- 사용자 채용: 병사 여섯 전부 (냄비콩 쫄병, 대파 궁수, 두부 방패병, 무 망치, 만두, 멸치). 만두·멸치는 맡을 병과를 아직 안 정함.
- 시안 보여 드리고 답 기다림: 영웅 넷 (대장 왕콩, 요리사 표고버섯, 투척꾼 감자, 포수 고추), 보스 둘 (해골 왕, 곰 족장). 규칙: 병사 = 흰 몸, 영웅 = 빨간색이 꼭 들어감, 보스 = 큰 덩어리·진한 색.
- 사용자: "냥코대전쟁처럼 그림은 허접해도 애니메이션은 매우 정교해야 한다". 쫄병 동작 시안 `Tools/Art/Cast/kong_anim.py` (30장/초: 대기 84·걷기 24·공격 36(16번째 장에 타격)·맞기 18·기절 42·쓰러짐 72장). 몸은 눌림·휨, 냄비 투구는 물리로 따로 논다. 사용자 채용.
- **쫄병(냄비콩)은 게임에 들어갔다.** 애니메이션 대화·작업은 사이드 세션 "쫄병 애니메이션 게임에 넣기" 가 맡는다.
  - 굽기 `Tools/Art/Cast/bake.py`: 동작을 128칸으로 솎아 SmoothUnits.png 5~8줄에 (유닛 하나가 여러 줄, 0줄은 빔). 표와 다르면 고칠 줄을 알려 준다. generate_art.py 도 이걸 부른다.
  - 표: Anims.csv `Fps`(동작 길이 = Hold 합 ÷ Fps), 동작 `Death`(있는 유닛만 쓰러지는 동작, 마지막 칸이 시체), Units.csv `Stride`(걸음 한 바퀴 거리 = 그림 보폭), Tuning HitAnimTail, UILayout DeathLandAt·DeathLandDrag.
  - 보여 줄 때는 `Tools/Art/Cast/preview.py Grunt` 로 **한 캐릭터가 차례로 움직이는 GIF 하나**만 보낸다 (격자·여러 개 금지).
  - 확인 (2026-12-29): 봇 세 스테이지 돌파 369·311·260초, 에러 0. 벤치 1만 대 1만 202fps (한 번 잼, 지난번 218, 하한 180). 느려진 까닭은 안 가려 봄.
    regress.ps1 대신 RunGame.ps1 을 같은 조건으로 직접 돌림: 끝난 UnrealEditor 프로세스가 목록에 남아 스크립트가 떠 있다고 봄 (History.csv 에는 안 남음).
- **몬스터 열 마리가 새 그림체로 게임에 들어갔다** (사용자 선택: 강령술사·뚱보 우두머리는 나, 나머지 가. "전부 갈아").
  - 시안: 쫄병 여섯을 참고 그림으로 넣어 FLUX.2-klein-4B (Apache-2.0) 에 주문 (`Tools/Art/AI/monster_order.py`). 앞선 코드 시안 둘과 Z-Image 시안은 퇴짜 (쫄병을 안 보여 주고 글로만 주문하면 선 굵기·그림체가 달라진다).
  - 조각: `Tools/Art/AI/monster_parts.py` 로 팔·다리·무기를 뺀 몸과 무기를 따로 받아 `Tools/Art/Cast/Parts/` 에 둔다.
  - 동작: `Tools/Art/Cast/puppet.py` 가 조각에 쫄병 동작(kong_anim)을 입힌다. 선은 쫄병 굵기로 굵힌다. 멧돼지 박치기, 다람쥐 도토리, 해골 궁수 활, 강령술사 지팡이, 좀비 두 팔은 따로. 해골 머리·양동이는 떨어진다.
  - 한 마리 두 줄 64칸. `bake.py` 가 칸 넓이·발 자리·그림자·보폭을 재서 출력한다 → Units.csv ArtScale·FootX·FootY·ShadowW·Stride 와 맞아야 한다. SmoothUnits.png 줄: 궁수 0, 방패 1, 쫄병 2~5, 몬스터 6~25.
  - SmoothUnits.dds 가 73MB. 병사 넷이 쫄병만큼(네 줄) 더 들어가면 100MB 를 넘으니 그때 그림판을 나눈다.
  - 아직 옛 그림: 적 화살·강령술사 탄, 보스 둘, 적 건물 넷.
  - 확인 (2026-12-29): 봇 실행 한 번, 스테이지 1·2 돌파, 3은 웨이브 3에서 시간 끝. 그 뒤 멧돼지를 한 단계 줄였고 (52) 이건 게임에서 아직 안 봤다. 커진 그림판의 벤치도 안 쟀다.
  - 도깨비는 빽빽하면 검은 머리끼리 붙어 덩어리로 보인다. 색을 바꿀지 사용자에게 물음.
- 게임 화면 확인은 하나씩 하지 말고 묶어서 한 번에 (사용자, 2026-12-29).
- **대파 궁수와 홍도가 게임에 들어갔다** (사용자: "게임에 일단 된 것들 다 넣어봐", 2026-12-29).
  - 대파 궁수: `Tools/Art/Cast/pa_anim.py`, SmoothUnits.png 26~29줄 (0줄은 이제 안 쓰는 옛 궁수). SmoothUnits.dds 84MB.
  - 홍도: `Tools/Art/Cast/hongdo.py` (동작), `hongdo_draw.py` (그리기), `bake_hero.py` (굽기) → Big_Hero.png 118칸과 Units.png 9줄. 걷기·공격은 사용자가 본 것, 맞기·기절·대기·쓰러짐은 새로 넣은 간단한 동작이라 사용자가 아직 못 봄.
  - 영웅 창에서 큰 그림이 칸을 넘지 않게 UILayout `BoxSmoothMax`. compress_art.py 는 코어마다 나눠 돌아 셋에 30초.
  - 확인: 빌드, UI 검사 깨짐 0, 봇 한 판 에러 0, 벤치 1만 대 1만 197fps (한 번 잼, 하한 180). 세 스테이지 회귀는 안 돌림.
  - 남음: 날아가는 화살은 옛 그림. 홍도 공격에 게임의 흰 붓 자국이 겹쳐 그려진다.
- **국밥집 화면과 회화풍 배경 셋이 게임에 들어갔다** (사용자: "좋아 게임에 넣기", 2026-12-29).
  - 원칙: 웃긴 것은 캐릭터만, 배경은 먹선·얼굴 없는 회화풍. UI 는 식당 물건: 병사 = 식권 걸이에 꽂힌 식권, 능력치 = 차림표, 알림 = 종이에 찍은 빨간 도장, 이름판 = 간판. 색은 미색·먹색·빨강. 금색 단추·테두리 글자·아래 카드 줄은 냥코 파쿠리라 금지.
  - 바뀐 곳: 전투 왼쪽 판·솥 칸·현황판·배속과 옵션 꼬리표·다음 웨이브 식권·알림·대사·전투 말풍선, 영웅 창. 코드 `YJJWaveHUD_Shop.cpp`, 켜는 스위치 `bShopStyle`, 숫자 UILayout `Shop*`.
  - 그림: `Tools/Art/shop_ui.py` → Shop.png·HeroPoster.png, `Tools/Art/ground_paint.py` → Ground*.png (재료 Approved/Paint*.png, 되풀이되면 티 나는 비석·그루터기는 PATCHES 로 덮음). 옛 재료 Approved/Ground{Forest,Mountain,Graveyard}.png 는 이제 안 쓴다.
  - 시안과 다른 점: 영웅 강화가 게임에 없어 그 자리에 영웅 설명, 짓기 대기 시간이 없어 "조리 중" 도장도 없음. 국자 뜨기 중에는 알림을 멈췄다가 이어 보여 준다.
  - 확인: 빌드, UI 검사 깨짐 0 (경고 44, 거의 영어와 아주 작은 창), 벤치 1만 대 1만 197fps (한 번 잼, 하한 180). 영어 화면과 패드 조작은 눈으로 안 봄. 회귀 통과 (세 스테이지 모두 돌파).
- **모든 창과 성벽·건물·적 진지, 남은 옛 병사와 보스가 새 그림으로 바뀌었다** (사용자: "UI 시안 적용", "적 진지, 아웃게임 등 모든 UI 와 이미지에 새로운 것 적용", 2026-12-29).
  - 창: 첫 화면 = 간판과 매달린 식권, 월드맵 = 접시 그림을 길로 이은 지도, 병영·주문·도감·랭킹 = 왼쪽 식권 줄·가운데 상자·오른쪽 차림표, 특성·옵션·양념 고르기·결과(영수증)·컷씬. 나무 틀 그림과 옛 초상 아이콘은 UI.png 에서 뺐다.
  - 건물: `Tools/Art/AI/building_order.py` 로 주문한 그림(Approved/Build_*.png) → `Tools/Art/kitchen_buildings.py` 가 놓고 성벽 길은 코드로 그린다.
  - 병사·보스: 채용된 정지 그림을 `Tools/Art/Cast/drawn.py` 가 몸·머리·무기로 나누고 puppet.py 가 움직인다. 방패병 = 두부 (SmoothUnits 0~1줄), 망치 대장 = 무 (30~31줄), 베테랑 = 싹 튼 콩, 장군 = 솔 투구 콩, 해골 왕, 곰 족장 (넷은 Big_이름.png). 동작은 쫄병 동작 그대로이고 사용자가 아직 못 봤다.
  - SmoothUnits.png 줄: 방패 0~1, 쫄병 2~5, 몬스터 6~25, 궁수 26~29, 망치 30~31. SmoothUnits.dds 89MB (깃허브 한도 100MB): 더 넣으려면 그림판을 나눈다.
  - 아직 옛 그림: 영웅 셋(요리사·투척꾼·포수)의 전장 모습, 날아가는 화살과 탄, 솥·음식·주문 아이콘, 효과(불·폭발·연기).
  - 망치 대장과 방패병이 바뀌어 DrawSize 뜻을 쫄병에 맞췄다: 몸 키의 1.45배 (체력 막대·식권 크기 기준).
- **부대 간격과 알림** (사용자: "아군도 적군도 간격이 너무 좁아서 넓혀", "시스템메시지가 동시 3개 나올 경우 너무 화면 가림", "최적화에 문제 없는 선에서 구현", 2026-12-29). 화면·그림은 사이드 세션, 기능은 본 세션이 맡는다.
  - 간격: Units.csv `Space` (멧돼지 35→54, 다람쥐 28→52, 도깨비 28→46, 쫄병 42→46 …). 해골 언덕 상한 적 1000→800, 아군 1200→900.
  - 알림: 한 장씩, 종이 92→60. 급수 `EYJJNotice`, `CanShowBanner`.
  - 벤치 1만 대 1만: 조용할 때 새 간격 251·251·245fps, 옛 간격 251·250fps. 다른 프로그램이 돌 때는 둘 다 150~210fps 로 흔들린다.
  - 봇 세 스테이지 돌파 345·400·377초 (전 304·338·311초). 돌 때마다 많이 달라 얼마나 느려졌는지는 모른다.
  - 남음: 바위 고개는 멧돼지로 전장이 꽉 차서 위아래 끝에 한 줄로 눌려 선다. 상한 840·800 은 그대로 두기로 함 (사용자, 2026-12-29).
  - 확인: 빌드, UI 검사 깨짐 0 (경고 117, 거의 영어와 아주 작은 창), 게임 한 판 에러 0, 화면은 눈으로 봄. 회귀와 벤치 결과는 Saved/Regress/History.csv 마지막 줄. 영어 화면과 패드 조작은 눈으로 안 봄.
- **병사·몬스터·효과·아이콘이 한 그림체로 게임에 들어갔다** (사용자: "나머지 모두 적용 / 몬스터도 애니 적용", 2026-12-31).
  - 모습 표 `Data/Looks.csv`: 능력치는 그대로 두고 그림만 다른 모습. 베테랑에 열, 쫄병에 만두·멸치. 유닛마다 태어날 때 정해져 안 바뀐다 (`FYJJHorde::LookOf`).
  - 귀여움 포인트 (사용자: "투구를 반쯤 걸치고 한쪽눈이 나올 듯 말 듯 … 하나의 모에요소가 있어야 됨"): 캐릭터마다 어긋난 것 하나. 흘러내린 가짜 콧수염, 끈에 눌린 볼, 너무 작은 투구, 눈을 덮은 왕관·갓·만두피, 껍데기 구멍의 한쪽 눈, 제 폭탄이 무서운 감자, 빠진 앞니. `Tools/Art/Cast/recruits.py`.
  - 공격 (사용자: "공격모션이 다 똑같아서"): 무기가 아니라 몸이 지나가는 길부터 다르게. 구르기·쓰러지기·박치기·머리 던지기·종이 돌기·꽂고 낑낑 뽑기. `Tools/Art/Cast/brawl.py`. 모두 한 화면에 보기 `show_all.py`.
  - 효과 (사용자: "UI 이펙트가 너무 유치한데. 냥코 대전쟁좀 참고해봐"): 테두리 스티커를 버리고 먹 연기·얇은 조각·빛기둥. `Tools/Art/Cast/fx.py`. 아이콘에는 거친 먹 그늘 (`icons.py` shade).
  - 타격감: 궁극기만 땅이 갈라지며 빛이 솟고 화면이 더 세게 흔들리고 (Tuning UltimateShake) 멈칫이 길다 (HitStopTime 0.12). 휘두르는 도중 다음 적을 고르면 몸이 뒤집히던 버그를 고침. 스킬은 기를 모으는 동안 칼을 들고 맞는 순간에 내려친다 (`FYJJHorde::PoseAttack`, 전에는 쾅 하고 0.8초 뒤에 내려쳤다).
  - 사용자 요청 셋 (2026-12-31): 국자가 식권 글자를 가리지 않게 솥을 아래로 (UILayout ScoopPotBottom), "노란색 비 같은" 진급 효과는 집중선으로 (`fx.py` focus), 에이스는 이름 글자 대신 별 (`DrawAceStar`, UI.png 46칸).
  - 녹화: `yjj.FilmFrom 36, yjj.FilmStage 1, yjj.FilmZoom 1, yjj.FilmUltimate 4` 를 -ExecCmds 에 넣으면 홍도를 따라가며 Saved/Screenshots 에 MovieFrame 을 남긴다 (-UseFixedTimeStep -FPS=30).
  - 설렁·가마·청양은 폐기하거나 고칠 예정이라 새 그림을 게임에 안 넣었다 (사용자). 쓰러짐 동작 셋은 폐기.
  - SmoothUnits.dds·Big_Veteran.dds 가 각각 145MB 라 그림 메모리가 늘었다.
- **베테랑급 열둘 확정** (사용자: "가 나 전부 다 쓸 거다. 베테랑 급으로"). 그림 `Tools/Art/Cast/ranks.py`: 싹 튼 콩·흉터 고참·메주·솔 투구 콩·왕콩·통마늘·표고버섯·달걀·감자·양파·고추·옥수수. 동작과 게임에서 어떻게 나오는지(진급 방식)는 아직 안 정함.
- **영웅 그림 방향** (사용자, 2026-12-29): 쫄병과 정반대로 화려하게, 쫄병 한 마리가 그림에 붙어 있게, 바깥 선 굵기는 쫄병과 같게.
  - 근육·갑옷·금속 질감으로 채운 첫 AI 시안(호랑이·봉황·가마솥 귀신·고추 용)은 "AI 슬롭" 이라 전부 폐기.
  - 새 방향: 납작한 흑백 선화 + 강조색 하나 + 큰 고리·긴 막대 같은 도형. 인물만 그림 AI (`Tools/Art/AI/hero_order.py`, Z-Image-Turbo), 도형·소품·쫄병은 쫄병 펜으로 그려 합친다 (Saved/PixelTest/HeroAI/compose.py → heroes2.png).
  - 영웅은 고유 이름으로 부른다 (사용자, 2026-12-29). 제안한 이름, 답 기다림: 대장 = 홍도 (빨강, 냄비 투구와 거대한 식칼), 요리사 = 설렁 (금, 국물 여신과 국자), 투척꾼 = 가마 (보라, 갓 쓴 가마솥 도사), 포수 = 청양 (초록, 고추 고리와 긴 대포). 정해지면 Localization.csv 의 Unit.Hero* 를 바꾼다.
  - 홍도 공격 동작 시안: Saved/PixelTest/HeroAI/captain_anim.py (몸·다리·식칼·쫄병 그리기), captain_attack.py (46장, 때림 22번째) → Saved/PixelTest/Captain_attack.gif. 사용자가 괜찮다고 함 (2026-12-29). 걷기 시안 = captain_walk.py (28장 반복, 쫄병이 칼자루를 이고 끌고 홍도는 위에서 거의 가만히 선다. "본체는 적당히 움직여" 라고 해서 몸 흔들림을 4분의 1로 줄임) → Saved/PixelTest/Captain_walk.gif, 답 기다림. 나머지 동작은 아직.
  - 귀여운 영웅: 분홍 떡 요정 '꿀떡' 은 폐기하고 특색 있는 소녀로 바꿈 (사용자, 2026-12-29). 귀여움은 귀여운 척이 아니라 어설픈 찐따 같은 귀여움, 영웅 눈은 아주 크게.
  - 울보 소녀 '양파' 시안 (하늘색): 눈물이 분수처럼 솟고, 쫄병이 국그릇 배로 눈물 위를 탄다. 공격 구상 = 울음이 터지면 눈물 파도가 적을 뒤로 민다. 그림 AI 소녀(볼에 손, 리본, 원피스)는 "너무 귀여운척한다" 로 탈락 (주문 2번 다 씀). 쫄병 펜으로 다시 그린 둘 — 가: 체육복 입고 멍하니 서서 눈물만 콸콸, 나: 바닥에 퍼질러 앉아 엉엉. Saved/PixelTest/HeroAI/점 눈은 "눈이 훨씬 커야한다" 라고 해서 세로로 긴 큰 하늘색 눈으로 바꿈. onion.py → hero_onion.png. 이것도 "너무 이상하다, 다른 AI 한테 맡겨봐" 로 탈락. 나노바나나(제미나이)와 Qwen-Image-2512 에 다시 주문한 시안 = Saved/PixelTest/HeroAI/hero_onion_ai.png. 사용자가 "다 됐고" 라며 멈춤, 귀여운 영웅은 보류. SpriteCook 은 무료 저장 칸 10개가 차서 못 씀.
  - 남은 소녀 기획: 중2병 '흑염' (흑염소 뿔, 냄비 받침 마법진, 쫄병이 가스버너로 특수효과), 잠보 '쿨쿨' (밥솥 위에서 자며 콧물 방울이 터짐), 먹보 '한입' (큰 숟가락으로 적을 떠먹고 뱉음).
- 다음: 영웅 셋의 이름과 동작, 베테랑급 나머지 열의 쓰임 (사용자가 정할 것).

## 지금 (2026-12-23)
- 잔재미 기획안 `Docs/Plans/DetailFun.md` 중 1·3·4·5·6 구현 (7 시간대는 사용자가 빼라 함):
  - 에이스 222c9a9: Tuning Ace*, 이름 Loc Ace.Name0~29, 결과 창 오늘의 에이스, 저장 Fallen·Aces.
  - 국자 슬롯 9889da2: UILayout ScoopIntro*·ScoopReach*·ScoopBoil*·ScoopFast*, 소리 ScoopDrum·ScoopHeart·ScoopBoil. 리치 화면은 아직 사람 눈으로 못 봄.
  - 소품·터치 a96fc1c: 표 Decor.csv·DecorPlace.csv 는 비어 있다. 그림은 아트 세션(애니)이 숲 시트 시안 중. 규격: Art/Decor_Forest.png, 칸 256 정사각형, 왼쪽 위부터 번호, 발 = 칸 아래 가운데.
- 해골 Anims.csv 칸 빠짐 고침 5caddee.
- 공격 수치 안 적용 5679d86 (공속 1.5배 느리게·한 방 세게, LevelHPGrowth 1.05, 산·무덤 HPScale 1.2·1.4 + 적 Rate 1.2·1.35배, PerkCostGrowth 1.056). 회귀: 세 스테이지 315~321초 돌파, 여전히 "너무 쉬움".
- 방패병 그림 칸 ArtScale 1.25 (75d7d2d). 숲 소품 배치 605f134 (Decor_Forest.png 는 아트 세션 ffe2036).
- 아트 세션(애니)에 맡김: 산·무덤 소품 시트 + 새 떼, 받아 두고 안 넣은 그림 적용 (Units.csv·코드 필요한 건 메인으로 넘김).
- 보류: 단순화 기획(SimpleMode.md, 사용자 "아직 확신 없음").

## 지금 (2026-12-19) ← 여기부터 읽기
- 출시 로드맵 `Docs/Plans/Roadmap.md` (스팀 페이지 1월 말 · 데모 4월 · 정식 8월). 사용자 승인으로 **단계 0 (정비, 12/21~1/3)** 진행 중.
- 단계 0 만든 것: 회귀 검사 `Tools/Check/regress.ps1` (빌드 → 봇 세 스테이지 처음부터 → 벤치 1만 → 한 줄 판정, 기록 Saved/Regress/History.csv),
  버그 목록 `Docs/QA/Bugs.md`, 아트 바이블 초안 + 그림 상태표 `Docs/Plans/ArtBible.md` (사용자 승인 전), 저장 직전 칸(_Backup)과 되살리기.
- 특성 비용 곡선은 수치 제안만 (승인 전): PerkCostGrowth 1.12 → 1.056 이면 141개 전부 약 58만 영혼, 마지막 별 약 3만.
- 렌더 고침 47dc0c0: 많이 보이는 큰 그림 4종(베테랑·장군 등)을 작은 유닛 묶음에 섞어 그림. 1만 대 1만 241fps.
- 그림 세션(궁수 손그림 원화)은 나노바나나 동작 시트 주문 중 (남은 약 30장, 무료 한도). 메인 세션은 그쪽 그림 파일을 건드리지 않는다.

## 지금 (2026-12-13 오후) ← 여기부터 읽기
- 사용자 지시 6개 중 1·2·3·4·6 완료, 커밋 2de935e (푸시됨):
  1 고른 칸·선택 버튼에 깜빡이는 금테(HUD DrawPickedFrame, UILayout PickedFrameW·PickedGlowW·PickedGlowAlpha), 버튼 누르면 둘레 번쩍(DrawClickFlash, ClickFlash*).
  2 양념 직접 골라도 Battle::ChooseCard → 0.8초(Tuning CardPlayerPickHold) 빛내고 '선택!'(Loc UI.PlayerPick) 뒤 PickCard. 오토파일럿도 ChooseCard.
  3 월드맵 깃발 흙더미를 그림자 가운데로 (UILayout StageFlagFoot 0.9·StageFlagFootX 0.34).
  4 적 진지 4종: PickFrame 에서 bCamp 면 늘 첫 칸(숨쉬기·맞기로 안 흔듦), BigDot 1 매끈한 손그림으로 Big_* 다시 만듦.
  6 쫄병 AttackInterval 0.9 → 1.2.
- 5 쫄병 공격 팔 꺾임: 이 세션에서 2번 실패(통째 회전 = 팔 꺾임 / 팔 떼어 관으로 = 손 둘·겨드랑이 미끄러짐).
  사용자 지시로 애니 수정은 사이드 세션('궁수 손그림 원화 + 코드 변형 애니 시안')이 맡음 → 메인 세션은 쫄병·궁수 애니 파일 건드리지 말 것.
  게임에 든 쫄병 = Saved/PixelTest/PixelUnits/GruntSmooth/grunt_anim_v1.py 결과. grunt_anim.py 는 실패한 2번째 시도.
  사이드 세션이 사용자에게 1안(팔 붙인 채 몽둥이만 주먹 둘레로 + 몸 크게 기울이기)/2안(AI 자세 원화) 고르기 물어 둔 상태. 궁수 시안은 그쪽에서 사용자 승인됨(적용은 아직).
- 사용자 신뢰 낮음: 그림·애니는 Claude 가 만든 것이라고 솔직히, 같은 방식 세 번째 시도 금지.

## 사용자 지시 순서 (2026-12-12 새벽, 이 순서대로)
1. 시킨 기능부터: (a) [완료: Units.csv SwingFx·SwingTint, UILayout SwingFxScale] 영웅마다 효과 다르게 — 지금 넷 다 EYJJEffectKind::Slash(칼 초승달, YJJHorde.cpp 평타 광역·돌격·스킬). 있는 Fx 그림으로 나눔: 대장=Slash, 요리사=국물 튀김, 투척꾼=폭발 먼지, 양념 포수=불꽃/폭발 작은 것. 새 그림(고춧가루·뚜껑 원반)은 시안 2번 다 썼고 어긋나서 보류. (b) 영웅 템포(Tuning HeroCharge*, Skills.csv 영웅) 게임에서 확인. (c) 주문·영웅·병영 창 빈 공간 정리. (d) 병영 UI 아이콘 궁수 예전 그림인지 확인.
2. 대장(General, 빨간 깃털 기사) 그림을 바꾼다 (사용자 지시, 시안 먼저).
3. 그다음 그림·애니 수주 계속: 망치꾼부터 (PixelUnits/unit_gen.py → unit_snap.py → tone_match.py → wan_unit.py → anim_snap.py → Frames/<이름>, Units.csv DrawSize 90·Dot 2, 유닛 그림은 그 줄만 교체). 그다음 도트 크기 탈락 그림(영웅·정예·건물 10종·바깥 바닥·월드맵).

## 2026-12-12 밤 사용자 지시 묶음 (승인됨, 이 순서로)
- 커밋 안 된 코드 (빌드 전, 사용자 YJJWave 에디터가 열려 있어 빌드 못 함 → 닫히면 빌드): 유성 그을음 바닥에 안 굽고 ScorchHold 3초·ScorchFade 4초 뒤 사라짐(UILayout), 4 전장 클릭 국자 없앰(F3만, Talk.Start4 글자 수정), 3 컷씬 클릭·스페이스: 타이핑 중이면 다 보여 주고 다음 클릭에 넘김(HUD FinishCutsceneTyping, GameMode SetCutsceneTime), 1 병영 창 상자·출전 줄 그림 = 막사 뒤 + 병사 앞(UILayout BoxBuildingX·BoxUnitX·BoxBuildingLift).
- 5 막사 생산 주기 1.3배로 늘림 (Buildings.csv SpawnInterval), 지은 직후 바로 나오던 것 → 한 주기 뒤 첫 생산.
- 6 지은 막사 클릭 = 바로 업그레이드 대신 링 메뉴: [업그레이드(비용)] [판매(지을 때+업그레이드에 쓴 돈 합 x 2/3)]. 빈 곳·우클릭·ESC 닫기.
- 10 유닛 고르면 발밑에 원형 선택 표시.
- 8 유성 떨어지는 소리 이상 → 다시 합성(Tools/Audio/generate_audio.py meteor_fall), 땅 닿을 때 폭발음 안 들림 → 재생 확인 후 고치고 폭발음 새로.
- 7 전투 유닛 흐릿함: 유닛·시체·투사체·건물 bilinear + 자유 확대(쫄병 도트 0.98px). → 점 샘플링 + 확대 단계를 쫄병 도트 정수 px(약 0.71/1.42/2.13)에만, 위치 픽셀 맞춤. 쫄병과 도트 다른 몬스터는 새로 그리기 목록.
- 2 월드맵: AI/Pixel/WorldMapWide.png(2px 도트, 688x384 도트)를 1.395배 LANCZOS 로 늘려 흐림 → 640x360 도트(가운데 자르기 24,12)를 정확히 3배 = 1920x1080, Regions·Stages MapX·MapY 다시 계산, 점 샘플링. 시안 scratchpad wm_new.png.
- 9 베테랑 1.5배 키로 쫄병 도트에 새로 그림(시안 먼저), DrawSize 도 1.5배.
- (코드 넣음, 빌드 전) 5 Buildings.csv 병사 막사 6종 SpawnInterval x1.3 (병사 없는 4종은 그대로), Build 직후 SpawnTimer = 한 주기. 6 링 메뉴 HUD RingPlot·DrawPlotRing (Panel.cpp), Battle Sell·SellValue·Plot.Spent, Tuning SellRefund 0.6667, UILayout Ring*, Loc Ring.*. 10 DrawPickedRing (FxRing, UILayout PickRing*).
- 11 결과 창: 점수 '2.0만' → '20,000' 처럼 쉼표 숫자, '새 최고 기록!' 은 줄 바꿔 아래 줄.
- 12 버그: 대장(영웅) 나올 때 가운데서 나오다 갑자기 아래로 갔다가 앞으로 감 → 원인 찾아 고치기.
- 13 대장 아이콘(초상화)과 유닛 그림이 다름 → 초상화 대신 유닛 그림 그대로.
- 14 판 중 효과 3개 고르기에서 안 고르면 자동 선택, 자동으로 고른 것 연출 보여 주고 닫기.
- 15 영웅이 아군 무리에 갇힘 → 영웅은 아군을 뚫고 지나가게.
- (2026-12-12 밤 끝) 1~8·10~16 구현·빌드·커밋 완료 (088df9d 7afceaa fb46148 19e3e54). 남은 것: 9 베테랑 시안 승인 대기.
  9 → 바뀜: 도트 대신 매끈한 고해상도 베테랑으로 적용 끝. 원화 AI/Approved/Veteran1.png (밝기·채도 0.9), 걷기는 직접 그린 두 다리 번갈아(Wan 은 한 다리만 움직였다),
  공격은 Wan 2.2 (여백 둔 시작 그림), 숨쉬기·맞기·기절·시체(X 눈)는 변형. 작업 스크립트는 Saved/PixelTest/PixelUnits/VetSmooth/ (layout.py walk_legs.py vid_frames.py still_frames.py).
  게임: Big_Veteran.png (384 칸, BigRow 3), BigDot 1 = 매끈한 그림 → 점 샘플링·정수 px 맞춤 없이 보간 (FYJJUnitDef::IsSmoothArt). DrawSize 170 (그림이 칸의 59% 라 화면 키는 예전의 1.5배).
  부하: 벤치 6000마리 중 베테랑 약 300 → 유닛 그리기 CPU 1.40→1.50ms, 프레임 29.1→30.7ms.
  Units.png 를 통째로 다시 만들면 다른 유닛 줄이 바뀐다 (예전 손질이 남아 있다) → 베테랑 줄만 끼워 넣었다.
- 머리 위 체력 막대는 보스만 (영웅·진지·엘리트 막대 뺌, 사용자 지시).
- (2026-12-13) 애니 원칙(13_Art_Audio.md 2-1): 그림 AI 1장 + 코드 변형. 베테랑 공격 8·맞기 2·기절 4 를 anim_code.py 로 (칼 파츠·팔 선·칼끝 궤적 트레일·화난 눈썹·빙글 눈·별), Anims.csv Veteran 줄.
  공격 동작 길이 공통으로 느리게: AttackAnimShare 0.45→0.75→0.85, 최소 0.35 최대 1.3, 공격 간격 안으로 묶음 (첫 타 늦어짐은 밸런스 미측정).
- 쫄병 = 손그림 원화 A + 코드 변형 27장 (Tools/Art/AI/Frames/Grunt, 만든 스크립트 _src/Grunt/grunt_anim.py: 다리·몽둥이 팔 파츠).
  매끈한 작은 유닛 판 SmoothUnits.png (칸 256, 유닛 하나 = 한 줄, Units.csv SmoothRow). 작은 유닛 배치 하나에 섞어 그린다:
  셰이더 둘째 그림 SmoothTexture, 인스턴스 u0 + SmoothUVOffset(4) 이면 그 그림·보간. 시체·날아가는 몸·메뉴도 이 그림.
  쫄병 DrawSize 90 그대로(도트 줌 맞추기 DotPixels 가 쫄병 기준이라), FootX 0.583 FootY 0.959. 벤치 3000 유닛 그리기 1.45ms (전 1.50).
  Units.png 쫄병 줄은 예전 Wan 도트 그대로 (Anims.csv 새 배치와 안 맞음, 매끈한 그림이 없을 때만 쓰임).
- 유닛 아닌 그림을 도트 이전 손그림으로 복구 (사용자 지시): generate_art HANDDRAWN 목록은 AI/Pixel 도트판 대신 Approved 원본,
  건물·효과·UI 도트 처리 끔, 솥은 예전 손그림(USE_PIXEL_POT False, UILayout PotRim·PotUiSize 예전 값), 월드맵 MapX·MapY 예전 값.
  점 샘플링은 IsDotArt(Units.png·도트 큰 유닛)만, 효과·건물·UI·월드맵은 보간. 글꼴 갈무리 → 도현(한)·Lilita One(영).
  아직 도트인 유닛(궁수·방패병·영웅 등)은 그대로: 쫄병·베테랑처럼 하나씩 매끈한 그림으로.
- 문서 커밋은 모아서 (사용자 지시 17): Now.md 만 바뀌면 따로 커밋하지 말 것.

## 진행 중 (2026-12-12 저녁)
- (b) 템포: 보통 속도 실행에서 영웅 스킬 오류 없음, 느낌은 사용자 판단. (c) 주문 창 3칸 개편 커밋 0404f52 (상자 칸 유닛 FootX 가운데 맞춤, 체크 표시 오른쪽 위). (d) 병영·전투 궁수 아이콘은 새 궁수 맞음.
- 사용자: "아웃게임 영웅 이미지 다 깨져 있음". 게임 그리기는 정수 배율로 정상, 원인은 Units.png 영웅 작은 그림(큰 그림을 줄여 만든 것, 먹선 끊김). 대장 = 영웅 Hero(깃털 기사), 교체 대상.
- 영웅 새 그림 적용 69ff9d0: 대장 21·요리사 21·냄비 7·양념 7 (PixelUnits/hero_frames.py → Frames 384칸, 도트 2배, 발 y 358). Units.csv 영웅 DrawSize 216→270 (전장 키 그대로, 도트 = 쫄병). 영웅 창 DrawBoxUnit 은 큰 그림 사용. 검사기 도트 통과.
- 영웅 걷기·공격 애니 넷 다 적용 (wan_hero.py → anim_hero.py → hero_anim_apply.py). 투척꾼은 방패 빼고 폭탄 든 시안 11, 평타는 폭탄 투사체 (사거리 200·속도 420·Units.csv ProjectileSize 90·ProjectileSpin 2, 폭탄 그림 AI/Frames/Projectile/bomb.png = generate_art bomb()). Z 스킬 이름 폭탄 연발. 남은 선택: 스킬 Z·X 도 폭탄이 날아가게 (기획안 4단계, 보류).
- (이전) 영웅 넷 시안: Saved/PixelTest/PixelUnits/hero_drafts.png (hero_gen.py, 101도트 = 지금 전장 영웅 키를 쫄병 도트로 환산, tone_<시드>.png). 대장은 새 디자인(냄비 투구+붉은 깃털+식칼). 사용자 고르기 대기.
- 적용 방법(승인 뒤): 101도트는 Units.png 64도트 칸에 안 들어감 → 큰 그림 칸(384, BigDot 2)에 새 그림, DrawSize 216→270 (도트 = 쫄병 도트, 그림을 늘리는 게 아니라 새로 그린 도트 크기에 맞춘 것). UI 상자 칸은 큰 그림에서 그리게 코드 수정. 애니는 Wan 으로 다시.

## 진행 중 (2026-12-12 새벽)
- 솥 시안 21 적용 완료 (7a63197). Approved/Pot_body·Pot_lid.png, PotUiSize 128.
- 궁수 애니 시안 (Saved/PixelTest/PixelArcher: wan_walk_7·wan_attack_7 → walk_dot_*, attack_dot_*) 보여 줌, 움직임 작음. 사용자 질문: '궁수 왜 흐려 보이냐, 쫄병과 같냐' → 도트 크기는 같음(39 도트, 도트 2). 흐린 원인 후보: 외곽선 65%(쫄병 100%), AI 중간색 많음 → 1도트 먹선 + 24색 줄이기 정리 제안.
- 영웅 효과 시안(고춧가루 연기·뚜껑 원반) 2번씩 썼고 주문과 어긋남(폭발과 비슷, 냄비 전체를 그림) → 사용자 결정 대기.
- 궁수 흐림 질문 → 숫자상 쫄병과 동일(39도트·도트2·격자·먹선 100%), 다듬기는 사용자가 거절.
- 방패병 완료 (8dd80ac): 시안 7 톤 맞춤(PixelUnits/tone_match.py) + Wan 걷기·공격 (wan_unit.py, anim_snap.py), Frames/Shield. 사용자: 맘엔 별로지만 넣음.
- 애니 수주 진행 중: 궁수 애니 시안(승인 전) → 망치꾼부터 리그 13종·코드 그림 4종 차례로 Wan 영상 (Saved/PixelTest/PixelUnits/<이름>/wan_unit.py).

## 지금 (2026-12-12 밤 늦게)
- 화면 숫자 검사기(audit_ui) 폐기·코드 삭제. 대신 유닛 그림 검사기 Tools/Check/check_sprites.py (CLAUDE.md 참고).
- 사용자가 멋대로 키운 유닛 크기에 크게 화냄 → 되돌림. 크기는 숫자로 맞추지 말고 그 크기로 새로 그린다.
- 궁수: 무료 HF FLUX.2 klein 으로 쫄병 도트를 참조해 새로 그림 (Saved/PixelTest/PixelArcher, 시안 7 적용). 쫄병과 같은 도트·키. 움직임은 한 칸 들썩임만, 병영 아이콘은 옛 궁수.
- 검사기 결과: 쫄병·궁수만 통과, 나머지 24종은 전장 도트 크기가 쫄병과 달라 탈락 (영웅은 도트가 잘고, 정예·해골·진지는 굵다). 하나씩 새로 그려야 한다.
- 유료 도트 생성기(Retro Diffusion 20장·PixelLab 40장 무료 체험)는 사용자가 가입·키(RETRODIFFUSION_API_KEY, PIXELLAB_API_KEY)를 넣어야 시험 가능. PixelLab 은 MiniMax H3 기반 모델 사용 지역 확인 전 권하지 말 것.
- 요리 창 3칸 개편 완료. 영웅 돌격·스킬 템포 느리게 (Tuning HeroCharge*, Skills.csv 영웅 Windup·HitInterval·Recover ×1.3~1.4). 게임에서 느낌은 아직 사용자 확인 전.
- check_sprites 확장: 솥·뚜껑(화면 도트 2.19px, 정수 아님)·병영 건물(전장 도트 쫄병 1.33배)·UI·효과·바닥·월드맵 격자, --anim 애니 수준 (궁수 애니 없음 탈락, 리그·코드 그림 유닛 경고).
- 영웅 애니 문제 원인: 영웅 넷의 평타 광역·돌격·스킬이 모두 칼 영웅 '붓 초승달 베기'(EYJJEffectKind::Slash, YJJHorde Slashes)를 같이 씀. 영웅별 효과로 나누는 기획안을 보여 주고 승인 기다림 (새 효과 그림은 시안 먼저).
- 다음: 영웅 효과 승인 → 궁수 애니(쫄병처럼 Wan 영상) → 탈락 그림 새로 그리기(솥·건물 포함, 시안 먼저) → 주문·영웅·병영 창 빈 공간 → 월드맵 배경.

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
