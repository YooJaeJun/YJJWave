#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "YJJRanking.generated.h"

class FYJJBattle;

/** 한 판 기록 (스테이지마다 점수 높은 순으로 RankSize 개까지) */
USTRUCT()
struct FYJJRankEntry
{
	GENERATED_BODY()

	UPROPERTY() int64 Score = 0;
	UPROPERTY() int32 Kills = 0;
	UPROPERTY() int32 Stars = 0;
	/** 이 판을 할 때의 곰탕 단계 */
	UPROPERTY() int32 Heat = 0;
	UPROPERTY() bool bVictory = false;
	UPROPERTY() int32 Seconds = 0;
	UPROPERTY() FName Hero;
	/** 끝난 때 (UTC 틱) */
	UPROPERTY() int64 When = 0;
};

/** 스테이지 하나의 기록판 */
USTRUCT()
struct FYJJRankBoard
{
	GENERATED_BODY()

	UPROPERTY() TArray<FYJJRankEntry> Entries;
};

/**
 * 랭킹 저장 (Saved/SaveGames/<진행 슬롯>_Ranking.sav). 진행 저장과 따로 둬서 진행 저장 서명은 그대로다.
 * 내용 서명이 안 맞으면 고친 파일로 보고 비운다.
 */
UCLASS()
class YJJWAVE_API UYJJRankingSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() TArray<FYJJRankBoard> Boards;
	UPROPERTY() FString Signature;

	/** 서명할 내용 (순서·형식이 바뀌면 옛 기록이 무효가 된다) */
	FString SignedContent() const;
};

/**
 * 랭킹 창구. 지금은 이 PC 안 기록(FYJJLocalRanking)만 있다.
 * 온라인 랭킹을 붙일 때는 같은 모양으로 하나 더 만들고 YJJRanking::Service() 가 그것을 돌려주게 바꾼다
 * (서버는 받은 기록을 판 기록·리플레이로 다시 계산해 검증해야 한다).
 */
class IYJJRankingService
{
public:
	virtual ~IYJJRankingService() = default;
	/** 기록을 넣고 몇 위인지 돌려준다 (0부터, 순위 밖이면 INDEX_NONE) */
	virtual int32 Submit(int32 Stage, const FYJJRankEntry& Entry) = 0;
	/** 스테이지 상위 기록 (점수 높은 순) */
	virtual TArray<FYJJRankEntry> Top(int32 Stage) = 0;
};

/** 이 PC 안 기록: 처음 쓸 때 파일을 읽고, 넣을 때마다 저장한다 */
class FYJJLocalRanking : public IYJJRankingService
{
public:
	virtual int32 Submit(int32 Stage, const FYJJRankEntry& Entry) override;
	virtual TArray<FYJJRankEntry> Top(int32 Stage) override;

private:
	void EnsureLoaded();
	void Store() const;
	static FString SlotName();

	TArray<FYJJRankBoard> Boards;
	bool bLoaded = false;

	static constexpr int32 UserIndex = 0;
	static constexpr const TCHAR* SlotSuffix = TEXT("_Ranking");
};

namespace YJJRanking
{
	/** 지금 쓰는 랭킹 창구 */
	YJJWAVE_API IYJJRankingService& Service();
	/** 끝난 판의 점수: (처치×RankKillPoint + 이기면 RankVictoryPoint + 별×RankStarPoint) × (1 + 곰탕×RankHeatScale) */
	YJJWAVE_API int64 Score(const FYJJBattle& Battle, int32 Heat);
	/** 끝난 판을 기록으로 */
	YJJWAVE_API FYJJRankEntry MakeEntry(const FYJJBattle& Battle, int32 Heat, const FName& Hero);
}
