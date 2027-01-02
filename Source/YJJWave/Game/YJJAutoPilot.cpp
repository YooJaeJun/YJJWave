#include "Game/YJJAutoPilot.h"
#include "Data/YJJGameData.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "RHI.h"
#include "RenderCore.h"
#include "Sim/YJJBattle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWave.h"
#include "YJJWaveGameMode.h"

FYJJAutoPilot::FYJJAutoPilot(AYJJWaveGameMode* InMode, float InDuration, float InShotInterval, bool bInBench)
	: Mode(InMode)
	, Duration(InDuration)
	, ShotInterval(InShotInterval)
	, bBench(bInBench)
{
	Random.Initialize(AYJJWaveGameMode::SeedOr(RandomSeed));
	ShotTimer = InShotInterval;
}

TAutoConsoleVariable<float> FYJJAutoPilot::FilmFrom(TEXT("yjj.FilmFrom"), 0.f, TEXT("전투 녹화: 판 시간 몇 초부터 모든 장면을 남길지 (0이면 안 한다)"));
TAutoConsoleVariable<int32> FYJJAutoPilot::FilmStage(TEXT("yjj.FilmStage"), 1, TEXT("전투 녹화: 몇 번째 스테이지"));
TAutoConsoleVariable<FString> FYJJAutoPilot::TestHero(TEXT("yjj.TestHero"), TEXT(""), TEXT("시험: 봇이 늘 이 영웅으로 나간다 (Heroes.csv 이름, 비면 스테이지마다 돌아가며)"));
TAutoConsoleVariable<float> FYJJAutoPilot::FilmZoom(TEXT("yjj.FilmZoom"), 1.1f, TEXT("전투 녹화: 확대"));

TAutoConsoleVariable<float> FYJJAutoPilot::FilmUltimate(TEXT("yjj.FilmUltimate"), 0.f, TEXT("전투 녹화: 찍기 시작하고 몇 초 뒤에 영웅이 궁극기를 쓸지 (0이면 봇에게 맡긴다)"));

void FYJJAutoPilot::Film(FYJJBattle& Battle, AYJJWaveHUD* HUD, float RealDeltaSeconds)
{
	if (!bFilmOn && Battle.Time >= FilmFrom.GetValueOnGameThread())
	{
		bFilmOn = true;
		GIsDumpingMovie = INDEX_NONE;   // 끌 때까지 모든 프레임
	}
	if (Battle.Horde.Hero() == INDEX_NONE)
	{
		FollowFront(Battle, HUD, RealDeltaSeconds);
		return;
	}
	const float Ultimate = FilmUltimate.GetValueOnGameThread();
	if (!bFilmedUltimate && Ultimate > 0.f && Battle.Time >= FilmFrom.GetValueOnGameThread() + Ultimate)
	{
		bFilmedUltimate = Battle.DebugCastUltimate();
	}
	const FVector2f Target = Battle.HeroPos() + FVector2f(FilmLead, 0.f);
	const FVector2f Current = HUD->CameraCenter();
	const float Blend = FMath::Min(YJJData::Tune().BotCameraFollow * RealDeltaSeconds, 1.f);
	HUD->FocusWorld(Current + (Target - Current) * Blend, FilmZoom.GetValueOnGameThread());
}

void FYJJAutoPilot::PickHeroFor(int32 Stage)
{
	if (const FString Forced = TestHero.GetValueOnGameThread(); !Forced.IsEmpty())
	{
		Mode->ForceHero(FName(*Forced));
		return;
	}
	// 준비 중인 영웅은 목록 맨 뒤에 있고 출전하지 못한다
	const int32 Count = YJJData::Heroes().FilterByPredicate([](const FYJJHeroDef& Hero) { return !Hero.bSoon; }).Num();
	if (Count > 0 && IsFilming())
	{
		Mode->SetHero(YJJData::Heroes()[0].Id);
		return;
	}
	if (Count > 0)
	{
		Mode->SetHero(YJJData::Heroes()[(Count - 1 + Stage) % Count].Id);
	}
}

bool FYJJAutoPilot::TickMenus(float RealDeltaSeconds)
{
	MenuTimer += RealDeltaSeconds;
	if (MenuTimer < MenuShotWait)
	{
		return false;
	}
	MenuTimer = 0.f;
	if (IsFilming())
	{
		PickHeroFor(FilmStageIndex());
		return true;
	}
	const int32 Step = MenuStep++;
	switch (Step)
	{
	case MenuTitleShot: Mode->TakeShot(FString::Printf(TEXT("%sTitle"), ShotPrefix)); return false;
	case MenuGoToMap: Mode->GoToWorldMap(); return false;
	case MenuMapShot: Mode->TakeShot(FString::Printf(TEXT("%sWorldMap"), ShotPrefix)); return false;
	default:
		break;
	}
	// 월드맵 창 여섯 (영웅·주문·특성·병영·도감·랭킹) 을 하나씩 열어 찍는다 (EYJJMapPanel 순서)
	AYJJWaveHUD* HUD = Cast<AYJJWaveHUD>(Mode->GetWorld()->GetFirstPlayerController() ? Mode->GetWorld()->GetFirstPlayerController()->GetHUD() : nullptr);
	const int32 PanelStep = Step - MenuFirstPanel;
	const int32 Panel = PanelStep / MenuStepsPerPanel;
	if (Panel < NumMenuPanels)
	{
		if (PanelStep % MenuStepsPerPanel == 0)
		{
			if (HUD)
			{
				HUD->OpenMapPanel(static_cast<EYJJMapPanel>(Panel));
				if (static_cast<EYJJMapPanel>(Panel) == EYJJMapPanel::Heroes)
				{
					// 가장 나중에 들어온 영웅의 포스터를 찍는다
					HUD->ViewInPanel(YJJData::Heroes().Num() - 1);
				}
			}
		}
		else
		{
			Mode->TakeShot(FString::Printf(TEXT("%s%s"), ShotPrefix, MenuPanelShots[Panel]));
		}
		return false;
	}
	if (HUD)
	{
		HUD->OpenMapPanel(EYJJMapPanel::None);
	}
	PickHeroFor(0);
	return true;
}

void FYJJAutoPilot::Tick(float RealDeltaSeconds)
{
	FYJJBattle& Battle = Mode->GetBattle();
	const FYJJTuning& T = YJJData::Tune();
	APlayerController* Player = Mode->GetWorld()->GetFirstPlayerController();
	AYJJWaveHUD* HUD = Player ? Cast<AYJJWaveHUD>(Player->GetHUD()) : nullptr;

	if (bFinished)
	{
		// 마지막 스크린샷이 저장될 시간을 준 뒤 종료
		ExitTimer -= RealDeltaSeconds;
		if (!bBuyShot && HUD && ExitTimer < T.BotExitDelay * BuyShotAt)
		{
			bBuyShot = true;
			HUD->SetBuyPopup(BuyShotBuilding);
			Mode->TakeShot(FString::Printf(TEXT("%sBuy"), ShotPrefix));
		}
		if (!bOptionsShot && HUD && ExitTimer < T.BotExitDelay * OptionsShotAt)
		{
			HUD->SetBuyPopup(INDEX_NONE);
			bOptionsShot = true;
			HUD->SetTreeOpen(false);
			HUD->SetOptionsOpen(true);
			Mode->TakeShot(FString::Printf(TEXT("%sOptions"), ShotPrefix));
		}
		if (!bTreeShot && HUD && ExitTimer < T.BotExitDelay * TreeShotAt)
		{
			bTreeShot = true;
			HUD->SetBuyPopup(INDEX_NONE);
			HUD->SetTreeOpen(true);
			// 주문 별 하나의 설명창을 함께 찍는다 (Lv·다음 Lv·특수 효과)
			for (int32 Perk = 0; Perk < YJJData::Perks().Num(); ++Perk)
			{
				if (YJJData::Perks()[Perk].Kind == EYJJPerkKind::Spell)
				{
					HUD->SetForcedHoverPerk(Perk);
					break;
				}
			}
			Mode->TakeShot(FString::Printf(TEXT("%sTree"), ShotPrefix));
		}
		if (ExitTimer <= 0.f)
		{
			FPlatformMisc::RequestExit(false, TEXT("YJJAutoPilot"));
		}
		return;
	}

	TrackBalance(Battle);

	// 성능 기록
	StepMsSum += Battle.Horde.LastStepMs();
	FrameMsSum += RealDeltaSeconds * MsPerSecond;
	++Samples;
	WorstStepMs = FMath::Max(WorstStepMs, Battle.Horde.LastStepMs());
	const int32 Alive = Battle.Horde.Num(EYJJTeam::Player) + Battle.Horde.Num(EYJJTeam::Enemy);
	PeakUnits = FMath::Max(PeakUnits, Alive);
	if (Alive >= PeakUnits * DenseShare && Alive > 0)
	{
		DenseStepMsSum += Battle.Horde.LastStepMs();
		DenseFrameMsSum += RealDeltaSeconds * MsPerSecond;
		DenseWorstFrameMs = FMath::Max(DenseWorstFrameMs, RealDeltaSeconds * MsPerSecond);
		for (int32 Phase = 0; Phase < static_cast<int32>(EYJJHordePhase::Count); ++Phase)
		{
			DensePhaseMsSum[Phase] += Battle.Horde.LastPhaseMs(static_cast<EYJJHordePhase>(Phase));
		}
		DenseWaitMsSum += Mode->LastSimWaitMs();
		DenseReorderMsSum += Battle.Horde.LastReorderMs();
		DenseGameThreadMsSum += FPlatformTime::ToMilliseconds(GGameThreadTime);
		DenseRenderThreadMsSum += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		DenseGpuMsSum += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		if (HUD)
		{
			DenseHudMsSum += HUD->LastHudDrawMs();
			DenseBigDrawnSum += HUD->LastBigDrawn();
			DenseUnitDrawMsSum += HUD->LastUnitDrawMs();
			DenseVisibleSum += HUD->LastVisibleUnits();
		}
		++DenseSamples;
	}

	if (HUD)
	{
		HUD->SetTreeOpen(false);
		if (IsFilming())
		{
			Film(Battle, HUD, RealDeltaSeconds);
		}
		else if (ZoomShotStep < ZoomShotSteps && Battle.Level >= ZoomShotWave && !Battle.IsChoosing())
		{
			// 줌 확인: 가장 멀리(전장 가운데) → 가장 가까이(영웅) 한 장씩, 저장될 때까지 그 줌을 잡고 있는다
			// 0: 전장 전체, 1: 영웅 가까이, 2: 성문 가까이 (성벽·건설 터 확인), 3: 아래 끝 (바닥 경계·끝에 몰린 병사 확인)
			const bool bOut = ZoomShotStep == ZoomShotField;
			const bool bWall = ZoomShotStep == ZoomShotWall;
			const bool bEdge = ZoomShotStep == ZoomShotEdge;
			const FVector2f Focus = bOut ? FVector2f(Battle.FieldWidth * Half, Battle.FieldHeight * Half)
				: bWall ? FVector2f(Battle.CampEdgeX, Battle.FieldHeight * Half)
				: bEdge ? FVector2f(Battle.FieldWidth * Half, Battle.FieldHeight) : Battle.HeroPos();
			HUD->FocusWorld(Focus, bOut || bEdge ? ZoomOutShot : ZoomInShot);
			if (ZoomShotHold <= 0.f)
			{
				Mode->TakeShot(FString::Printf(TEXT("%s%s%d"), ShotPrefix, bOut ? TEXT("ZoomOut") : bWall ? TEXT("Wall") : bEdge ? TEXT("Edge") : TEXT("ZoomIn"), Battle.Stage + 1));
				ZoomShotHold = ZoomShotHoldTime;
			}
			ZoomShotHold -= RealDeltaSeconds;
			if (ZoomShotHold <= 0.f)
			{
				++ZoomShotStep;
			}
		}
		else
		{
			FollowFront(Battle, HUD, RealDeltaSeconds);
		}
		// 냄비: 봇이 열 단계가 되면 한 장 (솥은 화면 UI, 뚜껑은 그다음 판단에서 연다)
		if (!bPotShot && Battle.PotStage() >= YJJData::Tune().BotPotStage)
		{
			bPotShot = true;
			Mode->TakeShot(FString::Printf(TEXT("%sPot"), ShotPrefix));
		}
		// 말풍선 대화: 처음 것이 조금 나온 뒤 한 장
		if (!bTalkShot && HUD->TalkAge() >= TalkShotAt)
		{
			bTalkShot = true;
			Mode->TakeShot(FString::Printf(TEXT("%sTalk"), ShotPrefix));
		}
	}

	// 스킬 연출 확인용: 불바다·진급·국자가 처음 보이면 한 장씩
	for (const FYJJEffect& Effect : Battle.Effects)
	{
		if (IsFilming())
		{
			break;
		}
		const bool bShowing = Effect.Age >= Effect.Life * SpellShotAt;
		if (!bPromoteShot && HUD && Effect.Kind == EYJJEffectKind::Promote && Effect.Age >= Effect.Life * PromoteShotAt)
		{
			bPromoteShot = true;
			HUD->FocusWorld(Effect.Pos, PromoteShotZoom);
			Mode->TakeShot(FString::Printf(TEXT("%sPromote"), ShotPrefix));
		}
		if (!bSmackShot && HUD && Effect.Kind == EYJJEffectKind::SmackFall && Effect.Age >= Effect.Life * SmackShotAt)
		{
			bSmackShot = true;
			HUD->FocusWorld(Effect.Pos, PromoteShotZoom);
			Mode->TakeShot(FString::Printf(TEXT("%sSmack"), ShotPrefix));
		}
		if (!bHeroSkillShot && HUD && Effect.Kind == EYJJEffectKind::SkillBlast && Effect.Side > 0.f && Effect.Age >= Effect.Life * SkillBlastShotAt)
		{
			bHeroSkillShot = true;
			HUD->FocusWorld(Effect.Pos, PromoteShotZoom);
			Mode->TakeShot(FString::Printf(TEXT("%sHeroSkill"), ShotPrefix));
		}
		if (!bBossSkillShot && HUD && Effect.Kind == EYJJEffectKind::SkillWarn && Effect.Side < 0.f && Effect.Age >= Effect.Life * BossWarnShotAt)
		{
			bBossSkillShot = true;
			HUD->FocusWorld(Effect.Pos, PromoteShotZoom);
			Mode->TakeShot(FString::Printf(TEXT("%sBossSkill"), ShotPrefix));
		}
		if (!bSkillTextShot && Effect.Kind == EYJJEffectKind::SkillText && Effect.Age >= Effect.Life * SkillTextShotAt)
		{
			bSkillTextShot = true;
			Mode->TakeShot(FString::Printf(TEXT("%sSkillKills"), ShotPrefix));
		}
		if (!bBurnShot && bShowing && Effect.Kind == EYJJEffectKind::Burn)
		{
			bBurnShot = true;
			Mode->TakeShot(FString::Printf(TEXT("%sBurn"), ShotPrefix));
		}
	}

	// 컷씬: 첫 번째만 대사가 다 나온 뒤 한 장 찍고, 나머지는 건너뛴다
	if (const FYJJCutLine* Line = Mode->CutsceneLine())
	{
		if (!bCutShot)
		{
			if (Mode->CutsceneTime() >= Line->Duration * CutShotAt)
			{
				bCutShot = true;
				Mode->TakeShot(FString::Printf(TEXT("%sCutscene"), ShotPrefix));
			}
			return;
		}
		Mode->SkipCutscene();
	}

	// 카드: 아무거나 하나
	if (Battle.bCardPending)
	{
		// 국자가 다 멈출 때까지 기다린다. 처음 한 번은 도는 중에도 한 장 찍는다
		APlayerController* Controller = Mode->GetWorld()->GetFirstPlayerController();
		const AYJJWaveHUD* ScoopHUD = Controller ? Cast<AYJJWaveHUD>(Controller->GetHUD()) : nullptr;
		if (ScoopHUD && !ScoopHUD->IsScoopDone())
		{
			if (!bScoopShot && ScoopHUD->GetScoopAge() >= T.BotScoopShotAt)
			{
				bScoopShot = true;
				Mode->TakeShot(FString::Printf(TEXT("%sScoop"), ShotPrefix));
			}
			return;
		}
		// 처음 한 번은 카드 화면을 찍고 조금 뒤에 고른다 (스크린샷이 저장될 시간)
		if (!bCardShot)
		{
			bCardShot = true;
			CardShotWait = YJJData::Tune().BotExitDelay;
			Mode->TakeShot(FString::Printf(TEXT("%sCard"), ShotPrefix));
		}
		CardShotWait -= RealDeltaSeconds;
		if (CardShotWait > 0.f)
		{
			return;
		}
		Battle.ChooseCard(Random.RandHelper(Battle.CardOffer.Num()));
	}

	ThinkTimer -= RealDeltaSeconds * Mode->GetSpeed();
	if (ThinkTimer <= 0.f)
	{
		ThinkTimer = T.BotThinkInterval;
		Think(Battle);
	}
	// 봇이 쓴 금화는 번 금화로 세지 않는다
	LastGold = Battle.Gold.Get();

	if (!bBench && !IsFilming() && SpeedCheck == SpeedCheckIdle && Battle.Level >= SpeedCheckWave)
	{
		const float Before = Mode->GetSpeed();
		Mode->CycleSpeed();
		SpeedCheck = SpeedCheckRunning;
		SpeedCheckReal = 0.f;
		SpeedCheckStart = Battle.Time;
		UE_LOG(LogYJJWave, Display, TEXT("[AutoPilot] 배속 토글: x%.1f → x%.1f"), Before, Mode->GetSpeed());
		Mode->TakeShot(FString::Printf(TEXT("%sSpeed"), ShotPrefix));
	}
	else if (SpeedCheck == SpeedCheckRunning && Mode->IsRunning())
	{
		SpeedCheckReal += RealDeltaSeconds;
		if (SpeedCheckReal >= SpeedCheckSeconds)
		{
			UE_LOG(LogYJJWave, Display, TEXT("[AutoPilot] 배속 확인: 실제 %.1f초에 게임 %.1f초 흐름 (x%.2f), 토글 되돌림"), SpeedCheckReal, Battle.Time - SpeedCheckStart, (Battle.Time - SpeedCheckStart) / SpeedCheckReal);
			Mode->CycleSpeed();
			SpeedCheck = SpeedCheckDone;
		}
	}

	if (Battle.Level != LastLevel)
	{
		LastLevel = Battle.Level;
		UE_LOG(LogYJJWave, Display, TEXT("[AutoPilot] 웨이브 %d: 아군 %d, 적 %d, 병영 %d, 특성 %d, 금화 %.0f, 시뮬 %.2fms"),
			Battle.Level, Battle.Horde.Num(EYJJTeam::Player), Battle.Horde.Num(EYJJTeam::Enemy),
			Battle.Plots.FilterByPredicate([](const FYJJPlot& Plot) { return Plot.Building != INDEX_NONE; }).Num(),
			Battle.NumAllocated(), Battle.Gold.Get(), Battle.Horde.LastStepMs());
	}

	if (ShotInterval > 0.f)
	{
		ShotTimer -= RealDeltaSeconds;
		if (ShotTimer <= 0.f)
		{
			ShotTimer = ShotInterval;
			Mode->TakeShot(FString::Printf(TEXT("%s%02d"), ShotPrefix, ShotCount++));
		}
	}

	// 이긴 마무리(보스 쓰러짐) 한 장, 결과 창은 별이 다 나온 뒤 한 장
	if (Battle.bEnding && !Battle.bGameOver && !bEndingShot)
	{
		bEndingShot = true;
		Mode->TakeShot(FString::Printf(TEXT("%sEnding%d"), ShotPrefix, Battle.Stage + 1));
	}
	ResultWait = Battle.bGameOver ? ResultWait + RealDeltaSeconds : 0.f;
	if (Battle.bGameOver && ResultWait < ResultShotDelay)
	{
		return;
	}
	// 결과 창을 찍고, 그 화면이 저장될 때까지 조금 더 기다린 뒤 전리품을 (첫 후보부터) 고르고 다음 스테이지
	if (Battle.bGameOver && !bResultShot)
	{
		bResultShot = true;
		Mode->TakeShot(FString::Printf(TEXT("%sStage%d"), ShotPrefix, Battle.Stage + 1));
		return;
	}
	if (Battle.bGameOver && Mode->LootPicksLeft() > 0 && ResultWait >= ResultShotDelay + MenuShotWait)
	{
		Mode->PickLoot(0);
		return;
	}
	if (Battle.bGameOver && Mode->HasNextStage() && ResultWait >= ResultShotDelay + MenuShotWait)
	{
		bEndingShot = bResultShot = false;
		ZoomShotStep = ZoomShotField;
		ResultWait = 0.f;
		PickHeroFor(Battle.Stage + 1);
		Mode->NextStage();
		return;
	}
	if (Battle.bGameOver && Mode->HasNextStage())
	{
		return;
	}
	TotalTime += RealDeltaSeconds * Mode->GetSpeed();
	if (Battle.bGameOver || (Duration > 0.f && TotalTime >= Duration))
	{
		Finish(Battle);
	}
}

void FYJJAutoPilot::FollowFront(const FYJJBattle& Battle, AYJJWaveHUD* HUD, float RealDeltaSeconds)
{
	// 두 편 앞줄 사이(부딪히는 곳)를 따라간다
	const FYJJTuning& T = YJJData::Tune();
	const float PlayerFront = Battle.Horde.FrontX(EYJJTeam::Player);
	const float EnemyFront = Battle.Horde.FrontX(EYJJTeam::Enemy);
	float X = Battle.CampEdgeX;
	if (PlayerFront > 0.f && EnemyFront > 0.f)
	{
		X = (PlayerFront + EnemyFront) * Half;
	}
	else if (EnemyFront > 0.f)
	{
		X = EnemyFront;
	}
	if (bBench)
	{
		X = Battle.FieldWidth * Half;
	}
	const FVector2f Target(X, Battle.FieldHeight * Half);
	const FVector2f Current = HUD->CameraCenter();
	const float Blend = FMath::Min(T.BotCameraFollow * RealDeltaSeconds, 1.f);
	HUD->FocusWorld(Current + (Target - Current) * Blend, bBench ? T.BenchCameraZoom : T.BotCameraZoom);
}

void FYJJAutoPilot::Think(FYJJBattle& Battle)
{
	SpendSouls(Battle);
	SpendGold(Battle);
	CastSpells(Battle);
	if (bPotShot && Battle.PotStage() >= YJJData::Tune().BotPotStage)
	{
		Battle.OpenPot();
	}
	// 국자: 적 앞줄을 내려친다 (사람이 클릭하듯)
	const float EnemyFront = Battle.Horde.FrontX(EYJJTeam::Enemy);
	if (EnemyFront > 0.f && Battle.CanSmack())
	{
		Battle.Cast(EYJJSpell::Ladle, FVector2f(EnemyFront + YJJData::Tune().BotMeteorLead * Half, Random.FRandRange(Battle.FieldHeight * Half - YJJData::Tune().BotSmackSpread, Battle.FieldHeight * Half + YJJData::Tune().BotSmackSpread)));
	}
}

int32 FYJJAutoPilot::PickBuilding(const FYJJBattle& Battle) const
{
	// 지은 수 / 비중이 가장 작은 병영 (비중 0은 안 짓는다)
	int32 Best = INDEX_NONE;
	float BestRatio = TNumericLimits<float>::Max();
	for (const int32 Building : Battle.Loadout)
	{
		const float Weight = YJJData::Building(Building).BotWeight;
		if (Weight <= 0.f)
		{
			continue;
		}
		const float Ratio = Battle.BuildingCount(Building) / Weight;
		if (Ratio < BestRatio)
		{
			BestRatio = Ratio;
			Best = Building;
		}
	}
	return Best;
}

void FYJJAutoPilot::SpendGold(FYJJBattle& Battle)
{
	// 빈 칸이 있으면 짓는 데 돈을 모은다
	const int32 Building = PickBuilding(Battle);
	const int32 Empty = Battle.Plots.IndexOfByPredicate([](const FYJJPlot& Plot) { return Plot.Building == INDEX_NONE && !Plot.bLocked; });
	if (Empty != INDEX_NONE && Building != INDEX_NONE)
	{
		Battle.Build(Empty, Building);
		return;
	}
	// 다 찼으면 가장 싼 강화부터
	int32 Cheapest = INDEX_NONE;
	for (int32 Plot = 0; Plot < Battle.Plots.Num(); ++Plot)
	{
		const int32 Cost = Battle.UpgradeCost(Plot);
		if (Cost > 0 && (Cheapest == INDEX_NONE || Cost < Battle.UpgradeCost(Cheapest)))
		{
			Cheapest = Plot;
		}
	}
	if (Cheapest != INDEX_NONE)
	{
		Battle.Upgrade(Cheapest);
	}
	// 금화가 남으면 병사를 바로 산다 (사람이 x10을 누르듯)
	const FYJJTuning& T = YJJData::Tune();
	if (Building != INDEX_NONE && Battle.Gold >= T.BotBuyGold)
	{
		Battle.Buy(Building, FMath::RoundToInt(YJJData::Layout().BuyCountC));
	}
}

void FYJJAutoPilot::SpendSouls(FYJJBattle& Battle)
{
	while (Battle.Souls >= Battle.PerkCost())
	{
		TArray<int32> Choices;
		TArray<int32> Notables;
		for (int32 Perk = 0; Perk < YJJData::Perks().Num(); ++Perk)
		{
			if (Battle.IsReachable(Perk))
			{
				Choices.Add(Perk);
				// 봇은 중간 별·주문 별을 먼저
				if (YJJData::Perks()[Perk].Kind == EYJJPerkKind::Notable || YJJData::Perks()[Perk].Kind == EYJJPerkKind::Spell)
				{
					Notables.Add(Perk);
				}
			}
		}
		const TArray<int32>& From = Notables.Num() > 0 ? Notables : Choices;
		if (From.Num() == 0 || !Battle.Allocate(From[Random.RandHelper(From.Num())]))
		{
			return;
		}
	}
}

void FYJJAutoPilot::CastSpells(FYJJBattle& Battle)
{
	const FYJJTuning& T = YJJData::Tune();
	const float EnemyFront = Battle.Horde.FrontX(EYJJTeam::Enemy);
	if (EnemyFront > 0.f && Battle.CanCast(EYJJSpell::Meteor))
	{
		const float Radius = Battle.SpellNow(EYJJSpell::Meteor).Radius;
		Battle.Cast(EYJJSpell::Meteor, FVector2f(EnemyFront + T.BotMeteorLead, Random.FRandRange(Radius, Battle.FieldHeight - Radius)));
	}
	if (Battle.Horde.Num(EYJJTeam::Enemy) > Battle.Horde.Num(EYJJTeam::Player) * T.BotRallyRatio)
	{
		Battle.Cast(EYJJSpell::Rally, FVector2f::ZeroVector);
	}
}

void FYJJAutoPilot::TrackBalance(const FYJJBattle& Battle)
{
	if (Battle.Stage != BalanceStage)
	{
		BalanceStage = Battle.Stage;
		BalanceWave = Battle.Level;
		bStageLogged = false;
		LastGold = Battle.Gold.Get();
		LastBattleTime = Battle.Time;
		BeginWave(Battle);
		return;
	}
	if (bStageLogged)
	{
		return;
	}
	const double Gold = Battle.Gold.Get();
	Wave.GoldEarned += FMath::Max(Gold - LastGold, 0.0);
	LastGold = Gold;
	const float Dt = FMath::Max(Battle.Time - LastBattleTime, 0.f);
	LastBattleTime = Battle.Time;
	if (Wave.BoilTime.IsValidIndex(Battle.BoilStage))
	{
		Wave.BoilTime[Battle.BoilStage] += Dt;
	}
	Wave.PeakEnemies = FMath::Max(Wave.PeakEnemies, Battle.Horde.Num(EYJJTeam::Enemy));
	const float EnemyFront = Battle.Horde.FrontX(EYJJTeam::Enemy);
	const float Depth = Battle.FieldWidth - Battle.CampEdgeX;
	if (EnemyFront >= 0.f && Depth > 0.f)
	{
		Wave.ClosestFront = FMath::Min(Wave.ClosestFront, FMath::Clamp((EnemyFront - Battle.CampEdgeX) / Depth, 0.f, 1.f));
	}
	if (Battle.Level != BalanceWave)
	{
		LogWave(Battle, TEXT("next"));
		BalanceWave = Battle.Level;
		BeginWave(Battle);
	}
	if (Battle.bGameOver)
	{
		LogWave(Battle, Battle.bVictory ? TEXT("win") : TEXT("lose"));
		bStageLogged = true;
	}
}

void FYJJAutoPilot::BeginWave(const FYJJBattle& Battle)
{
	Wave = FYJJWaveSample();
	Wave.StartTime = Battle.Time;
	Wave.StartWall = Battle.WallHP;
	Wave.StartKills = Battle.Kills;
	Wave.StartSpawned = Battle.Spawned[static_cast<int32>(EYJJTeam::Enemy)];
	Wave.BoilTime.Init(0.f, FMath::Max(YJJData::Boil().Num(), 1));
}

void FYJJAutoPilot::LogWave(const FYJJBattle& Battle, const TCHAR* End)
{
	// 한 줄 = 웨이브 하나. 이름=값 꼴이라 도구가 그대로 읽는다
	const float WallMax = FMath::Max(Battle.WallMaxHP, KINDA_SMALL_NUMBER);
	FString Boil;
	for (const float Seconds : Wave.BoilTime)
	{
		Boil += FString::Printf(TEXT("%s%.1f"), Boil.IsEmpty() ? TEXT("") : TEXT("/"), Seconds);
	}
	const int32 Buildings = Battle.Plots.FilterByPredicate([](const FYJJPlot& Plot) { return Plot.Building != INDEX_NONE; }).Num();
	UE_LOG(LogYJJWave, Display, TEXT("[Balance] stage=%s wave=%d waves=%d end=%s stars=%d time=%.1f dur=%.1f wall=%.3f lost=%.3f spawned=%d kills=%d enemyLeft=%d army=%d peakEnemy=%d gold=%.0f earned=%.0f buildings=%d perks=%d front=%.3f boil=%s"),
		*Battle.StageDef().Id.ToString(), BalanceWave, Battle.NumWaves(), End, Battle.Stars, Battle.Time, Battle.Time - Wave.StartTime,
		Battle.WallHP / WallMax, (Wave.StartWall - Battle.WallHP) / WallMax,
		Battle.Spawned[static_cast<int32>(EYJJTeam::Enemy)] - Wave.StartSpawned, Battle.Kills - Wave.StartKills,
		Battle.Horde.Num(EYJJTeam::Enemy), Battle.Horde.Num(EYJJTeam::Player), Wave.PeakEnemies,
		Battle.Gold.Get(), Wave.GoldEarned, Buildings, Battle.NumAllocated(), Wave.ClosestFront, *Boil);
}

void FYJJAutoPilot::Finish(const FYJJBattle& Battle)
{
	if (!bStageLogged && BalanceStage != INDEX_NONE)
	{
		LogWave(Battle, TEXT("cut"));
		bStageLogged = true;
	}
	bFinished = true;
	ExitTimer = YJJData::Tune().BotExitDelay;
	Mode->TakeShot(FString::Printf(TEXT("%sEnd"), ShotPrefix));
	const double AvgStep = Samples > 0 ? StepMsSum / Samples : 0.0;
	const double AvgFrame = Samples > 0 ? FrameMsSum / Samples : 0.0;
	UE_LOG(LogYJJWave, Display, TEXT("[AutoPilot] DONE %s: 스테이지 %d 웨이브 %d, 시간 %.0f초, 처치 %d, 영혼 %.0f, 특성 %.0f개, 최대 유닛 %d, 시뮬 평균 %.2fms 최악 %.2fms, 프레임 평균 %.1fms (%.0f fps)"),
		Battle.bGameOver ? (Battle.bVictory ? TEXT("모든 스테이지 돌파") : TEXT("패배")) : TEXT("시간 끝"), Battle.Stage + 1, Battle.Level, Battle.Time, Battle.Kills, Battle.Souls.Get(), static_cast<float>(Battle.NumAllocated()),
		PeakUnits, AvgStep, WorstStepMs, AvgFrame, AvgFrame > 0.0 ? MsPerSecond / AvgFrame : 0.0);
	const double DenseStep = DenseSamples > 0 ? DenseStepMsSum / DenseSamples : 0.0;
	const double DenseFrame = DenseSamples > 0 ? DenseFrameMsSum / DenseSamples : 0.0;
	UE_LOG(LogYJJWave, Display, TEXT("[AutoPilot] DENSE 최대 유닛 %d의 %.0f%% 이상 구간 (%d프레임): 시뮬 틱 %.2fms, 프레임 평균 %.1fms (%.0f fps), 최악 프레임 %.1fms"),
		PeakUnits, DenseShare * Percent, DenseSamples, DenseStep, DenseFrame, DenseFrame > 0.0 ? MsPerSecond / DenseFrame : 0.0, DenseWorstFrameMs);
	const double DenseCount = FMath::Max(DenseSamples, 1);
	UE_LOG(LogYJJWave, Display, TEXT("[AutoPilot] PHASE 격자 %.2fms · 생각·이동(병렬) %.2fms · 전투 %.2fms · 정리 %.2fms · 재배치(마지막) %.2fms | 유닛 그리기 CPU %.2fms (화면 안 %.0f마리) | 시뮬 대기 %.2fms"),
		DensePhaseMsSum[static_cast<int32>(EYJJHordePhase::Grid)] / DenseCount, DensePhaseMsSum[static_cast<int32>(EYJJHordePhase::Think)] / DenseCount, DensePhaseMsSum[static_cast<int32>(EYJJHordePhase::Combat)] / DenseCount, DensePhaseMsSum[static_cast<int32>(EYJJHordePhase::Cleanup)] / DenseCount, DenseReorderMsSum / DenseCount,
		DenseUnitDrawMsSum / DenseCount, static_cast<double>(DenseVisibleSum) / DenseCount, DenseWaitMsSum / DenseCount);
	UE_LOG(LogYJJWave, Display, TEXT("[AutoPilot] THREAD 게임 스레드 %.2fms (HUD 전체 %.2fms) · 렌더 스레드 %.2fms · GPU %.2fms | 큰 그림으로 따로 그린 유닛 %.0f마리"),
		DenseGameThreadMsSum / DenseCount, DenseHudMsSum / DenseCount, DenseRenderThreadMsSum / DenseCount, DenseGpuMsSum / DenseCount, static_cast<double>(DenseBigDrawnSum) / DenseCount);
}
