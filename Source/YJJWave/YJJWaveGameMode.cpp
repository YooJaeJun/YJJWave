#include "YJJWaveGameMode.h"
#include "Data/YJJGameData.h"
#include "Game/YJJAutoPilot.h"
#include "Meta/YJJWaveSave.h"
#include "Meta/YJJRanking.h"
#include "Audio/YJJAudio.h"
#include "Meta/YJJOptions.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Player/YJJWavePlayerController.h"
#include "UI/YJJWaveHUD.h"
#include "UnrealClient.h"
#include "YJJWave.h"

TAutoConsoleVariable<int32> AYJJWaveGameMode::CVarAutoPlay(TEXT("yjj.AutoPlay"), 0, TEXT("1이면 봇이 플레이한다"));
TAutoConsoleVariable<float> AYJJWaveGameMode::CVarAutoPlayTime(TEXT("yjj.AutoPlayTime"), 0.f, TEXT("오토파일럿: 게임 시간(초)이 지나면 요약을 남기고 종료. 0이면 계속"));
TAutoConsoleVariable<float> AYJJWaveGameMode::CVarAutoPlaySpeed(TEXT("yjj.AutoPlaySpeed"), 1.f, TEXT("오토파일럿 배속"));
TAutoConsoleVariable<float> AYJJWaveGameMode::CVarShotInterval(TEXT("yjj.ShotInterval"), 0.f, TEXT("오토파일럿: 실제 시간 몇 초마다 스크린샷 (0이면 끝에만)"));
TAutoConsoleVariable<int32> AYJJWaveGameMode::CVarAsyncSim(TEXT("yjj.AsyncSim"), 1, TEXT("1이면 유닛 시뮬을 작업 스레드에서 그리기와 겹쳐 돌린다"));
TAutoConsoleVariable<int32> AYJJWaveGameMode::CVarTestBreach(TEXT("yjj.TestBreach"), 0, TEXT("패배 시험: 판이 시작되면 성벽 앞에 센 적 N마리 (Tuning TestBreachUnit)"));
TAutoConsoleVariable<int32> AYJJWaveGameMode::CVarTestUnit(TEXT("yjj.TestUnit"), INDEX_NONE, TEXT("패배 시험에 부를 유닛 번호 (Units.csv 줄, -1이면 Tuning TestBreachUnit)"));
TAutoConsoleVariable<float> AYJJWaveGameMode::CVarTestWallHP(TEXT("yjj.TestWallHP"), 0.f, TEXT("시험: 두 성 체력의 합 (0이면 스테이지 값 그대로)"));
TAutoConsoleVariable<int32> AYJJWaveGameMode::CVarTestStage(TEXT("yjj.TestStage"), 0, TEXT("시험: 봇이 시작할 스테이지 (1부터, 0이면 진행한 곳)"));
TAutoConsoleVariable<float> AYJJWaveGameMode::CVarTestAce(TEXT("yjj.TestAce"), 0.f, TEXT("시험: 병사가 에이스로 나올 확률 (0~1, 0이면 Tuning AceChance)"));
TAutoConsoleVariable<int32> AYJJWaveGameMode::CVarBench(TEXT("yjj.Bench"), 0, TEXT("시작하자마자 편마다 N마리를 깔아 맞붙인다"));

AYJJWaveGameMode::AYJJWaveGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	HUDClass = AYJJWaveHUD::StaticClass();
	PlayerControllerClass = AYJJWavePlayerController::StaticClass();
	DefaultPawnClass = nullptr;
}

AYJJWaveGameMode::~AYJJWaveGameMode() = default;

void AYJJWaveGameMode::BeginPlay()
{
	Super::BeginPlay();
	const FYJJGameDatabase& Database = FYJJGameDatabase::Get();
	for (const FString& Problem : Database.Problems)
	{
		UE_LOG(LogYJJWave, Error, TEXT("[Data] %s"), *Problem);
	}
	FYJJOptions::Get().Apply();
	Progress = UYJJWaveSave::Load();
	// 저장한 영웅이 지금은 나갈 수 없으면 (준비 중으로 바뀐 영웅) 첫 영웅으로
	if (!YJJMeta::IsHeroOpen(Progress, YJJData::HeroIndex(Progress.Hero)))
	{
		Progress.Hero = YJJData::Heroes()[0].Id;
	}
	LootRandom.Initialize(SeedOr(static_cast<int32>(FPlatformTime::Cycles())));
	// 아직 안 깬 가장 앞 스테이지부터
	const int32 First = FMath::Clamp(Progress.Cleared, 0, FMath::Max(YJJData::Stages().Num() - 1, 0));
	// 처음엔 타이틀. 판은 미리 준비만 해 둔다 (HUD가 늘 읽을 수 있게)
	Battle.Reset(First, Progress);
	Screen = EYJJScreen::Title;
	UE_LOG(LogYJJWave, Display, TEXT("[Run] 시작: 유닛 %d종, 병영 %d종, 특성 %d개, 스테이지 %d개 (%d번부터)"),
		YJJData::Units().Num(), YJJData::Buildings().Num(), YJJData::Perks().Num(), YJJData::Stages().Num(), First + 1);
}

int32 AYJJWaveGameMode::SeedOr(int32 Fallback)
{
	int32 Seed = 0;
	return FParse::Value(FCommandLine::Get(), SeedSwitch, Seed) ? Seed : Fallback;
}

bool AYJJWaveGameMode::IsRunning() const
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AYJJWaveHUD* HUD = Player ? Cast<AYJJWaveHUD>(Player->GetHUD()) : nullptr;
	return Screen == EYJJScreen::Battle && !bUserPaused && !Battle.bGameOver && CutIndex == INDEX_NONE && !(HUD && (HUD->IsTreeOpen() || HUD->IsOptionsOpen()));
}

float AYJJWaveGameMode::GetSpeed() const
{
	// 오토파일럿은 정한 배속에 배속 토글을 곱한다 (토글 확인용)
	const float Toggle = SpeedToggle();
	return AutoPilot ? FMath::Max(CVarAutoPlaySpeed.GetValueOnGameThread(), 0.f) * Toggle : Toggle;
}

float AYJJWaveGameMode::SpeedToggle() const
{
	return FMath::Pow(YJJData::Tune().SpeedFactor, static_cast<float>(SpeedIndex));
}

void AYJJWaveGameMode::CycleSpeed()
{
	SpeedIndex = (SpeedIndex + 1) % FMath::Max(YJJData::Tune().SpeedSteps, 1);
	bUserPaused = false;
}

void AYJJWaveGameMode::WaitForSim()
{
	if (!bSimRunning)
	{
		return;
	}
	const double Start = FPlatformTime::Seconds();
	SimTask.Wait();
	SimWaitMs = static_cast<float>((FPlatformTime::Seconds() - Start) * MsPerSecond);
	bSimRunning = false;
}

void AYJJWaveGameMode::SetHero(const FName& Hero)
{
	if (YJJMeta::IsHeroOpen(Progress, YJJData::HeroIndex(Hero)))
	{
		Progress.Hero = Hero;
	}
}

void AYJJWaveGameMode::ForceHero(const FName& Hero)
{
	Progress.OpenHeroes.AddUnique(Hero);
	SetHero(Hero);
}

void AYJJWaveGameMode::Restart()
{
	StartStage(Battle.Stage);
}

bool AYJJWaveGameMode::HasNextStage() const
{
	return Battle.bVictory && YJJData::Stages().IsValidIndex(Battle.Stage + 1);
}

void AYJJWaveGameMode::NextStage()
{
	if (HasNextStage())
	{
		StartStage(Battle.Stage + 1);
	}
}

void AYJJWaveGameMode::SettleResult()
{
	const FYJJTuning& T = YJJData::Tune();
	HeatRaised = 0;
	NewHero = INDEX_NONE;
	// 랭킹: 곰탕이 진해지기 전, 이 판을 한 단계로 점수를 낸다
	const FYJJRankEntry Entry = YJJRanking::MakeEntry(Battle, YJJMeta::StageHeat(Progress, Battle.Stage), Progress.Hero);
	LastRankScore = Entry.Score;
	LastRankPlace = YJJRanking::Service().Submit(Battle.Stage, Entry);
	if (Battle.bVictory)
	{
		// 처음 깬 스테이지면 영웅이 하나 합류한다 (이미 있던 영웅이면 알리지 않는다)
		for (int32 Hero = 0; Hero < YJJData::Heroes().Num(); ++Hero)
		{
			if (!YJJData::Heroes()[Hero].bSoon && !YJJMeta::IsHeroOpen(Progress, Hero) && YJJMeta::HeroOpenStage(Hero) <= Battle.Stage + 1)
			{
				NewHero = Hero;
			}
		}
		Progress.Cleared = FMath::Max(Progress.Cleared, Battle.Stage + 1);
		if (Progress.Stars.Num() <= Battle.Stage)
		{
			Progress.Stars.SetNumZeroed(Battle.Stage + 1);
		}
		Progress.Stars[Battle.Stage] = FMath::Max(Progress.Stars[Battle.Stage], Battle.Stars);
		// 이긴 스테이지는 곰탕이 한 단계 진해진다 (다음엔 적이 더 많고 질기지만 보상도 크다)
		if (Progress.Heat.Num() <= Battle.Stage)
		{
			Progress.Heat.SetNumZeroed(Battle.Stage + 1);
		}
		const int32 Before = Progress.Heat[Battle.Stage];
		Progress.Heat[Battle.Stage] = FMath::Min(Before + 1, FMath::RoundToInt(T.HeatMax));
		HeatRaised = Progress.Heat[Battle.Stage] > Before ? Progress.Heat[Battle.Stage] : 0;
	}
	// 도감 기록: 쓰러진 병사와 나온 에이스
	Progress.Fallen += Battle.Fallen;
	Progress.Aces += Battle.AcesSpawned;
	// 지면 모은 뼈 일부가 다음 판 냄비로 (뼈 육수)
	Progress.StockBones = Battle.StockBonesOut();
	// 전리품: 깬 판만 (그 스테이지 고유 전리품 우선, 진 판은 뼈 육수만)
	LootPicks = FMath::RoundToInt(Battle.bVictory ? T.LootPicksWin : T.LootPicksLose);
	Loot = LootPicks > 0 ? YJJMeta::RollLoot(Progress, Battle.Stage, LootRandom, FMath::RoundToInt(T.LootChoices)) : TArray<FYJJLootOffer>();
	LootPicks = FMath::Min(LootPicks, Loot.Num());
	UE_LOG(LogYJJWave, Display, TEXT("[Meta] 판 끝: 곰탕 %d, 뼈 육수 %.0f, 전리품 후보 %d (고르기 %d)"), HeatRaised, Progress.StockBones, Loot.Num(), LootPicks);
	SaveProgress();
}

bool AYJJWaveGameMode::PickLoot(int32 Choice)
{
	if (LootPicks <= 0 || !Loot.IsValidIndex(Choice))
	{
		return false;
	}
	UE_LOG(LogYJJWave, Display, TEXT("[Meta] 전리품: %s"), *YJJMeta::LootDesc(Loot[Choice]));
	YJJMeta::ApplyLoot(Progress, Loot[Choice]);
	Loot.RemoveAt(Choice);
	--LootPicks;
	if (LootPicks == 0)
	{
		Loot.Reset();
	}
	SaveProgress();
	return true;
}

void AYJJWaveGameMode::ToggleLoadout(int32 Building)
{
	YJJMeta::ToggleLoadout(Progress, Building);
	SaveProgress();
}

void AYJJWaveGameMode::SetDish(const FName& Dish)
{
	if (Progress.Recipes.Contains(Dish))
	{
		Progress.Dish = Dish;
		SaveProgress();
	}
}

void AYJJWaveGameMode::SaveProgress()
{
	WaitForSim();
	Battle.WriteProgress(Progress);
	UYJJWaveSave::Store(Progress);
}

void AYJJWaveGameMode::GoToTitle()
{
	WaitForSim();
	ClaimPendingLoot();
	Screen = EYJJScreen::Title;
	bUserPaused = false;
}

void AYJJWaveGameMode::GoToWorldMap()
{
	WaitForSim();
	ClaimPendingLoot();
	SaveProgress();
	Screen = EYJJScreen::WorldMap;
	bUserPaused = false;
	CutIndex = INDEX_NONE;
}

void AYJJWaveGameMode::GiveUp()
{
	UE_LOG(LogYJJWave, Display, TEXT("[Run] 포기: 스테이지 %d"), Battle.Stage + 1);
	GoToWorldMap();
}

void AYJJWaveGameMode::ClaimPendingLoot()
{
	while (LootPicks > 0 && Loot.Num() > 0)
	{
		PickLoot(0);
	}
}

void AYJJWaveGameMode::StartStage(int32 Stage)
{
	WaitForSim();
	ClaimPendingLoot();
	SaveProgress();
	Screen = EYJJScreen::Battle;
	bUserPaused = false;
	bResultSaved = false;
	PendingPostDt = 0.f;
	Battle.Reset(Stage, Progress);
	// 뼈 육수는 이번 판 냄비에 부었다 (남은 전리품은 위에서 받았다)
	Progress.StockBones = 0.f;
	Loot.Reset();
	LootPicks = 0;
	HeatRaised = 0;
	UYJJWaveSave::Store(Progress);
	StartCutscene();
	Accumulator = 0.0;
	bBenchSpawned = false;
	if (AYJJWaveHUD* HUD = GetWorld()->GetFirstPlayerController() ? Cast<AYJJWaveHUD>(GetWorld()->GetFirstPlayerController()->GetHUD()) : nullptr)
	{
		HUD->ResetBattleView();
	}
}

void AYJJWaveGameMode::StartCutscene()
{
	CutIndex = INDEX_NONE;
	CutTime = 0.f;
	if (Battle.StageDef().Cutscene.Num() > 0)
	{
		CutIndex = 0;
		FYJJAudio::Play(this, Battle.StageDef().Cutscene[0].VoiceKey);
	}
}

const FYJJCutLine* AYJJWaveGameMode::CutsceneLine() const
{
	const TArray<FYJJCutLine>& Lines = Battle.StageDef().Cutscene;
	return Lines.IsValidIndex(CutIndex) ? &Lines[CutIndex] : nullptr;
}

void AYJJWaveGameMode::NextCutsceneLine()
{
	if (CutIndex == INDEX_NONE)
	{
		return;
	}
	CutTime = 0.f;
	++CutIndex;
	if (const FYJJCutLine* Line = CutsceneLine())
	{
		FYJJAudio::Play(this, Line->VoiceKey);
	}
	else
	{
		CutIndex = INDEX_NONE;
	}
}

void AYJJWaveGameMode::SetCutsceneTime(float Time)
{
	const FYJJCutLine* Line = CutsceneLine();
	if (!Line)
	{
		return;
	}
	// 줄 시간이 다 차면 Tick 이 바로 다음 줄로 넘기니, 다 보여 준 뒤에도 그 줄에 머물게 한다
	CutTime = FMath::Max(CutTime, Time);
	if (CutTime >= Line->Duration)
	{
		CutTime = FMath::Max(Line->Duration - CutHoldAfterTyping, 0.f);
	}
}

void AYJJWaveGameMode::SkipCutscene()
{
	CutIndex = INDEX_NONE;
	CutTime = 0.f;
}

void AYJJWaveGameMode::TakeShot(const FString& Name) const
{
	const FString Path = FPaths::ProjectSavedDir() / TEXT("Screenshots") / (Name + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	UE_LOG(LogYJJWave, Display, TEXT("[Run] 스크린샷 %s"), *Path);
}

void AYJJWaveGameMode::SpawnBenchmark(int32 PerTeam)
{
	// 양 끝에서 빽빽한 덩어리로 시작해 가운데서 부딪히게
	const FYJJTuning& T = YJJData::Tune();
	// 한 스트림에서 Y·깊이를 번갈아 뽑으면 LCG 격자 무늬(사선 줄)가 생겨서 둘로 나눈다
	FRandomStream RandomY(PerTeam);
	FRandomStream RandomDepth(PerTeam * BenchSeedSalt + 1);
	TArray<int32> PlayerUnits;
	TArray<int32> EnemyUnits;
	for (int32 Unit = 0; Unit < YJJData::Units().Num(); ++Unit)
	{
		// 실제 판처럼: 보스·영웅·진지는 한 판에 몇 개뿐이라 빼고 병사·엘리트만 섞는다
		const FYJJUnitDef& Def = YJJData::Unit(Unit);
		if (!Def.bBoss && !Def.bHero && !Def.bCamp)
		{
			(YJJData::Unit(Unit).Team == EYJJTeam::Player ? PlayerUnits : EnemyUnits).Add(Unit);
		}
	}
	if (PlayerUnits.Num() == 0 || EnemyUnits.Num() == 0)
	{
		return;
	}
	const FYJJSpawnStats Stats;
	for (int32 Index = 0; Index < PerTeam; ++Index)
	{
		const float Y = RandomY.FRandRange(T.FieldMargin, Battle.FieldHeight - T.FieldMargin);
		const float Depth = RandomDepth.FRand() * Battle.FieldWidth * T.BenchDepth;
		Battle.Horde.Spawn(PlayerUnits[Index % PlayerUnits.Num()], EYJJTeam::Player, FVector2f(Battle.CampEdgeX + Depth, Y), Stats);
		Battle.Horde.Spawn(EnemyUnits[Index % EnemyUnits.Num()], EYJJTeam::Enemy, FVector2f(Battle.FieldWidth - T.EnemySpawnInset - Depth, Y), Stats);
	}
	UE_LOG(LogYJJWave, Display, TEXT("[Bench] 편마다 %d마리 배치 (아군 %d, 적 %d)"), PerTeam, Battle.Horde.Num(EYJJTeam::Player), Battle.Horde.Num(EYJJTeam::Enemy));
}

void AYJJWaveGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!AutoPilot)
	{
		SpeedWatch.Tick(DeltaSeconds);
	}
	// 지난 프레임에 띄운 시뮬이 끝나야 판을 만질 수 있다
	WaitForSim();

	// 컷씬은 실제 시간으로 흐른다
	if (const FYJJCutLine* Line = Screen == EYJJScreen::Battle ? CutsceneLine() : nullptr)
	{
		CutTime += DeltaSeconds;
		if (CutTime >= Line->Duration)
		{
			NextCutsceneLine();
		}
	}

	// 콘솔 변수는 -ExecCmds 로 첫 프레임 뒤에 들어오므로 여기서 확인한다
	if (!AutoPilot && CVarAutoPlay.GetValueOnGameThread() > 0)
	{
		AutoPilot = MakeUnique<FYJJAutoPilot>(this, CVarAutoPlayTime.GetValueOnGameThread(), CVarShotInterval.GetValueOnGameThread(), CVarBench.GetValueOnGameThread() > 0);
		UE_LOG(LogYJJWave, Display, TEXT("[AutoPilot] 시작"));
	}
	if (Screen != EYJJScreen::Battle)
	{
		// 봇은 타이틀·월드맵을 한 장씩 찍고 판으로
		if (AutoPilot && AutoPilot->TickMenus(DeltaSeconds))
		{
			const int32 TestStage = CVarTestStage.GetValueOnGameThread() - 1;
			StartStage(FYJJAutoPilot::IsFilming() ? FYJJAutoPilot::FilmStageIndex() : YJJData::Stages().IsValidIndex(TestStage) ? TestStage : Battle.Stage);
		}
		FYJJAudio::PlayMusic(this, MusicMenu);
		return;
	}
	Battle.TestAceChance = CVarTestAce.GetValueOnGameThread();
	if (!bBreachSpawned && (CVarTestBreach.GetValueOnGameThread() > 0 || CVarTestWallHP.GetValueOnGameThread() > 0.f) && !Battle.IsChoosing() && !CutsceneLine())
	{
		bBreachSpawned = true;
		WaitForSim();
		if (CVarTestWallHP.GetValueOnGameThread() > 0.f)
		{
			Battle.SetWallHP(CVarTestWallHP.GetValueOnGameThread());
		}
		const int32 TestUnit = CVarTestUnit.GetValueOnGameThread();
		Battle.DebugSpawnAtWall(TestUnit != INDEX_NONE ? TestUnit : YJJData::Tune().TestBreachUnit, CVarTestBreach.GetValueOnGameThread());
	}
	if (!bBenchSpawned && CVarBench.GetValueOnGameThread() > 0)
	{
		bBenchSpawned = true;
		SpawnBenchmark(CVarBench.GetValueOnGameThread());
	}

	// 1) 지난 프레임에 띄운 시뮬을 마무리 (연출·보상·패배 판정)
	WaitForSim();
	if (PendingPostDt > 0.f)
	{
		Battle.PostStep(PendingPostDt);
		PendingPostDt = 0.f;
	}
	// 판이 끝나면 한 번 저장 (깬 스테이지·영혼)
	if (Battle.bGameOver && !bResultSaved)
	{
		bResultSaved = true;
		SettleResult();
	}

	if (AutoPilot)
	{
		AutoPilot->Tick(DeltaSeconds);
	}

	// 2) 이번 프레임 그리기용 사본
	Battle.Horde.CopyTo(View);

	// 소리: 쌓인 사건을 틀고, 보스가 있으면 보스곡
	for (const FName& Key : Battle.Sounds)
	{
		FYJJAudio::Play(this, Key);
	}
	Battle.Sounds.Reset();
	FYJJAudio::PlayMusic(this, Battle.bGameOver ? NAME_None : (View.Boss != INDEX_NONE ? MusicBoss : MusicBattle));

	// 3) 규칙·생산은 여기서, 유닛 시뮬은 작업 스레드로 (그리기와 겹친다)
	if (IsRunning())
	{
		const FYJJTuning& T = YJJData::Tune();
		Accumulator += DeltaSeconds * GetSpeed() * Battle.TimeScale();
		Battle.TickRealTime(DeltaSeconds);
		int32 Steps = 0;
		while (Accumulator >= T.SimStep && Steps < T.MaxStepsPerFrame)
		{
			Accumulator -= T.SimStep;
			++Steps;
		}
		// 너무 밀리면 버린다 (느린 기계에서 눈덩이처럼 쌓이지 않게)
		Accumulator = FMath::Min(Accumulator, static_cast<double>(T.SimStep));
		if (Steps > 0)
		{
			Battle.PreStep(T.SimStep * Steps);
			PendingPostDt = T.SimStep * Steps;
			const float Step = T.SimStep;
			if (CVarAsyncSim.GetValueOnGameThread() > 0)
			{
				bSimRunning = true;
				SimTask = UE::Tasks::Launch(UE_SOURCE_LOCATION, [this, Steps, Step]()
				{
					for (int32 Index = 0; Index < Steps; ++Index)
					{
						Battle.Horde.Step(Step);
					}
				});
			}
			else
			{
				for (int32 Index = 0; Index < Steps; ++Index)
				{
					Battle.Horde.Step(Step);
				}
			}
		}
	}
}

void AYJJWaveGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	WaitForSim();
	SaveProgress();
	Super::EndPlay(EndPlayReason);
}
