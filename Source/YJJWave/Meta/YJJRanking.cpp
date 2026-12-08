#include "Meta/YJJRanking.h"
#include "Kismet/GameplayStatics.h"
#include "YJJWave.h"
#include "Data/YJJGameData.h"
#include "Meta/YJJGuard.h"
#include "Meta/YJJWaveSave.h"
#include "Sim/YJJBattle.h"

FString UYJJRankingSave::SignedContent() const
{
	FString Content;
	for (const FYJJRankBoard& Board : Boards)
	{
		for (const FYJJRankEntry& Entry : Board.Entries)
		{
			Content += FString::Printf(TEXT("%lld,%d,%d,%d,%d,%d,%s,%lld;"), Entry.Score, Entry.Kills, Entry.Stars, Entry.Heat, Entry.bVictory ? 1 : 0, Entry.Seconds, *Entry.Hero.ToString(), Entry.When);
		}
		Content += TEXT("|");
	}
	return Content;
}

FString FYJJLocalRanking::SlotName()
{
	return UYJJWaveSave::SlotName() + SlotSuffix;
}

void FYJJLocalRanking::EnsureLoaded()
{
	if (bLoaded)
	{
		return;
	}
	bLoaded = true;
	const UYJJRankingSave* Save = Cast<UYJJRankingSave>(UGameplayStatics::LoadGameFromSlot(SlotName(), UserIndex));
	if (Save && Save->Signature != YJJGuard::Sign(Save->SignedContent()))
	{
		UE_LOG(LogYJJWave, Warning, TEXT("[Rank] %s: 서명이 안 맞는다 (파일을 고쳤다). 기록을 비운다"), *SlotName());
		Save = nullptr;
	}
	if (Save)
	{
		Boards = Save->Boards;
	}
}

void FYJJLocalRanking::Store() const
{
	UYJJRankingSave* Save = Cast<UYJJRankingSave>(UGameplayStatics::CreateSaveGameObject(UYJJRankingSave::StaticClass()));
	Save->Boards = Boards;
	Save->Signature = YJJGuard::Sign(Save->SignedContent());
	UGameplayStatics::SaveGameToSlot(Save, SlotName(), UserIndex);
}

int32 FYJJLocalRanking::Submit(int32 Stage, const FYJJRankEntry& Entry)
{
	// 변조가 보인 판은 올리지 않는다
	if (Stage < 0 || YJJGuard::Tampered())
	{
		return INDEX_NONE;
	}
	EnsureLoaded();
	if (Boards.Num() <= Stage)
	{
		Boards.SetNum(Stage + 1);
	}
	TArray<FYJJRankEntry>& Entries = Boards[Stage].Entries;
	// 같은 점수면 먼저 낸 기록이 위
	int32 Place = 0;
	while (Place < Entries.Num() && Entries[Place].Score >= Entry.Score)
	{
		++Place;
	}
	const int32 Size = FMath::Max(1, FMath::RoundToInt(YJJData::Tune().RankSize));
	if (Place >= Size)
	{
		return INDEX_NONE;
	}
	Entries.Insert(Entry, Place);
	if (Entries.Num() > Size)
	{
		Entries.SetNum(Size);
	}
	Store();
	UE_LOG(LogYJJWave, Display, TEXT("[Rank] 스테이지 %d: 점수 %lld, %d위"), Stage + 1, Entry.Score, Place + 1);
	return Place;
}

TArray<FYJJRankEntry> FYJJLocalRanking::Top(int32 Stage)
{
	EnsureLoaded();
	return Boards.IsValidIndex(Stage) ? Boards[Stage].Entries : TArray<FYJJRankEntry>();
}

IYJJRankingService& YJJRanking::Service()
{
	static FYJJLocalRanking Local;
	return Local;
}

int64 YJJRanking::Score(const FYJJBattle& Battle, int32 Heat)
{
	const FYJJTuning& T = YJJData::Tune();
	double Base = Battle.Kills * T.RankKillPoint;
	if (Battle.bVictory)
	{
		Base += T.RankVictoryPoint + Battle.Stars * T.RankStarPoint;
	}
	return static_cast<int64>(FMath::RoundToDouble(Base * (1.0 + Heat * T.RankHeatScale)));
}

FYJJRankEntry YJJRanking::MakeEntry(const FYJJBattle& Battle, int32 Heat, const FName& Hero)
{
	FYJJRankEntry Entry;
	Entry.Score = Score(Battle, Heat);
	Entry.Kills = Battle.Kills;
	Entry.Stars = Battle.bVictory ? Battle.Stars : 0;
	Entry.Heat = Heat;
	Entry.bVictory = Battle.bVictory;
	Entry.Seconds = FMath::RoundToInt(Battle.Time);
	Entry.Hero = Hero;
	Entry.When = FDateTime::UtcNow().GetTicks();
	return Entry;
}
