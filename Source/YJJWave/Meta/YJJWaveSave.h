#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Sim/YJJBattle.h"
#include "YJJWaveSave.generated.h"

/**
 * 판이 끝나도 남는 것 (Saved/SaveGames/<슬롯>.sav): 영혼, 찍은 특성, 깬 스테이지 수.
 * 슬롯 이름은 명령줄 -YJJSave=이름 (오토파일럿·테스트가 실제 진행을 건드리지 않게), 없으면 YJJWave.
 */
UCLASS()
class YJJWAVE_API UYJJWaveSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() double Souls = 0.0;
	UPROPERTY() TArray<FName> Perks;
	UPROPERTY() int32 Cleared = 0;
	UPROPERTY() TArray<int32> Stars;
	/** 내용 서명 (YJJGuard::Sign). 안 맞으면 고친 파일로 보고 불러오지 않는다 */
	UPROPERTY() FString Signature;
	/** 고른 영웅 (서명 밖: 고르는 건 자유) */
	UPROPERTY() FName Hero;
	// 판과 판 사이 (FYJJProgress 와 같은 뜻)
	UPROPERTY() TArray<FName> Loot;
	UPROPERTY() TArray<FName> OpenBuildings;
	UPROPERTY() TArray<FName> OpenCards;
	UPROPERTY() TArray<FName> Recipes;
	UPROPERTY() float StockBones = 0.f;
	UPROPERTY() TArray<int32> Heat;
	/** 출전 병영·대표 요리 (서명 밖: 고르는 건 자유) */
	UPROPERTY() TArray<FName> Loadout;
	UPROPERTY() FName Dish;
	/** 저장 형식 버전 (0 = 버전 도입 전). 서명에 들어간다 */
	UPROPERTY() int32 Version = 0;
	UPROPERTY() TArray<FName> OpenHeroes;
	/** 도감 기록 (서명에 들어간다) */
	UPROPERTY() int64 Fallen = 0;
	UPROPERTY() int32 Aces = 0;

	static FYJJProgress Load();
	static void Store(const FYJJProgress& Progress);
	/** 진행 저장 슬롯 이름 (랭킹 저장도 이 이름 뒤에 붙인다) */
	static FString SlotName();

private:
	/** 서명할 내용 (순서·형식이 바뀌면 옛 저장이 무효가 된다) */
	FString SignedContent() const;
	/** 슬롯을 읽어 서명이 맞으면 돌려준다. 안 맞으면 지우지 않고 RejectedSuffix 슬롯에 옮겨 두고 nullptr */
	static const UYJJWaveSave* LoadSigned(const FString& Slot);

	static constexpr int32 UserIndex = 0;
	static constexpr const TCHAR* DefaultSlot = TEXT("YJJWave");
	static constexpr const TCHAR* SlotSwitch = TEXT("YJJSave=");
	/** 지금 저장 형식. 1 = 영웅 지급 (옛 저장에서 고른 영웅은 OpenHeroes 로 남긴다) */
	static constexpr int32 SaveVersion = 1;
	/** 서명이 안 맞아 못 읽은 저장을 지우지 않고 옮겨 두는 슬롯 꼬리 */
	static constexpr const TCHAR* RejectedSuffix = TEXT("_Rejected");
	/** 직전 저장을 하나 더 두는 슬롯 꼬리: 쓰다가 끊기거나 깨지면 여기서 되살린다 */
	static constexpr const TCHAR* BackupSuffix = TEXT("_Backup");
};
