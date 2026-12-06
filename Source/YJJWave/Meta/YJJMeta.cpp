#include "Meta/YJJMeta.h"
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Algo/Count.h"

float YJJMeta::LootTotal(const FYJJProgress& Progress, EYJJLootKind Kind)
{
	float Sum = 0.f;
	for (const FName& Id : Progress.Loot)
	{
		const int32 Index = YJJData::LootIndex(Id);
		if (Index != INDEX_NONE && YJJData::Loot()[Index].Kind == Kind)
		{
			Sum += YJJData::Loot()[Index].Value;
		}
	}
	return Sum;
}

int32 YJJMeta::LootTimes(const FYJJProgress& Progress, int32 Loot)
{
	return YJJData::Loot().IsValidIndex(Loot) ? static_cast<int32>(Algo::Count(Progress.Loot, YJJData::Loot()[Loot].Id)) : 0;
}

bool YJJMeta::IsBuildingOpen(const FYJJProgress& Progress, int32 Building)
{
	return YJJData::Buildings().IsValidIndex(Building) && (!YJJData::Building(Building).bLocked || Progress.OpenBuildings.Contains(YJJData::Building(Building).Id));
}

bool YJJMeta::IsCardOpen(const FYJJProgress& Progress, int32 Card)
{
	return YJJData::Cards().IsValidIndex(Card) && (!YJJData::Cards()[Card].bLocked || Progress.OpenCards.Contains(YJJData::Cards()[Card].Id));
}

int32 YJJMeta::StageHeat(const FYJJProgress& Progress, int32 Stage)
{
	return Progress.Heat.IsValidIndex(Stage) ? Progress.Heat[Stage] : 0;
}

TArray<FYJJLootOffer> YJJMeta::RollLoot(const FYJJProgress& Progress, FRandomStream& Random, int32 Count)
{
	// 받을 수 있는 후보: 최대 횟수 전, 열 것이 남은 것 (여는 것은 지금 정해 둔다)
	TArray<FYJJLootOffer> Pool;
	TArray<float> Weights;
	for (int32 Loot = 0; Loot < YJJData::Loot().Num(); ++Loot)
	{
		const FYJJLootDef& Def = YJJData::Loot()[Loot];
		if (Def.Weight <= 0.f || (Def.Max > 0 && LootTimes(Progress, Loot) >= Def.Max))
		{
			continue;
		}
		FYJJLootOffer Offer;
		Offer.Loot = Loot;
		if (Def.Kind == EYJJLootKind::Plot && OpenPlotCount(Progress) >= PlotOrder().Num())
		{
			continue;
		}
		if (Def.Kind == EYJJLootKind::Seasoning || Def.Kind == EYJJLootKind::Barracks)
		{
			TArray<int32> Closed;
			const int32 Num = Def.Kind == EYJJLootKind::Seasoning ? YJJData::Cards().Num() : YJJData::Buildings().Num();
			for (int32 Index = 0; Index < Num; ++Index)
			{
				if (Def.Kind == EYJJLootKind::Seasoning ? !IsCardOpen(Progress, Index) : !IsBuildingOpen(Progress, Index))
				{
					Closed.Add(Index);
				}
			}
			if (Closed.Num() == 0)
			{
				continue;
			}
			Offer.Target = Closed[Random.RandHelper(Closed.Num())];
		}
		Pool.Add(Offer);
		Weights.Add(Def.Weight);
	}
	TArray<FYJJLootOffer> Out;
	while (Out.Num() < Count && Pool.Num() > 0)
	{
		float Total = 0.f;
		for (const float Weight : Weights)
		{
			Total += Weight;
		}
		float Roll = Random.FRand() * Total;
		int32 Pick = Pool.Num() - 1;
		for (int32 Index = 0; Index < Pool.Num(); ++Index)
		{
			Roll -= Weights[Index];
			if (Roll < 0.f)
			{
				Pick = Index;
				break;
			}
		}
		Out.Add(Pool[Pick]);
		Pool.RemoveAt(Pick);
		Weights.RemoveAt(Pick);
	}
	return Out;
}

void YJJMeta::ApplyLoot(FYJJProgress& Progress, const FYJJLootOffer& Offer)
{
	if (!YJJData::Loot().IsValidIndex(Offer.Loot))
	{
		return;
	}
	const FYJJLootDef& Def = YJJData::Loot()[Offer.Loot];
	Progress.Loot.Add(Def.Id);
	if (Def.Kind == EYJJLootKind::Seasoning && YJJData::Cards().IsValidIndex(Offer.Target))
	{
		Progress.OpenCards.AddUnique(YJJData::Cards()[Offer.Target].Id);
	}
	else if (Def.Kind == EYJJLootKind::Barracks && YJJData::Buildings().IsValidIndex(Offer.Target))
	{
		const FName Id = YJJData::Building(Offer.Target).Id;
		Progress.OpenBuildings.AddUnique(Id);
		// 출전 칸이 비어 있으면 바로 넣는다
		if (LoadoutIndices(Progress).Num() < FMath::RoundToInt(YJJData::Tune().LoadoutSlots))
		{
			ToggleLoadout(Progress, Offer.Target);
		}
	}
}

FString YJJMeta::LootName(const FYJJLootOffer& Offer)
{
	return YJJData::Loot().IsValidIndex(Offer.Loot) ? YJJLoc::Get(*YJJData::Loot()[Offer.Loot].NameKey) : FString();
}

FString YJJMeta::LootDesc(const FYJJLootOffer& Offer)
{
	if (!YJJData::Loot().IsValidIndex(Offer.Loot))
	{
		return FString();
	}
	const FYJJLootDef& Def = YJJData::Loot()[Offer.Loot];
	switch (Def.Kind)
	{
	case EYJJLootKind::Seasoning:
		return YJJLoc::Format(*Def.DescKey, { YJJData::Cards().IsValidIndex(Offer.Target) ? YJJLoc::Get(*YJJData::Cards()[Offer.Target].NameKey) : FString() });
	case EYJJLootKind::Barracks:
		return YJJLoc::Format(*Def.DescKey, { YJJData::Buildings().IsValidIndex(Offer.Target) ? YJJLoc::Get(*YJJData::Building(Offer.Target).NameKey) : FString() });
	case EYJJLootKind::Synergy:
		return YJJLoc::Format(*Def.DescKey, { FMath::RoundToInt(Def.Value * Percent) });
	default:
		return YJJLoc::Format(*Def.DescKey, { FMath::RoundToInt(Def.Value) });
	}
}

TArray<int32> YJJMeta::PlotOrder()
{
	const FYJJTuning& T = YJJData::Tune();
	const int32 Columns = FMath::Max(T.PlotColumns, 1);
	const int32 Count = Columns * FMath::Max(T.PlotRows, 0);
	const float MidRow = (T.PlotRows - 1) * Half;
	TArray<TPair<float, int32>> Scored;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const int32 Row = Index / Columns;
		const int32 Column = Index % Columns;
		// 성문(오른쪽 끝 열) 쪽, 가운데 줄부터
		const float Score = FMath::Abs(Row - MidRow) * T.PlotUnlockRowWeight + (Columns - 1 - Column) + Index * PlotOrderTieBreak;
		Scored.Emplace(Score, Index);
	}
	Scored.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
	TArray<int32> Order;
	for (const TPair<float, int32>& Entry : Scored)
	{
		Order.Add(Entry.Value);
	}
	return Order;
}

int32 YJJMeta::OpenPlotCount(const FYJJProgress& Progress)
{
	return FMath::Min(FMath::RoundToInt(YJJData::Tune().StartPlots + LootTotal(Progress, EYJJLootKind::Plot)), YJJData::Tune().PlotColumns * YJJData::Tune().PlotRows);
}

int32 YJJMeta::TodayModifier(int32 Stage, int32 Heat)
{
	const TConstArrayView<FYJJModifierDef> Mods = YJJData::Modifiers();
	if (Heat < FMath::RoundToInt(YJJData::Tune().ModifierMinHeat) || Mods.Num() == 0)
	{
		return INDEX_NONE;
	}
	const int32 Day = static_cast<int32>(FDateTime::Now().GetDate().GetTicks() / ETimespan::TicksPerDay);
	FRandomStream Random(Day * DaySeedPrime + Stage);
	float Total = 0.f;
	for (const FYJJModifierDef& Def : Mods)
	{
		Total += Def.Weight;
	}
	float Roll = Random.FRand() * Total;
	for (int32 Index = 0; Index < Mods.Num(); ++Index)
	{
		Roll -= Mods[Index].Weight;
		if (Roll < 0.f)
		{
			return Index;
		}
	}
	return Mods.Num() - 1;
}

TArray<int32> YJJMeta::LoadoutIndices(const FYJJProgress& Progress)
{
	const int32 Slots = FMath::Max(FMath::RoundToInt(YJJData::Tune().LoadoutSlots), 1);
	TArray<int32> Out;
	for (const FName& Id : Progress.Loadout)
	{
		const int32 Index = YJJData::BuildingIndex(Id);
		if (IsBuildingOpen(Progress, Index) && Out.Num() < Slots)
		{
			Out.AddUnique(Index);
		}
	}
	// 비면 (저장된 것이 없거나 다 못 쓰게 됐으면) 열린 병영 앞에서부터 칸 수까지
	const bool bFallback = Out.Num() == 0;
	for (int32 Index = 0; bFallback && Index < YJJData::Buildings().Num() && Out.Num() < Slots; ++Index)
	{
		if (IsBuildingOpen(Progress, Index))
		{
			Out.Add(Index);
		}
	}
	return Out;
}

void YJJMeta::ToggleLoadout(FYJJProgress& Progress, int32 Building)
{
	if (!IsBuildingOpen(Progress, Building))
	{
		return;
	}
	TArray<int32> Now = LoadoutIndices(Progress);
	if (Now.Contains(Building))
	{
		if (Now.Num() > 1)
		{
			Now.Remove(Building);
		}
	}
	else if (Now.Num() < FMath::Max(FMath::RoundToInt(YJJData::Tune().LoadoutSlots), 1))
	{
		Now.Add(Building);
	}
	else
	{
		Now.Last() = Building;
	}
	Progress.Loadout.Reset();
	for (const int32 Index : Now)
	{
		Progress.Loadout.Add(YJJData::Building(Index).Id);
	}
}
