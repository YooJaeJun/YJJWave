#include "Sim/YJJBattle.h"
#include "Meta/YJJMeta.h"
#include "Data/YJJGameData.h"
#include "YJJWave.h"
#include "Algo/Count.h"

int32 FYJJBattle::ModIndex(EYJJStat Stat, int32 Column) const
{
	return static_cast<int32>(Stat) * (YJJData::Buildings().Num() + 1) + Column;
}

void FYJJBattle::Reset(int32 InStage, const FYJJProgress& Progress)
{
	const FYJJTuning& T = YJJData::Tune();
	Random.Initialize(RandomSeed);
	Stage = FMath::Clamp(InStage, 0, FMath::Max(YJJData::Stages().Num() - 1, 0));
	// 진지 체력이 웨이브 배율을 쓰니 진지를 세우기 전에 1웨이브로 (다시 하기에서 지난 판 마지막 웨이브 배율이 붙던 것)
	Level = 1;
	ChargeCooldown = 0.f;
	HeroSkillGapLeft = 0.f;
	bChargeQueued = false;
	HitStopLeft = 0.f;
	// 곰탕·오늘의 적은 적 진지가 서기 전에 (진지 체력에도 붙는다)
	Heat = YJJMeta::StageHeat(Progress, Stage);
	Modifier = YJJMeta::TodayModifier(Stage, Heat);
	FieldWidth = T.FieldWidth;
	FieldHeight = T.FieldHeight;
	CampEdgeX = T.CampEdgeX;
	Horde.Reset(FVector2f(FieldWidth, FieldHeight), T.UnitCapacity);

	// 진지 칸: 진지 끝 왼쪽에 Columns x Rows, 세로 가운데 정렬
	Plots.Reset();
	const float GridHeight = (T.PlotRows - 1) * T.PlotSpacingY;
	for (int32 Row = 0; Row < T.PlotRows; ++Row)
	{
		for (int32 Column = 0; Column < T.PlotColumns; ++Column)
		{
			FYJJPlot& Plot = Plots.AddDefaulted_GetRef();
			Plot.Pos = FVector2f(T.PlotStartX + Column * T.PlotSpacingX, FieldHeight * Half - GridHeight * Half + Row * T.PlotSpacingY);
		}
	}
	ApplyMeta(Progress);

	Effects.Reset();
	Sounds.Reset();
	RecentDeaths.Reset();
	RecentCraters.Reset();
	Gold = T.StartGold + YJJMeta::LootTotal(Progress, EYJJLootKind::StartGold);
	Souls = Progress.Souls;
	SoulsEarned = 0.0;
	Kills = 0;
	Fallen = 0;
	AcesSpawned = 0;
	BestAceTag = 0;
	BestAceType = INDEX_NONE;
	BestAceKills = 0;
	Spawned[0] = Spawned[1] = 0;
	Time = 0.f;
	bGameOver = false;
	bVictory = false;
	bCardPending = false;
	CardOffer.Reset();
	CardOfferGrades.Reset();
	AutoPickChoice = INDEX_NONE;
	AutoPickLeft = 0.f;
	bPlayerPicked = false;
	// 영웅: 월드맵에서 고른 영웅 (없으면 첫 영웅), 액티브 스킬 셋
	HeroIndex = YJJData::HeroIndex(Progress.Hero);
	if (!YJJMeta::IsHeroOpen(Progress, HeroIndex))
	{
		HeroIndex = 0;
	}
	HeroSkillReadyNow.Init(-1.f, HeroDef().Skills.Num());
	Sounds.Add(SoundCard);
	CardsTaken.Reset();
	CardGrades.Reset();
	FrontBonus = 1.f;
	Corpses.Reset();
	CorpseCursor = 0;
	NecroTimer = 0.f;
	RallyTime = 0.f;
	RallyAttack = 1.f;
	Boil = FeverLeft = KillRateAvg = 0.f;
	BoilStage = 0;
	BoilKillsSeen = 0;
	// 진 판에서 넘어온 뼈 육수
	BonesGathered = 0.f;
	StockBonesIn = YJJData::Broth().Num() > 0 ? FMath::Min(Progress.StockBones, YJJData::Broth().Last().Bones) : 0.f;
	BonesInPot = StockBonesIn;
	if (YJJData::Broth().Num() > 0)
	{
		BonesInPot = FMath::Min(BonesInPot + YJJMeta::LootTotal(Progress, EYJJLootKind::StartBones), YJJData::Broth().Last().Bones);
	}
	OverflowTime = 0.f;
	LidAge = -1.f;
	OverflowAge = -1.f;
	Served = PouredTotal = 0;
	Pours.Reset();
	CardsQueued = 0;
	bHeroLowSaid = false;
	LastPotStage = INDEX_NONE;
	bEnding = false;
	Stars = 0;
	EndTimer = 0.f;
	SlowMoLeft = 0.f;
	Events.Reset();
	AddEvent(EYJJTalkTrigger::StageStart);
	for (float& Cooldown : Cooldowns)
	{
		Cooldown = 0.f;
	}

	// 특성: 시작 별 + 저장된 별 (비용 없이 다시 적용)
	Mods.Reset();
	Mods.AddZeroed(static_cast<int32>(EYJJStat::Count) * (YJJData::Buildings().Num() + 1));
	PerkAllocated.Reset();
	PerkAllocated.AddZeroed(YJJData::Perks().Num());
	PerksTaken = 0;
	for (int32 Perk = 0; Perk < YJJData::Perks().Num(); ++Perk)
	{
		const FYJJPerkDef& Def = YJJData::Perks()[Perk];
		if (Def.Kind == EYJJPerkKind::Start)
		{
			PerkAllocated[Perk] = 1;
		}
		else
		{
			// 주문 별은 찍은 수만큼 같은 이름이 저장돼 있다
			const int32 Points = FMath::Min(static_cast<int32>(Algo::Count(Progress.Perks, Def.Id)), PerkMaxLevel(Perk));
			for (int32 Point = 0; Point < Points; ++Point)
			{
				ApplyPerk(Perk);
			}
		}
	}

	// 대표 요리: 판 시작에 한 번
	KnownRecipes = Progress.Recipes;
	NewRecipes.Reset();
	Dish = KnownRecipes.Contains(Progress.Dish) ? YJJData::RecipeIndex(Progress.Dish) : INDEX_NONE;
	if (Dish != INDEX_NONE)
	{
		const FYJJRecipeDef& Recipe = YJJData::Recipes()[Dish];
		Mods[ModIndex(Recipe.Stat, Recipe.Building + 1)] += Recipe.Value;
	}

	EnemyCarry.Reset();
	HordeUnpaid = 0.f;
	EnemyCarry.AddZeroed(YJJData::Units().Num() * YJJLane::Count);
	for (float& Carry : LaneHordeCarry)
	{
		Carry = 0.f;
	}
	// 처음부터 지어진 병영: 길마다 먼저 열리는 칸부터 (길이 비어 바로 뚫리지 않게)
	const TArray<int32> Order = YJJMeta::PlotOrder();
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		int32 Placed = 0;
		for (const int32 PlotIndex : Order)
		{
			if (Placed >= StageDef().StartBuild.Num())
			{
				break;
			}
			if (!Plots.IsValidIndex(PlotIndex) || Horde.LaneOf(Plots[PlotIndex].Pos.Y) != Lane)
			{
				continue;
			}
			Plots[PlotIndex].Building = StageDef().StartBuild[Placed++];
			Plots[PlotIndex].Level = 1;
			Plots[PlotIndex].Spent = YJJData::Building(Plots[PlotIndex].Building).Cost;
			Plots[PlotIndex].SpawnTimer = SpawnInterval(PlotIndex);
		}
	}
	SetupLines();
	TArray<FVector4f> Blockers;
	for (const FVector4f& Block : StageDef().Blockers)
	{
		Blockers.Emplace(Block.X * FieldWidth, Block.Y * FieldHeight, Block.Z * FieldWidth, Block.W * FieldHeight);
	}
	Horde.SetBlockers(Blockers);
	SmackCharge = SmackMax();
	ShakeRequests = 0;
	ShakePower = 1.f;
	SetWallHP(StageDef().WallHP);
	HeroRespawnLeft = 0.f;
	SpawnHero();
	StartLevel(1);
}

// ---------------------------------------------------------------------------------------------
// 틱

void FYJJBattle::PreStep(float Dt)
{
	if (bGameOver)
	{
		return;
	}
	const FYJJTuning& T = YJJData::Tune();
	Time += Dt;
	Gold += T.PassiveGold * Dt * (1.f + Bonus(EYJJStat::Gold, INDEX_NONE));

	LevelTime += Dt;
	CounterLeft = FMath::Max(CounterLeft - Dt, 0.f);
	// 게이지가 다 차면 다음 웨이브. 길이 다 뚫렸으면 기다리지 않는다
	bool bAnyOpen = LineProps.Num() == 0;
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		bAnyOpen |= LaneOpen(Lane);
	}
	if (Level < NumWaves() && (LevelTime >= WaveDuration() || !bAnyOpen))
	{
		StartLevel(Level + 1);
	}

	for (float& Cooldown : Cooldowns)
	{
		Cooldown = FMath::Max(Cooldown - Dt, 0.f);
	}
	RallyTime = FMath::Max(RallyTime - Dt, 0.f);
	const int32 PlayerTeam = static_cast<int32>(EYJJTeam::Player);
	// 함성과 끓기 단계는 곱한다
	Horde.MoveBuff[PlayerTeam] = (RallyTime > 0.f ? T.RallyMoveSpeed : 1.f) * BoilScale(&FYJJBoilStage::MoveSpeed);
	Horde.AttackBuff[PlayerTeam] = (RallyTime > 0.f ? RallyAttack : 1.f) * BoilScale(&FYJJBoilStage::AttackSpeed);

	TickLeftBehind();
	if (Horde.Hero() != INDEX_NONE)
	{
		Horde.Heal(Horde.Hero(), (T.HeroRegen + HeroRegenBonus) * Dt);
		// 영웅 자리: 졸병 앞줄보다 조금 앞 (성벽 앞 자리 ~ 반대편 끝 사이)
		// 지키는 길의 아군 앞줄보다 조금 앞
		const float Troops = Lanes[HeroLane].AllyFront;
		const float HomeX = FMath::Clamp(Troops < 0.f ? T.HeroHomeX : Troops + T.HeroLeadAhead, T.HeroHomeX, FieldWidth - T.HeroHomeX);
		// 뒤에 남은 진지가 있으면 영웅이 앞장서 되돌아간다
		Horde.SetHeroHome(LeftBehind != INDEX_NONE ? LineProps[LeftBehind].Pos : FVector2f(HomeX, Horde.LaneCenter(HeroLane)));
	}
	TickPlots(Dt);
	TickEnemies(Dt);
	TickPot(Dt);
	TickPours(Dt);

	// 성이 위태로우면 한 번 말한다
	if (!bHeroLowSaid && WallMaxHP > 0.f && WallHP < WallMaxHP * T.HeroLowShare)
	{
		bHeroLowSaid = true;
		AddEvent(EYJJTalkTrigger::HeroLow, HeroDef().Unit);
	}
}

bool FYJJBattle::Smack(const FVector2f& Where)
{
	if (!CanSmack())
	{
		return false;
	}
	const FYJJTuning& T = YJJData::Tune();
	SmackCharge -= 1.f;
	// 피해는 국자 Lv(Spells.csv) x 스킬 위력 특성 x 스테이지 체력 배율 (뒤 스테이지에서도 한 방이 의미 있게)
	const FYJJSpellStats Stats = SpellNow(EYJJSpell::Ladle);
	const float Damage = Stats.Power * (1.f + Bonus(EYJJStat::SpellPower, INDEX_NONE)) * StageDef().HPScale;
	const FVector2f Target(FMath::Clamp(Where.X, CampEdgeX, FieldWidth), FMath::Clamp(Where.Y, 0.f, FieldHeight));
	AddEffect(EYJJEffectKind::SmackFall, Target, T.SmackDelay, Stats.Radius, Damage);
	Sounds.Add(SoundSwing);
	return true;
}

void FYJJBattle::AddEvent(EYJJTalkTrigger Trigger, int32 Unit)
{
	Events.Add({ Trigger, Unit, Level });
	// HUD가 오래 안 가져가면 쌓이지 않게
	if (Events.Num() > YJJData::Tune().MaxPendingEvents)
	{
		Events.RemoveAt(0, Events.Num() - YJJData::Tune().MaxPendingEvents, EAllowShrinking::No);
	}
}

int32 FYJJBattle::PotStage() const
{
	const TConstArrayView<FYJJBrothStage> Broth = YJJData::Broth();
	int32 Found = INDEX_NONE;
	for (int32 Index = 0; Index < Broth.Num(); ++Index)
	{
		if (BonesInPot >= Broth[Index].Bones)
		{
			Found = Index;
		}
	}
	return Found;
}

float FYJJBattle::PotNextBones() const
{
	const TConstArrayView<FYJJBrothStage> Broth = YJJData::Broth();
	const int32 Next = PotStage() + 1;
	return Broth.IsValidIndex(Next) ? Broth[Next].Bones : 0.f;
}

float FYJJBattle::PotOverflowLeft() const
{
	const bool bLast = YJJData::Broth().Num() > 0 && PotStage() == YJJData::Broth().Num() - 1;
	return bLast ? YJJData::Tune().PotOverflowTime - OverflowTime : -1.f;
}

void FYJJBattle::TickPot(float Dt)
{
	const FYJJTuning& T = YJJData::Tune();
	SmackCharge = FMath::Min(SmackCharge + Dt / FMath::Max(CooldownMax(EYJJSpell::Ladle), KINDA_SMALL_NUMBER), static_cast<float>(SmackMax()));
	if (LidAge >= 0.f)
	{
		LidAge += Dt;
	}
	if (OverflowAge >= 0.f)
	{
		OverflowAge += Dt;
	}
	// 국이 한 단계 진해지면 알린다 (처음 끓을 때 대장이 알려 준다)
	const int32 NowStage = PotStage();
	if (NowStage != INDEX_NONE && NowStage > LastPotStage)
	{
		AddEvent(EYJJTalkTrigger::PotReady, NowStage);
	}
	LastPotStage = NowStage;
	// 마지막 단계(곰탕)에서 오래 두면 끓어 넘쳐 다 잃는다: 언제 열지가 판단
	if (PotOverflowLeft() < 0.f)
	{
		OverflowTime = 0.f;
		return;
	}
	OverflowTime += Dt;
	if (OverflowTime >= T.PotOverflowTime)
	{
		BonesInPot = 0.f;
		OverflowTime = 0.f;
		OverflowAge = 0.f;
		Sounds.Add(SoundPotOverflow);
		AddEvent(EYJJTalkTrigger::PotOverflow);
		UE_LOG(LogYJJWave, Display, TEXT("[Battle] 냄비가 끓어 넘쳤다"));
	}
}

int32 FYJJBattle::PressedLane() const
{
	int32 Best = YJJLane::Count / 2;
	float BestFront = MAX_flt;
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		const float Front = Lanes[Lane].EnemyFront;
		if (Front >= 0.f && Front < BestFront)
		{
			BestFront = Front;
			Best = Lane;
		}
	}
	return Best;
}

int32 FYJJBattle::SoupSoldiers() const
{
	const int32 BrothStage = PotStage();
	if (BrothStage == INDEX_NONE)
	{
		return 0;
	}
	TArray<int32> Kinds;
	float CountScale = 1.f;
	SoupKinds(Kinds, CountScale);
	return FMath::RoundToInt(YJJData::Broth()[BrothStage].Soldiers * CountScale);
}

void FYJJBattle::SoupKinds(TArray<int32>& OutUnits, float& OutCountScale) const
{
	// 넣은 양념마다 한 종류씩 고루 섞여 나온다. 수 배율은 종류들의 평균
	OutUnits.Reset();
	float Sum = 0.f;
	for (const int32 Card : CardsTaken)
	{
		const FYJJPerkDef& Def = YJJData::Cards()[Card];
		if (Def.SoupUnit != INDEX_NONE && !OutUnits.Contains(Def.SoupUnit))
		{
			OutUnits.Add(Def.SoupUnit);
			Sum += Def.SoupCount;
		}
	}
	OutCountScale = OutUnits.Num() > 0 ? Sum / OutUnits.Num() : 1.f;
	if (OutUnits.Num() == 0)
	{
		OutUnits.Add(YJJData::Units().IndexOfByPredicate([](const FYJJUnitDef& Def) { return Def.Id == SoupDefaultId; }));
	}
}

void FYJJBattle::SpawnSoup(int32 Unit, const FVector2f& Where)
{
	// 능력치는 졸병 막사의 가장 높은 레벨을 따라간다 (후반에도 국물이 약해지지 않게)
	const FYJJTuning& T = YJJData::Tune();
	int32 BestLevel = 1;
	for (const FYJJPlot& Plot : Plots)
	{
		BestLevel = FMath::Max(BestLevel, Plot.Building != INDEX_NONE ? Plot.Level : 1);
	}
	const float Angle = Random.FRand() * UE_TWO_PI;
	const FVector2f At = Where + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * (T.SoupPourSpread * FMath::Sqrt(Random.FRand()));
	const int32 Slot = Horde.Spawn(Unit, EYJJTeam::Player, At, PlayerStats(0, BestLevel));
	if (Slot != INDEX_NONE)
	{
		Horde.MakeSoup(Slot, T.SoupLife);
		Horde.Push(Slot, FVector2f(T.SoupSurge, 0.f));
		++Spawned[static_cast<int32>(EYJJTeam::Player)];
		++PouredTotal;
	}
}

bool FYJJBattle::HasRecipe() const
{
	return YJJData::Recipes().ContainsByPredicate([this](const FYJJRecipeDef& Def) { return CardsTaken.Contains(Def.CardA) && CardsTaken.Contains(Def.CardB); });
}

void FYJJBattle::TickPours(float Dt)
{
	TArray<int32> Kinds;
	float CountScale = 1.f;
	for (int32 Index = Pours.Num() - 1; Index >= 0; --Index)
	{
		FPour& Pour = Pours[Index];
		if (Kinds.Num() == 0)
		{
			SoupKinds(Kinds, CountScale);
		}
		if (Pour.bGeneral)
		{
			Pour.bGeneral = false;
			const int32 General = YJJData::Units().IndexOfByPredicate([](const FYJJUnitDef& Def) { return Def.Id == SoupGeneralId; });
			SpawnSoup(General, Pour.Pos);
		}
		for (Pour.Carry += Pour.Rate * Dt; Pour.Carry >= 1.f && Pour.Left > 0; Pour.Carry -= 1.f, --Pour.Left)
		{
			SpawnSoup(Kinds[Random.RandHelper(Kinds.Num())], Pour.Pos);
		}
		if (Pour.Left <= 0)
		{
			Pours.RemoveAt(Index);
		}
	}
}

bool FYJJBattle::OpenPot(int32 Lane)
{
	const int32 BrothStage = PotStage();
	if (bGameOver || BrothStage == INDEX_NONE)
	{
		return false;
	}
	const FYJJBrothStage& Broth = YJJData::Broth()[BrothStage];
	const FYJJTuning& T = YJJData::Tune();
	Lane = Lane == INDEX_NONE ? PressedLane() : FMath::Clamp(Lane, 0, YJJLane::Count - 1);
	Horde.HealTeam(EYJJTeam::Player, Broth.Heal);
	// 그 길 적 앞줄 바로 앞에 쏟는다 (적이 없으면 아군 앞줄)
	const FYJJLaneStats& Stats = Lanes[Lane];
	const float Front = Stats.EnemyFront >= 0.f ? Stats.EnemyFront - T.SoupPourBack : FMath::Max(Stats.AllyFront, CampEdgeX + T.GateExit);
	FPour& Pour = Pours.AddDefaulted_GetRef();
	Pour.Pos = FVector2f(FMath::Clamp(Front, CampEdgeX + T.GateExit, FieldWidth - T.EnemySpawnInset), Horde.LaneCenter(Lane));
	Pour.Left = SoupSoldiers();
	Pour.Rate = Pour.Left / FMath::Max(T.SoupPourTime, KINDA_SMALL_NUMBER);
	Pour.bGeneral = BrothStage == YJJData::Broth().Num() - 1 && HasRecipe();
	AddEffect(EYJJEffectKind::SoupPour, Pour.Pos, T.SoupPourTime, T.SoupSplashRadius).Tag = BrothStage;
	Horde.DamageArea(Pour.Pos, T.SoupSplashRadius, T.SoupSplashDamage * StageDef().HPScale, T.SoupSplashImpact, EYJJTeam::Enemy);
	++ShakeRequests;
	++Served;
	BonesInPot = 0.f;
	OverflowTime = 0.f;
	LidAge = 0.f;
	Sounds.Add(SoundPotOpen);
	AddEvent(EYJJTalkTrigger::PotOpen, BrothStage);
	UE_LOG(LogYJJWave, Display, TEXT("[Battle] 냄비: %s, 길 %d 에 국물 병사 %d명 (%.0f초)"), *Broth.Id.ToString(), Lane, Pour.Left, Time);
	return true;
}

void FYJJBattle::Tick(float Dt)
{
	PreStep(Dt);
	Horde.Step(Dt);
	PostStep(Dt);
}

void FYJJBattle::PostStep(float Dt)
{
	if (bGameOver)
	{
		return;
	}
	// 전선 보너스: 영웅 자리 ~ 오른쪽 끝 사이 어디까지 밀었나
	const FYJJTuning& T = YJJData::Tune();
	const float PlayerFront = Horde.FrontX(EYJJTeam::Player);
	const float Pushed = (PlayerFront - T.HeroHomeX) / FMath::Max(FieldWidth * T.PlayerAdvanceShare - T.HeroHomeX, 1.f);
	FrontBonus = 1.f + T.FrontBonusMax * FMath::Clamp(Pushed, 0.f, 1.f);
	Horde.CountLanes(Lanes);
	TickStall();
	TickFlank(Dt);
	TickHeroLane(Dt);

	TickEffects(Dt);
	if (Horde.HitCount > 0)
	{
		Sounds.Add(SoundHit);
	}
	if (Horde.ShotCount > 0)
	{
		Sounds.Add(SoundArrow);
	}
	if (Horde.Deaths.Num() > 0)
	{
		Sounds.Add(SoundDeath);
	}
	Horde.HitCount = Horde.ShotCount = 0;
	CollectRewards();
	TickBoil(Dt);
	TickNecro(Dt);
	if (Horde.Rescued.Num() > 0)
	{
		Sounds.Add(SoundRescue);
	}
	for (const FVector2f& Where : Horde.Rescued)
	{
		AddEffect(EYJJEffectKind::Rescue, Where, YJJData::Tune().RescueEffectTime, YJJData::Tune().RescueEffectSize);
	}
	Horde.Rescued.Reset();
	// 진급: 빛줄기 + 소리, 말풍선 대화가 듣는다
	for (const FYJJPromotion& Promotion : Horde.Promoted)
	{
		const FYJJUnitDef& Def = YJJData::Unit(Promotion.Type);
		AddEffect(EYJJEffectKind::Promote, Promotion.Pos, T.PromoteEffectTime, Def.DrawSize * T.PromoteEffectScale);
		Sounds.Add(SoundPromote);
		AddEvent(EYJJTalkTrigger::Promote, Promotion.Type);
	}
	Horde.Promoted.Reset();
	SlowMoLeft = FMath::Max(SlowMoLeft - Dt, 0.f);
	TickCastles(Dt);
	for (const FYJJSlash& Slash : Horde.Slashes)
	{
		FYJJEffect& Effect = AddEffect(EYJJEffectKind::Slash, Slash.Pos, YJJData::Tune().SlashTime, Slash.Radius);
		Effect.Power = Slash.Dir;
		Effect.Side = Slash.Type;   // 휘두른 유닛 종류 (HUD가 효과 그림·색을 고른다)
	}
	Horde.Slashes.Reset();
	HandleSkillEvents();
	// 난전 불꽃: 근접 타격 자리마다 작은 먹 튀김
	for (const FVector2f& Spark : Horde.HitSparks)
	{
		AddEffect(EYJJEffectKind::Spark, Spark, T.SparkTime, T.SparkSize);
	}
	Horde.HitSparks.Reset();
	Horde.MaxSparks = T.MaxSparksPerStep;
	// 영웅·보스 타격 피해 숫자
	for (const FVector4f& BigHit : Horde.BigHits)
	{
		FYJJEffect& Number = AddEffect(EYJJEffectKind::DamageNumber, FVector2f(BigHit.X, BigHit.Y), T.DamageNumberTime, 0.f, BigHit.Z);
		Number.Side = BigHit.W == static_cast<float>(EYJJTeam::Player) ? 1.f : -1.f;
	}
	Horde.BigHits.Reset();
	Horde.MaxBigHits = T.MaxDamageNumbersPerStep;
	// 두 전선이 맞붙은 자리에 먼지가 피어오른다 (전투 중 느낌)
	ClashTimer -= Dt;
	const float ClashPlayer = Horde.FrontX(EYJJTeam::Player);
	const float ClashEnemy = Horde.FrontX(EYJJTeam::Enemy);
	if (ClashTimer <= 0.f && Horde.Num(EYJJTeam::Player) > 0 && Horde.Num(EYJJTeam::Enemy) > 0 && FMath::Abs(ClashEnemy - ClashPlayer) <= T.ClashGap)
	{
		ClashTimer = T.ClashPuffInterval;
		const FVector2f Where((ClashPlayer + ClashEnemy) * Half + Random.FRandRange(-T.ClashGap, T.ClashGap) * Half, FieldHeight * Random.FRandRange(T.ClashBandMin, T.ClashBandMax));
		AddEffect(EYJJEffectKind::Build, Where, T.BuildEffectTime, T.ClashPuffSize);
	}
	// 영웅 돌격: 걸음 사이에만 무리를 건드린다
	ChargeCooldown = FMath::Max(ChargeCooldown - Dt, 0.f);
	HeroSkillGapLeft = FMath::Max(HeroSkillGapLeft - Dt, 0.f);
	if (bChargeQueued)
	{
		bChargeQueued = false;
		Horde.StartCharge(ChargeTarget, T.HeroChargeTime, T.HeroChargeSpeed, T.HeroChargeDamageScale, T.HeroChargeRadius, T.HeroChargeImpact, T.HeroChargeHitInterval);
	}
	if (HeroRespawnLeft > 0.f && !bGameOver)
	{
		HeroRespawnLeft -= Dt;
		if (HeroRespawnLeft <= 0.f)
		{
			SpawnHero();
			RecomputeHero();
		}
	}
	CheckVictory();
	if (bEnding && !bGameOver)
	{
		EndTimer -= Dt;
		if (EndTimer <= 0.f)
		{
			Finish(true);
		}
	}
}

void FYJJBattle::CheckVictory()
{
	// 돌파: 적 진지가 있는 판은 진지를 다 부수면, 없는 판은 마지막 웨이브가 끝나고 남은 적이 없으면. 별을 매기고 쓰러지는 연출을 조금 보여 준 뒤 결과
	const FYJJTuning& T = YJJData::Tune();
	// 모든 길의 방어선이 무너지고, 마지막 웨이브가 열렸고, 보스·미니 보스가 없으면
	bool bCleared = Level >= NumWaves();
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		bCleared &= !LaneOpen(Lane) && !Lanes[Lane].bBoss;
	}
	if (LineProps.Num() == 0)
	{
		bCleared = Level >= NumWaves() && Horde.Num(EYJJTeam::Enemy) == 0;
	}
	if (!bGameOver && !bEnding && bCleared)
	{
		bEnding = true;
		EndTimer = T.VictoryDelay;
		const float Health = WallHP / FMath::Max(WallMaxHP, KINDA_SMALL_NUMBER);
		Stars = Health >= T.StarThreeHealth ? StarsBest : Health >= T.StarTwoHealth ? StarsGood : StarsMin;
	}
}

void FYJJBattle::HandleSkillEvents()
{
	// 영웅 AI: 걸음 사이에만 무리를 건드린다
	TickHeroAI();
	const FYJJTuning& T = YJJData::Tune();
	for (const FYJJSkillEvent& Event : Horde.SkillEvents)
	{
		const FYJJSkillDef& Skill = YJJData::Skill(Event.Skill);
		const float Side = Event.Team == EYJJTeam::Player ? 1.f : -1.f;
		if (Event.Phase == EYJJSkillPhase::Windup)
		{
			// 쓸어 버릴 자리를 바닥에 미리 보여 준다 (보스 것은 피할 틈)
			FYJJEffect& Warn = AddEffect(EYJJEffectKind::SkillWarn, Event.Pos, FMath::Max(Skill.Windup, T.SkillWarnMinTime), Skill.Radius);
			Warn.Side = Side;
			Warn.Tag = Skill.SlowTime > 0.f ? 1 : 0;
			Sounds.Add(Event.Team == EYJJTeam::Player ? SoundHeroVoice : SoundBossAppear);
			continue;
		}
		FYJJEffect& Blast = AddEffect(EYJJEffectKind::SkillBlast, Event.Pos, T.SkillBlastTime, Skill.Radius);
		Blast.Side = Side;
		Blast.Power = Skill.bUltimate ? 1.f : 0.f;
		// 번개의 그릇과 돌진은 고리 대신 먹으로 터진다
		Blast.Tag = Skill.SlowTime > 0.f || Skill.DashSpeed > 0.f ? 1 : 0;
		Sounds.Add(SoundSmack);
		// 궁극기가 맞는 순간만 아주 잠깐 멈칫 (자주 멈추면 흐름이 끊긴다)
		if (Skill.bUltimate)
		{
			HitStopLeft = T.HitStopTime;
			ShakePower = T.UltimateShake;
		}
		if (Skill.SlowTime > 0.f)
		{
			AddEffect(EYJJEffectKind::Puddle, Event.Pos, Skill.SlowTime, Skill.Radius, Skill.SlowScale);
		}
		if (Skill.SummonUnit != INDEX_NONE)
		{
			SummonAround(Skill, Event.Pos, Event.Team);
		}
		if (!Event.bLast)
		{
			continue;
		}
		++ShakeRequests;
		if (Event.Kills >= T.SkillTextMinKills)
		{
			AddEffect(EYJJEffectKind::SkillText, Event.Pos, T.SkillTextTime, Skill.Radius, static_cast<float>(Event.Kills)).Side = Side;
		}
		if (Skill.bUltimate && Event.Kills >= T.SkillSlowMoKills)
		{
			SlowMoLeft = FMath::Max(SlowMoLeft, T.SkillSlowMoTime);
		}
	}
	Horde.SkillEvents.Reset();
	for (int32 Index = 0; Index < HeroSkillReadyNow.Num(); ++Index)
	{
		HeroSkillReadyNow[Index] = Horde.Hero() != INDEX_NONE ? Horde.SkillReady(Horde.Hero(), HeroDef().Skills[Index]) : -1.f;
	}
}

bool FYJJBattle::DebugCastUltimate()
{
	const int32 Hero = Horde.Hero();
	for (const int32 Skill : HeroDef().Skills)
	{
		if (Hero != INDEX_NONE && YJJData::Skill(Skill).bUltimate)
		{
			Horde.DebugReadySkill(Hero, Skill);
			return Horde.CastSkill(Hero, Skill, 1.f);
		}
	}
	return false;
}

void FYJJBattle::SetWallHP(float HP)
{
	WallMaxHP = WallHP = HP;
	for (int32 Castle = 0; Castle < YJJCastle::Count; ++Castle)
	{
		CastleHP[Castle] = CastleMaxHP();
		CastleFlash[Castle] = 0.f;
	}
}

void FYJJBattle::DebugSpawnAtWall(int32 Unit, int32 Count)
{
	if (!YJJData::Units().IsValidIndex(Unit))
	{
		return;
	}
	const FYJJTuning& T = YJJData::Tune();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		SpawnEnemyAt(Unit, FVector2f(CampEdgeX + T.CampSpawnScatter + Random.FRandRange(0.f, T.CampSpawnScatter), FieldHeight * Random.FRandRange(TestBreachBandMin, TestBreachBandMax)));
	}
	UE_LOG(LogYJJWave, Display, TEXT("[Test] 성벽 앞에 %s %d마리"), *YJJData::Unit(Unit).Id.ToString(), Count);
}

void FYJJBattle::TickHeroAI()
{
	const int32 Hero = Horde.Hero();
	if (bGameOver || Hero == INDEX_NONE || Horde.IsCastingSkill(Hero) || Horde.IsCharging() || HeroSkillGapLeft > 0.f)
	{
		return;
	}
	// 바라보는 쪽 = 적 앞줄 쪽
	const FYJJTuning& T = YJJData::Tune();
	const float EnemyFront = Horde.FrontX(EYJJTeam::Enemy);
	const float Dir = EnemyFront >= 0.f && EnemyFront < Horde.Pos[Hero].X ? -1.f : 1.f;
	// 위기: 적 앞줄이 성벽 가까이 오면 무리 크기 조건을 낮춘다
	const bool bCrisis = EnemyFront >= 0.f && EnemyFront < FieldWidth * T.HeroCrisisShare;
	// 준비된 스킬 중 지금 상황에 맞는 것 (HeroSkillOrder 순서)
	for (const EYJJSkillKind Kind : HeroSkillOrder)
	{
		for (const int32 Skill : HeroDef().Skills)
		{
			const FYJJSkillDef& Def = YJJData::Skill(Skill);
			const int32 Need = bCrisis ? FMath::Max(FMath::RoundToInt(Def.AutoCount * T.HeroCrisisCountScale), 1) : Def.AutoCount;
			// 내달리는 스킬은 늘 적 진영 쪽으로: 뒤에 남은 적을 보고 성으로 되돌아가지 않는다 (지나친 진지를 부수러 갈 때만 뒤로)
			const bool bBack = LeftBehind != INDEX_NONE && LineProps[LeftBehind].Pos.X < Horde.Pos[Hero].X;
			const float Aim = Def.DashSpeed > 0.f ? (bBack ? -1.f : 1.f) : Dir;
			if (Def.Kind == Kind && Horde.SkillReady(Hero, Skill) >= 1.f && HeroSkillFits(Def, Aim, Need) && Horde.CastSkill(Hero, Skill, Aim))
			{
				UE_LOG(LogYJJWave, Display, TEXT("[Hero] 스킬 %s (%.0f초)"), *Def.Id.ToString(), Time);
				HeroSkillGapLeft = T.HeroSkillGap;
				return;
			}
		}
	}
	// 돌격: 적 앞줄이 가까우면 그쪽으로 내달린다
	if (EnemyFront > 0.f && ChargeCooldown <= 0.f && FMath::Abs(EnemyFront - Horde.Pos[Hero].X) < T.HeroChargeRange && HeroCharge(FVector2f(EnemyFront + Dir * T.HeroChargeRange, Horde.Pos[Hero].Y)))
	{
		HeroSkillGapLeft = T.HeroSkillGap;
	}
}

bool FYJJBattle::HeroSkillFits(const FYJJSkillDef& Skill, float Dir, int32 Need) const
{
	const FVector2f Hero = HeroPos();
	const FVector2f Ahead = Hero + FVector2f(Dir * Skill.Radius * Skill.Reach, 0.f);
	if (Skill.DashSpeed > 0.f)
	{
		// 내달리는 스킬: 발밑이 아니라 지나갈 길을 덮는 원 안의 적을 센다
		const float HalfPath = Skill.DashSpeed * Skill.Hits * Skill.HitInterval * Half;
		return Horde.CountNear(Hero + FVector2f(Dir * HalfPath, 0.f), HalfPath, EYJJTeam::Enemy, Need) >= Need;
	}
	switch (Skill.Kind)
	{
	case EYJJSkillKind::Summon:
	{
		const float Sense = Skill.Radius * YJJData::Tune().HeroSummonSense;
		const int32 Enemies = Horde.CountNear(Hero, Sense, EYJJTeam::Enemy, MAX_int32);
		const int32 Allies = Horde.CountNear(Hero, Sense, EYJJTeam::Player, MAX_int32);
		return Enemies - Allies >= Need;
	}
	case EYJJSkillKind::Front:
		return Horde.AnyStrongNear(Ahead, Skill.Radius, EYJJTeam::Enemy) || Horde.CountNear(Ahead, Skill.Radius, EYJJTeam::Enemy, Need) >= Need;
	case EYJJSkillKind::Ranged:
		return Horde.CountNear(Ahead, Skill.Radius, EYJJTeam::Enemy, Need) >= Need;
	default:
		return Horde.CountNear(Hero, Skill.Radius, EYJJTeam::Enemy, Need) >= Need;
	}
}

const FYJJSkillDef* FYJJBattle::HeroSkillDef(int32 Index) const
{
	return HeroDef().Skills.IsValidIndex(Index) ? &YJJData::Skill(HeroDef().Skills[Index]) : nullptr;
}

float FYJJBattle::HeroHP() const
{
	return Horde.Hero() != INDEX_NONE ? Horde.HP[Horde.Hero()] : 0.f;
}

float FYJJBattle::HeroMaxHP() const
{
	return Horde.Hero() != INDEX_NONE ? Horde.MaxHP[Horde.Hero()] : 0.f;
}

void FYJJBattle::SummonAround(const FYJJSkillDef& Skill, const FVector2f& Center, EYJJTeam InTeam)
{
	// 그 유닛을 내는 병영의 Lv1 능력치 (특성·카드 보너스 포함)로 둘레에 튀어나온다
	const FYJJTuning& T = YJJData::Tune();
	const int32 Building = YJJData::Buildings().IndexOfByPredicate([&Skill](const FYJJBuildingDef& Def) { return Def.Unit == Skill.SummonUnit; });
	const FYJJSpawnStats Stats = Building != INDEX_NONE ? PlayerStats(Building, 1) : FYJJSpawnStats();
	for (int32 Index = 0; Index < Skill.SummonCount; ++Index)
	{
		const float Angle = Random.FRand() * UE_TWO_PI;
		const float Dist = Skill.Radius * T.SkillSummonSpread * FMath::Sqrt(Random.FRand());
		const FVector2f Where = Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Dist;
		if (InTeam == EYJJTeam::Enemy)
		{
			if (SpawnEnemyAt(Skill.SummonUnit, Where) != INDEX_NONE)
			{
				AddEffect(EYJJEffectKind::Build, Where, T.BuildEffectTime, T.SkillSummonPuff);
			}
		}
		else if (const int32 Slot = Horde.Spawn(Skill.SummonUnit, EYJJTeam::Player, Where, Stats); Slot != INDEX_NONE)
		{
			Horde.SetLook(Slot, Skill.SummonLook);
			++Spawned[static_cast<int32>(EYJJTeam::Player)];
			AddEffect(EYJJEffectKind::Build, Where, T.BuildEffectTime, T.SkillSummonPuff);
		}
	}
}

bool FYJJBattle::HeroCharge(const FVector2f& Toward)
{
	if (bGameOver || ChargeCooldown > 0.f || Horde.Hero() == INDEX_NONE)
	{
		return false;
	}
	const FYJJTuning& T = YJJData::Tune();
	ChargeCooldown = T.HeroChargeCooldown;
	ChargeTarget = Toward;
	bChargeQueued = true;
	// 영웅 필살기: 화면이 한 번 흔들린다
	++ShakeRequests;
	Sounds.Add(SoundSmack);
	return true;
}

float FYJJBattle::ChargeReady() const
{
	const float Cooldown = YJJData::Tune().HeroChargeCooldown;
	return Cooldown > 0.f ? 1.f - ChargeCooldown / Cooldown : 1.f;
}

float FYJJBattle::TimeScale() const
{
	const FYJJTuning& T = YJJData::Tune();
	const float Scale = HitStopLeft > 0.f ? T.HitStopScale : (SlowMoLeft > 0.f ? T.BossSlowMo : 1.f);
	// 양념을 고르는 동안은 전장이 느리게 흐른다 (멈추지는 않는다)
	return bCardPending ? FMath::Min(Scale, T.RefitSlowMo) : Scale;
}

void FYJJBattle::TickRealTime(float RealDeltaSeconds)
{
	HitStopLeft = FMath::Max(HitStopLeft - RealDeltaSeconds, 0.f);
	// 정비 시간은 실제 초로 센다 (느린 화면이라도 9초면 끝). 고르지 않고 넘기면 가장 좋은 등급을 저절로 고르고,
	// 그 카드를 잠깐 보여 준 뒤 넣는다 (같은 등급이면 왼쪽 것)
	if (bCardPending && AutoPickChoice != INDEX_NONE)
	{
		AutoPickLeft -= RealDeltaSeconds;
		if (AutoPickLeft <= 0.f)
		{
			UE_LOG(LogYJJWave, Display, TEXT("[Battle] %s"), bPlayerPicked ? TEXT("고른 양념을 넣는다") : TEXT("정비 시간 끝: 양념을 저절로 골랐다"));
			PickCard(AutoPickChoice);
		}
	}
	else if (bCardPending)
	{
		CardTimeLeft -= RealDeltaSeconds;
		if (CardTimeLeft <= 0.f)
		{
			CardTimeLeft = 0.f;
			int32 Best = 0;
			for (int32 Index = 1; Index < CardOffer.Num(); ++Index)
			{
				const int32 Grade = CardOfferGrades.IsValidIndex(Index) ? CardOfferGrades[Index] : 0;
				const int32 BestGrade = CardOfferGrades.IsValidIndex(Best) ? CardOfferGrades[Best] : 0;
				Best = Grade > BestGrade ? Index : Best;
			}
			AutoPickChoice = CardOffer.IsValidIndex(Best) ? Best : INDEX_NONE;
			AutoPickLeft = YJJData::Tune().CardAutoPickHold;
			if (AutoPickChoice == INDEX_NONE)
			{
				bCardPending = false;
			}
			else
			{
				Sounds.Add(SoundCardPick);
			}
		}
	}
}

void FYJJBattle::ChooseCard(int32 Choice)
{
	// 직접 고른 것도 자동 선택처럼 그 카드를 잠깐 빛내 보여 준 뒤 넣는다 (그동안 다른 카드는 못 고른다)
	if (!bCardPending || AutoPickChoice != INDEX_NONE || !CardOffer.IsValidIndex(Choice))
	{
		return;
	}
	AutoPickChoice = Choice;
	AutoPickLeft = YJJData::Tune().CardPlayerPickHold;
	bPlayerPicked = true;
	Sounds.Add(SoundCardPick);
}

void FYJJBattle::ApplyMeta(const FYJJProgress& Progress)
{
	// 진지 칸: 여는 순서대로 앞의 몇 칸만
	const TArray<int32> Order = YJJMeta::PlotOrder();
	const int32 Open = YJJMeta::OpenPlotCount(Progress);
	for (int32 Rank = 0; Rank < Order.Num(); ++Rank)
	{
		if (Plots.IsValidIndex(Order[Rank]))
		{
			Plots[Order[Rank]].bLocked = Rank >= Open;
		}
	}
	Loadout = YJJMeta::LoadoutIndices(Progress);
	CardPool.Reset();
	for (int32 Card = 0; Card < YJJData::Cards().Num(); ++Card)
	{
		if (YJJMeta::IsCardOpen(Progress, Card))
		{
			CardPool.Add(Card);
		}
	}
	FreeBuildsLeft = FMath::RoundToInt(YJJMeta::LootTotal(Progress, EYJJLootKind::FreeBuild));
	SynergyScale = 1.f + YJJMeta::LootTotal(Progress, EYJJLootKind::Synergy);
	UE_LOG(LogYJJWave, Display, TEXT("[Meta] 진지 칸 %d/%d, 출전 병영 %d, 양념 %d, 공짜 %d, 곰탕 %d, 오늘의 적 %s, 뼈 육수 %.0f"),
		Open, Order.Num(), Loadout.Num(), CardPool.Num(), FreeBuildsLeft, Heat,
		YJJData::Modifiers().IsValidIndex(Modifier) ? *YJJData::Modifiers()[Modifier].Id.ToString() : TEXT("-"), Progress.StockBones);
}

float FYJJBattle::BoilScale(float FYJJBoilStage::* Field) const
{
	const TConstArrayView<FYJJBoilStage> Stages = YJJData::Boil();
	return Stages.IsValidIndex(BoilStage) ? Stages[BoilStage].*Field : 1.f;
}

void FYJJBattle::TickBoil(float Dt)
{
	const TConstArrayView<FYJJBoilStage> Stages = YJJData::Boil();
	if (Stages.Num() == 0 || Dt <= 0.f)
	{
		return;
	}
	const FYJJTuning& T = YJJData::Tune();
	const int32 NewKills = FMath::Max(Kills - BoilKillsSeen, 0);
	BoilKillsSeen = Kills;
	// 처치 속도는 길게 고른다: 늘 많이 잡는 후반에도 평소보다 몰아칠 때만 끓어오르게
	KillRateAvg += (NewKills / Dt - KillRateAvg) * FMath::Min(Dt / FMath::Max(T.BoilRateTau, KINDA_SMALL_NUMBER), 1.f);
	const int32 PrevStage = BoilStage;
	if (FeverLeft > 0.f)
	{
		FeverLeft -= Dt;
		if (FeverLeft <= 0.f)
		{
			FeverLeft = 0.f;
			Boil = T.BoilAfterFever;
		}
	}
	else
	{
		const float PerKill = T.BoilPerKill * T.BoilRefRate / FMath::Max(T.BoilRefRate, KillRateAvg);
		Boil = FMath::Clamp(Boil + NewKills * PerKill - Stages[BoilStage].Decay * Dt, 0.f, T.BoilMax);
		if (Boil >= T.BoilMax)
		{
			FeverLeft = T.FeverTime;
			Sounds.Add(SoundRally);
		}
	}
	// 단계: Fever 중이면 마지막 줄, 아니면 Threshold 를 넘은 가장 높은 줄 (Fever 줄 빼고).
	// 내려갈 때는 지금 단계 Threshold 보다 BoilDropMargin 더 식어야 (문턱에서 이름이 깜빡이지 않게)
	const int32 Fever = Stages.Num() - 1;
	if (FeverLeft > 0.f)
	{
		BoilStage = Fever;
	}
	else
	{
		int32 Reached = 0;
		for (int32 Index = 1; Index < Fever; ++Index)
		{
			if (Boil >= Stages[Index].Threshold)
			{
				Reached = Index;
			}
		}
		const bool bHold = PrevStage < Fever && Reached < PrevStage && Boil >= Stages[PrevStage].Threshold - T.BoilDropMargin;
		BoilStage = bHold ? PrevStage : Reached;
	}
	if (BoilStage > PrevStage)
	{
		Sounds.Add(BoilStage == Fever ? SoundFever : SoundBoilUp);
		UE_LOG(LogYJJWave, Display, TEXT("[Boil] %s (%.0f초, 끓기 %.0f, 처치 속도 %.1f/초)"), *Stages[BoilStage].Id.ToString(), Time, Boil, KillRateAvg);
	}
}

float FYJJBattle::StockBonesOut() const
{
	if (bVictory || YJJData::Broth().Num() == 0)
	{
		return 0.f;
	}
	return FMath::Min(BonesGathered * YJJData::Tune().BoneStockRatio, YJJData::Broth().Last().Bones);
}

float FYJJBattle::ModifierScale(EYJJModifierKind Kind) const
{
	return YJJData::Modifiers().IsValidIndex(Modifier) && YJJData::Modifiers()[Modifier].Kind == Kind ? 1.f + YJJData::Modifiers()[Modifier].Value : 1.f;
}

void FYJJBattle::AddBones(float Amount)
{
	if (Amount <= 0.f || YJJData::Broth().Num() == 0)
	{
		return;
	}
	BonesGathered += Amount;
	BonesInPot = FMath::Min(BonesInPot + Amount, YJJData::Broth().Last().Bones);
}

void FYJJBattle::Finish(bool bWon)
{
	bGameOver = true;
	bVictory = bWon;
	NoteAliveAces();
	Sounds.Add(bWon ? SoundVictory : SoundDefeat);
	// 회귀 검사(Tools/Check/regress.ps1)가 이 줄의 성벽 남은 비율로 난이도가 목표 안인지 본다
	UE_LOG(LogYJJWave, Display, TEXT("[Battle] 스테이지 %d %s: 웨이브 %d/%d, 처치 %d, 시간 %.0f초, 영혼 +%.0f, 성벽 %.3f"),
		Stage + 1, bWon ? TEXT("돌파") : TEXT("패배 (성 둘 다 무너짐)"), Level, NumWaves(), Kills, Time, SoulsEarned, WallMaxHP > 0.f ? WallHP / WallMaxHP : 0.f);
}

void FYJJBattle::RollAce(int32 Slot)
{
	const FYJJTuning& T = YJJData::Tune();
	const FYJJUnitDef& Def = YJJData::Unit(Horde.Type[Slot]);
	if (Def.bHero || Def.bBoss || Def.bCamp || T.AceNameCount <= 0 || Random.FRand() >= FMath::Max(T.AceChance, TestAceChance))
	{
		return;
	}
	const int32 Tag = 1 + Random.RandRange(0, FMath::Min(T.AceNameCount, static_cast<int32>(MAX_uint8) - 1) - 1);
	Horde.MakeAce(Slot, static_cast<uint8>(Tag), T.AceStatScale);
	++AcesSpawned;
	AddEffect(EYJJEffectKind::Promote, Horde.Pos[Slot], T.PromoteEffectTime, Def.DrawSize * T.PromoteEffectScale);
	Sounds.Add(SoundAce);
}

void FYJJBattle::NoteAce(int32 Tag, int32 Type, int32 LifeKills)
{
	if (LifeKills > BestAceKills || BestAceTag == 0)
	{
		BestAceTag = Tag;
		BestAceType = Type;
		BestAceKills = LifeKills;
	}
}

void FYJJBattle::NoteAliveAces()
{
	for (int32 Slot = 0; Slot < Horde.HighWater(); ++Slot)
	{
		if (Horde.Alive[Slot] && Horde.AceTag[Slot] != 0)
		{
			NoteAce(Horde.AceTag[Slot], Horde.Type[Slot], Horde.LifeKills[Slot]);
		}
	}
}

void FYJJBattle::SpawnHero()
{
	const FYJJTuning& T = YJJData::Tune();
	const int32 HeroUnit = HeroDef().Unit;
	if (HeroUnit == INDEX_NONE)
	{
		return;
	}
	FYJJSpawnStats Stats;
	Stats.HP = 1.f + Bonus(EYJJStat::HeroHP, INDEX_NONE);
	const FVector2f Home(T.HeroHomeX, FieldHeight * Half);
	const int32 Slot = Horde.Spawn(HeroUnit, EYJJTeam::Player, Home, Stats);
	Horde.SetHero(Slot, Home, T.HeroLeash, T.HeroArrive);
	Horde.SetSkills(Slot, HeroDef().Skills);
}

void FYJJBattle::RecomputeHero()
{
	const int32 HeroUnit = HeroDef().Unit;
	if (HeroUnit != INDEX_NONE)
	{
		Horde.SetMaxHP(Horde.Hero(), YJJData::Unit(HeroUnit).HP * (1.f + Bonus(EYJJStat::HeroHP, INDEX_NONE)));
	}
}

void FYJJBattle::StartLevel(int32 NewLevel)
{
	Level = NewLevel;
	LevelTime = 0.f;
	if (NumWaves() == 0)
	{
		return;
	}
	// 웨이브 시작: 길마다 무리가 한꺼번에 쏟아진다
	const FYJJWaveLevel& Wave = StageDef().Waves[Level - 1];
	for (const FYJJWaveSpawn& Spawn : Wave.Spawns)
	{
		for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
		{
			if (Spawn.Lane != INDEX_NONE && Spawn.Lane != Lane)
			{
				continue;
			}
			for (int32 Index = 0; Index < Spawn.Burst; ++Index)
			{
				SpawnEnemy(Spawn.Unit, Lane);
			}
		}
	}
	// 미니 보스: 몇 웨이브마다 하나
	if (StageDef().MiniBoss != INDEX_NONE && StageDef().MiniBossEvery > 0 && Level % StageDef().MiniBossEvery == 0)
	{
		SpawnEnemy(StageDef().MiniBoss, OpenLaneNear(Random.RandRange(0, YJJLane::Count - 1)));
	}
	AddEvent(EYJJTalkTrigger::WaveStart);
	UE_LOG(LogYJJWave, Display, TEXT("[Battle] 스테이지 %d 웨이브 %d/%d 시작 (아군 %d, 적 %d, 금화 %.0f)"), Stage + 1, Level, NumWaves(), Horde.Num(EYJJTeam::Player), Horde.Num(EYJJTeam::Enemy), Gold.Get());
}

const FYJJStageDef& FYJJBattle::StageDef() const
{
	return YJJData::Stages()[Stage];
}

int32 FYJJBattle::NumWaves() const
{
	return YJJData::Stages().IsValidIndex(Stage) ? StageDef().Waves.Num() : 0;
}

bool FYJJBattle::LaneOpen(int32 Lane) const
{
	return LaneBroken[Lane] < LaneLayers[Lane];
}

float FYJJBattle::WaveDuration() const
{
	return Level >= 1 && Level < NumWaves() ? StageDef().Waves[Level - 1].Duration : 0.f;
}

bool FYJJBattle::CanCallWave() const
{
	return !bGameOver && !bEnding && Level >= 1 && Level < NumWaves() && LevelTime >= YJJData::Tune().WaveCallAfter;
}

void FYJJBattle::CallWave()
{
	if (!CanCallWave())
	{
		return;
	}
	const float Left = FMath::Max(WaveDuration() - LevelTime, 0.f);
	const float Reward = FMath::RoundToFloat(Left * YJJData::Tune().WaveCallGold);
	Gold += Reward;
	UE_LOG(LogYJJWave, Display, TEXT("[Battle] 웨이브 일찍 부름: %.0f초 남기고 금화 %.0f"), Left, Reward);
	StartLevel(Level + 1);
}

int32 FYJJBattle::OpenLaneNear(int32 Lane) const
{
	for (int32 Step = 0; Step < YJJLane::Count; ++Step)
	{
		for (const int32 Side : { -1, 1 })
		{
			const int32 Other = Lane + Side * Step;
			if (Other >= 0 && Other < YJJLane::Count && LaneOpen(Other))
			{
				return Other;
			}
		}
	}
	return Lane;
}

float FYJJBattle::StallScale() const
{
	return 1.f + YJJData::Tune().StallBoost * StallLevel;
}

float FYJJBattle::EnemyHPScale() const
{
	const FYJJTuning& T = YJJData::Tune();
	return FMath::Pow(T.LevelHPGrowth, static_cast<float>(Level - 1)) * StageDef().HPScale * HeatScale(T.HeatEnemyHP) * ModifierScale(EYJJModifierKind::EnemyHP) * StallScale();
}

void FYJJBattle::SetupLines()
{
	// 진지 표의 소품을 세우고, 길마다 x 순서로 겹을 매긴다 (가까운 x 는 한 겹)
	const FYJJTuning& T = YJJData::Tune();
	LineProps.Reset();
	LeftBehind = INDEX_NONE;
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		LaneLayers[Lane] = 0;
		LaneBroken[Lane] = 0;
		FlankCooldowns[Lane] = 0.f;
	}
	TotalBroken = 0;
	LastBreakTime = 0.f;
	StallLevel = 0;
	CounterLeft = 0.f;
	FlankTimer = 0.f;
	HeroLaneTimer = 0.f;
	HeroLane = YJJLane::Count / 2;
	for (const FYJJCampSpot& Camp : StageDef().Camps)
	{
		const FVector2f At(Camp.Pos.X * FieldWidth, Camp.Pos.Y * FieldHeight);
		if (Camp.Unit != INDEX_NONE && SpawnEnemyAt(Camp.Unit, At, Camp.HPScale) != INDEX_NONE)
		{
			FYJJLineProp& Prop = LineProps.AddDefaulted_GetRef();
			Prop.Pos = At;
			Prop.Lane = Horde.LaneOf(At.Y);
		}
	}
	LineProps.Sort([](const FYJJLineProp& A, const FYJJLineProp& B) { return A.Lane != B.Lane ? A.Lane < B.Lane : A.Pos.X < B.Pos.X; });
	for (int32 Index = 0; Index < LineProps.Num(); ++Index)
	{
		FYJJLineProp& Prop = LineProps[Index];
		const bool bSameLayer = Index > 0 && LineProps[Index - 1].Lane == Prop.Lane && Prop.Pos.X - LineProps[Index - 1].Pos.X < FieldWidth * T.LineLayerMerge;
		Prop.Layer = bSameLayer ? LineProps[Index - 1].Layer : LaneLayers[Prop.Lane]++;
	}
	if (LineProps.Num() > 0)
	{
		// 방어선이 있으면 아군은 멈추지 않고 끝까지 밀고 간다
		Horde.SetPlayerAdvanceX(FieldWidth);
	}
	Horde.CountLanes(Lanes);
}

void FYJJBattle::PropDown(const FVector2f& Where)
{
	const FYJJTuning& T = YJJData::Tune();
	int32 Nearest = INDEX_NONE;
	for (int32 Index = 0; Index < LineProps.Num(); ++Index)
	{
		if (!LineProps[Index].bDown && (Nearest == INDEX_NONE || FVector2f::DistSquared(LineProps[Index].Pos, Where) < FVector2f::DistSquared(LineProps[Nearest].Pos, Where)))
		{
			Nearest = Index;
		}
	}
	if (Nearest == INDEX_NONE)
	{
		return;
	}
	FYJJLineProp& Prop = LineProps[Nearest];
	Prop.bDown = true;
	// 와르르: 먼지·흔들림·무너지는 소리
	AddEffect(EYJJEffectKind::Build, Prop.Pos, T.BuildEffectTime * T.BossBlastTimeScale, T.PlotSize * T.BossBlastScale);
	Sounds.Add(SoundWallBreak);
	++ShakeRequests;
	const int32 Lane = Prop.Lane;
	const int32 Layer = Prop.Layer;
	if (LineProps.ContainsByPredicate([Lane, Layer](const FYJJLineProp& Other) { return Other.Lane == Lane && Other.Layer == Layer && !Other.bDown; }))
	{
		return;
	}
	// 한 겹이 다 무너졌다: 금화가 튀고, 적은 다음 겹 뒤로 물러나 다시 모인다
	++LaneBroken[Lane];
	++TotalBroken;
	LastBreakTime = Time;
	StallLevel = 0;
	Gold += T.LineBreakGold * (Layer + 1);
	AddEvent(EYJJTalkTrigger::LineBroken, Lane);
	// 진지를 깬 보상: 마지막 겹이 아니면 그 자리에서 양념을 줍는다
	if (Layer + 1 < LaneLayers[Lane])
	{
		if (bCardPending)
		{
			++CardsQueued;
		}
		else
		{
			OfferCards();
		}
	}
	UE_LOG(LogYJJWave, Display, TEXT("[Battle] 방어선 무너짐: 길 %d %d겹 (모두 %d겹, %.0f초)"), Lane, Layer + 1, TotalBroken, Time);
	if (!LaneOpen(Lane))
	{
		// 이 길은 뚫렸다: 이 길 병사는 가까운 열린 길을 도우러 간다
		int32 OpenCount = 0;
		for (int32 Other = 0; Other < YJJLane::Count; ++Other)
		{
			OpenCount += LaneOpen(Other) ? 1 : 0;
		}
		AddEvent(EYJJTalkTrigger::CampDown, OpenCount);
		const int32 Help = OpenLaneNear(Lane);
		if (Help != Lane)
		{
			Horde.MoveLane(EYJJTeam::Player, Lane, Help, 1.f, FieldWidth);
		}
	}
	// 반격: 한동안 물결 압박이 세진다
	if (NumWaves() > 0)
	{
		CounterLeft = FMath::Max(CounterLeft, StageDef().Waves[Level - 1].Counter);
	}
}

void FYJJBattle::TickLeftBehind()
{
	// 맨 앞에 남은 진지를 아군 전선이 한참 지나쳤으면 그것부터 부순다
	if (LeftBehind != INDEX_NONE && !LineProps[LeftBehind].bDown)
	{
		return;
	}
	LeftBehind = INDEX_NONE;
	float Front = 0.f;
	for (const FYJJLaneStats& Lane : Lanes)
	{
		Front = FMath::Max(Front, Lane.AllyFront);
	}
	float Nearest = Front - YJJData::Tune().LeftBehindGap;
	for (int32 Index = 0; Index < LineProps.Num(); ++Index)
	{
		if (!LineProps[Index].bDown && LineProps[Index].Pos.X < Nearest)
		{
			Nearest = LineProps[Index].Pos.X;
			LeftBehind = Index;
		}
	}
	Horde.SetLeftBehind(LeftBehind != INDEX_NONE ? LineProps[LeftBehind].Pos : FVector2f(-1.f, 0.f));
}

void FYJJBattle::TickStall()
{
	// 오래 못 깨면 적이 독해진다 (방어선이 남아 있을 때만, 깨면 풀린다)
	const FYJJTuning& T = YJJData::Tune();
	bool bAnyOpen = false;
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		bAnyOpen |= LaneOpen(Lane);
	}
	if (!bAnyOpen || bEnding)
	{
		return;
	}
	const float Over = Time - LastBreakTime - T.StallTime;
	const int32 NewLevel = Over > 0.f ? FMath::FloorToInt(Over / FMath::Max(T.StallStep, KINDA_SMALL_NUMBER)) + 1 : 0;
	if (NewLevel > StallLevel)
	{
		StallLevel = NewLevel;
		AddEvent(EYJJTalkTrigger::Stall, StallLevel);
		Sounds.Add(SoundBossAppear);
		++ShakeRequests;
		UE_LOG(LogYJJWave, Display, TEXT("[Battle] 늘어짐 %d단계 (%.0f초)"), StallLevel, Time);
	}
}

void FYJJBattle::TickCastles(float Dt)
{
	const FYJJTuning& T = YJJData::Tune();
	for (int32 Castle = 0; Castle < YJJCastle::Count; ++Castle)
	{
		CastleFlash[Castle] = FMath::Max(CastleFlash[Castle] - Dt, 0.f);
		const float Taken = Horde.CastleDamage[Castle];
		Horde.CastleDamage[Castle] = 0.f;
		if (Taken <= 0.f || CastleHP[Castle] <= 0.f || bGameOver || bEnding)
		{
			continue;
		}
		CastleHP[Castle] = FMath::Max(CastleHP[Castle] - Taken, 0.f);
		CastleFlash[Castle] = T.WallFlashTime;
		WallHP = 0.f;
		int32 Standing = 0;
		for (const float HP : CastleHP)
		{
			WallHP += HP;
			Standing += HP > 0.f ? 1 : 0;
		}
		if (CastleHP[Castle] > 0.f)
		{
			continue;
		}
		// 와르르: 성 너비를 따라 먼지, 흔들림. 적은 남은 성으로 몰려간다
		Horde.CastleUp[Castle] = false;
		const FVector2f At = Horde.CastlePos(Castle);
		for (int32 Index = 0; Index < T.WallBreakPuffs; ++Index)
		{
			const float Side = (Index + Half) / T.WallBreakPuffs * Twice - 1.f;
			AddEffect(EYJJEffectKind::Build, At + FVector2f(Side * T.CastleHalfW, T.CastleHalfH * Half), T.BuildEffectTime * T.BossBlastTimeScale, T.PlotSize * T.BossBlastScale);
		}
		Sounds.Add(SoundWallBreak);
		++ShakeRequests;
		UE_LOG(LogYJJWave, Display, TEXT("[Battle] 성 %d 무너짐 (%.0f초), 남은 성 %d"), Castle + 1, Time, Standing);
		if (Standing == 0)
		{
			Finish(false);
		}
		else
		{
			AddEvent(EYJJTalkTrigger::CastleDown, Standing);
		}
	}
}

void FYJJBattle::TickFlank(float Dt)
{
	// 한 길이 밀려 적 앞줄이 옆 길 아군 앞줄보다 성벽 쪽으로 들어오면, 그 적 일부가 옆 길 옆구리로 꺾여 든다
	const FYJJTuning& T = YJJData::Tune();
	for (float& Cooldown : FlankCooldowns)
	{
		Cooldown = FMath::Max(Cooldown - Dt, 0.f);
	}
	FlankTimer -= Dt;
	if (FlankTimer > 0.f)
	{
		return;
	}
	FlankTimer = T.FlankCheck;
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		const FYJJLaneStats& Mine = Lanes[Lane];
		// 이 길이 성벽 가까이까지 무너졌을 때만 (전선이 들쭉날쭉한 것만으로는 안 터진다)
		if (FlankCooldowns[Lane] > 0.f || Mine.Enemies == 0 || Mine.EnemyFront < 0.f || Mine.EnemyFront > CampEdgeX + FieldWidth * T.FlankWallShare)
		{
			continue;
		}
		for (const int32 Side : { -1, 1 })
		{
			const int32 Other = Lane + Side;
			if (Other < 0 || Other >= YJJLane::Count || Lanes[Other].AllyFront < 0.f || Mine.EnemyFront > Lanes[Other].AllyFront - T.FlankGap)
			{
				continue;
			}
			if (Horde.MoveLane(EYJJTeam::Enemy, Lane, Other, T.FlankShare, Lanes[Other].AllyFront) > 0)
			{
				FlankCooldowns[Lane] = T.FlankCooldown;
				AddEvent(EYJJTalkTrigger::Flank, Lane);
				UE_LOG(LogYJJWave, Display, TEXT("[Battle] 옆구리: 길 %d 적이 길 %d 로 (%.0f초)"), Lane, Other, Time);
				break;
			}
		}
	}
}

void FYJJBattle::TickHeroLane(float Dt)
{
	// 영웅 AI: 보스·미니 보스 > 엘리트 > 가장 밀린 길을 지킨다
	HeroLaneTimer -= Dt;
	if (HeroLaneTimer > 0.f)
	{
		return;
	}
	HeroLaneTimer = YJJData::Tune().HeroLaneTime;
	int32 Best = HeroLane;
	float BestScore = -MAX_flt;
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		const FYJJLaneStats& Stats = Lanes[Lane];
		if (Stats.Enemies == 0)
		{
			continue;
		}
		const float Danger = FieldWidth - (Stats.EnemyFront < 0.f ? FieldWidth : Stats.EnemyFront);
		const float Score = (Stats.bBoss ? HeroBossWeight : 0.f) + (Stats.bElite ? HeroEliteWeight : 0.f) + Danger;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Lane;
		}
	}
	HeroLane = Best;
}

void FYJJBattle::SpawnEnemy(int32 Unit, int32 Lane)
{
	// 길의 살아 있는 맨 앞 겹 바로 뒤가 집결점 (겹이 무너지면 뒤로 물러난다). 길이 비었으면 가까운 열린 길
	const FYJJTuning& T = YJJData::Tune();
	Lane = LaneOpen(Lane) ? Lane : OpenLaneNear(Lane);
	// 스테이지 상한: 보통 적이 꽉 차면 더 안 나온다 (엘리트·보스는 나온다)
	const int32 Cap = StageDef().EnemyCap;
	if (Cap > 0 && YJJData::Unit(Unit).Rank == EYJJRank::Normal && Horde.Num(EYJJTeam::Enemy) >= Cap)
	{
		return;
	}
	float FrontX = FieldWidth - T.EnemySpawnInset;
	for (const FYJJLineProp& Prop : LineProps)
	{
		if (Prop.Lane == Lane && !Prop.bDown)
		{
			FrontX = FMath::Min(FrontX, Prop.Pos.X + T.LineSpawnBehind);
		}
	}
	const float Band = FieldHeight / YJJLane::Count * T.LaneSpawnBand * Half;
	const FVector2f Pos(FrontX + Random.FRand() * T.CampSpawnScatter, Horde.LaneCenter(Lane) + Random.FRandRange(-Band, Band));
	SpawnEnemyAt(Unit, Pos);
}

int32 FYJJBattle::SpawnEnemyAt(int32 Unit, const FVector2f& Pos, float HPScale)
{
	const FYJJTuning& T = YJJData::Tune();
	if (Horde.Num(EYJJTeam::Enemy) >= T.MaxUnitsPerTeam)
	{
		return INDEX_NONE;
	}
	FYJJSpawnStats Stats;
	Stats.HP = EnemyHPScale() * HPScale;
	Stats.Damage = FMath::Pow(T.LevelDamageGrowth, static_cast<float>(Level - 1)) * ModifierScale(EYJJModifierKind::EnemyDamage);
	Stats.MoveSpeed = ModifierScale(EYJJModifierKind::EnemySpeed);
	const int32 Slot = Horde.Spawn(Unit, EYJJTeam::Enemy, Pos, Stats);
	if (Slot == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	++Spawned[static_cast<int32>(EYJJTeam::Enemy)];
	Sounds.Add(YJJData::Unit(Unit).VoiceKey);
	// 엘리트·미니 보스: 뿔피리·땅울림 (글자 없이), 미니 보스는 배너
	const EYJJRank Rank = YJJData::Unit(Unit).Rank;
	if (Rank == EYJJRank::Elite || Rank == EYJJRank::MiniBoss)
	{
		AddEffect(EYJJEffectKind::Build, Pos, T.BuildEffectTime, YJJData::Unit(Unit).DrawSize * BossEffectRadiusScale);
		Sounds.Add(SoundBossAppear);
		++ShakeRequests;
		if (Rank == EYJJRank::MiniBoss)
		{
			AddEvent(EYJJTalkTrigger::MiniBossAppear, Unit);
		}
	}
	if (YJJData::Unit(Unit).bBoss)
	{
		AddEffect(EYJJEffectKind::Build, Pos, T.BuildEffectTime, YJJData::Unit(Unit).DrawSize * BossEffectRadiusScale);
		Sounds.Add(SoundBossAppear);
		++ShakeRequests;
		AddEvent(EYJJTalkTrigger::BossAppear, Unit);
		UE_LOG(LogYJJWave, Display, TEXT("[Battle] 보스 등장: %s (웨이브 %d)"), *YJJData::Unit(Unit).Id.ToString(), Level);
	}
	return Slot;
}

void FYJJBattle::TickNecro(float Dt)
{
	const FYJJTuning& T = YJJData::Tune();
	NecroTimer += Dt;
	if (NecroTimer < T.NecroRaiseInterval || Corpses.Num() == 0)
	{
		return;
	}
	NecroTimer = 0.f;
	const float RadiusSq = T.NecroRaiseRadius * T.NecroRaiseRadius;
	for (int32 Slot = 0; Slot < Horde.HighWater(); ++Slot)
	{
		if (!Horde.Alive[Slot] || Horde.Team[Slot] != static_cast<uint8>(EYJJTeam::Enemy))
		{
			continue;
		}
		const int32 Raise = YJJData::Unit(Horde.Type[Slot]).RaiseUnit;
		if (Raise == INDEX_NONE)
		{
			continue;
		}
		// 가까운 시체 몇 구를 일으킨다 (일으킨 시체는 목록에서 뺀다)
		int32 Raised = 0;
		for (int32 Index = Corpses.Num() - 1; Index >= 0 && Raised < T.NecroRaiseCount; --Index)
		{
			if (FVector2f::DistSquared(Corpses[Index], Horde.Pos[Slot]) > RadiusSq)
			{
				continue;
			}
			if (SpawnEnemyAt(Raise, Corpses[Index]) != INDEX_NONE)
			{
				AddEffect(EYJJEffectKind::Raise, Corpses[Index], T.RaiseEffectTime, T.RaiseEffectSize);
				Sounds.Add(SoundRaise);
				++Raised;
			}
			Corpses.RemoveAtSwap(Index, EAllowShrinking::No);
		}
		CorpseCursor = Corpses.Num() > 0 ? CorpseCursor % Corpses.Num() : 0;
	}
}

void FYJJBattle::OfferCards()
{
	// 열린 양념 통에서만 (전리품 "새 양념"으로 늘어난다)
	CardOffer.Reset();
	if (CardPool.Num() == 0)
	{
		return;
	}
	const int32 Want = FMath::Min(YJJData::Tune().CardChoices, CardPool.Num());
	while (CardOffer.Num() < Want)
	{
		CardOffer.AddUnique(CardPool[Random.RandHelper(CardPool.Num())]);
	}
	CardOfferGrades.Reset();
	for (int32 Index = 0; Index < CardOffer.Num(); ++Index)
	{
		CardOfferGrades.Add(RollCardGrade());
	}
	++CardOfferSerial;
	bCardPending = true;
	Sounds.Add(SoundCardShow);
	CardTimeLeft = YJJData::Tune().RefitTime;
}

int32 FYJJBattle::RollCardGrade()
{
	const TConstArrayView<FYJJCardGrade> Grades = YJJData::CardGrades();
	float Total = 0.f;
	for (const FYJJCardGrade& Grade : Grades)
	{
		Total += Grade.Weight;
	}
	float Roll = Random.FRand() * Total;
	for (int32 Index = 0; Index < Grades.Num(); ++Index)
	{
		Roll -= Grades[Index].Weight;
		if (Roll < 0.f)
		{
			return Index;
		}
	}
	return 0;
}

FYJJPerkDef FYJJBattle::GradedCard(int32 Card, int32 Grade)
{
	FYJJPerkDef Def = YJJData::Cards()[Card];
	const TConstArrayView<FYJJCardGrade> Grades = YJJData::CardGrades();
	const float Mult = Grades.IsValidIndex(Grade) ? Grades[Grade].Mult : 1.f;
	for (FYJJPerkDef::FMod& Mod : Def.Mods)
	{
		Mod.Value *= Mult;
	}
	if (Def.GradeScale == EYJJGradeScale::A)
	{
		Def.Special.A *= Mult;
	}
	else if (Def.GradeScale == EYJJGradeScale::B)
	{
		Def.Special.B *= Mult;
	}
	return Def;
}

bool FYJJBattle::PickCard(int32 Choice)
{
	if (!bCardPending || !CardOffer.IsValidIndex(Choice))
	{
		return false;
	}
	const int32 Card = CardOffer[Choice];
	const int32 Grade = CardOfferGrades.IsValidIndex(Choice) ? CardOfferGrades[Choice] : 0;
	CardsTaken.Add(Card);
	CardGrades.Add(Grade);
	for (const FYJJPerkDef::FMod& Mod : GradedCard(Card, Grade).Mods)
	{
		Mods[ModIndex(Mod.Stat, Mod.Building + 1)] += Mod.Value;
	}
	RebuildSpecials();
	RecomputeHero();
	// 도감: 이번 판에 넣은 양념 둘이 요리가 되면 처음 한 번 찾는다
	for (int32 Recipe = 0; Recipe < YJJData::Recipes().Num(); ++Recipe)
	{
		const FYJJRecipeDef& Def = YJJData::Recipes()[Recipe];
		if (!KnownRecipes.Contains(Def.Id) && CardsTaken.Contains(Def.CardA) && CardsTaken.Contains(Def.CardB))
		{
			KnownRecipes.Add(Def.Id);
			NewRecipes.Add(Recipe);
			Sounds.Add(SoundRecipe);
			AddEvent(EYJJTalkTrigger::RecipeFound, Recipe);
			UE_LOG(LogYJJWave, Display, TEXT("[Battle] 새 요리: %s"), *Def.Id.ToString());
		}
	}
	bCardPending = false;
	CardOffer.Reset();
	CardOfferGrades.Reset();
	AutoPickChoice = INDEX_NONE;
	AutoPickLeft = 0.f;
	bPlayerPicked = false;
	UE_LOG(LogYJJWave, Display, TEXT("[Battle] 카드: %s (%s)"), *YJJData::Cards()[Card].Id.ToString(), YJJData::CardGrades().IsValidIndex(Grade) ? *YJJData::CardGrades()[Grade].Id.ToString() : TEXT("-"));
	if (CardsQueued > 0)
	{
		--CardsQueued;
		OfferCards();
	}
	return true;
}

void FYJJBattle::TickEnemies(float Dt)
{
	if (NumWaves() == 0)
	{
		return;
	}
	const FYJJTuning& T = YJJData::Tune();
	const FYJJWaveLevel& Wave = StageDef().Waves[Level - 1];
	// 곰탕이 진할수록, 오늘의 적이 "떼거리"면, 늘어질수록 더 많이
	const float RateScale = HeatScale(T.HeatEnemyRate) * ModifierScale(EYJJModifierKind::EnemyRate) * StallScale();
	const int32 UnitCount = YJJData::Units().Num();
	// 물결 압박: 길마다 아군 수 × 압박 비율까지 적 수를 채운다 (반격 중에는 Push)
	const float Ratio = CounterLeft > 0.f ? Wave.Push : Wave.Calm;
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		if (!LaneOpen(Lane))
		{
			continue;
		}
		float RateSum = 0.f;
		for (const FYJJWaveSpawn& Spawn : Wave.Spawns)
		{
			if (Spawn.Lane != INDEX_NONE && Spawn.Lane != Lane)
			{
				continue;
			}
			RateSum += Spawn.Rate;
			float& Carry = EnemyCarry[Lane * UnitCount + Spawn.Unit];
			Carry += Spawn.Rate * RateScale * Dt;
			while (Carry >= 1.f)
			{
				Carry -= 1.f;
				SpawnEnemy(Spawn.Unit, Lane);
			}
		}
		const float Missing = Lanes[Lane].Allies * Ratio - Lanes[Lane].Enemies;
		if (Missing <= 0.f || RateSum <= 0.f)
		{
			LaneHordeCarry[Lane] = 0.f;
			continue;
		}
		LaneHordeCarry[Lane] += Missing * T.HordeCatchUp * Dt;
		// 이번 웨이브 이 길 생산 비율대로 하나씩
		while (LaneHordeCarry[Lane] >= 1.f)
		{
			float Pick = Random.FRand() * RateSum;
			int32 Chosen = INDEX_NONE;
			for (const FYJJWaveSpawn& Spawn : Wave.Spawns)
			{
				if ((Spawn.Lane == INDEX_NONE || Spawn.Lane == Lane) && Spawn.Rate > 0.f)
				{
					Pick -= Spawn.Rate;
					Chosen = Spawn.Unit;
					if (Pick <= 0.f)
					{
						break;
					}
				}
			}
			if (Chosen == INDEX_NONE)
			{
				break;
			}
			LaneHordeCarry[Lane] -= 1.f;
			SpawnEnemy(Chosen, Lane);
			HordeUnpaid += 1.f;
		}
	}
}

FYJJSpawnStats FYJJBattle::PlayerStats(int32 Building, int32 BuildingLevel, int32 PlotIndex) const
{
	const FYJJBuildingDef& Def = YJJData::Building(Building);
	const float LevelScale = 1.f + Def.StatPerLevel * (BuildingLevel - 1);
	auto Total = [this, Building, PlotIndex](EYJJStat Stat) { return Bonus(Stat, Building) + SynergyBonus(PlotIndex, Stat); };
	FYJJSpawnStats Stats;
	Stats.HP = LevelScale * (1.f + Total(EYJJStat::HP));
	Stats.Damage = LevelScale * (1.f + Total(EYJJStat::Damage));
	Stats.AttackSpeed = 1.f + Total(EYJJStat::AttackSpeed);
	Stats.MoveSpeed = 1.f + Total(EYJJStat::MoveSpeed);
	Stats.Splash = 1.f + Total(EYJJStat::Splash);
	Stats.Multishot = 1 + FMath::RoundToInt(Total(EYJJStat::Multishot));
	return Stats;
}

int32 FYJJBattle::PlotNeighbor(int32 PlotIndex, int32 Side) const
{
	// 칸 번호 = 줄 * 열 수 + 열 (생성 순서). Side 는 EPlotSide
	const int32 Columns = YJJData::Tune().PlotColumns;
	if (!Plots.IsValidIndex(PlotIndex) || Columns <= 0)
	{
		return INDEX_NONE;
	}
	const int32 Row = PlotIndex / Columns;
	const int32 Column = PlotIndex % Columns;
	const int32 NewColumn = Column + PlotSteps[Side].X;
	const int32 NewRow = Row + PlotSteps[Side].Y;
	const int32 Index = NewRow * Columns + NewColumn;
	return NewColumn >= 0 && NewColumn < Columns && NewRow >= 0 && Plots.IsValidIndex(Index) ? Index : INDEX_NONE;
}

float FYJJBattle::SynergyBonus(int32 PlotIndex, EYJJStat Stat) const
{
	if (!Plots.IsValidIndex(PlotIndex) || Plots[PlotIndex].Building == INDEX_NONE)
	{
		return 0.f;
	}
	// 전리품 "이웃사촌"이 키운다
	float Sum = 0.f;
	for (int32 Side = 0; Side < PlotSides; ++Side)
	{
		const int32 Other = PlotNeighbor(PlotIndex, Side);
		if (Other == INDEX_NONE || Plots[Other].Building == INDEX_NONE)
		{
			continue;
		}
		for (const FYJJSynergy& Synergy : YJJData::Synergies())
		{
			if (Synergy.Stat == Stat && Synergy.Building == Plots[PlotIndex].Building && Synergy.Neighbor == Plots[Other].Building)
			{
				Sum += Synergy.Value;
			}
		}
	}
	return Sum * SynergyScale;
}

int32 FYJJBattle::SpawnCount(int32 PlotIndex) const
{
	const FYJJPlot& Plot = Plots[PlotIndex];
	if (Plot.Building == INDEX_NONE)
	{
		return 0;
	}
	const FYJJBuildingDef& Def = YJJData::Building(Plot.Building);
	return Def.SpawnCount + FMath::FloorToInt(Def.CountPerLevel * (Plot.Level - 1)) + FMath::RoundToInt(Bonus(EYJJStat::SpawnCount, Plot.Building) + SynergyBonus(PlotIndex, EYJJStat::SpawnCount));
}

float FYJJBattle::SpawnInterval(int32 PlotIndex) const
{
	const FYJJPlot& Plot = Plots[PlotIndex];
	if (Plot.Building == INDEX_NONE)
	{
		return 0.f;
	}
	const FYJJBuildingDef& Def = YJJData::Building(Plot.Building);
	return Def.SpawnInterval * FMath::Pow(Def.IntervalScalePerLevel, static_cast<float>(Plot.Level - 1)) / (1.f + Bonus(EYJJStat::SpawnRate, Plot.Building) + SynergyBonus(PlotIndex, EYJJStat::SpawnRate));
}

void FYJJBattle::TickPlots(float Dt)
{
	const FYJJTuning& T = YJJData::Tune();
	for (int32 PlotIndex = 0; PlotIndex < Plots.Num(); ++PlotIndex)
	{
		FYJJPlot& Plot = Plots[PlotIndex];
		Plot.Pulse = FMath::Max(Plot.Pulse - Dt, 0.f);
		if (Plot.Building == INDEX_NONE)
		{
			continue;
		}
		Plot.SpawnTimer -= Dt;
		if (Plot.SpawnTimer > 0.f)
		{
			continue;
		}
		Plot.SpawnTimer += SpawnInterval(PlotIndex);
		const FYJJBuildingDef& Def = YJJData::Building(Plot.Building);
		if (Def.Throws())
		{
			// 던질 적이 없으면 곧 다시 본다 (한 주기를 통째로 쉬지 않게)
			if (ThrowSoup(PlotIndex))
			{
				Plot.Pulse = T.PlotPulseTime;
			}
			else
			{
				Plot.SpawnTimer = FMath::Min(Plot.SpawnTimer, T.ThrowRetry);
			}
			continue;
		}
		// 병사 없는 건물: 금화·뼈를 내거나 (북 망루처럼) 이웃 효과만
		if (!Def.HasUnit())
		{
			const float Amount = Def.YieldAmount * (1.f + Def.StatPerLevel * (Plot.Level - 1));
			if (Def.Yield == EYJJYield::Gold)
			{
				Gold += Amount;
				Plot.Pulse = T.PlotPulseTime;
			}
			else if (Def.Yield == EYJJYield::Bones)
			{
				AddBones(Amount);
				Plot.Pulse = T.PlotPulseTime;
			}
			continue;
		}
		Plot.Pulse = T.PlotPulseTime;

		const FYJJSpawnStats Stats = PlayerStats(Plot.Building, Plot.Level, PlotIndex);
		Sounds.Add(YJJData::Unit(Def.Unit).VoiceKey);
		const int32 Count = SpawnCount(PlotIndex);
		const int32 Cap = StageDef().AllyCap > 0 ? FMath::Min(StageDef().AllyCap, T.MaxUnitsPerTeam) : T.MaxUnitsPerTeam;
		for (int32 Index = 0; Index < Count && Horde.Num(EYJJTeam::Player) - Horde.NumSoup() < Cap; ++Index)
		{
			const FVector2f Offset(Random.FRandRange(0.f, T.SpawnScatter), Random.FRandRange(-T.SpawnScatter, T.SpawnScatter));
			const int32 Slot = Horde.Spawn(Def.Unit, EYJJTeam::Player, Plot.Pos + Offset, Stats);
			if (Slot != INDEX_NONE)
			{
				++Spawned[static_cast<int32>(EYJJTeam::Player)];
				RollAce(Slot);
			}
		}
	}
}

bool FYJJBattle::ThrowSoup(int32 PlotIndex)
{
	const FYJJTuning& T = YJJData::Tune();
	const FYJJPlot& Plot = Plots[PlotIndex];
	const FYJJBuildingDef& Def = YJJData::Building(Plot.Building);
	const int32 Count = Horde.HighWater();
	if (Count <= 0 || Horde.Num(EYJJTeam::Enemy) == 0)
	{
		return false;
	}
	// 닿는 거리 안의 적 몇을 무작위로 골라, 둘레에 적이 가장 많은 자리로
	const float MaxX = Plot.Pos.X + Def.ThrowRange;
	FVector2f Best = FVector2f::ZeroVector;
	int32 BestCount = 0;
	const int32 Samples = FMath::RoundToInt(T.ThrowSamples);
	for (int32 Try = 0, Found = 0; Try < Samples * FMath::RoundToInt(T.ThrowSampleTries) && Found < Samples; ++Try)
	{
		const int32 Slot = Random.RandHelper(Count);
		if (!Horde.Alive[Slot] || Horde.Team[Slot] != static_cast<uint8>(EYJJTeam::Enemy) || Horde.Pos[Slot].X > MaxX)
		{
			continue;
		}
		++Found;
		const int32 Near = Horde.CountNear(Horde.Pos[Slot], Def.ThrowRadius, EYJJTeam::Enemy, Def.ThrowCap);
		if (Near > BestCount)
		{
			BestCount = Near;
			Best = Horde.Pos[Slot];
		}
	}
	if (BestCount == 0)
	{
		return false;
	}
	const float Damage = Def.ThrowDamage * (1.f + Def.StatPerLevel * (Plot.Level - 1)) * (1.f + Bonus(EYJJStat::Damage, Plot.Building) + SynergyBonus(PlotIndex, EYJJStat::Damage)) * StageDef().HPScale;
	FYJJEffect& Fall = AddEffect(EYJJEffectKind::SoupFall, Best, T.ThrowFlightTime, Def.ThrowRadius, Damage);
	Fall.From = Plot.Pos;
	Fall.Side = static_cast<float>(Def.ThrowCap);
	Fall.BurnPower = Damage * Def.ThrowBurn;
	Fall.BurnTime = Def.ThrowBurnTime;
	Sounds.Add(SoundThrow);
	return true;
}

void FYJJBattle::CollectRewards()
{
	// 곰탕이 진할수록 보상도 크다
	const float HeatReward = HeatScale(YJJData::Tune().HeatReward);
	const float GoldScale = (1.f + Bonus(EYJJStat::Gold, INDEX_NONE)) * FrontBonus * HeatReward * ModifierScale(EYJJModifierKind::Gold) * BoilScale(&FYJJBoilStage::Gold);
	const float SoulScale = (1.f + Bonus(EYJJStat::Souls, INDEX_NONE)) * FrontBonus * HeatReward;
	const int32 MaxCorpses = YJJData::Tune().MaxCorpses;
	for (const FYJJDeath& Death : Horde.Deaths)
	{
		const FYJJUnitDef& Def = YJJData::Unit(Death.Type);
		if (Death.Team == EYJJTeam::Enemy)
		{
			// 황금 해골·영혼 폭발: 가끔 몇 배
			// 물결 압박으로 더 나온 만큼은 보상을 깎는다 (물량이 늘어도 성장 속도는 그대로)
			float Pay = 1.f;
			if (HordeUnpaid >= 1.f && !Def.bCamp && !Def.bBoss)
			{
				HordeUnpaid -= 1.f;
				Pay = YJJData::Tune().HordeReward;
			}
			const float GoldMult = (Random.FRand() < GoldBurstChance ? GoldBurstMult : 1.f) * Pay;
			const float SoulMult = (Random.FRand() < SoulBurstChance ? SoulBurstMult : 1.f) * Pay;
			Gold += Def.Bounty * GoldScale * GoldMult;
			// 에이스가 잡으면 금화가 더 튄다
			if (Death.bByAce)
			{
				Gold += YJJData::Tune().AceKillGold * GoldScale;
			}
			// 뼈는 냄비로 (마지막 단계에서는 더 들어가지 않는다). 화면 아래 솥 숫자가 오른다
			AddBones(Def.Bones * Pay * ModifierScale(EYJJModifierKind::Bones) * BoilScale(&FYJJBoilStage::Bones));
			Souls += Def.Souls * SoulScale * SoulMult * ModifierScale(EYJJModifierKind::Souls);
			SoulsEarned += Def.Souls * SoulScale * SoulMult;
			++Kills;
			if (Def.bCamp)
			{
				PropDown(Death.Pos);
			}
		}
		else if (Death.bFaded)
		{
			AddEffect(EYJJEffectKind::SoupFade, Death.Pos, YJJData::Tune().SoupFadeTime, YJJData::Tune().SoupFadeSize);
			continue;
		}
		else if (!Def.bHero && !Def.bCamp)
		{
			++Fallen;
			// 에이스 전사: 그 자리에 이름과 평생 처치 수가 떴다 사라진다
			if (Death.AceTag != 0)
			{
				const FYJJTuning& T = YJJData::Tune();
				AddEffect(EYJJEffectKind::AceFallen, Death.Pos, T.AceStarTime, Def.DrawSize, static_cast<float>(Death.LifeKills)).Tag = Death.AceTag;
				Sounds.Add(SoundAceFallen);
				NoteAce(Death.AceTag, Death.Type, Death.LifeKills);
			}
		}
		if (Def.bHero && Death.Team == EYJJTeam::Player && !bGameOver)
		{
			// 영웅은 쓰러져도 판이 끝나지 않는다: 잠시 뒤 성문 앞에서 다시
			HeroRespawnLeft = YJJData::Tune().HeroRespawnTime;
		}
		// 보스가 쓰러지면: 큰 폭발 + 잠깐 느리게 (말풍선·배너는 사건으로)
		if (Def.bBoss)
		{
			const FYJJTuning& T = YJJData::Tune();
			SlowMoLeft = T.BossSlowMoTime;
			AddEffect(EYJJEffectKind::MeteorBlast, Death.Pos, T.BlastEffectTime * T.BossBlastTimeScale, Def.DrawSize * T.BossBlastScale);
			AddEffect(EYJJEffectKind::Promote, Death.Pos, T.PromoteEffectTime * T.BossBlastTimeScale, Def.DrawSize * T.BossBlastScale);
			Sounds.Add(SoundMeteorBoom);
			AddEvent(EYJJTalkTrigger::BossDown, Death.Type);
			++ShakeRequests;
		}
		// 강령술사가 쓸 시체 (보스·영웅은 빼고)
		if (!Def.bBoss && !Def.bHero && MaxCorpses > 0)
		{
			if (Corpses.Num() < MaxCorpses)
			{
				Corpses.Add(Death.Pos);
			}
			else
			{
				Corpses[CorpseCursor] = Death.Pos;
				CorpseCursor = (CorpseCursor + 1) % MaxCorpses;
			}
		}
	}
	RecentDeaths.Append(Horde.Deaths);
	Horde.Deaths.Reset();

	// HUD가 오래 안 가져가면 (창이 최소화 등) 쌓이지 않게 자른다
	const int32 Keep = YJJData::Tune().MaxPendingDeaths;
	if (RecentDeaths.Num() > Keep)
	{
		RecentDeaths.RemoveAt(0, RecentDeaths.Num() - Keep, EAllowShrinking::No);
	}
}

void FYJJBattle::TickEffects(float Dt)
{
	const FYJJTuning& T = YJJData::Tune();
	Horde.Puddles.Reset();
	for (int32 Index = Effects.Num() - 1; Index >= 0; --Index)
	{
		FYJJEffect& Effect = Effects[Index];
		Effect.Age += Dt;
		if (Effect.Kind == EYJJEffectKind::Puddle)
		{
			Horde.Puddles.Add({ Effect.Pos, Effect.Radius, Effect.Power });
		}
		if (Effect.Kind == EYJJEffectKind::Burn)
		{
			Effect.Tick += Dt;
			while (Effect.Tick >= T.BurnTick)
			{
				Effect.Tick -= T.BurnTick;
				Horde.DamageArea(Effect.Pos, Effect.Radius, Effect.Power * T.BurnTick, 0.f, EYJJTeam::Enemy);
			}
		}
		if (Effect.Age < Effect.Life)
		{
			continue;
		}
		if (Effect.Kind == EYJJEffectKind::MeteorFall)
		{
			Horde.DamageArea(Effect.Pos, Effect.Radius, Effect.Power, T.MeteorImpact, EYJJTeam::Enemy);
			RecentCraters.Add(FVector3f(Effect.Pos.X, Effect.Pos.Y, Effect.Radius));
			Sounds.Add(SoundMeteorBoom);
			const FYJJEffect Landed = Effect;
			Effects.RemoveAtSwap(Index, EAllowShrinking::No);
			AddEffect(EYJJEffectKind::MeteorBlast, Landed.Pos, T.BlastEffectTime, Landed.Radius);
			if (Landed.BurnPower > 0.f)
			{
				AddEffect(EYJJEffectKind::Burn, Landed.Pos, Landed.BurnTime, Landed.Radius, Landed.BurnPower);
			}
			continue;
		}
		if (Effect.Kind == EYJJEffectKind::SoupFall)
		{
			// 철퍽: 최대 마리까지 피해 + 조금 밀쳐내기, 맞은 자리에 화상
			const FYJJEffect Landed = Effect;
			Effects.RemoveAtSwap(Index, EAllowShrinking::No);
			Horde.DamageArea(Landed.Pos, Landed.Radius, Landed.Power, T.ThrowImpact, EYJJTeam::Enemy, INDEX_NONE, FMath::RoundToInt(Landed.Side));
			AddEffect(EYJJEffectKind::MeteorBlast, Landed.Pos, T.BlastEffectTime, Landed.Radius);
			if (Landed.BurnPower > 0.f)
			{
				AddEffect(EYJJEffectKind::Burn, Landed.Pos, Landed.BurnTime, Landed.Radius, Landed.BurnPower);
			}
			Sounds.Add(SoundMeteorBoom);
			continue;
		}
		if (Effect.Kind == EYJJEffectKind::SmackFall)
		{
			// 쾅: 작은 범위 피해 + 크게 밀쳐내기 + 먼지 + 화면 흔들림
			const FYJJEffect Landed = Effect;
			Effects.RemoveAtSwap(Index, EAllowShrinking::No);
			Horde.DamageArea(Landed.Pos, Landed.Radius, Landed.Power, T.SmackImpact, EYJJTeam::Enemy);
			AddEffect(EYJJEffectKind::Build, Landed.Pos, T.BuildEffectTime, Landed.Radius * T.SmackDustScale);
			AddEffect(EYJJEffectKind::Rally, Landed.Pos, T.SmackRingTime, Landed.Radius);
			Sounds.Add(SoundSmack);
			continue;
		}
		Effects.RemoveAtSwap(Index, EAllowShrinking::No);
	}
}

FYJJEffect& FYJJBattle::AddEffect(EYJJEffectKind Kind, const FVector2f& Pos, float Life, float Radius, float Power)
{
	FYJJEffect& Effect = Effects.AddDefaulted_GetRef();
	Effect.Kind = Kind;
	Effect.Pos = Pos;
	Effect.Life = Life;
	Effect.Radius = Radius;
	Effect.Power = Power;
	return Effect;
}

// ---------------------------------------------------------------------------------------------
// 병영

int32 FYJJBattle::BuildingCount(int32 Building) const
{
	int32 Count = 0;
	for (const FYJJPlot& Plot : Plots)
	{
		Count += Plot.Building == Building ? 1 : 0;
	}
	return Count;
}

int32 FYJJBattle::BuyCost(int32 Building, int32 Count) const
{
	return YJJData::Buildings().IsValidIndex(Building) ? YJJData::Building(Building).BuyCost * Count : 0;
}

bool FYJJBattle::CanBuy(int32 Building, int32 Count) const
{
	return !bGameOver && Count > 0 && YJJData::Buildings().IsValidIndex(Building) && YJJData::Building(Building).HasUnit() && Gold >= BuyCost(Building, Count)
		&& Horde.Num(EYJJTeam::Player) + Count <= YJJData::Tune().MaxUnitsPerTeam;
}

bool FYJJBattle::Buy(int32 Building, int32 Count)
{
	if (!CanBuy(Building, Count))
	{
		return false;
	}
	Gold -= BuyCost(Building, Count);
	SpawnSquad(Building, Count);
	Sounds.Add(SoundBuy);
	return true;
}

void FYJJBattle::SpawnSquad(int32 Building, int32 Count)
{
	// 병사 없는 건물(금고·부엌·북)은 내보낼 병사가 없다 (함성이 모든 병영을 부를 때)
	if (!YJJData::Buildings().IsValidIndex(Building) || !YJJData::Building(Building).HasUnit())
	{
		return;
	}
	const FYJJTuning& T = YJJData::Tune();
	int32 BestLevel = 1;
	for (const FYJJPlot& Plot : Plots)
	{
		BestLevel = Plot.Building == Building ? FMath::Max(BestLevel, Plot.Level) : BestLevel;
	}
	const FYJJSpawnStats Stats = PlayerStats(Building, BestLevel);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// 바로 사면 영웅이 지키는 길 성문 앞에 나온다
		const FVector2f Pos(CampEdgeX + T.GateExit + Random.FRandRange(0.f, T.SpawnScatter), Horde.LaneCenter(HeroLane) + Random.FRandRange(-T.BuySpread, T.BuySpread));
		const int32 Slot = Horde.Spawn(YJJData::Building(Building).Unit, EYJJTeam::Player, Pos, Stats);
		if (Slot != INDEX_NONE)
		{
			++Spawned[static_cast<int32>(EYJJTeam::Player)];
			RollAce(Slot);
		}
	}
	AddEffect(EYJJEffectKind::Build, FVector2f(CampEdgeX, Horde.LaneCenter(HeroLane)), T.BuildEffectTime, T.PlotSize);
	Sounds.Add(YJJData::Unit(YJJData::Building(Building).Unit).VoiceKey);
}

int32 FYJJBattle::BuildCost(int32 Building) const
{
	const FYJJBuildingDef& Def = YJJData::Building(Building);
	// 전리품 "공짜 막사"가 남았으면 0
	if (FreeBuildsLeft > 0)
	{
		return 0;
	}
	// 정비 시간에는 할인
	const float Discount = bCardPending ? 1.f - YJJData::Tune().RefitDiscount : 1.f;
	return FMath::RoundToInt(Def.Cost * FMath::Pow(Def.BuildCostGrowth, static_cast<float>(BuildingCount(Building))) * Discount);
}

bool FYJJBattle::CanBuild(int32 Plot, int32 Building) const
{
	return !bGameOver && Plots.IsValidIndex(Plot) && Plots[Plot].Building == INDEX_NONE && !Plots[Plot].bLocked
		&& Loadout.Contains(Building) && Gold >= BuildCost(Building);
}

bool FYJJBattle::Build(int32 PlotIndex, int32 Building)
{
	if (!CanBuild(PlotIndex, Building))
	{
		return false;
	}
	const int32 Paid = BuildCost(Building);
	Gold -= Paid;
	FreeBuildsLeft = FMath::Max(FreeBuildsLeft - 1, 0);
	FYJJPlot& Plot = Plots[PlotIndex];
	Plot.Building = Building;
	Plot.Level = 1;
	Plot.Spent = Paid;
	// 짓자마자 나오지 않는다: 한 주기 지나서 첫 병사 (클릭 한 번에 바로 튀어나오면 이상하다)
	Plot.SpawnTimer = SpawnInterval(PlotIndex);
	AddEffect(EYJJEffectKind::Build, Plot.Pos, YJJData::Tune().BuildEffectTime, YJJData::Tune().PlotSize);
	Sounds.Add(SoundBuild);
	if (Paid > 0)
	{
		Sounds.Add(SoundSpend);
	}
	return true;
}

int32 FYJJBattle::UpgradeCost(int32 PlotIndex) const
{
	if (!Plots.IsValidIndex(PlotIndex) || Plots[PlotIndex].Building == INDEX_NONE || Plots[PlotIndex].Level >= YJJData::Tune().MaxBuildingLevel)
	{
		return 0;
	}
	const FYJJBuildingDef& Def = YJJData::Building(Plots[PlotIndex].Building);
	const float Discount = bCardPending ? 1.f - YJJData::Tune().RefitDiscount : 1.f;
	return FMath::RoundToInt(Def.UpgradeCost * FMath::Pow(Def.UpgradeCostGrowth, static_cast<float>(Plots[PlotIndex].Level - 1)) * Discount);
}

bool FYJJBattle::CanUpgrade(int32 PlotIndex) const
{
	const int32 Cost = UpgradeCost(PlotIndex);
	return !bGameOver && Cost > 0 && Gold >= Cost;
}

bool FYJJBattle::Upgrade(int32 PlotIndex)
{
	if (!CanUpgrade(PlotIndex))
	{
		return false;
	}
	const int32 Paid = UpgradeCost(PlotIndex);
	Gold -= Paid;
	Plots[PlotIndex].Spent += Paid;
	++Plots[PlotIndex].Level;
	Sounds.Add(SoundUpgrade);
	Sounds.Add(SoundSpend);
	AddEffect(EYJJEffectKind::Build, Plots[PlotIndex].Pos, YJJData::Tune().BuildEffectTime, YJJData::Tune().PlotSize);
	return true;
}

int32 FYJJBattle::SellValue(int32 PlotIndex) const
{
	// 지을 때 + 업그레이드에 쓴 돈 합의 SellRefund (2/3)
	return Plots.IsValidIndex(PlotIndex) && Plots[PlotIndex].Building != INDEX_NONE ? FMath::RoundToInt(Plots[PlotIndex].Spent * YJJData::Tune().SellRefund) : 0;
}

bool FYJJBattle::Sell(int32 PlotIndex)
{
	if (bGameOver || !Plots.IsValidIndex(PlotIndex) || Plots[PlotIndex].Building == INDEX_NONE)
	{
		return false;
	}
	FYJJPlot& Plot = Plots[PlotIndex];
	Gold += SellValue(PlotIndex);
	Plot.Building = INDEX_NONE;
	Plot.Level = 0;
	Plot.Spent = 0;
	Plot.SpawnTimer = 0.f;
	Sounds.Add(SoundBuild);
	Sounds.Add(SoundSpend);
	AddEffect(EYJJEffectKind::Build, Plot.Pos, YJJData::Tune().BuildEffectTime, YJJData::Tune().PlotSize);
	return true;
}

// ---------------------------------------------------------------------------------------------
// 스펠

float FYJJBattle::CooldownMax(EYJJSpell Spell) const
{
	const FYJJTuning& T = YJJData::Tune();
	return SpellNow(Spell).Cooldown * FMath::Max(1.f - Bonus(EYJJStat::SpellCooldown, INDEX_NONE), T.MinCooldownScale);
}

bool FYJJBattle::CanCast(EYJJSpell Spell) const
{
	if (Spell == EYJJSpell::Ladle)
	{
		return CanSmack();
	}
	return !bGameOver && Cooldowns[static_cast<int32>(Spell)] <= 0.f;
}

float FYJJBattle::CooldownLeft(EYJJSpell Spell) const
{
	if (Spell == EYJJSpell::Ladle)
	{
		return SmackCharge >= 1.f ? 0.f : (1.f - SmackCharge) * CooldownMax(Spell);
	}
	return Cooldowns[static_cast<int32>(Spell)];
}

int32 FYJJBattle::SmackMax() const
{
	return FMath::Max(FMath::RoundToInt(SpellNow(EYJJSpell::Ladle).Duration), 1);
}

bool FYJJBattle::Cast(EYJJSpell Spell, const FVector2f& Where)
{
	if (!CanCast(Spell))
	{
		return false;
	}
	if (Spell == EYJJSpell::Ladle)
	{
		return Smack(Where);
	}
	const float Power = 1.f + Bonus(EYJJStat::SpellPower, INDEX_NONE);
	const FYJJSpellStats Stats = SpellNow(Spell);
	Cooldowns[static_cast<int32>(Spell)] = CooldownMax(Spell);
	const FVector2f Target(FMath::Clamp(Where.X, CampEdgeX, FieldWidth), FMath::Clamp(Where.Y, 0.f, FieldHeight));
	switch (Spell)
	{
	case EYJJSpell::Meteor: CastMeteor(Stats, Target, Power); break;
	case EYJJSpell::Rally: CastRally(Stats, Power); break;
	default: break;
	}
	return true;
}

void FYJJBattle::CastMeteor(const FYJJSpellStats& Stats, const FVector2f& Target, float Power)
{
	const FYJJTuning& T = YJJData::Tune();
	const float Damage = Stats.Power * Power;
	// 불바다: 떨어진 자리에 남는 불 (초당 유성 피해 x A, B초)
	const float BurnPower = Stats.Has(EYJJSpellFx::Burn) ? Damage * Stats.A(EYJJSpellFx::Burn) : 0.f;
	const float BurnTime = Stats.B(EYJJSpellFx::Burn);
	DropMeteor(Target, T.MeteorFallTime, Stats.Radius, Damage, BurnPower, BurnTime);
	Sounds.Add(SoundMeteorFall);
	if (MeteorTwiceDelay > 0.f)
	{
		DropMeteor(Target, T.MeteorFallTime + MeteorTwiceDelay, Stats.Radius, Damage, BurnPower, BurnTime);
	}
	// 유성우: 주변에 작은 운석 A개 (피해 x B)
	if (Stats.Has(EYJJSpellFx::Shower))
	{
		const int32 Count = FMath::RoundToInt(Stats.A(EYJJSpellFx::Shower));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2f Offset = FVector2f(Random.FRandRange(-1.f, 1.f), Random.FRandRange(-1.f, 1.f)) * Stats.Radius * T.ShowerSpread;
			const FVector2f Pos(FMath::Clamp(Target.X + Offset.X, CampEdgeX, FieldWidth), FMath::Clamp(Target.Y + Offset.Y, 0.f, FieldHeight));
			DropMeteor(Pos, T.MeteorFallTime + T.ShowerDelay * (Index + 1), Stats.Radius * T.ShowerRadiusScale, Damage * Stats.B(EYJJSpellFx::Shower), 0.f, 0.f);
		}
	}
}

void FYJJBattle::DropMeteor(const FVector2f& Pos, float Delay, float Radius, float Damage, float BurnPower, float BurnTime)
{
	FYJJEffect& Fall = AddEffect(EYJJEffectKind::MeteorFall, Pos, Delay, Radius, Damage);
	Fall.BurnPower = BurnPower;
	Fall.BurnTime = BurnTime;
}

void FYJJBattle::CastRally(const FYJJSpellStats& Stats, float Power)
{
	const FYJJTuning& T = YJJData::Tune();
	RallyTime = Stats.Duration * Power;
	RallyAttack = Stats.Power;
	Sounds.Add(SoundRally);
	Sounds.Add(SoundHeroVoice);
	const float Heal = RallyHealFraction + (Stats.Has(EYJJSpellFx::Heal) ? Stats.A(EYJJSpellFx::Heal) : 0.f);
	if (Heal > 0.f)
	{
		Horde.HealTeam(EYJJTeam::Player, Heal);
	}
	// 지원군: 지어 둔 병영마다 병사가 바로 나온다
	if (Stats.Has(EYJJSpellFx::Reinforce))
	{
		const int32 Count = FMath::RoundToInt(Stats.A(EYJJSpellFx::Reinforce));
		for (int32 Building = 0; Building < YJJData::Buildings().Num(); ++Building)
		{
			if (BuildingCount(Building) > 0)
			{
				SpawnSquad(Building, Count);
			}
		}
	}
	AddEffect(EYJJEffectKind::Rally, FVector2f(CampEdgeX, FieldHeight * Half), T.RallyEffectTime, FieldHeight);
}

int32 FYJJBattle::SpellLevel(EYJJSpell Spell) const
{
	int32 SpellLv = 1;
	const TConstArrayView<FYJJPerkDef> Perks = YJJData::Perks();
	for (int32 Perk = 0; Perk < PerkAllocated.Num(); ++Perk)
	{
		if (Perks[Perk].Kind == EYJJPerkKind::Spell && Perks[Perk].Spell == static_cast<int32>(Spell))
		{
			SpellLv += PerkAllocated[Perk];
		}
	}
	return FMath::Clamp(SpellLv, 1, YJJData::SpellMaxLevel(Spell));
}

int32 FYJJBattle::PerkMaxLevel(int32 Perk) const
{
	const FYJJPerkDef& Def = YJJData::Perks()[Perk];
	// 주문은 Lv 1에서 시작하므로 별에는 (최고 Lv - 1)번 찍는다
	return Def.Kind == EYJJPerkKind::Spell ? FMath::Max(YJJData::SpellMaxLevel(static_cast<EYJJSpell>(Def.Spell)) - 1, 0) : 1;
}

// ---------------------------------------------------------------------------------------------
// 특성 성좌

int32 FYJJBattle::PerkCost() const
{
	const FYJJTuning& T = YJJData::Tune();
	return FMath::RoundToInt(T.PerkCostBase * FMath::Pow(T.PerkCostGrowth, static_cast<float>(PerksTaken)));
}

bool FYJJBattle::IsReachable(int32 Perk) const
{
	if (!YJJData::Perks().IsValidIndex(Perk) || PerkLevel(Perk) >= PerkMaxLevel(Perk))
	{
		return false;
	}
	// 주문 별: 한 번 찍었으면 이웃과 상관없이 계속 올린다
	if (IsAllocated(Perk))
	{
		return true;
	}
	for (const int32 Link : YJJData::Perks()[Perk].Links)
	{
		if (IsAllocated(Link))
		{
			return true;
		}
	}
	return false;
}

bool FYJJBattle::CanAllocate(int32 Perk) const
{
	// 판이 끝난 뒤(결과 창)에도 찍을 수 있다: 영혼은 판을 하며 모으고 다음 판에도 남는다
	return IsReachable(Perk) && Souls >= PerkCost();
}

bool FYJJBattle::Allocate(int32 Perk)
{
	if (!CanAllocate(Perk))
	{
		return false;
	}
	Souls -= PerkCost();
	ApplyPerk(Perk);
	return true;
}

void FYJJBattle::ApplyPerk(int32 Perk)
{
	++PerkAllocated[Perk];
	++PerksTaken;
	for (const FYJJPerkDef::FMod& Mod : YJJData::Perks()[Perk].Mods)
	{
		Mods[ModIndex(Mod.Stat, Mod.Building + 1)] += Mod.Value;
	}
	RebuildSpecials();
	RecomputeHero();
}

void FYJJBattle::RebuildSpecials()
{
	const TConstArrayView<FYJJUnitDef> Units = YJJData::Units();
	TArray<FYJJUnitSpecial> Specials;
	Specials.SetNum(Units.Num());
	HeroRegenBonus = 0.f;
	GoldBurstChance = SoulBurstChance = MeteorTwiceDelay = RallyHealFraction = 0.f;
	GoldBurstMult = SoulBurstMult = 1.f;
	// 화살 수 특수 효과는 병영 능력치(Multishot)로 더한다: 다시 계산하려고 먼저 뺀다
	for (int32 Column = 0; Column <= YJJData::Buildings().Num(); ++Column)
	{
		Mods[ModIndex(EYJJStat::Multishot, Column)] = 0.f;
	}

	for (int32 Perk = 0; Perk < PerkAllocated.Num(); ++Perk)
	{
		const FYJJPerkDef& Def = YJJData::Perks()[Perk];
		if (!PerkAllocated[Perk])
		{
			continue;
		}
		for (const FYJJPerkDef::FMod& Mod : Def.Mods)
		{
			if (Mod.Stat == EYJJStat::Multishot)
			{
				Mods[ModIndex(Mod.Stat, Mod.Building + 1)] += Mod.Value;
			}
		}
		ApplySpecialDef(Def, Specials);
	}
	for (int32 Index = 0; Index < CardsTaken.Num(); ++Index)
	{
		ApplySpecialDef(GradedCard(CardsTaken[Index], CardGrades.IsValidIndex(Index) ? CardGrades[Index] : 0), Specials);
	}
	Horde.SetSpecials(Specials);
}

void FYJJBattle::WriteProgress(FYJJProgress& Progress) const
{
	Progress.Souls = Souls;
	Progress.Perks.Reset();
	for (int32 Perk = 0; Perk < PerkAllocated.Num(); ++Perk)
	{
		if (YJJData::Perks()[Perk].Kind == EYJJPerkKind::Start)
		{
			continue;
		}
		// 주문 별은 찍은 수만큼 같은 이름을 적는다
		for (int32 Point = 0; Point < PerkAllocated[Perk]; ++Point)
		{
			Progress.Perks.Add(YJJData::Perks()[Perk].Id);
		}
	}
	// 이번 판에 찾은 요리 (대표 요리가 없으면 처음 찾은 것을 낸다)
	for (const int32 Recipe : NewRecipes)
	{
		Progress.Recipes.AddUnique(YJJData::Recipes()[Recipe].Id);
		if (Progress.Dish.IsNone())
		{
			Progress.Dish = YJJData::Recipes()[Recipe].Id;
		}
	}
}

float FYJJBattle::Bonus(EYJJStat Stat, int32 Building) const
{
	if (Mods.Num() == 0)
	{
		return 0.f;
	}
	const float Common = Mods[ModIndex(Stat, 0)];
	return Building == INDEX_NONE ? Common : Common + Mods[ModIndex(Stat, Building + 1)];
}

void FYJJBattle::ApplySpecialDef(const FYJJPerkDef& Def, TArray<FYJJUnitSpecial>& Specials)
{
	const FYJJPerkDef::FSpecial& Special = Def.Special;
	if (Special.Kind == EYJJSpecial::None)
	{
		return;
	}
	const TConstArrayView<FYJJUnitDef> Units = YJJData::Units();
	// 효과 받는 유닛 종류: 병영의 병사 / 영웅 / 모든 아군
	TArray<int32, TInlineAllocator<InlineSpecialTargets>> Targets;
	for (int32 Unit = 0; Unit < Units.Num(); ++Unit)
	{
		const bool bPlayer = Units[Unit].Team == EYJJTeam::Player;
		const bool bMatch = Special.Target == INDEX_NONE ? bPlayer
			: Special.Target == FYJJPerkDef::HeroTarget ? Units[Unit].bHero
			: YJJData::Building(Special.Target).Unit == Units[Unit].PromoteRoot;
		if (bMatch)
		{
			Targets.Add(Unit);
		}
	}
	for (const int32 Unit : Targets)
	{
		FYJJUnitSpecial& Out = Specials[Unit];
		switch (Special.Kind)
		{
		case EYJJSpecial::LastStand: Out.LastStandAt = FMath::Max(Out.LastStandAt, Special.A); Out.LastStandHeal += Special.B; break;
		case EYJJSpecial::Revive: Out.ReviveHP = FMath::Max(Out.ReviveHP, Special.A); break;
		case EYJJSpecial::Fury: Out.FuryAt = FMath::Max(Out.FuryAt, Special.A); Out.FuryBonus += Special.B; break;
		case EYJJSpecial::ArrowBurst: Out.ArrowSplash = FMath::Max(Out.ArrowSplash, Special.A); break;
		case EYJJSpecial::Shockwave: Out.KnockbackScale *= Special.A; break;
		case EYJJSpecial::Thorns: Out.Thorns += Special.A; break;
		case EYJJSpecial::Lifesteal: Out.Lifesteal += Special.A; break;
		default: break;
		}
	}
	switch (Special.Kind)
	{
	case EYJJSpecial::ExtraShot: Mods[ModIndex(EYJJStat::Multishot, Special.Target + 1)] += Special.A; break;
	case EYJJSpecial::HeroRegen: HeroRegenBonus += Special.A; break;
	case EYJJSpecial::GoldBurst: GoldBurstChance += Special.A; GoldBurstMult = FMath::Max(GoldBurstMult, Special.B); break;
	case EYJJSpecial::SoulBurst: SoulBurstChance += Special.A; SoulBurstMult = FMath::Max(SoulBurstMult, Special.B); break;
	case EYJJSpecial::MeteorTwice: MeteorTwiceDelay = Special.A; break;
	case EYJJSpecial::RallyHeal: RallyHealFraction += Special.A; break;
	default: break;
	}
}
