#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Meta/YJJProgress.h"
#include "Sim/YJJWaveTypes.h"

/** 판 끝 전리품 후보 하나 (무엇을 열지는 고르기 전에 정해 둔다) */
struct FYJJLootOffer
{
	int32 Loot = INDEX_NONE;     // Loot.csv 번호
	int32 Target = INDEX_NONE;   // 양념·병영 전리품이 여는 것 (Cards.csv / Buildings.csv 번호)
};

/** 판과 판 사이 규칙: 전리품 · 진지 칸 여는 순서 · 출전 병영 · 오늘의 적 */
namespace YJJMeta
{
	/**
	 * 후보 Count 개: 그 스테이지 고유 전리품 중 아직 못 받은 것을 먼저 다 넣고, 남는 자리는 공용 전리품에서
	 * (받을 수 없는 것은 빼고 Weight 비율로, 같은 것 두 번 없이)
	 */
	YJJWAVE_API TArray<FYJJLootOffer> RollLoot(const FYJJProgress& Progress, int32 Stage, FRandomStream& Random, int32 Count);
	/** 고유 전리품을 이미 받았나 (받은 기록이 있거나, 여는 양념·병영이 이미 열렸으면) */
	YJJWAVE_API bool IsTrophyTaken(const FYJJProgress& Progress, int32 Loot);
	/** 그 스테이지 고유 전리품: 받은 수와 전체 수 */
	YJJWAVE_API void StageTrophies(const FYJJProgress& Progress, int32 Stage, int32& OutTaken, int32& OutTotal);
	/** 어느 스테이지 고유 전리품이 여는 양념·병영인가 (공용 무작위 후보에서 뺀다) */
	YJJWAVE_API bool IsStageTarget(EYJJLootKind Kind, int32 Target);
	YJJWAVE_API void ApplyLoot(FYJJProgress& Progress, const FYJJLootOffer& Offer);
	/** 전리품 이름 (Localization) */
	YJJWAVE_API FString LootName(const FYJJLootOffer& Offer);
	/** 전리품 그림 (여는 양념·병영이 정해졌으면 그 그림) */
	YJJWAVE_API int32 LootIcon(const FYJJLootOffer& Offer);
	/** 전리품 설명 (무엇을 여는지까지) */
	YJJWAVE_API FString LootDesc(const FYJJLootOffer& Offer);
	/** 진지 칸을 여는 순서 (가운데 줄 · 성문 쪽 열부터) */
	YJJWAVE_API TArray<int32> PlotOrder();
	/** 열린 진지 칸 수 */
	YJJWAVE_API int32 OpenPlotCount(const FYJJProgress& Progress);
	/** 오늘 그 스테이지에 붙는 적 변화 (곰탕이 ModifierMinHeat 아래면 INDEX_NONE) */
	YJJWAVE_API int32 TodayModifier(int32 Stage, int32 Heat);
	/** 출전 병영 번호 (저장된 Loadout 중 열린 것, 비면 열린 병영 앞에서부터 LoadoutSlots 개) */
	YJJWAVE_API TArray<int32> LoadoutIndices(const FYJJProgress& Progress);
	YJJWAVE_API bool IsBuildingOpen(const FYJJProgress& Progress, int32 Building);
	/** 영웅은 스테이지를 하나 깰 때마다 하나씩 (Heroes.csv 순서). 첫 영웅은 처음부터 */
	YJJWAVE_API bool IsHeroOpen(const FYJJProgress& Progress, int32 Hero);
	/** 이 영웅이 오는 스테이지 (그 스테이지를 깨면, 1부터) */
	inline int32 HeroOpenStage(int32 Hero) { return Hero; }
	YJJWAVE_API bool IsCardOpen(const FYJJProgress& Progress, int32 Card);
	/** 그 종류 전리품 Value 합 */
	YJJWAVE_API float LootTotal(const FYJJProgress& Progress, EYJJLootKind Kind);
	YJJWAVE_API int32 LootTimes(const FYJJProgress& Progress, int32 Loot);
	YJJWAVE_API int32 StageHeat(const FYJJProgress& Progress, int32 Stage);
	/** 출전 병영에 넣거나 뺀다 (꽉 찼으면 마지막 칸을 바꾼다, 하나는 남긴다) */
	YJJWAVE_API void ToggleLoadout(FYJJProgress& Progress, int32 Building);
	/** 오늘의 적 씨앗: 날짜 번호 × 이것 + 스테이지 */
	inline constexpr int32 DaySeedPrime = 7919;
	/** 진지 칸 순서 점수: 같은 점수면 번호 순 (작은 수를 더해 가른다) */
	inline constexpr float PlotOrderTieBreak = 0.001f;
	/** 진지 칸 여는 순서: 열 > 길 안 줄 > 길 (가운데 0, 위 1, 아래 2) */
	inline constexpr float PlotOrderColumnWeight = 100.f;
	inline constexpr float PlotOrderRowWeight = 10.f;
	inline constexpr float LaneOpenRank[] = { 1.f, 0.f, 2.f };
	inline constexpr float Percent = 100.f;
	inline constexpr float Half = 0.5f;
}
