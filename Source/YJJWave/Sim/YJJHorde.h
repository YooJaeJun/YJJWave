#pragma once

#include "CoreMinimal.h"
#include "Data/YJJGameData.h"
#include "Sim/YJJWaveTypes.h"

/*
 * 초대용량 유닛 시뮬레이션.
 *
 * 유닛은 액터가 아니라 아래 배열(SoA)의 한 칸(슬롯)이다. 죽은 슬롯은 빈 목록에 들어가 다시 쓰인다.
 * 슬롯을 가리킬 때는 (슬롯, 세대) 쌍을 쓴다 → 죽고 다른 유닛이 들어온 슬롯을 잘못 때리지 않는다.
 *
 * 한 틱(Step):
 *   1) 편별 균일 격자를 계수 정렬로 다시 만든다 (O(N))
 *   2) ParallelFor: 대상 찾기(몇 틱에 한 번, 엇갈려서) → 이동 의도 → 이웃 밀어내기 → 다음 위치 (자기 칸에만 쓴다)
 *   3) 순차: 공격 적용 (근접 피해·범위·밀쳐내기, 원거리는 투사체 생성, 성벽 공격)
 *   4) 순차: 투사체 이동·명중
 *   5) 순차: 죽은 유닛 정리 → Deaths (게임 규칙이 보상, HUD가 시체 연출에 쓴다)
 */

/** 편 하나의 균일 격자. Items에 그 칸 유닛 슬롯이 Start[칸]~Start[칸+1] 범위로 들어 있다 */
struct FYJJGrid
{
	int32 W = 0;
	int32 H = 0;
	float Cell = 1.f;
	float InvCell = 1.f;
	TArray<int32> Start;
	TArray<int32> Items;

	void Init(const FVector2f& FieldSize, float CellSize);
	FIntPoint CellOf(const FVector2f& Pos) const;
	int32 Index(int32 X, int32 Y) const { return Y * W + X; }
};

/** 유닛이 생길 때 정해지는 능력치 배율 (특성·병영 레벨·물결 레벨이 만든다) */
struct FYJJSpawnStats
{
	float HP = 1.f;
	float Damage = 1.f;
	float AttackSpeed = 1.f;
	float MoveSpeed = 1.f;
	float Splash = 1.f;
	int32 Multishot = 1;
};

/** 날아가는 화살·뼈 화살 */
struct FYJJProjectile
{
	FVector2f Start = FVector2f::ZeroVector;
	FVector2f Pos = FVector2f::ZeroVector;
	FVector2f Aim = FVector2f::ZeroVector;
	int32 Target = INDEX_NONE;
	uint32 TargetGen = 0;
	float Damage = 0.f;
	float Splash = 0.f;
	float Impact = 0.f;
	float PushScale = 1.f;
	float Speed = 0.f;
	EYJJTeam Team = EYJJTeam::Player;
	uint8 Frame = 0;
	/** 쏜 유닛 종류 (상성 배율용) */
	int32 SourceType = INDEX_NONE;
};

/** 이번 틱에 죽은 유닛 (소비하는 쪽이 비운다) */
struct FYJJDeath
{
	FVector2f Pos = FVector2f::ZeroVector;
	FVector2f Fling = FVector2f::ZeroVector;
	/** 죽인 공격의 공격강도 (튀어 오름·흩어짐) */
	float Impact = 0.f;
	int32 Type = 0;
	/** 그릴 모습 (YJJData::Look) */
	int32 Look = 0;
	EYJJTeam Team = EYJJTeam::Player;
	bool bFaceLeft = false;
	/** 에이스였으면 이름 번호 + 1 (0 = 보통 병사) */
	uint8 AceTag = 0;
	/** 평생 쓰러뜨린 적 (진급해도 이어진다) */
	uint16 LifeKills = 0;
	/** 에이스에게 쓰러졌다 */
	bool bByAce = false;
	/** 국물 병사가 김이 되어 사라졌다 (몸이 남지 않는다) */
	bool bFaded = false;
};

/** 이번 틱에 진급한 유닛 (소비하는 쪽이 비운다) */
struct FYJJPromotion
{
	FVector2f Pos = FVector2f::ZeroVector;
	int32 Type = 0;   // 진급한 뒤 유닛
};

/** 돌격 엘리트 하나 */
struct FYJJCharger
{
	int32 Slot = INDEX_NONE;
	uint32 Gen = 0;
	float Wait = 0.f;    // 달리기 전 발 구르는 시간
	float Stop = 0.f;    // 멈춰 세워진 시간
	float Guard = 0.f;   // 다시 멈춰 세울 수 있기까지
	float Pulse = 0.f;   // 다음 충격파까지
	bool bBroken = false; // 갑옷이 깨졌다
};

enum class EYJJChargerBeat : uint8
{
	Pulse,   // 충격파
	Stopped, // 멈춰 세워졌다
	Broken,  // 갑옷이 깨졌다
};

/** 돌격 엘리트에게 일어난 일 (전투가 연출로 바꾸고 비운다) */
struct FYJJChargerEvent
{
	EYJJChargerBeat Beat = EYJJChargerBeat::Pulse;
	FVector2f Pos = FVector2f::ZeroVector;
};

/** 머리 위 체력 게이지 (영웅·보스) */
struct FYJJUnitBar
{
	FVector2f Pos = FVector2f::ZeroVector;
	int32 Type = 0;
	float HP = 0.f;
	float MaxHP = 0.f;
};

/** Step 구간 (성능 측정용) */
enum class EYJJHordePhase : uint8
{
	Grid,      // 격자 다시 만들기 (순차)
	Think,     // 대상 찾기·이동·밀어내기 (ParallelFor)
	Combat,    // 위치 반영 + 공격 적용 + 투사체 (순차)
	Cleanup,   // 죽은 유닛 정리 (순차)
	Count
};

/**
 * 그리기용 사본. 시뮬은 작업 스레드에서 돌고, HUD는 프레임 시작에 복사해 둔 이 사본만 읽는다
 * (시뮬과 그리기가 동시에 돌 수 있게).
 */
/** 영웅·보스의 큰 휘두르기 (전투가 가져가 붓 초승달 연출을 띄운다) */
struct FYJJSlash
{
	FVector2f Pos = FVector2f::ZeroVector;
	float Radius = 0.f;
	/** 1 = 오른쪽으로 휘두름, -1 = 왼쪽 */
	float Dir = 1.f;
	/** 휘두른 유닛 종류 (효과 그림·색은 Units.csv SwingFx·SwingTint) */
	int32 Type = INDEX_NONE;
};

/** 큰 범위 스킬을 가진 유닛 하나의 상태 (Skills.csv) */
struct FYJJSkillCaster
{
	int32 Slot = INDEX_NONE;
	uint32 Gen = 0;
	int32 Skill = INDEX_NONE;
	float Cooldown = 0.f;
	/** 0 이상이면 기 모으는 중 (남은 시간) */
	float Windup = -1.f;
	int32 HitsLeft = 0;
	float HitTimer = 0.f;
	/** 0보다 크면 다 쓰고 자세를 푸는 중 (남은 시간) */
	float Recover = 0.f;
	/** 1 = 오른쪽, -1 = 왼쪽 (기를 모을 때 정한다) */
	float Dir = 1.f;
	/** 이번에 쓰러뜨린 수 */
	int32 Kills = 0;
};

enum class EYJJSkillPhase : uint8
{
	Windup,   // 기 모으기 시작 (바닥에 원)
	Hit,      // 한 번 쓸었다
};

/** 스킬 사건 (전투가 연출·소리로 바꾸고 비운다) */
struct FYJJSkillEvent
{
	EYJJSkillPhase Phase = EYJJSkillPhase::Windup;
	int32 Skill = INDEX_NONE;
	EYJJTeam Team = EYJJTeam::Player;
	/** 쓰는 원 가운데 */
	FVector2f Pos = FVector2f::ZeroVector;
	float Dir = 1.f;
	/** Hit: 이번 시전에서 지금까지 쓰러뜨린 수, 마지막 한 번인지 */
	int32 Kills = 0;
	bool bLast = false;
};

/** 적이 밟으면 느려지는 웅덩이 */
struct FYJJPuddle
{
	FVector2f Pos = FVector2f::ZeroVector;
	float Radius = 0.f;
	float Scale = 1.f;   // 이동·공격 속도 배율
};

struct FYJJHordeView
{
	int32 HighWater = 0;
	TArray<uint8> Alive;
	TArray<uint8> Team;
	TArray<uint8> FaceLeft;
	TArray<uint16> Type;
	TArray<uint16> Look;       // 그릴 모습 (YJJData::Look, 능력은 Type)
	TArray<FVector2f> Pos;
	TArray<float> MoveSpeed;   // 지금 속력 (멈춰 있으면 숨쉬기 그림)
	TArray<float> Flash;
	TArray<float> AttackAnim;
	TArray<float> WalkPhase;
	TArray<float> AttackLen;   // 이번 공격 동작 길이 (AttackAnim 진행도 = 1 - AttackAnim/AttackLen)
	TArray<float> Knock;       // 밀쳐진 속력 (크면 휘청 그림)
	TArray<float> HP;          // 유닛 정보 칸
	TArray<float> MaxHP;
	TArray<float> Damage;
	/** 에이스 이름 번호 + 1 (0 = 보통) */
	TArray<uint8> AceTag;
	TArray<FYJJProjectile> Projectiles;
	int32 Count[static_cast<int32>(EYJJTeam::Count)] = { 0, 0 };
	float Front[static_cast<int32>(EYJJTeam::Count)] = { -1.f, -1.f };
	/** 영웅·보스 머리 위 게이지 */
	TArray<FYJJUnitBar> Bars;
	/** 살아 있는 첫 보스 (없으면 INDEX_NONE) */
	int32 Boss = INDEX_NONE;
	float BossHP = 0.f;
	float BossMaxHP = 0.f;
	float HeroHP = 0.f;
	float HeroMaxHP = 0.f;
	/** 영웅 자리 (화면은 시뮬을 기다리지 않으니 슬롯 대신 이것) */
	FVector2f HeroPos = FVector2f::ZeroVector;
	/** 걸린 메즈의 종족 번호 + 1 (0 = 없음) */
	TArray<uint8> Mez;
	/** 연출 중인 보스와 지금 떠 있는 높이 (0 ~ 1) */
	int32 Star = INDEX_NONE;
	float StarLift = 0.f;
	FVector2f StarPos = FVector2f::ZeroVector;
	/** 지금 내달리는 유닛 (Dash 동작으로 그린다, 없으면 INDEX_NONE) */
	int32 Dasher = INDEX_NONE;
	float StepMs = 0.f;
	float PhaseMs[static_cast<int32>(EYJJHordePhase::Count)] = {};
	float ReorderMs = 0.f;

	int32 Num(EYJJTeam InTeam) const { return Count[static_cast<int32>(InTeam)]; }
};

/** 길 하나의 지금 형세 (진지·방어선은 빼고 센다) */
struct FYJJLaneStats
{
	float AllyHP = 0.f;
	float EnemyHP = 0.f;
	int32 Allies = 0;     // 성벽 밖 아군 (국물 병사는 빼고)
	int32 Enemies = 0;
	float AllyFront = -1.f;   // 가장 앞선 아군 x (없으면 -1)
	float EnemyFront = -1.f;  // 가장 성벽 쪽 적 x (없으면 -1)
	bool bBoss = false;       // 보스·미니 보스가 이 길에
	bool bElite = false;
};

/** 시뮬이 Tuning.csv 에서 읽어 두는 값 */
struct FYJJHordeConfig
{
	float CellSize = 0.f;
	int32 RetargetTicks = 1;
	int32 MaxNeighbors = 0;
	float SeparationStiffness = 0.f;
	/** 서로 떨어지는 거리 = 반지름 합 x 이 배 (근접 공격 거리는 그대로) */
	float SeparationScale = 1.f;
	float MaxPushPerTick = 0.f;
	float CrowdSlide = 0.f;
	float StuckProgress = 0.f;
	float StuckMinWant = 0.f;
	float StuckRecover = 0.f;
	float StuckDetourTime = 0.f;
	float DetourAngle = 0.f;
	float DetourLaneScale = 0.f;
	float DetourProbe = 0.f;
	float StuckRetargetTime = 0.f;
	float OpenEnemyCrowdCost = 0.f;
	float RangedHoldReach = 0.f;
	float RangedScreenAhead = 0.f;
	float RangedScreenCount = 0.f;
	float SeparationSmooth = 1.f;
	float ReachSlack = 0.f;
	float ReachHold = 0.f;
	float FaceDeadZone = 0.f;
	float Acceleration = 0.f;
	float ImpulseDamping = 0.f;
	float LateralDrift = 0.f;
	float FieldMargin = 0.f;
	float EdgeBand = 0.f;
	float EdgePushSpeed = 0.f;
	float HitFlashTime = 0.f;
	float HitAnimTail = 0.f;
	float AttackAnimTime = 0.f;
	float ArrowHitRadius = 0.f;
	float DeathFlingPerImpact = 0.f;
	float ImpactKnockback = 0.f;
	float ImpactPushMin = 0.f;
	float BigUnitRadius = 0.f;
	float MultishotSpread = 0.f;
	int32 ReorderTicks = 0;
	float AttackAnimShare = 0.f;
	float AttackAnimMax = 0.f;
	float WalkStrideScale = 0.f;
	float WalkStrideMin = 0.f;
	float WalkStrideMax = 0.f;
	/** 아군이 나아가는 끝 x (적 진영을 남겨 두고 그 앞에서 밀고 당긴다) */
	float PlayerAdvanceX = 0.f;
	/** 성이 선 x, 아군이 진지를 나설 때 모이는 길 반 높이와 나와 모이는 거리 */
	float WallX = 0.f;
	float GateHalf = 0.f;
	float GateExit = 0.f;
	/** 공격 동작 중 이 비율에서 맞는다 (휘두르기 전에 맞지 않게) */
	float StrikeShare = 0.f;
	float SkillRaiseShare = 0.f;
	float SkillSlamPower = 0.f;
	float SkillDashCrouch = 0.f;
	/** 적이 성을 때리는 거리 여유 */
	float WallReach = 0.f;
	/** 성이 땅을 차지하는 타원 반지름, 적이 길을 벗어나 성으로 곧장 가는 거리 */
	FVector2f CastleHalf = FVector2f::ZeroVector;
	float CastleApproach = 0.f;
	float FoeAheadRange = 0.f;  // 적: 앞쪽 이만큼 안의 병사부터 상대한다
	float FoeAheadCos = 0.f;
	float GrudgeTime = 0.f;     // 적: 나를 친 병사를 이만큼 상대한다 (맞을 때마다 다시)
	float HeroDriveSpeed = 1.f;
	float ChargerSpeed = 1.f;
	/** 그 끝보다 이만큼 더 안쪽 적은 쫓지 않는다 */
	float PlayerChaseMargin = 0.f;
	/** 길 띠 높이, 띠 밖으로 나갔을 때 돌아가는 힘 (속도 비율), 띠 가운데 몫 (여기선 안 당긴다), 띠 밖 적을 쫓는 여유 */
	float LaneHeight = 0.f;
	float LanePull = 0.f;
	float LaneInner = 1.f;
	float LaneChaseMargin = 0.f;
};


class YJJWAVE_API FYJJHorde
{
public:
	/** 넓이 FieldSize 의 전장, 유닛 최대 Capacity 마리 */
	void Reset(const FVector2f& FieldSize, int32 Capacity);

	/** 영웅(중심): 자리 Home 에서 Leash 안의 적만 쫓고, 적은 상대가 없으면 영웅을 향해 온다 */
	void SetHero(int32 Slot, const FVector2f& Home, float Leash, float Arrive);
	int32 Hero() const { return HeroSlot; }
	/** 영웅 자리를 옮긴다 (졸병 앞줄을 따라 라인을 이끈다) */
	void SetHeroHome(const FVector2f& Home) { HeroHome = Home; }
	/** 영웅 직접 조종: 이 쪽으로 걷는다 (길이 0 이면 스스로 움직인다). 걸으면서 닿는 적은 때린다 */
	void DriveHero(const FVector2f& Dir) { HeroDrive = Dir; }
	int32 LaneOfSlot(int32 Slot) const { return Lane[Slot]; }

	// ---- 연출 중인 보스 (발구르기·도약. 전투가 박자를 정한다) ----
	void SetStar(int32 Slot);
	/** 연출 보스 슬롯 (쓰러졌거나 없으면 INDEX_NONE) */
	int32 Star() const { return StarSlot != INDEX_NONE && IsValidTarget(StarSlot, StarGen) ? StarSlot : INDEX_NONE; }
	/** 제자리에 붙잡아 두거나 놓아준다 */
	void HoldStar(bool bHold);
	/** 공격 동작을 그 진행(0 ~ 1)에 맞춘다 */
	void PoseStar(float Fraction) { PoseAttack(StarSlot, Fraction); }
	/** To 로 Time 동안 뛰어올랐다 내려온다. 떠 있는 동안은 맞지 않는다 */
	void LeapStar(const FVector2f& To, float Time);
	float DamageOf(int32 Slot) const { return Damage[Slot]; }
	float StrikeShare() const { return Config.StrikeShare; }
	TArray<FYJJChargerEvent> ChargerEvents;
	void SetLane(int32 Slot, int32 InLane) { Lane[Slot] = static_cast<uint8>(FMath::Clamp(InLane, 0, YJJLane::Count - 1)); }
	/** 길마다 형세를 센다 (걸음 사이, 게임 스레드) */
	void CountLanes(FYJJLaneStats (&Out)[YJJLane::Count]) const;
	/** From 길의 InTeam 유닛을 To 길로 옮긴다. MaxX 보다 왼쪽인 것만, Share 확률로 (진지·보스는 그대로). 옮긴 수 */
	int32 MoveLane(EYJJTeam InTeam, int32 From, int32 To, float Share, float MaxX);
	/** 자기 길 띠로 돌아가는 세로 힘 (속도 비율) */
	float LaneSteer(int32 Slot) const;
	/** 막힌 시간을 재고, 오래 막혔으면 옆으로 돌 쪽을 정한다 (ThinkAndMove 끝, 제 슬롯만 쓴다) */
	void UpdateStuck(int32 Slot, const FVector2f& From, const FVector2f& To, const FVector2f& Wanted, float MoveSpeed, float Dt, bool bCanDetour);
	/** 세로 자리 → 길 번호 */
	int32 LaneOf(float Y) const;
	/** 길 가운데 y */
	float LaneCenter(int32 InLane) const;
	/** 그 y 가 길 띠 (+여유) 안인가 */
	bool InLane(float Y, int32 InLane, float Margin) const;
	void Heal(int32 Slot, float Amount);
	void SetMaxHP(int32 Slot, float NewMax);
	/** 에이스로 만든다: 체력·공격력 Scale 배, Tag = 이름 번호 + 1 (게임 스레드, 걸음 사이에) */
	void MakeAce(int32 Slot, uint8 Tag, float Scale);
	/** 국물 병사로 만든다: Seconds 뒤 김이 되어 사라진다 (게임 스레드, 걸음 사이에) */
	void MakeSoup(int32 Slot, float Seconds);
	/** 살아 있는 국물 병사 수 */
	int32 NumSoup() const { return SoupCount; }
	/** 그쪽으로 확 민다 (물살·폭발) */
	void Push(int32 Slot, const FVector2f& Kick) { Impulse[Slot] += Kick; }

	/** 빈 슬롯이 없으면 INDEX_NONE */
	int32 Spawn(int32 Type, EYJJTeam Team, const FVector2f& Pos, const FYJJSpawnStats& Stats);
	/** 길목 지형 (가운데 x, y, 반너비, 반높이: 월드). PassTerrain 유닛 말고는 타원 안으로 못 들어간다 */
	void SetBlockers(const TArray<FVector4f>& InBlockers) { Blockers = InBlockers; }
	/** 아군 병사가 멈추는 선 (적 진지가 있으면 끝까지 밀고 간다) */
	void SetPlayerAdvanceX(float X) { Config.PlayerAdvanceX = X; }
	/** 전선 뒤에 남은 적 진지 (X 가 음수면 없음): 지나친 아군이 싸울 적이 없으면 되돌아가 부순다 */
	void SetLeftBehind(const FVector2f& Where) { LeftBehind = Where; }
	/** 영웅 돌격: Toward 쪽으로 Duration 동안 내달리며 HitInterval마다 앞의 적을 때리고 날린다 (게임 스레드, 걸음 사이에) */
	void StartCharge(const FVector2f& Toward, float Duration, float InSpeed, float DamageScale, float Radius, float Impact, float HitInterval);
	bool IsCharging() const { return ChargeLeft > 0.f; }

	void Step(float Dt);

	/** 그리기용 사본을 만든다 (시뮬이 돌지 않을 때 게임 스레드에서) */
	void CopyTo(FYJJHordeView& View) const;

	/** 원 안의 Victims 편에게 피해 + 바깥으로 밀쳐내기 (스펠·범위 공격). MaxHits 마리까지만 (0 = 모두). 쓰러뜨린 수를 돌려준다 */
	/** Impact = 공격강도 (강하면 밀쳐낸다), PushScale = 밀쳐내는 힘 배율 (충격파 별) */
	int32 DamageArea(const FVector2f& Center, float Radius, float Damage, float Impact, EYJJTeam Victims, int32 Attacker = INDEX_NONE, int32 MaxHits = 0, float PushScale = 1.f);
	/** 원 안 Victims 편 수 (Cap 까지만 센다) */
	int32 CountNear(const FVector2f& Center, float Radius, EYJJTeam Victims, int32 Cap) const;
	/** 원 안에 그 편 보스·진지가 있나 (영웅 AI: 강한 적) */
	bool AnyStrongNear(const FVector2f& Center, float Radius, EYJJTeam InTeam) const;
	bool IsCastingSkill(int32 Slot) const { return IsCasting(Slot); }

	// ---- 큰 범위 스킬 (Skills.csv, 유닛 하나에 하나) ----
	/** 그 유닛의 그 스킬을 지금 쓴다 (게임 스레드, 걸음 사이에). Dir 1 = 오른쪽, -1 = 왼쪽. 대기 중이거나 다른 스킬을 쓰는 중이면 false */
	bool CastSkill(int32 Slot, int32 Skill, float Dir);
	/** 녹화·확인용: 그 스킬의 대기 시간을 없앤다 */
	void DebugReadySkill(int32 Slot, int32 Skill);
	/** 그 유닛 그 스킬 준비 (0 ~ 1, 쓰는 중이면 0, 그 스킬이 없으면 음수) */
	float SkillReady(int32 Slot, int32 Skill) const;
	/** 그 유닛 스킬들을 바꾼다 (영웅, 게임 스레드). 대기 시간은 각 스킬 FirstDelay 부터 */
	void SetSkills(int32 Slot, TConstArrayView<int32> InSkills);
	/** 이번 걸음의 스킬 사건 (전투가 가져가고 비운다) */
	TArray<FYJJSkillEvent> SkillEvents;

	/** 유닛 종류별 특수 효과 (특성이 바뀔 때 FYJJBattle이 넣는다) */
	void SetSpecials(const TArray<FYJJUnitSpecial>& InSpecials);
	/** 한 편 전체를 최대 체력의 Fraction만큼 회복 */
	void HealTeam(EYJJTeam InTeam, float Fraction);

	// ---- 읽기 (HUD·규칙) ----
	int32 Capacity() const { return Alive.Num(); }
	int32 HighWater() const { return HighWaterMark; }
	int32 Num(EYJJTeam InTeam) const { return TeamCount[static_cast<int32>(InTeam)]; }
	FVector2f FieldSize() const { return Field; }
	/** 아군 가장 앞(오른쪽) x, 적 가장 앞(왼쪽) x. 그 편이 없으면 -1 */
	float FrontX(EYJJTeam InTeam) const { return Front[static_cast<int32>(InTeam)]; }
	/** 영웅을 뺀 아군 가장 앞 x. 없으면 -1 */
	float TroopFrontX() const { return TroopFront; }
	float LastStepMs() const { return StepMs; }
	float LastReorderMs() const { return ReorderMs; }
	float LastPhaseMs(EYJJHordePhase Phase) const { return PhaseMs[static_cast<int32>(Phase)]; }
	int64 StepCount() const { return Steps; }

	// 유닛 배열 (슬롯 0 ~ HighWater-1, Alive가 0이면 빈 칸)
	TArray<uint8> Alive;
	TArray<uint8> Team;
	TArray<uint16> Type;
	TArray<FVector2f> Pos;
	TArray<FVector2f> Vel;
	TArray<float> HP;
	TArray<float> MaxHP;
	TArray<float> Flash;       // 맞은 뒤 남은 깜빡임 시간 (음수 = 끝난 지 얼마나 됐나, -HitAnimTail 까지)
	TArray<float> AttackAnim;  // 휘두르는 그림을 보여 줄 남은 시간
	TArray<float> WalkPhase;   // 걷기 그림 넘김
	TArray<float> AttackLen;   // 이번 공격 동작 길이 (공격 간격에 비례, 큰 유닛은 느릿하게)
	TArray<uint8> FaceLeft;
	/** 에이스 이름 번호 + 1 (0 = 보통 병사). 진급해도 남는다 */
	TArray<uint8> AceTag;
	/** 평생 쓰러뜨린 적 (진급해도 이어진다. 에이스 기록) */
	TArray<uint16> LifeKills;
	/** 국물 병사의 남은 시간 (0 = 수명 없음) */
	TArray<float> Life;

	/** 이번 틱까지 죽은 유닛. 쓰는 쪽(FYJJBattle)이 비운다 */
	TArray<FYJJDeath> Deaths;
	TArray<FYJJProjectile> Projectiles;
	/** 적이 성마다 준 피해 (FYJJBattle이 가져가 0으로) */
	float CastleDamage[YJJCastle::Count] = {};
	/** 아직 서 있는 성 (FYJJBattle 이 무너지면 끈다) */
	bool CastleUp[YJJCastle::Count] = {};
	/** 성 자리: 길과 길 사이 */
	FVector2f CastlePos(int32 Castle) const;
	/** 이번 걸음의 근접 타격 자리 (난전 불꽃, MaxSparks까지. 전투가 가져가고 비운다) */
	TArray<FVector2f> HitSparks;
	int32 MaxSparks = 0;
	/** 이번 걸음의 영웅·보스 타격 (x, y, 피해, 때린 편: 0 아군 1 적). MaxBigHits 까지. 전투가 가져가고 비운다 */
	TArray<FVector4f> BigHits;
	int32 MaxBigHits = 0;
	/** 이번 걸음의 영웅·보스 휘두르기 (전투가 가져가고 비운다) */
	TArray<FYJJSlash> Slashes;
	/** 이번 틱 최후의 저항·부활이 일어난 자리 (FYJJBattle이 연출로 바꾸고 비운다) */
	TArray<FVector2f> Rescued;
	/** 적을 잡아 진급한 유닛 (FYJJBattle이 연출로 바꾸고 비운다) */
	TArray<FYJJPromotion> Promoted;
	/** 소리용: 이번 틱들 동안 타격·화살 수 (FYJJBattle이 가져가 0으로) */
	int32 HitCount = 0;
	int32 ShotCount = 0;
	/** 편별 이동·공격 속도 버프 배율 (스펠) */
	float MoveBuff[static_cast<int32>(EYJJTeam::Count)] = { 1.f, 1.f };
	float AttackBuff[static_cast<int32>(EYJJTeam::Count)] = { 1.f, 1.f };
	/** 적이 밟으면 느려지는 웅덩이 (걸음마다 FYJJBattle 이 다시 채운다) */
	TArray<FYJJPuddle> Puddles;

private:
	void BuildGrids();
	void BuildGrid(int32 TeamId);
	/** 큰 유닛만 넣는 굵은 격자 (밀어내기에서 이웃 3x3 칸만 본다) */
	void BuildBigGrid();
	/** 살아 있는 유닛을 격자 칸 순서로 앞에서부터 다시 채운다 (이웃끼리 메모리도 가깝게 → 캐시 적중) */
	void Reorder();
	void ThinkAndMove(int32 Slot, float Dt);
	/** CrowdCost > 0 이면 둘레에 아군이 많이 붙은 적일수록 멀게 친다 (비어 있는 적 노리기) */
	/** 가장 가까운 상대. Ahead 가 있으면 그 방향 앞쪽에 있는 것만 */
	int32 FindNearestEnemy(int32 Slot, float Sight, float CrowdCost = 0.f, const FVector2f& Ahead = FVector2f::ZeroVector) const;
	/** 적이 성으로 가는 길 앞을 막은 병사 (없으면 INDEX_NONE) */
	int32 FindFoeAhead(int32 Slot, float CrowdCost) const;
	/** 적이 가는 쪽: 멀면 왼쪽, 가까우면 서 있는 성 */
	FVector2f SiegeDir(const FVector2f& From) const;
	/** 적이 쫓아갈 수 있는 자리인가 (성 뒤 진지는 못 들어간다) */
	bool CanChase(const FVector2f& Foe) const;
	/** At 둘레 3x3 칸에 있는 그 편 유닛 수 */
	int32 CrowdAt(int32 TeamId, const FVector2f& At) const;
	FVector2f Separation(int32 Slot) const;
	/** 위아래 끝 띠 안에 있으면 안쪽으로 미는 세로 속도 (끝에 가까울수록 세다) */
	float EdgePush(float Y) const;
	void ApplyAttacks();
	void Shoot(int32 Slot, int32 Target);
	/** 피해. Attacker(때린 유닛)가 있으면 흡혈, 근접이면 가시 반사도 */
	void Hit(int32 Victim, float Damage, const FVector2f& From, int32 Attacker = INDEX_NONE, bool bMelee = false, float Impact = 0.f);
	/** 공격강도 → 밀쳐내는 힘 (약하면 0) */
	float PushOf(float Impact) const;
	const FYJJUnitSpecial& SpecialOf(int32 Slot) const;
	/** 공격 시작: 동작을 틀고, StrikeShare 뒤에 맞는다 */
	void BeginStrike(int32 Slot, int32 Victim);
	/** 진급: 다음 유닛 종류로 바뀌고 능력치는 같은 비율만큼 오른다, 체력은 가득 */
	void Promote(int32 Slot);
	/** 분노까지 더한 이번 공격 피해 */
	float AttackDamage(int32 Slot) const;
	/** 공격 동작을 시작한다 (길이는 공격 간격에 비례) */
	void StartAttackAnim(int32 Slot);
	/** 공격 동작을 그 진행(0 ~ 1)에 맞춘다 (스킬이 맞는 순간과 그림을 맞추기) */
	void PoseAttack(int32 Slot, float Fraction);
	/** 이 자리에서 이동·공격 속도 배율 (웅덩이를 밟은 적만 1보다 작다) */
	float PuddleScale(int32 Slot) const;
	/** 지금 내달리는 중인가 (돌격이나 돌진 스킬) */
	bool IsDashing(int32 Slot) const { return Slot == DashSlot || (Slot == HeroSlot && ChargeLeft > 0.f); }
	void UpdateProjectiles(float Dt);
	void CollectDead();
	void TickChargers(float Dt);
	void TickLeap(float Dt);
	/** 종족 상성: 피해를 키우고 메즈를 건다 */
	void Afflict(int32 AttackerType, int32 Victim, float& Amount);
	/** 지금 걸린 메즈의 종족 (없으면 nullptr) */
	const FYJJRaceDef* HexOf(int32 Slot) const { return MezLeft[Slot] > 0.f ? &YJJData::Races()[MezRace[Slot]] : nullptr; }
	bool IsValidTarget(int32 Slot, uint32 Gen) const;
	int32 FindEnemyNear(const FVector2f& Center, float Radius, EYJJTeam Victims, int32 Skip) const;

	static int32 TeamIndex(EYJJTeam InTeam) { return static_cast<int32>(InTeam); }
	static EYJJTeam Opponent(EYJJTeam InTeam) { return InTeam == EYJJTeam::Player ? EYJJTeam::Enemy : EYJJTeam::Player; }

	// 슬롯별 내부 상태
	TArray<uint32> Gen;
	TArray<int32> Target;
	TArray<uint32> TargetGen;
	TArray<float> Grudge;       // 나를 친 병사를 상대하는 남은 시간 (적만)
	TArray<float> Cooldown;
	TArray<float> Damage;
	TArray<float> AttackInterval;
	TArray<float> Speed;
	TArray<float> Splash;
	TArray<uint8> Multishot;
	TArray<FVector2f> Impulse;
	/** 지난 틱 밀어내기 (부드럽게 섞어 덜덜 떨지 않게) */
	TArray<FVector2f> SepPrev;
	TArray<FVector2f> PosNext;
	TArray<FVector2f> LastHitDir;
	/** 쓰러뜨린 공격의 공격강도 (죽을 때 날아가는 정도) */
	TArray<float> KillImpact;
	/** 가려는 쪽으로 못 나아간 시간 (초) */
	TArray<float> StuckTime;
	/** 막혀서 옆으로 도는 쪽 (+1 아래, -1 위, 0 안 돈다) */
	TArray<int8> DetourSide;
	/** 이번 틱 공격 대상 (INDEX_NONE 없음) */
	TArray<int32> Pending;
	/** 유닛별 한 번 쓰는 효과 표시 (EYJJUnitFlag 비트) */
	TArray<uint8> Flags;
	/** 걸린 메즈: 종족 번호와 남은 시간 */
	TArray<uint8> MezRace;
	TArray<float> MezLeft;
	/** 자기 길 (YJJLane): 이 길 적만 쫓고 띠 밖으로 밀리면 돌아간다. 영웅은 길이 없다 */
	TArray<uint8> Lane;
	/** 유닛마다 고정된 난수 (행군 흔들림 박자). 슬롯 번호를 쓰면 재배치 뒤 이웃끼리 박자가 같아져 줄무늬가 생긴다 */
	TArray<float> Seed;
	/** 그릴 모습: Seed 로 정해져 살아 있는 동안 그대로다 (진급하면 진급한 유닛의 모습에서 다시 고른다) */
	int32 LookOf(int32 Slot) const;
public:
	/** 이 유닛이 늘 그 모습으로 보이게 한다 (불러낸 병사) */
	void SetLook(int32 Slot, int32 Look);
private:
	/** 이 유닛이 쓰러뜨린 적 수 (진급) */
	TArray<uint16> Kills;
	/** 휘두르는 중: 맞기까지 남은 시간과 맞을 대상 (WallTarget = 성, StrikeGen 이 몇 번째 성인지) */
	TArray<float> Windup;
	TArray<int32> Strike;
	TArray<uint32> StrikeGen;

	TArray<int32> FreeSlots;
	TArray<int32> BigUnits;   // 반지름이 큰 유닛(보스): 모두가 따로 밀어내기 검사
	int32 HighWaterMark = 0;
	int32 SoupCount = 0;
	int32 HeroSlot = INDEX_NONE;
	FVector2f HeroDrive = FVector2f::ZeroVector;
	TArray<FYJJCharger> Chargers;
	int32 StarSlot = INDEX_NONE;
	uint32 StarGen = 0;
	FVector2f LeapFrom = FVector2f::ZeroVector;
	FVector2f LeapTo = FVector2f::ZeroVector;
	float LeapAge = 0.f;
	float LeapTime = 0.f;
	/** 돌진 스킬로 내달리는 유닛과 속도 (TickSkills 가 정한다) */
	int32 DashSlot = INDEX_NONE;
	float DashVelocity = 0.f;
	int32 TeamCount[static_cast<int32>(EYJJTeam::Count)] = { 0, 0 };
	float Front[static_cast<int32>(EYJJTeam::Count)] = { -1.f, -1.f };
	float TroopFront = -1.f;
	FVector2f Field = FVector2f::ZeroVector;
	FVector2f HeroHome = FVector2f::ZeroVector;
	FVector2f LeftBehind = FVector2f(-1.f, 0.f);
	float HeroLeash = 0.f;
	float HeroArrive = 0.f;
	float MaxNormalRoom = 0.f;
	/** 유닛 종류마다 차지하는 자리의 절반: 둘 사이 간격 = 두 유닛 값의 합 (Units.csv Space, 없으면 반지름 × SeparationScale) */
	TArray<float> Room;
	/** 큰 유닛 격자: 칸 하나 = 큰 유닛과 아무 유닛이 밀어낼 수 있는 가장 먼 거리 */
	FYJJGrid BigGrid;
	float StepMs = 0.f;
	float PhaseMs[static_cast<int32>(EYJJHordePhase::Count)] = {};
	float ReorderMs = 0.f;
	int64 Steps = 0;
	/** Reorder용 (옛 슬롯 → 새 슬롯) */
	TArray<int32> Remap;
	TArray<int32> Order;
	FRandomStream Random;
	FYJJHordeConfig Config;
	/** 난전 불꽃: 때린 쪽에서 맞은 쪽으로 이 비율 자리 */
	static constexpr float SparkLean = 0.65f;
	TArray<FVector4f> Blockers;
	// 영웅 돌격
	void TickCharge(float Dt);
	// 큰 범위 스킬
	void AddCaster(int32 Slot, int32 Skill);
	/** 유닛 표의 스킬 모두 (보스는 여럿) */
	void AddUnitSkills(int32 Slot, const FYJJUnitDef& Def);
	void TickSkills(float Dt);
	void BeginSkill(FYJJSkillCaster& Caster);
	FVector2f SkillCenter(const FYJJSkillCaster& Caster) const;
	FYJJSkillCaster* FindCaster(int32 Slot, int32 Skill);
	const FYJJSkillCaster* FindCaster(int32 Slot, int32 Skill) const;
	/** 그 유닛이 어떤 스킬이든 기를 모으거나 쓰는 중 */
	bool IsCasting(int32 Slot) const;
	TArray<FYJJSkillCaster> Casters;
	static constexpr float NoWindup = -1.f;
	FVector2f ChargeDir = FVector2f::ZeroVector;
	float ChargeLeft = 0.f;
	float ChargeTick = 0.f;
	float ChargeSpeed = 0.f;
	float ChargeDamageScale = 0.f;
	float ChargeRadius = 0.f;
	float ChargeImpact = 0.f;
	float ChargeHitInterval = 0.f;
	FYJJGrid Grids[static_cast<int32>(EYJJTeam::Count)];
	TArray<FYJJUnitSpecial> Specials;
	FYJJUnitSpecial NoSpecial;

	static constexpr int32 ParallelChunk = 256;
	/** 밀어내기 이웃 세는 방향을 이 틱마다 한 번 바로 놓는다 (나머지 틱은 거꾸로) */
	static constexpr int32 FlipTicks = 2;
	/** 큰 유닛 격자 칸 = 가장 큰 반지름 × 이만큼 (두 유닛 반지름 합의 최대) */
	static constexpr float BigGridSpan = 2.f;
	/** Pending·Strike 대상이 성벽 */
	static constexpr int32 WallTarget = -2;
	/** 세로로 가장 가까운 서 있는 성 (없으면 INDEX_NONE) */
	int32 NearestCastle(const FVector2f& From) const;
	/** 성 둘레까지 남은 거리 (안이면 0) */
	float CastleGap(const FVector2f& From, int32 Castle) const;
	/** 타원(가운데 x y, 반지름 z w) 안이면 가장자리로 민 자리 */
	static FVector2f PushOut(const FVector2f& At, const FVector4f& Block, float Radius);
	/** 성문 안쪽 줄을 이 비율 안으로 모은다 (가장자리에 걸리지 않게) */
	static constexpr float GateFunnel = 0.7f;
	static constexpr float NearZero = 1.e-4f;
	static constexpr double MsPerSecond = 1000.0;
	static constexpr float HalfShare = 0.5f;
	static constexpr float Twice = 2.f;
	/** 도약 높이 곡선 (클수록 꼭대기에 오래 머문다) */
	static constexpr float LeapHang = 3.f;
	static constexpr uint32 RandomSeed = 20261122u;
	static constexpr float DriftPhaseSpeed = 0.37f;
	static constexpr float FullTurn = 2.f * UE_PI;
	/** 이웃 찾기 고리: 가운데 줄은 왼쪽·오른쪽 끝 칸만 본다 (고리 반지름 x 이만큼 건너뛴다) */
	static constexpr int32 RingSides = 2;
};
