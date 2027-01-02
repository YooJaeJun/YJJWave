#pragma once

#include "CoreMinimal.h"

/** 편. 아군은 왼쪽 진지에서 오른쪽으로, 적은 오른쪽 끝에서 왼쪽 성벽으로 */
enum class EYJJTeam : uint8
{
	Player,
	Enemy,
	Count
};

/** 특성 성좌·병영 레벨이 올리는 능력치. Perks.csv 의 Stat 열 이름과 같다 */
enum class EYJJStat : uint8
{
	HP,            // 병사 체력 %
	Damage,        // 병사 공격력 %
	AttackSpeed,   // 병사 공격 속도 %
	MoveSpeed,     // 병사 이동 속도 %
	SpawnRate,     // 병영 생산 속도 %
	SpawnCount,    // 병영이 한 번에 내보내는 수 (+정수)
	Multishot,     // 원거리 병사 화살 수 (+정수)
	Splash,        // 범위 공격 반경 %
	Gold,          // 처치 금화 %
	Souls,         // 처치 영혼 %
	HeroHP,        // 영웅 최대 체력 %
	SpellPower,    // 스펠 위력 %
	SpellCooldown, // 스펠 재사용 대기 감소 %
	Count
};

/** 재료 등급이 키우는 특수 효과 값 (Cards.csv GradeScale: A / B / 빈칸) */
enum class EYJJGradeScale : uint8
{
	None,
	A,
	B,
};

/** Synergies.csv: 진지 칸 이웃 효과. Building 병영 바로 옆(위아래·좌우)에 Neighbor 병영이 하나 있을 때마다 Building 병사에 Stat += Value */
struct FYJJSynergy
{
	int32 Building = INDEX_NONE;
	int32 Neighbor = INDEX_NONE;
	EYJJStat Stat = EYJJStat::HP;
	float Value = 0.f;
};

/** Buildings.csv Yield: 병사 대신 내는 것 (병사도 없고 이것도 없으면 이웃 효과만 주는 건물) */
enum class EYJJYield : uint8
{
	None,
	Gold,
	Bones,
};

/** Loot.csv Kind: 판이 끝나면 고르는 전리품 (다음 판부터 계속) */
enum class EYJJLootKind : uint8
{
	Plot,        // 진지 칸 Value 개 더
	Seasoning,   // 잠긴 양념 하나가 국자에 나오기 시작
	Barracks,    // 잠긴 병영 하나를 연다
	FreeBuild,   // 판마다 처음 짓는 Value 채 공짜
	Synergy,     // 이웃 효과 +Value 비율
	StartGold,   // 판 시작 금화 +Value
	StartBones,  // 판 시작 냄비 뼈 +Value
	Count
};

struct FYJJLootDef
{
	FName Id;
	EYJJLootKind Kind = EYJJLootKind::Plot;
	FString NameKey;
	FString DescKey;
	int32 Icon = INDEX_NONE;
	float Value = 0.f;
	float Weight = 0.f;
	/** 받을 수 있는 최대 횟수 (0 = 열 것이 남아 있는 한) */
	int32 Max = 0;
	/** 고유 전리품이 나오는 스테이지 (INDEX_NONE = 공용) */
	int32 Stage = INDEX_NONE;
	/** 정해진 양념·병영 (Cards / Buildings 번호, INDEX_NONE = 무작위) */
	int32 Target = INDEX_NONE;
};

/** Decor.csv Touch: 전장 소품을 누르면 나오는 짧은 장난 (전투와 상관없음) */
enum class EYJJDecorTouch : uint8
{
	None,    // 못 누른다 (바라보기만)
	Hop,     // 깡충 (여러 번 누르면 화나서 내달린다)
	Shake,   // 흔들흔들
	Spin,    // 핑그르르
	Fly,     // 날아갔다가 조금 뒤 돌아온다
};

namespace YJJDecor
{
	/** Decor.csv Touch 열 이름 (EYJJDecorTouch 순서) */
	inline constexpr const TCHAR* TouchNames[] = { TEXT("None"), TEXT("Hop"), TEXT("Shake"), TEXT("Spin"), TEXT("Fly") };
}

/** Decor.csv: 전장 소품 한 종류 (소품 그림 Sheet 의 Cell 번 칸, 왼쪽 위부터 가로로 센다) */
struct FYJJDecorDef
{
	FName Id;
	FString Sheet;
	int32 Cell = 0;
	/** 그릴 크기 (월드) */
	float Size = 0.f;
	/** 바람에 살랑이는 각도 (라디안, 0 = 가만히) */
	float Sway = 0.f;
	EYJJDecorTouch Touch = EYJJDecorTouch::None;
	FName Sound;
};

/** DecorPlace.csv: 스테이지마다 소품을 놓는 자리 (발 위치, 전장 바깥 둘레도 된다) */
struct FYJJDecorPlace
{
	int32 Stage = INDEX_NONE;
	int32 Decor = INDEX_NONE;
	FVector2f Pos = FVector2f::ZeroVector;
	bool bFlip = false;
	float Scale = 1.f;
};

/** Recipes.csv: 한 판에 두 양념(CardA·CardB)을 같이 넣으면 찾는 요리. 찾은 요리 하나를 판 시작에 낸다 (Stat += Value) */
struct FYJJRecipeDef
{
	FName Id;
	int32 CardA = INDEX_NONE;
	int32 CardB = INDEX_NONE;
	FString NameKey;
	FString DescKey;
	EYJJStat Stat = EYJJStat::HP;
	int32 Building = INDEX_NONE;   // INDEX_NONE 이면 모든 병영
	float Value = 0.f;
};

/** Modifiers.csv Kind: 오늘의 적 (깬 스테이지에 날짜마다 하나) */
enum class EYJJModifierKind : uint8
{
	EnemyHP,
	EnemyRate,
	EnemySpeed,
	EnemyDamage,
	Gold,
	Bones,
	Souls,
	Count
};

struct FYJJModifierDef
{
	FName Id;
	EYJJModifierKind Kind = EYJJModifierKind::EnemyHP;
	FString NameKey;
	FString DescKey;
	float Value = 0.f;
	float Weight = 0.f;
};

/** CardGrades.csv: 국자로 뜬 재료 등급 (흔함 → 귀함 → 전설) */
struct FYJJCardGrade
{
	FName Id;
	FString NameKey;
	/** 뽑힐 무게 */
	float Weight = 1.f;
	/** 카드 수치 배율 */
	float Mult = 1.f;
	/** 등급 글자·띠 색 */
	FLinearColor Color = FLinearColor::White;
	/** 국자 위로 피어오르는 김 색 (뜨는 동안 미리 흘린다) */
	FLinearColor Steam = FLinearColor::White;
	/** 김이 무지개로 돈다 (전설) */
	bool bRainbow = false;
	/** 국자가 멈출 때 소리 (Sounds.csv) */
	FName Sound;
};

/** 특성 별 종류 */
enum class EYJJPerkKind : uint8
{
	Start,     // 처음부터 찍혀 있는 중심 별
	Small,     // 작은 별: 능력치 숫자만
	Notable,   // 중간 별: 특수 효과 하나 (EYJJSpecial)
	Keystone,  // 쐐기: 대가가 있는 큰 규칙 변경 (능력치 + 와 -)
	Spell,     // 주문 별: 여러 번 찍어 주문 Lv을 올린다 (Spells.csv)
};

/**
 * 중간 별 특수 효과. Perks.csv Special 열 이름과 같다. A·B 값의 뜻:
 *   LastStand  체력이 A 비율 아래로 떨어지면 한 번 최대 체력의 B만큼 회복
 *   Revive     처음 쓰러질 때 최대 체력 A로 한 번 일어난다
 *   HeroRegen  영웅 초당 회복 +A
 *   Fury       체력이 A 비율 아래면 공격력 +B
 *   ArrowBurst 화살이 반경 A 범위 피해
 *   ExtraShot  화살 +A발
 *   GoldBurst  적 처치 시 A 확률로 금화 B배
 *   SoulBurst  적 처치 시 A 확률로 영혼 B배
 *   Shockwave  밀쳐내기 A배
 *   MeteorTwice 유성이 A초 뒤 한 번 더 떨어진다
 *   RallyHeal  돌격 함성 때 아군 전체 최대 체력의 A만큼 회복
 *   Thorns     근접으로 맞은 피해의 A를 때린 적에게 돌려준다
 *   Lifesteal  준 피해의 A만큼 회복
 */
enum class EYJJSpecial : uint8
{
	None,
	LastStand,
	Revive,
	HeroRegen,
	Fury,
	ArrowBurst,
	ExtraShot,
	GoldBurst,
	SoulBurst,
	Shockwave,
	MeteorTwice,
	RallyHeal,
	Thorns,
	Lifesteal,
	Count
};

/** 유닛 종류별 특수 효과 값 (특성이 정하고 시뮬이 읽는다) */
struct FYJJUnitSpecial
{
	float LastStandAt = 0.f;
	float LastStandHeal = 0.f;
	float ReviveHP = 0.f;
	float FuryAt = 0.f;
	float FuryBonus = 0.f;
	float ArrowSplash = 0.f;
	float KnockbackScale = 1.f;
	float Thorns = 0.f;
	float Lifesteal = 0.f;
};

/** 유닛 한 마리가 한 번 쓰는 효과 표시 (FYJJHorde::Flags 비트) */
/** 길: 전장을 위·가운데·아래 세 띠로 나눈다 (진지 칸 줄도 같은 수로 묶인다) */
namespace YJJLane
{
	inline constexpr int32 Count = 3;
}

/** 우리 성: 길과 길 사이마다 한 채. 적이 둘 다 부수면 패배 */
namespace YJJCastle
{
	inline constexpr int32 Count = YJJLane::Count - 1;
}

/** 유닛 등급: 엘리트 = 강한 잡몹, 미니 보스 = 몇 웨이브마다 나오는 상징 몬스터, 보스 = 스테이지 보스 (잡아야 이긴다) */
enum class EYJJRank : uint8
{
	Normal,
	Elite,
	MiniBoss,
	Boss,
	Count
};

namespace YJJUnitFlag
{
	inline constexpr uint8 LastStandUsed = 1 << 0;
	inline constexpr uint8 Revived = 1 << 1;
	/** 큰 범위 스킬을 쓰는 중 (멈춰서 기를 모으고 쓴다) */
	inline constexpr uint8 Casting = 1 << 2;
	/** 에이스에게 쓰러졌다 (금화가 더 튄다) */
	inline constexpr uint8 KilledByAce = 1 << 3;
	/** 국물 병사: 수명이 있고 아군 상한에 안 들어간다 */
	inline constexpr uint8 Soup = 1 << 4;
	/** 수명이 다해 김이 되었다 (시체가 남지 않는다) */
	inline constexpr uint8 Faded = 1 << 5;
	/** 연출이 붙잡아 두었다: 제자리에 멈춰 아무것도 하지 않는다 (돌격 준비·보스 발구르기) */
	inline constexpr uint8 Held = 1 << 6;
}

/** 종족을 잡는 병사가 거는 상태 */
enum class EYJJMez : uint8
{
	None,
	Retreat,  // 매워서 뒷걸음친다
	Stun,     // 기절
	Slow,     // 이동·공격이 느려진다
	Weep,     // 눈물이 나 공격력이 준다
	Count
};

/** Races.csv 한 줄 */
struct FYJJRaceDef
{
	FName Id;
	FString NameKey;
	FLinearColor Color = FLinearColor::White;
	EYJJMez Mez = EYJJMez::None;
	float Damage = 1.f;    // 이 종족을 잡는 병사의 피해 배율
	float Chance = 0.f;    // 맞을 때마다 메즈가 걸릴 확률
	float Time = 0.f;
	float BossTime = 0.f;
	float Power = 0.f;     // Retreat 걸음 배율, Slow 속도 배율, Weep 공격력 배율
	int32 Icon = 0;        // Fx.png 칸 (머리 위 표시)
};

/** 주문 (Spells.csv Spell 열 이름과 같다) */
enum class EYJJSpell : uint8
{
	Meteor,   // F1: 커서 위치에 큰 범위 피해 + 밀쳐내기
	Rally,    // F2: 아군 전체 공격·이동 속도 증가
	Ladle,    // F3: 국자 내려치기. 전장 클릭으로 바로 쓴다, 횟수(Duration)가 차오른다(Cooldown마다 하나)
	Count
};

/**
 * 주문 Lv 특수 효과 (Spells.csv Fx 열 이름과 같다). 그 Lv에 열리고 위 Lv에도 계속 켜진다. A·B 값의 뜻:
 *   Burn       유성이 떨어진 자리에 불: 초당 유성 피해 x A, B초
 *   Shower     작은 운석 A개가 주변에 더 떨어진다 (피해 x B)
 *   Heal       함성 때 아군 전체 최대 체력의 A만큼 회복
 *   Reinforce  함성 때 지어 둔 병영마다 병사 A명이 바로 나온다
 */
enum class EYJJSpellFx : uint8
{
	None,
	Burn,
	Shower,
	Heal,
	Reinforce,
	Count
};

/** Spells.csv 한 줄 = 주문 하나의 한 Lv */
struct FYJJSpellLevel
{
	int32 Level = 1;
	float Power = 0.f;      // 유성·대지 가르기: 피해 / 함성: 공격 속도 배율
	float Radius = 0.f;     // 유성: 반경 / 대지 가르기: 갈라진 폭의 절반
	float Cooldown = 0.f;
	float Duration = 0.f;   // 함성: 지속 시간
	EYJJSpellFx Fx = EYJJSpellFx::None;
	float A = 0.f;
	float B = 0.f;
};

/** 어떤 Lv에서 쓰는 값: 그 Lv 줄 수치 + 그 Lv까지 열린 특수 효과 */
struct FYJJSpellStats
{
	int32 Level = 0;
	float Power = 0.f;
	float Radius = 0.f;
	float Cooldown = 0.f;
	float Duration = 0.f;
	bool bFx[static_cast<int32>(EYJJSpellFx::Count)] = {};
	float FxA[static_cast<int32>(EYJJSpellFx::Count)] = {};
	float FxB[static_cast<int32>(EYJJSpellFx::Count)] = {};

	bool Has(EYJJSpellFx Fx) const { return bFx[static_cast<int32>(Fx)]; }
	float A(EYJJSpellFx Fx) const { return FxA[static_cast<int32>(Fx)]; }
	float B(EYJJSpellFx Fx) const { return FxB[static_cast<int32>(Fx)]; }
};

/** 유닛 그림 동작. Anims.csv 의 Action 열 이름과 같은 순서 (FYJJGameDatabase::AnimActionNames) */
enum class EYJJAnim : uint8
{
	Walk,
	Attack,
	Hit,
	Dazed,
	Corpse,
	Idle,
	Death,   // 쓰러지는 동작 (Anims.csv 에 있는 유닛만)
	Dash,    // 내달리는 동작 (돌격·돌진 스킬, Anims.csv 에 있는 영웅만)
	Count
};

/** 동작 하나가 유닛 그림 줄에서 차지하는 칸 */
struct FYJJAnimRange
{
	int32 First = 0;
	int32 Frames = 1;
	/** 칸마다 끝나는 진행 (0~1 누적, Anims.csv Hold). 비면 칸마다 같은 길이 */
	TArray<float> Ends;
	/** 동작 길이(초). 0 = 표에 없음: 동작마다 정한 기본 빠르기 */
	float Seconds = 0.f;
	/** 되풀이하는 동작의 한 바퀴 초 (표에 없으면 칸 수 ÷ 기본 초당 칸) */
	float CycleSeconds(float DefaultFps) const { return Seconds > 0.f ? Seconds : FMath::Max(Frames, 1) / FMath::Max(DefaultFps, KINDA_SMALL_NUMBER); }
	/** 되풀이하는 동작의 지금 칸 (그림 줄에서). ShiftFrames = 유닛마다 어긋나게 할 칸 수 */
	int32 LoopFrame(float Time, float DefaultFps, float ShiftFrames) const
	{
		float Sub = 0.f;
		return First + Step(FMath::Frac(Time / CycleSeconds(DefaultFps) + ShiftFrames / FMath::Max(Frames, 1)), Sub);
	}
	int32 End() const { return First + Frames; }
	/** 동작 진행(0~1) → 칸 번호(0부터). 칸 안에서 남은 진행은 OutSub (큰 유닛 중간 프레임) */
	int32 Step(float Fraction, float& OutSub) const
	{
		const float Clamped = FMath::Clamp(Fraction, 0.f, 1.f);
		if (Ends.Num() != Frames)
		{
			const float Scaled = Clamped * Frames;
			const int32 Even = FMath::Clamp(FMath::FloorToInt(Scaled), 0, FMath::Max(Frames - 1, 0));
			OutSub = FMath::Clamp(Scaled - Even, 0.f, 1.f);
			return Even;
		}
		int32 Index = 0;
		while (Index < Frames - 1 && Clamped >= Ends[Index])
		{
			++Index;
		}
		const float Start = Index > 0 ? Ends[Index - 1] : 0.f;
		OutSub = FMath::Clamp((Clamped - Start) / FMath::Max(Ends[Index] - Start, KINDA_SMALL_NUMBER), 0.f, 1.f);
		return Index;
	}
};

/** 유닛이 고를 수 있는 다른 모습 하나 (Looks.csv) */
struct FYJJLookPick
{
	/** 유닛마다 정해진 0~1 값이 이보다 작으면 이 모습 (누적) */
	float Until = 0.f;
	int32 Look = INDEX_NONE;
};

/** Units.csv 한 줄 (병사·몬스터 공통) */
struct FYJJUnitDef
{
	/** 동작별 칸 (UILayout Anim* 기본값, Anims.csv 가 유닛마다 덮어쓴다) */
	FYJJAnimRange Anims[static_cast<int32>(EYJJAnim::Count)];
	/** 이 유닛 그림 줄의 논리 칸 수 (큰 유닛 그림 Big_이름.png 는 이 수만큼 칸이 이어진다) */
	int32 AnimColumns = 0;
	const FYJJAnimRange& Anim(EYJJAnim Action) const { return Anims[static_cast<int32>(Action)]; }
	/** 큰 그림이 도트 없는 매끈한 그림: 점 샘플링·정수 px 맞춤 없이 부드럽게 보간해 그린다 */
	bool IsSmoothArt() const { return BigRow != INDEX_NONE && BigDot <= 1; }
	/** 매끈한 작은 유닛 그림(SmoothUnits.png 한 줄)이 있다: 수천 마리를 Units.png 와 한 번에 그리되 부드럽게 보간한다 */
	bool HasSmoothRow() const { return SmoothRow != INDEX_NONE; }
	/** 그림 칸 크기 (월드): 그림을 그릴 때만 쓴다 */
	float ArtSize() const { return DrawSize * ArtScale; }
	/** 쓰러지는 동작이 따로 있다: 맞은 그림을 돌리며 날리는 대신 그 동작을 끝까지 보여 준다 */
	bool HasDeathAnim() const { return Anim(EYJJAnim::Death).Frames > 0; }

	/** 그림만 다른 모습들 (Looks.csv). 비면 늘 본래 모습 */
	TArray<FYJJLookPick> LookPicks;
	/** 유닛마다 정해진 0~1 값 → 모습 번호 (YJJData::Look). Self = 본래 모습 (유닛 번호) */
	int32 LookFor(int32 Self, float Pick) const
	{
		for (const FYJJLookPick& Choice : LookPicks)
		{
			if (Pick < Choice.Until)
			{
				return Choice.Look;
			}
		}
		return Self;
	}

	FName Id;
	EYJJTeam Team = EYJJTeam::Player;
	FString NameKey;
	float HP = 0.f;
	float Damage = 0.f;
	float AttackInterval = 0.f;
	float Range = 0.f;          // 몸 가장자리 사이 거리
	float Sight = 0.f;          // 적을 알아채는 거리
	float Speed = 0.f;
	float Radius = 0.f;
	float Space = 0.f;          // 같은 유닛끼리 서는 간격 (0 = 반지름으로)
	float Mass = 0.f;
	float Splash = 0.f;         // 0이면 단일 대상
	float Impact = 0.f;         // 공격강도 0~10: 밀쳐내기(강할 때만)·죽을 때 날아가는 정도
	float ProjectileSpeed = 0.f;// 0이면 근접
	int32 ProjectileFrame = 0;  // 투사체 그림 칸 (아틀라스 투사체 줄)
	float ProjectileSize = 0.f; // 투사체 그림 크기 (월드, 0 = UILayout ProjectileSize)
	float ProjectileSpin = 0.f; // 날며 도는 빠르기 (초당 바퀴, 0 = 나는 방향으로 기울기)
	int32 Bounty = 0;           // 처치 금화 (적만)
	float Souls = 0.f;          // 처치 영혼 (적만)
	int32 AtlasRow = 0;         // Units.png 줄
	float DrawSize = 0.f;       // 그릴 크기 (월드)
	float ArtScale = 1.f;       // 그림 칸 배율 (그림 칸 = DrawSize x 이 값, 몸 크기는 DrawSize)
	float Stride = 0.f;         // 걸음 한 바퀴 거리 (월드, 0 = 그림 크기로)
	bool bBoss = false;         // 등급 Boss
	EYJJRank Rank = EYJJRank::Normal;
	bool bHero = false;         // 내 영웅 (중심, 쓰러지면 패배)
	bool bPassTerrain = false;  // 길목 지형을 지나간다
	bool bCamp = false;         // 적 진지 (다 부수면 승리)
	int32 Tag = INDEX_NONE;     // 상성 꼬리표 (Counters.csv, 없으면 상성 없음)
	int32 Race = INDEX_NONE;    // 종족 (Races.csv)
	int32 Bane = INDEX_NONE;    // 이 종족을 잡는다
	bool bCharger = false;      // 돌격 엘리트
	FLinearColor Tint = FLinearColor::White; // 그림에 곱하는 색
	int32 RaiseUnit = INDEX_NONE; // 강령술사: 시체를 이 유닛으로 일으킨다
	int32 BigRow = INDEX_NONE;
	float BigCell = 0.f;        // 큰 유닛 그림 칸 크기 (Big_이름.png)
	int32 BigSub = 1;           // 큰 유닛 중간 프레임 수
	float ShadowW = 0.f;        // 그림자 너비 (그림 크기 비율, 0 = UILayout 기본)
	int32 SwingFx = 0;          // 큰 휘두르기 효과 Fx 첫 프레임 (0 = 붓 초승달 UILayout FxSlashFirst, -1 = 공격 그림에 이미 있어 따로 없음)
	FLinearColor SwingTint = FLinearColor::White; // 휘두르기 효과 색
	float FootX = 0.5f;         // 그림 칸에서 발 가운데 가로 위치 (오른쪽 보는 그림 기준)
	float FootY = 0.f;          // 그림 칸에서 발 세로 위치 (0 = UILayout FootAnchor)
	int32 Dot = 1;              // 작은 그림 도트 한 칸 (px)
	int32 BigDot = 1;           // 큰 그림 도트 한 칸 (px). 1 = 매끈한 고해상도 그림 (도트 없음)
	int32 SmoothRow = INDEX_NONE; // SmoothUnits.png 줄 (매끈한 작은 유닛 그림, 없으면 Units.png 도트 그림)
	/** 진급: 적을 PromoteKills 마리 잡으면 PromoteTo 가 된다 (졸병 → 베테랑 → 장군 → 영웅) */
	int32 PromoteTo = INDEX_NONE;
	int32 PromoteKills = 0;
	/** 진급 줄의 맨 처음 유닛 (특성·카드 효과는 이 유닛 기준으로 받는다). 진급하지 않는 유닛은 자기 자신 */
	int32 PromoteRoot = INDEX_NONE;
	/** 진급 단계 (0 = 처음) */
	int32 Tier = 0;
	/** 쓰러뜨리면 냄비로 가는 뼈 */
	float Bones = 0.f;
	FName VoiceKey;              // Sounds.csv Voice_<Id>
	/** 큰 범위 스킬 (Skills.csv 번호, 없으면 INDEX_NONE). 영웅은 후보가 여럿이면 첫 줄 (판 시작에 고른다) */
	int32 Skill = INDEX_NONE;
	/** 판에서 저절로 쓰는 스킬 모두 (보스는 여럿, 영웅이 고르는 Manual 은 빼고) */
	TArray<int32> AutoSkills;
};

/** Heroes.csv 한 줄: 고를 수 있는 영웅 */
struct FYJJHeroDef
{
	FName Id;
	int32 Unit = INDEX_NONE;   // 준비 중인 영웅은 없을 수 있다
	bool bSoon = false;        // 영웅 창에만 보인다
	FString NameKey;
	FString DescKey;
	/** 액티브 스킬 (Skills.csv 번호, 단축키 Z·X·C 순서) */
	TArray<int32> Skills;
};

/** Skills.csv Kind 열: 영웅 AI 가 언제 쓸지 고르는 기준 */
enum class EYJJSkillKind : uint8
{
	Area,     // 둘레에 적이 몰리면
	Front,    // 앞에 적이 몰리거나 보스·진지가 닿으면 (근거리 큰 한 방)
	Ranged,   // 멀리 앞에 적이 몰리면
	Summon,   // 둘레에서 수가 밀리면
	Count
};

/** Skills.csv Trigger 열: 언제 쓰나 */
enum class EYJJSkillTrigger : uint8
{
	Manual,   // 플레이어가 누른다 (내 영웅 R)
	Auto,     // 둘레에 상대가 AutoCount 이상이면 저절로 (보스·진급 영웅)
};

/** Skills.csv 한 줄: 영웅·보스의 큰 범위 쓸기. 기를 모으는 동안(Windup) 멈춰 서고 바닥에 원이 뜬다 → Hits 번 쓴다 */
struct FYJJSkillDef
{
	FName Id;
	int32 Unit = INDEX_NONE;
	FString NameKey;
	FString DescKey;
	int32 Icon = INDEX_NONE;
	EYJJSkillTrigger Trigger = EYJJSkillTrigger::Auto;
	float Cooldown = 0.f;
	float FirstDelay = 0.f;   // 나와서 처음 쓸 수 있기까지
	float Windup = 0.f;       // 예고 시간
	int32 Hits = 1;
	float HitInterval = 0.f;
	float Radius = 0.f;
	float Reach = 0.f;        // 쓰는 원 가운데를 바라보는 쪽으로 반경 × 이만큼 민다 (0 = 제자리 회오리)
	float DamageScale = 0.f;  // 한 번 피해 = 공격력 × 이 값
	float Impact = 0.f;       // 공격강도
	int32 AutoCount = 0;      // Auto·영웅 AI: 판단 기준 수
	float Recover = 0.f;      // 마지막 타격 뒤 자세 푸는 시간
	bool bUltimate = false;   // 궁극기: 맞는 순간만 히트스톱·느린 화면
	EYJJSkillKind Kind = EYJJSkillKind::Area;
	int32 SummonUnit = INDEX_NONE;   // 쓸 때 둘레에 불러내는 유닛
	int32 SummonCount = 0;
	int32 SummonLook = INDEX_NONE;   // 불러낸 유닛의 모습 (YJJData::Look, 없으면 섞여 나온다)
	float DashSpeed = 0.f;    // 때리는 동안 내달리는 속도 (0 = 제자리)
	float SlowScale = 1.f;    // 남는 웅덩이를 밟은 적의 이동·공격 속도 배율
	float SlowTime = 0.f;     // 웅덩이가 남는 시간 (0 = 없음)
};

/** Buildings.csv 한 줄 */
struct FYJJBuildingDef
{
	FName Id;
	FString NameKey;
	FString DescKey;
	int32 Unit = INDEX_NONE;    // FYJJUnitDef 번호
	int32 Cost = 0;             // 첫 건설
	float BuildCostGrowth = 0.f;// 같은 병영을 하나 더 지을 때 비용 배율
	int32 UpgradeCost = 0;      // Lv1 → Lv2
	float UpgradeCostGrowth = 0.f;
	float SpawnInterval = 0.f;
	int32 SpawnCount = 0;
	float CountPerLevel = 0.f;  // 레벨마다 늘어나는 생산 수 (소수는 누적)
	float IntervalScalePerLevel = 0.f;
	float StatPerLevel = 0.f;   // 레벨마다 병사 체력·공격력 +비율
	int32 AtlasCol = 0;         // Buildings.png 칸
	int32 IconCol = 0;          // UI.png 칸
	float BotWeight = 0.f;      // 오토파일럿이 짓는 비중
	int32 BuyCost = 0;          // 병사 즉시 구매: 한 마리 값
	/** 병사 대신 생산 주기마다 내는 것 (Unit 이 없을 때) */
	EYJJYield Yield = EYJJYield::None;
	float YieldAmount = 0.f;    // 한 번에 (레벨마다 StatPerLevel 비율씩 늘어난다)
	/** 전리품으로 열어야 쓸 수 있다 */
	bool bLocked = false;
	/** 국물 던지기 (솥단지 투석대): 한 번 피해 (레벨마다 StatPerLevel 비율씩), 반지름, 닿는 거리, 최대 마리, 화상 비율·시간 */
	float ThrowDamage = 0.f;
	float ThrowRadius = 0.f;
	float ThrowRange = 0.f;
	int32 ThrowCap = 0;
	float ThrowBurn = 0.f;
	float ThrowBurnTime = 0.f;
	bool HasUnit() const { return Unit != INDEX_NONE; }
	bool Throws() const { return ThrowDamage > 0.f; }
};

/** Waves.csv: 물결 레벨별로 나오는 몬스터 */
struct FYJJWaveSpawn
{
	int32 Unit = INDEX_NONE;
	int32 Lane = INDEX_NONE;   // 나오는 길 (INDEX_NONE = 길마다)
	float Rate = 0.f;   // 길 하나에 초당 마리
	int32 Burst = 0;    // 단계가 열릴 때 한꺼번에 (반격 무리·엘리트·보스)
};

/** 판 위에 세운 방어선 소품·진지 하나 (진지는 움직이지 않으니 슬롯 대신 자리로 찾는다) */
struct FYJJLineProp
{
	FVector2f Pos = FVector2f::ZeroVector;
	int32 Lane = 0;
	int32 Layer = 0;   // 0 = 1겹 (성벽 쪽부터)
	bool bDown = false;
};

/** 웨이브 = 줄다리기 단계 (Phases.csv): 깬 방어선 수로 열린다 */
struct FYJJWaveLevel
{
	float Duration = 0.f;  // 이 웨이브 게이지 (다 차면 다음 웨이브, 일찍 부를 수 있다)
	float Counter = 0.f;   // 방어선을 깨면 반격 시간
	float Calm = 0.f;      // 평소 물결 압박 (길마다 적 수 / 아군 수)
	float Push = 0.f;      // 반격 중 물결 압박
	TArray<FYJJWaveSpawn> Spawns;
};

/** 컷씬 한 줄: 화자(유닛 번호, INDEX_NONE = 해설), 대사, 시간, 카메라 */
struct FYJJCutLine
{
	int32 Speaker = INDEX_NONE;
	/** 장 제목 카드 (Speaker 열 Title): 화자 없이 가운데 큰 제목 + 아래 한 줄 (글자의 첫 줄 = 제목) */
	bool bTitle = false;
	FName VoiceKey;
	FString TextKey;
	float Duration = 0.f;
	FVector2f Camera = FVector2f::ZeroVector;
	float Zoom = 0.f;   // 0이면 그대로
};

/** Regions.csv 한 줄: 월드맵 지역 (숲지·산지·공동묘지 …). 열리지 않은 지역은 "준비 중" */
struct FYJJRegionDef
{
	FName Id;
	FString NameKey;
	FVector2f MapPos = FVector2f::ZeroVector;   // 월드맵 위 자리 (화면 비율 0~1)
	bool bOpen = false;
};

/** Stages.csv 한 줄 + 그 스테이지의 웨이브들 (Waves.csv) */
/** 적 진지 하나: 어떤 유닛을 전장 어디(비율)에 */
struct FYJJCampSpot
{
	int32 Unit = INDEX_NONE;
	FVector2f Pos = FVector2f::ZeroVector;
	float HPScale = 1.f;   // 유닛 체력 배율 (방어선마다 다르게)
};

struct FYJJStageDef
{
	FName Id;
	FString NameKey;
	float HPScale = 1.f;
	int32 Region = INDEX_NONE;
	FVector2f MapPos = FVector2f::ZeroVector;   // 월드맵 위 스테이지 자리 (화면 비율 0~1)
	FString Ground;                              // 바닥 그림 파일 (Content/YJJWave/Art)
	TArray<int32> StartBuild;                    // 처음부터 지어져 있는 병영 (시작하자마자 병사가 쏟아진다)
	float WallHP = 0.f;                          // 성 두 채 체력 합 (한 채 = 나눈 값, 둘 다 0이면 패배)
	TArray<FYJJCampSpot> Camps;                  // 적 방어선·진지: 길(세로 자리)마다 x 순서로 1겹, 2겹, … 마지막 겹이 진지
	int32 MiniBoss = INDEX_NONE;                 // 미니 보스 (없으면 INDEX_NONE)
	int32 MiniBossEvery = 0;                     // 이 웨이브마다 하나
	int32 EnemyCap = 0;                          // 전장에 한꺼번에 있을 수 있는 보통 적 수 (0 = 끝없음)
	int32 AllyCap = 0;                           // 병영에서 나와 있을 수 있는 아군 수 (0 = 끝없음)
	TArray<int32> Chargers;                      // 돌격 엘리트: 번갈아 나오는 유닛
	float ChargerFirst = 0.f;                    // 처음 나오는 시간
	float ChargerEvery = 0.f;                    // 그 뒤 간격
	TArray<FVector4f> Blockers;                  // 길목 지형 타원 (가운데 x, y, 반너비, 반높이: 전장 비율)
	TArray<FYJJWaveLevel> Waves;   // 0번 = 1웨이브
	TArray<FYJJCutLine> Cutscene;  // 시작 컷씬 (Cutscenes.csv, Order 순서)
};

/** Perks.csv 한 줄 */
struct FYJJPerkDef
{
	FName Id;
	EYJJPerkKind Kind = EYJJPerkKind::Small;
	FVector2f Pos = FVector2f::ZeroVector;   // 성좌 좌표 (중심 0,0)
	struct FMod
	{
		EYJJStat Stat = EYJJStat::Count;
		int32 Building = INDEX_NONE;   // INDEX_NONE이면 모든 병영
		float Value = 0.f;
	};
	/** 별 하나에 붙는 효과 수 (Perks.csv 효과 2개) */
	static constexpr int32 InlineMods = 2;
	TArray<FMod, TInlineAllocator<InlineMods>> Mods;
	/** 중간 별 특수 효과. Target: 병영 번호 / HeroTarget / INDEX_NONE(모든 아군) */
	struct FSpecial
	{
		EYJJSpecial Kind = EYJJSpecial::None;
		int32 Target = INDEX_NONE;
		float A = 0.f;
		float B = 0.f;
	};
	FSpecial Special;
	static constexpr int32 HeroTarget = -2;
	/** 주문 별이 올리는 주문 (EYJJSpell 번호, 아니면 INDEX_NONE) */
	int32 Spell = INDEX_NONE;
	TArray<int32> Links;
	FString NameKey;   // 큰 별 이름 (작은 별은 비움)
	/** 중간 별 효과 그림·양념 그림 (UI.png 칸, 없으면 INDEX_NONE) */
	int32 Icon = INDEX_NONE;
	/** 양념 한 줄 맛 설명 (Cards.csv) */
	FString FlavorKey;
	/** 재료 등급이 능력치와 함께 키우는 특수 효과 값 (Cards.csv) */
	EYJJGradeScale GradeScale = EYJJGradeScale::None;
	/** 양념: 전리품으로 열어야 국자에 나온다 (Cards.csv Unlock) */
	bool bLocked = false;
	/** 양념: 국물 병사 종류와 수 배율 (Cards.csv SoupUnit·SoupCount) */
	int32 SoupUnit = INDEX_NONE;
	float SoupCount = 1.f;
};

/** Broth.csv 한 줄: 왕국의 마지막 냄비 국물 단계 (뼈가 Bones 만큼 모이면 이 단계) */
struct FYJJBrothStage
{
	FName Id;
	FString NameKey;
	float Bones = 0.f;
	/** 뚜껑을 열면 이번 판 내내 아군 체력·공격력 + 비율, 지금 아군 체력 회복 비율 */
	float HP = 0.f;
	float Damage = 0.f;
	float Heal = 0.f;
	/** 쏟아지는 국물 병사 수 */
	int32 Soldiers = 0;
	FLinearColor Color = FLinearColor::White;
};

/** Boil.csv 한 줄: 끓기 단계. 끓기가 Threshold 를 넘으면 이 단계 (마지막 줄 = Fever, 꽉 찼을 때만) */
struct FYJJBoilStage
{
	FName Id;
	FString NameKey;
	float Threshold = 0.f;
	/** 이 단계에서 초당 식는 양 */
	float Decay = 0.f;
	/** 이 단계 동안 아군에 곱하는 배율 (1 = 그대로) */
	float AttackSpeed = 1.f;
	float MoveSpeed = 1.f;
	float Gold = 1.f;
	float Bones = 1.f;
	FLinearColor Color = FLinearColor::White;
};

/** 말풍선 대화가 시작되는 때 (Dialogues.csv Trigger 열 이름과 같다) */
enum class EYJJTalkTrigger : uint8
{
	StageStart,   // 컷씬이 끝나고 판이 시작될 때
	WaveStart,    // 웨이브 시작 (Wave·MinWave로 고른다)
	BossAppear,   // 보스 등장
	Promote,      // 졸병 진급 (Param = 진급한 유닛)
	PotOpen,      // 냄비 뚜껑을 열었다
	PotOverflow,  // 국이 끓어 넘쳤다
	HeroLow,      // 영웅 체력이 낮다
	PotReady,     // 냄비 국이 한 단계 진해졌다 (처음 끓을 때 알려 주기)
	BossDown,     // 보스를 쓰러뜨렸다
	CampDown,     // 적 진지를 무너뜨렸다 (Unit = 남은 진지 수)
	LineBroken,   // 방어선 한 겹이 무너졌다 (Unit = 길)
	Assault,      // 총공세 예고 (Unit = 몇 번째)
	Charger,      // 돌격 엘리트가 달려올 준비 (Unit = 유닛)
	MiniBossAppear, // 미니 보스 등장 (Unit = 유닛)
	RecipeFound,  // 양념 두 개로 새 요리를 찾았다 (Unit = Recipes.csv 번호)
	CastleDown,   // 우리 성 한 채가 무너졌다 (Unit = 남은 성 수)
	Count
};

/** 말풍선 한 줄 */
struct FYJJTalkLine
{
	int32 Speaker = INDEX_NONE;   // 그 유닛 머리 위에 뜬다
	FString TextKey;
	FName VoiceKey;
	float Duration = 0.f;
	float Delay = 0.f;            // 앞 줄이 끝나고 기다리는 시간
};

/** Dialogues.csv 같은 Talk 줄들: 조건이 맞으면 한 판에 한 번 말풍선으로 주고받는다 */
struct FYJJTalk
{
	FName Id;
	int32 Stage = INDEX_NONE;     // INDEX_NONE이면 모든 스테이지
	EYJJTalkTrigger Trigger = EYJJTalkTrigger::StageStart;
	int32 Wave = 0;               // 0이 아니면 그 웨이브에서만
	int32 MinWave = 0;            // 0이 아니면 그 웨이브 이후에만
	int32 Param = INDEX_NONE;     // Promote: 이 유닛으로 진급했을 때만
	float Chance = 1.f;
	TArray<FYJJTalkLine> Lines;
};

/** 판에서 일어난 일 (HUD 말풍선 대화가 듣고 비운다) */
struct FYJJBattleEvent
{
	EYJJTalkTrigger Trigger = EYJJTalkTrigger::StageStart;
	int32 Unit = INDEX_NONE;
	int32 Wave = 0;
};
