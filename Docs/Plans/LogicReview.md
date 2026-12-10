# 로직 검토 (2026-12-11)

읽기만 하고 고치지 않았다. 코드와 CSV 데이터로 확인된 것만 적었다. 아직 커밋하지 않은 투석기 작업(ThrowSoup·SoupFall·DamageArea MaxHits·Buildings.csv Throw* 열)도 포함했다.
치명은 찾지 못했다. 경로는 `Source/YJJWave/` 기준이다.

| 심각도 | 파일:줄 | 문제 | 재현 상황 | 고칠 방법 |
|---|---|---|---|---|
| 중요 | Sim/YJJHorde.cpp:208-278 (Reorder). 피해 지점: Sim/YJJBattle.cpp:1411·1420·1437·1451 (TickEffects), 1292 (ThrowSoup CountNear), 602-611 (HeroSkillFits), TickHeroAI | Reorder는 슬롯 배열 전체를 섞고 내부 참조도 바꾼다. 그런데 `Grids[].Items`에는 옛 슬롯 번호가 그대로 남는다. 격자는 다음 Step 처음에야 다시 만든다. 그 사이에 도는 PostStep/PreStep은 엉뚱한 유닛을 본다. 대상은 DamageArea(메테오·화상·국자·국물 투척)와 CountNear(투석기 겨냥·영웅 AI)다. DamageArea는 `Team[Other]`를 확인하지 않아서 아군이 맞을 수도 있다. | Reorder는 ReorderTicks=30 스텝마다, 대략 1초에 한 번 돈다. 그 프레임에 떨어지는 메테오·국물이나 지속 화상은 대부분 빗나간다. 가끔 엉뚱한 적이나 아군 병사가 맞는다. 투석기는 사람이 적은 곳을 노리게 된다. | Reorder 끝에서 Items를 새 번호로 바꾼다(`Items[i] = Remap[Items[i]]`). 아니면 BuildGrids를 한 번 더 부른다. 보험으로 DamageArea·CountNear에서도 `Team[Other]`를 확인한다. |
| 중요 | Sim/YJJBattle.h:120 (HeroPos). 호출: UI/YJJWaveHUD_Pot.cpp:223 (SelectedSlot ← DrawUnitInfo, 매 프레임), Pot.cpp:214 | `Horde.Hero() != INDEX_NONE ? Horde.Pos[Horde.Hero()] : …` 는 HeroSlot을 두 번 읽는다. 게다가 시뮬 작업자를 기다리지 않는 `Battle()` 경로에서 읽는다. 그 사이 작업자 스레드가 HeroSlot을 INDEX_NONE으로 바꾸거나(CollectDead) 새 번호로 옮길 수 있다(Reorder). | 영웅이 죽는 순간이나 Reorder 스텝과 HUD 그리기가 겹치면 `Pos[-1]`을 읽는다. 그러면 범위 밖 읽기나 check 실패로 튕긴다. 겹치지 않아도 위치가 엉뚱하게 나온다. | HUD는 View 복사본에서 영웅 위치를 읽는다. 영웅 슬롯을 CopyTo 때 View에 넣어 두면 된다. 같은 종류의 경합: UI/YJJWaveHUD_UI.cpp:1242 `Horde.FrontX`도 기다리지 않고 읽으니 View.Front를 쓴다. |
| 사소 | Sim/YJJHorde.cpp:839-846 (DamageArea MaxHits) | 같은 PostStep 안에서 앞 효과로 HP가 0 이하가 된 유닛은 아직 Alive=1이다(CollectDead 전). MaxHits는 이 유닛까지 세서 상한을 깎아 먹고 또 때린다. 상한에 걸릴 때는 가까운 순이 아니라 격자 순서(왼쪽 위부터)로 잘린다. | 국물 투척이 메테오나 화상 자리와 겹치면 시체에 MaxHits가 쓰인다. 살아 있는 적은 덜 맞는다. 큰 무리에서는 중심이 아니라 한쪽 귀퉁이만 맞는다. | 세기 전에 `HP <= 0`이면 건너뛴다. 필요하면 후보를 모아 거리순으로 정렬한 뒤 MaxHits만큼만 때린다. |
| 사소 | Sim/YJJHorde.cpp:24-103 (Horde::Reset), Sim/YJJBattle.cpp Reset | Horde::Reset이 비우지 않는 것: ChargeLeft·ChargeDir, 한 스텝짜리 목록(HitSparks·BigHits·Slashes), HitCount·ShotCount. Battle::Reset도 ChargeCooldown·bChargeQueued·HitStopLeft를 되돌리지 않는다. bGameOver면 PostStep이 일찍 빠져나와서 이 값들이 남는다. | 돌진 중이나 돌진 예약 중에 판이 끝나고 다음 판(또는 재도전)을 시작하는 경우다. 시작하자마자 영웅이 돌진하거나, 쿨타임이 남은 채로 시작한다. 첫 프레임에 지난 판의 불꽃·숫자가 한 번 보인다. | 두 Reset에서 위 필드를 모두 기본값으로 돌린다. |
| 사소 | Sim/YJJHorde.cpp:1141·1176 (TickSkills) | `FYJJSkillCaster& Caster` 참조를 쥔 채로 DamageArea → Hit → Promote를 부른다. Promote는 Casters 배열을 바꾼다(RemoveAll·AddCaster). 그러면 참조가 끊기거나 번호가 밀린다. | 지금은 터지지 않는다. 스킬을 가진 유닛 중 PromoteTo가 있는 유닛이 없기 때문이다(General은 스킬 없음, GruntHero는 PromoteTo 없음). Units.csv에 둘을 같이 주면 바로 메모리 오류가 난다. | 진급을 목록에 모아 두고 루프가 끝난 뒤 처리한다. 아니면 루프 안에서 매번 번호로 다시 집는다. |
| 사소 | Sim/YJJHorde.cpp:740-748 (Promote) | 새 반경이 작아져도 BigUnits에서 빼지 않는다. 새 유닛의 `Skill == INDEX_NONE`이면 옛 Caster가 남아서 옛 스킬을 계속 쓴다. | 지금 데이터에는 없다. 큰 유닛을 작은 유닛으로 진급시키거나 스킬 있는 유닛을 스킬 없는 유닛으로 진급시킬 때 생긴다. | Promote에서 반경을 다시 따져 BigUnits를 고친다. 옛 Caster는 늘 지우고, 새 스킬이 있을 때만 넣는다. |
| 사소 | Meta/YJJWaveSave.cpp:133 | Signature가 비어 있으면 "예전 저장"으로 보고 통과시킨다. 그래서 저장 파일을 고친 뒤 서명 칸만 비우면 검사를 건너뛴다. | 저장 JSON에서 금화·별을 고치고 Signature를 ""로 바꾸면 그대로 불러온다. 랭킹 점수도 마찬가지다. | 저장에 버전 칸을 넣는다. 지금 버전인데 서명이 비었으면 거절한다. |
| 사소 | Meta/YJJMeta.cpp:227-230 (ApplyLoot Barracks) | 새 병영을 열 때 ToggleLoadout을 부른다. Progress.Loadout이 비어 있으면(대체 모드) 대체 목록에 새 건물이 이미 들어 있어서, 토글이 오히려 그 건물을 빼 버린다. | 지금은 열린 건물 4개 = 출전 칸 4개라 드러나지 않는다. 출전 칸보다 적게 연 상태에서 병영 전리품을 얻으면 새 건물이 출전에서 빠진다. | 명시 목록을 만든 뒤 AddUnique로 넣는다. 토글은 쓰지 않는다. |
| 사소 | UI/YJJWaveHUD_UI.cpp:1181-1185 (HandleKey) | 9초짜리 재정비 카드 고르기가 떠 있으면(전투는 계속 돈다) 모든 키를 가로챈다. 일시정지·ESC·F1~F3·E·Q가 다 막힌다. 아무 키나 누르면 PickSeasoning(INDEX_NONE)이 불려 국자 연출을 건너뛴다. | 재정비 중 F1으로 메테오를 쓰거나 ESC로 멈추려 하면 안 되고, 카드 연출만 넘어간다. | BuildingIndex != INDEX_NONE일 때(진짜 고르기 단계)만 키를 돌린다. 나머지 키는 평소대로 둔다. |
| 사소 | UI/YJJWaveHUD.cpp:485 `Buttons.Reset()`. 피해 지점: UI/YJJWaveHUD_Menu.cpp:51-56 (DrawMenuButton), Menu.cpp:304 (지도 버튼), Menu.cpp:367 (DrawBookTile), UI/YJJWaveHUD_UI.cpp:1413 (카드), UI/YJJWaveHUD_Meta.cpp:250·257 (랭킹 스테이지 줄), UI/YJJWaveHUD_World.cpp:23 (HoverPlot의 IsMouseOverUI) | 버튼 목록은 매 프레임 처음에 비운다. 그런데 마우스 올림 검사는 그 버튼을 AddButton하기 전에 한다. 그래서 자기 자신을 못 찾고 hover 강조가 늘 꺼져 있다. World.cpp:23은 전투 UI 버튼이 하나도 들어오기 전에 IsMouseOverUI를 부른다. 그래서 왼쪽 패널 폭 검사만 먹힌다. 클릭은 지난 프레임 목록을 쓰니 정상이다. | 타이틀·지도·도감·랭킹 버튼과 카드에 마우스를 올려도 밝아지지 않는다. 전투 중 오른쪽·위쪽 UI나 팝업 아래에 건물 칸이 있으면 그 칸 툴팁이 UI 위로 겹쳐 뜬다. | 지난 프레임 버튼 목록(PrevButtons)으로 hover를 판정한다. 아니면 AddButton을 먼저 하고 그린다. HoverPlot은 UI를 다 그린 뒤 계산하거나 지난 프레임 목록으로 판정한다. |
| 사소 | UI/YJJWaveHUD_Meta.cpp:303, 234-238, Meta.cpp:338 | 저장된 기록보다 RankSize를 줄이면 남는 Entries가 판 밖으로 넘쳐 그려진다. BookView를 여러 창이 같이 써서, 랭킹 창이 잠긴 스테이지로 열릴 수 있다. UTC 차이를 시계 두 번 호출로 구해서 경계 순간에 1초 어긋날 수 있다(무시해도 됨). | Tuning RankSize를 10→5로 바꾸고 기존 저장으로 랭킹을 연다. 또는 영웅 창에서 4번째를 본 뒤 랭킹을 연다. | 그릴 때 `Min(Entries.Num(), RankSize)`로 자른다. 랭킹 창을 열 때 열린 스테이지로 BookView를 맞춘다. UtcNow 한 번으로 둘 다 구한다. |
| 사소 | Data/YJJGameData.cpp:647 근처 (LoadBuildings) | 새 Throw* 열(ThrowCap·ThrowRadius·투척 주기 등)을 검사하지 않는다. 0이나 음수여도 그대로 들어간다. 건물 칸 툴팁과 병영 도감의 피해 숫자에는 카드·시너지 보너스가 빠져 있다(보이는 숫자만 틀림). | Buildings.csv에서 ThrowRadius를 0으로 두면 국물이 아무도 못 맞힌다. ThrowCap이 0이면 MaxHits 0이 되어 아무도 안 맞는다. 둘 다 오류 메시지가 없다. | 투석기 행이면 Throw 값이 0보다 큰지 확인하고 Problem()으로 알린다. 표시 피해는 Battle 쪽 실제 배율 함수로 계산한다. |

## 확인했는데 문제 없던 것

- 저장 서명 형식, RollLoot, 예전 저장의 IsTrophyTaken, 랭킹 점수 계산과 Submit 넣기·자르기
- Multishot RebuildSpecials: 카드에 Multishot 효과가 없어서 해당 없음
- ExtraShot 대상: Hero 대상 ExtraShot이 데이터에 없음
- 주문 Fx 누적: SpellStats가 1..Level 행의 Fx를 모두 모으므로 메테오 Lv4 화상은 의도대로 동작함
- TickEffects를 뒤에서부터 돌며 넣고 빼기, CollectRewards의 CampSpots 지우기
- 입력에서 바꾸는 쪽은 모두 EditBattle(작업자를 기다림)을 거침
