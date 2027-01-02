#pragma once

#include "CoreMinimal.h"
#include "Sim/YJJHorde.h"
#include "Sim/YJJWaveTypes.h"
#include "Data/YJJGameData.h"
#include "Meta/YJJGuard.h"
#include "Meta/YJJProgress.h"

/** 진지의 건설 칸 하나 */
struct FYJJPlot
{
	FVector2f Pos = FVector2f::ZeroVector;
	int32 Building = INDEX_NONE;
	int32 Level = 0;
	float SpawnTimer = 0.f;
	/** 이 자리에 쓴 금화 (지을 때 + 업그레이드). 팔면 Tuning SellRefund 만큼 돌려받는다 */
	int32 Spent = 0;
	/** 방금 병사를 내보냈다 (HUD가 들썩이는 연출에 쓴다) */
	float Pulse = 0.f;
	/** 아직 안 열린 땅 (전리품 "새 땅"으로 연다) */
	bool bLocked = false;
};

enum class EYJJEffectKind : uint8
{
	MeteorFall,   // 떨어지는 중 (끝나면 터진다)
	MeteorBlast,  // 터진 불꽃
	Rally,        // 함성 고리
	Build,        // 건설·레벨업 먼지
	Rescue,       // 최후의 저항·부활 (초록 고리)
	Raise,        // 강령술사가 시체를 일으킴 (보라 연기)
	Burn,         // 불바다 (살아 있는 동안 BurnTick마다 피해)
	Promote,      // 진급 빛줄기
	SmackFall,    // 국자가 내려오는 중 (끝나면 쾅)
	Slash,        // 영웅·보스의 큰 휘두르기 (Power = 방향 1/-1)
	Spark,        // 난전 불꽃 (근접 타격 자리의 작은 먹 튀김)
	SkillWarn,    // 큰 스킬 예고: 쓸어 버릴 원 (Life = 기 모으는 시간)
	SkillBlast,   // 큰 스킬 쾅 고리
	SkillText,    // 싹쓸이 글자 (Power = 쓰러뜨린 수)
	DamageNumber, // 영웅·보스 타격 피해 숫자 (Power = 피해, Side 1 아군이 때림 -1 적이 때림)
	SoupFall,     // 솥단지 투석대가 던진 국물이 날아가는 중 (From → Pos, 끝나면 터진다. Power = 피해, Side = 최대 마리)
	Puddle,       // 하늘에서 떨어진 그릇과 짜장 웅덩이 (Power = 밟은 적의 속도 배율, Life 동안)
	SoupPour,     // 하늘의 냄비가 기울어 국물이 쏟아지는 중 (Tag = 국물 단계)
	SoupFade,     // 국물 병사가 김이 되어 사라짐
	ChargeWarn,   // 돌격 엘리트가 달려올 길 (Tag = 길, Life = 예고 시간)
	ChargeWave,   // 돌격 엘리트 충격파
	Halt,         // 돌격 엘리트가 멈춰 세워졌다·갑옷이 깨졌다 (Tag 1 = 깨짐)
	Quake,        // 보스가 구른 땅 울림 (Power = 세기 0~1)
	LeapShadow,   // 보스가 내려올 자리 (Life = 떠 있는 시간)
	AceFallen,    // 에이스가 쓰러진 자리에서 별이 떠오름 (Power = 평생 처치, Tag = 이름 번호 + 1)
};

/** 보스 발구르기 박자 */
enum class EYJJBossBeat : uint8
{
	Rest,    // 보통처럼 싸운다
	Intro,   // 등장
	Stomp,   // 울부짖으며 발구르기
	Crouch,  // 웅크림
	Leap,    // 공중
	Recover, // 내려찍고 숨 고르기
};

/** 화면 연출 + 늦게 터지는 스킬 (MeteorFall·SmackFall 끝, Burn 동안의 피해) */
struct FYJJEffect
{
	EYJJEffectKind Kind = EYJJEffectKind::Build;
	FVector2f Pos = FVector2f::ZeroVector;
	float Age = 0.f;
	float Life = 0.f;
	float Radius = 0.f;
	float Power = 0.f;
	/** Burn: 다음 피해까지 쌓인 시간 */
	float Tick = 0.f;
	/** MeteorFall: 떨어진 자리에 남길 불 (초당 피해, 시간) */
	float BurnPower = 0.f;
	float BurnTime = 0.f;
	/** 스킬 연출: 1 = 아군, -1 = 적 (색) */
	float Side = 0.f;
	/** SoupFall: 던진 자리 */
	FVector2f From = FVector2f::ZeroVector;
	/** AceFallen: 이름 번호 + 1. SkillWarn: 1 이면 하늘에서 그릇이 떨어진다 */
	int32 Tag = 0;
};

/**
 * 한 판(스테이지 하나)의 규칙: 진지·병영·웨이브·보스·영웅·금화·영혼·특성 성좌·스펠.
 * 유닛 자체는 Horde가 움직인다. 고정 틱(Tuning SimStep)으로 PreStep → Horde.Step → PostStep.
 *
 * 이기는 법: 마지막 웨이브가 끝나고(보스 포함) 적이 하나도 없으면 스테이지 돌파.
 * 지는 법: 내 영웅(중심)이 쓰러지면.
 */
class YJJWAVE_API FYJJBattle
{
public:
	void Reset(int32 InStage, const FYJJProgress& Progress);
	/** 한 틱 = PreStep(규칙·생산, 게임 스레드) → Horde.Step(작업 스레드 가능) → PostStep(연출·보상·승패, 게임 스레드) */
	void Tick(float Dt);
	void PreStep(float Dt);
	void PostStep(float Dt);

	/** 지금 영혼·특성을 Progress에 적는다 (저장 전에) */
	void WriteProgress(FYJJProgress& Progress) const;

	// ---- 병영 ----
	int32 BuildCost(int32 Building) const;
	bool CanBuild(int32 Plot, int32 Building) const;
	bool Build(int32 Plot, int32 Building);
	/** 최대 레벨이면 0 */
	int32 UpgradeCost(int32 Plot) const;
	bool CanUpgrade(int32 Plot) const;
	bool Upgrade(int32 Plot);
	/** 팔면 돌려받는 금화 (지을 때 + 업그레이드에 쓴 돈 x SellRefund) */
	int32 SellValue(int32 Plot) const;
	bool Sell(int32 Plot);
	int32 BuildingCount(int32 Building) const;
	/** 병사 즉시 구매: 이 병영 병사 Count 마리를 진지 끝에서 바로 내보낸다 (능력치는 그 병영의 가장 높은 레벨) */
	int32 BuyCost(int32 Building, int32 Count) const;
	bool CanBuy(int32 Building, int32 Count) const;
	bool Buy(int32 Building, int32 Count);
	/** 지금 레벨에서 한 번에 내보내는 수와 주기 */
	int32 SpawnCount(int32 Plot) const;
	float SpawnInterval(int32 Plot) const;

	// ---- 주문 (F1·F2·F3, Lv은 특성 성좌의 주문 별로 올린다) ----
	bool CanCast(EYJJSpell Spell) const;
	bool Cast(EYJJSpell Spell, const FVector2f& Where);
	/** 영웅 돌격 (E): 쿨다운이 차 있으면 다음 걸음 사이에 Toward 쪽으로 내달린다 */
	bool HeroCharge(const FVector2f& Toward);
	/** 돌격 준비 (0 ~ 1, 1이면 쓸 수 있다) */
	float ChargeReady() const;
	bool HasHero() const { return Horde.Hero() != INDEX_NONE; }
	/** 시험용: 성벽 바로 앞에 그 유닛 Count 마리 (yjj.TestBreach) */
	void DebugSpawnAtWall(int32 Unit, int32 Count);
	/** 두 성 체력의 합을 정하고 가득 채운다 (판 시작, 시험 yjj.TestWallHP) */
	void SetWallHP(float HP);
	/** 녹화용: 영웅이 대기 시간 없이 궁극기를 오른쪽으로 쓴다. 다른 스킬을 쓰는 중이면 false */
	bool DebugCastUltimate();
	/** 이번 판 영웅 (Heroes.csv) */
	const FYJJHeroDef& HeroDef() const { return YJJData::Heroes()[HeroIndex]; }
	/** 영웅 스킬 준비 (0 ~ 1, 없거나 영웅이 없으면 음수). 영웅 AI 가 알아서 쓴다. 걸음이 끝날 때 적어 둔 값 */
	float HeroSkillReady(int32 Index) const { return HeroSkillReadyNow.IsValidIndex(Index) ? HeroSkillReadyNow[Index] : -1.f; }
	/** 그 스킬 정의 (없으면 nullptr) */
	const FYJJSkillDef* HeroSkillDef(int32 Index) const;
	int32 NumHeroSkills() const { return HeroDef().Skills.Num(); }
	/** 카드를 고르는 중 (전장 조작을 막는다) */
	bool IsChoosing() const { return bCardPending; }
	float HeroHP() const;
	float HeroMaxHP() const;
	FVector2f HeroPos() const { return Horde.Hero() != INDEX_NONE ? Horde.Pos[Horde.Hero()] : FVector2f::ZeroVector; }
	/** 국자는 다음 한 번이 차오르기까지 */
	float CooldownLeft(EYJJSpell Spell) const;
	float CooldownMax(EYJJSpell Spell) const;
	float RallyLeft() const { return RallyTime; }
	/** 끓기 (Boil.csv): 적을 몰아 잡으면 오르고 시간이 지나면 식는다. 꽉 차면 FeverTime 초 동안 Fever */
	float Boil = 0.f;
	float FeverLeft = 0.f;
	/** 지금 끓기 단계 (Boil.csv 번호) */
	int32 BoilStage = 0;
	/** 1 + 그 주문 별에 찍은 수 */
	int32 SpellLevel(EYJJSpell Spell) const;
	FYJJSpellStats SpellNow(EYJJSpell Spell) const { return YJJData::SpellStats(Spell, SpellLevel(Spell)); }

	// ---- 특성 성좌 (판이 끝나도 남는다) ----
	int32 PerkCost() const;
	bool IsAllocated(int32 Perk) const { return PerkAllocated.IsValidIndex(Perk) && PerkAllocated[Perk] != 0; }
	/** 찍은 수 (주문 별은 여러 번, 나머지는 0 또는 1) */
	int32 PerkLevel(int32 Perk) const { return PerkAllocated.IsValidIndex(Perk) ? PerkAllocated[Perk] : 0; }
	int32 PerkMaxLevel(int32 Perk) const;
	bool IsReachable(int32 Perk) const;
	bool CanAllocate(int32 Perk) const;
	bool Allocate(int32 Perk);
	int32 NumAllocated() const { return PerksTaken; }
	/** 특성이 올린 비율 합 (Building = INDEX_NONE 이면 모든 병영 공통분만) */
	float Bonus(EYJJStat Stat, int32 Building) const;

	// ---- 국자 내려치기 (스킬 F3): 전장을 클릭하면 그 자리를 큰 국자로 쾅, 횟수가 차오른다 ----
	bool CanSmack() const { return !bGameOver && SmackCharge >= 1.f; }
	bool Smack(const FVector2f& Where);
	/** 지금 쓸 수 있는 횟수 (소수 = 다음 한 번이 차오르는 중) */
	float SmackCharges() const { return SmackCharge; }
	int32 SmackMax() const;
	/** HUD가 화면을 흔들고 0으로 (보스 등장·쓰러짐에만) */
	int32 ShakeRequests = 0;
	/** 이번 흔들림의 세기 배율 (궁극기만 크다) */
	float ShakePower = 1.f;

	// ---- 왕국의 마지막 냄비 (적의 뼈를 고아 군대를 먹인다, 이번 판 한정) ----
	/** 지금 국물 단계 (Broth.csv 번호, 뼈가 모자라면 INDEX_NONE) */
	int32 PotStage() const;
	float PotBones() const { return BonesInPot; }
	/** 다음 단계까지 필요한 뼈 (마지막 단계면 0) */
	float PotNextBones() const;
	/** 마지막 단계에서 끓어 넘치기까지 남은 시간 (마지막 단계가 아니면 음수) */
	float PotOverflowLeft() const;
	bool CanOpenPot() const { return !bGameOver && PotStage() != INDEX_NONE; }
	/** 뚜껑을 연다: Lane 길(INDEX_NONE = 가장 급한 길)에 국물 병사가 쏟아지고 지금 아군이 회복한다. 냄비는 비운다 */
	bool OpenPot(int32 Lane = INDEX_NONE);
	/** 적이 가장 깊이 들어온 길 */
	int32 PressedLane() const;
	/** 지금 단계로 열면 나오는 국물 병사 수 (못 열면 0) */
	int32 SoupSoldiers() const;
	/** 넣은 양념이 정한 국물 병사 종류들 (양념이 없으면 기본 하나) */
	void SoupKinds(TArray<int32>& OutUnits, float& OutCountScale) const;
	/** 뚜껑을 연 지 (HUD 뚜껑 들썩 연출, 음수면 연 적 없음) */
	float PotLidAge() const { return LidAge; }
	/** 끓어 넘친 지 (HUD 김 연출, 음수면 넘친 적 없음) */
	float PotOverflowAge() const { return OverflowAge; }
	int32 BrothServed() const { return Served; }
	int32 SoupPoured() const { return PouredTotal; }

	/** 말풍선 대화가 듣는 사건 (HUD가 가져가고 비운다) */
	TArray<FYJJBattleEvent> Events;

	// ---- 카드 (웨이브가 바뀔 때 국자로 셋을 떠서 1장, 이번 판 한정) ----
	bool bCardPending = false;
	float CardTimeLeft = 0.f;
	TArray<int32> CardOffer;
	/** 국자로 뜬 재료 등급 (CardOffer 와 같은 순서, CardGrades.csv 번호) */
	TArray<int32> CardOfferGrades;
	/** 카드를 새로 떠 올 때마다 1씩 (HUD 국자 연출이 처음부터 다시) */
	int32 CardOfferSerial = 0;
	/** 정비 시간이 끝나 저절로 고른 카드 (보여 주는 동안만, 아니면 INDEX_NONE) */
	int32 AutoPickChoice = INDEX_NONE;
	/** 저절로 고른 카드를 보여 줄 남은 실제 초 (0 이 되면 넣는다) */
	float AutoPickLeft = 0.f;
	/** AutoPickChoice 를 플레이어가 직접 골랐다 ('선택!', 아니면 '자동 선택!') */
	bool bPlayerPicked = false;
	TArray<int32> CardsTaken;
	/** 넣은 카드의 등급 (CardsTaken 과 같은 순서) */
	TArray<int32> CardGrades;
	bool PickCard(int32 Choice);
	/** 플레이어가 고른 카드: 자동 선택처럼 잠깐 보여 준 뒤 넣는다 (CardPlayerPickHold) */
	void ChooseCard(int32 Choice);
	/** 정비 시간 남은 초 (양념을 고르는 동안, 전투는 멈추지 않는다) */
	float RefitLeft() const { return bCardPending ? CardTimeLeft : 0.f; }
	/** 진지 칸 이웃 효과 합 (Synergies.csv) */
	float SynergyBonus(int32 PlotIndex, EYJJStat Stat) const;
	/** 진지 칸 바로 옆(위아래·좌우) 칸 번호, 없으면 INDEX_NONE */
	int32 PlotNeighbor(int32 PlotIndex, int32 Side) const;
	enum EPlotSide : int32 { PlotLeft, PlotRight, PlotUp, PlotDown, PlotSides };
	/** EPlotSide 마다 (열, 줄) 한 칸 */
	inline static const FIntPoint PlotSteps[PlotSides] = { FIntPoint(-1, 0), FIntPoint(1, 0), FIntPoint(0, -1), FIntPoint(0, 1) };
	/** 등급 배율을 곱한 카드 (능력치 전부 + GradeScale 이 가리키는 특수 효과 값) */
	static FYJJPerkDef GradedCard(int32 Card, int32 Grade);

	// ---- 판과 판 사이에서 넘어온 것 (전리품·도감·곰탕·오늘의 적) ----
	/** 이번 판 출전 병영 (Buildings 번호, 짓기 카드 순서) */
	TArray<int32> Loadout;
	/** 국자에 나올 수 있는 양념 (Cards 번호) */
	TArray<int32> CardPool;
	/** 공짜로 지을 수 있는 남은 수 */
	int32 FreeBuildsLeft = 0;
	/** 이번 판 곰탕 난이도 (이 스테이지를 이긴 수) */
	int32 Heat = 0;
	/** 오늘의 적 (Modifiers.csv 번호, 없으면 INDEX_NONE) */
	int32 Modifier = INDEX_NONE;
	/** 판 시작에 낸 대표 요리 (Recipes.csv 번호) */
	int32 Dish = INDEX_NONE;
	/** 이번 판에 처음 찾은 요리 (Recipes.csv 번호) */
	TArray<int32> NewRecipes;
	/** 이번 판에 모은 뼈 (냄비가 가득 차도 센다) */
	float BonesGathered = 0.f;
	/** 지난 판에서 넘어온 뼈 육수 */
	float StockBonesIn = 0.f;
	/** 지면 다음 판 냄비로 넘길 뼈 (이기면 0) */
	float StockBonesOut() const;
	/** 오늘의 적이 그 종류면 1 + 값, 아니면 1 */
	float ModifierScale(EYJJModifierKind Kind) const;
	/** 곰탕 단계마다 PerStep 씩 */
	float HeatScale(float PerStep) const { return 1.f + PerStep * Heat; }

	// ---- 상태 ----
	FYJJHorde Horde;
	TArray<FYJJPlot> Plots;
	TArray<FYJJEffect> Effects;
	/** HUD가 시체·피 연출에 쓰고 비운다 */
	TArray<FYJJDeath> RecentDeaths;
	/** HUD가 바닥에 그을음으로 굽고 비운다 (x, y, 반경) */
	TArray<FVector3f> RecentCraters;
	/** 소리 사건 (Sounds.csv 키). 게임 모드가 틀고 비운다 */
	TArray<FName> Sounds;

	int32 Stage = 0;
	/** 금화·영혼은 메모리에 숨겨 둔다 (Meta/YJJGuard.h) */
	FYJJGuardedNumber Gold = 0.0;
	FYJJGuardedNumber Souls = 0.0;
	/** 이번 판에 얻은 영혼 (결과 창) */
	double SoulsEarned = 0.0;
	int32 Level = 1;   // 지금 웨이브 (1부터)
	float LevelTime = 0.f;
	float Time = 0.f;
	int32 Kills = 0;
	/** 이번 판에 쓰러진 아군 병사 (영웅·진지 빼고) 와 나온 에이스 수 (도감 누적) */
	int32 Fallen = 0;
	int32 AcesSpawned = 0;
	/** 이번 판 가장 많이 잡은 에이스 (결과 창 "오늘의 에이스". Tag 0 = 없음) */
	int32 BestAceTag = 0;
	/** 시험: 에이스가 나올 확률을 이만큼까지 올린다 (yjj.TestAce) */
	float TestAceChance = 0.f;
	int32 BestAceType = INDEX_NONE;
	int32 BestAceKills = 0;
	/** 판 끝까지 살아남은 에이스까지 셌다 (결과 창) */
	void NoteAliveAces();
	/** 아군 가장 앞줄이 밀고 나간 만큼 금화·영혼 배율 (1 ~ 1+FrontBonusMax) */
	float FrontBonus = 1.f;
	int32 Spawned[static_cast<int32>(EYJJTeam::Count)] = { 0, 0 };
	bool bGameOver = false;
	bool bVictory = false;
	/** 이겼지만 마무리 연출 중 (적이 다 쓰러졌고 VictoryDelay 뒤에 결과) */
	bool bEnding = false;
	/** 이번 판 별 (이겼을 때 성벽 체력 비율로 1~3, 지면 0) */
	int32 Stars = 0;
	/** 성마다 체력 (0이면 무너진다)·막 맞은 깜빡임 */
	float CastleHP[YJJCastle::Count] = {};
	float CastleFlash[YJJCastle::Count] = {};
	/** 한 채의 처음 체력 */
	float CastleMaxHP() const { return WallMaxHP / YJJCastle::Count; }
	/** 성 체력 합: 0이 되면 (둘 다 무너지면) 패배 */
	float WallHP = 0.f;
	float WallMaxHP = 0.f;
	/** 성이 맞은 만큼 깎고, 무너지면 와르르. 둘 다 무너지면 패배 */
	void TickCastles(float Dt);
	/** 영웅이 쓰러지면 이만큼 뒤 성문 앞에서 다시 */
	float HeroRespawnLeft = 0.f;
	/** 보스가 쓰러질 때 잠깐 느리게 (게임 모드가 배속에 곱한다) */
	float TimeScale() const;
	/** 실제 시간으로 흐르는 연출 (멈칫). 게임 모드가 프레임마다 */
	void TickRealTime(float RealDeltaSeconds);
	float FieldWidth = 0.f;
	float FieldHeight = 0.f;
	float CampEdgeX = 0.f;

	int32 NumWaves() const;
	/** 지금 웨이브 게이지 길이 (마지막 웨이브면 0) */
	float WaveDuration() const;
	/** 다음 웨이브를 지금 부를 수 있나 */
	bool CanCallWave() const;
	/** 다음 웨이브를 일찍 부른다: 남은 게이지만큼 금화 */
	void CallWave();
	/** 반격 남은 시간 (방어선을 깬 직후) */
	float CounterLeft = 0.f;
	/** 총공세: 몇 번째인지, 예고 남은 시간, 이어지는 남은 시간 */
	int32 AssaultCount = 0;
	float AssaultWarn = 0.f;
	float AssaultLeft = 0.f;
	/** 총공세를 할수록 커지는 적 체력·생산 배율 */
	float AssaultScale() const;
	// ---- 보스 연출 ----
	/** 등장 연출 남은 시간 (실제 초) */
	float BossIntroLeft = 0.f;
	EYJJBossBeat BossBeat = EYJJBossBeat::Rest;
	/** 비명이 얼마나 커졌나 (0 ~ 1, 발구르기가 이어질수록) */
	float BossFury() const;
	// ---- 영웅 직접 조종 ----
	/** 누르고 있는 방향 (길이 0 이면 손을 뗐다) */
	void SteerHero(const FVector2f& Stick) { HeroStick = Stick; }
	/** 그 자리로 보낸다: 가서 한동안 지킨다 */
	bool SendHero(const FVector2f& Where);
	/** 직접 조종 중 (잠시 손을 떼도 HeroManualTime 동안은 그대로) */
	bool IsHeroManual() const { return bHeroOrdered || HeroManualLeft > 0.f; }
	/** 가는 중이면 그 자리 */
	bool HeroGoal(FVector2f& Out) const { Out = HeroGuard; return bHeroOrdered; }
	/** 다시 스스로 움직이게 한다 */
	void ReleaseHero() { bHeroOrdered = false; HeroManualLeft = 0.f; }
	/** 세 길 합쳐 무너진 방어선 겹 수 */
	int32 TotalBroken = 0;
	/** 길 형세 (걸음 사이에 센다) */
	FYJJLaneStats Lanes[YJJLane::Count];
	/** 그 길에 아직 서 있는 방어선이 있나 */
	bool LaneOpen(int32 Lane) const;
	/** 영웅이 지키는 길 */
	int32 HeroLane = 1;
	const FYJJStageDef& StageDef() const;

private:
	void TickPlots(float Dt);
	/** 솥단지 투석대: 닿는 거리 안에서 적이 가장 빽빽한 곳에 국물을 던진다 (적이 없으면 false) */
	bool ThrowSoup(int32 PlotIndex);
	void TickEnemies(float Dt);
	void TickEffects(float Dt);
	void CollectRewards();
	/** 막 나온 병사를 드물게 에이스로 (체력·공격력 배율, 이름) */
	void RollAce(int32 Slot);
	void NoteAce(int32 Tag, int32 Type, int32 LifeKills);
	void CheckVictory();
	void StartLevel(int32 NewLevel);
	/** 그 길의 살아 있는 맨 앞 겹 뒤에서 (그 길이 비었으면 가까운 열린 길) */
	void SpawnEnemy(int32 Unit, int32 Lane);
	int32 SpawnEnemyAt(int32 Unit, const FVector2f& Pos, float HPScale = 1.f);
	/** 지금 적 체력 배율 (웨이브·스테이지·곰탕·오늘의 적·늘어짐) */
	float EnemyHPScale() const;
	/** 스테이지 진지 표로 방어선을 세우고 길·겹을 매긴다 */
	void SetupLines();
	/** 진지 유닛이 쓰러진 자리 → 그 소품을 쓰러뜨리고, 겹이 다 무너졌으면 다음 일 */
	void PropDown(const FVector2f& Where);
	/** 가장 가까운 열린 길 (다 비었으면 그대로) */
	int32 OpenLaneNear(int32 Lane) const;
	/** 총공세·돌격 엘리트·보스 연출 (YJJBattleDrama.cpp) */
	void TickAssault(float Dt);
	void TickChargerCall(float Dt);
	void BeginBossShow(int32 Slot);
	void TickBossShow(float Dt);
	/** 땅 울림 하나: 피해·고리·흔들림·소리 */
	void BossQuake(float Radius, float Damage, float Impact, float Time, float Shake, const FName& Sound);
	/** 보스 둘레에서 아군이 가장 빽빽한 자리 */
	FVector2f BossLeapSpot(const FVector2f& From);
	void TickHeroControl(float Dt);
	float AssaultNext = 0.f;
	float ChargerTimer = 0.f;
	int32 ChargerTurn = 0;
	float BossBeatLeft = 0.f;
	int32 BossStompCount = 0;
	FVector2f HeroStick = FVector2f::ZeroVector;
	FVector2f HeroGuard = FVector2f::ZeroVector;
	bool bHeroOrdered = false;
	float HeroGoTime = 0.f;
	float HeroManualLeft = 0.f;
	/** 발구르기마다 커지는 비명 (Sounds.csv) */
	inline static const FName BossScreams[] = { TEXT("BossScream1"), TEXT("BossScream2"), TEXT("BossScream3"), TEXT("BossScream4") };
	inline static const FName SoundBossLeap = TEXT("BossLeap");
	inline static const FName SoundBossSlam = TEXT("BossSlam");
	inline static const FName SoundChargerWarn = TEXT("ChargerWarn");
	inline static const FName SoundChargerStep = TEXT("ChargerStep");
	inline static const FName SoundArmorBreak = TEXT("ArmorBreak");
	inline static const FName SoundAssault = TEXT("Assault");
	/** 영웅 길 고르기 (걸음 사이) */
	void TickHeroLane(float Dt);
	void OfferCards();
	/** CardGrades.csv Weight 로 재료 등급 하나 */
	int32 RollCardGrade();
	void TickNecro(float Dt);
	/** 끓기: 이번 틱 처치로 오르고 단계 Decay 만큼 식는다, 꽉 차면 Fever */
	void TickBoil(float Dt);
	/** 지금 끓기 단계의 배율 (단계 데이터가 없으면 1) */
	float BoilScale(float FYJJBoilStage::* Field) const;
	void TickPot(float Dt);
	void AddEvent(EYJJTalkTrigger Trigger, int32 Unit = INDEX_NONE);
	void ApplySpecialDef(const FYJJPerkDef& Def, TArray<FYJJUnitSpecial>& Specials);
	void SpawnHero();
	FYJJSpawnStats PlayerStats(int32 Building, int32 BuildingLevel, int32 PlotIndex = INDEX_NONE) const;
	FYJJEffect& AddEffect(EYJJEffectKind Kind, const FVector2f& Pos, float Life, float Radius, float Power = 0.f);
	void CastMeteor(const FYJJSpellStats& Stats, const FVector2f& Target, float Power);
	void DropMeteor(const FVector2f& Pos, float Delay, float Radius, float Damage, float BurnPower, float BurnTime);
	void CastRally(const FYJJSpellStats& Stats, float Power);
	/** 병영 병사 Count 명을 진지 끝에서 바로 내보낸다 (값 없이) */
	void SpawnSquad(int32 Building, int32 Count);
	void ApplyPerk(int32 Perk);
	void RecomputeHero();
	/** 찍힌 중간 별로 유닛 종류별 특수 효과와 판 단위 효과를 다시 계산 */
	void RebuildSpecials();
	void Finish(bool bWon);
	/** 냄비에 뼈 (마지막 단계에서는 더 들어가지 않는다, 모은 수는 센다) */
	void AddBones(float Amount);
	/** 진지 칸 잠금·출전 병영·양념 통·곰탕·오늘의 적 (Reset 첫머리) */
	void ApplyMeta(const FYJJProgress& Progress);

	/** 아는 요리 (저장된 것 + 이번 판에 찾은 것) */
	TArray<FName> KnownRecipes;
	/** 이웃 효과 배율 (전리품 "이웃사촌") */
	float SynergyScale = 1.f;
	TArray<uint8> PerkAllocated;
	int32 PerksTaken = 0;
	/** [능력치][0 = 공통, 1+ = 병영 번호+1] */
	TArray<float> Mods;
	TArray<float> EnemyCarry;   // 몬스터별 소수 생산 누적
	float HordeUnpaid = 0.f;    // 물결 압박으로 더 나온 적 수 (이만큼은 처치 보상을 HordeReward 배로)
	float Cooldowns[static_cast<int32>(EYJJSpell::Count)] = {};
	float RallyTime = 0.f;
	/** 최근 처치 속도 (초당, BoilRateTau 로 길게 고른 값) */
	float KillRateAvg = 0.f;
	/** 끓기에 이미 넣은 처치 수 */
	int32 BoilKillsSeen = 0;
	/** 지금 함성의 공격 속도 배율 (함성 Lv) */
	float RallyAttack = 1.f;
	FRandomStream Random;

	// 판 단위 특수 효과 (중간 별)
	float HeroRegenBonus = 0.f;
	float GoldBurstChance = 0.f;
	float GoldBurstMult = 1.f;
	float SoulBurstChance = 0.f;
	float SoulBurstMult = 1.f;
	float MeteorTwiceDelay = 0.f;
	float RallyHealFraction = 0.f;

	float SmackCharge = 0.f;
	inline static const FName SoundSmack = TEXT("Smack");
	inline static const FName SoundThrow = TEXT("Swing");
	inline static const FName SoundWallBreak = TEXT("WallBreak");
	inline static const FName SoundSwing = TEXT("Swing");

	// 냄비
	float BonesInPot = 0.f;
	float OverflowTime = 0.f;
	float LidAge = -1.f;
	float OverflowAge = -1.f;
	// 방어선·진지 (적은 길마다 살아 있는 맨 앞 겹 뒤에서 나온다, 다 무너지면 승리)
	TArray<FYJJLineProp> LineProps;
	/** 아군 전선이 한참 지나친 채 남은 진지 (LineProps 번호, 없으면 INDEX_NONE). 부서질 때까지 그대로 */
	int32 LeftBehind = INDEX_NONE;
	void TickLeftBehind();
	int32 LaneLayers[YJJLane::Count] = {};
	int32 LaneBroken[YJJLane::Count] = {};
	float LastBreakTime = 0.f;
	float HeroLaneTimer = 0.f;
	/** 길마다 물결 압박 몫 (체력) */
	float LaneHordeCarry[YJJLane::Count] = {};
	// 영웅 돌격
	float ChargeCooldown = 0.f;
	/** 영웅 AI: 스킬·돌격을 하나 쓰면 이 시간 동안 다른 것도 안 쓴다 */
	float HeroSkillGapLeft = 0.f;
	bool bChargeQueued = false;
	FVector2f ChargeTarget = FVector2f::ZeroVector;
	// 영웅 큰 스킬
	/** 영웅 AI: 적 수·강함을 보고 스킬·돌격을 고른다 (걸음 사이, 게임 스레드) */
	void TickHeroAI();
	/** 그 스킬을 지금 쓰면 좋은가 (Kind 별 판단) */
	bool HeroSkillFits(const FYJJSkillDef& Skill, float Dir, int32 Need) const;
	int32 HeroIndex = 0;
	/** 스킬로 둘레에 졸개를 부른다 (내 편은 병영 능력치, 적 편은 그 판 적 능력치) */
	void SummonAround(const FYJJSkillDef& Skill, const FVector2f& Center, EYJJTeam InTeam);
	TArray<float> HeroSkillReadyNow;
	void HandleSkillEvents();
	// 맞붙은 전선 먼지
	float ClashTimer = 0.f;
	int32 Served = 0;
	int32 PouredTotal = 0;
	/** 쏟아지는 중인 국물 (길, 남은 수, 초당 수) */
	struct FPour
	{
		FVector2f Pos = FVector2f::ZeroVector;
		int32 Left = 0;
		float Rate = 0.f;
		float Carry = 0.f;
		/** 요리가 되는 양념 둘을 넣었고 마지막 단계면 장군이 앞장선다 */
		bool bGeneral = false;
	};
	TArray<FPour> Pours;
	void TickPours(float Dt);
	/** 이번 판 양념 둘이 요리가 되나 */
	bool HasRecipe() const;
	/** 국물 병사 하나를 그 자리에서 튀어나오게 한다 */
	void SpawnSoup(int32 Unit, const FVector2f& Where);
	/** 고르는 중에 또 겹이 무너지면 밀어 둔다 */
	int32 CardsQueued = 0;
	bool bHeroLowSaid = false;
	int32 LastPotStage = INDEX_NONE;
	float EndTimer = 0.f;
	float SlowMoLeft = 0.f;
	/** 큰 스킬이 맞은 순간 멈칫 (실제 시간으로 줄어든다) */
	float HitStopLeft = 0.f;

	// 강령술: 쓰러진 자리 (오래된 것부터 덮어쓴다)
	TArray<FVector2f> Corpses;
	int32 CorpseCursor = 0;
	float NecroTimer = 0.f;

	int32 ModIndex(EYJJStat Stat, int32 Column) const;

	static constexpr uint32 RandomSeed = 7742u;
	/** 양념이 없을 때 국물 병사·요리가 있을 때 앞장서는 장군 (Units.csv) */
	inline static const FName SoupDefaultId = TEXT("SoupGrunt");
	inline static const FName SoupGeneralId = TEXT("General");
	static constexpr float BossEffectRadiusScale = 2.f;
	/** 영웅 길 고르기 무게: 보스·미니 보스가 있는 길 > 엘리트 > 적 앞줄이 성벽에 가까운 길 (거리보다 훨씬 크게) */
	static constexpr float HeroBossWeight = 100000.f;
	static constexpr float HeroEliteWeight = 10000.f;
	static constexpr float Half = 0.5f;
	static constexpr float Twice = 2.f;
	/** 별 수: 성벽 체력이 StarThreeHealth 이상 / StarTwoHealth 이상 / 그 밖 */
	static constexpr int32 StarsBest = 3;
	static constexpr int32 StarsGood = 2;
	static constexpr int32 StarsMin = 1;
	/** 패배 시험(yjj.TestBreach): 성벽 앞 적이 퍼지는 높이 (전장 높이 비율) */
	static constexpr float TestBreachBandMin = 0.2f;
	static constexpr float TestBreachBandMax = 0.8f;
	/** 특성 특수 효과를 받는 유닛 종류 수 어림 (배열 미리 잡기) */
	static constexpr int32 InlineSpecialTargets = 16;
	/** 영웅 AI 스킬 고르는 순서: 소환(수가 밀림) → 근거리(강한 적·앞에 몰림) → 범위(둘레에 몰림) → 원거리 */
	static constexpr EYJJSkillKind HeroSkillOrder[] = { EYJJSkillKind::Summon, EYJJSkillKind::Front, EYJJSkillKind::Area, EYJJSkillKind::Ranged };

	// 소리 사건 키 (Sounds.csv Name)
	inline static const FName SoundHit = TEXT("Hit");
	inline static const FName SoundArrow = TEXT("Arrow");
	inline static const FName SoundDeath = TEXT("Death");
	inline static const FName SoundRescue = TEXT("Rescue");
	inline static const FName SoundRaise = TEXT("Raise");
	inline static const FName SoundVictory = TEXT("Victory");
	inline static const FName SoundDefeat = TEXT("Defeat");
	inline static const FName SoundMeteorFall = TEXT("MeteorFall");
	inline static const FName SoundMeteorBoom = TEXT("MeteorBoom");
	inline static const FName SoundRally = TEXT("Rally");
	inline static const FName SoundHeroVoice = TEXT("Voice_Hero");
	inline static const FName SoundBossAppear = TEXT("BossAppear");
	inline static const FName SoundCard = TEXT("Card");
	inline static const FName SoundBuild = TEXT("Build");
	inline static const FName SoundUpgrade = TEXT("Upgrade");
	inline static const FName SoundBuy = TEXT("Buy");
	inline static const FName SoundPromote = TEXT("Promote");
	inline static const FName SoundAce = TEXT("Ace");
	inline static const FName SoundAceFallen = TEXT("AceFallen");
	inline static const FName SoundPotOpen = TEXT("PotOpen");
	inline static const FName SoundPotOverflow = TEXT("PotOverflow");
	inline static const FName SoundBoilUp = TEXT("BoilUp");
	inline static const FName SoundFever = TEXT("Fever");
	inline static const FName SoundRecipe = TEXT("Recipe");
	inline static const FName SoundCardShow = TEXT("CardShow");
	inline static const FName SoundCardPick = TEXT("CardPick");
	inline static const FName SoundSpend = TEXT("Spend");
};
