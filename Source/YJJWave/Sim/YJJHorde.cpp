#include "Sim/YJJHorde.h"
#include "Async/ParallelFor.h"
#include "Data/YJJGameData.h"
#include "HAL/PlatformTime.h"

void FYJJGrid::Init(const FVector2f& FieldSize, float CellSize)
{
	Cell = CellSize;
	InvCell = 1.f / CellSize;
	W = FMath::Max(1, FMath::CeilToInt(FieldSize.X * InvCell));
	H = FMath::Max(1, FMath::CeilToInt(FieldSize.Y * InvCell));
	Start.Reset();
	Start.AddZeroed(W * H + 1);
	Items.Reset();
}

FIntPoint FYJJGrid::CellOf(const FVector2f& P) const
{
	return FIntPoint(
		FMath::Clamp(FMath::FloorToInt(P.X * InvCell), 0, W - 1),
		FMath::Clamp(FMath::FloorToInt(P.Y * InvCell), 0, H - 1));
}

void FYJJHorde::Reset(const FVector2f& FieldSize, int32 InCapacity)
{
	const FYJJTuning& T = YJJData::Tune();
	Config.CellSize = T.GridCellSize;
	Config.RetargetTicks = FMath::Max(1, T.RetargetTicks);
	Config.MaxNeighbors = T.MaxNeighbors;
	Config.SeparationStiffness = T.SeparationStiffness;
	Config.SeparationScale = T.SeparationScale;
	Config.MaxPushPerTick = T.MaxPushPerTick;
	Config.CrowdSlide = T.CrowdSlide;
	Config.StuckProgress = T.StuckProgress;
	Config.StuckMinWant = T.StuckMinWant;
	Config.StuckRecover = T.StuckRecover;
	Config.StuckDetourTime = T.StuckDetourTime;
	Config.DetourAngle = T.DetourAngle;
	Config.DetourLaneScale = T.DetourLaneScale;
	Config.DetourProbe = T.DetourProbe;
	Config.StuckRetargetTime = T.StuckRetargetTime;
	Config.OpenEnemyCrowdCost = T.OpenEnemyCrowdCost;
	Config.RangedHoldReach = T.RangedHoldReach;
	Config.RangedScreenAhead = T.RangedScreenAhead;
	Config.RangedScreenCount = T.RangedScreenCount;
	Config.SeparationSmooth = T.SeparationSmooth;
	Config.ReachSlack = T.ReachSlack;
	Config.ReachHold = T.ReachHold;
	Config.FaceDeadZone = T.FaceDeadZone;
	Config.Acceleration = T.UnitAcceleration;
	Config.ImpulseDamping = T.ImpulseDamping;
	Config.LateralDrift = T.LateralDrift;
	Config.FieldMargin = T.FieldMargin;
	Config.EdgeBand = T.EdgeBand;
	Config.EdgePushSpeed = T.EdgePushSpeed;
	Config.HitFlashTime = T.HitFlashTime;
	Config.HitAnimTail = T.HitAnimTail;
	Config.AttackAnimTime = T.AttackAnimTime;
	Config.ArrowHitRadius = T.ArrowHitRadius;
	Config.DeathFlingPerImpact = T.DeathFlingPerImpact;
	Config.ImpactKnockback = T.ImpactKnockback;
	Config.ImpactPushMin = T.ImpactPushMin;
	Config.BigUnitRadius = T.BigUnitRadius;
	Config.MultishotSpread = T.MultishotSpread;
	Config.ReorderTicks = T.ReorderTicks;
	Config.AttackAnimShare = T.AttackAnimShare;
	Config.AttackAnimMax = T.AttackAnimMax;
	Config.WalkStrideScale = T.WalkStrideScale;
	Config.WalkStrideMin = T.WalkStrideMin;
	Config.WalkStrideMax = T.WalkStrideMax;
	Config.PlayerAdvanceX = FieldSize.X * T.PlayerAdvanceShare;
	Config.PlayerChaseMargin = T.PlayerChaseMargin;
	Config.WallX = T.CampEdgeX;
	Config.LaneHeight = FieldSize.Y / YJJLane::Count;
	Config.LanePull = T.LanePull;
	Config.LaneInner = T.LaneInner;
	Config.LaneChaseMargin = T.LaneChaseMargin;
	Config.GateHalf = T.GateHalf;
	Config.GateExit = T.GateExit;
	Config.StrikeShare = T.AttackStrikeShare;
	Config.SkillRaiseShare = T.SkillRaiseShare;
	Config.SkillSlamPower = T.SkillSlamPower;
	Config.SkillDashCrouch = T.SkillDashCrouch;
	Config.WallReach = T.WallReach;
	Config.CastleHalf = FVector2f(T.CastleHalfW, T.CastleHalfH);
	Config.CastleApproach = T.CastleApproach;
	Config.FoeAheadRange = T.FoeAheadRange;
	Config.FoeAheadCos = FMath::Cos(FMath::DegreesToRadians(T.FoeAheadAngle));
	Config.GrudgeTime = T.GrudgeTime;
	Config.HeroDriveSpeed = T.HeroDriveSpeed;
	Config.ChargerSpeed = T.ChargerSpeed;

	Field = FieldSize;
	Random.Initialize(RandomSeed);

	MaxNormalRoom = 0.f;
	float MaxRoom = 0.f;
	Room.Reset();
	for (const FYJJUnitDef& Def : YJJData::Units())
	{
		const float Own = Room.Add_GetRef(Def.Space > 0.f ? Def.Space * HalfShare : Def.Radius * Config.SeparationScale);
		if (Def.Radius < Config.BigUnitRadius)
		{
			MaxNormalRoom = FMath::Max(MaxNormalRoom, Own);
		}
		MaxRoom = FMath::Max(MaxRoom, Own);
	}
	// 큰 유닛 격자 칸: 큰 유닛 + 가장 큰 유닛이 밀어내는 거리. 그래야 이웃 3x3 칸만 보면 빠짐이 없다
	BigGrid.Init(FieldSize, FMath::Max(MaxRoom * BigGridSpan, Config.CellSize));

	// 다시 시작할 때 이전 판 값이 남지 않게 비우고 0으로 채운다
	auto Resize = [InCapacity](auto& Array) { Array.Reset(); Array.AddZeroed(InCapacity); };
	Resize(Alive); Resize(Team); Resize(Type); Resize(Pos); Resize(Vel); Resize(HP); Resize(MaxHP);
	SoupCount = 0;
	Resize(Life); Resize(Flash); Resize(AttackAnim); Resize(AttackLen); Resize(WalkPhase); Resize(FaceLeft);
	Resize(Grudge); Resize(Gen); Resize(Target); Resize(TargetGen); Resize(Cooldown); Resize(Damage); Resize(AttackInterval);
	Resize(Speed); Resize(Splash); Resize(Multishot); Resize(Impulse); Resize(SepPrev); Resize(PosNext); Resize(LastHitDir); Resize(KillImpact); Resize(StuckTime); Resize(DetourSide); Resize(Pending); Resize(MezRace); Resize(MezLeft); Resize(Flags); Resize(Lane); Resize(Seed); Resize(Kills); Resize(AceTag); Resize(LifeKills); Resize(Windup); Resize(Strike); Resize(StrikeGen);
	HeroSlot = INDEX_NONE;

	FreeSlots.Reset();
	BigUnits.Reset();
	Casters.Reset();
	Chargers.Reset();
	ChargerEvents.Reset();
	HeroDrive = FVector2f::ZeroVector;
	StarSlot = INDEX_NONE;
	LeapTime = 0.f;
	SkillEvents.Reset();
	Deaths.Reset();
	Projectiles.Reset();
	// 지난 판 돌진·한 틱짜리 연출이 남지 않게
	ChargeLeft = 0.f;
	ChargeDir = FVector2f::ZeroVector;
	DashSlot = INDEX_NONE;
	Puddles.Reset();
	LeftBehind = FVector2f(-1.f, 0.f);
	HitSparks.Reset();
	BigHits.Reset();
	Slashes.Reset();
	HitCount = ShotCount = 0;
	Rescued.Reset();
	Promoted.Reset();
	for (int32 Castle = 0; Castle < YJJCastle::Count; ++Castle)
	{
		CastleDamage[Castle] = 0.f;
		CastleUp[Castle] = true;
	}
	Specials.Reset();
	HighWaterMark = 0;
	TeamCount[0] = TeamCount[1] = 0;
	Front[0] = Front[1] = -1.f;
	MoveBuff[0] = MoveBuff[1] = 1.f;
	AttackBuff[0] = AttackBuff[1] = 1.f;
	Steps = 0;
	for (FYJJGrid& Grid : Grids)
	{
		Grid.Init(FieldSize, Config.CellSize);
	}
}

int32 FYJJHorde::Spawn(int32 InType, EYJJTeam InTeam, const FVector2f& InPos, const FYJJSpawnStats& Stats)
{
	int32 Slot = INDEX_NONE;
	if (FreeSlots.Num() > 0)
	{
		Slot = FreeSlots.Pop(EAllowShrinking::No);
	}
	else if (HighWaterMark < Alive.Num())
	{
		Slot = HighWaterMark++;
	}
	if (Slot == INDEX_NONE)
	{
		return INDEX_NONE;
	}

	const FYJJUnitDef& Def = YJJData::Unit(InType);
	Alive[Slot] = 1;
	Team[Slot] = static_cast<uint8>(InTeam);
	Type[Slot] = static_cast<uint16>(InType);
	Pos[Slot] = FVector2f(InPos.X, FMath::Clamp(InPos.Y, Config.FieldMargin, Field.Y - Config.FieldMargin));
	PosNext[Slot] = Pos[Slot];
	Vel[Slot] = FVector2f::ZeroVector;
	Impulse[Slot] = FVector2f::ZeroVector;
	SepPrev[Slot] = FVector2f::ZeroVector;
	LastHitDir[Slot] = FVector2f::ZeroVector;
	KillImpact[Slot] = 0.f;
	StuckTime[Slot] = 0.f;
	DetourSide[Slot] = 0;
	MaxHP[Slot] = HP[Slot] = Def.HP * Stats.HP;
	Damage[Slot] = Def.Damage * Stats.Damage;
	AttackInterval[Slot] = Def.AttackInterval / FMath::Max(Stats.AttackSpeed, NearZero);
	Speed[Slot] = Def.Speed * Stats.MoveSpeed;
	Splash[Slot] = Def.Splash * Stats.Splash;
	Multishot[Slot] = static_cast<uint8>(FMath::Clamp(Stats.Multishot, 1, MAX_uint8));
	Cooldown[Slot] = Random.FRand() * Def.AttackInterval;
	Flash[Slot] = -Config.HitAnimTail;
	AttackAnim[Slot] = 0.f;
	WalkPhase[Slot] = Random.FRand();
	Seed[Slot] = Random.FRand() * FullTurn;
	Flags[Slot] = 0;
	Lane[Slot] = static_cast<uint8>(LaneOf(Pos[Slot].Y));
	Kills[Slot] = 0;
	AceTag[Slot] = 0;
	LifeKills[Slot] = 0;
	Life[Slot] = 0.f;
	Windup[Slot] = 0.f;
	Strike[Slot] = INDEX_NONE;
	StrikeGen[Slot] = 0;
	FaceLeft[Slot] = InTeam == EYJJTeam::Enemy ? 1 : 0;
	Target[Slot] = INDEX_NONE;
	TargetGen[Slot] = 0;
	Grudge[Slot] = 0.f;
	Pending[Slot] = INDEX_NONE;
	++TeamCount[TeamIndex(InTeam)];
	if (Def.Radius >= Config.BigUnitRadius)
	{
		BigUnits.Add(Slot);
	}
	AddUnitSkills(Slot, Def);
	MezLeft[Slot] = 0.f;
	if (Def.bCharger)
	{
		FYJJCharger& Charger = Chargers.AddDefaulted_GetRef();
		Charger.Slot = Slot;
		Charger.Gen = Gen[Slot];
		Charger.Wait = YJJData::Tune().ChargerWarnTime;
		Flags[Slot] |= YJJUnitFlag::Held;
	}
	return Slot;
}

bool FYJJHorde::IsValidTarget(int32 Slot, uint32 InGen) const
{
	return Slot >= 0 && Alive[Slot] && Gen[Slot] == InGen;
}

void FYJJHorde::BuildGrids()
{
	// 두 편 격자는 서로 독립이라 동시에 만든다
	ParallelFor(static_cast<int32>(EYJJTeam::Count), [this](int32 TeamId) { BuildGrid(TeamId); });
	BuildBigGrid();
}

void FYJJHorde::BuildBigGrid()
{
	FMemory::Memzero(BigGrid.Start.GetData(), BigGrid.Start.Num() * sizeof(int32));
	for (const int32 Big : BigUnits)
	{
		const FIntPoint C = BigGrid.CellOf(Pos[Big]);
		++BigGrid.Start[BigGrid.Index(C.X, C.Y) + 1];
	}
	for (int32 Index = 1; Index < BigGrid.Start.Num(); ++Index)
	{
		BigGrid.Start[Index] += BigGrid.Start[Index - 1];
	}
	BigGrid.Items.SetNumUninitialized(BigGrid.Start.Last(), EAllowShrinking::No);
	for (const int32 Big : BigUnits)
	{
		const FIntPoint C = BigGrid.CellOf(Pos[Big]);
		BigGrid.Items[BigGrid.Start[BigGrid.Index(C.X, C.Y)]++] = Big;
	}
	for (int32 Index = BigGrid.Start.Num() - 1; Index > 0; --Index)
	{
		BigGrid.Start[Index] = BigGrid.Start[Index - 1];
	}
	BigGrid.Start[0] = 0;
}

void FYJJHorde::BuildGrid(int32 TeamId)
{
	FYJJGrid& Grid = Grids[TeamId];
	FMemory::Memzero(Grid.Start.GetData(), Grid.Start.Num() * sizeof(int32));
	const uint8 MyTeam = static_cast<uint8>(TeamId);

	// 1) 칸별 수
	for (int32 Slot = 0; Slot < HighWaterMark; ++Slot)
	{
		if (Alive[Slot] && Team[Slot] == MyTeam)
		{
			const FIntPoint C = Grid.CellOf(Pos[Slot]);
			++Grid.Start[Grid.Index(C.X, C.Y) + 1];
		}
	}
	// 2) 누적 → 시작 위치
	for (int32 Index = 1; Index < Grid.Start.Num(); ++Index)
	{
		Grid.Start[Index] += Grid.Start[Index - 1];
	}
	Grid.Items.SetNumUninitialized(Grid.Start.Last(), EAllowShrinking::No);
	// 3) 채우기 (Start를 커서로 쓰고 다시 한 칸 민다)
	for (int32 Slot = 0; Slot < HighWaterMark; ++Slot)
	{
		if (Alive[Slot] && Team[Slot] == MyTeam)
		{
			const FIntPoint C = Grid.CellOf(Pos[Slot]);
			Grid.Items[Grid.Start[Grid.Index(C.X, C.Y)]++] = Slot;
		}
	}
	for (int32 Index = Grid.Start.Num() - 1; Index > 0; --Index)
	{
		Grid.Start[Index] = Grid.Start[Index - 1];
	}
	Grid.Start[0] = 0;
}

void FYJJHorde::Reorder()
{
	// 격자 칸 순서(위→아래, 왼→오른)로 살아 있는 유닛을 모은다. 격자는 이번 틱 시작에 만든 것
	Order.Reset();
	const int32 NumCells = Grids[0].W * Grids[0].H;
	for (int32 Cell = 0; Cell < NumCells; ++Cell)
	{
		for (const FYJJGrid& Grid : Grids)
		{
			for (int32 Item = Grid.Start[Cell]; Item < Grid.Start[Cell + 1]; ++Item)
			{
				if (Alive[Grid.Items[Item]])
				{
					Order.Add(Grid.Items[Item]);
				}
			}
		}
	}
	const int32 Count = Order.Num();
	Remap.Reset();
	Remap.Init(INDEX_NONE, HighWaterMark);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Remap[Order[Index]] = Index;
	}

	// 모든 슬롯 배열을 새 순서로 (뒤쪽 빈 칸은 Alive만 0이면 된다)
	auto Permute = [this, Count](auto& Array)
	{
		const auto Old = Array;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Array[Index] = Old[Order[Index]];
		}
	};
	Permute(Alive); Permute(Team); Permute(Type); Permute(Pos); Permute(Vel); Permute(HP); Permute(MaxHP);
	Permute(Life); Permute(Flash); Permute(AttackAnim); Permute(AttackLen); Permute(WalkPhase); Permute(FaceLeft); Permute(Gen); Permute(Target);
	Permute(Grudge); Permute(TargetGen); Permute(Cooldown); Permute(Damage); Permute(AttackInterval); Permute(Speed); Permute(Splash);
	Permute(Multishot); Permute(Impulse); Permute(SepPrev); Permute(PosNext); Permute(LastHitDir); Permute(KillImpact); Permute(StuckTime); Permute(DetourSide); Permute(MezRace); Permute(MezLeft); Permute(Flags); Permute(Lane); Permute(Seed); Permute(Kills); Permute(AceTag); Permute(LifeKills); Permute(Windup); Permute(Strike); Permute(StrikeGen);
	for (int32 Slot = Count; Slot < HighWaterMark; ++Slot)
	{
		Alive[Slot] = 0;
		++Gen[Slot];
	}

	// 슬롯을 가리키던 것들을 새 번호로
	auto Moved = [this](int32 Old) { return Old >= 0 && Remap.IsValidIndex(Old) ? Remap[Old] : INDEX_NONE; };
	for (int32 Slot = 0; Slot < Count; ++Slot)
	{
		Target[Slot] = Moved(Target[Slot]);
		Strike[Slot] = Strike[Slot] == WallTarget ? WallTarget : Moved(Strike[Slot]);
		Pending[Slot] = INDEX_NONE;
	}
	for (FYJJProjectile& Shot : Projectiles)
	{
		Shot.Target = Moved(Shot.Target);
	}
	for (int32& Big : BigUnits)
	{
		Big = Moved(Big);
	}
	BigUnits.RemoveAll([](int32 Slot) { return Slot == INDEX_NONE; });
	for (FYJJSkillCaster& Caster : Casters)
	{
		Caster.Slot = Moved(Caster.Slot);
	}
	Casters.RemoveAll([](const FYJJSkillCaster& Caster) { return Caster.Slot == INDEX_NONE; });
	for (FYJJCharger& Charger : Chargers)
	{
		Charger.Slot = Moved(Charger.Slot);
	}
	Chargers.RemoveAll([](const FYJJCharger& Charger) { return Charger.Slot == INDEX_NONE; });
	StarSlot = Moved(StarSlot);
	HeroSlot = Moved(HeroSlot);
	FreeSlots.Reset();
	HighWaterMark = Count;
	// 격자도 새 번호로 다시 (안 그러면 다음 틱까지 범위 피해·겨냥이 옛 번호로 엉뚱한 유닛, 아군까지 맞힌다)
	BuildGrids();
}

float FYJJHorde::LaneSteer(int32 Slot) const
{
	// 띠 가운데 몫 안이면 그대로, 밖으로 나갈수록 띠 가운데로 당긴다 (밀려난 병사가 천천히 제 길로 돌아간다)
	if (Slot == HeroSlot)
	{
		return 0.f;
	}
	const float Off = Pos[Slot].Y - LaneCenter(Lane[Slot]);
	const float HalfBand = Config.LaneHeight * HalfShare;
	const float Out = FMath::Abs(Off) - HalfBand * Config.LaneInner;
	const float Ramp = HalfBand * (1.f - Config.LaneInner);
	return Out > 0.f ? -FMath::Sign(Off) * Config.LanePull * FMath::Min(Out / FMath::Max(Ramp, NearZero), 1.f) : 0.f;
}

void FYJJHorde::CountLanes(FYJJLaneStats (&Out)[YJJLane::Count]) const
{
	for (FYJJLaneStats& Stats : Out)
	{
		Stats = FYJJLaneStats();
	}
	const int32 PlayerTeam = static_cast<int32>(EYJJTeam::Player);
	for (int32 Slot = 0; Slot < HighWaterMark; ++Slot)
	{
		if (!Alive[Slot] || Slot == HeroSlot)
		{
			continue;
		}
		const FYJJUnitDef& Def = YJJData::Unit(Type[Slot]);
		if (Def.bCamp)
		{
			continue;
		}
		FYJJLaneStats& Stats = Out[Lane[Slot]];
		const float X = Pos[Slot].X;
		if (Team[Slot] == PlayerTeam)
		{
			if (X < Config.WallX)
			{
				continue;
			}
			Stats.AllyHP += HP[Slot];
			// 국물 병사까지 세면 부을수록 적이 더 나와 부은 보람이 없다
			Stats.Allies += (Flags[Slot] & YJJUnitFlag::Soup) ? 0 : 1;
			Stats.AllyFront = FMath::Max(Stats.AllyFront, X);
		}
		else
		{
			Stats.EnemyHP += HP[Slot];
			++Stats.Enemies;
			Stats.EnemyFront = Stats.EnemyFront < 0.f ? X : FMath::Min(Stats.EnemyFront, X);
			Stats.bBoss |= Def.Rank >= EYJJRank::MiniBoss;
			Stats.bElite |= Def.Rank == EYJJRank::Elite;
		}
	}
}

int32 FYJJHorde::MoveLane(EYJJTeam InTeam, int32 From, int32 To, float Share, float MaxX)
{
	int32 Moved = 0;
	for (int32 Slot = 0; Slot < HighWaterMark; ++Slot)
	{
		if (!Alive[Slot] || Slot == HeroSlot || Team[Slot] != static_cast<uint8>(InTeam) || Lane[Slot] != From || Pos[Slot].X > MaxX)
		{
			continue;
		}
		const FYJJUnitDef& Def = YJJData::Unit(Type[Slot]);
		if (Def.bCamp || Def.Rank >= EYJJRank::MiniBoss || Random.FRand() > Share)
		{
			continue;
		}
		SetLane(Slot, To);
		Target[Slot] = INDEX_NONE;
		++Moved;
	}
	return Moved;
}

int32 FYJJHorde::LaneOf(float Y) const
{
	return FMath::Clamp(FMath::FloorToInt(Y / FMath::Max(Config.LaneHeight, NearZero)), 0, YJJLane::Count - 1);
}

FVector2f FYJJHorde::CastlePos(int32 Castle) const
{
	return FVector2f(Config.WallX, (Castle + 1) * Config.LaneHeight);
}

int32 FYJJHorde::NearestCastle(const FVector2f& From) const
{
	int32 Best = INDEX_NONE;
	for (int32 Castle = 0; Castle < YJJCastle::Count; ++Castle)
	{
		if (CastleUp[Castle] && (Best == INDEX_NONE || FMath::Abs(CastlePos(Castle).Y - From.Y) < FMath::Abs(CastlePos(Best).Y - From.Y)))
		{
			Best = Castle;
		}
	}
	return Best;
}

float FYJJHorde::CastleGap(const FVector2f& From, int32 Castle) const
{
	const FVector2f Off = From - CastlePos(Castle);
	const float Scale = FVector2f(Off.X / FMath::Max(Config.CastleHalf.X, NearZero), Off.Y / FMath::Max(Config.CastleHalf.Y, NearZero)).Size();
	return Scale > 1.f ? Off.Size() * (1.f - 1.f / Scale) : 0.f;
}

FVector2f FYJJHorde::PushOut(const FVector2f& At, const FVector4f& Block, float Radius)
{
	const float NX = (At.X - Block.X) / FMath::Max(Block.Z + Radius, NearZero);
	const float NY = (At.Y - Block.Y) / FMath::Max(Block.W + Radius, NearZero);
	const float Inside = NX * NX + NY * NY;
	if (Inside >= 1.f || Inside <= NearZero)
	{
		return At;
	}
	const float Out = FMath::InvSqrt(Inside);
	return FVector2f(Block.X + (At.X - Block.X) * Out, Block.Y + (At.Y - Block.Y) * Out);
}

float FYJJHorde::LaneCenter(int32 InLane) const
{
	return (InLane + HalfShare) * Config.LaneHeight;
}

bool FYJJHorde::InLane(float Y, int32 InLane, float Margin) const
{
	return Y >= InLane * Config.LaneHeight - Margin && Y <= (InLane + 1) * Config.LaneHeight + Margin;
}

void FYJJHorde::SetHero(int32 Slot, const FVector2f& Home, float Leash, float Arrive)
{
	HeroSlot = Slot;
	HeroHome = Home;
	HeroLeash = Leash;
	HeroArrive = Arrive;
}

void FYJJHorde::Heal(int32 Slot, float Amount)
{
	if (Alive.IsValidIndex(Slot) && Alive[Slot])
	{
		HP[Slot] = FMath::Min(HP[Slot] + Amount, MaxHP[Slot]);
	}
}

void FYJJHorde::SetMaxHP(int32 Slot, float NewMax)
{
	if (Alive.IsValidIndex(Slot) && Alive[Slot] && NewMax > 0.f)
	{
		// 늘어난 만큼 지금 체력도 채운다
		HP[Slot] = FMath::Min(HP[Slot] + FMath::Max(NewMax - MaxHP[Slot], 0.f), NewMax);
		MaxHP[Slot] = NewMax;
	}
}

int32 FYJJHorde::LookOf(int32 Slot) const
{
	return YJJData::Unit(Type[Slot]).LookFor(Type[Slot], Seed[Slot] / FullTurn);
}

void FYJJHorde::SetLook(int32 Slot, int32 Look)
{
	float From = 0.f;
	for (const FYJJLookPick& Choice : YJJData::Unit(Type[Slot]).LookPicks)
	{
		if (Choice.Look == Look)
		{
			Seed[Slot] = FMath::Lerp(From, Choice.Until, Random.FRand()) * FullTurn;
			return;
		}
		From = Choice.Until;
	}
}

float FYJJHorde::PuddleScale(int32 Slot) const
{
	float Scale = 1.f;
	if (Team[Slot] == static_cast<uint8>(EYJJTeam::Enemy))
	{
		for (const FYJJPuddle& Puddle : Puddles)
		{
			if (FVector2f::DistSquared(Pos[Slot], Puddle.Pos) <= Puddle.Radius * Puddle.Radius)
			{
				Scale = FMath::Min(Scale, Puddle.Scale);
			}
		}
	}
	return Scale;
}

void FYJJHorde::CopyTo(FYJJHordeView& View) const
{
	const int32 Count = HighWaterMark;
	View.HighWater = Count;
	auto Copy = [Count](auto& Dest, const auto& Source)
	{
		Dest.SetNumUninitialized(Count, EAllowShrinking::No);
		if (Count > 0)
		{
			FMemory::Memcpy(Dest.GetData(), Source.GetData(), Count * Source.GetTypeSize());
		}
	};
	Copy(View.Alive, Alive);
	Copy(View.Team, Team);
	Copy(View.FaceLeft, FaceLeft);
	Copy(View.Type, Type);
	Copy(View.Pos, Pos);
	Copy(View.Flash, Flash);
	Copy(View.HP, HP);
	Copy(View.MaxHP, MaxHP);
	Copy(View.Damage, Damage);
	Copy(View.AceTag, AceTag);
	Copy(View.AttackAnim, AttackAnim);
	Copy(View.WalkPhase, WalkPhase);
	Copy(View.AttackLen, AttackLen);
	View.Look.SetNumUninitialized(Count, EAllowShrinking::No);
	for (int32 Slot = 0; Slot < Count; ++Slot)
	{
		View.Look[Slot] = static_cast<uint16>(LookOf(Slot));
	}
	View.Knock.SetNumUninitialized(Count, EAllowShrinking::No);
	for (int32 Slot = 0; Slot < Count; ++Slot)
	{
		View.Knock[Slot] = Impulse[Slot].Size();
	}
	View.MoveSpeed.SetNumUninitialized(Count, EAllowShrinking::No);
	for (int32 Slot = 0; Slot < Count; ++Slot)
	{
		View.MoveSpeed[Slot] = Vel[Slot].Size();
	}
	View.Mez.SetNumUninitialized(Count, EAllowShrinking::No);
	for (int32 Slot = 0; Slot < Count; ++Slot)
	{
		View.Mez[Slot] = MezLeft[Slot] > 0.f ? MezRace[Slot] + 1 : 0;
	}
	View.Star = Star();
	View.StarPos = View.Star != INDEX_NONE ? Pos[View.Star] : FVector2f::ZeroVector;
	// 뛰어오를 때 빠르고 꼭대기에서 머물다 뚝 떨어진다
	const float Leap = LeapTime > 0.f ? LeapAge / LeapTime : 0.f;
	View.StarLift = LeapTime > 0.f ? 1.f - FMath::Pow(FMath::Abs(Leap * Twice - 1.f), LeapHang) : 0.f;
	View.Projectiles = Projectiles;
	for (int32 TeamId = 0; TeamId < static_cast<int32>(EYJJTeam::Count); ++TeamId)
	{
		View.Count[TeamId] = TeamCount[TeamId];
		View.Front[TeamId] = Front[TeamId];
	}
	View.Bars.Reset();
	for (const int32 Big : BigUnits)
	{
		const FYJJUnitDef& Def = YJJData::Unit(Type[Big]);
		// 머리 위 체력 막대는 보스만 (영웅 체력은 옆 패널에 나온다)
		if (Alive[Big] && Def.bBoss)
		{
			View.Bars.Add({ Pos[Big], Type[Big], HP[Big], MaxHP[Big] });
		}
	}
	View.Boss = INDEX_NONE;
	for (const int32 Big : BigUnits)
	{
		if (Alive[Big] && YJJData::Unit(Type[Big]).bBoss)
		{
			View.Boss = Big;
			View.BossHP = HP[Big];
			View.BossMaxHP = MaxHP[Big];
			break;
		}
	}
	const bool bHero = HeroSlot != INDEX_NONE && Alive[HeroSlot];
	View.HeroHP = bHero ? HP[HeroSlot] : 0.f;
	View.HeroMaxHP = bHero ? MaxHP[HeroSlot] : 0.f;
	View.HeroPos = bHero ? Pos[HeroSlot] : FVector2f::ZeroVector;
	View.Dasher = bHero && IsDashing(HeroSlot) ? HeroSlot : INDEX_NONE;
	View.StepMs = StepMs;
	FMemory::Memcpy(View.PhaseMs, PhaseMs, sizeof(PhaseMs));
	View.ReorderMs = ReorderMs;
}

int32 FYJJHorde::CrowdAt(int32 TeamId, const FVector2f& At) const
{
	const FYJJGrid& Grid = Grids[TeamId];
	const FIntPoint C = Grid.CellOf(At);
	int32 Count = 0;
	for (int32 Y = FMath::Max(C.Y - 1, 0); Y <= FMath::Min(C.Y + 1, Grid.H - 1); ++Y)
	{
		for (int32 X = FMath::Max(C.X - 1, 0); X <= FMath::Min(C.X + 1, Grid.W - 1); ++X)
		{
			const int32 Cell = Grid.Index(X, Y);
			Count += Grid.Start[Cell + 1] - Grid.Start[Cell];
		}
	}
	return Count;
}

FVector2f FYJJHorde::SiegeDir(const FVector2f& From) const
{
	const int32 Castle = NearestCastle(From);
	return Castle == INDEX_NONE || From.X > Config.WallX + Config.CastleApproach ? FVector2f(-1.f, 0.f) : (CastlePos(Castle) - From).GetSafeNormal();
}

int32 FYJJHorde::FindFoeAhead(int32 Slot, float CrowdCost) const
{
	const FYJJUnitDef& Def = YJJData::Unit(Type[Slot]);
	const int32 Castle = NearestCastle(Pos[Slot]);
	const float Reach = FMath::Min(FMath::Max(Def.Range, Config.FoeAheadRange) + Room[Type[Slot]], Def.Sight);
	// 성보다 멀리 있는 병사는 길을 막은 것이 아니다
	const float ToCastle = Castle != INDEX_NONE ? FVector2f::Distance(CastlePos(Castle), Pos[Slot]) : Reach;
	return FindNearestEnemy(Slot, FMath::Min(Reach, ToCastle), CrowdCost, SiegeDir(Pos[Slot]));
}

bool FYJJHorde::CanChase(const FVector2f& Foe) const
{
	return Foe.X >= Config.WallX - Config.CastleHalf.X;
}

int32 FYJJHorde::FindNearestEnemy(int32 Slot, float Sight, float CrowdCost, const FVector2f& Ahead) const
{
	const int32 MyTeamId = Team[Slot];
	const FYJJGrid& Grid = Grids[TeamIndex(Opponent(static_cast<EYJJTeam>(Team[Slot])))];
	if (Grid.Items.Num() == 0)
	{
		return INDEX_NONE;
	}
	const FVector2f P = Pos[Slot];
	const FIntPoint C = Grid.CellOf(P);
	const int32 MaxRing = FMath::CeilToInt(Sight * Grid.InvCell);
	const int32 MyLane = Slot == HeroSlot ? INDEX_NONE : Lane[Slot];
	float BestDistSq = Sight * Sight;
	int32 Best = INDEX_NONE;

	for (int32 Ring = 0; Ring <= MaxRing; ++Ring)
	{
		// 이 고리의 가장 가까운 점도 지금 찾은 것보다 멀면 끝
		const float RingMin = FMath::Max(0, Ring - 1) * Grid.Cell;
		if (Best != INDEX_NONE && RingMin * RingMin > BestDistSq)
		{
			break;
		}
		const int32 Y0 = FMath::Max(C.Y - Ring, 0);
		const int32 Y1 = FMath::Min(C.Y + Ring, Grid.H - 1);
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			const bool bEdgeRow = Y == C.Y - Ring || Y == C.Y + Ring;
			const int32 Step = bEdgeRow ? 1 : FMath::Max(RingSides * Ring, 1);
			for (int32 X = C.X - Ring; X <= C.X + Ring; X += Step)
			{
				if (X < 0 || X >= Grid.W)
				{
					continue;
				}
				const int32 Cell = Grid.Index(X, Y);
				for (int32 Item = Grid.Start[Cell]; Item < Grid.Start[Cell + 1]; ++Item)
				{
					const int32 Other = Grid.Items[Item];
					float DistSq = FVector2f::DistSquared(P, Pos[Other]);
					if (DistSq < BestDistSq && (MyLane == INDEX_NONE || InLane(Pos[Other].Y, MyLane, Config.LaneChaseMargin)))
					{
						// 가는 쪽 앞에 있는 것만 (적이 성으로 가는 길)
						if (!Ahead.IsZero() && (!CanChase(Pos[Other]) || FVector2f::DotProduct(Pos[Other] - P, Ahead) < FMath::Sqrt(DistSq) * Config.FoeAheadCos))
						{
							continue;
						}
						// 비어 있는 적 노리기: 아군이 많이 붙은 적은 그만큼 멀리 있는 셈. 거리만으로도 못 이기는 후보는 세지 않는다
						// (늘 거리보다 크니 고리 끝내기도 그대로 맞다)
						if (CrowdCost > 0.f)
						{
							DistSq = FMath::Square(FMath::Sqrt(DistSq) + CrowdAt(MyTeamId, Pos[Other]) * CrowdCost);
							if (DistSq >= BestDistSq)
							{
								continue;
							}
						}
						BestDistSq = DistSq;
						Best = Other;
					}
				}
			}
		}
	}
	return Best;
}

FVector2f FYJJHorde::Separation(int32 Slot) const
{
	const FYJJUnitDef& Def = YJJData::Unit(Type[Slot]);
	const FVector2f P = Pos[Slot];
	const float MyMass = Def.Mass;
	const float MyRoom = Room[Type[Slot]];
	FVector2f Push = FVector2f::ZeroVector;
	int32 Checked = 0;
	// 영웅은 아군에게 밀리지 않고 뚫고 지나간다 (아군 쪽이 비켜 준다).
	// 예전엔 성문 앞에서 나오자마자 쏟아지는 아군과 겹쳐 한 번에 밀려 튀고, 아군 무리에 갇혀 못 나갔다
	const bool bHero = Slot == HeroSlot;

	auto PushFrom = [&](int32 Other)
	{
		if (Other == Slot || (bHero && Team[Other] == Team[Slot]))
		{
			return;
		}
		const FVector2f Delta = P - Pos[Other];
		const float MinDist = MyRoom + Room[Type[Other]];
		const float DistSq = Delta.SizeSquared();
		if (DistSq >= MinDist * MinDist)
		{
			return;
		}
		const FYJJUnitDef& OtherDef = YJJData::Unit(Type[Other]);
		const float Dist = FMath::Sqrt(DistSq);
		// 겹친 만큼 밀어낸다. 무거운 쪽은 덜 밀린다
		const float Share = OtherDef.Mass / (MyMass + OtherDef.Mass);
		const FVector2f Dir = Dist > NearZero ? Delta / Dist : FVector2f(FMath::Cos(static_cast<float>(Slot)), FMath::Sin(static_cast<float>(Slot)));
		Push += Dir * ((MinDist - Dist) * Share);
	};

	const int32 Rings = FMath::CeilToInt((MyRoom + MaxNormalRoom) / Config.CellSize);
	// MaxNeighbors 까지만 세므로 빽빽하면 먼저 센 쪽 이웃만 민다. 늘 왼쪽 위부터 세면 무리가 아래로 흘러 끝에 몰린다:
	// 틱마다 세는 방향을 뒤집어 (지난 틱과 섞이며) 서로 지운다
	const bool bFlip = Steps % FlipTicks != 0;
	for (int32 Pass = 0; Pass < UE_ARRAY_COUNT(Grids); ++Pass)
	{
		const int32 GridTeam = bFlip ? UE_ARRAY_COUNT(Grids) - 1 - Pass : Pass;
		if (bHero && GridTeam == TeamIndex(static_cast<EYJJTeam>(Team[Slot])))
		{
			continue;
		}
		const FYJJGrid& Grid = Grids[GridTeam];
		const FIntPoint C = Grid.CellOf(P);
		const FIntPoint Min(FMath::Max(C.X - Rings, 0), FMath::Max(C.Y - Rings, 0));
		const FIntPoint Max(FMath::Min(C.X + Rings, Grid.W - 1), FMath::Min(C.Y + Rings, Grid.H - 1));
		for (int32 Row = 0; Row <= Max.Y - Min.Y && Checked < Config.MaxNeighbors; ++Row)
		{
			for (int32 Column = 0; Column <= Max.X - Min.X && Checked < Config.MaxNeighbors; ++Column)
			{
				const int32 Cell = bFlip ? Grid.Index(Max.X - Column, Max.Y - Row) : Grid.Index(Min.X + Column, Min.Y + Row);
				for (int32 Item = Grid.Start[Cell]; Item < Grid.Start[Cell + 1] && Checked < Config.MaxNeighbors; ++Item)
				{
					PushFrom(Grid.Items[Item]);
					++Checked;
				}
			}
		}
	}
	// 보스처럼 큰 유닛은 격자 고리 밖에 있어도 따로 본다. 큰 유닛 격자의 이웃 3x3 칸만
	// (예전엔 모든 유닛이 큰 유닛 전부를 봐서, 영웅·진지·엘리트가 많으면 유닛 수 × 큰 유닛 수로 느려졌다)
	const FIntPoint BigCell = BigGrid.CellOf(P);
	for (int32 Y = FMath::Max(BigCell.Y - 1, 0); Y <= FMath::Min(BigCell.Y + 1, BigGrid.H - 1); ++Y)
	{
		for (int32 X = FMath::Max(BigCell.X - 1, 0); X <= FMath::Min(BigCell.X + 1, BigGrid.W - 1); ++X)
		{
			const int32 Cell = BigGrid.Index(X, Y);
			for (int32 Item = BigGrid.Start[Cell]; Item < BigGrid.Start[Cell + 1]; ++Item)
			{
				PushFrom(BigGrid.Items[Item]);
			}
		}
	}

	Push *= Config.SeparationStiffness;
	const float Size = Push.Size();
	return Size > Config.MaxPushPerTick ? Push * (Config.MaxPushPerTick / Size) : Push;
}

void FYJJHorde::ThinkAndMove(int32 Slot, float Dt)
{
	const FYJJUnitDef& Def = YJJData::Unit(Type[Slot]);
	const EYJJTeam MyTeam = static_cast<EYJJTeam>(Team[Slot]);
	const int32 TeamId = TeamIndex(MyTeam);
	const FVector2f P = Pos[Slot];

	// 대상: 방금 죽었거나 몇 틱마다(슬롯별로 엇갈려) 다시 찾는다.
	// 대상이 원래 없던 유닛(행군 중)은 엇갈린 주기에만 찾는다 → 매 틱 넓은 시야를 다 뒤지지 않게
	const bool bTargetDied = Target[Slot] != INDEX_NONE && !IsValidTarget(Target[Slot], TargetGen[Slot]);
	if (bTargetDied)
	{
		Target[Slot] = INDEX_NONE;
		Grudge[Slot] = 0.f;
	}
	Grudge[Slot] = FMath::Max(Grudge[Slot] - Dt, 0.f);
	// 나를 친 병사를 상대하는 동안에는 다시 고르지 않는다
	if (bTargetDied || (Grudge[Slot] <= 0.f && (Steps + Slot) % Config.RetargetTicks == 0))
	{
		// 오래 막혔으면 아군이 덜 붙은 적을 노린다 (한 곳에 몰리지 않고 전선에 넓게 붙게)
		const float CrowdCost = StuckTime[Slot] >= Config.StuckRetargetTime ? Config.OpenEnemyCrowdCost : 0.f;
		int32 Found = MyTeam == EYJJTeam::Enemy && !Def.bCamp ? FindFoeAhead(Slot, CrowdCost) : FindNearestEnemy(Slot, Def.Sight, CrowdCost);
		// 영웅은 자리를 지킨다: 자리에서 너무 먼 적은 쫓지 않는다
		if (Slot == HeroSlot && Found != INDEX_NONE && FVector2f::DistSquared(Pos[Found], HeroHome) > HeroLeash * HeroLeash)
		{
			Found = INDEX_NONE;
		}
		Target[Slot] = Found;
		TargetGen[Slot] = Found != INDEX_NONE ? Gen[Found] : 0;
	}

	// 메즈: 기절·뒷걸음은 아무것도 못 하고, 느려짐은 웅덩이처럼 이동과 공격이 함께 느려진다
	const FYJJRaceDef* Hex = HexOf(Slot);
	MezLeft[Slot] = FMath::Max(MezLeft[Slot] - Dt, 0.f);
	const bool bStunned = Hex && Hex->Mez == EYJJMez::Stun;
	const bool bFleeing = Hex && Hex->Mez == EYJJMez::Retreat;
	const float Pace = PuddleScale(Slot) * (Hex && Hex->Mez == EYJJMez::Slow ? Hex->Power : 1.f) * (Def.bCharger ? Config.ChargerSpeed : 1.f);
	const float Puddled = bStunned || bFleeing ? 0.f : (Def.bCharger ? 1.f : Pace);
	if (Def.bCharger)
	{
		// 돌격 엘리트는 누가 쳐도 쳐다보지 않고 성으로만 간다
		Target[Slot] = INDEX_NONE;
	}
	Cooldown[Slot] -= Dt * AttackBuff[TeamId] * Puddled;
	AttackAnim[Slot] = FMath::Max(AttackAnim[Slot] - Dt, 0.f);
	Flash[Slot] = FMath::Max(Flash[Slot] - Dt, -Config.HitAnimTail);
	Pending[Slot] = INDEX_NONE;
	// 휘두르는 중: 동작이 내리치는 순간에 맞는다 (대상이 그새 쓰러졌으면 헛방)
	if (Strike[Slot] != INDEX_NONE)
	{
		Windup[Slot] -= Dt * AttackBuff[TeamId] * Puddled;
		if (Windup[Slot] <= 0.f)
		{
			if (Strike[Slot] == WallTarget ? CastleUp[StrikeGen[Slot]] : IsValidTarget(Strike[Slot], StrikeGen[Slot]))
			{
				Pending[Slot] = Strike[Slot];
			}
			Strike[Slot] = INDEX_NONE;
		}
	}

	const float MoveSpeed = Speed[Slot] * MoveBuff[TeamId] * Pace;
	const float MarchDir = MyTeam == EYJJTeam::Player ? 1.f : -1.f;
	FVector2f Desired = FVector2f::ZeroVector;
	const int32 Victim = Target[Slot];
	// 아군 병사는 전선 끝에서 멈춘다: 적 진영 깊이 있는 적은 쫓지 않고 다가오기를 기다린다 (원거리는 닿으면 쏜다)
	const bool bHoldLine = MyTeam == EYJJTeam::Player && Slot != HeroSlot && P.X >= Config.PlayerAdvanceX;
	// 막혀서 옆으로 도는 중이면 제 길로 덜 당긴다 (넓게 퍼지게)
	const float LaneScale = DetourSide[Slot] != 0 ? Config.DetourLaneScale : 1.f;
	const uint8 FacedLeft = FaceLeft[Slot];
	const bool bMidSwing = AttackAnim[Slot] > 0.f && !(Slot == HeroSlot && ChargeLeft > 0.f);

	if (Flags[Slot] & YJJUnitFlag::Casting)
	{
		// 큰 스킬: 멈춰 서서 기를 모으고 쓴다 (때리기는 TickSkills). 돌진 스킬은 바라보는 쪽으로 내달린다
		Desired = FVector2f(Slot == DashSlot ? DashVelocity : 0.f, 0.f);
		Vel[Slot] = Slot == DashSlot ? Desired : Vel[Slot];
	}
	else if (bStunned || (Flags[Slot] & YJJUnitFlag::Held))
	{
		Desired = FVector2f::ZeroVector;
	}
	else if (bFleeing)
	{
		Desired = FVector2f(-MarchDir * MoveSpeed * Hex->Power, 0.f);
		FaceLeft[Slot] = MarchDir > 0.f ? 1 : 0;
	}
	else if (Slot == HeroSlot && ChargeLeft <= 0.f && !HeroDrive.IsNearlyZero())
	{
		// 직접 조종: 가라는 대로 걸으며, 닿는 적이 있으면 휘두른다
		Desired = HeroDrive * (MoveSpeed * Config.HeroDriveSpeed);
		if (FMath::Abs(Desired.X) > NearZero)
		{
			FaceLeft[Slot] = Desired.X < 0.f ? 1 : 0;
		}
		const int32 Near = Cooldown[Slot] <= 0.f && Strike[Slot] == INDEX_NONE ? FindNearestEnemy(Slot, Def.Range + Room[Type[Slot]] + MaxNormalRoom + Config.ReachSlack) : INDEX_NONE;
		if (Near != INDEX_NONE)
		{
			BeginStrike(Slot, Near);
		}
	}
	else if (Slot == HeroSlot && ChargeLeft > 0.f)
	{
		// 돌격 중: 앞만 보고 내달린다 (때리기는 TickCharge)
		Desired = ChargeDir * ChargeSpeed;
		Vel[Slot] = Desired;
		FaceLeft[Slot] = ChargeDir.X < 0.f ? 1 : 0;
	}
	else if (Victim != INDEX_NONE)
	{
		// 닿는 거리 = 밀어내기 거리(두 유닛 Room 합) + 사거리: 밀려나는 자리에서도 때릴 수 있게.
		// 이미 싸우는 중이면 조금 더 멀어도 그대로 때린다 (들락날락하며 떨지 않게)
		auto ReachTo = [&](int32 Other)
		{
			const bool bFighting = Cooldown[Slot] > 0.f || Strike[Slot] != INDEX_NONE;
			return Def.Range + Room[Type[Slot]] + Room[Type[Other]] + Config.ReachSlack + (bFighting ? Config.ReachHold : 0.f);
		};
		int32 Foe = Victim;
		// 대상이 아직 멀면, 몸에 붙은 적부터 때린다
		if (FVector2f::Distance(Pos[Foe], P) > ReachTo(Foe))
		{
			const int32 Near = FindNearestEnemy(Slot, Def.Range + Room[Type[Slot]] + MaxNormalRoom + Config.ReachSlack);
			if (Near != INDEX_NONE)
			{
				Foe = Near;
				Target[Slot] = Near;
				TargetGen[Slot] = Gen[Near];
			}
		}
		const FVector2f Delta = Pos[Foe] - P;
		const float Dist = Delta.Size();
		const bool bCampTarget = YJJData::Unit(Type[Foe]).bCamp;
		if (Dist > ReachTo(Foe))
		{
			const bool bTooDeep = bHoldLine && !bCampTarget && Pos[Foe].X > Config.PlayerAdvanceX + Config.PlayerChaseMargin;
			// 원거리: 사거리 가까이 왔는데 앞이 아군으로 꽉 차 있으면 파고들지 않고 뒤에서 기다린다
			const FVector2f Toward = Delta / FMath::Max(Dist, NearZero);
			const bool bScreened = Def.ProjectileSpeed > 0.f && Dist <= Def.Range * Config.RangedHoldReach
				&& CrowdAt(TeamId, P + Toward * Config.RangedScreenAhead) >= Config.RangedScreenCount;
			Desired = bTooDeep || bScreened ? FVector2f::ZeroVector : Toward * MoveSpeed;
		}
		else if (Cooldown[Slot] <= 0.f && Strike[Slot] == INDEX_NONE)
		{
			BeginStrike(Slot, Foe);
		}
		// 거의 위아래에 있으면 방향을 바꾸지 않는다 (좌우 깜빡임 방지)
		if (FMath::Abs(Delta.X) > Config.FaceDeadZone)
		{
			FaceLeft[Slot] = Delta.X < 0.f ? 1 : 0;
		}
	}
	else if (Slot == HeroSlot)
	{
		// 영웅: 싸울 적이 없으면 자리로 돌아간다
		const FVector2f Home = HeroHome - P;
		const float Dist = Home.Size();
		Desired = Dist > HeroArrive ? Home * (MoveSpeed / Dist) : FVector2f::ZeroVector;
	}
	else if (MyTeam == EYJJTeam::Enemy)
	{
		// 적: 싸울 상대가 없으면 길을 따라오다가, 가까워지면 서 있는 성으로 곧장 가서 때린다
		const float Drift = FMath::Sin(static_cast<float>(Steps) * Dt * DriftPhaseSpeed + Seed[Slot]) * Config.LateralDrift;
		const int32 Castle = NearestCastle(P);
		if (Castle == INDEX_NONE || P.X > Config.WallX + Config.CastleApproach)
		{
			Desired = FVector2f(-MoveSpeed, (Drift + LaneSteer(Slot) * LaneScale) * MoveSpeed);
			FaceLeft[Slot] = 1;
		}
		else
		{
			const FVector2f ToCastle = CastlePos(Castle) - P;
			const bool bAtCastle = CastleGap(P, Castle) <= Def.Radius + Def.Range + Config.WallReach;
			Desired = bAtCastle ? FVector2f::ZeroVector : ToCastle * (MoveSpeed / FMath::Max(ToCastle.Size(), NearZero));
			if (FMath::Abs(ToCastle.X) > Config.FaceDeadZone)
			{
				FaceLeft[Slot] = ToCastle.X < 0.f ? 1 : 0;
			}
			if (bAtCastle && Cooldown[Slot] <= 0.f && Strike[Slot] == INDEX_NONE)
			{
				BeginStrike(Slot, WallTarget);
				StrikeGen[Slot] = Castle;
			}
		}
	}
	else if (MyTeam == EYJJTeam::Player && P.X < Config.WallX)
	{
		// 성 뒤 진지의 아군: 제 길로 모여 앞으로 나간다
		const float GateY = LaneCenter(Lane[Slot]);
		const FVector2f Gate(Config.WallX + Config.GateExit, FMath::Clamp(P.Y, GateY - Config.GateHalf * GateFunnel, GateY + Config.GateHalf * GateFunnel));
		const FVector2f ToGate = Gate - P;
		Desired = ToGate * (MoveSpeed / FMath::Max(ToGate.Size(), NearZero));
		FaceLeft[Slot] = ToGate.X < 0.f ? 1 : 0;
	}
	else if (LeftBehind.X >= 0.f && P.X > LeftBehind.X)
	{
		// 지나친 진지가 뒤에 남았다: 되돌아가 부순다 (안 그러면 아무도 안 부숴 판이 끝나지 않는다)
		const FVector2f Back = LeftBehind - P;
		Desired = Back * (MoveSpeed / FMath::Max(Back.Size(), NearZero));
		FaceLeft[Slot] = 1;
	}
	else
	{
		// 대상이 없으면 앞으로 행군 (전선 끝에서는 제자리). 슬롯마다 다른 박자로 위아래로 조금씩 흔들려 줄이 퍼진다
		const float Drift = FMath::Sin(static_cast<float>(Steps) * Dt * DriftPhaseSpeed + Seed[Slot]) * Config.LateralDrift;
		Desired = FVector2f(bHoldLine ? 0.f : MarchDir * MoveSpeed, (Drift + LaneSteer(Slot) * LaneScale) * MoveSpeed);
		FaceLeft[Slot] = MarchDir < 0.f ? 1 : 0;
	}
	// 휘두르는 도중에는 돌아서지 않는다: 때린 적이 쓰러져 다음 적을 골라도 동작은 그쪽으로 끝낸다 (새로 휘두르기 시작했으면 돌아선다)
	if (bMidSwing && AttackAnim[Slot] < AttackLen[Slot])
	{
		FaceLeft[Slot] = FacedLeft;
	}

	// 오래 막혔으면 덜 붐비는 위나 아래로 비스듬히 꺾는다 (밀기는 그대로, 덩어리가 옆으로 흘러나가 넓게 퍼진다)
	const FVector2f Wanted = Desired;
	const bool bCanDetour = Slot != HeroSlot && !Def.bCamp && !Def.bCharger && !(Flags[Slot] & YJJUnitFlag::Casting) && !(MyTeam == EYJJTeam::Player && P.X < Config.WallX);
	if (bCanDetour && DetourSide[Slot] != 0)
	{
		const float Angle = FMath::DegreesToRadians(Config.DetourAngle);
		Desired = Desired * FMath::Cos(Angle) + FVector2f(0.f, DetourSide[Slot] * Desired.Size() * FMath::Sin(Angle));
	}

	// 앞이 막히면(밀려나는 쪽과 가려는 쪽이 맞서면) 파고드는 몫을 빼서 옆으로 비켜 간다 → 포개지지 않고 가로로 줄이 선다
	// 밀어내기를 지난 틱 것과 섞는다: 붐비는 곳에서 이웃끼리 서로 튕기며 덜덜 떨지 않게
	FVector2f Sep = FMath::Lerp(SepPrev[Slot], Separation(Slot), Config.SeparationSmooth);
	SepPrev[Slot] = Sep;
	// 위아래 끝 띠: 안쪽으로 밀어 끝선에 한 줄로 몰리지 않고 띠 안에 퍼지게 한다 (아래 옆으로 비켜 가기에도 같이 쓰인다)
	if (Def.bCharger)
	{
		// 아군 떼를 뚫고 지나간다
		Sep = FVector2f::ZeroVector;
	}
	if (!Def.bCamp)
	{
		Sep.Y += EdgePush(P.Y) * Dt;
	}
	const float SepSize = Sep.Size();
	if (SepSize > NearZero && !IsDashing(Slot))
	{
		const FVector2f Away = Sep / SepSize;
		const float Into = FVector2f::DotProduct(Desired, Away);
		if (Into < 0.f)
		{
			Desired -= Away * (Into * Config.CrowdSlide);
		}
	}
	const float Blend = FMath::Min(Config.Acceleration * Dt, 1.f);
	FVector2f NewVel = Vel[Slot] + (Desired - Vel[Slot]) * Blend;
	Vel[Slot] = NewVel;
	const FVector2f Kick = Impulse[Slot];
	Impulse[Slot] = Kick * FMath::Max(1.f - Config.ImpulseDamping * Dt, 0.f);
	// 걸음 한 바퀴 거리: 그림 크기에 비례하되 너무 길지 않게 (큰 보스가 멈춘 듯 보이지 않게)
	const float Stride = Def.Stride > 0.f ? Def.Stride : FMath::Clamp(Def.DrawSize * Config.WalkStrideScale, Config.WalkStrideMin, Config.WalkStrideMax);
	WalkPhase[Slot] += NewVel.Size() * Dt / FMath::Max(Stride, NearZero);

	FVector2f Next = P + (NewVel + Kick) * Dt + Sep;
	if (Def.bCamp)
	{
		// 진지는 밀려나지 않는다
		Next = P;
	}
	Next.X = FMath::Clamp(Next.X, Config.FieldMargin, Field.X - Config.FieldMargin);
	Next.Y = FMath::Clamp(Next.Y, Config.FieldMargin, Field.Y - Config.FieldMargin);
	// 길목 지형: 못 지나가는 유닛은 타원 가장자리로 밀려나 옆으로 미끄러진다
	if (!Def.bPassTerrain)
	{
		for (const FVector4f& Block : Blockers)
		{
			Next = PushOut(Next, Block, Def.Radius);
		}
	}
	// 성: 서 있는 동안 누구도 뚫고 지나가지 못한다. 적은 성을 지나 진지 안까지 들어가지 않는다
	for (int32 Castle = 0; Castle < YJJCastle::Count; ++Castle)
	{
		if (CastleUp[Castle])
		{
			const FVector2f At = CastlePos(Castle);
			Next = PushOut(Next, FVector4f(At.X, At.Y, Config.CastleHalf.X, Config.CastleHalf.Y), Def.Radius);
		}
	}
	if (MyTeam == EYJJTeam::Enemy)
	{
		Next.X = FMath::Max(Next.X, Config.WallX - Config.CastleHalf.X);
	}
	PosNext[Slot] = Next;
	UpdateStuck(Slot, P, Next, Wanted, MoveSpeed, Dt, bCanDetour);
}

void FYJJHorde::UpdateStuck(int32 Slot, const FVector2f& From, const FVector2f& To, const FVector2f& Wanted, float MoveSpeed, float Dt, bool bCanDetour)
{
	// 가려는 쪽으로 실제 얼마나 나아갔나 (속도 비율). 못 나아가면 막힌 시간이 쌓이고, 잘 가면 줄어든다
	const float WantSize = Wanted.Size();
	const float Full = MoveSpeed * Dt;
	const bool bWants = bCanDetour && WantSize > MoveSpeed * Config.StuckMinWant && Full > NearZero;
	const float Progress = bWants ? FVector2f::DotProduct(To - From, Wanted / WantSize) / Full : 1.f;
	StuckTime[Slot] = Progress < Config.StuckProgress ? StuckTime[Slot] + Dt : FMath::Max(StuckTime[Slot] - Dt * Config.StuckRecover, 0.f);
	if (StuckTime[Slot] <= 0.f)
	{
		DetourSide[Slot] = 0;
	}
	else if (DetourSide[Slot] == 0 && StuckTime[Slot] >= Config.StuckDetourTime)
	{
		// 위아래 중 덜 붐비는 쪽으로 (같으면 유닛마다 정해진 쪽). 전장 끝에 붙어 있으면 안쪽으로
		const int32 TeamId = Team[Slot];
		const float Probe = Config.DetourProbe * Config.CellSize;
		const int32 Up = CrowdAt(TeamId, From - FVector2f(0.f, Probe));
		const int32 Down = CrowdAt(TeamId, From + FVector2f(0.f, Probe));
		int8 Side = Up == Down ? ((Seed[Slot] > UE_PI) ? 1 : -1) : (Down < Up ? 1 : -1);
		if (From.Y - Probe < Config.FieldMargin)
		{
			Side = 1;
		}
		else if (From.Y + Probe > Field.Y - Config.FieldMargin)
		{
			Side = -1;
		}
		DetourSide[Slot] = Side;
	}
}

void FYJJHorde::MakeAce(int32 Slot, uint8 Tag, float Scale)
{
	if (!Alive.IsValidIndex(Slot) || !Alive[Slot])
	{
		return;
	}
	MaxHP[Slot] *= Scale;
	HP[Slot] = MaxHP[Slot];
	Damage[Slot] *= Scale;
	AceTag[Slot] = Tag;
}

void FYJJHorde::MakeSoup(int32 Slot, float Seconds)
{
	Life[Slot] = Seconds;
	Flags[Slot] |= YJJUnitFlag::Soup;
	++SoupCount;
}

float FYJJHorde::EdgePush(float Y) const
{
	if (Config.EdgeBand <= 0.f)
	{
		return 0.f;
	}
	const float Low = Config.FieldMargin + Config.EdgeBand;
	const float High = Field.Y - Config.FieldMargin - Config.EdgeBand;
	const float Depth = Y < Low ? (Low - Y) / Config.EdgeBand : (Y > High ? (High - Y) / Config.EdgeBand : 0.f);
	const float Clamped = FMath::Clamp(Depth, -1.f, 1.f);
	return Clamped * FMath::Abs(Clamped) * Config.EdgePushSpeed;
}

float FYJJHorde::PushOf(float Impact) const
{
	return Impact >= Config.ImpactPushMin ? Impact * Impact * Impact * Config.ImpactKnockback : 0.f;
}

void FYJJHorde::Hit(int32 Victim, float Amount, const FVector2f& From, int32 Attacker, bool bMelee, float Impact)
{
	if (Attacker != INDEX_NONE && Alive[Attacker])
	{
		Amount *= YJJData::CounterScale(Type[Attacker], Type[Victim]);
		Afflict(Type[Attacker], Victim, Amount);
	}
	if (Victim == StarSlot && LeapTime > 0.f)
	{
		return;
	}
	if (YJJData::Unit(Type[Victim]).bCharger)
	{
		const FYJJTuning& T = YJJData::Tune();
		for (FYJJCharger& Charger : Chargers)
		{
			if (Charger.Slot != Victim)
			{
				continue;
			}
			Amount *= Charger.bBroken ? 1.f : T.ChargerArmor;
			if (Impact >= T.ChargerStopImpact && Charger.Guard <= 0.f && Charger.Wait <= 0.f)
			{
				Charger.Stop = FMath::Max(Charger.Stop, T.ChargerStopTime);
				Charger.Guard = T.ChargerStopTime + T.ChargerStopAgain;
				ChargerEvents.Add({ EYJJChargerBeat::Stopped, Pos[Victim] });
			}
		}
	}
	const bool bWasStanding = HP[Victim] > 0.f;
	HP[Victim] -= Amount;
	Flash[Victim] = Config.HitFlashTime;
	++HitCount;
	const FVector2f Dir = Pos[Victim] - From;
	LastHitDir[Victim] = Dir.GetSafeNormal();
	// 쓰러뜨린 한 방의 공격강도. 이미 쓰러진 몸에 더 센 공격이 오면 그걸로 날아간다
	if (HP[Victim] <= 0.f)
	{
		KillImpact[Victim] = bWasStanding ? Impact : FMath::Max(KillImpact[Victim], Impact);
	}

	// 중간 별 특수 효과
	const FYJJUnitSpecial& Mine = SpecialOf(Victim);
	if (Mine.LastStandAt > 0.f && HP[Victim] > 0.f && HP[Victim] < MaxHP[Victim] * Mine.LastStandAt && !(Flags[Victim] & YJJUnitFlag::LastStandUsed))
	{
		Flags[Victim] |= YJJUnitFlag::LastStandUsed;
		HP[Victim] = FMath::Min(HP[Victim] + MaxHP[Victim] * Mine.LastStandHeal, MaxHP[Victim]);
		Rescued.Add(Pos[Victim]);
	}
	if (Attacker == INDEX_NONE || !Alive[Attacker])
	{
		return;
	}
	// 적은 성으로 가다가도 누가 치면 그 병사부터 상대한다 (여럿이 치면 가까운 쪽)
	if (Team[Victim] == static_cast<uint8>(EYJJTeam::Enemy) && Team[Attacker] != Team[Victim] && !YJJData::Unit(Type[Victim]).bCamp && !YJJData::Unit(Type[Victim]).bCharger && CanChase(Pos[Attacker]))
	{
		const bool bBusy = Target[Victim] != INDEX_NONE && IsValidTarget(Target[Victim], TargetGen[Victim]);
		if (!bBusy || FVector2f::DistSquared(Pos[Attacker], Pos[Victim]) < FVector2f::DistSquared(Pos[Target[Victim]], Pos[Victim]))
		{
			Target[Victim] = Attacker;
			TargetGen[Victim] = Gen[Attacker];
		}
		Grudge[Victim] = Target[Victim] == Attacker ? Config.GrudgeTime : Grudge[Victim];
	}
	// 영웅·보스의 큰 타격은 피해 숫자로 (수만 마리 난전 타격은 안 띄운다)
	if (BigHits.Num() < MaxBigHits && (Attacker == HeroSlot || YJJData::Unit(Type[Attacker]).bBoss))
	{
		BigHits.Add(FVector4f(Pos[Victim].X, Pos[Victim].Y, Amount, static_cast<float>(Team[Attacker])));
	}
	// 마지막 한 방이면 처치 수 (진급)
	if (bWasStanding && HP[Victim] <= 0.f && Team[Attacker] != Team[Victim])
	{
		Kills[Attacker] = static_cast<uint16>(FMath::Min<int32>(Kills[Attacker] + 1, MAX_uint16));
		LifeKills[Attacker] = static_cast<uint16>(FMath::Min<int32>(LifeKills[Attacker] + 1, MAX_uint16));
		if (AceTag[Attacker] != 0)
		{
			Flags[Victim] |= YJJUnitFlag::KilledByAce;
		}
		const FYJJUnitDef& Def = YJJData::Unit(Type[Attacker]);
		if (Def.PromoteTo != INDEX_NONE && Kills[Attacker] >= Def.PromoteKills && HP[Attacker] > 0.f)
		{
			Promote(Attacker);
		}
	}
	const FYJJUnitSpecial& Theirs = SpecialOf(Attacker);
	if (Theirs.Lifesteal > 0.f)
	{
		HP[Attacker] = FMath::Min(HP[Attacker] + Amount * Theirs.Lifesteal, MaxHP[Attacker]);
	}
	if (bMelee && Mine.Thorns > 0.f)
	{
		HP[Attacker] -= Amount * Mine.Thorns;
		Flash[Attacker] = Config.HitFlashTime;
	}
}

void FYJJHorde::Promote(int32 Slot)
{
	const FYJJUnitDef& Old = YJJData::Unit(Type[Slot]);
	const int32 NewType = Old.PromoteTo;
	const FYJJUnitDef& New = YJJData::Unit(NewType);
	// 특성·병영 레벨로 오른 배율은 그대로 가져간다
	MaxHP[Slot] *= New.HP / FMath::Max(Old.HP, NearZero);
	HP[Slot] = MaxHP[Slot];
	Damage[Slot] *= New.Damage / FMath::Max(Old.Damage, NearZero);
	AttackInterval[Slot] *= New.AttackInterval / FMath::Max(Old.AttackInterval, NearZero);
	Speed[Slot] *= New.Speed / FMath::Max(Old.Speed, NearZero);
	Splash[Slot] = Old.Splash > 0.f ? Splash[Slot] * New.Splash / Old.Splash : New.Splash;
	Type[Slot] = static_cast<uint16>(NewType);
	Kills[Slot] = 0;
	Flags[Slot] = 0;
	if (New.Radius >= Config.BigUnitRadius && Old.Radius < Config.BigUnitRadius)
	{
		BigUnits.Add(Slot);
	}
	if (New.Skill != INDEX_NONE && New.Skill != Old.Skill)
	{
		Casters.RemoveAll([Slot](const FYJJSkillCaster& Caster) { return Caster.Slot == Slot; });
		AddUnitSkills(Slot, New);
	}
	Promoted.Add({ Pos[Slot], NewType });
}

const FYJJUnitSpecial& FYJJHorde::SpecialOf(int32 Slot) const
{
	return Specials.IsValidIndex(Type[Slot]) ? Specials[Type[Slot]] : NoSpecial;
}

void FYJJHorde::BeginStrike(int32 Slot, int32 Victim)
{
	Cooldown[Slot] = AttackInterval[Slot];
	StartAttackAnim(Slot);
	Strike[Slot] = Victim;
	StrikeGen[Slot] = Victim >= 0 ? Gen[Victim] : 0;
	Windup[Slot] = AttackLen[Slot] * Config.StrikeShare;
}

void FYJJHorde::StartAttackAnim(int32 Slot)
{
	// 공격 속도가 빨라져도 동작이 다음 공격보다 길어지지 않게 공격 간격 안으로
	AttackLen[Slot] = FMath::Min(FMath::Clamp(AttackInterval[Slot] * Config.AttackAnimShare, Config.AttackAnimTime, Config.AttackAnimMax), AttackInterval[Slot]);
	AttackAnim[Slot] = AttackLen[Slot];
}

void FYJJHorde::PoseAttack(int32 Slot, float Fraction)
{
	StartAttackAnim(Slot);
	AttackAnim[Slot] = AttackLen[Slot] * (1.f - Fraction);
}

float FYJJHorde::AttackDamage(int32 Slot) const
{
	// 분노: 체력이 낮으면 더 세게
	const FYJJUnitSpecial& Mine = SpecialOf(Slot);
	const bool bFury = Mine.FuryAt > 0.f && HP[Slot] < MaxHP[Slot] * Mine.FuryAt;
	const FYJJRaceDef* Hex = HexOf(Slot);
	return Damage[Slot] * (bFury ? 1.f + Mine.FuryBonus : 1.f) * (Hex && Hex->Mez == EYJJMez::Weep ? Hex->Power : 1.f);
}

void FYJJHorde::Afflict(int32 AttackerType, int32 Victim, float& Amount)
{
	const FYJJUnitDef& Foe = YJJData::Unit(Type[Victim]);
	if (Foe.Race == INDEX_NONE || YJJData::Unit(AttackerType).Bane != Foe.Race)
	{
		return;
	}
	const FYJJRaceDef& Race = YJJData::Races()[Foe.Race];
	Amount *= Race.Damage;
	if (MezLeft[Victim] <= 0.f && Random.FRand() < Race.Chance)
	{
		MezRace[Victim] = static_cast<uint8>(Foe.Race);
		MezLeft[Victim] = Foe.Rank == EYJJRank::Normal ? Race.Time : Race.BossTime;
	}
}

void FYJJHorde::TickChargers(float Dt)
{
	const FYJJTuning& T = YJJData::Tune();
	for (int32 Index = Chargers.Num() - 1; Index >= 0; --Index)
	{
		FYJJCharger& Charger = Chargers[Index];
		const int32 Slot = Charger.Slot;
		if (!IsValidTarget(Slot, Charger.Gen))
		{
			Chargers.RemoveAtSwap(Index, EAllowShrinking::No);
			continue;
		}
		Charger.Wait = FMath::Max(Charger.Wait - Dt, 0.f);
		Charger.Stop = FMath::Max(Charger.Stop - Dt, 0.f);
		Charger.Guard = FMath::Max(Charger.Guard - Dt, 0.f);
		if (!Charger.bBroken && HP[Slot] < MaxHP[Slot] * T.ChargerBreakShare)
		{
			Charger.bBroken = true;
			Charger.Stop = T.ChargerBreakTime;
			ChargerEvents.Add({ EYJJChargerBeat::Broken, Pos[Slot] });
		}
		const bool bHeld = Charger.Wait > 0.f || Charger.Stop > 0.f;
		Flags[Slot] = bHeld ? (Flags[Slot] | YJJUnitFlag::Held) : (Flags[Slot] & ~YJJUnitFlag::Held);
		if (Charger.Wait > 0.f)
		{
			// 제자리에서 발을 구른다
			WalkPhase[Slot] += Dt * Twice;
			continue;
		}
		// 내달리는 동안만 충격파 (멈춰 섰거나 성에 닿았으면 없다)
		if (bHeld || HexOf(Slot) || Vel[Slot].Size() < Speed[Slot])
		{
			continue;
		}
		Charger.Pulse -= Dt;
		if (Charger.Pulse <= 0.f)
		{
			Charger.Pulse = T.ChargerPulse;
			DamageArea(Pos[Slot], T.ChargerRadius, Damage[Slot] * T.ChargerPulseDamage, T.ChargerPulseImpact, Opponent(static_cast<EYJJTeam>(Team[Slot])), INDEX_NONE, T.ChargerPulseHits);
			ChargerEvents.Add({ EYJJChargerBeat::Pulse, Pos[Slot] });
		}
	}
}

void FYJJHorde::SetStar(int32 Slot)
{
	StarSlot = Slot;
	StarGen = Slot != INDEX_NONE ? Gen[Slot] : 0;
	LeapTime = 0.f;
}

void FYJJHorde::HoldStar(bool bHold)
{
	if (Star() != INDEX_NONE)
	{
		Flags[StarSlot] = bHold ? (Flags[StarSlot] | YJJUnitFlag::Held) : (Flags[StarSlot] & ~YJJUnitFlag::Held);
	}
}

void FYJJHorde::LeapStar(const FVector2f& To, float Time)
{
	LeapFrom = Pos[StarSlot];
	LeapTo = To;
	LeapAge = 0.f;
	LeapTime = Time;
}

void FYJJHorde::TickLeap(float Dt)
{
	if (LeapTime <= 0.f)
	{
		return;
	}
	LeapAge += Dt;
	if (Star() == INDEX_NONE || LeapAge >= LeapTime)
	{
		LeapTime = 0.f;
		return;
	}
	Pos[StarSlot] = FMath::Lerp(LeapFrom, LeapTo, FMath::SmoothStep(0.f, 1.f, LeapAge / LeapTime));
}

void FYJJHorde::SetSpecials(const TArray<FYJJUnitSpecial>& InSpecials)
{
	Specials = InSpecials;
}

void FYJJHorde::HealTeam(EYJJTeam InTeam, float Fraction)
{
	for (int32 Slot = 0; Slot < HighWaterMark; ++Slot)
	{
		if (Alive[Slot] && Team[Slot] == static_cast<uint8>(InTeam))
		{
			HP[Slot] = FMath::Min(HP[Slot] + MaxHP[Slot] * Fraction, MaxHP[Slot]);
		}
	}
}

int32 FYJJHorde::FindEnemyNear(const FVector2f& Center, float Radius, EYJJTeam Victims, int32 Skip) const
{
	const FYJJGrid& Grid = Grids[TeamIndex(Victims)];
	const FIntPoint Min = Grid.CellOf(Center - FVector2f(Radius));
	const FIntPoint Max = Grid.CellOf(Center + FVector2f(Radius));
	float BestDistSq = Radius * Radius;
	int32 Best = INDEX_NONE;
	for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
	{
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			const int32 Cell = Grid.Index(X, Y);
			for (int32 Item = Grid.Start[Cell]; Item < Grid.Start[Cell + 1]; ++Item)
			{
				const int32 Other = Grid.Items[Item];
				const float DistSq = FVector2f::DistSquared(Center, Pos[Other]);
				if (Other != Skip && Alive[Other] && HP[Other] > 0.f && DistSq < BestDistSq)
				{
					BestDistSq = DistSq;
					Best = Other;
				}
			}
		}
	}
	return Best;
}

int32 FYJJHorde::DamageArea(const FVector2f& Center, float Radius, float Amount, float Impact, EYJJTeam Victims, int32 Attacker, int32 MaxHits, float PushScale)
{
	const float Knockback = PushOf(Impact) * PushScale;
	int32 Killed = 0;
	int32 Hits = 0;
	const FYJJGrid& Grid = Grids[TeamIndex(Victims)];
	const FIntPoint Min = Grid.CellOf(Center - FVector2f(Radius));
	const FIntPoint Max = Grid.CellOf(Center + FVector2f(Radius));
	const float RadiusSq = Radius * Radius;
	for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
	{
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			const int32 Cell = Grid.Index(X, Y);
			for (int32 Item = Grid.Start[Cell]; Item < Grid.Start[Cell + 1]; ++Item)
			{
				const int32 Other = Grid.Items[Item];
				if (!Alive[Other] || Team[Other] != static_cast<uint8>(Victims) || FVector2f::DistSquared(Center, Pos[Other]) > RadiusSq)
				{
					continue;
				}
				// 상한은 아직 서 있는 것만 센다 (쓰러져 치워지기 전인 것은 빼고)
				if (MaxHits > 0 && HP[Other] > 0.f && Hits++ >= MaxHits)
				{
					return Killed;
				}
				const bool bWasUp = HP[Other] > 0.f;
				Hit(Other, Amount, Center, Attacker, Attacker != INDEX_NONE, Impact);
				if (bWasUp && HP[Other] <= 0.f)
				{
					++Killed;
				}
				if (Knockback > 0.f)
				{
					// 가벼울수록, 가운데일수록 멀리 날아간다
					const FVector2f Delta = Pos[Other] - Center;
					const float Dist = Delta.Size();
					const float Falloff = 1.f - Dist / FMath::Max(Radius, NearZero);
					const FVector2f Dir = Dist > NearZero ? Delta / Dist : FVector2f(1.f, 0.f);
					Impulse[Other] += Dir * (Knockback * Falloff / FMath::Max(YJJData::Unit(Type[Other]).Mass, NearZero));
				}
			}
		}
	}
	return Killed;
}

int32 FYJJHorde::CountNear(const FVector2f& Center, float Radius, EYJJTeam Victims, int32 Cap) const
{
	const FYJJGrid& Grid = Grids[TeamIndex(Victims)];
	const FIntPoint Min = Grid.CellOf(Center - FVector2f(Radius));
	const FIntPoint Max = Grid.CellOf(Center + FVector2f(Radius));
	const float RadiusSq = Radius * Radius;
	int32 Count = 0;
	for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
	{
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			const int32 Cell = Grid.Index(X, Y);
			for (int32 Item = Grid.Start[Cell]; Item < Grid.Start[Cell + 1]; ++Item)
			{
				const int32 Other = Grid.Items[Item];
				if (Alive[Other] && Team[Other] == static_cast<uint8>(Victims) && FVector2f::DistSquared(Center, Pos[Other]) <= RadiusSq && ++Count >= Cap)
				{
					return Count;
				}
			}
		}
	}
	return Count;
}

void FYJJHorde::Shoot(int32 Slot, int32 Victim)
{
	const FYJJUnitDef& Def = YJJData::Unit(Type[Slot]);
	const EYJJTeam MyTeam = static_cast<EYJJTeam>(Team[Slot]);
	const int32 Shots = Multishot[Slot];
	int32 LastAimed = Victim;
	for (int32 Shot = 0; Shot < Shots; ++Shot)
	{
		// 첫 발은 대상, 나머지는 대상 근처의 다른 적
		int32 Aimed = Victim;
		if (Shot > 0)
		{
			Aimed = FindEnemyNear(Pos[Victim], Config.MultishotSpread, Opponent(MyTeam), LastAimed);
			Aimed = Aimed != INDEX_NONE ? Aimed : Victim;
			LastAimed = Aimed;
		}
		++ShotCount;
		FYJJProjectile& Arrow = Projectiles.AddDefaulted_GetRef();
		Arrow.Start = Pos[Slot];
		Arrow.Pos = Pos[Slot];
		Arrow.Aim = Pos[Aimed];
		Arrow.Target = Aimed;
		Arrow.TargetGen = Gen[Aimed];
		Arrow.Damage = AttackDamage(Slot);
		Arrow.Splash = FMath::Max(Splash[Slot], SpecialOf(Slot).ArrowSplash);
		Arrow.Impact = Def.Impact;
		Arrow.PushScale = SpecialOf(Slot).KnockbackScale;
		Arrow.Speed = Def.ProjectileSpeed;
		Arrow.Team = MyTeam;
		Arrow.Frame = static_cast<uint8>(Def.ProjectileFrame);
		Arrow.SourceType = Type[Slot];
	}
}

void FYJJHorde::ApplyAttacks()
{
	for (int32 Slot = 0; Slot < HighWaterMark; ++Slot)
	{
		const int32 Victim = Pending[Slot];
		if (!Alive[Slot] || Victim == INDEX_NONE)
		{
			continue;
		}
		if (Victim == WallTarget)
		{
			CastleDamage[StrikeGen[Slot]] += AttackDamage(Slot);
			++HitCount;
			continue;
		}
		const FYJJUnitDef& Def = YJJData::Unit(Type[Slot]);
		if (Def.ProjectileSpeed > 0.f)
		{
			Shoot(Slot, Victim);
		}
		else if (Splash[Slot] > 0.f)
		{
			DamageArea(Pos[Victim], Splash[Slot], AttackDamage(Slot), Def.Impact, Opponent(static_cast<EYJJTeam>(Team[Slot])), Slot, 0, SpecialOf(Slot).KnockbackScale);
			if (Def.bBoss || Def.bHero)
			{
				Slashes.Add({ Pos[Victim], Splash[Slot], Pos[Victim].X >= Pos[Slot].X ? 1.f : -1.f, Type[Slot] });
			}
		}
		else
		{
			Hit(Victim, AttackDamage(Slot), Pos[Slot], Slot, true, Def.Impact);
		}
		if (Def.ProjectileSpeed <= 0.f && HitSparks.Num() < MaxSparks)
		{
			// 난전 불꽃: 맞은 쪽으로 조금 치우친 자리
			HitSparks.Add(FMath::Lerp(Pos[Slot], Pos[Victim], SparkLean));
		}
	}
}

void FYJJHorde::StartCharge(const FVector2f& Toward, float Duration, float InSpeed, float DamageScale, float Radius, float Impact, float HitInterval)
{
	if (HeroSlot == INDEX_NONE || !Alive[HeroSlot])
	{
		return;
	}
	const FVector2f Delta = Toward - Pos[HeroSlot];
	ChargeDir = Delta.SizeSquared() > NearZero ? Delta.GetSafeNormal() : FVector2f(1.f, 0.f);
	ChargeLeft = Duration;
	ChargeTick = 0.f;
	ChargeSpeed = InSpeed;
	ChargeDamageScale = DamageScale;
	ChargeRadius = Radius;
	ChargeImpact = Impact;
	ChargeHitInterval = HitInterval;
}

void FYJJHorde::TickCharge(float Dt)
{
	if (ChargeLeft <= 0.f)
	{
		return;
	}
	ChargeLeft -= Dt;
	if (HeroSlot == INDEX_NONE || !Alive[HeroSlot])
	{
		ChargeLeft = 0.f;
		return;
	}
	ChargeTick -= Dt;
	if (ChargeTick > 0.f)
	{
		return;
	}
	ChargeTick = ChargeHitInterval;
	// 영웅 바로 앞을 쓸어 버린다: 맞은 적은 돌격 방향으로 날아간다
	const FVector2f Ahead = Pos[HeroSlot] + ChargeDir * ChargeRadius * HalfShare;
	DamageArea(Ahead, ChargeRadius, AttackDamage(HeroSlot) * ChargeDamageScale, ChargeImpact, EYJJTeam::Enemy, HeroSlot);
	Slashes.Add({ Ahead, ChargeRadius, ChargeDir.X >= 0.f ? 1.f : -1.f, Type[HeroSlot] });
}

void FYJJHorde::AddUnitSkills(int32 Slot, const FYJJUnitDef& Def)
{
	// 첫 스킬 (영웅은 판 시작에 SetSkills 로 바꾼다) + 보스의 나머지 저절로 쓰는 스킬
	if (Def.Skill != INDEX_NONE)
	{
		AddCaster(Slot, Def.Skill);
	}
	for (const int32 Skill : Def.AutoSkills)
	{
		if (Skill != Def.Skill)
		{
			AddCaster(Slot, Skill);
		}
	}
}

void FYJJHorde::AddCaster(int32 Slot, int32 Skill)
{
	FYJJSkillCaster& Caster = Casters.AddDefaulted_GetRef();
	Caster.Slot = Slot;
	Caster.Gen = Gen[Slot];
	Caster.Skill = Skill;
	Caster.Cooldown = YJJData::Skill(Caster.Skill).FirstDelay;
	Caster.Windup = NoWindup;
}

FYJJSkillCaster* FYJJHorde::FindCaster(int32 Slot, int32 Skill)
{
	return Casters.FindByPredicate([this, Slot, Skill](const FYJJSkillCaster& Caster) { return Caster.Slot == Slot && Caster.Skill == Skill && IsValidTarget(Slot, Caster.Gen); });
}

const FYJJSkillCaster* FYJJHorde::FindCaster(int32 Slot, int32 Skill) const
{
	return Casters.FindByPredicate([this, Slot, Skill](const FYJJSkillCaster& Caster) { return Caster.Slot == Slot && Caster.Skill == Skill && IsValidTarget(Slot, Caster.Gen); });
}

bool FYJJHorde::AnyStrongNear(const FVector2f& Center, float Radius, EYJJTeam InTeam) const
{
	for (const int32 Big : BigUnits)
	{
		if (Alive[Big] && Team[Big] == static_cast<uint8>(InTeam) && FVector2f::DistSquared(Center, Pos[Big]) <= Radius * Radius)
		{
			const FYJJUnitDef& Def = YJJData::Unit(Type[Big]);
			if (Def.bBoss || Def.bCamp)
			{
				return true;
			}
		}
	}
	return false;
}

bool FYJJHorde::IsCasting(int32 Slot) const
{
	return Casters.ContainsByPredicate([Slot](const FYJJSkillCaster& Caster) { return Caster.Slot == Slot && (Caster.Windup >= 0.f || Caster.HitsLeft > 0 || Caster.Recover > 0.f); });
}

FVector2f FYJJHorde::SkillCenter(const FYJJSkillCaster& Caster) const
{
	const FYJJSkillDef& Skill = YJJData::Skill(Caster.Skill);
	return Pos[Caster.Slot] + FVector2f(Caster.Dir * Skill.Radius * Skill.Reach, 0.f);
}

void FYJJHorde::SetSkills(int32 Slot, TConstArrayView<int32> InSkills)
{
	Casters.RemoveAll([Slot](const FYJJSkillCaster& Caster) { return Caster.Slot == Slot; });
	if (!Alive.IsValidIndex(Slot) || !Alive[Slot])
	{
		return;
	}
	Flags[Slot] &= ~YJJUnitFlag::Casting;
	for (const int32 Skill : InSkills)
	{
		if (YJJData::Skills().IsValidIndex(Skill))
		{
			AddCaster(Slot, Skill);
		}
	}
}

bool FYJJHorde::CastSkill(int32 Slot, int32 Skill, float Dir)
{
	FYJJSkillCaster* Caster = FindCaster(Slot, Skill);
	if (!Caster || Caster->Cooldown > 0.f || IsCasting(Slot))
	{
		return false;
	}
	Caster->Dir = Dir < 0.f ? -1.f : 1.f;
	BeginSkill(*Caster);
	return true;
}

void FYJJHorde::DebugReadySkill(int32 Slot, int32 Skill)
{
	if (FYJJSkillCaster* Caster = FindCaster(Slot, Skill))
	{
		Caster->Cooldown = 0.f;
	}
}

float FYJJHorde::SkillReady(int32 Slot, int32 Skill) const
{
	const FYJJSkillCaster* Caster = FindCaster(Slot, Skill);
	if (!Caster)
	{
		return -1.f;
	}
	if (Caster->Windup >= 0.f || Caster->HitsLeft > 0 || Caster->Recover > 0.f)
	{
		return 0.f;
	}
	const float Full = YJJData::Skill(Caster->Skill).Cooldown;
	return Full > 0.f ? 1.f - Caster->Cooldown / Full : 1.f;
}

void FYJJHorde::BeginSkill(FYJJSkillCaster& Caster)
{
	const FYJJSkillDef& Skill = YJJData::Skill(Caster.Skill);
	Caster.Windup = Skill.Windup;
	Caster.Cooldown = Skill.Cooldown;
	Caster.Recover = 0.f;
	Caster.Kills = 0;
	Flags[Caster.Slot] |= YJJUnitFlag::Casting;
	FaceLeft[Caster.Slot] = Caster.Dir < 0.f ? 1 : 0;
	FYJJSkillEvent& Event = SkillEvents.AddDefaulted_GetRef();
	Event.Phase = EYJJSkillPhase::Windup;
	Event.Skill = Caster.Skill;
	Event.Team = static_cast<EYJJTeam>(Team[Caster.Slot]);
	Event.Pos = SkillCenter(Caster);
	Event.Dir = Caster.Dir;
}

void FYJJHorde::TickSkills(float Dt)
{
	DashSlot = INDEX_NONE;
	// 한 유닛에 스킬이 여럿일 수 있다: 표시는 다 지우고, 기를 모으거나 쓰는 시전자만 다시 켠다
	for (const FYJJSkillCaster& Caster : Casters)
	{
		if (Alive.IsValidIndex(Caster.Slot))
		{
			Flags[Caster.Slot] &= ~YJJUnitFlag::Casting;
		}
	}
	for (int32 Index = Casters.Num() - 1; Index >= 0; --Index)
	{
		FYJJSkillCaster& Caster = Casters[Index];
		const int32 Slot = Caster.Slot;
		if (!IsValidTarget(Slot, Caster.Gen))
		{
			Casters.RemoveAtSwap(Index, EAllowShrinking::No);
			continue;
		}
		const FYJJSkillDef& Skill = YJJData::Skill(Caster.Skill);
		const EYJJTeam MyTeam = static_cast<EYJJTeam>(Team[Slot]);
		Caster.Cooldown = FMath::Max(Caster.Cooldown - Dt, 0.f);
		// 0) 다 쓰고 자세 풀기: 제자리에 멈춰 있다
		if (Caster.Recover > 0.f)
		{
			Flags[Slot] |= YJJUnitFlag::Casting;
			Caster.Recover -= Dt;
			continue;
		}
		// 1) 기 모으기: 멈춰 서 있다가 다 모이면 쓰기 시작
		if (Caster.Windup >= 0.f)
		{
			Flags[Slot] |= YJJUnitFlag::Casting;
			Caster.Windup -= Dt;
			if (Caster.Windup >= 0.f)
			{
				// 천천히 들어 올려 버티다가 끝에 홱: 맞는 순간과 내려치는 그림이 딱 맞는다
				const float Done = 1.f - Caster.Windup / FMath::Max(Skill.Windup, NearZero);
				if (Skill.DashSpeed > 0.f)
				{
					// 돌진: 들어 올리지 않고 움츠리기만 한다
					PoseAttack(Slot, Config.SkillDashCrouch * Done);
					continue;
				}
				PoseAttack(Slot, Config.StrikeShare * FMath::Lerp(FMath::Pow(Done, Config.SkillSlamPower), 1.f - FMath::Square(1.f - Done), Config.SkillRaiseShare));
				continue;
			}
			Caster.Windup = NoWindup;
			Caster.HitsLeft = Skill.Hits;
			Caster.HitTimer = 0.f;
		}
		// 2) 쓸기: HitInterval 마다 원 안 상대를 치고 날린다
		if (Caster.HitsLeft > 0)
		{
			Flags[Slot] |= YJJUnitFlag::Casting;
			Caster.HitTimer -= Dt;
			if (Skill.DashSpeed > 0.f)
			{
				DashSlot = Slot;
				DashVelocity = Skill.DashSpeed * Caster.Dir;
				AttackAnim[Slot] = 0.f;
			}
			if (Caster.HitTimer > 0.f)
			{
				if (Skill.DashSpeed > 0.f)
				{
					continue;
				}
				// 여러 번 치는 스킬: 다음 타격 앞 절반 동안 다시 들어 올린다
				const float Wait = Caster.HitTimer / FMath::Max(Skill.HitInterval, NearZero);
				if (Wait < HalfShare)
				{
					PoseAttack(Slot, Config.StrikeShare * (1.f - Wait));
				}
				continue;
			}
			Caster.HitTimer = Skill.HitInterval;
			--Caster.HitsLeft;
			const FVector2f Center = SkillCenter(Caster);
			Caster.Kills += DamageArea(Center, Skill.Radius, Damage[Slot] * Skill.DamageScale, Skill.Impact, Opponent(MyTeam), Slot);
			if (Skill.DashSpeed <= 0.f)
			{
				PoseAttack(Slot, Config.StrikeShare);
			}
			// 붓 초승달: 앞 쓸기는 한쪽, 제자리 회오리는 양쪽
			Slashes.Add({ Center, Skill.Radius, Caster.Dir, Type[Slot] });
			if (Skill.Reach <= 0.f)
			{
				Slashes.Add({ Center, Skill.Radius, -Caster.Dir, Type[Slot] });
			}
			FYJJSkillEvent& Event = SkillEvents.AddDefaulted_GetRef();
			Event.Phase = EYJJSkillPhase::Hit;
			Event.Skill = Caster.Skill;
			Event.Team = MyTeam;
			Event.Pos = Center;
			Event.Dir = Caster.Dir;
			Event.Kills = Caster.Kills;
			Event.bLast = Caster.HitsLeft == 0;
			Caster.Recover = Event.bLast ? Skill.Recover : 0.f;
			continue;
		}
		// 3) 저절로 쓰는 스킬: 바라보는 쪽 원 안에 상대가 충분하면
		if (Skill.Trigger == EYJJSkillTrigger::Auto && Caster.Cooldown <= 0.f && !(Flags[Slot] & YJJUnitFlag::Held) && !IsCasting(Slot))
		{
			Caster.Dir = FaceLeft[Slot] ? -1.f : 1.f;
			if (CountNear(SkillCenter(Caster), Skill.Radius, Opponent(MyTeam), Skill.AutoCount) >= Skill.AutoCount)
			{
				BeginSkill(Caster);
			}
		}
	}
}

void FYJJHorde::UpdateProjectiles(float Dt)
{
	for (int32 Index = Projectiles.Num() - 1; Index >= 0; --Index)
	{
		FYJJProjectile& Shot = Projectiles[Index];
		if (IsValidTarget(Shot.Target, Shot.TargetGen))
		{
			Shot.Aim = Pos[Shot.Target];
		}
		const FVector2f Delta = Shot.Aim - Shot.Pos;
		const float Dist = Delta.Size();
		const float Move = Shot.Speed * Dt;
		if (Dist > Move)
		{
			Shot.Pos += Delta * (Move / Dist);
			continue;
		}

		const EYJJTeam Victims = Opponent(Shot.Team);
		if (Shot.Splash > 0.f)
		{
			DamageArea(Shot.Aim, Shot.Splash, Shot.Damage, Shot.Impact, Victims, INDEX_NONE, 0, Shot.PushScale);
			// 영웅·보스가 던진 것은 떨어진 자리에 그 영웅의 휘두르기 효과 (투척꾼 폭탄: 냄비 먼지 쾅)
			const FYJJUnitDef* Source = Shot.SourceType != INDEX_NONE ? &YJJData::Unit(Shot.SourceType) : nullptr;
			if (Source && (Source->bHero || Source->bBoss))
			{
				Slashes.Add({ Shot.Aim, Shot.Splash, Shot.Aim.X >= Shot.Start.X ? 1.f : -1.f, Shot.SourceType });
			}
		}
		else
		{
			// 대상이 먼저 죽었으면 떨어진 자리 근처의 다른 적이 맞는다
			const int32 Victim = IsValidTarget(Shot.Target, Shot.TargetGen) ? Shot.Target : FindEnemyNear(Shot.Aim, Config.ArrowHitRadius, Victims, INDEX_NONE);
			if (Victim != INDEX_NONE)
			{
				float Amount = Shot.Damage * YJJData::CounterScale(Shot.SourceType, Type[Victim]);
				Afflict(Shot.SourceType, Victim, Amount);
				Hit(Victim, Amount, Shot.Start, INDEX_NONE, false, Shot.Impact);
			}
		}
		Projectiles.RemoveAtSwap(Index, EAllowShrinking::No);
	}
}

void FYJJHorde::CollectDead()
{
	Front[0] = Front[1] = -1.f;
	TroopFront = -1.f;
	for (int32 Slot = 0; Slot < HighWaterMark; ++Slot)
	{
		if (!Alive[Slot])
		{
			continue;
		}
		const EYJJTeam MyTeam = static_cast<EYJJTeam>(Team[Slot]);
		if (HP[Slot] > 0.f)
		{
			float& F = Front[TeamIndex(MyTeam)];
			F = F < 0.f ? Pos[Slot].X : (MyTeam == EYJJTeam::Player ? FMath::Max(F, Pos[Slot].X) : FMath::Min(F, Pos[Slot].X));
			if (MyTeam == EYJJTeam::Player && Slot != HeroSlot && Pos[Slot].X > Config.WallX)
			{
				TroopFront = FMath::Max(TroopFront, Pos[Slot].X);
			}
			continue;
		}
		// 부활: 처음 쓰러질 때 한 번 다시 일어난다
		const FYJJUnitSpecial& Mine = SpecialOf(Slot);
		if (Mine.ReviveHP > 0.f && !(Flags[Slot] & (YJJUnitFlag::Revived | YJJUnitFlag::Faded)))
		{
			Flags[Slot] |= YJJUnitFlag::Revived;
			HP[Slot] = MaxHP[Slot] * Mine.ReviveHP;
			Rescued.Add(Pos[Slot]);
			continue;
		}
		FYJJDeath& Death = Deaths.AddDefaulted_GetRef();
		Death.Pos = Pos[Slot];
		Death.Fling = LastHitDir[Slot] * (Config.DeathFlingPerImpact * KillImpact[Slot]) + Impulse[Slot];
		Death.Impact = KillImpact[Slot];
		Death.Type = Type[Slot];
		Death.Look = LookOf(Slot);
		Death.Team = MyTeam;
		Death.bFaceLeft = FaceLeft[Slot] != 0;
		Death.AceTag = AceTag[Slot];
		Death.LifeKills = LifeKills[Slot];
		Death.bByAce = (Flags[Slot] & YJJUnitFlag::KilledByAce) != 0;
		Death.bFaded = (Flags[Slot] & YJJUnitFlag::Faded) != 0;
		SoupCount -= (Flags[Slot] & YJJUnitFlag::Soup) ? 1 : 0;

		Alive[Slot] = 0;
		++Gen[Slot];
		--TeamCount[TeamIndex(MyTeam)];
		FreeSlots.Add(Slot);
		BigUnits.RemoveSwap(Slot, EAllowShrinking::No);
		if (Slot == HeroSlot)
		{
			HeroSlot = INDEX_NONE;
		}
	}
}

void FYJJHorde::Step(float Dt)
{
	const double StartTime = FPlatformTime::Seconds();
	double Lap = StartTime;
	auto EndPhase = [this, &Lap](EYJJHordePhase Phase)
	{
		const double Now = FPlatformTime::Seconds();
		PhaseMs[static_cast<int32>(Phase)] = static_cast<float>((Now - Lap) * MsPerSecond);
		Lap = Now;
	};

	BuildGrids();
	EndPhase(EYJJHordePhase::Grid);

	const int32 NumChunks = FMath::DivideAndRoundUp(HighWaterMark, ParallelChunk);
	ParallelFor(NumChunks, [this, Dt](int32 Chunk)
	{
		const int32 Begin = Chunk * ParallelChunk;
		const int32 End = FMath::Min(Begin + ParallelChunk, HighWaterMark);
		for (int32 Slot = Begin; Slot < End; ++Slot)
		{
			if (Alive[Slot])
			{
				ThinkAndMove(Slot, Dt);
			}
		}
	});
	EndPhase(EYJJHordePhase::Think);

	for (int32 Slot = 0; Slot < HighWaterMark; ++Slot)
	{
		if (Alive[Slot])
		{
			Pos[Slot] = PosNext[Slot];
			if (Life[Slot] > 0.f)
			{
				Life[Slot] -= Dt;
				if (Life[Slot] <= 0.f)
				{
					HP[Slot] = 0.f;
					Flags[Slot] |= YJJUnitFlag::Faded;
				}
			}
		}
	}

	ApplyAttacks();
	TickCharge(Dt);
	TickSkills(Dt);
	TickChargers(Dt);
	TickLeap(Dt);
	UpdateProjectiles(Dt);
	EndPhase(EYJJHordePhase::Combat);
	CollectDead();
	EndPhase(EYJJHordePhase::Cleanup);
	if (Config.ReorderTicks > 0 && Steps % Config.ReorderTicks == 0)
	{
		const double ReorderStart = FPlatformTime::Seconds();
		Reorder();
		ReorderMs = static_cast<float>((FPlatformTime::Seconds() - ReorderStart) * MsPerSecond);
	}
	++Steps;

	StepMs = static_cast<float>((FPlatformTime::Seconds() - StartTime) * MsPerSecond);
}
