#include "Data/YJJGameData.h"
#include "Algo/IndexOf.h"
#include "Data/YJJDataRows.h"
#include "Data/YJJLoc.h"
#include "Engine/DataTable.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "YJJWave.h"

FAutoConsoleCommand FYJJGameDatabase::ReloadCommand(
	TEXT("yjj.ReloadData"),
	TEXT("Content/YJJWave/Data/*.csv 를 다시 읽는다"),
	FConsoleCommandDelegate::CreateLambda([]()
	{
		FYJJGameDatabase::Get().Reload();
		YJJLoc::Reload();
	}));

FYJJGameDatabase& FYJJGameDatabase::Get()
{
	static FYJJGameDatabase Instance;
	if (!Instance.bLoaded)
	{
		Instance.Load();
	}
	return Instance;
}

void FYJJGameDatabase::Reload()
{
	Load();
}

FString FYJJGameDatabase::DataPath(const TCHAR* File)
{
	return FPaths::ProjectContentDir() / DataFolder / File;
}

void FYJJGameDatabase::Problem(const FString& Message)
{
	Problems.Add(Message);
	UE_LOG(LogYJJWave, Error, TEXT("[Data] %s"), *Message);
}

UDataTable* FYJJGameDatabase::LoadTable(const TCHAR* File, UScriptStruct* RowStruct)
{
	UDataTable* Table = NewObject<UDataTable>(GetTransientPackage(), NAME_None, RF_Transient);
	Table->RowStruct = RowStruct;
	Table->AddToRoot();
	Tables.Add(Table);

	FString Csv;
	if (!FFileHelper::LoadFileToString(Csv, *DataPath(File)))
	{
		Problem(FString::Printf(TEXT("%s 를 읽지 못했다 (%s)"), File, *DataPath(File)));
		return Table;
	}
	for (const FString& Message : Table->CreateTableFromCSVString(Csv))
	{
		Problem(FString::Printf(TEXT("%s: %s"), File, *Message));
	}
	return Table;
}

void FYJJGameDatabase::FillNameValues(const TCHAR* File, const UScriptStruct* Struct, void* Data)
{
	const UDataTable* Table = LoadTable(File, FYJJNameValueRow::StaticStruct());
	TSet<FName> Used;
	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		const FNumericProperty* Number = CastField<FNumericProperty>(*It);
		if (!Number)
		{
			continue;
		}
		const FName Name = Number->GetFName();
		const FYJJNameValueRow* Row = Table->FindRow<FYJJNameValueRow>(Name, ContextName, false);
		if (!Row)
		{
			Problem(FString::Printf(TEXT("%s 에 %s 가 없다"), File, *Name.ToString()));
			continue;
		}
		Used.Add(Name);
		void* Value = Number->ContainerPtrToValuePtr<void>(Data);
		if (Number->IsFloatingPoint())
		{
			Number->SetFloatingPointPropertyValue(Value, Row->Value);
		}
		else
		{
			Number->SetIntPropertyValue(Value, static_cast<int64>(FMath::RoundToInt(Row->Value)));
		}
	}
	for (const FName& RowName : Table->GetRowNames())
	{
		if (!Used.Contains(RowName))
		{
			Problem(FString::Printf(TEXT("%s 의 %s 는 코드가 쓰지 않는다"), File, *RowName.ToString()));
		}
	}
}

void FYJJGameDatabase::Load()
{
	bLoaded = true;
	Problems.Reset();
	for (UDataTable* Table : Tables)
	{
		Table->RemoveFromRoot();
	}
	Tables.Reset();

	FillNameValues(TEXT("Tuning.csv"), FYJJTuning::StaticStruct(), &Tuning);
	FillNameValues(TEXT("UILayout.csv"), FYJJUILayout::StaticStruct(), &Layout);
	LoadRaces();
	LoadUnits();
	LoadAnims();
	LoadLooks();
	LoadSkills();
	LoadHeroes();
	LoadBuildings();
	LoadRegions();
	LoadStages();
	LoadSpells();
	LoadPerks();
	LoadCards();
	LoadBroth();
	LoadBoil();
	LoadCardGrades();
	LoadSynergies();
	LoadDecor();
	LoadCounters();
	LoadDialogues();
	LoadLoot();
	LoadRecipes();
	LoadModifiers();

	UE_LOG(LogYJJWave, Display, TEXT("[Data] 유닛 %d, 병영 %d, 스테이지 %d, 특성 %d, 문제 %d"), Units.Num(), Buildings.Num(), Stages.Num(), Perks.Num(), Problems.Num());
}

int32 FYJJGameDatabase::FindUnit(const FString& Id, const TCHAR* Where)
{
	const int32 Index = Units.IndexOfByPredicate([&Id](const FYJJUnitDef& Def) { return Def.Id == FName(*Id); });
	if (Index == INDEX_NONE)
	{
		Problem(FString::Printf(TEXT("%s: 모르는 유닛 %s"), Where, *Id));
	}
	return Index;
}

int32 FYJJGameDatabase::FindBuilding(const FString& Id, const TCHAR* Where)
{
	const int32 Index = Buildings.IndexOfByPredicate([&Id](const FYJJBuildingDef& Def) { return Def.Id == FName(*Id); });
	if (Index == INDEX_NONE)
	{
		Problem(FString::Printf(TEXT("%s: 모르는 병영 %s"), Where, *Id));
	}
	return Index;
}

int32 FYJJGameDatabase::FindRace(const FString& Id, const TCHAR* Where)
{
	if (Id.IsEmpty())
	{
		return INDEX_NONE;
	}
	const int32 Index = Races.IndexOfByPredicate([&Id](const FYJJRaceDef& Def) { return Def.Id == FName(*Id); });
	if (Index == INDEX_NONE)
	{
		Problem(FString::Printf(TEXT("%s: 모르는 종족 %s"), Where, *Id));
	}
	return Index;
}

void FYJJGameDatabase::LoadRaces()
{
	Races.Reset();
	const UDataTable* Table = LoadTable(TEXT("Races.csv"), FYJJRaceRow::StaticStruct());
	Table->ForeachRow<FYJJRaceRow>(ContextName, [this](const FName& Name, const FYJJRaceRow& Row)
	{
		FYJJRaceDef& Def = Races.AddDefaulted_GetRef();
		Def.Id = Name;
		Def.NameKey = Row.NameKey;
		Def.Color = FLinearColor::FromSRGBColor(FColor::FromHex(Row.Color));
		for (int32 Mez = 0; Mez < static_cast<int32>(EYJJMez::Count); ++Mez)
		{
			Def.Mez = Row.Mez == MezNames[Mez] ? static_cast<EYJJMez>(Mez) : Def.Mez;
		}
		Def.Damage = Row.Damage;
		Def.Chance = Row.Chance;
		Def.Time = Row.Time;
		Def.BossTime = Row.BossTime;
		Def.Power = Row.Power;
		Def.Icon = Row.Icon;
		if (Def.Mez == EYJJMez::None)
		{
			Problem(FString::Printf(TEXT("Races.csv %s: 모르는 메즈 %s"), *Name.ToString(), *Row.Mez));
		}
	});
}

void FYJJGameDatabase::LoadUnits()
{
	Units.Reset();
	TArray<FString> RaiseNames;
	TArray<FString> PromoteNames;
	const UDataTable* Table = LoadTable(TEXT("Units.csv"), FYJJUnitRow::StaticStruct());
	Table->ForeachRow<FYJJUnitRow>(ContextName, [this, &RaiseNames, &PromoteNames](const FName& Name, const FYJJUnitRow& Row)
	{
		FYJJUnitDef& Def = Units.AddDefaulted_GetRef();
		Def.Id = Name;
		Def.Team = Row.Team == TEXT("Enemy") ? EYJJTeam::Enemy : EYJJTeam::Player;
		Def.NameKey = Row.NameKey;
		Def.HP = Row.HP;
		Def.Damage = Row.Damage;
		Def.AttackInterval = Row.AttackInterval;
		Def.Range = Row.Range;
		Def.Sight = Row.Sight;
		Def.Speed = Row.Speed;
		Def.Radius = Row.Radius;
		Def.Space = Row.Space;
		Def.Mass = Row.Mass;
		Def.Splash = Row.Splash;
		Def.Impact = Row.Impact;
		Def.ProjectileSpeed = Row.ProjectileSpeed;
		Def.ProjectileFrame = Row.ProjectileFrame;
		Def.ProjectileSize = Row.ProjectileSize;
		Def.ProjectileSpin = Row.ProjectileSpin;
		Def.Bounty = Row.Bounty;
		Def.Souls = Row.Souls;
		Def.AtlasRow = Row.AtlasRow;
		Def.DrawSize = Row.DrawSize;
		Def.Rank = Row.Boss != 0 ? EYJJRank::Boss : EYJJRank::Normal;
		for (int32 Rank = 0; Rank < static_cast<int32>(EYJJRank::Count); ++Rank)
		{
			if (!Row.Rank.IsEmpty() && Row.Rank == RankNames[Rank])
			{
				Def.Rank = static_cast<EYJJRank>(Rank);
			}
		}
		Def.bBoss = Def.Rank == EYJJRank::Boss;
		Def.bHero = Row.Hero != 0;
		Def.bPassTerrain = Row.PassTerrain != 0;
		Def.bCamp = Row.Camp != 0;
		Def.Tag = Row.Tag.IsEmpty() ? INDEX_NONE : CounterTagIndex(Row.Tag);
		Def.Race = FindRace(Row.Race, TEXT("Units.csv Race"));
		Def.Bane = FindRace(Row.Bane, TEXT("Units.csv Bane"));
		Def.bCharger = Row.Charger != 0;
		Def.Tint = Row.Tint.IsEmpty() ? FLinearColor::White : FLinearColor::FromSRGBColor(FColor::FromHex(Row.Tint));
		Def.BigRow = Row.BigRow;
		Def.BigCell = Row.BigCell;
		Def.BigSub = FMath::Max(Row.BigSub, 1);
		Def.ShadowW = Row.ShadowW;
		Def.FootX = Row.FootX > 0.f ? Row.FootX : Def.FootX;
		Def.SwingFx = Row.SwingFx;
		Def.SwingTint = Row.SwingTint.IsEmpty() ? FLinearColor::White : FLinearColor::FromSRGBColor(FColor::FromHex(Row.SwingTint));
		Def.FootY = Row.FootY;
		Def.Dot = FMath::Max(Row.Dot, 1);
		Def.BigDot = FMath::Max(Row.BigDot, 1);
		Def.SmoothRow = Row.SmoothRow;
		Def.ArtScale = Row.ArtScale > 0.f ? Row.ArtScale : Def.ArtScale;
		Def.Stride = Row.Stride;
		if (Row.BigRow >= 0 && Row.BigCell <= 0.f)
		{
			Problem(FString::Printf(TEXT("Units.csv %s: BigRow 가 있으면 BigCell 도 있어야 한다"), *Name.ToString()));
		}
		Def.VoiceKey = FName(*(FString(TEXT("Voice_")) + Name.ToString()));
		Def.Bones = Row.Bones;
		Def.PromoteKills = Row.PromoteKills;
		RaiseNames.Add(Row.RaiseUnit);
		PromoteNames.Add(Row.PromoteTo);
		if (Row.HP <= 0.f || Row.Radius <= 0.f || Row.Mass <= 0.f || Row.AttackInterval <= 0.f)
		{
			Problem(FString::Printf(TEXT("Units.csv %s: 체력·반지름·질량·공격 간격은 0보다 커야 한다"), *Name.ToString()));
		}
	});
	for (int32 Unit = 0; Unit < Units.Num(); ++Unit)
	{
		Units[Unit].RaiseUnit = RaiseNames[Unit].IsEmpty() ? INDEX_NONE : FindUnit(RaiseNames[Unit], TEXT("Units.csv RaiseUnit"));
		Units[Unit].PromoteTo = PromoteNames[Unit].IsEmpty() ? INDEX_NONE : FindUnit(PromoteNames[Unit], TEXT("Units.csv PromoteTo"));
		Units[Unit].PromoteRoot = Unit;
		if (Units[Unit].PromoteTo != INDEX_NONE && Units[Unit].PromoteKills <= 0)
		{
			Problem(FString::Printf(TEXT("Units.csv %s: 진급하려면 PromoteKills가 0보다 커야 한다"), *Units[Unit].Id.ToString()));
			Units[Unit].PromoteTo = INDEX_NONE;
		}
	}
	// 진급 줄: 아무도 진급해 오지 않는 유닛에서 시작해 끝까지 따라가며 단계와 맨 처음 유닛을 적는다
	TArray<bool> IsTarget;
	IsTarget.Init(false, Units.Num());
	for (const FYJJUnitDef& Def : Units)
	{
		if (Def.PromoteTo != INDEX_NONE)
		{
			IsTarget[Def.PromoteTo] = true;
		}
	}
	for (int32 Unit = 0; Unit < Units.Num(); ++Unit)
	{
		if (IsTarget[Unit] || Units[Unit].PromoteTo == INDEX_NONE)
		{
			continue;
		}
		int32 Next = Units[Unit].PromoteTo;
		for (int32 Tier = 1; Next != INDEX_NONE && Tier < Units.Num(); ++Tier)
		{
			Units[Next].PromoteRoot = Unit;
			Units[Next].Tier = Tier;
			Next = Units[Next].PromoteTo;
		}
	}
}

FName FYJJGameDatabase::VoiceFor(const FString& Voice, const FString& Speaker)
{
	return Voice.IsEmpty() ? NAME_None : FName(*Voice);
}

void FYJJGameDatabase::LoadRegions()
{
	Regions.Reset();
	const UDataTable* Table = LoadTable(TEXT("Regions.csv"), FYJJRegionRow::StaticStruct());
	TArray<TPair<int32, FYJJRegionDef>> Sorted;
	Table->ForeachRow<FYJJRegionRow>(ContextName, [&Sorted](const FName& Name, const FYJJRegionRow& Row)
	{
		FYJJRegionDef Def;
		Def.Id = Name;
		Def.NameKey = Row.NameKey;
		Def.MapPos = FVector2f(Row.MapX, Row.MapY);
		Def.bOpen = Row.Open != 0;
		Sorted.Emplace(Row.Order, Def);
	});
	Sorted.StableSort([](const auto& A, const auto& B) { return A.Key < B.Key; });
	for (const auto& Entry : Sorted)
	{
		Regions.Add(Entry.Value);
	}
}

void FYJJGameDatabase::LoadBroth()
{
	Broth.Reset();
	const UDataTable* Table = LoadTable(TEXT("Broth.csv"), FYJJBrothRow::StaticStruct());
	Table->ForeachRow<FYJJBrothRow>(ContextName, [this](const FName& Name, const FYJJBrothRow& Row)
	{
		FYJJBrothStage& Stage = Broth.AddDefaulted_GetRef();
		Stage.Id = Name;
		Stage.NameKey = Row.NameKey;
		Stage.Bones = Row.Bones;
		Stage.HP = Row.HP;
		Stage.Damage = Row.Damage;
		Stage.Heal = Row.Heal;
		Stage.Soldiers = Row.Soldiers;
		Stage.Color = FLinearColor::FromSRGBColor(FColor::FromHex(Row.Color));
	});
	Broth.StableSort([](const FYJJBrothStage& A, const FYJJBrothStage& B) { return A.Bones < B.Bones; });
	if (Broth.Num() == 0)
	{
		Problem(TEXT("Broth.csv: 국물 단계가 없다"));
	}
}

void FYJJGameDatabase::LoadBoil()
{
	Boil.Reset();
	const UDataTable* Table = LoadTable(TEXT("Boil.csv"), FYJJBoilRow::StaticStruct());
	Table->ForeachRow<FYJJBoilRow>(ContextName, [this](const FName& Name, const FYJJBoilRow& Row)
	{
		FYJJBoilStage& Stage = Boil.AddDefaulted_GetRef();
		Stage.Id = Name;
		Stage.NameKey = Row.NameKey;
		Stage.Threshold = Row.Threshold;
		Stage.Decay = Row.Decay;
		Stage.AttackSpeed = Row.AttackSpeed;
		Stage.MoveSpeed = Row.MoveSpeed;
		Stage.Gold = Row.Gold;
		Stage.Bones = Row.Bones;
		Stage.Color = FLinearColor::FromSRGBColor(FColor::FromHex(Row.Color));
	});
	Boil.StableSort([](const FYJJBoilStage& A, const FYJJBoilStage& B) { return A.Threshold < B.Threshold; });
	if (Boil.Num() == 0)
	{
		Problem(TEXT("Boil.csv: 끓기 단계가 없다"));
	}
}

void FYJJGameDatabase::LoadCardGrades()
{
	CardGrades.Reset();
	TArray<TPair<int32, FYJJCardGrade>> Ordered;
	const UDataTable* Table = LoadTable(TEXT("CardGrades.csv"), FYJJCardGradeRow::StaticStruct());
	Table->ForeachRow<FYJJCardGradeRow>(ContextName, [&Ordered](const FName& Name, const FYJJCardGradeRow& Row)
	{
		FYJJCardGrade Grade;
		Grade.Id = Name;
		Grade.NameKey = Row.NameKey;
		Grade.Weight = FMath::Max(Row.Weight, 0.f);
		Grade.Mult = Row.Mult;
		Grade.Color = FLinearColor::FromSRGBColor(FColor::FromHex(Row.Color));
		Grade.Steam = FLinearColor::FromSRGBColor(FColor::FromHex(Row.Steam));
		Grade.bRainbow = Row.Rainbow != 0;
		Grade.Sound = Row.Sound.IsEmpty() ? NAME_None : FName(*Row.Sound);
		Ordered.Emplace(Row.Order, Grade);
	});
	Ordered.StableSort([](const TPair<int32, FYJJCardGrade>& A, const TPair<int32, FYJJCardGrade>& B) { return A.Key < B.Key; });
	for (const TPair<int32, FYJJCardGrade>& Entry : Ordered)
	{
		CardGrades.Add(Entry.Value);
	}
	if (CardGrades.Num() == 0)
	{
		Problem(TEXT("CardGrades.csv: 재료 등급이 없다"));
	}
}

void FYJJGameDatabase::LoadSynergies()
{
	Synergies.Reset();
	const UDataTable* Table = LoadTable(TEXT("Synergies.csv"), FYJJSynergyRow::StaticStruct());
	Table->ForeachRow<FYJJSynergyRow>(ContextName, [this](const FName& Name, const FYJJSynergyRow& Row)
	{
		FYJJSynergy Synergy;
		Synergy.Building = FindBuilding(Row.Building, TEXT("Synergies.csv"));
		Synergy.Neighbor = FindBuilding(Row.Neighbor, TEXT("Synergies.csv"));
		Synergy.Value = Row.Value;
		if (!ParseStat(Row.Stat, Synergy.Stat))
		{
			Problem(FString::Printf(TEXT("Synergies.csv %s: 모르는 능력치 %s"), *Name.ToString(), *Row.Stat));
			return;
		}
		if (Synergy.Building != INDEX_NONE && Synergy.Neighbor != INDEX_NONE)
		{
			Synergies.Add(Synergy);
		}
	});
}

void FYJJGameDatabase::LoadDecor()
{
	Decors.Reset();
	DecorPlaces.Reset();
	const UDataTable* Kinds = LoadTable(TEXT("Decor.csv"), FYJJDecorRow::StaticStruct());
	Kinds->ForeachRow<FYJJDecorRow>(ContextName, [this](const FName& Name, const FYJJDecorRow& Row)
	{
		FYJJDecorDef Def;
		Def.Id = Name;
		Def.Sheet = Row.Sheet;
		Def.Cell = Row.Cell;
		Def.Size = Row.Size;
		Def.Sway = Row.Sway;
		Def.Sound = Row.Sound.IsEmpty() ? NAME_None : FName(*Row.Sound);
		int32 Found = Row.Touch.IsEmpty() ? 0 : INDEX_NONE;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(YJJDecor::TouchNames) && Found == INDEX_NONE; ++Index)
		{
			Found = Row.Touch == YJJDecor::TouchNames[Index] ? Index : INDEX_NONE;
		}
		if (Found == INDEX_NONE)
		{
			Problem(FString::Printf(TEXT("Decor.csv %s: 모르는 Touch %s"), *Name.ToString(), *Row.Touch));
			return;
		}
		Def.Touch = static_cast<EYJJDecorTouch>(Found);
		Decors.Add(Def);
	});
	const UDataTable* Places = LoadTable(TEXT("DecorPlace.csv"), FYJJDecorPlaceRow::StaticStruct());
	Places->ForeachRow<FYJJDecorPlaceRow>(ContextName, [this](const FName& Name, const FYJJDecorPlaceRow& Row)
	{
		FYJJDecorPlace Place;
		Place.Stage = Stages.IndexOfByPredicate([&Row](const FYJJStageDef& Def) { return Def.Id == FName(*Row.Stage); });
		Place.Decor = Decors.IndexOfByPredicate([&Row](const FYJJDecorDef& Def) { return Def.Id == FName(*Row.Decor); });
		if (Place.Stage == INDEX_NONE || Place.Decor == INDEX_NONE)
		{
			Problem(FString::Printf(TEXT("DecorPlace.csv %s: 모르는 스테이지 %s 또는 소품 %s"), *Name.ToString(), *Row.Stage, *Row.Decor));
			return;
		}
		Place.Pos = FVector2f(Row.X, Row.Y);
		Place.bFlip = Row.Flip != 0;
		Place.Scale = Row.Scale;
		DecorPlaces.Add(Place);
	});
}

int32 FYJJGameDatabase::CounterTagIndex(const FString& Name)
{
	const int32 Found = CounterTags.IndexOfByKey(Name);
	return Found != INDEX_NONE ? Found : CounterTags.Add(Name);
}

void FYJJGameDatabase::LoadCounters()
{
	const int32 Count = CounterTags.Num();
	CounterScales.Init(1.f, Count * Count);
	const UDataTable* Table = LoadTable(TEXT("Counters.csv"), FYJJCounterRow::StaticStruct());
	Table->ForeachRow<FYJJCounterRow>(ContextName, [this, Count](const FName& Name, const FYJJCounterRow& Row)
	{
		const int32 Attacker = CounterTags.IndexOfByKey(Row.Attacker);
		const int32 Defender = CounterTags.IndexOfByKey(Row.Defender);
		if (Attacker == INDEX_NONE || Defender == INDEX_NONE)
		{
			Problem(FString::Printf(TEXT("Counters.csv %s: Units.csv 에 없는 꼬리표 %s / %s"), *Name.ToString(), *Row.Attacker, *Row.Defender));
			return;
		}
		CounterScales[Attacker * Count + Defender] = Row.Scale;
	});
}

void FYJJGameDatabase::LoadAnims()
{
	const FYJJUILayout& L = Layout;
	const FYJJAnimRange Defaults[] = {
		{ FMath::RoundToInt(L.AnimWalkFirst), FMath::RoundToInt(L.AnimWalkFrames) },
		{ FMath::RoundToInt(L.AnimAttackFirst), FMath::RoundToInt(L.AnimAttackFrames) },
		{ FMath::RoundToInt(L.AnimHitFirst), FMath::RoundToInt(L.AnimHitFrames) },
		{ FMath::RoundToInt(L.AnimDazedFirst), FMath::RoundToInt(L.AnimDazedFrames) },
		{ FMath::RoundToInt(L.AnimCorpse), 1 },
		{ FMath::RoundToInt(L.AnimIdleFirst), FMath::RoundToInt(L.AnimIdleFrames) },
		{ 0, 0 },
		{ 0, 0 },
	};
	static_assert(UE_ARRAY_COUNT(Defaults) == static_cast<int32>(EYJJAnim::Count), "UILayout 기본 동작 칸이 EYJJAnim 과 맞아야 한다");
	static_assert(UE_ARRAY_COUNT(AnimActionNames) == static_cast<int32>(EYJJAnim::Count), "Anims.csv 동작 이름이 EYJJAnim 과 맞아야 한다");
	for (int32 Action = 0; Action < static_cast<int32>(EYJJAnim::Count); ++Action)
	{
		DefaultAnims[Action] = Defaults[Action];
	}
	TArray<bool> Custom;
	Custom.Init(false, Units.Num());
	for (FYJJUnitDef& Def : Units)
	{
		for (int32 Action = 0; Action < static_cast<int32>(EYJJAnim::Count); ++Action)
		{
			Def.Anims[Action] = Defaults[Action];
		}
	}
	const UDataTable* Table = LoadTable(TEXT("Anims.csv"), FYJJAnimRow::StaticStruct());
	Table->ForeachRow<FYJJAnimRow>(ContextName, [this, &Custom](const FName& Name, const FYJJAnimRow& Row)
	{
		const int32 Unit = FindUnit(Row.Unit, TEXT("Anims.csv"));
		int32 Action = INDEX_NONE;
		for (int32 Index = 0; Index < static_cast<int32>(EYJJAnim::Count); ++Index)
		{
			if (Row.Action == AnimActionNames[Index])
			{
				Action = Index;
			}
		}
		if (Unit == INDEX_NONE || Action == INDEX_NONE || Row.First < 0 || Row.Frames <= 0)
		{
			Problem(FString::Printf(TEXT("Anims.csv %s: 유닛·동작 이름이나 칸이 잘못됐다"), *Name.ToString()));
			return;
		}
		FYJJAnimRange Range{ Row.First, Row.Frames };
		float Beats = Row.Frames;
		if (!Row.Hold.IsEmpty())
		{
			TArray<FString> Parts;
			Row.Hold.ParseIntoArrayWS(Parts);
			float Total = 0.f;
			for (const FString& Part : Parts)
			{
				Total += FMath::Max(FCString::Atof(*Part), 0.f);
			}
			if (Parts.Num() != Row.Frames || Total <= 0.f)
			{
				Problem(FString::Printf(TEXT("Anims.csv %s: Hold 는 칸 수(%d)만큼 양수여야 한다"), *Name.ToString(), Row.Frames));
			}
			else
			{
				Beats = Total;
				float Sum = 0.f;
				for (const FString& Part : Parts)
				{
					Sum += FMath::Max(FCString::Atof(*Part), 0.f);
					Range.Ends.Add(Sum / Total);
				}
			}
		}
		Range.Seconds = Row.Fps > 0.f ? Beats / Row.Fps : 0.f;
		Units[Unit].Anims[Action] = MoveTemp(Range);
		Custom[Unit] = true;
	});
	// 줄 칸 수: 표로 정한 유닛은 마지막 동작 칸까지, 아니면 예전 공통 배치 (큰 유닛 BigLogicalCols, 작은 유닛 Units.png 한 줄)
	for (int32 Unit = 0; Unit < Units.Num(); ++Unit)
	{
		FYJJUnitDef& Def = Units[Unit];
		const bool bBig = Def.BigRow >= 0;
		const int32 RowColumns = FMath::RoundToInt(bBig ? L.BigLogicalCols : L.UnitColumns);
		int32 Used = 0;
		for (const FYJJAnimRange& Range : Def.Anims)
		{
			Used = FMath::Max(Used, Range.End());
		}
		Def.AnimColumns = Custom[Unit] ? Used : RowColumns;
		if (!bBig && Def.HasSmoothRow())
		{
			// 매끈한 그림은 한 줄을 넘으면 다음 줄로 이어진다: 이어진 줄이 다른 유닛 줄과 겹치면 안 된다
			const int32 LastRow = Def.SmoothRow + (Used - 1) / FMath::Max(RowColumns, 1);
			for (const FYJJUnitDef& Other : Units)
			{
				if (Other.SmoothRow > Def.SmoothRow && Other.SmoothRow <= LastRow)
				{
					Problem(FString::Printf(TEXT("Anims.csv %s: 동작 칸 %d 이 SmoothUnits.png 에서 %s 줄까지 넘어간다"), *Def.Id.ToString(), Used, *Other.Id.ToString()));
				}
			}
		}
		else if (!bBig && Used > RowColumns)
		{
			Problem(FString::Printf(TEXT("Anims.csv %s: 작은 유닛 동작 칸 %d 이 Units.png 한 줄 %d 칸을 넘는다"), *Def.Id.ToString(), Used, RowColumns));
		}
	}
}

void FYJJGameDatabase::LoadLooks()
{
	const int32 First = Units.Num();
	TArray<FYJJUnitDef> Extra;
	const UDataTable* Table = LoadTable(TEXT("Looks.csv"), FYJJLookRow::StaticStruct());
	Table->ForeachRow<FYJJLookRow>(ContextName, [this, &Extra, First](const FName& Name, const FYJJLookRow& Row)
	{
		const int32 Unit = FindUnit(Row.Unit, TEXT("Looks.csv"));
		if (Unit == INDEX_NONE)
		{
			return;
		}
		FYJJUnitDef& Base = Units[Unit];
		FYJJUnitDef& Def = Extra.Add_GetRef(Base);
		Def.Id = Name;
		Def.SmoothRow = Row.SmoothRow >= 0 ? Row.SmoothRow : Def.SmoothRow;
		Def.ArtScale = Row.ArtScale > 0.f ? Row.ArtScale : Def.ArtScale;
		Def.ShadowW = Row.ShadowW > 0.f ? Row.ShadowW : Def.ShadowW;
		Def.FootX = Row.FootX > 0.f ? Row.FootX : Def.FootX;
		Def.FootY = Row.FootY > 0.f ? Row.FootY : Def.FootY;
		Def.Stride = Row.Stride > 0.f ? Row.Stride : Def.Stride;
		for (FYJJAnimRange& Range : Def.Anims)
		{
			Range.First += Row.First;
		}
		const float Before = Base.LookPicks.Num() > 0 ? Base.LookPicks.Last().Until : 0.f;
		Base.LookPicks.Add({ Before + Row.Share, First + Extra.Num() - 1 });
		if (Row.Share <= 0.f || Before + Row.Share > 1.f + KINDA_SMALL_NUMBER)
		{
			Problem(FString::Printf(TEXT("Looks.csv %s: Share 는 양수이고 한 유닛의 합이 1 을 넘지 않아야 한다"), *Name.ToString()));
		}
	});
	Looks = Units;
	Looks.Append(MoveTemp(Extra));
}

void FYJJGameDatabase::LoadSkills()
{
	Skills.Reset();
	for (FYJJUnitDef& Def : Units)
	{
		Def.Skill = INDEX_NONE;
		Def.AutoSkills.Reset();
	}
	const UDataTable* Table = LoadTable(TEXT("Skills.csv"), FYJJSkillRow::StaticStruct());
	Table->ForeachRow<FYJJSkillRow>(ContextName, [this](const FName& Name, const FYJJSkillRow& Row)
	{
		FYJJSkillDef Def;
		Def.Id = Name;
		Def.Unit = FindUnit(Row.Unit, TEXT("Skills.csv"));
		Def.NameKey = Row.NameKey;
		Def.DescKey = Row.DescKey;
		Def.Icon = Row.Icon;
		Def.SummonUnit = Row.Summon.IsEmpty() ? INDEX_NONE : FindUnit(Row.Summon, TEXT("Skills.csv Summon"));
		Def.SummonCount = Def.SummonUnit != INDEX_NONE ? FMath::Max(Row.SummonCount, 0) : 0;
		if (Row.Trigger == SkillManualName)
		{
			Def.Trigger = EYJJSkillTrigger::Manual;
		}
		else if (Row.Trigger == SkillAutoName)
		{
			Def.Trigger = EYJJSkillTrigger::Auto;
		}
		else
		{
			Problem(FString::Printf(TEXT("Skills.csv %s: 모르는 Trigger %s"), *Name.ToString(), *Row.Trigger));
		}
		Def.Cooldown = Row.Cooldown;
		Def.FirstDelay = Row.FirstDelay;
		Def.Windup = FMath::Max(Row.Windup, 0.f);
		Def.Hits = FMath::Max(Row.Hits, 1);
		Def.HitInterval = Row.HitInterval;
		Def.Radius = Row.Radius;
		Def.Reach = Row.Reach;
		Def.DamageScale = Row.DamageScale;
		Def.Impact = Row.Impact;
		Def.Recover = FMath::Max(Row.Recover, 0.f);
		Def.AutoCount = FMath::Max(Row.AutoCount, 1);
		Def.bUltimate = Row.Ultimate != 0;
		Def.DashSpeed = FMath::Max(Row.DashSpeed, 0.f);
		Def.SlowScale = FMath::Clamp(Row.SlowScale, 0.f, 1.f);
		Def.SlowTime = FMath::Max(Row.SlowTime, 0.f);
		Def.SummonLook = Row.SummonLook.IsEmpty() ? INDEX_NONE : Looks.IndexOfByPredicate([&Row](const FYJJUnitDef& Look) { return Look.Id == FName(*Row.SummonLook); });
		if (!Row.SummonLook.IsEmpty() && (Def.SummonUnit == INDEX_NONE || !Units[Def.SummonUnit].LookPicks.ContainsByPredicate([&Def](const FYJJLookPick& Choice) { return Choice.Look == Def.SummonLook; })))
		{
			Problem(FString::Printf(TEXT("Skills.csv %s: %s 에게 %s 모습이 없다 (Looks.csv)"), *Name.ToString(), *Row.Summon, *Row.SummonLook));
		}
		const int32 KindIndex = Algo::IndexOf(SkillKindNames, Row.Kind);
		Def.Kind = KindIndex != INDEX_NONE ? static_cast<EYJJSkillKind>(KindIndex) : EYJJSkillKind::Area;
		if (KindIndex == INDEX_NONE)
		{
			Problem(FString::Printf(TEXT("Skills.csv %s: 모르는 Kind %s"), *Name.ToString(), *Row.Kind));
		}
		if (Def.Unit == INDEX_NONE)
		{
			return;
		}
		// 내 영웅은 Manual 스킬이 여럿 (Heroes.csv 가 고른다), 보스는 저절로 쓰는 스킬이 여럿. 다른 유닛은 하나만
		const bool bHeroSkill = Units[Def.Unit].bHero && Def.Trigger == EYJJSkillTrigger::Manual;
		if (Units[Def.Unit].Skill != INDEX_NONE && !bHeroSkill && !Units[Def.Unit].bBoss)
		{
			Problem(FString::Printf(TEXT("Skills.csv %s: %s 는 이미 스킬이 있다"), *Name.ToString(), *Row.Unit));
			return;
		}
		if (Units[Def.Unit].Skill == INDEX_NONE)
		{
			Units[Def.Unit].Skill = Skills.Num();
		}
		if (!bHeroSkill)
		{
			Units[Def.Unit].AutoSkills.Add(Skills.Num());
		}
		Skills.Add(Def);
	});
}

void FYJJGameDatabase::LoadHeroes()
{
	Heroes.Reset();
	TArray<TPair<int32, FYJJHeroDef>> Sorted;
	const UDataTable* Table = LoadTable(TEXT("Heroes.csv"), FYJJHeroRow::StaticStruct());
	Table->ForeachRow<FYJJHeroRow>(ContextName, [this, &Sorted](const FName& Name, const FYJJHeroRow& Row)
	{
		FYJJHeroDef Def;
		Def.Id = Name;
		Def.DescKey = Row.DescKey;
		Def.bSoon = Row.Soon != 0;
		if (Def.bSoon)
		{
			Def.NameKey = TEXT("Unit.") + Name.ToString();
			Sorted.Emplace(Row.Order, Def);
			return;
		}
		Def.Unit = FindUnit(Name.ToString(), TEXT("Heroes.csv"));
		Def.NameKey = Def.Unit != INDEX_NONE ? Units[Def.Unit].NameKey : FString();
		for (const FString* SkillName : { &Row.Skill1, &Row.Skill2, &Row.Skill3 })
		{
			const int32 Skill = Skills.IndexOfByPredicate([SkillName](const FYJJSkillDef& Skill) { return Skill.Id == FName(**SkillName); });
			if (Skill == INDEX_NONE)
			{
				Problem(FString::Printf(TEXT("Heroes.csv %s: 모르는 스킬 %s"), *Name.ToString(), **SkillName));
				continue;
			}
			Def.Skills.Add(Skill);
		}
		if (Def.Unit != INDEX_NONE && !Units[Def.Unit].bHero)
		{
			Problem(FString::Printf(TEXT("Heroes.csv %s: Units.csv 에서 Hero=1 이 아니다"), *Name.ToString()));
		}
		Sorted.Emplace(Row.Order, Def);
	});
	Sorted.StableSort([](const TPair<int32, FYJJHeroDef>& A, const TPair<int32, FYJJHeroDef>& B) { return A.Key < B.Key; });
	for (const TPair<int32, FYJJHeroDef>& Entry : Sorted)
	{
		if (Entry.Value.Unit != INDEX_NONE || Entry.Value.bSoon)
		{
			Heroes.Add(Entry.Value);
		}
	}
	if (Heroes.Num() == 0 || Heroes[0].bSoon)
	{
		Problem(TEXT("Heroes.csv: 첫 줄에 출전할 수 있는 영웅이 없다"));
	}
}

bool FYJJGameDatabase::ParseTrigger(const FString& Name, EYJJTalkTrigger& Out)
{
	for (int32 Index = 0; Index < static_cast<int32>(EYJJTalkTrigger::Count); ++Index)
	{
		if (Name == YJJData::TriggerKey(static_cast<EYJJTalkTrigger>(Index)))
		{
			Out = static_cast<EYJJTalkTrigger>(Index);
			return true;
		}
	}
	return false;
}

void FYJJGameDatabase::LoadDialogues()
{
	Talks.Reset();
	const UDataTable* Table = LoadTable(TEXT("Dialogues.csv"), FYJJDialogueRow::StaticStruct());
	TArray<TPair<int32, const FYJJDialogueRow*>> Rows;
	Table->ForeachRow<FYJJDialogueRow>(ContextName, [&Rows](const FName& Name, const FYJJDialogueRow& Row)
	{
		Rows.Emplace(Row.Order, &Row);
	});
	Rows.StableSort([](const auto& A, const auto& B) { return A.Key < B.Key; });
	for (const auto& Entry : Rows)
	{
		const FYJJDialogueRow& Row = *Entry.Value;
		const FName TalkId(*Row.Talk);
		FYJJTalk* Talk = Talks.FindByPredicate([&TalkId](const FYJJTalk& Other) { return Other.Id == TalkId; });
		if (!Talk)
		{
			// 첫 줄(Order가 가장 작은 줄)이 조건을 정한다
			Talk = &Talks.AddDefaulted_GetRef();
			Talk->Id = TalkId;
			Talk->Stage = Row.Stage.IsEmpty() ? INDEX_NONE : Stages.IndexOfByPredicate([&Row](const FYJJStageDef& Def) { return Def.Id == FName(*Row.Stage); });
			if (!Row.Stage.IsEmpty() && Talk->Stage == INDEX_NONE)
			{
				Problem(FString::Printf(TEXT("Dialogues.csv %s: 모르는 스테이지 %s"), *Row.Talk, *Row.Stage));
			}
			if (!ParseTrigger(Row.Trigger, Talk->Trigger))
			{
				Problem(FString::Printf(TEXT("Dialogues.csv %s: 모르는 Trigger %s"), *Row.Talk, *Row.Trigger));
			}
			Talk->Wave = Row.Wave;
			Talk->MinWave = Row.MinWave;
			Talk->Param = Row.Param.IsEmpty() ? INDEX_NONE : FindUnit(Row.Param, TEXT("Dialogues.csv Param"));
			Talk->Chance = Row.Chance;
		}
		FYJJTalkLine& Line = Talk->Lines.AddDefaulted_GetRef();
		Line.Speaker = FindUnit(Row.Speaker, TEXT("Dialogues.csv Speaker"));
		Line.TextKey = Row.TextKey;
		Line.VoiceKey = VoiceFor(Row.Voice, Row.Speaker);
		Line.Duration = Row.Duration;
		Line.Delay = Row.Delay;
	}
}

void FYJJGameDatabase::LoadBuildings()
{
	Buildings.Reset();
	const UDataTable* Table = LoadTable(TEXT("Buildings.csv"), FYJJBuildingRow::StaticStruct());
	TArray<TPair<int32, FYJJBuildingDef>> Sorted;
	Table->ForeachRow<FYJJBuildingRow>(ContextName, [this, &Sorted](const FName& Name, const FYJJBuildingRow& Row)
	{
		FYJJBuildingDef Def;
		Def.Id = Name;
		Def.NameKey = Row.NameKey;
		Def.DescKey = Row.DescKey;
		Def.Unit = Row.Unit.IsEmpty() ? INDEX_NONE : FindUnit(Row.Unit, TEXT("Buildings.csv"));
		Def.Cost = Row.Cost;
		Def.BuildCostGrowth = Row.BuildCostGrowth;
		Def.UpgradeCost = Row.UpgradeCost;
		Def.UpgradeCostGrowth = Row.UpgradeCostGrowth;
		Def.SpawnInterval = Row.SpawnInterval;
		Def.SpawnCount = Row.SpawnCount;
		Def.CountPerLevel = Row.CountPerLevel;
		Def.IntervalScalePerLevel = Row.IntervalScalePerLevel;
		Def.StatPerLevel = Row.StatPerLevel;
		Def.AtlasCol = Row.AtlasCol;
		Def.IconCol = Row.IconCol;
		Def.BotWeight = Row.BotWeight;
		Def.BuyCost = Row.BuyCost;
		Def.YieldAmount = Row.YieldAmount;
		Def.bLocked = Row.Unlock != 0;
		Def.ThrowDamage = Row.ThrowDamage;
		Def.ThrowRadius = Row.ThrowRadius;
		Def.ThrowRange = Row.ThrowRange;
		Def.ThrowCap = Row.ThrowCap;
		Def.ThrowBurn = Row.ThrowBurn;
		Def.ThrowBurnTime = Row.ThrowBurnTime;
		if (Def.Throws() && (Def.ThrowRadius <= 0.f || Def.ThrowRange <= 0.f || Def.ThrowCap <= 0))
		{
			Problem(FString::Printf(TEXT("Buildings.csv %s: 던지기 반지름·거리·최대 마리가 0"), *Name.ToString()));
		}
		const int32 Yield = TArrayView<const TCHAR* const>(YieldNames).IndexOfByPredicate([&Row](const TCHAR* Key) { return Row.Yield == Key; });
		if (Yield == INDEX_NONE)
		{
			Problem(FString::Printf(TEXT("Buildings.csv %s: 모르는 Yield %s"), *Name.ToString(), *Row.Yield));
			return;
		}
		Def.Yield = static_cast<EYJJYield>(Yield);
		// 유닛 칸을 비우면 병사 없는 건물 (금고·부엌·북). 적었는데 못 찾으면 문제
		if ((!Row.Unit.IsEmpty() && Def.Unit == INDEX_NONE) || Def.SpawnInterval <= 0.f)
		{
			Problem(FString::Printf(TEXT("Buildings.csv %s: 유닛을 못 찾거나 생산 주기가 0"), *Name.ToString()));
			return;
		}
		Sorted.Emplace(Row.Order, Def);
	});
	Sorted.StableSort([](const TPair<int32, FYJJBuildingDef>& A, const TPair<int32, FYJJBuildingDef>& B) { return A.Key < B.Key; });
	for (const TPair<int32, FYJJBuildingDef>& Entry : Sorted)
	{
		Buildings.Add(Entry.Value);
	}
}

void FYJJGameDatabase::LoadStages()
{
	Stages.Reset();
	const UDataTable* StageTable = LoadTable(TEXT("Stages.csv"), FYJJStageRow::StaticStruct());
	TArray<TPair<int32, FYJJStageDef>> Sorted;
	StageTable->ForeachRow<FYJJStageRow>(ContextName, [this, &Sorted](const FName& Name, const FYJJStageRow& Row)
	{
		FYJJStageDef Def;
		Def.Id = Name;
		Def.NameKey = Row.NameKey;
		Def.HPScale = Row.HPScale;
		Def.MapPos = FVector2f(Row.MapX, Row.MapY);
		Def.Ground = Row.Ground;
		Def.WallHP = Row.WallHP;
		TArray<FString> Builds;
		Row.StartBuild.ParseIntoArrayWS(Builds);
		for (const FString& Build : Builds)
		{
			const int32 Building = FindBuilding(Build, TEXT("Stages.csv StartBuild"));
			if (Building != INDEX_NONE)
			{
				Def.StartBuild.Add(Building);
			}
		}
		TArray<FString> Camps;
		Row.Camps.ParseIntoArrayWS(Camps);
		for (const FString& Token : Camps)
		{
			FString UnitName, Where, X, Y, Scale;
			if (!Token.Split(TEXT("@"), &UnitName, &Where) || !Where.Split(TEXT("/"), &X, &Y))
			{
				Problem(FString::Printf(TEXT("Stages.csv Camps: '%s' 는 유닛@x/y 꼴이어야 한다"), *Token));
				continue;
			}
			FYJJCampSpot& Spot = Def.Camps.AddDefaulted_GetRef();
			if (Y.Split(CampHPMark, &Y, &Scale))
			{
				Spot.HPScale = FCString::Atof(*Scale);
			}
			Spot.Unit = FindUnit(UnitName, TEXT("Stages.csv Camps"));
			Spot.Pos = FVector2f(FCString::Atof(*X), FCString::Atof(*Y));
		}
		TArray<FString> Blockers;
		Row.Blockers.ParseIntoArrayWS(Blockers);
		for (const FString& Token : Blockers)
		{
			TArray<FString> Parts;
			Token.ParseIntoArray(Parts, TEXT("/"));
			if (Parts.Num() != BlockerFields)
			{
				Problem(FString::Printf(TEXT("Stages.csv Blockers: '%s' 는 x/y/반너비/반높이 꼴이어야 한다"), *Token));
				continue;
			}
			Def.Blockers.Emplace(FCString::Atof(*Parts[BlockerX]), FCString::Atof(*Parts[BlockerY]), FCString::Atof(*Parts[BlockerHalfW]), FCString::Atof(*Parts[BlockerHalfH]));
		}
		Def.MiniBoss = Row.MiniBoss.IsEmpty() ? INDEX_NONE : FindUnit(Row.MiniBoss, TEXT("Stages.csv MiniBoss"));
		Def.MiniBossEvery = Row.MiniBossEvery;
		Def.EnemyCap = Row.EnemyCap;
		Def.AllyCap = Row.AllyCap;
		TArray<FString> Chargers;
		Row.Chargers.ParseIntoArrayWS(Chargers);
		for (const FString& Charger : Chargers)
		{
			const int32 Unit = FindUnit(Charger, TEXT("Stages.csv Chargers"));
			if (Unit != INDEX_NONE)
			{
				Def.Chargers.Add(Unit);
			}
		}
		Def.ChargerFirst = Row.ChargerFirst;
		Def.ChargerEvery = Row.ChargerEvery;
		Def.Region = Regions.IndexOfByPredicate([&Row](const FYJJRegionDef& Region) { return Region.Id == FName(*Row.Region); });
		if (Def.Region == INDEX_NONE)
		{
			Problem(FString::Printf(TEXT("Stages.csv %s: 모르는 지역 %s"), *Name.ToString(), *Row.Region));
		}
		Sorted.Emplace(Row.Order, Def);
	});
	Sorted.StableSort([](const TPair<int32, FYJJStageDef>& A, const TPair<int32, FYJJStageDef>& B) { return A.Key < B.Key; });
	for (const TPair<int32, FYJJStageDef>& Entry : Sorted)
	{
		Stages.Add(Entry.Value);
	}

	const UDataTable* WaveTable = LoadTable(TEXT("Waves.csv"), FYJJWaveRow::StaticStruct());
	WaveTable->ForeachRow<FYJJWaveRow>(ContextName, [this](const FName& Name, const FYJJWaveRow& Row)
	{
		FYJJStageDef* Stage = Stages.FindByPredicate([&Row](const FYJJStageDef& Def) { return Def.Id == FName(*Row.Stage); });
		if (!Stage || Row.Wave < 1)
		{
			Problem(FString::Printf(TEXT("Waves.csv %s: 모르는 스테이지 %s 또는 웨이브 %d"), *Name.ToString(), *Row.Stage, Row.Wave));
			return;
		}
		if (Stage->Waves.Num() < Row.Wave)
		{
			Stage->Waves.SetNum(Row.Wave);
		}
		FYJJWaveLevel& Wave = Stage->Waves[Row.Wave - 1];
		FYJJWaveSpawn Spawn;
		Spawn.Unit = FindUnit(Row.Unit, TEXT("Waves.csv"));
		Spawn.Lane = INDEX_NONE;
		for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
		{
			if (Row.Lane == LaneNames[Lane])
			{
				Spawn.Lane = Lane;
			}
		}
		if (Spawn.Lane == INDEX_NONE && Row.Lane != AllLanesName)
		{
			Problem(FString::Printf(TEXT("Waves.csv %s: 모르는 길 %s"), *Name.ToString(), *Row.Lane));
		}
		Spawn.Rate = Row.Rate;
		Spawn.Burst = Row.Burst;
		if (Spawn.Unit != INDEX_NONE)
		{
			Wave.Spawns.Add(Spawn);
		}
	});
	// 단계: 깬 방어선 수로 열리고, 반격 시간·압박
	TArray<TArray<uint8>> PhaseSeen;
	PhaseSeen.SetNum(Stages.Num());
	const UDataTable* PhaseTable = LoadTable(TEXT("Phases.csv"), FYJJPhaseRow::StaticStruct());
	PhaseTable->ForeachRow<FYJJPhaseRow>(ContextName, [this, &PhaseSeen](const FName& Name, const FYJJPhaseRow& Row)
	{
		const int32 StageIndex = Stages.IndexOfByPredicate([&Row](const FYJJStageDef& Def) { return Def.Id == FName(*Row.Stage); });
		if (StageIndex == INDEX_NONE || !Stages[StageIndex].Waves.IsValidIndex(Row.Wave - 1))
		{
			Problem(FString::Printf(TEXT("Phases.csv %s: Waves.csv 에 없는 스테이지 %s 또는 웨이브 %d"), *Name.ToString(), *Row.Stage, Row.Wave));
			return;
		}
		FYJJWaveLevel& Wave = Stages[StageIndex].Waves[Row.Wave - 1];
		Wave.Duration = Row.Duration;
		Wave.Counter = Row.Counter;
		Wave.Calm = Row.Calm;
		Wave.Push = Row.Push;
		PhaseSeen[StageIndex].SetNumZeroed(Stages[StageIndex].Waves.Num());
		PhaseSeen[StageIndex][Row.Wave - 1] = 1;
	});
	for (int32 StageIndex = 0; StageIndex < Stages.Num(); ++StageIndex)
	{
		for (int32 Index = 0; Index < Stages[StageIndex].Waves.Num(); ++Index)
		{
			if (!PhaseSeen[StageIndex].IsValidIndex(Index) || !PhaseSeen[StageIndex][Index])
			{
				Problem(FString::Printf(TEXT("Phases.csv: %s %d웨이브 줄이 없다"), *Stages[StageIndex].Id.ToString(), Index + 1));
			}
		}
	}
	// 시작 컷씬
	const UDataTable* CutTable = LoadTable(TEXT("Cutscenes.csv"), FYJJCutsceneRow::StaticStruct());
	TArray<TPair<int32, TPair<int32, FYJJCutLine>>> Lines;
	CutTable->ForeachRow<FYJJCutsceneRow>(ContextName, [this, &Lines](const FName& Name, const FYJJCutsceneRow& Row)
	{
		const int32 Stage = Stages.IndexOfByPredicate([&Row](const FYJJStageDef& Def) { return Def.Id == FName(*Row.Stage); });
		if (Stage == INDEX_NONE)
		{
			Problem(FString::Printf(TEXT("Cutscenes.csv %s: 모르는 스테이지 %s"), *Name.ToString(), *Row.Stage));
			return;
		}
		FYJJCutLine Line;
		Line.bTitle = Row.Speaker == TitleName;
		Line.Speaker = Line.bTitle ? INDEX_NONE : FindUnit(Row.Speaker, TEXT("Cutscenes.csv"));
		Line.VoiceKey = VoiceFor(Row.Voice, Row.Speaker);
		Line.TextKey = Row.TextKey;
		Line.Duration = Row.Duration;
		Line.Camera = FVector2f(Row.CamX, Row.CamY);
		Line.Zoom = Row.Zoom;
		Lines.Emplace(Stage, TPair<int32, FYJJCutLine>(Row.Order, Line));
	});
	Lines.StableSort([](const auto& A, const auto& B) { return A.Value.Key < B.Value.Key; });
	for (const auto& Entry : Lines)
	{
		Stages[Entry.Key].Cutscene.Add(Entry.Value.Value);
	}

	for (const FYJJStageDef& Stage : Stages)
	{
		if (Stage.Waves.Num() == 0)
		{
			Problem(FString::Printf(TEXT("Waves.csv: %s 스테이지에 웨이브가 없다"), *Stage.Id.ToString()));
		}
		for (int32 Index = 0; Index < Stage.Waves.Num(); ++Index)
		{
			if (Stage.Waves[Index].Spawns.Num() == 0)
			{
				Problem(FString::Printf(TEXT("Waves.csv: %s %d웨이브가 비었다"), *Stage.Id.ToString(), Index + 1));
			}
		}
	}
}

bool FYJJGameDatabase::ParseStat(const FString& Name, EYJJStat& Out)
{
	for (int32 Index = 0; Index < static_cast<int32>(EYJJStat::Count); ++Index)
	{
		if (Name == YJJData::StatKey(static_cast<EYJJStat>(Index)))
		{
			Out = static_cast<EYJJStat>(Index);
			return true;
		}
	}
	return false;
}

bool FYJJGameDatabase::ParseSpecial(const FString& Name, EYJJSpecial& Out)
{
	for (int32 Index = 1; Index < static_cast<int32>(EYJJSpecial::Count); ++Index)
	{
		if (Name == YJJData::SpecialKey(static_cast<EYJJSpecial>(Index)))
		{
			Out = static_cast<EYJJSpecial>(Index);
			return true;
		}
	}
	return false;
}

void FYJJGameDatabase::ReadEffects(const TCHAR* File, const FName& Name, const FYJJEffectRow& Row, FYJJPerkDef& Def)
{
	Def.NameKey = Row.NameKey;
	auto AddMod = [this, File, &Def, &Name](const FString& Stat, const FString& Target, float Value)
	{
		if (Stat.IsEmpty())
		{
			return;
		}
		FYJJPerkDef::FMod Mod;
		if (!ParseStat(Stat, Mod.Stat))
		{
			Problem(FString::Printf(TEXT("%s %s: 모르는 능력치 %s"), File, *Name.ToString(), *Stat));
			return;
		}
		Mod.Building = Target.IsEmpty() ? INDEX_NONE : FindBuilding(Target, File);
		Mod.Value = Value;
		Def.Mods.Add(Mod);
	};
	AddMod(Row.Stat, Row.Target, Row.Value);
	AddMod(Row.Stat2, Row.Target2, Row.Value2);
	if (!Row.Special.IsEmpty())
	{
		if (!ParseSpecial(Row.Special, Def.Special.Kind))
		{
			Problem(FString::Printf(TEXT("%s %s: 모르는 특수 효과 %s"), File, *Name.ToString(), *Row.Special));
		}
		Def.Special.Target = Row.SpecialTarget.IsEmpty() ? INDEX_NONE
			: Row.SpecialTarget == TEXT("Hero") ? FYJJPerkDef::HeroTarget
			: FindBuilding(Row.SpecialTarget, File);
		Def.Special.A = Row.SpecialA;
		Def.Special.B = Row.SpecialB;
	}
}

void FYJJGameDatabase::LoadCards()
{
	Cards.Reset();
	const UDataTable* Table = LoadTable(TEXT("Cards.csv"), FYJJCardRow::StaticStruct());
	Table->ForeachRow<FYJJCardRow>(ContextName, [this](const FName& Name, const FYJJCardRow& Row)
	{
		FYJJPerkDef& Def = Cards.AddDefaulted_GetRef();
		Def.Id = Name;
		Def.Kind = EYJJPerkKind::Notable;
		Def.Icon = Row.Icon;
		Def.FlavorKey = Row.FlavorKey;
		Def.GradeScale = Row.GradeScale == TEXT("A") ? EYJJGradeScale::A : Row.GradeScale == TEXT("B") ? EYJJGradeScale::B : EYJJGradeScale::None;
		Def.bLocked = Row.Unlock != 0;
		Def.SoupUnit = Row.SoupUnit.IsEmpty() ? INDEX_NONE : FindUnit(Row.SoupUnit, TEXT("Cards.csv SoupUnit"));
		Def.SoupCount = Row.SoupCount;
		ReadEffects(TEXT("Cards.csv"), Name, Row, Def);
	});
}

int32 FYJJGameDatabase::FindCard(const FString& Id, const TCHAR* Where)
{
	const FName Key(*Id);
	const int32 Index = Cards.IndexOfByPredicate([&Key](const FYJJPerkDef& Def) { return Def.Id == Key; });
	if (Index == INDEX_NONE)
	{
		Problem(FString::Printf(TEXT("%s: 모르는 양념 %s"), Where, *Id));
	}
	return Index;
}

void FYJJGameDatabase::LoadLoot()
{
	Loot.Reset();
	const UDataTable* Table = LoadTable(TEXT("Loot.csv"), FYJJLootRow::StaticStruct());
	Table->ForeachRow<FYJJLootRow>(ContextName, [this](const FName& Name, const FYJJLootRow& Row)
	{
		const int32 Kind = TArrayView<const TCHAR* const>(LootKindNames).IndexOfByPredicate([&Row](const TCHAR* Key) { return Row.Kind == Key; });
		if (Kind == INDEX_NONE)
		{
			Problem(FString::Printf(TEXT("Loot.csv %s: 모르는 Kind %s"), *Name.ToString(), *Row.Kind));
			return;
		}
		FYJJLootDef& Def = Loot.AddDefaulted_GetRef();
		Def.Id = Name;
		Def.Kind = static_cast<EYJJLootKind>(Kind);
		Def.NameKey = Row.NameKey;
		Def.DescKey = Row.DescKey;
		Def.Icon = Row.Icon;
		Def.Value = Row.Value;
		Def.Weight = Row.Weight;
		Def.Max = Row.Max;
		if (!Row.Stage.IsEmpty())
		{
			Def.Stage = Stages.IndexOfByPredicate([&Row](const FYJJStageDef& Stage) { return Stage.Id == FName(*Row.Stage); });
			if (Def.Stage == INDEX_NONE)
			{
				Problem(FString::Printf(TEXT("Loot.csv %s: 모르는 스테이지 %s"), *Name.ToString(), *Row.Stage));
			}
		}
		if (!Row.Target.IsEmpty())
		{
			Def.Target = Def.Kind == EYJJLootKind::Seasoning ? FindCard(Row.Target, TEXT("Loot.csv")) : Def.Kind == EYJJLootKind::Barracks ? FindBuilding(Row.Target, TEXT("Loot.csv")) : INDEX_NONE;
		}
	});
}

void FYJJGameDatabase::LoadRecipes()
{
	Recipes.Reset();
	const UDataTable* Table = LoadTable(TEXT("Recipes.csv"), FYJJRecipeRow::StaticStruct());
	Table->ForeachRow<FYJJRecipeRow>(ContextName, [this](const FName& Name, const FYJJRecipeRow& Row)
	{
		FYJJRecipeDef Def;
		Def.Id = Name;
		Def.CardA = FindCard(Row.CardA, TEXT("Recipes.csv"));
		Def.CardB = FindCard(Row.CardB, TEXT("Recipes.csv"));
		Def.NameKey = Row.NameKey;
		Def.DescKey = Row.DescKey;
		Def.Building = Row.Target.IsEmpty() ? INDEX_NONE : FindBuilding(Row.Target, TEXT("Recipes.csv"));
		Def.Value = Row.Value;
		if (!ParseStat(Row.Stat, Def.Stat))
		{
			Problem(FString::Printf(TEXT("Recipes.csv %s: 모르는 능력치 %s"), *Name.ToString(), *Row.Stat));
			return;
		}
		if (Def.CardA != INDEX_NONE && Def.CardB != INDEX_NONE)
		{
			Recipes.Add(Def);
		}
	});
}

void FYJJGameDatabase::LoadModifiers()
{
	Modifiers.Reset();
	const UDataTable* Table = LoadTable(TEXT("Modifiers.csv"), FYJJModifierRow::StaticStruct());
	Table->ForeachRow<FYJJModifierRow>(ContextName, [this](const FName& Name, const FYJJModifierRow& Row)
	{
		const int32 Kind = TArrayView<const TCHAR* const>(ModifierKindNames).IndexOfByPredicate([&Row](const TCHAR* Key) { return Row.Kind == Key; });
		if (Kind == INDEX_NONE)
		{
			Problem(FString::Printf(TEXT("Modifiers.csv %s: 모르는 Kind %s"), *Name.ToString(), *Row.Kind));
			return;
		}
		FYJJModifierDef& Def = Modifiers.AddDefaulted_GetRef();
		Def.Id = Name;
		Def.Kind = static_cast<EYJJModifierKind>(Kind);
		Def.NameKey = Row.NameKey;
		Def.DescKey = Row.DescKey;
		Def.Value = Row.Value;
		Def.Weight = Row.Weight;
	});
}

void FYJJGameDatabase::LoadSpells()
{
	for (TArray<FYJJSpellLevel>& Levels : SpellLevels)
	{
		Levels.Reset();
	}
	const UDataTable* Table = LoadTable(TEXT("Spells.csv"), FYJJSpellRow::StaticStruct());
	Table->ForeachRow<FYJJSpellRow>(ContextName, [this](const FName& Name, const FYJJSpellRow& Row)
	{
		int32 Spell = INDEX_NONE;
		if (!ParseSpell(Row.Spell, Spell))
		{
			Problem(FString::Printf(TEXT("Spells.csv %s: 모르는 주문 %s"), *Name.ToString(), *Row.Spell));
			return;
		}
		FYJJSpellLevel& Level = SpellLevels[Spell].AddDefaulted_GetRef();
		Level.Level = Row.Level;
		Level.Power = Row.Power;
		Level.Radius = Row.Radius;
		Level.Cooldown = Row.Cooldown;
		Level.Duration = Row.Duration;
		Level.A = Row.A;
		Level.B = Row.B;
		if (!Row.Fx.IsEmpty() && !ParseSpellFx(Row.Fx, Level.Fx))
		{
			Problem(FString::Printf(TEXT("Spells.csv %s: 모르는 특수 효과 %s"), *Name.ToString(), *Row.Fx));
		}
	});
	for (int32 Spell = 0; Spell < static_cast<int32>(EYJJSpell::Count); ++Spell)
	{
		SpellLevels[Spell].Sort([](const FYJJSpellLevel& A, const FYJJSpellLevel& B) { return A.Level < B.Level; });
		if (SpellLevels[Spell].Num() == 0)
		{
			Problem(FString::Printf(TEXT("Spells.csv: %s 줄이 없다"), YJJData::SpellKey(static_cast<EYJJSpell>(Spell))));
			SpellLevels[Spell].AddDefaulted();
		}
	}
}

bool FYJJGameDatabase::ParseSpell(const FString& Name, int32& Out)
{
	for (int32 Index = 0; Index < static_cast<int32>(EYJJSpell::Count); ++Index)
	{
		if (Name == YJJData::SpellKey(static_cast<EYJJSpell>(Index)))
		{
			Out = Index;
			return true;
		}
	}
	return false;
}

bool FYJJGameDatabase::ParseSpellFx(const FString& Name, EYJJSpellFx& Out)
{
	for (int32 Index = 1; Index < static_cast<int32>(EYJJSpellFx::Count); ++Index)
	{
		if (Name == YJJData::SpellFxKey(static_cast<EYJJSpellFx>(Index)))
		{
			Out = static_cast<EYJJSpellFx>(Index);
			return true;
		}
	}
	return false;
}

void FYJJGameDatabase::LoadPerks()
{
	Perks.Reset();
	const UDataTable* Table = LoadTable(TEXT("Perks.csv"), FYJJPerkRow::StaticStruct());
	TArray<FString> LinkNames;
	Table->ForeachRow<FYJJPerkRow>(ContextName, [this, &LinkNames](const FName& Name, const FYJJPerkRow& Row)
	{
		FYJJPerkDef& Def = Perks.AddDefaulted_GetRef();
		Def.Id = Name;
		Def.Kind = Row.Kind == TEXT("Start") ? EYJJPerkKind::Start
			: Row.Kind == TEXT("Notable") ? EYJJPerkKind::Notable
			: Row.Kind == TEXT("Keystone") ? EYJJPerkKind::Keystone
			: Row.Kind == TEXT("Spell") ? EYJJPerkKind::Spell
			: EYJJPerkKind::Small;
		Def.Pos = FVector2f(Row.X, Row.Y);
		if (Def.Kind == EYJJPerkKind::Spell && !ParseSpell(Row.Spell, Def.Spell))
		{
			Problem(FString::Printf(TEXT("Perks.csv %s: 모르는 주문 %s"), *Name.ToString(), *Row.Spell));
			Def.Kind = EYJJPerkKind::Small;
		}
		ReadEffects(TEXT("Perks.csv"), Name, Row, Def);
		Def.Icon = Row.Icon;
		LinkNames.Add(Row.Links);
	});

	// 이름 → 번호 (양쪽 모두에 적힌 선이라도 한 번만)
	for (int32 Perk = 0; Perk < Perks.Num(); ++Perk)
	{
		TArray<FString> Names;
		LinkNames[Perk].ParseIntoArrayWS(Names);
		for (const FString& LinkName : Names)
		{
			const int32 Other = Perks.IndexOfByPredicate([&LinkName](const FYJJPerkDef& Def) { return Def.Id == FName(*LinkName); });
			if (Other == INDEX_NONE)
			{
				Problem(FString::Printf(TEXT("Perks.csv %s: 모르는 이웃 %s"), *Perks[Perk].Id.ToString(), *LinkName));
				continue;
			}
			Perks[Perk].Links.AddUnique(Other);
			Perks[Other].Links.AddUnique(Perk);
		}
	}
}

// ---------------------------------------------------------------------------------------------

const FYJJTuning& YJJData::Tune() { return FYJJGameDatabase::Get().Tuning; }
const FYJJUILayout& YJJData::Layout() { return FYJJGameDatabase::Get().Layout; }
TConstArrayView<FYJJUnitDef> YJJData::Units() { return FYJJGameDatabase::Get().Units; }
const FYJJUnitDef& YJJData::Unit(int32 Index) { return FYJJGameDatabase::Get().Units[Index]; }
TConstArrayView<FYJJUnitDef> YJJData::Looks() { return FYJJGameDatabase::Get().Looks; }
const FYJJUnitDef& YJJData::Look(int32 Index) { return FYJJGameDatabase::Get().Looks[Index]; }
TConstArrayView<FYJJBuildingDef> YJJData::Buildings() { return FYJJGameDatabase::Get().Buildings; }
const FYJJBuildingDef& YJJData::Building(int32 Index) { return FYJJGameDatabase::Get().Buildings[Index]; }
TConstArrayView<FYJJStageDef> YJJData::Stages() { return FYJJGameDatabase::Get().Stages; }
TConstArrayView<FYJJRegionDef> YJJData::Regions() { return FYJJGameDatabase::Get().Regions; }

int32 YJJData::HeroUnit()
{
	const TArray<FYJJHeroDef>& Heroes = FYJJGameDatabase::Get().Heroes;
	return Heroes.Num() > 0 ? Heroes[0].Unit : FYJJGameDatabase::Get().Units.IndexOfByPredicate([](const FYJJUnitDef& Def) { return Def.bHero; });
}
TConstArrayView<FYJJPerkDef> YJJData::Perks() { return FYJJGameDatabase::Get().Perks; }
TConstArrayView<FYJJPerkDef> YJJData::Cards() { return FYJJGameDatabase::Get().Cards; }
TConstArrayView<FYJJRaceDef> YJJData::Races() { return FYJJGameDatabase::Get().Races; }
TConstArrayView<FYJJBrothStage> YJJData::Broth() { return FYJJGameDatabase::Get().Broth; }
TConstArrayView<FYJJBoilStage> YJJData::Boil() { return FYJJGameDatabase::Get().Boil; }
TConstArrayView<FYJJCardGrade> YJJData::CardGrades() { return FYJJGameDatabase::Get().CardGrades; }
TConstArrayView<FYJJSynergy> YJJData::Synergies() { return FYJJGameDatabase::Get().Synergies; }
TConstArrayView<FYJJDecorDef> YJJData::Decors() { return FYJJGameDatabase::Get().Decors; }
TConstArrayView<FYJJDecorPlace> YJJData::DecorPlaces() { return FYJJGameDatabase::Get().DecorPlaces; }
TConstArrayView<FYJJSkillDef> YJJData::Skills() { return FYJJGameDatabase::Get().Skills; }
float YJJData::CounterScale(int32 AttackerType, int32 VictimType)
{
	const FYJJGameDatabase& Db = FYJJGameDatabase::Get();
	const int32 Attacker = Db.Units.IsValidIndex(AttackerType) ? Db.Units[AttackerType].Tag : INDEX_NONE;
	const int32 Victim = Db.Units.IsValidIndex(VictimType) ? Db.Units[VictimType].Tag : INDEX_NONE;
	const int32 Count = Db.CounterTags.Num();
	return Attacker != INDEX_NONE && Victim != INDEX_NONE ? Db.CounterScales[Attacker * Count + Victim] : 1.f;
}
const FYJJSkillDef& YJJData::Skill(int32 Index) { return FYJJGameDatabase::Get().Skills[Index]; }
TConstArrayView<FYJJHeroDef> YJJData::Heroes() { return FYJJGameDatabase::Get().Heroes; }
const TCHAR* YJJData::SkillKindKey(EYJJSkillKind Kind) { return FYJJGameDatabase::SkillKindNames[FMath::Clamp(static_cast<int32>(Kind), 0, static_cast<int32>(EYJJSkillKind::Count) - 1)]; }
int32 YJJData::HeroIndex(const FName& Id)
{
	const int32 Index = FYJJGameDatabase::Get().Heroes.IndexOfByPredicate([&Id](const FYJJHeroDef& Def) { return Def.Id == Id; });
	return Index != INDEX_NONE ? Index : 0;
}
TConstArrayView<FYJJTalk> YJJData::Talks() { return FYJJGameDatabase::Get().Talks; }
TConstArrayView<FYJJLootDef> YJJData::Loot() { return FYJJGameDatabase::Get().Loot; }
TConstArrayView<FYJJRecipeDef> YJJData::Recipes() { return FYJJGameDatabase::Get().Recipes; }
TConstArrayView<FYJJModifierDef> YJJData::Modifiers() { return FYJJGameDatabase::Get().Modifiers; }
int32 YJJData::BuildingIndex(const FName& Id) { return Buildings().IndexOfByPredicate([&Id](const FYJJBuildingDef& Def) { return Def.Id == Id; }); }
int32 YJJData::CardIndex(const FName& Id) { return Cards().IndexOfByPredicate([&Id](const FYJJPerkDef& Def) { return Def.Id == Id; }); }
int32 YJJData::LootIndex(const FName& Id) { return Loot().IndexOfByPredicate([&Id](const FYJJLootDef& Def) { return Def.Id == Id; }); }
int32 YJJData::RecipeIndex(const FName& Id) { return Recipes().IndexOfByPredicate([&Id](const FYJJRecipeDef& Def) { return Def.Id == Id; }); }

const TCHAR* YJJData::TriggerKey(EYJJTalkTrigger Trigger)
{
	switch (Trigger)
	{
	case EYJJTalkTrigger::StageStart: return TEXT("StageStart");
	case EYJJTalkTrigger::WaveStart: return TEXT("WaveStart");
	case EYJJTalkTrigger::BossAppear: return TEXT("BossAppear");
	case EYJJTalkTrigger::Promote: return TEXT("Promote");
	case EYJJTalkTrigger::PotOpen: return TEXT("PotOpen");
	case EYJJTalkTrigger::PotOverflow: return TEXT("PotOverflow");
	case EYJJTalkTrigger::HeroLow: return TEXT("HeroLow");
	case EYJJTalkTrigger::PotReady: return TEXT("PotReady");
	case EYJJTalkTrigger::BossDown: return TEXT("BossDown");
	case EYJJTalkTrigger::CampDown: return TEXT("CampDown");
	case EYJJTalkTrigger::LineBroken: return TEXT("LineBroken");
	case EYJJTalkTrigger::Assault: return TEXT("Assault");
	case EYJJTalkTrigger::Charger: return TEXT("Charger");
	case EYJJTalkTrigger::MiniBossAppear: return TEXT("MiniBossAppear");
	case EYJJTalkTrigger::RecipeFound: return TEXT("RecipeFound");
	case EYJJTalkTrigger::CastleDown: return TEXT("CastleDown");
	default: return TEXT("");
	}
}

const TCHAR* YJJData::StatKey(EYJJStat Stat)
{
	switch (Stat)
	{
	case EYJJStat::HP: return TEXT("HP");
	case EYJJStat::Damage: return TEXT("Damage");
	case EYJJStat::AttackSpeed: return TEXT("AttackSpeed");
	case EYJJStat::MoveSpeed: return TEXT("MoveSpeed");
	case EYJJStat::SpawnRate: return TEXT("SpawnRate");
	case EYJJStat::SpawnCount: return TEXT("SpawnCount");
	case EYJJStat::Multishot: return TEXT("Multishot");
	case EYJJStat::Splash: return TEXT("Splash");
	case EYJJStat::Gold: return TEXT("Gold");
	case EYJJStat::Souls: return TEXT("Souls");
	case EYJJStat::HeroHP: return TEXT("HeroHP");
	case EYJJStat::SpellPower: return TEXT("SpellPower");
	case EYJJStat::SpellCooldown: return TEXT("SpellCooldown");
	default: return TEXT("");
	}
}

bool YJJData::IsFlatStat(EYJJStat Stat)
{
	return Stat == EYJJStat::SpawnCount || Stat == EYJJStat::Multishot;
}

const TCHAR* YJJData::SpellKey(EYJJSpell Spell)
{
	switch (Spell)
	{
	case EYJJSpell::Meteor: return TEXT("Meteor");
	case EYJJSpell::Rally: return TEXT("Rally");
	case EYJJSpell::Ladle: return TEXT("Ladle");
	default: return TEXT("");
	}
}

const TCHAR* YJJData::SpellFxKey(EYJJSpellFx Fx)
{
	switch (Fx)
	{
	case EYJJSpellFx::Burn: return TEXT("Burn");
	case EYJJSpellFx::Shower: return TEXT("Shower");
	case EYJJSpellFx::Heal: return TEXT("Heal");
	case EYJJSpellFx::Reinforce: return TEXT("Reinforce");
	default: return TEXT("");
	}
}

TConstArrayView<FYJJSpellLevel> YJJData::SpellLevels(EYJJSpell Spell)
{
	return FYJJGameDatabase::Get().SpellLevels[static_cast<int32>(Spell)];
}

int32 YJJData::SpellMaxLevel(EYJJSpell Spell)
{
	return SpellLevels(Spell).Num();
}

FYJJSpellStats YJJData::SpellStats(EYJJSpell Spell, int32 Level)
{
	const TConstArrayView<FYJJSpellLevel> Levels = SpellLevels(Spell);
	const int32 Last = FMath::Clamp(Level, 1, Levels.Num()) - 1;
	FYJJSpellStats Stats;
	Stats.Level = Last + 1;
	Stats.Power = Levels[Last].Power;
	Stats.Radius = Levels[Last].Radius;
	Stats.Cooldown = Levels[Last].Cooldown;
	Stats.Duration = Levels[Last].Duration;
	for (int32 Index = 0; Index <= Last; ++Index)
	{
		const FYJJSpellLevel& Row = Levels[Index];
		if (Row.Fx != EYJJSpellFx::None)
		{
			const int32 Fx = static_cast<int32>(Row.Fx);
			Stats.bFx[Fx] = true;
			Stats.FxA[Fx] = Row.A;
			Stats.FxB[Fx] = Row.B;
		}
	}
	return Stats;
}

const TCHAR* YJJData::SpecialKey(EYJJSpecial Special)
{
	switch (Special)
	{
	case EYJJSpecial::LastStand: return TEXT("LastStand");
	case EYJJSpecial::Revive: return TEXT("Revive");
	case EYJJSpecial::HeroRegen: return TEXT("HeroRegen");
	case EYJJSpecial::Fury: return TEXT("Fury");
	case EYJJSpecial::ArrowBurst: return TEXT("ArrowBurst");
	case EYJJSpecial::ExtraShot: return TEXT("ExtraShot");
	case EYJJSpecial::GoldBurst: return TEXT("GoldBurst");
	case EYJJSpecial::SoulBurst: return TEXT("SoulBurst");
	case EYJJSpecial::Shockwave: return TEXT("Shockwave");
	case EYJJSpecial::MeteorTwice: return TEXT("MeteorTwice");
	case EYJJSpecial::RallyHeal: return TEXT("RallyHeal");
	case EYJJSpecial::Thorns: return TEXT("Thorns");
	case EYJJSpecial::Lifesteal: return TEXT("Lifesteal");
	default: return TEXT("");
	}
}
