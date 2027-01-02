#include "Sim/YJJBattle.h"
#include "Data/YJJGameData.h"
#include "YJJWave.h"

/*
 * 판의 긴장: 총공세, 돌격 엘리트, 보스 등장과 발구르기·도약, 영웅 직접 조종.
 * 모두 걸음 사이(게임 스레드)에만 무리를 건드린다.
 */

float FYJJBattle::AssaultScale() const
{
	return 1.f + YJJData::Tune().AssaultGrow * FMath::Max(AssaultCount - 1, 0);
}

void FYJJBattle::TickAssault(float Dt)
{
	// 진지가 몇 안 남았거나 오래 끌면 적이 모든 길로 쏟아진다. 한 번 할 때마다 더 세다 (판이 늘어지지 않게)
	const FYJJTuning& T = YJJData::Tune();
	int32 Standing = 0;
	for (const FYJJLineProp& Prop : LineProps)
	{
		Standing += Prop.bDown ? 0 : 1;
	}
	if (Standing == 0 || bEnding)
	{
		AssaultWarn = AssaultLeft = 0.f;
		return;
	}
	if (AssaultLeft > 0.f)
	{
		AssaultLeft -= Dt;
		if (AssaultLeft <= 0.f)
		{
			AssaultNext = Time + T.AssaultAgain;
		}
		return;
	}
	if (AssaultWarn > 0.f)
	{
		AssaultWarn -= Dt;
		if (AssaultWarn <= 0.f)
		{
			AssaultLeft = T.AssaultLength;
			Sounds.Add(SoundAssault);
			++ShakeRequests;
		}
		return;
	}
	if (Time >= AssaultNext || (AssaultCount == 0 && Standing <= T.AssaultCamps))
	{
		++AssaultCount;
		AssaultWarn = T.AssaultWarnTime;
		AddEvent(EYJJTalkTrigger::Assault, AssaultCount);
		Sounds.Add(SoundBossAppear);
		UE_LOG(LogYJJWave, Display, TEXT("[Battle] 총공세 %d번째 (%.0f초, 남은 진지 %d)"), AssaultCount, Time, Standing);
	}
}

void FYJJBattle::TickChargerCall(float Dt)
{
	const FYJJStageDef& Def = StageDef();
	if (Def.Chargers.Num() == 0 || bEnding)
	{
		return;
	}
	ChargerTimer -= Dt;
	if (ChargerTimer > 0.f)
	{
		return;
	}
	ChargerTimer = Def.ChargerEvery;
	// 아군이 가장 많이 모인 열린 길로
	int32 Best = INDEX_NONE;
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		if (LaneOpen(Lane) && (Best == INDEX_NONE || Lanes[Lane].Allies > Lanes[Best].Allies))
		{
			Best = Lane;
		}
	}
	if (Best == INDEX_NONE)
	{
		return;
	}
	const int32 Unit = Def.Chargers[ChargerTurn++ % Def.Chargers.Num()];
	SpawnEnemy(Unit, Best);
	FYJJEffect& Warn = AddEffect(EYJJEffectKind::ChargeWarn, FVector2f(FieldWidth * Half, Horde.LaneCenter(Best)), YJJData::Tune().ChargerWarnTime, FieldHeight / YJJLane::Count);
	Warn.Tag = Best;
	AddEvent(EYJJTalkTrigger::Charger, Unit);
	Sounds.Add(SoundChargerWarn);
	UE_LOG(LogYJJWave, Display, TEXT("[Battle] 돌격 엘리트 %s: 길 %d (%.0f초)"), *YJJData::Unit(Unit).Id.ToString(), Best, Time);
}

void FYJJBattle::BeginBossShow(int32 Slot)
{
	const FYJJTuning& T = YJJData::Tune();
	Horde.SetStar(Slot);
	Horde.HoldStar(true);
	BossBeat = EYJJBossBeat::Intro;
	BossBeatLeft = T.BossIntroTime * T.BossIntroScale;
	BossIntroLeft = T.BossIntroTime;
	BossStompCount = 0;
}

float FYJJBattle::BossFury() const
{
	return BossBeat == EYJJBossBeat::Stomp ? static_cast<float>(BossStompCount + 1) / FMath::Max(YJJData::Tune().BossStomps, 1) : 0.f;
}

void FYJJBattle::BossQuake(float Radius, float Damage, float Impact, float Life, float Shake, const FName& Sound)
{
	const int32 Boss = Horde.Star();
	const FVector2f At = Horde.Pos[Boss];
	Horde.DamageArea(At, Radius, Horde.DamageOf(Boss) * Damage, Impact, EYJJTeam::Player);
	AddEffect(EYJJEffectKind::Quake, At, Life, Radius, BossFury());
	Sounds.Add(Sound);
	Sounds.Add(SoundSmack);
	++ShakeRequests;
	ShakePower = Shake;
}

FVector2f FYJJBattle::BossLeapSpot(const FVector2f& From)
{
	// 닿는 거리 안의 아군 몇을 무작위로 골라, 둘레에 아군이 가장 많은 자리로
	const FYJJTuning& T = YJJData::Tune();
	const int32 Samples = FMath::RoundToInt(T.ThrowSamples);
	FVector2f Best = From;
	int32 BestCount = 0;
	for (int32 Try = 0, Found = 0; Try < Samples * FMath::RoundToInt(T.ThrowSampleTries) && Found < Samples; ++Try)
	{
		const int32 Slot = Random.RandHelper(FMath::Max(Horde.HighWater(), 1));
		if (!Horde.Alive[Slot] || Horde.Team[Slot] != static_cast<uint8>(EYJJTeam::Player) || Horde.Pos[Slot].X < CampEdgeX || FVector2f::DistSquared(Horde.Pos[Slot], From) > T.BossLeapRange * T.BossLeapRange)
		{
			continue;
		}
		++Found;
		const int32 Near = Horde.CountNear(Horde.Pos[Slot], T.BossSlamRadius, EYJJTeam::Player, MAX_int32);
		if (Near > BestCount)
		{
			BestCount = Near;
			Best = Horde.Pos[Slot];
		}
	}
	return Best;
}

void FYJJBattle::TickBossShow(float Dt)
{
	const FYJJTuning& T = YJJData::Tune();
	const int32 Boss = Horde.Star();
	if (Boss == INDEX_NONE)
	{
		BossBeat = EYJJBossBeat::Rest;
		// 둘째 보스가 남아 있으면 그 보스가 이어받는다
		for (int32 Slot = 0; BossBeatLeft > 0.f && Slot < Horde.HighWater(); ++Slot)
		{
			if (Horde.Alive[Slot] && YJJData::Unit(Horde.Type[Slot]).bBoss)
			{
				Horde.SetStar(Slot);
				BossBeatLeft = T.BossRageFirst;
				return;
			}
		}
		BossBeatLeft = 0.f;
		return;
	}
	BossBeatLeft = FMath::Max(BossBeatLeft - Dt, KINDA_SMALL_NUMBER);
	const bool bDone = BossBeatLeft <= KINDA_SMALL_NUMBER;
	const float Raised = Horde.StrikeShare();
	switch (BossBeat)
	{
	case EYJJBossBeat::Rest:
		if (bDone && !Horde.IsCastingSkill(Boss) && Horde.CountNear(Horde.Pos[Boss], T.BossRageNear, EYJJTeam::Player, T.BossRageNeed) >= T.BossRageNeed)
		{
			BossBeat = EYJJBossBeat::Stomp;
			BossBeatLeft = T.BossStompGap;
			BossStompCount = 0;
			Horde.HoldStar(true);
			UE_LOG(LogYJJWave, Display, TEXT("[Battle] 보스 발구르기 시작 (%.0f초)"), Time);
		}
		break;
	case EYJJBossBeat::Intro:
		Horde.PoseStar(Raised * (1.f - BossBeatLeft / FMath::Max(T.BossIntroTime * T.BossIntroScale, KINDA_SMALL_NUMBER)));
		if (bDone)
		{
			BossBeat = EYJJBossBeat::Rest;
			BossBeatLeft = T.BossRageFirst;
			Horde.HoldStar(false);
		}
		break;
	case EYJJBossBeat::Stomp:
		Horde.PoseStar(Raised * (1.f - BossBeatLeft / T.BossStompGap));
		if (bDone)
		{
			BossQuake(T.BossStompRadius + T.BossStompGrow * BossStompCount, T.BossStompDamage, T.BossStompImpact, T.BossStompTime, T.BossStompShake * BossFury() * Twice, BossScreams[FMath::Min(BossStompCount, static_cast<int32>(UE_ARRAY_COUNT(BossScreams)) - 1)]);
			BossBeatLeft = T.BossStompGap;
			if (++BossStompCount >= T.BossStomps)
			{
				BossBeat = EYJJBossBeat::Crouch;
				BossBeatLeft = T.BossCrouchTime;
			}
		}
		break;
	case EYJJBossBeat::Crouch:
		Horde.PoseStar(Raised * (1.f - BossBeatLeft / T.BossCrouchTime) * Half);
		if (bDone)
		{
			const FVector2f Spot = BossLeapSpot(Horde.Pos[Boss]);
			Horde.LeapStar(Spot, T.BossLeapTime);
			AddEffect(EYJJEffectKind::LeapShadow, Spot, T.BossLeapTime, T.BossSlamRadius);
			Sounds.Add(SoundBossLeap);
			BossBeat = EYJJBossBeat::Leap;
			BossBeatLeft = T.BossLeapTime;
		}
		break;
	case EYJJBossBeat::Leap:
		Horde.PoseStar(Raised * (1.f - BossBeatLeft / T.BossLeapTime));
		if (bDone)
		{
			BossQuake(T.BossSlamRadius, T.BossSlamDamage, T.BossSlamImpact, T.BossSlamTime, T.BossSlamShake, SoundBossSlam);
			Effects.Last().Tag = 1;
			RecentCraters.Add(FVector3f(Horde.Pos[Boss].X, Horde.Pos[Boss].Y, T.BossSlamRadius));
			HitStopLeft = T.HitStopTime;
			BossBeat = EYJJBossBeat::Recover;
			BossBeatLeft = T.BossSlamRest;
		}
		break;
	case EYJJBossBeat::Recover:
		if (bDone)
		{
			BossBeat = EYJJBossBeat::Rest;
			BossBeatLeft = Horde.HP[Boss] < Horde.MaxHP[Boss] * Half ? T.BossRageFast : T.BossRageEvery;
			Horde.HoldStar(false);
		}
		break;
	}
}

bool FYJJBattle::SendHero(const FVector2f& Where)
{
	if (Horde.Hero() == INDEX_NONE || bGameOver)
	{
		return false;
	}
	const FYJJTuning& T = YJJData::Tune();
	HeroGuard = FVector2f(FMath::Clamp(Where.X, T.HeroHomeX, FieldWidth - T.HeroHomeX), FMath::Clamp(Where.Y, T.HeroArrive, FieldHeight - T.HeroArrive));
	bHeroOrdered = true;
	HeroGoTime = T.HeroGoTimeout;
	return true;
}

void FYJJBattle::TickHeroControl(float Dt)
{
	// 방향을 누르고 있으면 그쪽으로, 보냈으면 그 자리로. 손을 떼면 잠시 그 자리를 지키다 스스로 움직인다
	const FYJJTuning& T = YJJData::Tune();
	const FVector2f At = Horde.Pos[Horde.Hero()];
	if (!HeroStick.IsNearlyZero())
	{
		bHeroOrdered = false;
		HeroManualLeft = T.HeroManualTime;
		HeroGuard = At;
		Horde.DriveHero(HeroStick.GetSafeNormal());
		return;
	}
	if (bHeroOrdered)
	{
		const FVector2f Delta = HeroGuard - At;
		HeroGoTime -= Dt;
		if (Delta.Size() > T.HeroArrive && HeroGoTime > 0.f)
		{
			Horde.DriveHero(Delta.GetSafeNormal());
			return;
		}
		bHeroOrdered = false;
		HeroGuard = At;
		HeroManualLeft = T.HeroGuardTime;
	}
	HeroManualLeft = FMath::Max(HeroManualLeft - Dt, 0.f);
	Horde.DriveHero(FVector2f::ZeroVector);
}
