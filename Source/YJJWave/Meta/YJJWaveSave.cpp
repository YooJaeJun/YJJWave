#include "Meta/YJJWaveSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "YJJWave.h"
#include "Meta/YJJGuard.h"
#include "Meta/YJJMeta.h"
#include "Data/YJJGameData.h"

FString UYJJWaveSave::SlotName()
{
	FString Slot;
	return FParse::Value(FCommandLine::Get(), SlotSwitch, Slot) && !Slot.IsEmpty() ? Slot : FString(DefaultSlot);
}

FString UYJJWaveSave::SignedContent() const
{
	FString Content = FString::Printf(TEXT("%.6f|%d|"), Souls, Cleared);
	for (const FName& Perk : Perks)
	{
		Content += Perk.ToString() + TEXT(",");
	}
	Content += TEXT("|");
	for (const int32 Star : Stars)
	{
		Content += FString::FromInt(Star) + TEXT(",");
	}
	// 버전·영웅은 있을 때만 붙인다 (버전 도입 전 저장의 서명이 그대로 맞게)
	if (Version > 0)
	{
		Content += FString::Printf(TEXT("|v%d|"), Version);
		for (const FName& Opened : OpenHeroes)
		{
			Content += Opened.ToString() + TEXT(",");
		}
	}
	// 도감 기록은 있을 때만 붙인다 (기록 도입 전 저장의 서명이 그대로 맞게)
	if (Fallen > 0 || Aces > 0)
	{
		Content += FString::Printf(TEXT("|r%lld,%d|"), Fallen, Aces);
	}
	// 판과 판 사이 것은 하나라도 있을 때만 붙인다 (전리품 도입 전 저장의 서명이 그대로 맞게)
	if (Loot.Num() + OpenBuildings.Num() + OpenCards.Num() + Recipes.Num() + Heat.Num() == 0 && StockBones == 0.f)
	{
		return Content;
	}
	auto AddNames = [&Content](const TArray<FName>& Names)
	{
		Content += TEXT("|");
		for (const FName& Name : Names)
		{
			Content += Name.ToString() + TEXT(",");
		}
	};
	AddNames(Loot);
	AddNames(OpenBuildings);
	AddNames(OpenCards);
	AddNames(Recipes);
	Content += FString::Printf(TEXT("|%.3f|"), StockBones);
	for (const int32 Step : Heat)
	{
		Content += FString::FromInt(Step) + TEXT(",");
	}
	return Content;
}

const UYJJWaveSave* UYJJWaveSave::LoadSigned(const FString& Slot)
{
	const UYJJWaveSave* Save = Cast<UYJJWaveSave>(UGameplayStatics::LoadGameFromSlot(Slot, UserIndex));
	// 서명이 비었거나 안 맞으면 고친 파일로 본다. 지우지 않고 옆 슬롯에 옮겨 둔다 (잘못 거른 것이면 되살릴 수 있게)
	if (Save && (Save->Signature.IsEmpty() || Save->Signature != YJJGuard::Sign(Save->SignedContent())))
	{
		UE_LOG(LogYJJWave, Warning, TEXT("[Save] %s: 서명이 없거나 안 맞는다 (파일을 고쳤다). %s%s 에 옮겨 둔다"), *Slot, *Slot, RejectedSuffix);
		UGameplayStatics::SaveGameToSlot(const_cast<UYJJWaveSave*>(Save), Slot + RejectedSuffix, UserIndex);
		return nullptr;
	}
	return Save;
}

FYJJProgress UYJJWaveSave::Load()
{
	FYJJProgress Progress;
	const UYJJWaveSave* Save = LoadSigned(SlotName());
	// 본 저장이 있는데 못 읽으면 (깨짐·서명 틀림) 직전 저장에서 되살린다. 본 저장이 아예 없으면 처음부터 (봇 -Fresh 처럼 일부러 지운 경우)
	if (!Save && UGameplayStatics::DoesSaveGameExist(SlotName(), UserIndex))
	{
		Save = LoadSigned(SlotName() + BackupSuffix);
		UE_LOG(LogYJJWave, Warning, TEXT("[Save] %s: 본 저장을 못 읽었다. 직전 저장 %s"), *SlotName(), Save ? TEXT("에서 되살림") : TEXT("도 없어 처음부터 시작"));
	}
	if (Save)
	{
		Progress.Souls = Save->Souls;
		Progress.Perks = Save->Perks;
		Progress.Cleared = Save->Cleared;
		Progress.Stars = Save->Stars;
		Progress.Hero = Save->Hero;
		Progress.Loot = Save->Loot;
		Progress.OpenBuildings = Save->OpenBuildings;
		Progress.OpenCards = Save->OpenCards;
		Progress.Recipes = Save->Recipes;
		Progress.StockBones = Save->StockBones;
		Progress.Heat = Save->Heat;
		Progress.Loadout = Save->Loadout;
		Progress.Dish = Save->Dish;
		Progress.OpenHeroes = Save->OpenHeroes;
		Progress.Fallen = Save->Fallen;
		Progress.Aces = Save->Aces;
		// 영웅 지급 도입 전 저장: 이미 고른 영웅은 깬 스테이지가 모자라도 계속 쓴다
		if (Save->Version < 1 && !Save->Hero.IsNone() && !YJJMeta::IsHeroOpen(Progress, YJJData::HeroIndex(Save->Hero)))
		{
			Progress.OpenHeroes.AddUnique(Save->Hero);
		}
	}
	UE_LOG(LogYJJWave, Display, TEXT("[Save] 불러옴 %s: 영혼 %.0f, 특성 %d개, 깬 스테이지 %d"), *SlotName(), Progress.Souls, Progress.Perks.Num(), Progress.Cleared);
	return Progress;
}

void UYJJWaveSave::Store(const FYJJProgress& Progress)
{
	// 메모리 변조·스피드핵이 보인 판은 남기지 않는다
	if (YJJGuard::Tampered())
	{
		UE_LOG(LogYJJWave, Warning, TEXT("[Save] 변조가 감지돼 저장하지 않는다"));
		return;
	}
	UYJJWaveSave* Save = Cast<UYJJWaveSave>(UGameplayStatics::CreateSaveGameObject(UYJJWaveSave::StaticClass()));
	Save->Souls = Progress.Souls;
	Save->Perks = Progress.Perks;
	Save->Cleared = Progress.Cleared;
	Save->Stars = Progress.Stars;
	Save->Hero = Progress.Hero;
	Save->Loot = Progress.Loot;
	Save->OpenBuildings = Progress.OpenBuildings;
	Save->OpenCards = Progress.OpenCards;
	Save->Recipes = Progress.Recipes;
	Save->StockBones = Progress.StockBones;
	Save->Heat = Progress.Heat;
	Save->Loadout = Progress.Loadout;
	Save->Dish = Progress.Dish;
	Save->Version = SaveVersion;
	Save->OpenHeroes = Progress.OpenHeroes;
	Save->Fallen = Progress.Fallen;
	Save->Aces = Progress.Aces;
	Save->Signature = YJJGuard::Sign(Save->SignedContent());
	// 직전 저장 칸에 먼저, 그다음 본 칸: 어느 쪽을 쓰다가 끊겨도 다른 하나는 온전하다
	UGameplayStatics::SaveGameToSlot(Save, SlotName() + BackupSuffix, UserIndex);
	UGameplayStatics::SaveGameToSlot(Save, SlotName(), UserIndex);
}
