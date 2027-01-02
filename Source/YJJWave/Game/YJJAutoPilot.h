#pragma once

#include "CoreMinimal.h"
#include "Sim/YJJHorde.h"

class AYJJWaveGameMode;
class AYJJWaveHUD;
class FYJJBattle;

/** 밸런스 기록: 웨이브 하나 동안 봇이 모은 값. 웨이브가 바뀌거나 판이 끝나면 [Balance] 한 줄로 남긴다 (Tools/Check/balance.py 가 읽는다) */
struct FYJJWaveSample
{
	float StartTime = 0.f;
	float StartWall = 0.f;
	int32 StartKills = 0;
	int32 StartSpawned = 0;
	/** 이번 웨이브에 들어온 금화 (처치·건물·기본 수입) */
	double GoldEarned = 0.0;
	int32 PeakEnemies = 0;
	/** 적 앞줄이 성문에 가장 가까이 온 정도 (0 = 성문, 1 = 전장 끝) */
	float ClosestFront = 1.f;
	/** 끓기 단계마다 머문 게임 시간 */
	TArray<float> BoilTime;
};

/**
 * 자동 플레이 봇 (검증·영상 소재용).
 * 병영을 Buildings.csv BotWeight 비율대로 짓고, 칸이 다 차면 가장 싼 강화를 사고,
 * 영혼이 모이면 이어진 별 중 큰 별을 먼저 찍고, 스펠은 준비되는 대로 전선에 쓴다.
 * 카메라는 전선을 따라가며 스크린샷을 남기고, 정해진 게임 시간이 지나면 요약을 로그에 남기고 끈다.
 */
class FYJJAutoPilot
{
public:
	FYJJAutoPilot(AYJJWaveGameMode* InMode, float InDuration, float InShotInterval, bool bInBench);
	/** 판에 들어가기 전: 타이틀 한 장 → 월드맵 한 장. 다 찍으면 true (게임 모드가 판을 시작한다) */
	bool TickMenus(float RealDeltaSeconds);
	/** 스테이지마다 영웅을 돌아가며 (마지막 영웅부터, 새 영웅을 먼저 써 보게) */
	void PickHeroFor(int32 Stage);

	void Tick(float RealDeltaSeconds);

	/** 전투 녹화 (yjj.FilmFrom > 0): 홍도로 그 판에 들어가 정해진 때부터 모든 장면을 Saved/Screenshots 에 MovieFrame 으로 남긴다 */
	static bool IsFilming() { return FilmFrom.GetValueOnGameThread() > 0.f; }
	static int32 FilmStageIndex() { return FMath::Max(FilmStage.GetValueOnGameThread() - 1, 0); }

private:
	static TAutoConsoleVariable<float> FilmFrom;
	static TAutoConsoleVariable<int32> FilmStage;
	static TAutoConsoleVariable<FString> TestHero;
	static TAutoConsoleVariable<float> FilmZoom;
	static TAutoConsoleVariable<float> FilmUltimate;
	/** 녹화 화면: 영웅을 따라간다. 확인용 사진과 배속 확인은 하지 않는다 */
	void Film(FYJJBattle& Battle, AYJJWaveHUD* HUD, float RealDeltaSeconds);
	bool bFilmOn = false;
	bool bFilmedUltimate = false;
	void Think(FYJJBattle& Battle);
	void SpendGold(FYJJBattle& Battle);
	void SpendSouls(FYJJBattle& Battle);
	void CastSpells(FYJJBattle& Battle);
	void FollowFront(const FYJJBattle& Battle, AYJJWaveHUD* HUD, float RealDeltaSeconds);
	void Finish(const FYJJBattle& Battle);
	int32 PickBuilding(const FYJJBattle& Battle) const;
	/** 밸런스 기록: 매 틱 값 모으기, 웨이브 시작, 웨이브 한 줄 남기기 */
	void TrackBalance(const FYJJBattle& Battle);
	void BeginWave(const FYJJBattle& Battle);
	void LogWave(const FYJJBattle& Battle, const TCHAR* End);

	AYJJWaveGameMode* Mode = nullptr;
	float Duration = 0.f;
	float ShotInterval = 0.f;
	float ShotTimer = 0.f;
	float ThinkTimer = 0.f;
	int32 ShotCount = 0;
	int32 LastLevel = 0;
	bool bFinished = false;
	/** 벤치마크: 전장 전체가 보이게 멀리서 (그리기 최악 조건) */
	bool bBench = false;
	float ExitTimer = 0.f;
	/** 여러 스테이지에 걸친 게임 시간 합 */
	float TotalTime = 0.f;
	bool bTreeShot = false;
	bool bCardShot = false;
	bool bScoopShot = false;
	bool bOptionsShot = false;
	bool bCutShot = false;
	bool bBuyShot = false;
	bool bBurnShot = false;
	bool bPotShot = false;
	bool bTalkShot = false;
	bool bPromoteShot = false;
	bool bSmackShot = false;
	bool bHeroSkillShot = false;
	bool bBossSkillShot = false;
	bool bSkillTextShot = false;
	/** 줌 확인: 0 = 가장 멀리 한 장, 1 = 가장 가까이 한 장, 2 = 끝 */
	int32 ZoomShotStep = 0;
	/** 그 줌을 유지하는 남은 시간 (실제 초, 스크린샷이 저장될 때까지) */
	float ZoomShotHold = 0.f;
	// 배속 토글 확인: 두 번째 웨이브에서 토글을 눌러 게임 시간이 몇 배로 흐르는지 재고 되돌린다 (0 아직, 1 재는 중, 2 끝)
	int32 SpeedCheck = SpeedCheckIdle;
	float SpeedCheckReal = 0.f;
	float SpeedCheckStart = 0.f;
	static constexpr int32 SpeedCheckWave = 2;
	static constexpr float SpeedCheckSeconds = 4.f;
	int32 MenuStep = 0;
	bool bEndingShot = false;
	bool bResultShot = false;
	float ResultWait = 0.f;
	float MenuTimer = 0.f;
	float CardShotWait = 0.f;

	// 성능 기록
	double StepMsSum = 0.0;
	double FrameMsSum = 0.0;
	int32 Samples = 0;
	float WorstStepMs = 0.f;
	int32 PeakUnits = 0;
	// 밀집 구간: 유닛이 최대치의 DenseShare 이상 살아 있을 때만
	double DenseStepMsSum = 0.0;
	double DenseFrameMsSum = 0.0;
	int32 DenseSamples = 0;
	float DenseWorstFrameMs = 0.f;
	double DensePhaseMsSum[static_cast<int32>(EYJJHordePhase::Count)] = {};
	double DenseUnitDrawMsSum = 0.0;
	int64 DenseVisibleSum = 0;
	double DenseWaitMsSum = 0.0;
	double DenseReorderMsSum = 0.0;
	// 밀집 구간 프레임 나눠 보기: 게임 스레드·렌더 스레드·GPU·HUD 전체
	double DenseGameThreadMsSum = 0.0;
	double DenseRenderThreadMsSum = 0.0;
	double DenseGpuMsSum = 0.0;
	double DenseHudMsSum = 0.0;
	int64 DenseBigDrawnSum = 0;
	FRandomStream Random;
	// 밸런스 기록
	FYJJWaveSample Wave;
	int32 BalanceStage = INDEX_NONE;
	int32 BalanceWave = 0;
	bool bStageLogged = false;
	double LastGold = 0.0;
	float LastBattleTime = 0.f;

	/** 영웅이 화면 가운데보다 이만큼 (전장 거리) 왼쪽에 선다 */
	static constexpr float FilmLead = 120.f;
	static constexpr int32 RandomSeed = 1234;
	static constexpr float MsPerSecond = 1000.f;
	static constexpr float DenseShare = 0.8f;
	/** 끝난 뒤 종료 대기의 이 비율이 지나면 특성 성좌 화면을 한 장 찍는다 */
	static constexpr float BuyShotAt = 0.85f;
	static constexpr int32 BuyShotBuilding = 1;
	static constexpr float TreeShotAt = 0.6f;
	/** 주문 연출이 이만큼 지났을 때 한 장 (갈라진 땅·불바다 확인용) */
	static constexpr float SpellShotAt = 0.15f;
	/** 말풍선이 이만큼 (초) 나온 뒤 한 장 */
	static constexpr float TalkShotAt = 1.2f;
	static constexpr float Half = 0.5f;
	/** 진급 스크린샷: 빛이 이만큼 진행됐을 때, 이 확대로 */
	static constexpr float PromoteShotAt = 0.3f;
	static constexpr float PromoteShotZoom = 1.6f;
	/** 국자 스크린샷: 내려오는 중 이만큼일 때 */
	static constexpr float SmackShotAt = 0.7f;
	/** 줌 확인 장면: 이 웨이브부터, 아주 작은 값·큰 값을 주면 HUD 가 최소·최대로 맞춘다 */
	static constexpr int32 ZoomShotWave = 2;
	static constexpr float ZoomOutShot = 0.01f;
	static constexpr float ZoomInShot = 100.f;
	static constexpr int32 ZoomShotSteps = 4;   // 전장 전체 · 영웅 · 성문 · 아래 끝 (EZoomShot)
	static constexpr float ZoomShotHoldTime = 0.6f;
	/** 큰 스킬: 쾅 고리가 이만큼 퍼졌을 때, 보스 예고 원이 이만큼 찼을 때, 싹쓸이 글자가 이만큼 떴을 때 */
	static constexpr float SkillBlastShotAt = 0.25f;
	static constexpr float BossWarnShotAt = 0.6f;
	static constexpr float SkillTextShotAt = 0.15f;
	/** 메뉴 화면이 그려질 때까지 기다리는 실제 시간 */
	static constexpr float MenuShotWait = 0.6f;
	/** 결과 창 별 연출이 다 나올 때까지 (실제 시간) */
	static constexpr float ResultShotDelay = 4.0f;
	/** 그다음 옵션 화면 */
	static constexpr float OptionsShotAt = 0.25f;
	/** 컷씬 첫 줄이 이만큼 지나면 찍는다 */
	static constexpr float CutShotAt = 0.9f;
	static constexpr const TCHAR* ShotPrefix = TEXT("Play_");
	/** 메뉴 확인 순서: 타이틀 찍기 → 월드맵으로 → 월드맵 찍기 → 월드맵 창마다 (열기, 찍기) → 닫고 판 시작 */
	enum EMenuStep : int32 { MenuTitleShot, MenuGoToMap, MenuMapShot, MenuFirstPanel };
	static constexpr int32 MenuStepsPerPanel = 2;
	/** 월드맵 창 스크린샷 이름 (EYJJMapPanel 순서) */
	static constexpr const TCHAR* MenuPanelShots[] = { TEXT("MapHeroes"), TEXT("MapSkills"), TEXT("MapPerks"), TEXT("MapBarracks"), TEXT("MapDex"), TEXT("MapRanking") };
	static constexpr int32 NumMenuPanels = UE_ARRAY_COUNT(MenuPanelShots);
	/** 배속 확인 단계 */
	enum ESpeedCheck : int32 { SpeedCheckIdle, SpeedCheckRunning, SpeedCheckDone };
	/** 줌 확인 장면 순서 */
	enum EZoomShot : int32 { ZoomShotField, ZoomShotHero, ZoomShotWall, ZoomShotEdge };
	static constexpr float Percent = 100.f;
};
