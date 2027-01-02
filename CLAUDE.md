# YJJWave 작업 안내 (Claude 용)

compact 뒤에도 그대로 다시 읽히는 파일이다. 잃으면 안 되는 규칙만 둔다. 진행 상황은 `Docs/Now.md`.

## 말
- 사용자에게 보이는 모든 문장은 **한국어**. 진행 알림·요약·버튼·계획 항목까지. 영어 문장 금지.
- 시킨 일은 구현 전에 기획안부터 보여 주고 허락받는다. 조사·측정은 허락 전에 해도 된다.

## 빌드·실행
- 빌드: `powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Build.ps1` (check_ui 정적 검사 포함, 지금 기준 "깨짐 0").
  우리 모듈만 빌드한다 (약 40초). 엔진까지 통째로는 `-Full`.
- 실행은 **기다리지 않는 방식이 기본**이다. `powershell -NoProfile -ExecutionPolicy Bypass -File Tools/RunGame.ps1` 에:
  - 규칙·밸런스·튕김: `-NoDraw -Fresh -Time 1500 -ShotInterval 0 -Tag _이름` (화면 없음, 세 스테이지 약 1분, `-Tag` 를 달리하면 여럿을 동시에).
  - 화면: `-Fast -Stage 3 -Time 60 -ShotInterval 5` (사진 `Saved/Screenshots/Play_*.png`). 한 번에 하나만.
  - 성능(fps): `-Bench N` 만. `-Fast`·`-NoDraw` 의 fps 는 뜻이 없다. 벤치는 혼자 돌리고, 사용자가 다른 게임을 켜 두었으면 숫자를 믿지 않는다.
  - 특정 상황: `-Exec "yjj.TestBreach 24, yjj.TestUnit 19, yjj.TestWallHP 3000"` (성 앞에 적, 유닛 번호, 성 체력). 에이스는 `yjj.TestAce 0.3` (나올 확률). 표 파일을 바꿔치기하지 않는다. 같은 판을 다시 보려면 `-Seed N`.
  - **창을 띄우지 않는다** (사용자가 게임 중일 때가 많다). 기본이 화면 밖 그리기라 사진은 그대로 남는다. 꼭 창이 필요하면 `-Show` (보조 모니터). `-log` 를 붙이면 검은 창이 뜨니 쓰지 않는다.
  - 기록 `Saved/Logs/RunGame이름.log`. 저장은 늘 사본으로 돌아서 백업·복구가 필요 없다.
- 엔진은 다른 YJJ 프로젝트와 공유한다. YJJWave 에디터가 열려 있으면 빌드하지 말고, 사용자 에디터를 묻지 않고 닫지 않는다.
- 회귀 검사: `powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Check/regress.ps1 [-NoBuild] [-NoBench]` (약 3분, 빌드 → 화면 없는 봇 판 셋 동시에 → 벤치 → 한 줄 판정, 기록 `Saved/Regress/History.csv`). 큰 변경 뒤·커밋 묶음 전에. 버그는 `Docs/QA/Bugs.md`.
- 검증은 바뀐 부분만 짧게. 큰 변경 뒤 실제 실행 1회. UI는 check_ui 먼저.
- 실제 화면 숫자 검사기(audit_ui)는 사용자가 쓸모없다며 폐기시킴 (2026-12-12). 그림이 어울리는지는 사용자/Gemini 가 본다.
- 유닛 그림 검사 `Tools/Check/check_sprites.py`: 그림을 넣기 전에 돌린다. 기준은 쫄병. `--draft 시안.png` (1px=도트 하나) 로 넣기 전 시안도.
  - 탈락(전장 도트 크기가 쫄병과 다름·믹셀·반투명·자홍 배경 남음)이면 넣지 않는다. 크기 숫자(DrawSize·Dot)를 바꿔 맞추지 말고 그 크기로 새로 그린다.
  - 시안은 자홍(#FF00FF) 배경으로 생성 (흰 배경은 흰 몸과 남은 배경을 가를 수 없다 — 옛 궁수 흰 활).
  - Saved/SpriteCheck/preview.png = 전장 바닥 위 쫄병 옆 실제 크기. 사용자에게 보여 주고 판단받는다.
- `Tools/Data/gen_tables.py` 는 표와 어긋나 있다. **돌리지 말 것.** 표(CSV)는 직접 고친다.
- check_ui 는 게임 함수를 지문으로 따라 한다. 따라 한 함수를 고치면 `--accept`.

## C++ 규칙
- .cpp 에 namespace·변수·함수·구조체·템플릿 선언 금지. 선언은 헤더에만.
- 상수는 CSV 표(Tuning.csv·UILayout.csv 등)나 이름 붙은 헤더 상수(Twice, Half…). 맨 숫자 금지.
- 화면 글자는 `Localization.csv`. 코드에 글자 금지.
- 접두사는 YJJ.

## 커밋
- master 에 바로. 커밋·푸시는 묻지 않고 한다. 강제 푸시 금지.
- 제목: `[UI]·[아트]·[사운드]·[콘텐츠]·[문서]·[시스템]·[최적화]·[도구]·[정리]` + 짧은 사람 말. 본문은 "- …" 줄 몇 개. 괄호·내부 용어 금지.
- **기능별로 묶는다.** 너무 잘게 쪼개지 말고, 다른 기능끼리 섞지도 않는다.
- 끝줄: `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`

## 그림
- 시안부터 보여 주고 허락받은 뒤 적용한다. 어울림 판단은 사용자나 Gemini 가 한다. 생성 시도는 2번까지.
- 애니메이션은 `Docs/Specs/13_Art_Audio.md` 2-1 원칙대로: 그림은 AI 1장(파츠), 움직임은 코드 변형, 공격 3단계·이징·히트스톱·이펙트 교체.
- 도트 그림은 정수배로만 키운다. 1.8배 같은 확대는 도트가 깨지므로 다시 그려야 한다.
- 확인용 녹화·스크린샷·시안은 쓰고 나서 지운다.

## 비밀
- HF_TOKEN 은 출력·커밋 금지. 사용자 이메일 비공개. 약관 동의·로그인·결제 금지.

## compact 뒤
- 먼저 `Docs/Now.md` 를 읽는다. 무엇을 남기고 무엇을 다시 볼지는 이전 대화 요약과 문서를 보고 스스로 판단한다. 옛 대화 기록 검색은 Now.md 와 문서로 모자랄 때만.
- 큰 단계가 끝날 때마다 Now.md 를 고친다.

## 문서
- 설계 `Docs/Design.md`, 사양 `Docs/Specs/`, 기획안 `Docs/Plans/` (지금 줄기: `TugOfWar.md`, `CombatOverhaul.md`).
- 밸런스 모델 `Tools/Check/tug_model.py`, 정적 밸런스 `Tools/Check/balance.py`.
