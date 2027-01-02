#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "YJJDataRows.generated.h"

/*
 * CSV 한 줄 = 아래 USTRUCT 하나. 첫 열(Name)이 행 이름, 나머지 열은 변수 이름과 같다.
 * 읽어서 게임용 구조체(Sim/YJJWaveTypes.h)로 푸는 일은 FYJJGameDatabase 가 한다.
 */

/** Tuning.csv, UILayout.csv: 이름 = 값 */
USTRUCT()
struct FYJJNameValueRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() float Value = 0.f;
	UPROPERTY() FString Note;
};

/** Looks.csv: 능력은 같고 그림만 다른 유닛 모습. 동작 칸 배치는 본래 유닛과 같다 */
USTRUCT()
struct FYJJLookRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Unit;
	/** 이 유닛이 이 모습으로 나올 비율 (0~1). 남는 몫은 본래 모습 */
	UPROPERTY() float Share = 0.f;
	/** 큰 그림판(본래 유닛의 Big_이름.png)에서 첫 칸 */
	UPROPERTY() int32 First = 0;
	/** SmoothUnits.png 첫 줄 (작은 유닛). -1 = 본래 유닛 줄 */
	UPROPERTY() int32 SmoothRow = -1;
	/** 아래는 Units.csv 같은 이름 열과 뜻이 같다 */
	UPROPERTY() float ArtScale = 0.f;
	UPROPERTY() float ShadowW = 0.f;
	UPROPERTY() float FootX = 0.f;
	UPROPERTY() float FootY = 0.f;
	UPROPERTY() float Stride = 0.f;
	UPROPERTY() FString Note;
};

/** Anims.csv: 유닛 하나의 동작 하나가 그림 줄에서 차지하는 칸 (없는 동작은 UILayout Anim* 기본) */
USTRUCT()
struct FYJJAnimRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Unit;
	/** Walk, Attack, Hit, Dazed, Corpse, Idle, Death (쓰러지는 동작, 없으면 맞은 그림이 돌며 날아간다) */
	UPROPERTY() FString Action;
	UPROPERTY() int32 First = 0;
	UPROPERTY() int32 Frames = 0;
	/** 칸마다 보이는 시간 비율 (빈칸으로 나눔, 칸 수만큼). 비면 칸마다 같게 */
	UPROPERTY() FString Hold;
	/** 초당 박자 (동작 길이 = Hold 합 ÷ 이 값). 0 = 동작마다 정한 기본 빠르기. 걷기·공격은 걸음·공격 시간에 맞춰 넘기므로 안 쓴다 */
	UPROPERTY() float Fps = 0.f;
	UPROPERTY() FString Note;
};

/** Units.csv */
USTRUCT()
struct FYJJUnitRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Team;
	UPROPERTY() FString NameKey;
	UPROPERTY() float HP = 0.f;
	UPROPERTY() float Damage = 0.f;
	UPROPERTY() float AttackInterval = 0.f;
	UPROPERTY() float Range = 0.f;
	UPROPERTY() float Sight = 0.f;
	UPROPERTY() float Speed = 0.f;
	UPROPERTY() float Radius = 0.f;
	/** 같은 유닛끼리 서는 간격 (월드, 몸통 그림 너비보다 조금 넓게). 0 = 반지름 × 2 × SeparationScale. 다른 유닛과는 두 간격의 절반씩 더한다 */
	UPROPERTY() float Space = 0.f;
	UPROPERTY() float Mass = 0.f;
	UPROPERTY() float Splash = 0.f;
	UPROPERTY() float Impact = 0.f;
	UPROPERTY() float ProjectileSpeed = 0.f;
	UPROPERTY() int32 ProjectileFrame = 0;
	/** 투사체 그림 크기 (월드, 0 = UILayout ProjectileSize) */
	UPROPERTY() float ProjectileSize = 0.f;
	/** 투사체가 날며 도는 빠르기 (초당 바퀴, 0 = 나는 방향으로 기울기) */
	UPROPERTY() float ProjectileSpin = 0.f;
	UPROPERTY() int32 Bounty = 0;
	UPROPERTY() float Souls = 0.f;
	UPROPERTY() int32 AtlasRow = 0;
	UPROPERTY() float DrawSize = 0.f;
	UPROPERTY() int32 Boss = 0;
	UPROPERTY() int32 Hero = 0;
	UPROPERTY() FString RaiseUnit;
	UPROPERTY() int32 BigRow = -1;
	/** 큰 유닛 그림(Big_이름.png) 칸 크기: 최대 확대에서 화면 크기에 맞춘다 */
	UPROPERTY() float BigCell = 0.f;
	/** 큰 유닛 논리 칸 하나의 중간 프레임 수 */
	UPROPERTY() int32 BigSub = 1;
	/** 그림자 너비 (그림 크기 비율, 발 폭에 맞춘다. 0 = UILayout 기본) */
	UPROPERTY() float ShadowW = 0.f;
	/** 그림 칸에서 발 가운데 가로 위치 (0~1, 오른쪽 보는 그림 기준. 0 = 가운데 0.5). 그림을 옮겨 발이 유닛 자리·그림자에 오게 한다 */
	UPROPERTY() float FootX = 0.f;
	/** 영웅·보스 큰 휘두르기 효과: Fx 첫 프레임 (0 = 붓 초승달), 색 (비면 흰색 = 그림 그대로) */
	UPROPERTY() int32 SwingFx = 0;
	UPROPERTY() FString SwingTint;
	/** 그림 칸에서 발(밑동)이 닿는 세로 위치 (위=0 아래=1. 0 = UILayout FootAnchor). 건물처럼 밑동이 칸 바닥보다 위면 그림을 내려 그림자에 붙인다 */
	UPROPERTY() float FootY = 0.f;
	/** 매끈한 작은 유닛 그림 SmoothUnits.png 줄 (-1 = 없음, Units.png 도트 그림). 있으면 그림 칸·발 위치(DrawSize·FootX·FootY)는 이 그림 기준 */
	UPROPERTY() int32 SmoothRow = -1;
	/** 그림 칸 배율: 그림 칸 = DrawSize x 이 값 (0 = 1). 휘두르는 무기가 칸 밖으로 나가는 유닛은 칸만 키운다 (몸 크기·체력바·걸음은 DrawSize 그대로) */
	UPROPERTY() float ArtScale = 0.f;
	/** 걸음 한 바퀴에 가는 거리 (월드, 발이 미끄러지지 않게 그림 보폭과 맞춘다). 0 = 그림 크기로 정한다 */
	UPROPERTY() float Stride = 0.f;
	/** 그림 도트 한 칸 (Units.png 작은 그림, Big_이름.png 큰 그림). Tools/Art/generate_art.py 가 이 값으로 도트를 찍는다 */
	UPROPERTY() int32 Dot = 0;
	/** 큰 그림 도트 1 = 매끈한 고해상도 그림 (도트를 안 찍고 게임도 부드럽게 그린다) */
	UPROPERTY() int32 BigDot = 0;
	UPROPERTY() FString PromoteTo;
	UPROPERTY() int32 PromoteKills = 0;
	UPROPERTY() float Bones = 0.f;
	/** 1이면 길목 지형(Stages.csv Blockers)을 지나간다 (영웅·보스급) */
	UPROPERTY() int32 PassTerrain = 0;
	/** 1이면 적 진지: 움직이지 않고, 다 부수면 이긴다 (적은 살아 있는 진지에서 나온다) */
	UPROPERTY() int32 Camp = 0;
	/** 상성 꼬리표 (Counters.csv). 비면 상성 없음 */
	UPROPERTY() FString Tag;
	/** 등급: 비움(보통) / Elite / MiniBoss / Boss */
	UPROPERTY() FString Rank;
	/** 종족 (Races.csv, 비면 없음)과 이 유닛이 잡는 종족 (그 종족에게 더 아프고 메즈를 건다) */
	UPROPERTY() FString Race;
	UPROPERTY() FString Bane;
	/** 1이면 돌격 엘리트: 아군을 무시하고 성으로 내달리며 충격파로 쓸어 버린다 */
	UPROPERTY() int32 Charger = 0;
	/** 그림에 곱하는 색 (비면 그림 그대로) */
	UPROPERTY() FString Tint;
};

/** Races.csv: 종족과 그 종족을 잡는 병사가 거는 메즈 */
USTRUCT()
struct FYJJRaceRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString NameKey;
	UPROPERTY() FString Color;
	/** Retreat / Stun / Slow / Weep */
	UPROPERTY() FString Mez;
	UPROPERTY() float Damage = 1.f;
	UPROPERTY() float Chance = 0.f;
	UPROPERTY() float Time = 0.f;
	UPROPERTY() float BossTime = 0.f;
	UPROPERTY() float Power = 0.f;
	UPROPERTY() int32 Icon = 0;
	UPROPERTY() FString Note;
};

/** Buildings.csv */
USTRUCT()
struct FYJJBuildingRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() int32 Order = 0;
	UPROPERTY() FString NameKey;
	UPROPERTY() FString DescKey;
	UPROPERTY() FString Unit;
	UPROPERTY() int32 Cost = 0;
	UPROPERTY() float BuildCostGrowth = 0.f;
	UPROPERTY() int32 UpgradeCost = 0;
	UPROPERTY() float UpgradeCostGrowth = 0.f;
	UPROPERTY() float SpawnInterval = 0.f;
	UPROPERTY() int32 SpawnCount = 0;
	UPROPERTY() float CountPerLevel = 0.f;
	UPROPERTY() float IntervalScalePerLevel = 0.f;
	UPROPERTY() float StatPerLevel = 0.f;
	UPROPERTY() int32 AtlasCol = 0;
	UPROPERTY() int32 IconCol = 0;
	UPROPERTY() float BotWeight = 0.f;
	UPROPERTY() int32 BuyCost = 0;
	/** 병사 대신 내는 것: Gold / Bones / 빈칸 */
	UPROPERTY() FString Yield;
	UPROPERTY() float YieldAmount = 0.f;
	/** 1 = 전리품으로 열어야 쓸 수 있다 */
	UPROPERTY() int32 Unlock = 0;
	/** 병사 대신 생산 주기마다 적이 가장 빽빽한 곳에 국물을 던진다 (0 = 안 던짐). 한 번 피해 */
	UPROPERTY() float ThrowDamage = 0.f;
	/** 터지는 반지름 (월드) */
	UPROPERTY() float ThrowRadius = 0.f;
	/** 진지에서 오른쪽으로 닿는 거리 (월드) */
	UPROPERTY() float ThrowRange = 0.f;
	/** 한 번에 맞히는 최대 마리 */
	UPROPERTY() int32 ThrowCap = 0;
	/** 맞은 자리 화상: 초당 피해 = 한 번 피해 × 이 비율 */
	UPROPERTY() float ThrowBurn = 0.f;
	/** 화상 시간 (초) */
	UPROPERTY() float ThrowBurnTime = 0.f;
};

/** Stages.csv */
USTRUCT()
struct FYJJStageRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() int32 Order = 0;
	UPROPERTY() FString NameKey;
	UPROPERTY() float HPScale = 1.f;
	UPROPERTY() FString Region;
	UPROPERTY() float MapX = 0.f;
	UPROPERTY() float MapY = 0.f;
	UPROPERTY() FString Ground;
	UPROPERTY() float WallHP = 0.f;
	/** 처음부터 지어져 있는 병영 (빈칸으로 여럿) */
	UPROPERTY() FString StartBuild;
	/** 적 방어선·진지: "유닛@x/y*체력배율" 빈칸으로 여럿 (전장 비율, *배율은 생략 가능). 길(y)마다 x 순서로 1겹, 2겹, … 마지막이 진지 */
	UPROPERTY() FString Camps;
	/** 길목 지형: "x/y/반너비/반높이" 빈칸으로 여럿 (전장 비율 타원). PassTerrain 유닛만 지나간다 */
	UPROPERTY() FString Blockers;
	/** 미니 보스 유닛과 몇 웨이브마다 나오는지 (비우면 없음) */
	UPROPERTY() FString MiniBoss;
	UPROPERTY() int32 MiniBossEvery = 0;
	/** 전장에 한꺼번에 있을 수 있는 보통 적 수 (엘리트·보스는 빼고 센다, 0 = 끝없음) */
	UPROPERTY() int32 EnemyCap = 0;
	/** 병영에서 나와 있을 수 있는 아군 수 (꽉 차면 병영이 쉰다, 0 = 끝없음) */
	UPROPERTY() int32 AllyCap = 0;
	UPROPERTY() FString Note;
	/** 돌격 엘리트: 번갈아 나오는 유닛(빈칸으로 여럿), 처음 나오는 시간, 그 뒤 간격 (초) */
	UPROPERTY() FString Chargers;
	UPROPERTY() float ChargerFirst = 0.f;
	UPROPERTY() float ChargerEvery = 0.f;
};

/** Regions.csv: 월드맵 지역 */
USTRUCT()
struct FYJJRegionRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() int32 Order = 0;
	UPROPERTY() FString NameKey;
	UPROPERTY() float MapX = 0.f;
	UPROPERTY() float MapY = 0.f;
	UPROPERTY() int32 Open = 0;
	UPROPERTY() FString Color;
	UPROPERTY() FString Note;
};

/** Cutscenes.csv: 스테이지 시작 컷씬 한 줄 */
USTRUCT()
struct FYJJCutsceneRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Stage;
	UPROPERTY() int32 Order = 0;
	UPROPERTY() FString Speaker;
	UPROPERTY() FString TextKey;
	UPROPERTY() float Duration = 0.f;
	UPROPERTY() float CamX = 0.f;
	UPROPERTY() float CamY = 0.f;
	UPROPERTY() float Zoom = 0.f;
	/** Sounds.csv 이름 (비우면 Voice_<Speaker> 웅얼웅얼) */
	UPROPERTY() FString Voice;
};

/** Waves.csv (행 이름은 아무거나 겹치지 않게: M1_Skeleton …) */
USTRUCT()
struct FYJJWaveRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Stage;
	UPROPERTY() int32 Wave = 0;
	/** 나오는 길: Top / Mid / Bot / All */
	UPROPERTY() FString Lane;
	UPROPERTY() FString Unit;
	UPROPERTY() float Rate = 0.f;
	UPROPERTY() int32 Burst = 0;
};

/** 효과 열 (Perks.csv·Cards.csv 공통): 능력치 2개 + 특수 효과 1개 */
USTRUCT()
struct FYJJEffectRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Stat;
	UPROPERTY() FString Target;
	UPROPERTY() float Value = 0.f;
	UPROPERTY() FString Stat2;
	UPROPERTY() FString Target2;
	UPROPERTY() float Value2 = 0.f;
	UPROPERTY() FString Special;
	UPROPERTY() FString SpecialTarget;
	UPROPERTY() float SpecialA = 0.f;
	UPROPERTY() float SpecialB = 0.f;
	UPROPERTY() FString NameKey;
};

/** Perks.csv (Tools/Data/gen_perks.py 가 만든다) */
USTRUCT()
struct FYJJPerkRow : public FYJJEffectRow
{
	GENERATED_BODY()

	UPROPERTY() FString Kind;
	UPROPERTY() float X = 0.f;
	UPROPERTY() float Y = 0.f;
	UPROPERTY() FString Links;
	/** 주문 별(Kind=Spell)이 올리는 주문 이름 */
	UPROPERTY() FString Spell;
	/** 중간 별 효과 그림 (UI.png 칸, -1 없음) */
	UPROPERTY() int32 Icon = -1;
};

/** Skills.csv: 영웅·보스 큰 범위 스킬 (유닛 하나에 하나) */
USTRUCT()
struct FYJJSkillRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Unit;
	/** 1 = 궁극기 (영웅 1분에 한 번): 맞는 순간만 히트스톱·싹쓸이 느린 화면 */
	UPROPERTY() int32 Ultimate = 0;
	UPROPERTY() FString NameKey;
	/** 고르기 카드 설명 (영웅 후보만) */
	UPROPERTY() FString DescKey;
	/** 고르기 카드 그림 (UI.png 칸, -1 없음) */
	UPROPERTY() int32 Icon = -1;
	/** Manual(플레이어가 누른다) / Auto(둘레에 상대가 AutoCount 이상이면 저절로) */
	UPROPERTY() FString Trigger;
	UPROPERTY() float Cooldown = 0.f;
	UPROPERTY() float FirstDelay = 0.f;
	UPROPERTY() float Windup = 0.f;
	UPROPERTY() int32 Hits = 1;
	UPROPERTY() float HitInterval = 0.f;
	UPROPERTY() float Radius = 0.f;
	UPROPERTY() float Reach = 0.f;
	UPROPERTY() float DamageScale = 0.f;
	UPROPERTY() float Impact = 0.f;
	UPROPERTY() int32 AutoCount = 0;
	/** 마지막 타격 뒤 제자리에서 자세를 푸는 시간 (이 동안 평타도 없다) */
	UPROPERTY() float Recover = 0.f;
	/** 영웅 AI 판단 종류: Area(둘레) / Front(앞 근거리) / Ranged(멀리 앞) / Summon(소환) */
	UPROPERTY() FString Kind;
	/** 쓸 때 둘레에 불러내는 유닛과 수 (비우면 없음) */
	UPROPERTY() FString Summon;
	UPROPERTY() int32 SummonCount = 0;
	/** 불러낸 유닛이 늘 띠는 모습 (Looks.csv 이름, 비우면 섞여 나온다) */
	UPROPERTY() FString SummonLook;
	/** 0보다 크면 때리는 동안 바라보는 쪽으로 이 속도로 내달린다 */
	UPROPERTY() float DashSpeed = 0.f;
	/** 하늘에서 그릇이 떨어져 웅덩이가 남는다: 밟은 적의 이동·공격 속도 배율과 남는 시간 (0 없음) */
	UPROPERTY() float SlowScale = 1.f;
	UPROPERTY() float SlowTime = 0.f;
	UPROPERTY() FString Note;
};

/** Heroes.csv: 고를 수 있는 영웅 (유닛 이름 = 줄 이름) */
USTRUCT()
struct FYJJHeroRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() int32 Order = 0;
	UPROPERTY() FString DescKey;
	/** 액티브 스킬 3개 (Skills.csv 이름, 단축키 Z·X·C) */
	UPROPERTY() FString Skill1;
	UPROPERTY() FString Skill2;
	UPROPERTY() FString Skill3;
	/** 1 = 영웅 창에만 보이고 아직 출전할 수 없다 (유닛·스킬이 없어도 된다) */
	UPROPERTY() int32 Soon = 0;
	UPROPERTY() FString Note;
};

/** Broth.csv: 냄비 국물 단계 */
USTRUCT()
struct FYJJBrothRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString NameKey;
	UPROPERTY() float Bones = 0.f;
	UPROPERTY() float HP = 0.f;
	UPROPERTY() float Damage = 0.f;
	UPROPERTY() float Heal = 0.f;
	UPROPERTY() FString Color;
	UPROPERTY() FString Note;
	/** 이 단계에서 열면 쏟아지는 국물 병사 수 */
	UPROPERTY() int32 Soldiers = 0;
};

/** Boil.csv: 끓기 단계 (처치로 오르고 식는다) */
USTRUCT()
struct FYJJBoilRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString NameKey;
	UPROPERTY() float Threshold = 0.f;
	UPROPERTY() float Decay = 0.f;
	UPROPERTY() float AttackSpeed = 1.f;
	UPROPERTY() float MoveSpeed = 1.f;
	UPROPERTY() float Gold = 1.f;
	UPROPERTY() float Bones = 1.f;
	UPROPERTY() FString Color;
	UPROPERTY() FString Note;
};

/** Dialogues.csv: 말풍선 한 줄. 같은 Talk 끼리 Order 순서로 주고받고, 조건은 Order가 가장 작은 줄의 것 */
USTRUCT()
struct FYJJDialogueRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Talk;
	UPROPERTY() int32 Order = 0;
	UPROPERTY() FString Stage;
	UPROPERTY() FString Trigger;
	UPROPERTY() int32 Wave = 0;
	UPROPERTY() int32 MinWave = 0;
	UPROPERTY() FString Param;
	UPROPERTY() float Chance = 1.f;
	UPROPERTY() FString Speaker;
	UPROPERTY() FString TextKey;
	UPROPERTY() FString Voice;
	UPROPERTY() float Duration = 0.f;
	UPROPERTY() float Delay = 0.f;
};

/** Spells.csv: 주문 하나의 한 Lv */
USTRUCT()
struct FYJJSpellRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Spell;
	UPROPERTY() int32 Level = 1;
	UPROPERTY() float Power = 0.f;
	UPROPERTY() float Radius = 0.f;
	UPROPERTY() float Cooldown = 0.f;
	UPROPERTY() float Duration = 0.f;
	UPROPERTY() FString Fx;
	UPROPERTY() float A = 0.f;
	UPROPERTY() float B = 0.f;
};

/** Cards.csv: 웨이브가 바뀔 때 고르는 이번 판 한정 카드 */
USTRUCT()
struct FYJJCardRow : public FYJJEffectRow
{
	GENERATED_BODY()

	/** 양념 그림 (UI.png 칸) */
	UPROPERTY() int32 Icon = -1;
	/** 한 줄 맛 설명 (Localization) */
	UPROPERTY() FString FlavorKey;
	/** 재료 등급이 키우는 특수 효과 값: A / B / 빈칸 (능력치는 늘 등급 배율) */
	UPROPERTY() FString GradeScale;
	/** 1 = 전리품으로 열어야 국자에 나온다 */
	UPROPERTY() int32 Unlock = 0;
	/** 넣으면 국물 병사가 이 유닛으로 나온다 (비우면 그대로)와 수 배율 */
	UPROPERTY() FString SoupUnit;
	UPROPERTY() float SoupCount = 1.f;
};

/** Loot.csv: 판 끝 전리품 */
USTRUCT()
struct FYJJLootRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Kind;
	UPROPERTY() FString NameKey;
	UPROPERTY() FString DescKey;
	UPROPERTY() int32 Icon = -1;
	UPROPERTY() float Value = 0.f;
	UPROPERTY() float Weight = 0.f;
	UPROPERTY() int32 Max = 0;
	/** 이 스테이지를 깰 때만 나오는 고유 전리품 (Stages.csv 이름, 빈칸 = 어디서나 나오는 공용) */
	UPROPERTY() FString Stage;
	/** 양념·병영 전리품이 여는 것 (Cards.csv / Buildings.csv 이름, 빈칸 = 잠긴 것 중 무작위) */
	UPROPERTY() FString Target;
};

/** Recipes.csv: 양념 두 개로 찾는 요리 */
USTRUCT()
struct FYJJRecipeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString CardA;
	UPROPERTY() FString CardB;
	UPROPERTY() FString NameKey;
	UPROPERTY() FString DescKey;
	UPROPERTY() FString Stat;
	UPROPERTY() FString Target;
	UPROPERTY() float Value = 0.f;
};

/** Modifiers.csv: 오늘의 적 */
USTRUCT()
struct FYJJModifierRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Kind;
	UPROPERTY() FString NameKey;
	UPROPERTY() FString DescKey;
	UPROPERTY() float Value = 0.f;
	UPROPERTY() float Weight = 0.f;
};

/** Phases.csv: 웨이브 게이지 시간과 압박 */
USTRUCT()
struct FYJJPhaseRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Stage;
	UPROPERTY() int32 Wave = 0;
	UPROPERTY() float Duration = 0.f;
	UPROPERTY() float Counter = 0.f;
	UPROPERTY() float Calm = 0.f;
	UPROPERTY() float Push = 0.f;
	UPROPERTY() FString Note;
};

/** Counters.csv: 상성 꼬리표끼리 피해 배율 (없는 짝은 1) */
USTRUCT()
struct FYJJCounterRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Attacker;
	UPROPERTY() FString Defender;
	UPROPERTY() float Scale = 1.f;
	UPROPERTY() FString Note;
};

/** Synergies.csv: 진지 칸 이웃 효과 */
USTRUCT()
struct FYJJSynergyRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Building;
	UPROPERTY() FString Neighbor;
	UPROPERTY() FString Stat;
	UPROPERTY() float Value = 0.f;
	UPROPERTY() FString Note;
};

/** CardGrades.csv: 국자로 뜬 재료 등급 */
USTRUCT()
struct FYJJCardGradeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString NameKey;
	UPROPERTY() int32 Order = 0;
	UPROPERTY() float Weight = 1.f;
	UPROPERTY() float Mult = 1.f;
	UPROPERTY() FString Color;
	UPROPERTY() FString Steam;
	UPROPERTY() int32 Rainbow = 0;
	UPROPERTY() FString Sound;
	UPROPERTY() FString Note;
};

/** Decor.csv: 전장 소품 종류 */
USTRUCT()
struct FYJJDecorRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Sheet;
	UPROPERTY() int32 Cell = 0;
	UPROPERTY() float Size = 0.f;
	UPROPERTY() float Sway = 0.f;
	UPROPERTY() FString Touch;
	UPROPERTY() FString Sound;
	UPROPERTY() FString Note;
};

/** DecorPlace.csv: 스테이지마다 소품 자리 */
USTRUCT()
struct FYJJDecorPlaceRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY() FString Stage;
	UPROPERTY() FString Decor;
	UPROPERTY() float X = 0.f;
	UPROPERTY() float Y = 0.f;
	UPROPERTY() int32 Flip = 0;
	UPROPERTY() float Scale = 1.f;
	UPROPERTY() FString Note;
};
