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

FYJJProgress UYJJWaveSave::Load()
{
	FYJJProgress Progress;
	const UYJJWaveSave* Save = Cast<UYJJWaveSave>(UGameplayStatics::LoadGameFromSlot(SlotName(), UserIndex));
	// 서명이 비었거나 안 맞으면 고친 파일로 본다. 지우지 않고 옆 슬롯에 옮겨 둔다 (잘못 거른 것이면 되살릴 수 있게)
	if (Save && (Save->Signature.IsEmpty() || Save->Signature != YJJGuard::Sign(Save->SignedContent())))
	{
		UE_LOG(LogYJJWave, Warning, TEXT("[Save] %s: 서명이 없거나 안 맞는다 (파일을 고쳤다). %s%s 에 옮겨 두고 처음부터 시작"), *SlotName(), *SlotName(), RejectedSuffix);
		UGameplayStatics::SaveGameToSlot(const_cast<UYJJWaveSave*>(Save), SlotName() + RejectedSuffix, UserIndex);
		Save = nullptr;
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
	Save->Signature = YJJGuard::Sign(Save->SignedContent());
	UGameplayStatics::SaveGameToSlot(Save, SlotName(), UserIndex);
}
