#include "UI/YJJWaveHUD.h"
#include "Async/Async.h"
#include "BatchedElements.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Meta/YJJOptions.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/ScopedTimers.h"
#include "Render/YJJTextureLoader.h"
#include "Rendering/SlateRenderer.h"
#include "Sim/YJJBattle.h"
#include "UI/YJJUIStyle.h"
#include "YJJWave.h"
#include "YJJWaveGameMode.h"

// ---------------------------------------------------------------------------------------------
// 아틀라스

void FYJJAtlas::Init(UTexture2D* InTexture, float CellPixels, int32 InFrameMul, int32 LogicalColumns)
{
	Texture = InTexture;
	if (!Texture)
	{
		return;
	}
	SheetColumns = FMath::Max(1, FMath::RoundToInt(Texture->GetSizeX() / CellPixels));
	Columns = LogicalColumns > 0 ? LogicalColumns : SheetColumns;
	FrameMul = FMath::Max(1, InFrameMul);
	CellUV = FVector2f(CellPixels / Texture->GetSizeX(), CellPixels / Texture->GetSizeY());
}

FVector2f FYJJAtlas::UV(int32 Cell) const
{
	return UV(Cell % Columns, Cell / Columns);
}

FVector2f FYJJAtlas::UV(int32 Column, int32 Row, int32 Sub) const
{
	// 논리 칸 (줄, 칸, 중간) → 그림 파일에서 줄줄이 이어 놓은 칸
	const int32 Index = (Row * Columns + Column) * FrameMul + FMath::Clamp(Sub, 0, FrameMul - 1);
	return FVector2f((Index % SheetColumns) * CellUV.X, (Index / SheetColumns) * CellUV.Y);
}

// ---------------------------------------------------------------------------------------------
// 준비

AYJJWaveHUD::AYJJWaveHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

const FYJJUILayout& AYJJWaveHUD::UI() const
{
	return YJJData::Layout();
}

FYJJBattle* AYJJWaveHUD::Battle() const
{
	AYJJWaveGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AYJJWaveGameMode>() : nullptr;
	return Mode ? &Mode->BattleNoWait() : nullptr;
}

FYJJBattle* AYJJWaveHUD::EditBattle() const
{
	AYJJWaveGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AYJJWaveGameMode>() : nullptr;
	return Mode ? &Mode->GetBattle() : nullptr;
}

const FYJJHordeView& AYJJWaveHUD::View() const
{
	return GetWorld()->GetAuthGameMode<AYJJWaveGameMode>()->GetView();
}

void AYJJWaveHUD::BeginPlay()
{
	Super::BeginPlay();
	Random.Initialize(AYJJWaveGameMode::SeedOr(static_cast<int32>(FPlatformTime::Cycles())));
	// 화면은 전부 Canvas 가 그린다. 텅 빈 3D 장면까지 그리면 헛일이고, 그 뒷정리(FSceneExtensionsUpdaters)에서 튕긴 적이 있다 (Bugs.md 14)
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->bDisableWorldRendering = true;
	}
	LoadArt();
	ResetBattleView();
}

void AYJJWaveHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	PointTextures.Release();
	Super::EndPlay(Reason);
}

void AYJJWaveHUD::LoadArt()
{
	const double Start = FPlatformTime::Seconds();
	// 늘 쓰는 그림은 코어마다 동시에 푼다. 큰 유닛(보스·영웅·진지)은 판마다 그 판에 나오는 것만 (PrepareBattleArt)
	TArray<FString> MipFiles;
	for (const TCHAR* File : MipArtFiles)
	{
		MipFiles.Add(File);
	}
	const TArray<UTexture2D*> Mipped = FYJJTextureLoader::LoadMany(MipFiles, true);
	UnitTexture = Mipped[MipUnits];
	FxTexture = Mipped[MipFx];
	BuildingTexture = Mipped[MipBuildings];
	UiTexture = Mipped[MipUi];
	PropTexture = Mipped[MipProps];
	SmoothUnitTexture = Mipped[MipSmoothUnits];
	BuildingShadowTexture = Mipped[MipBuildingShadows];
	CampShadowTexture = Mipped[MipCampShadows];
	ShopTexture = Mipped[MipShop];
	PosterTexture = Mipped[MipPoster];
	SpotTexture = Mipped[MipSpots];
	CastleTexture = Mipped[MipCastle];
	const FString MenuGround = GroundFileFor(0, false);
	const TArray<FString> FlatFiles = { MenuGround };
	const TArray<UTexture2D*> Flat = FYJJTextureLoader::LoadMany(FlatFiles, false);
	GroundTextures.Add(MenuGround, Flat[0]);
	GroundTexture = Flat[0];
	UnitAtlas.Init(UnitTexture, UI().UnitCell);
	SmoothAtlas.Init(SmoothUnitTexture, UI().SmoothCell);
	BigUnitTextures.Reset();
	BigAtlases.Reset();
	PendingBigArt.Reset();
	for (const FYJJUnitDef& Def : YJJData::Units())
	{
		if (Def.BigRow != INDEX_NONE && BigAtlases.Num() <= Def.BigRow)
		{
			BigAtlases.SetNum(Def.BigRow + 1);
			BigUnitTextures.SetNum(Def.BigRow + 1);
		}
	}
	FxAtlas.Init(FxTexture, UI().FxCell);
	BuildingAtlas.Init(BuildingTexture, UI().BuildingCell);
	UiAtlas.Init(UiTexture, UI().UiCell);
	BaseFont = LoadObject<UFont>(nullptr, BaseFontPath);
	UE_LOG(LogYJJWave, Display, TEXT("[Art] 기본 그림 %d장 %.0fms"), MipFiles.Num() + FlatFiles.Num(), (FPlatformTime::Seconds() - Start) * MsPerSecond);
	LogArtMemory(TEXT("시작"));
}

TBitArray<> AYJJWaveHUD::BattleUnits() const
{
	const TConstArrayView<FYJJUnitDef> Units = YJJData::Units();
	TBitArray<> Wanted(false, Units.Num());
	const FYJJBattle* Current = Battle();
	if (!Current || !YJJData::Stages().IsValidIndex(Current->Stage))
	{
		return Wanted;
	}
	TArray<int32> Open;
	const auto Add = [&Wanted, &Open, &Units](int32 Unit)
	{
		if (Units.IsValidIndex(Unit) && !Wanted[Unit])
		{
			Wanted[Unit] = true;
			Open.Add(Unit);
		}
	};
	const FYJJStageDef& Stage = YJJData::Stages()[Current->Stage];
	for (const FYJJWaveLevel& Wave : Stage.Waves)
	{
		for (const FYJJWaveSpawn& Spawn : Wave.Spawns)
		{
			Add(Spawn.Unit);
		}
	}
	for (const FYJJCampSpot& Camp : Stage.Camps)
	{
		Add(Camp.Unit);
	}
	// 병영은 판 중에 무엇이든 지을 수 있다
	for (const FYJJBuildingDef& Building : YJJData::Buildings())
	{
		Add(Building.Unit);
	}
	// 국물 병사: 양념마다 한 종류
	for (const FYJJPerkDef& Card : YJJData::Cards())
	{
		Add(Card.SoupUnit);
	}
	Add(Current->HeroDef().Unit);
	TArray<int32> Skills = Current->HeroDef().Skills;
	// 진급·강령·소환으로 판 중에 새로 나오는 유닛까지 따라간다
	while (Open.Num() > 0)
	{
		const FYJJUnitDef& Def = Units[Open.Pop()];
		Add(Def.PromoteTo);
		Add(Def.RaiseUnit);
		Skills.Add(Def.Skill);
		Skills.Append(Def.AutoSkills);
		for (const int32 Skill : Skills)
		{
			if (YJJData::Skills().IsValidIndex(Skill))
			{
				Add(YJJData::Skill(Skill).SummonUnit);
			}
		}
		Skills.Reset();
	}
	return Wanted;
}

void AYJJWaveHUD::PrepareBattleArt()
{
	const FYJJBattle* Current = Battle();
	if (!Current)
	{
		return;
	}
	const TBitArray<> Wanted = BattleUnits();
	const TConstArrayView<FYJJUnitDef> Units = YJJData::Units();
	bool bDropped = false;
	for (int32 Unit = 0; Unit < Units.Num(); ++Unit)
	{
		const int32 Row = Units[Unit].BigRow;
		if (Row == INDEX_NONE)
		{
			continue;
		}
		if (Wanted[Unit])
		{
			RequestBigArt(Unit);
		}
		else if (BigUnitTextures.IsValidIndex(Row) && BigUnitTextures[Row])
		{
			BigUnitTextures[Row] = nullptr;
			BigAtlases[Row] = FYJJAtlas();
			bDropped = true;
		}
	}
	// 바닥: 메뉴 바닥(0번 스테이지)과 이번 판 바닥·바깥만 남긴다
	const TSet<FString> KeepGround = { GroundFileFor(0, false), GroundFileFor(Current->Stage, false), GroundFileFor(Current->Stage, true) };
	for (auto It = GroundTextures.CreateIterator(); It; ++It)
	{
		if (!KeepGround.Contains(It.Key()))
		{
			It.RemoveCurrent();
			bDropped = true;
		}
	}
	if (bDropped && GEngine)
	{
		// 내려놓은 그림을 바로 비운다 (판 시작 순간이라 멈칫해도 티가 안 난다)
		GEngine->ForceGarbageCollection(true);
	}
	LogArtMemory(TEXT("판 준비"));
}

void AYJJWaveHUD::RequestBigArt(int32 Unit)
{
	if (!YJJData::Units().IsValidIndex(Unit))
	{
		return;
	}
	const FYJJUnitDef& Def = YJJData::Unit(Unit);
	const int32 Row = Def.BigRow;
	if (!BigAtlases.IsValidIndex(Row) || BigAtlases[Row].Texture || PendingBigArt.ContainsByPredicate([Row](const TPair<int32, TFuture<FYJJDecodedArt>>& Pending) { return Pending.Key == Row; }))
	{
		return;
	}
	FYJJTextureLoader::PrepareDecoders();
	const FString File = FString(BigArtPrefix) + Def.Id.ToString() + BigArtSuffix;
	PendingBigArt.Emplace(Row, Async(EAsyncExecution::ThreadPool, [File]() { return FYJJTextureLoader::Decode(File, true); }));
}

void AYJJWaveHUD::FinishPendingArt()
{
	bool bMade = false;
	for (int32 Index = PendingBigArt.Num() - 1; Index >= 0; --Index)
	{
		if (!PendingBigArt[Index].Value.IsReady())
		{
			continue;
		}
		const int32 Row = PendingBigArt[Index].Key;
		FYJJDecodedArt Art = PendingBigArt[Index].Value.Consume();
		PendingBigArt.RemoveAtSwap(Index);
		const FYJJUnitDef* Def = YJJData::Units().FindByPredicate([Row](const FYJJUnitDef& Unit) { return Unit.BigRow == Row; });
		if (!Def || !BigAtlases.IsValidIndex(Row))
		{
			continue;
		}
		BigUnitTextures[Row] = FYJJTextureLoader::MakeTexture(MoveTemp(Art));
		BigAtlases[Row].Init(BigUnitTextures[Row], Def->BigCell, Def->BigSub, Def->AnimColumns);
		bMade = true;
	}
	if (bMade && PendingBigArt.Num() == 0)
	{
		LogArtMemory(TEXT("큰 유닛 다 읽음"));
	}
}

void AYJJWaveHUD::LogArtMemory(const TCHAR* Why) const
{
	int64 Base = 0;
	for (const UTexture2D* Texture : { UnitTexture.Get(), SmoothUnitTexture.Get(), FxTexture.Get(), BuildingTexture.Get(), CastleTexture.Get(), BuildingShadowTexture.Get(), CampShadowTexture.Get(), UiTexture.Get(), PropTexture.Get(), SpotTexture.Get(), ShopTexture.Get(), PosterTexture.Get() })
	{
		Base += FYJJTextureLoader::MemoryBytes(Texture);
	}
	int64 Big = 0;
	int32 BigCount = 0;
	for (const TObjectPtr<UTexture2D>& Texture : BigUnitTextures)
	{
		if (Texture)
		{
			Big += FYJJTextureLoader::MemoryBytes(Texture);
			++BigCount;
		}
	}
	int64 Ground = 0;
	for (const TPair<FString, TObjectPtr<UTexture2D>>& Entry : GroundTextures)
	{
		Ground += FYJJTextureLoader::MemoryBytes(Entry.Value);
	}
	UE_LOG(LogYJJWave, Display, TEXT("[Art] 그래픽 메모리 (%s): 합계 %.0fMB = 기본 %.0fMB + 큰 유닛 %d장 %.0fMB + 바닥 %d장 %.0fMB (읽는 중 %d장)"),
		Why, (Base + Big + Ground) / MegaBytes, Base / MegaBytes, BigCount, Big / MegaBytes, GroundTextures.Num(), Ground / MegaBytes, PendingBigArt.Num());
}

FString AYJJWaveHUD::GroundFileFor(int32 Stage, bool bOuter)
{
	const FString File = YJJData::Stages().IsValidIndex(Stage) && !YJJData::Stages()[Stage].Ground.IsEmpty() ? YJJData::Stages()[Stage].Ground : FString(DefaultGroundFile);
	return bOuter ? FPaths::GetBaseFilename(File) + OuterGroundSuffix + TEXT(".") + FPaths::GetExtension(File) : File;
}

void AYJJWaveHUD::ResetBattleView()
{
	Dying.Reset();
	Scorches.Reset();
	ScoopsThisBattle = 0;
	DecorPokedAt.Init(-BIG_NUMBER, YJJData::DecorPlaces().Num());
	DecorPokes.Init(0, YJJData::DecorPlaces().Num());
	RingPlot = INDEX_NONE;
	Stamps.Reset();
	Banners.Reset();
	TalkQueue.Reset();
	TalkUsed.Reset();
	TalkUsed.AddZeroed(YJJData::Talks().Num());
	TalkNow = FYJJTalkPlay();
	CoinPops.Reset();
	NextMilestone = UI().MilestoneFirst;
	NextMassacre = FMath::RoundToInt(UI().MassacreFirst);
	bBossSeen = false;
	bFeverSeen = false;
	ShakeLeft = 0.f;
	bGroundReady = false;
	bTreeOpen = false;
	AimingSpell = INDEX_NONE;
	bAimPot = false;
	if (const FYJJBattle* Current = Battle())
	{
		// 고른 병영은 출전 병영 첫 칸부터
		SelectedBuilding = Current->Loadout.Num() > 0 ? Current->Loadout[0] : 0;
		Zoom = UI().ZoomDefault;
		CamCenter = FVector2f(UI().CameraStartX, Current->FieldHeight * Half);
		ClampCamera();
	}
	PrepareBattleArt();
}

void AYJJWaveHUD::InitGround()
{
	const FYJJBattle* Current = Battle();
	if (!Current || (bGroundReady && GroundStage == Current->Stage))
	{
		return;
	}
	GroundStage = Current->Stage;
	GroundTexture = GroundFor(Current->Stage);
	const int32 Width = FMath::RoundToInt(UI().GroundTargetWidth);
	const int32 Height = FMath::RoundToInt(UI().GroundTargetWidth * Current->FieldHeight / Current->FieldWidth);
	if (!GroundTarget || GroundTarget->SizeX != Width || GroundTarget->SizeY != Height)
	{
		GroundTarget = UKismetRenderingLibrary::CreateRenderTarget2D(this, Width, Height, RTF_RGBA8_SRGB, YJJUI::Field);
	}
	if (!GroundTarget)
	{
		return;
	}

	UCanvas* TargetCanvas = nullptr;
	FVector2D Size;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, GroundTarget, TargetCanvas, Size, Context);
	if (TargetCanvas && GroundTexture)
	{
		FCanvasTileItem Item(FVector2D::ZeroVector, GroundTexture->GetResource(), Size, FLinearColor::White);
		Item.BlendMode = SE_BLEND_Opaque;
		TargetCanvas->DrawItem(Item);
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
	bGroundReady = true;
}

UTexture2D* AYJJWaveHUD::GroundFor(int32 Stage)
{
	return LoadGroundFile(GroundFileFor(Stage, false));
}

UTexture2D* AYJJWaveHUD::GroundOuterFor(int32 Stage)
{
	return LoadGroundFile(GroundFileFor(Stage, true));
}

UTexture2D* AYJJWaveHUD::DecorSheet(const FString& File)
{
	if (const TObjectPtr<UTexture2D>* Found = GroundTextures.Find(File))
	{
		return *Found;
	}
	const FString Path = FYJJTextureLoader::ArtDir() / File;
	const bool bThere = FPaths::FileExists(Path) || FPaths::FileExists(FPaths::ChangeExtension(Path, TEXT("dds")));
	UTexture2D* Texture = bThere ? FYJJTextureLoader::Load(*File, false) : nullptr;
	GroundTextures.Add(File, Texture);
	return Texture;
}

UTexture2D* AYJJWaveHUD::LoadGroundFile(const FString& File)
{
	if (const TObjectPtr<UTexture2D>* Found = GroundTextures.Find(File))
	{
		return *Found;
	}
	UTexture2D* Texture = FYJJTextureLoader::Load(*File, false);
	GroundTextures.Add(File, Texture);
	return Texture;
}

TSharedPtr<const FCompositeFont> AYJJWaveHUD::GetGameFont()
{
	// 언어마다 글꼴이 다르다 (Localization.csv Font.File). 그 언어 글꼴에 없는 글자(다른 언어 이름 등)는 한국어 글꼴 → 엔진 글꼴로
	if (GameFont.IsValid() && GameFontLanguage == YJJLoc::Language())
	{
		return GameFont;
	}
	GameFontLanguage = YJJLoc::Language();
	const FString FontPath = FPaths::ProjectContentDir() / FontFolder / YJJLoc::Get(FontFileKey);
	const FString KoreanPath = FPaths::ProjectContentDir() / FontFolder / KoreanFontFile;
	if (!FPaths::FileExists(FontPath) && !FPaths::FileExists(KoreanPath))
	{
		GameFont.Reset();
		return nullptr;
	}
	TSharedRef<FCompositeFont> Composite = MakeShared<FCompositeFont>();
	Composite->DefaultTypeface.Fonts.Add(FTypefaceEntry(GameFontFace, FPaths::FileExists(FontPath) ? FontPath : KoreanPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
	if (FPaths::FileExists(KoreanPath) && KoreanPath != FontPath)
	{
		FCompositeSubFont& Korean = Composite->SubTypefaces.AddDefaulted_GetRef();
		Korean.CharacterRanges.Add(FInt32Range(FInt32Range::BoundsType::Inclusive(HangulFirst), FInt32Range::BoundsType::Inclusive(HangulLast)));
		Korean.Typeface.Fonts.Add(FTypefaceEntry(GameFontFace, KoreanPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
	}
	if (const FCompositeFont* Fallback = BaseFont ? BaseFont->GetCompositeFont() : nullptr)
	{
		Composite->FallbackTypeface.Typeface = Fallback->DefaultTypeface;
	}
	GameFont = Composite;
	return GameFont;
}

// ---------------------------------------------------------------------------------------------
// 매 프레임

void AYJJWaveHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FrameMs = FMath::Lerp(FrameMs, DeltaSeconds * static_cast<float>(MsPerSecond), UI().FrameMsSmoothing);

	if (!Battle())
	{
		return;
	}
	InitGround();
	UpdateCamera(DeltaSeconds);
	UpdateCutsceneCamera(DeltaSeconds);
	UpdateBossCamera();
	const AYJJWaveGameMode* ScreenMode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (ScreenMode && ScreenMode->GetScreen() != EYJJScreen::Battle)
	{
		return;
	}
	ResultAge = Battle()->bGameOver ? ResultAge + DeltaSeconds : 0.f;
	UpdateScoop(DeltaSeconds);
	ComboTimer -= DeltaSeconds;
	UpdateCoinPops(DeltaSeconds);
	UpdatePotPops(DeltaSeconds);
	if (ComboTimer <= 0.f)
	{
		ComboCount = 0;
		NextMassacre = FMath::RoundToInt(UI().MassacreFirst);
	}
	StarsSounded = Battle()->bGameOver ? StarsSounded : 0;
	TakeDeaths();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const float GameDt = Mode && Mode->IsRunning() ? DeltaSeconds * Mode->GetSpeed() : 0.f;
	UpdateDying(GameDt);
	UpdateScorches(GameDt);
	UpdateBanners(DeltaSeconds);
	TakeEvents();
	UpdateTalks(DeltaSeconds);
	BakeStamps();
}

void AYJJWaveHUD::DrawHUD()
{
	HudDrawSeconds = 0.0;
	FScopedDurationTimer HudTimer(HudDrawSeconds);
	Super::DrawHUD();
	FinishPendingArt();
	if (!Canvas || !Battle())
	{
		return;
	}
	ScreenSize = FVector2f(Canvas->ClipX, Canvas->ClipY);
	AnimClock = GetWorld()->GetRealTimeSeconds();
	RunPendingClick();
	// UI는 화면 높이 1080 기준으로 늘리고 왼쪽에 붙인다. 가상 너비는 화면 비율대로
	ViewScale = ScreenSize.Y / VirtualHeight;
	ViewOffset = FVector2f::ZeroVector;
	VirtualW = ScreenSize.X / ViewScale;
	Buttons.Reset();

	// 화면 흔들림: 전장만 흔든다 (UI는 그대로)
	ShakeOffset = ShakeLeft > 0.f
		? FVector2f(Random.FRandRange(-1.f, 1.f), Random.FRandRange(-1.f, 1.f)) * UI().ShakePixels * ShakeScale * FYJJOptions::Get().Shake * ViewScale * (ShakeLeft / FMath::Max(UI().ShakeTime, KINDA_SMALL_NUMBER))
		: FVector2f::ZeroVector;
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const EYJJScreen Screen = Mode ? Mode->GetScreen() : EYJJScreen::Battle;
	if (Screen != EYJJScreen::Battle)
	{
		if (Screen == EYJJScreen::Title)
		{
			DrawTitle();
		}
		else
		{
			DrawWorldMap();
			if (MapPanel == EYJJMapPanel::Heroes)
			{
				DrawHeroLineup();
			}
			else if (MapPanel == EYJJMapPanel::Skills)
			{
				DrawHeroSkills();
			}
			else if (MapPanel == EYJJMapPanel::Perks)
			{
				DrawTree();
			}
			else if (MapPanel == EYJJMapPanel::Barracks)
			{
				DrawBarracksBook();
			}
			else if (MapPanel == EYJJMapPanel::Dex)
			{
				DrawDexBook();
			}
			else if (MapPanel == EYJJMapPanel::Ranking)
			{
				DrawRankingBook();
			}
			DrawMapButtons();
		}
		if (bOptionsOpen)
		{
			DrawOptions();
		}
		DrawClickFlash();
		return;
	}
	DrawWorld();
	DrawCoinPops();
	DrawWaveButton();
	DrawTalks();
	DrawBanners();
	DrawSkillTexts();
	DrawUnitInfo();
	if (Battle()->bCardPending && !Battle()->bGameOver)
	{
		DrawCardPick();
	}

	if (bTreeOpen)
	{
		DrawTree();
	}
	else
	{
		DrawPlotTooltip();
		DrawPlotRing();
	}
	DrawSidePanel();
	DrawBossShow();
	if (!bTreeOpen)
	{
		DrawPotTooltip();
		DrawSpellTooltip();
		DrawSeasoningTooltip();
	}
	DrawCutscene();
	DrawGameOver();
	DrawDebugLine();
	if (bOptionsOpen)
	{
		DrawOptions();
	}
	DrawClickFlash();
}

void AYJJWaveHUD::DrawRing(float X, float Y, float W, float H, float Thick, const FLinearColor& Color)
{
	DrawBox(X - Thick, Y - Thick, W + Thick * Twice, Thick, Color);
	DrawBox(X - Thick, Y + H, W + Thick * Twice, Thick, Color);
	DrawBox(X - Thick, Y, Thick, H, Color);
	DrawBox(X + W, Y, Thick, H, Color);
}

void AYJJWaveHUD::DrawClickFlash()
{
	const FYJJUILayout& L = UI();
	const float T = ClickFlashStart < 0.f ? 1.f : (AnimClock - ClickFlashStart) / FMath::Max(L.ClickFlashTime, KINDA_SMALL_NUMBER);
	if (T >= 1.f || !ClickFlashRect.bIsValid)
	{
		return;
	}
	const float Grow = L.ClickFlashGrow * T;
	const FVector2f Size = ClickFlashRect.GetSize();
	DrawRing(ClickFlashRect.Min.X - Grow, ClickFlashRect.Min.Y - Grow, Size.X + Grow * Twice, Size.Y + Grow * Twice, L.ClickFlashW, YJJUI::WithAlpha(YJJUI::Paper, 1.f - T));
}

// ---------------------------------------------------------------------------------------------
// 카메라

FVector2f AYJJWaveHUD::WorldViewCenter() const
{
	// 전장은 좌측 패널 오른쪽 전부
	const float Left = UI().SidePanelW * ViewScale;
	return FVector2f(Left + (ScreenSize.X - Left) * Half, ScreenSize.Y * Half) + ShakeOffset;
}

FVector2f AYJJWaveHUD::WorldViewSize() const
{
	return FVector2f(ScreenSize.X - UI().SidePanelW * ViewScale, ScreenSize.Y);
}

float AYJJWaveHUD::WorldCenterVirtualX() const
{
	return (UI().SidePanelW + VirtualW) * Half;
}

FVector2f AYJJWaveHUD::WorldToScreen(const FVector2f& World) const
{
	return (World - CamCenter) * Zoom + WorldViewCenter();
}

FVector2f AYJJWaveHUD::ScreenToWorld(const FVector2f& Screen) const
{
	return (Screen - WorldViewCenter()) / Zoom + CamCenter;
}

void AYJJWaveHUD::FocusWorld(const FVector2f& World, float NewZoom)
{
	CamCenter = World;
	Zoom = FMath::Clamp(NewZoom, UI().ZoomMin, UI().ZoomMax);
	ClampCamera();
}

void AYJJWaveHUD::ClampCamera()
{
	const FYJJBattle* Current = Battle();
	if (!Current)
	{
		return;
	}
	// 전장 + 둘레 배경이 전장 화면 영역을 빈틈없이 채우도록: 이보다 멀리 볼 수 없다 (빈 띠가 안 보이게).
	// 양옆은 CamMarginX 까지만: 유닛이 전장 끝에 쌓여 세로로 잘려 보이지 않게 화면 끝을 전장 끝에 맞춘다
	const FVector2f ViewSize = WorldViewSize();
	const float MarginX = UI().CamMarginX;
	const float MarginY = UI().ViewMarginY;
	const float AreaW = Current->FieldWidth + MarginX * Twice;
	const float AreaH = Current->FieldHeight + MarginY * Twice;
	if (ViewSize.Y > 0.f && AreaH > 0.f)
	{
		const float FillZoom = FMath::Max(ViewSize.Y / AreaH, ViewSize.X / AreaW);
		Zoom = FMath::Max(Zoom, FillZoom);
		// 도트가 화면 정수 px 이 되게 (흐릿하게 보간되지 않게). 맞춘 확대가 꽉 채우는 값보다 작으면 한 단계 위로
		Zoom = bBossCam ? Zoom : SnapZoom(Zoom);
		if (!bBossCam && Zoom < FillZoom - KINDA_SMALL_NUMBER && DotPixels(Zoom) >= UI().ZoomSnapMinPx)
		{
			Zoom = ZoomForDots(FMath::CeilToInt(DotPixels(FillZoom) - KINDA_SMALL_NUMBER));
		}
	}
	const FVector2f HalfView = ViewSize * (Half / Zoom);
	const float MinX = HalfView.X - MarginX;
	const float MaxX = Current->FieldWidth - HalfView.X + MarginX;
	const float MinY = HalfView.Y - MarginY;
	const float MaxY = Current->FieldHeight - HalfView.Y + MarginY;
	CamCenter.X = MinX > MaxX ? Current->FieldWidth * Half : FMath::Clamp(CamCenter.X, MinX, MaxX);
	CamCenter.Y = MinY > MaxY ? Current->FieldHeight * Half : FMath::Clamp(CamCenter.Y, MinY, MaxY);
}

void AYJJWaveHUD::UpdateCamera(float Dt)
{
	FVector2f Pan = PanInput;
	// 화면 가장자리에 마우스를 대면 그쪽으로
	const FVector2f Mouse = MouseScreen();
	const float Edge = UI().EdgePanPixels;
	if (!bTreeOpen && UI().EdgePan > 0.f && GEngine && GEngine->GameViewport && GEngine->GameViewport->GetGameViewport() && GEngine->GameViewport->GetGameViewport()->HasMouseCapture())
	{
		const float Left = UI().SidePanelW * ViewScale;
		Pan.X += (Mouse.X >= Left && Mouse.X < Left + Edge) ? -1.f : (Mouse.X > ScreenSize.X - Edge ? 1.f : 0.f);
		Pan.Y += Mouse.Y < Edge ? -1.f : (Mouse.Y > ScreenSize.Y - Edge ? 1.f : 0.f);
	}
	if (!Pan.IsNearlyZero())
	{
		CamCenter += Pan.GetSafeNormal() * (UI().PanSpeed * Dt / Zoom);
	}
	// 왼쪽 버튼도 조금 이상 끌면 화면 이동 (그때는 떼어도 클릭이 아니다)
	if (bLeftDown && !bLeftDragged && FVector2f::Distance(Mouse, DragStart) > UI().DragStartPixels * ViewScale)
	{
		bLeftDragged = true;
	}
	if (bDragging || bLeftDragged)
	{
		CamCenter -= (Mouse - DragLast) / Zoom;
		DragLast = Mouse;
	}
	ClampCamera();
	// 확인용 고정 카메라 (yjj.ShotCam "X Y 확대")
	TArray<FString> Shot;
	ShotCamVar.GetValueOnGameThread().ParseIntoArrayWS(Shot);
	if (Shot.Num() == ShotCamFields)
	{
		FocusWorld(FVector2f(FCString::Atof(*Shot[ShotCamX]), FCString::Atof(*Shot[ShotCamY])), FCString::Atof(*Shot[ShotCamZoom]));
	}
}

TAutoConsoleVariable<FString> AYJJWaveHUD::ShotCamVar(
	TEXT("yjj.ShotCam"),
	TEXT(""),
	TEXT("확인용 고정 카메라: \"X Y 확대\" (비우면 평소대로)"));

// ---------------------------------------------------------------------------------------------
// 시체와 바닥

void AYJJWaveHUD::TakeDeaths()
{
	FYJJBattle* Current = Battle();
	const int32 MaxDying = FMath::RoundToInt(UI().MaxDying);
	for (const FYJJDeath& Death : Current->RecentDeaths)
	{
		const FYJJUnitDef& Def = YJJData::Look(Death.Look);
		if (Death.bFaded)
		{
			// 국물 병사는 김만 남긴다
			continue;
		}
		if (Death.Team == EYJJTeam::Enemy)
		{
			++ComboCount;
			ComboTimer = UI().ComboWindow;
			// 금화가 튀어 오른다 (초당 몇 개까지만)
			if (Def.Bounty > 0 && CoinBudget >= 1.f)
			{
				CoinBudget -= 1.f;
				CoinPops.Add({ Death.Pos, Def.Bounty + (Death.bByAce ? FMath::RoundToInt(YJJData::Tune().AceKillGold) : 0), 0.f, static_cast<float>(Random.FRandRange(-1.f, 1.f)) });
			}
		}
		if (Dying.Num() >= MaxDying)
		{
			// 너무 많으면 날지 않고 바로 눕는다
			StampCorpse(Def, Death.Pos, Death.bFaceLeft, FLinearColor::White);
			AddBlood(Death.Pos, Def.DrawSize);
			continue;
		}
		FYJJDying& Body = Dying.AddDefaulted_GetRef();
		Body.Pos = Death.Pos;
		// 죽인 공격이 약하면 제자리에서 털썩, 세면 멀리 튄다 (공격강도)
		const float Strength = UI().DeathImpactBase + Death.Impact * UI().DeathImpactPer;
		Body.Vel = Death.Fling + FVector2f(Random.FRandRange(-1.f, 1.f), Random.FRandRange(-1.f, 1.f)) * (UI().DeathJitter * Strength);
		Body.Rise = (UI().DeathRise * Random.FRandRange(UI().DeathRiseMin, 1.f) * Strength + Death.Fling.Size() * UI().DeathRiseFromFling) / FMath::Max(FMath::Sqrt(Def.Mass), 1.f);
		Body.Spin = Random.FRandRange(-1.f, 1.f) * UI().DeathSpin;
		if (Def.HasDeathAnim())
		{
			// 솟고 구르는 움직임은 쓰러지는 동작 안에 있다: 자리만 밀려난다
			Body.Rise = 0.f;
			Body.Spin = 0.f;
		}
		Body.Look = Death.Look;
		Body.bFaceLeft = Death.bFaceLeft;
	}
	Current->RecentDeaths.Reset();

	// 화면 흔들림은 보스 등장·쓰러짐에만
	if (Current->ShakeRequests > 0)
	{
		Shake();
		ShakeScale = Current->ShakePower;
		Current->ShakePower = 1.f;
		Current->ShakeRequests = 0;
	}
	// 유성 그을음은 바닥에 굽지 않는다: 잠깐 남았다가 옅어져 사라진다 (쌓이면 바닥이 지저분해진다)
	for (const FVector3f& Crater : Current->RecentCraters)
	{
		FYJJScorch& Scorch = Scorches.AddDefaulted_GetRef();
		Scorch.Pos = FVector2f(Crater.X, Crater.Y);
		Scorch.Size = Crater.Z * UI().CraterScale;
		Scorch.Angle = Random.FRand() * FullTurn;
	}
	Current->RecentCraters.Reset();
}

void AYJJWaveHUD::StampCorpse(const FYJJUnitDef& Def, const FVector2f& Pos, bool bFaceLeft, const FLinearColor& Color)
{
	FYJJStamp& Stamp = Stamps.AddDefaulted_GetRef();
	Stamp.Pos = Pos;
	Stamp.Size = Def.ArtSize();
	if (Def.HasDeathAnim())
	{
		// 쓰러지는 동작의 마지막 칸: 살아 있을 때처럼 발 자리에 맞춰야 굽는 순간 튀지 않는다
		Stamp.Pos += FVector2f((Half - Def.FootX) * (bFaceLeft ? -1.f : 1.f), Half - FootYFor(Def)) * Stamp.Size;
	}
	Stamp.Cell = RowFor(Def) * AtlasFor(Def).Columns + AnimFor(Def, EYJJAnim::Corpse).First;
	Stamp.bUnits = true;
	Stamp.BigRow = BigAtlasFor(Def) ? Def.BigRow : INDEX_NONE;
	Stamp.bSmooth = Stamp.BigRow == INDEX_NONE && SmoothAtlasFor(Def);
	Stamp.bFlip = bFaceLeft;
	Stamp.Color = Color;
}

void AYJJWaveHUD::AddBlood(const FVector2f& Pos, float Size)
{
	FYJJStamp& Blood = Stamps.AddDefaulted_GetRef();
	Blood.Pos = Pos + FVector2f(Random.FRandRange(-1.f, 1.f), Random.FRandRange(-1.f, 1.f)) * Size * UI().BloodScatter;
	Blood.Size = Size * Random.FRandRange(UI().BloodSizeMin, UI().BloodSizeMax);
	Blood.Cell = FMath::RoundToInt(UI().FxBloodFirst) + Random.RandHelper(FMath::Max(FMath::RoundToInt(UI().FxBloodCount), 1));
	Blood.Angle = Random.FRand() * FullTurn;
	Blood.Color = FLinearColor(1.f, 1.f, 1.f, Random.FRandRange(UI().BloodAlphaMin, 1.f));
}

void AYJJWaveHUD::UpdateScorches(float Dt)
{
	const float Life = UI().ScorchHold + UI().ScorchFade;
	for (int32 Index = Scorches.Num() - 1; Index >= 0; --Index)
	{
		Scorches[Index].Age += Dt;
		if (Scorches[Index].Age >= Life)
		{
			Scorches.RemoveAtSwap(Index, EAllowShrinking::No);
		}
	}
}

void AYJJWaveHUD::UpdateDying(float Dt)
{
	if (Dt <= 0.f)
	{
		return;
	}
	const float Gravity = UI().DeathGravity;
	const FLinearColor Shade(UI().CorpseShade, UI().CorpseShade, UI().CorpseShade, 1.f);
	for (int32 Index = Dying.Num() - 1; Index >= 0; --Index)
	{
		FYJJDying& Body = Dying[Index];
		if (const FYJJUnitDef& Fallen = YJJData::Look(Body.Look); Fallen.HasDeathAnim())
		{
			// 쓰러지는 동작: 끝까지 보여 준 뒤 마지막 칸을 바닥에 굽는다
			const float Length = Fallen.Anim(EYJJAnim::Death).CycleSeconds(UI().AnimIdleFps);
			Body.Age += Dt;
			Body.Pos += Body.Vel * Dt;
			Body.Vel *= FMath::Max(1.f - (Body.bLanded ? UI().DeathLandDrag : UI().DeathDrag) * Dt, 0.f);
			if (!Body.bLanded && Body.Age >= Length * UI().DeathLandAt)
			{
				Body.bLanded = true;
				AddBlood(Body.Pos, Fallen.DrawSize);
			}
			if (Body.Age >= Length)
			{
				StampCorpse(Fallen, Body.Pos, Body.bFaceLeft, Shade);
				Dying.RemoveAtSwap(Index, EAllowShrinking::No);
			}
			continue;
		}
		Body.Pos += Body.Vel * Dt;
		Body.Vel *= FMath::Max(1.f - UI().DeathDrag * Dt, 0.f);
		Body.Height += Body.Rise * Dt;
		Body.Rise -= Gravity * Dt;
		Body.Angle += Body.Spin * Dt;
		if (Body.Height > 0.f || Body.Rise > 0.f)
		{
			continue;
		}
		// 땅에 닿았다 → 바닥에 굽는다
		const FYJJUnitDef& Def = YJJData::Look(Body.Look);
		AddBlood(Body.Pos, Def.DrawSize);
		StampCorpse(Def, Body.Pos, Body.bFaceLeft, Shade);
		Dying.RemoveAtSwap(Index, EAllowShrinking::No);
	}
}

void AYJJWaveHUD::BakeStamps()
{
	const FYJJBattle* Current = Battle();
	if (Stamps.Num() == 0 || !GroundTarget || !bGroundReady || !Current || !UnitAtlas.Texture || !FxAtlas.Texture)
	{
		return;
	}
	UCanvas* TargetCanvas = nullptr;
	FVector2D Size;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, GroundTarget, TargetCanvas, Size, Context);
	if (TargetCanvas && TargetCanvas->Canvas)
	{
		const float Scale = Size.X / Current->FieldWidth;
		// 피(Fx)를 먼저, 시체(Units·BigUnits)를 위에
		for (int32 Pass = 0; Pass < BakeFirstBigPass + BigAtlases.Num(); ++Pass)
		{
			const bool bUnits = Pass > 0;
			const int32 BigRow = Pass >= BakeFirstBigPass ? Pass - BakeFirstBigPass : INDEX_NONE;
			const bool bSmoothPass = Pass == BakeSmoothPass;
			const FYJJAtlas& Atlas = !bUnits ? FxAtlas : (BigRow != INDEX_NONE ? BigAtlases[BigRow] : (bSmoothPass ? SmoothAtlas : UnitAtlas));
			if (!Atlas.Texture)
			{
				continue;
			}
			// 피·그을음(Fx)은 도트가 번지지 않게 점 샘플링
			const FYJJQuadBatch Batch = !bUnits ? BeginPointBatch(TargetCanvas->Canvas, Atlas.Texture, Stamps.Num()) : BeginBatch(TargetCanvas->Canvas, Atlas.Texture, Stamps.Num());
			for (const FYJJStamp& Stamp : Stamps)
			{
				if (Stamp.bUnits != bUnits || (bUnits && (Stamp.BigRow != BigRow || Stamp.bSmooth != bSmoothPass)))
				{
					continue;
				}
				const FVector2f Center = Stamp.Pos * Scale;
				const FVector2f QuadSize(Stamp.Size * Scale);
				AddQuadRotated(Batch, Center, QuadSize, Stamp.Angle, Atlas.UV(Stamp.Cell), Atlas.CellUV, Stamp.Color, Stamp.bFlip);
			}
		}
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
	Stamps.Reset();
}

// ---------------------------------------------------------------------------------------------
// 사각형 배치

FYJJQuadBatch AYJJWaveHUD::BeginBatch(FCanvas* Target, UTexture2D* Texture, int32 ExpectedQuads) const
{
	FYJJQuadBatch Batch;
	Batch.Texture = Texture->GetResource();
	Batch.Elements = Target->GetBatchedElements(FCanvas::ET_Triangle, nullptr, Batch.Texture, SE_BLEND_Translucent);
	Batch.Elements->AddReserveVertices(ExpectedQuads * QuadVertices);
	Batch.Elements->AddReserveTriangles(ExpectedQuads * QuadTriangles, Batch.Texture, SE_BLEND_Translucent);
	return Batch;
}

FYJJQuadBatch AYJJWaveHUD::BeginPointBatch(FCanvas* Target, UTexture2D* Texture, int32 ExpectedQuads)
{
	// 점 샘플링은 아직 도트로 남은 유닛 그림만. 바닥·건물·효과·UI·월드맵은 손그림으로 되돌려 부드럽게 보간한다
	const FTexture* Point = IsDotArt(Texture) ? PointTextures.Get(Texture) : nullptr;
	if (!Point)
	{
		return BeginBatch(Target, Texture, ExpectedQuads);
	}
	FYJJQuadBatch Batch;
	Batch.Texture = Point;
	Batch.Elements = Target->GetBatchedElements(FCanvas::ET_Triangle, nullptr, Batch.Texture, SE_BLEND_Translucent);
	Batch.Elements->AddReserveVertices(ExpectedQuads * QuadVertices);
	Batch.Elements->AddReserveTriangles(ExpectedQuads * QuadTriangles, Batch.Texture, SE_BLEND_Translucent);
	return Batch;
}

float AYJJWaveHUD::DotPixels(float AtZoom) const
{
	// 쫄병(첫 병영 유닛) 도트 하나의 전장 크기 × 확대 × 화면 배율
	if (!UnitAtlas.Texture || YJJData::Buildings().Num() == 0 || !YJJData::Units().IsValidIndex(YJJData::Building(0).Unit))
	{
		return 0.f;
	}
	const FYJJUnitDef& Def = YJJData::Unit(YJJData::Building(0).Unit);
	const float CellDots = UnitAtlas.CellUV.X * UnitAtlas.Texture->GetSizeX() / FMath::Max(Def.Dot, 1);
	return Def.DrawSize / FMath::Max(CellDots, 1.f) * AtZoom * ViewScale;
}

float AYJJWaveHUD::ZoomForDots(int32 Level) const
{
	const float PerZoom = DotPixels(1.f);
	return PerZoom > 0.f ? FMath::Max(Level, 1) / PerZoom : Zoom;
}

float AYJJWaveHUD::SnapZoom(float AtZoom) const
{
	const float Px = DotPixels(AtZoom);
	if (Px < UI().ZoomSnapMinPx)
	{
		return AtZoom;
	}
	return ZoomForDots(FMath::Max(FMath::RoundToInt(Px), 1));
}

const FTexture* AYJJWaveHUD::WorldSpriteResource(UTexture2D* Texture)
{
	const FTexture* Point = bPixelSnap ? PointTextures.Get(Texture) : nullptr;
	return Point ? Point : Texture->GetResource();
}

FVector4f AYJJWaveHUD::SnapRect(const FVector4f& Rect) const
{
	// Rect = (가운데 X, 가운데 Y, 반폭, 반높이). 왼쪽 위를 정수 px 로
	if (!bPixelSnap)
	{
		return Rect;
	}
	return FVector4f(FMath::RoundToFloat(Rect.X - Rect.Z) + Rect.Z, FMath::RoundToFloat(Rect.Y - Rect.W) + Rect.W, Rect.Z, Rect.W);
}

const FTexture* AYJJWaveHUD::FxPointResource()
{
	// 효과 그림은 손그림 (도트 아님): 보간
	return FxAtlas.Texture->GetResource();
}

bool AYJJWaveHUD::IsDotArt(const UTexture2D* Texture) const
{
	if (Texture && Texture == UnitTexture)
	{
		return true;
	}
	const int32 Row = BigUnitTextures.IndexOfByKey(Texture);
	const FYJJUnitDef* BigOwner = Row == INDEX_NONE ? nullptr : YJJData::Units().FindByPredicate([Row](const FYJJUnitDef& Unit) { return Unit.BigRow == Row; });
	return BigOwner && !BigOwner->IsSmoothArt();
}

bool AYJJWaveHUD::SnapDotSize(float& InOutSize, float CellPixels, float Dot) const
{
	const FYJJUILayout& L = UI();
	const float Dots = CellPixels / FMath::Max(Dot, 1.f);
	const float Screen = InOutSize * ViewScale;
	if (Dots <= 0.f || Screen < Dots * L.DotSnapMinPx)
	{
		return false;
	}
	// 가장 가까운 정수 배. 너무 커지면 한 단계 작게
	int32 PerDot = FMath::RoundToInt(Screen / Dots);
	if (PerDot * Dots > Screen * (1.f + L.DotSnapSlack))
	{
		--PerDot;
	}
	// 작은 그림을 억지로 키우지 않는다: 도트 하나는 가상 DotSnapMaxPx 까지만 (그보다 크게 그리라면 그림을 작게 둔다)
	PerDot = FMath::Min(PerDot, FMath::Max(FMath::FloorToInt(L.DotSnapMaxPx * ViewScale), 1));
	InOutSize = FMath::Max(PerDot, 1) * Dots / ViewScale;
	return true;
}

FVector2f AYJJWaveHUD::SnapToScreen(const FVector2f& Virtual) const
{
	const FVector2f Screen = ViewOffset + Virtual * ViewScale;
	return FVector2f(FMath::RoundToFloat(Screen.X), FMath::RoundToFloat(Screen.Y));
}

void AYJJWaveHUD::AddQuad(const FYJJQuadBatch& Batch, const FVector2f& TopLeft, const FVector2f& Size, const FVector2f& UV0, const FVector2f& UVSize, const FLinearColor& Color, bool bFlipX) const
{
	const float U0 = bFlipX ? UV0.X + UVSize.X : UV0.X;
	const float U1 = bFlipX ? UV0.X : UV0.X + UVSize.X;
	const FVector2f BR = TopLeft + Size;
	const FHitProxyId Proxy;
	const int32 V0 = Batch.Elements->AddVertexf(FVector4f(TopLeft.X, TopLeft.Y, 0.f, 1.f), FVector2f(U0, UV0.Y), Color, Proxy);
	const int32 V1 = Batch.Elements->AddVertexf(FVector4f(BR.X, TopLeft.Y, 0.f, 1.f), FVector2f(U1, UV0.Y), Color, Proxy);
	const int32 V2 = Batch.Elements->AddVertexf(FVector4f(BR.X, BR.Y, 0.f, 1.f), FVector2f(U1, UV0.Y + UVSize.Y), Color, Proxy);
	const int32 V3 = Batch.Elements->AddVertexf(FVector4f(TopLeft.X, BR.Y, 0.f, 1.f), FVector2f(U0, UV0.Y + UVSize.Y), Color, Proxy);
	Batch.Elements->AddTriangle(V0, V1, V2, Batch.Texture, SE_BLEND_Translucent);
	Batch.Elements->AddTriangle(V0, V2, V3, Batch.Texture, SE_BLEND_Translucent);
}

void AYJJWaveHUD::AddQuadRotated(const FYJJQuadBatch& Batch, const FVector2f& Center, const FVector2f& Size, float Angle, const FVector2f& UV0, const FVector2f& UVSize, const FLinearColor& Color, bool bFlipX) const
{
	const float U0 = bFlipX ? UV0.X + UVSize.X : UV0.X;
	const float U1 = bFlipX ? UV0.X : UV0.X + UVSize.X;
	float Sin = 0.f;
	float Cos = 1.f;
	FMath::SinCos(&Sin, &Cos, Angle);
	const FVector2f AxisX = FVector2f(Cos, Sin) * (Size.X * Half);
	const FVector2f AxisY = FVector2f(-Sin, Cos) * (Size.Y * Half);
	const FHitProxyId Proxy;
	auto Corner = [&](float SX, float SY) { const FVector2f P = Center + AxisX * SX + AxisY * SY; return FVector4f(P.X, P.Y, 0.f, 1.f); };
	const int32 V0 = Batch.Elements->AddVertexf(Corner(-1.f, -1.f), FVector2f(U0, UV0.Y), Color, Proxy);
	const int32 V1 = Batch.Elements->AddVertexf(Corner(1.f, -1.f), FVector2f(U1, UV0.Y), Color, Proxy);
	const int32 V2 = Batch.Elements->AddVertexf(Corner(1.f, 1.f), FVector2f(U1, UV0.Y + UVSize.Y), Color, Proxy);
	const int32 V3 = Batch.Elements->AddVertexf(Corner(-1.f, 1.f), FVector2f(U0, UV0.Y + UVSize.Y), Color, Proxy);
	Batch.Elements->AddTriangle(V0, V1, V2, Batch.Texture, SE_BLEND_Translucent);
	Batch.Elements->AddTriangle(V0, V2, V3, Batch.Texture, SE_BLEND_Translucent);
}
