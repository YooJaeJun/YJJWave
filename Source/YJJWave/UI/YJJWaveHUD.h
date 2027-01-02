#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Data/YJJTuning.h"
#include "GameFramework/HUD.h"
#include "HAL/IConsoleManager.h"
#include "Render/YJJPointTexture.h"
#include "Render/YJJSpriteRenderItem.h"
#include "Render/YJJTextureLoader.h"
#include "Sim/YJJHorde.h"
#include "Sim/YJJWaveTypes.h"
#include "YJJWaveHUD.generated.h"

class FBatchedElements;
class FCanvas;
class FTexture;
class FYJJBattle;
class UFont;
class UTexture2D;
class UTextureRenderTarget2D;
struct FCompositeFont;
struct FYJJPlot;

/** 죽어서 날아가는 중인 몸 (땅에 닿으면 바닥에 구워진다) */
struct FYJJDying
{
	FVector2f Pos = FVector2f::ZeroVector;
	FVector2f Vel = FVector2f::ZeroVector;
	float Height = 0.f;
	float Rise = 0.f;
	float Spin = 0.f;
	float Angle = 0.f;
	/** 쓰러지는 동작이 있는 유닛: 지난 시간 (초) */
	float Age = 0.f;
	bool bLanded = false;
	/** 그릴 모습 (YJJData::Look) */
	int32 Look = 0;
	bool bFaceLeft = false;
};

/** 바닥 렌더 타깃에 구울 것 하나 */
struct FYJJStamp
{
	FVector2f Pos = FVector2f::ZeroVector;
	float Size = 0.f;
	float Angle = 0.f;
	int32 Cell = 0;           // 아틀라스 칸 번호
	bool bUnits = false;      // true: 유닛 그림, false: Fx.png
	int32 BigRow = INDEX_NONE; // 큰 유닛 그림 (BigAtlases 번호), 아니면 Units.png
	bool bSmooth = false;     // 매끈한 작은 유닛 그림 (SmoothUnits.png)
	bool bFlip = false;
	FLinearColor Color = FLinearColor::White;
};

/** 유성 그을음: 바닥에 굽지 않고 따로 그려 잠깐 남았다가 옅어진다 */
struct FYJJScorch
{
	FVector2f Pos = FVector2f::ZeroVector;
	float Size = 0.f;
	float Angle = 0.f;
	float Age = 0.f;
};

/** 성 한 채 (유닛과 앞뒤를 맞춰 그린다: 뒤에 선 유닛은 성에 가려진다) */
struct FYJJWallPiece
{
	FVector2f Feet = FVector2f::ZeroVector;   // 밑동 가운데 (월드)
	int32 Castle = 0;
};

/** 불바다 불꽃 하나 (유닛과 앞뒤를 맞춰 그린다: 앞에 선 유닛이 밑동을 가려 땅에서 타는 것처럼 보인다) */
struct FYJJFlame
{
	FVector2f Foot = FVector2f::ZeroVector;   // 밑동 가운데 (월드)
	float Size = 0.f;
	int32 Cell = 0;
	bool bFlip = false;
};

/** 전체 화면 창(주문·병영·도감·랭킹·특성) 배치. 화면이 좁으면 양옆 폭을 줄인다 (LayoutBook) */
struct FYJJBookLayout
{
	float ListW = 0.f;
	float InfoX = 0.f;
	float InfoW = 0.f;
	float CenterX = 0.f;
	float CenterW = 0.f;
	/** 차림표 글 왼쪽·오른쪽 끝 */
	float TextX = 0.f;
	float TextRight = 0.f;
	/** 좁은 화면에서 양옆을 줄인 비율 */
	float Fit = 1.f;
};

/** 아틀라스 한 장 (정사각 칸) */
struct FYJJAtlas
{
	UTexture2D* Texture = nullptr;
	/** 논리 칸 수 (한 줄 = 한 유닛의 동작 칸들) */
	int32 Columns = 1;
	/** 그림 파일의 실제 칸 수 */
	int32 SheetColumns = 1;
	/** 논리 칸 하나를 몇 칸의 중간 프레임으로 쪼갰나 (큰 유닛 = 4, 나머지 1) */
	int32 FrameMul = 1;
	FVector2f CellUV = FVector2f::UnitVector;

	/** LogicalColumns가 0이면 그림 파일 칸 수 그대로 */
	void Init(UTexture2D* InTexture, float CellPixels, int32 InFrameMul = 1, int32 LogicalColumns = 0);
	FVector2f UV(int32 Cell) const;
	/** Sub = 중간 프레임 (0 ~ FrameMul-1) */
	FVector2f UV(int32 Column, int32 Row, int32 Sub = 0) const;
};

/** 캔버스 배치 하나 (텍스처 하나 + 반투명) 에 사각형을 넣는 곳 */
struct FYJJQuadBatch
{
	FBatchedElements* Elements = nullptr;
	const FTexture* Texture = nullptr;
};

/** 화면 위쪽 큰 글자 (물량 돌파·학살·보스 처치) */
/** 알림 급수: 큰 것이 먼저 뜬다 */
enum class EYJJNotice : uint8
{
	Minor,    // 자랑거리 (연속 처치·병력 수): 다른 알림이 있으면 건너뛴다
	Normal,
	Urgent,   // 보스·마지막 웨이브·습격: 기다리는 줄 맨 앞, 오래 밀려도 버리지 않는다
	Instant   // 방금 누른 것에 대한 대답 (금화 부족): 떠 있는 알림을 밀어내고 바로
};

struct FYJJBanner
{
	FString Text;
	FName Sound;
	EYJJNotice Kind = EYJJNotice::Normal;
	float Age = 0.f;
	/** 못 뜨고 기다린 시간 */
	float Wait = 0.f;
	bool bShown = false;
};

/** 지금 주고받는 말풍선 대화 (Dialogues.csv) */
struct FYJJTalkPlay
{
	int32 Talk = INDEX_NONE;
	int32 Line = 0;
	/** 이 줄이 뜬 지 (음수면 앞 줄 끝나고 기다리는 중) */
	float Age = 0.f;
	bool bVoiced = false;
};

/** 솥 숫자 옆에 튀어 오르는 +뼈 (모아서 한 번에, 지난 시간) */
struct FYJJPotPop
{
	int32 Value = 0;
	float Age = 0.f;
};

/** 처치 금화 튀기 (월드 자리, 금액, 지난 시간) */
struct FYJJCoinPop
{
	FVector2f Pos = FVector2f::ZeroVector;
	int32 Value = 0;
	float Age = 0.f;
	float Side = 0.f;
};

/** 화면 버튼 영역 (마우스 판정) */
struct FYJJButton
{
	FBox2f Rect = FBox2f(ForceInit);
	int32 Kind = 0;
	int32 Index = 0;
};

/**
 * 화면 전부를 그린다: 바닥(피·시체가 쌓이는 렌더 타깃) → 진지·성벽 → 유닛 수만 마리 → 연출 → UI → 특성 성좌.
 * 유닛은 아틀라스 한 장으로 캔버스 배치에 사각형을 직접 넣어 드로우 콜 하나로 그린다.
 * UI 좌표는 1920x1080 가상 화면, 전장은 카메라(가운데·확대)로 월드 → 화면.
 */
/** 월드맵 아래 버튼으로 여는 창 */
enum class EYJJMapPanel : uint8
{
	Heroes,
	Skills,
	Perks,
	Barracks,
	Dex,
	Ranking,
	None,
};

UCLASS()
class YJJWAVE_API AYJJWaveHUD : public AHUD
{
	GENERATED_BODY()

public:
	AYJJWaveHUD();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void DrawHUD() override;

	// ---- 입력 (플레이어 컨트롤러가 넘긴다) ----
	void HandleMouseDown(bool bRight);
	void HandleMouseUp(bool bRight);
	void HandleWheel(float Delta);
	/** 터치: 손가락 자리를 마우스 자리로 쓴다 (모바일엔 마우스가 없다) */
	void SetTouchPointer(const FVector2f& Screen) { TouchPos = Screen; bTouchPointer = true; }
	/** 진짜 마우스를 쓰면 손가락 자리를 버리고 마우스 자리로 돌아간다 (터치 뒤 마우스가 먹통이 되지 않게) */
	void ClearTouchPointer() { bTouchPointer = false; }
	bool UsingTouchPointer() const { return bTouchPointer; }
	/** 마지막 입력이 패드였나 (패드면 기본 버튼 금테 포커스를 보이고, 마우스를 쓰면 숨긴다) */
	void SetPadInput(bool bPad) { bPadInput = bPad; }
	/** 두 번째 손가락이 닿으면: 누르던 클릭·끌기를 취소한다 */
	void CancelPointer() { bLeftDown = bLeftDragged = false; }
	/** 두 손가락 확대·이동: 시작 → (손가락 사이 비율, 가운데 자리) */
	void PinchBegin(const FVector2f& Mid);
	void PinchUpdate(float Ratio, const FVector2f& Mid);
	void HandleKey(const FKey& Key);
	void SetPanInput(const FVector2f& Axis) { PanInput = Axis; }
	/** 화살표·오른쪽 스틱: 영웅을 직접 몬다 (0 이면 손을 뗐다) */
	void SteerHero(const FVector2f& Stick);

	/** 판을 새로 시작할 때 (바닥·시체 초기화) */
	void ResetBattleView();

	// 카메라
	FVector2f WorldToScreen(const FVector2f& World) const;
	/** 전장이 그려지는 화면 영역 (좌측 패널 오른쪽) */
	FVector2f WorldViewCenter() const;
	FVector2f WorldViewSize() const;
	float WorldCenterVirtualX() const;
	FVector2f ScreenToWorld(const FVector2f& Screen) const;
	void FocusWorld(const FVector2f& World, float NewZoom);
	FVector2f CameraCenter() const { return CamCenter; }

	bool IsTreeOpen() const { return bTreeOpen; }
	bool IsOptionsOpen() const { return bOptionsOpen; }
	void SetOptionsOpen(bool bOpen) { bOptionsOpen = bOpen; }
	void SetBuyPopup(int32 Building) { BuyPopupFor = Building; SelectedBuilding = Building == INDEX_NONE ? SelectedBuilding : Building; }
	/** 지난 프레임 DrawUnits 의 CPU 시간 (화면 안 유닛 고르기·정렬·사각형 넣기) */
	float LastUnitDrawMs() const { return UnitDrawMs; }
	/** 지난 DrawHUD 전체에 걸린 CPU 시간 (유닛 그리기 포함) */
	float LastHudDrawMs() const { return static_cast<float>(HudDrawSeconds * MsPerSecond); }
	int32 LastVisibleUnits() const { return Sorted.Num(); }
	/** 지난 프레임 큰 그림(고해상도 아틀라스)으로 따로 그린 유닛 수 = 작은 유닛 배치가 끊긴 횟수 */
	int32 LastBigDrawn() const { return BigSorted.Num(); }
	void SetTreeOpen(bool bOpen) { bTreeOpen = bOpen; }
	/** 월드맵 영웅 고르기를 연다 (그 스테이지로 출전, INDEX_NONE 이면 닫기) */
	/** 국자 뜨기가 다 멈췄나 (이제 카드를 고를 수 있다) */
	bool IsScoopDone() const;
	/** 국자 뜨기가 시작된 지 (실제 시간) */
	float GetScoopAge() const { return ScoopAge; }
	/** 열린 창에서 볼 줄을 고른다 (봇이 화면을 찍을 때) */
	void ViewInPanel(int32 Index) { BookView = Index; }
	void OpenMapPanel(EYJJMapPanel Panel) { MapPanel = Panel; bTreeOpen = Panel == EYJJMapPanel::Perks; BookView = Panel == EYJJMapPanel::Ranking ? INDEX_NONE : 0; }
	/** 오토파일럿 스크린샷용: 마우스 대신 이 별의 설명창을 띄운다 (INDEX_NONE이면 마우스) */
	void SetForcedHoverPerk(int32 Perk) { ForcedHoverPerk = Perk; }
	/** 지금 말풍선이 뜬 지 (없으면 음수, 오토파일럿 스크린샷용) */
	float TalkAge() const { return TalkNow.Talk != INDEX_NONE ? TalkNow.Age : -1.f; }

private:
	enum class EButton : int32
	{
		BuildCard,
		Charge,
		HeroSkill,
		Spell,
		Tree,
		TreeClose,
		Speed,
		Restart,
		NextStage,
		Card,
		HeroPick,
		MapPanel,
		MapClose,
		BookPick,
		BookEquip,
		Buy,
		Option,
		OpenOptions,
		Pot,
		TitleStart,
		TitleQuit,
		WorldStage,
		WorldBack,
		ResultMap,
		Seasoning,
		Loot,
		CallWave,
		PlotUpgrade,
		PlotSell,
		PerkTake,
	};

	/** 기다리지 않는 판 (Horde 밖 필드만). 유닛은 View() */
	FYJJBattle* Battle() const;
	/** 판을 바꾸는 입력용: 작업 스레드 시뮬이 끝날 때까지 기다린다 */
	FYJJBattle* EditBattle() const;
	/** 이번 프레임 유닛 사본 */
	const FYJJHordeView& View() const;
	const FYJJUILayout& UI() const;

	// 준비
	void LoadArt();
	/** 판 시작: 이번 판에 나올 큰 유닛 그림만 남기고 내려놓은 뒤 없는 것은 백그라운드로 읽기 시작 (바닥 그림도 이번 판 것만) */
	void PrepareBattleArt();
	/** 큰 유닛 그림이 없으면 백그라운드로 읽기 시작 (이미 있거나 읽는 중이면 그대로). 다 읽을 때까지는 Units.png 작은 그림 */
	void RequestBigArt(int32 Unit);
	/** 백그라운드에서 다 푼 큰 유닛 그림을 텍스처로 만든다 (매 프레임, 게임 스레드) */
	void FinishPendingArt();
	/** 이번 판에 나올 수 있는 유닛: 웨이브·진지·시작 병영·모든 병영 병사·영웅, 그리고 진급·강령·소환으로 이어지는 유닛 */
	TBitArray<> BattleUnits() const;
	/** 지금 올라간 그림의 그래픽 메모리 (밉 포함) 를 로그로 */
	void LogArtMemory(const TCHAR* Why) const;
	/** 스테이지 바닥 그림 파일 이름 (Outer = 전장 바깥) */
	static FString GroundFileFor(int32 Stage, bool bOuter);
	/** 지금 그리는 그림 (큰 그림, 아직 없으면 Units.png 작은 그림 줄) 에 맞는 동작 칸 */
	const FYJJAnimRange& AnimFor(const FYJJUnitDef& Def, EYJJAnim Action) const;
	void InitGround();
	TSharedPtr<const FCompositeFont> GetGameFont();

	// 시체·바닥
	void TakeDeaths();
	void UpdateDying(float Dt);
	void UpdateScorches(float Dt);
	void BakeStamps();
	void AddBlood(const FVector2f& Pos, float Size);

	// 전장
	void UpdateCamera(float Dt);
	void ClampCamera();
	void DrawWorld();
	void DrawGround();
	/** 전장 소품 (DecorPlace.csv): 바닥 바로 위, 병사·피 아래. 바람에 살랑, 누르면 짧은 장난 */
	void DrawDecor();
	/** 이 자리(월드)에 있는 누를 수 있는 소품 (DecorPlace 번호, 없으면 INDEX_NONE) */
	int32 DecorAt(const FVector2f& World) const;
	void PokeDecor(int32 Place);
	/** 소품 그림 (없으면 nullptr, 오류를 남기지 않는다) */
	UTexture2D* DecorSheet(const FString& File);
	void DrawCamp();
	/** 진지 막사 그림 줄 (강화 단계, 빈 칸은 0) */
	int32 PlotTier(const FYJJPlot& Plot) const;
	/** BuildingShadows.png 에서 막사 (열, 단계) 의 그림자 (bAo = 밑동 어둡게) 자리와 크기 (UV) */
	FVector2f BuildingShadowUV(int32 Column, int32 Tier, bool bAo, FVector2f& OutUVSize) const;
	/** CampShadows.png 에서 적 진지의 그림자 (bAo = 밑동 어둡게) UV (u0, v0, du, dv). 왼쪽을 보면 뒤집은 그림으로 만든 줄 */
	FVector4f CampShadowUV(int32 Type, bool bFaceLeft, bool bAo) const;
	/** 적 진지 하나의 건물 모양 그림자 (bAo = 그림 위 밑동 어둡게) */
	void DrawCampShadow(int32 Slot, bool bAo);
	void DrawUnits();
	/** Sorted[Begin, End) 작은 유닛을 인스턴싱 한 번으로 */
	void DrawSmallUnits(int32 Begin, int32 End);
	/** 큰 유닛 하나 (고해상도 아틀라스, 따로 한 배치) */
	void DrawBigUnit(int32 Slot);
	/** 큰 유닛 사각형 하나 채우기 (TextureSlot = FYJJSpriteInstance 그림 칸). ParallelFor 안에서 부른다: 읽기만 */
	void FillBigSprite(FYJJSpriteInstance& Sprite, const FYJJHordeView& Horde, int32 Slot, const FYJJAtlas& BigAtlas, int32 TextureSlot) const;
	/** 이번 프레임 화면에 많은 큰 그림부터 작은 유닛 배치에 섞을 것을 고른다 (BigRowCount → BigRowSlot, BatchedBig) */
	void PickBatchedBigArt();
	/** 작은 유닛 배치에 섞어 그리는 큰 유닛이면 그 큰 그림 번호 (BatchedBig), 아니면 INDEX_NONE */
	int32 BatchedBigSlot(const FYJJUnitDef& Def) const { return !Def.bCamp && BigRowSlot.IsValidIndex(Def.BigRow) ? BigRowSlot[Def.BigRow] : INDEX_NONE; }
	/** 유닛 그림 칸: 공격 > 맞음 > 걷기 > 숨쉬기 (ParallelFor 안에서 부른다: 읽기만) */
	/** OutSub: 그 칸 안에서 얼마나 진행했나 (0~1, 큰 유닛 중간 프레임용) */
	int32 PickFrame(const FYJJHordeView& Horde, int32 Slot, float* OutSub = nullptr) const;
	/** bUnder = 쓰러지는 동작에서 이미 땅에 닿은 몸 (서 있는 유닛보다 먼저 그려 뒤에 깔린다) */
	void DrawDying(bool bUnder);
	/** 시체를 바닥에 굽는다 */
	void StampCorpse(const FYJJUnitDef& Def, const FVector2f& Pos, bool bFaceLeft, const FLinearColor& Color);
	/** 컷씬 대사가 아직 타이핑 중이면 다 보여 주고 true */
	bool FinishCutsceneTyping();
	void DrawScorches();
	/** 불바다: 달아오른 땅을 깔고 불꽃을 Flames 에 모은다 (불꽃은 DrawUnits 가 유닛 사이에 그린다) */
	void DrawBurnGround();
	void DrawFlame(const FYJJFlame& Flame);
	void DrawProjectiles();
	void DrawEffects();
	/** 움직이는 효과: 첫 칸 + 진행도(0~1)에 맞는 프레임 칸 */
	int32 FxFrame(float First, float T) const;
	/** 조준 중인 스킬: 범위 고리 */
	void DrawSpellAim();
	// 왕국의 마지막 냄비 (솥 → 국물 면·거품·김 → 뚜껑 → 글자)
	/** 좌측 패널 솥 칸: 솥 그림 · 단계 · 뼈 숫자(+N) · 단계 눈금 게이지. 누르면(Q) 뚜껑을 연다. 높이를 돌려준다 */
	void DrawPotPanel(float X, float W);
	void DrawPotTooltip();
	/** 주문 칸(F1·F2·F3)에 마우스: 무엇을 하는지 + Lv 수치 */
	void DrawSpellTooltip();
	/** 냄비 뚜껑 열기 (클릭·Q) */
	void OpenPot();
	/** 길 고르기 중인 냄비를 그 길에 붓는다 (INDEX_NONE = 가장 급한 길) */
	void PourPot(int32 Lane);
	/** 냄비를 부을 길 고르기: 길 셋을 밝히고 마우스가 있는 길을 더 밝힌다 */
	void DrawPotAim();
	/** 하늘에서 기울어진 냄비와 쏟아지는 국물 */
	void DrawPourPots();
	/** 냄비를 부을 길을 고르는 중 */
	bool bAimPot = false;
	// 말풍선 대화 (Dialogues.csv): 판 사건을 듣고 조건이 맞는 대화를 한 판에 한 번
	void TakeEvents();
	bool TalkMatches(const FYJJTalk& Talk, const FYJJBattleEvent& Event) const;
	void UpdateTalks(float Dt);
	void DrawTalks();
	/** 이번 프레임 대사 상자 위·아래 y (없으면 0): 배너가 상자와 겹치면 아래로 비킨다 */
	float TalkTop = 0.f;
	float TalkBottom = 0.f;
	/** 그 유닛이 전장에 있으면 화면 가운데에 가장 가까운 슬롯 (없으면 INDEX_NONE) */
	int32 FindSpeaker(int32 Unit) const;

	// 사각형 배치 (캔버스 배치에 직접)
	FYJJQuadBatch BeginBatch(FCanvas* Target, UTexture2D* Texture, int32 ExpectedQuads) const;
	/** 같은 텍스처를 점 샘플링으로 (도트 그림을 크게 그릴 때) */
	FYJJQuadBatch BeginPointBatch(FCanvas* Target, UTexture2D* Texture, int32 ExpectedQuads);
	/** 도트 그림 (점 샘플링할 그림): Units.png 와 도트 큰 유닛 그림만 */
	bool IsDotArt(const UTexture2D* Texture) const;
	/** 이펙트 그림의 점 샘플링 리소스 (인스턴싱 그림자용) */
	const FTexture* FxPointResource();
	/**
	 * 도트 그림(칸 CellPixels px, 도트 Dot px)을 Size(가상) 로 그릴 때: 도트 하나가 화면 DotSnapMinPx 이상이면
	 * 도트 하나 = 화면 정수 픽셀이 되게 Size 를 고치고 true (점 샘플링으로 그린다). 작게 그리면 그대로 false.
 * 도트 하나는 DotSnapMaxPx 보다 커지지 않는다 (작은 그림을 억지로 키우지 않게)
	 */
	bool SnapDotSize(float& InOutSize, float CellPixels, float Dot) const;
	/** 가상 좌표 → 화면 픽셀 경계에 맞춘 화면 좌표 */
	FVector2f SnapToScreen(const FVector2f& Virtual) const;
	void AddQuad(const FYJJQuadBatch& Batch, const FVector2f& TopLeft, const FVector2f& Size, const FVector2f& UV0, const FVector2f& UVSize, const FLinearColor& Color, bool bFlipX) const;
	void AddQuadRotated(const FYJJQuadBatch& Batch, const FVector2f& Center, const FVector2f& Size, float Angle, const FVector2f& UV0, const FVector2f& UVSize, const FLinearColor& Color, bool bFlipX) const;

	// UI (1920x1080 가상 좌표)
	/** 좌측 패널 하나에 모든 UI (물결·VS·보스·자원·병영·스펠·특성·성능) */
	void DrawSidePanel();
	/** 병영 카드 아래 즉시 구매 팝업 */
	void DrawBuyPopup(float X, float W);
	/** 지은 막사 둘레 링 메뉴: 업그레이드(비용) · 판매(돌려받는 금화) */
	void DrawPlotRing();
	/** 화면 오른쪽 위 배속 버튼 */
	void DrawSpeedButton();
	/** 영웅·보스 머리 위 작은 체력 게이지 */
	void DrawUnitBars();
	/** 지금 에이스 몸빛 (금빛이 숨 쉬듯 깜빡인다) */
	FLinearColor AceTint() const;
	/** 에이스 머리 위 별. Rise 는 떠오른 높이 (화면) */
	void DrawAceStar(const FVector2f& Pos, float UnitSize, float Rise, float Alpha);
	/** 에이스 이름 (Tag = 이름 번호 + 1) */
	static FString AceName(int32 Tag);
	/** 연속 처치 숫자 (화면 오른쪽, 처치할수록 커지고 붉어진다) */
	/** 솥 판 아래 끓기 줄: 단계 이름, 끓기 막대, 지금 받는 효과 */
	void DrawBoilRow(float X, float W, float NameX);
	float BuyCountOf(int32 Index) const;
	void DrawPlotTooltip();
	void DrawTree();
	void DrawGameOver();
	/** 결과 영수증 한 장. 다 찍히는 때(결과 창 시작부터 초)를 돌려준다 */
	float DrawReceipt(float X, float Y, float K);
	TArray<TPair<FString, FString>> ReceiptRows() const;
	/** 결과 별 도장: 빈 동그라미에 얻은 만큼 하나씩 찍힌다 (Start = 첫 도장이 찍히는 때) */
	void DrawResultStars(float CenterX, float CenterY, float Start, int32 Stars, float K);
	/** 결과 창 Start 초부터 0→1 (한 칸이 나타나는 진행) */
	float ResultStep(float Start) const;
	/** 우리 성 두 채: 그림자를 깔고 WallPieces 에 모은다 (성은 DrawUnits 가 유닛과 앞뒤를 맞춰 그린다) */
	void DrawWall();
	/** 성 한 채 (성함·금 감·무너짐) */
	void DrawWallPiece(const FYJJWallPiece& Piece);
	/** 성 위 종이표 체력 (유닛 위에) */
	void DrawWallBar();
	void DrawBlockers();
	/** 땅 위 전선 띠: 아군 앞줄·적 앞줄 자리, 아군 띠 위에 "전선 +N%" (밀어낸 만큼 금화·영혼) */
	void DrawFrontLines();
	/** 고른 유닛 발밑 고리 */
	void DrawPickedRing();
	/** 이 확대에서 쫄병 도트 하나가 화면 몇 px 인지 */
	float DotPixels(float AtZoom) const;
	/** 도트 px 이 정수가 되는 확대 (Level px) */
	float ZoomForDots(int32 Level) const;
	/** 도트가 1px 이상이면 가장 가까운 정수 px 확대로 맞춘다 (그 아래는 그대로) */
	float SnapZoom(float AtZoom) const;
	/** 이 그림을 지금 확대에서 그릴 텍스처: 도트가 정수 px 이면 점 샘플링, 아니면 보간 */
	const FTexture* WorldSpriteResource(UTexture2D* Texture);
	/** 유닛 그림 왼쪽 위를 화면 정수 px 에 붙인다 (bPixelSnap 일 때) */
	FVector4f SnapRect(const FVector4f& Rect) const;
	/** 늘어짐: 단계마다 전장이 붉어진다 */
	void DrawAssaultTint();
	/** 돌격 엘리트가 달려올 길 */
	void DrawChargeLanes();
	/** 메즈 표시 (종족마다 그림 하나) */
	void DrawMezMarks();
	/** 영웅 목적지와 조종 글자 */
	void DrawHeroOrder();
	/** 보스 등장: 위아래 검은 띠와 이름, 카메라 당기기 */
	void DrawBossShow();
	void UpdateBossCamera();
	float BossShowShare() const;
	bool bBossCam = false;
	FVector2f BossCamBack = FVector2f::ZeroVector;
	float BossCamBackZoom = 1.f;
	/** 영웅을 눌러 보낼 자리를 고르는 중 */
	bool bAimHero = false;
	void SendHero(const FVector2f& World);
	inline static const TCHAR* const BossScreamKeys[] = { TEXT("Boss.Scream1"), TEXT("Boss.Scream2"), TEXT("Boss.Scream3"), TEXT("Boss.Scream4") };
	/** 엘리트·미니 보스 발밑 붉은 기운 */
	void DrawEliteAuras();
	/** 전장 아래 가운데: 고른 유닛 정보 (이름·체력·공격력·특성). 아무것도 안 골랐으면 영웅 */
	void DrawUnitInfo();
	/** 고른 유닛 슬롯 (보기 사본 기준, 없으면 영웅 → INDEX_NONE) */
	int32 SelectedSlot() const;
	void TryHeroCharge();
	/** 월드맵 아래 버튼 (영웅·스킬·특성) 과 그 창 */
	void DrawMapButtons();
	void DrawHeroLineup();
	void DrawHeroSkills();
	/** 병영 창: 왼쪽 병영 목록 · 가운데 병사 + 출전 칸 · 오른쪽 설명·출전 버튼 */
	void DrawBarracksBook();
	/** 양념 도감: 찾은 요리와 대표 요리 */
	void DrawDexBook();
	/** 랭킹 창: 왼쪽 스테이지 목록 · 오른쪽 그 스테이지 상위 기록 */
	void DrawRankingBook();
	/** 결과 오른쪽: 걸이에 걸린 전리품 식권 */
	void DrawResultLoot(float X, float W, float Top, float K);
	/** 좌측 패널 머리 아래: 곰탕·오늘의 적·대표 요리 (있을 때만, 다음 y 를 돌려준다) */
	float DrawMetaLines(float X, float Y, float W);
	/** 왼쪽 맨 위 스테이지 칸에 마우스가 있으면 오늘의 적·대표 요리를 옆에 띄운다 */
	bool bHeaderHover = false;
	float HeaderY = 0.f;
	/** 짓기 카드·숫자 키 칸 → 병영 번호 (출전 병영 순서, 없으면 INDEX_NONE) */
	int32 LoadoutBuilding(int32 Slot) const;
	/** 전체 화면 창 공통: 양옆 폭을 화면 너비에 맞추고 (LayoutBook) 종이 바탕·줄 제목·걸이·돌아가기를 그린다. bInfo = 오른쪽 차림표가 있다 */
	void DrawBookFrame(const FString& Head, const FString& Note, bool bInfo = true);
	void LayoutBook();
	void DrawHeadPair(const FString& Head, const FString& Note, float X0, float X1, const FLinearColor& NoteColor);
	void DrawBackText(EButton Kind, float X, float W);
	/** 차림표: 머리 (제목과 두 줄) · 설명 글 (다음 y 를 돌려준다) · 맨 아래 단추 */
	void DrawInfoHead(const FString& Title, const FLinearColor& Color);
	float DrawInfoText(const FString& Text, float Y, float Size, const FLinearColor& Color);
	void DrawInfoSlab(EButton Kind, const FString& Text, bool bCan, bool bMain, bool bDim = false);
	/** 지도 동그라미 크기 비율 (좁은 화면에서 줄인다) */
	float MapFit() const;
	void DrawRoute(const FVector2f& From, const FVector2f& To, float Bend, bool bOpen);
	void DrawStageSpot(int32 Stage, const FVector2f& At, float Fit);
	/** 특성 별자리: 차림표 왼쪽 빈자리에 맞춘 배율과 (0, 0) 이 놓일 자리 */
	float TreeFitScale(FVector2f& OutOrigin) const;
	float TreeLeft() const;
	void DrawPerkInfo(int32 Perk);
	FString PerkTitle(int32 Perk) const;
	int32 PerkIcon(int32 Perk) const;
	void TakePerk(int32 Perk);
	/** 가운데 칸 줄: 칸이 가장 커지는 열 수와 칸 너비 */
	void FitBoxGrid(int32 Count, int32& OutCols, float& OutCell) const;
	void DrawBoxGrid(const FString& Head, const FString& Note, int32 Count, TFunctionRef<void(int32, float, float, float)> DrawCell);
	/** 가운데 칸 하나 (이름 띠·꼬리표·잠김 도장·누르기). DrawSprite(가운데 x, 발 y, 자리 너비, 자리 높이, 색) 로 안의 그림을 그린다 */
	void DrawBoxCell(int32 Index, float X, float Y, float Cell, const FString& Name, const FString& Tag, bool bPicked, bool bLocked, TFunctionRef<void(float, float, float, float, const FLinearColor&)> DrawSprite);
	/** 왼쪽 식권 줄의 Slot 번째 (모두 Count 장). Pick 이 INDEX_NONE 이면 빈 자리라 누를 수 없다 */
	void DrawPartyTicket(int32 Slot, int32 Count, int32 Pick, const FString& Number, const FString& Name, const FString& Note, const FString& Value, TFunctionRef<void(float, float, float, float, const FLinearColor&)> DrawSprite);
	/** 자리(너비·높이)에 맞춘 아이콘·건물 */
	void DrawFitIcon(int32 Icon, float CenterX, float FootY, float RoomW, float RoomH, const FLinearColor& Tint);
	void DrawFitBuilding(int32 Building, float CenterX, float FootY, float RoomW, float RoomH, const FLinearColor& Tint);
	/** 종이 위 뜯는 점선 */
	void DrawCut(float X, float Y, float W);
	/** 전투와 같은 비율의 작은 유닛 그림 (Units.png, 숨쉬기). 도트 하나 = 정수 px */
	void DrawBoxUnit(int32 Unit, float CenterX, float FootY, const FLinearColor& Tint, int32 DotScale = 1);
	/** 병영 카드 막사: 정해진 칸 크기(가상 좌표)로 부드럽게 줄여 그린다 (손그림이라 정수 배에 묶지 않는다) */
	void DrawCardBuilding(int32 Building, float CenterX, float FootY, float Size, const FLinearColor& Tint = FLinearColor::White);
	/** 상자 그림 도트 하나의 화면 px: 전투 크기 × BoxMapScale 을 가장 가까운 정수로 (최소 1) */
	float BoxDotPixels(float DrawSize, float CellDots) const;
	/** 병영이 하는 일 한 줄 (몇 초마다 몇 명 / 금화 / 뼈 / 투척 / 이웃) */
	FString BuildingSummary(int32 Building) const;
	/** 싹쓸이 글자 (스킬 한 번에 많이 쓰러뜨렸을 때) */
	void DrawSkillTexts();
	/** 맞는 순간 찌그러짐·날아갈 때 떠오름을 넣은 유닛 사각형 (가운데, 반너비, 반높이) */
	FVector4f UnitRect(const FYJJHordeView& Horde, int32 Slot, float Size, const FVector2f& Feet) const;
	/** 처치한 적 자리에서 금화가 튀어 오른다 */
	void DrawCoinPops();
	void UpdateCoinPops(float Dt);
	/** 솥 뼈가 늘면 +N을 모아 튀기고 숫자를 툭 키운다 */
	void UpdatePotPops(float Dt);
	/** 화면 위 가운데: 다음 웨이브 버튼 (때가 되면 뜬다, 게이지가 다 차면 저절로) */
	void DrawWaveButton();
	/** 다음 웨이브 버튼에 올리거나 꾹 누르면: 길마다 무엇이 몇 마리 오는지 */
	void DrawWaveInfo(float CenterX, float Top);
	// 타이틀 · 월드맵 (YJJWaveHUD_Menu.cpp)
	void DrawTitle();
	void DrawWorldMap();
	/** 메뉴 버튼 하나 (가운데 글자) */
	/** 텍스처 한 장을 화면 영역에 (UV 전체) */
	/** 유닛 숨쉬기 그림 한 장 (타이틀 장식) */
	void DrawUnitSprite(int32 Unit, float CenterX, float FootY, float Size, bool bFaceLeft);
	/** 얼굴 자리(정사각 칸)에 초상화 대신 유닛 그림 그대로 */
	void DrawUnitPortrait(int32 Unit, float X, float Y, float Box);
	bool HoverButton(EButton Kind) const;
	/** 지금 스테이지 바닥 그림 (Stages.csv Ground, 없으면 Ground.png) */
	UTexture2D* GroundFor(int32 Stage);
	/** 전장 바깥 둘레 배경 (그 바닥 이름_Outer.png) */
	UTexture2D* GroundOuterFor(int32 Stage);
	UTexture2D* LoadGroundFile(const FString& File);
	void DrawDebugLine();
	void DrawPanel(float X, float Y, float W, float H, const FLinearColor& Color);
	void DrawBox(float X, float Y, float W, float H, const FLinearColor& Color);
	/** 사각형 바깥 둘레 테 (두께 Thick) */
	void DrawRing(float X, float Y, float W, float H, float Thick, const FLinearColor& Color);
	/** 방금 누른 버튼 둘레가 번쩍이며 퍼진다 (모든 버튼 공통) */
	void DrawClickFlash();
	void DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Color);
	// 국밥집 화면 (YJJWaveHUD_Shop.cpp)
	/** 그림의 한 조각 (Pixels = 그림 속 픽셀 자리) */
	void DrawPiece(UTexture2D* Texture, const FBox2f& Pixels, float X, float Y, float W, float H, const FLinearColor& Color);
	void DrawShade(float X, float Y, float W, float H, float Alpha);
	/** 종이 톱니 한 줄 (Y 에서 아래로, bUp 이면 위로) */
	void DrawTear(float X, float Y, float W, bool bUp, const FLinearColor& Color);
	/** 뜯어 낸 종이 (식권·알림) */
	void DrawSlip(float X, float Y, float W, float H, const FLinearColor& Color, bool bTornTop = false);
	/** 간판 단추 */
	void DrawSlab(float X, float Y, float W, float H, const FString& Text, float Size, const FLinearColor& Color, const FLinearColor& TextColor);
	/** 차림표 한 줄: 이름 ····· 값 */
	void DrawLeader(const FString& Name, const FString& Value, float X0, float X1, float CenterY, float Size, const FLinearColor& Color);
	/** 잉크가 덜 묻은 네모 도장 */
	void DrawStamp(const FString& Text, float CenterX, float CenterY, float Size, const FLinearColor& Color, const FLinearColor& PaperColor);
	/** 세로 글씨 (쓴 길이를 돌려준다) */
	float DrawVertical(const FString& Text, float CenterX, float Top, float Size, float MaxH, const FLinearColor& Color);
	/** 식권 걸이 봉 */
	void DrawRail(float X, float Y, float W);
	/** 꽉 찬 동그라미 / 테 두른 동그라미 */
	void DrawDisc(float CenterX, float CenterY, float Radius, const FLinearColor& Color);
	void DrawRimDisc(float CenterX, float CenterY, float Radius, float Line, const FLinearColor& Rim, const FLinearColor& Fill);
	void DrawThinBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Color, const FLinearColor& Back);
	/** 이다음 그리는 것을 돌리고 키운다 (도, 배). PopTurn 까지 */
	void PushTurn(float CenterX, float CenterY, float Degrees, float Scale = 1.f);
	void PopTurn();
	bool IsHovered(EButton Kind, int32 Index) const;
	void DrawTicket(int32 Slot, int32 Building, float X, float Y, float W, float H);
	void DrawTicketUnit(int32 Unit, float CenterX, float FootY, float Height, const FLinearColor& Tint);
	void DrawSkillTile(int32 Index, float X, float Y, float W, float H);
	void DrawScoreboard();
	void DrawNotice(const FString& Text, float CenterX, float CenterY, float Scale, float Alpha);
	void DrawHeroPoster(float W, int32 Equipped);
	/** 게이지 안 숫자: 게이지 높이에 맞춘 크기, 세로 가운데 */
	void DrawBarLabel(const FString& Text, float X, float Y, float W, float H);
	void DrawIcon(int32 Cell, float X, float Y, float Size, const FLinearColor& Color = FLinearColor::White);
	void DrawLabel(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float AlignX = 0.f, float MaxWidth = 0.f);
	/** 글자 몸통의 가운데를 (CenterX, CenterY)에 (버튼·게이지 안 글자) */
	void DrawLabelCentered(const FString& Text, float CenterX, float CenterY, float Size, const FLinearColor& Color, float MaxWidth = 0.f);
	/** 세로만 가운데: 아이콘 옆 숫자 */
	/** MaxWidth > 0 이면 칸이 모자랄 때 글자를 점점 줄여 그 안에 맞춘다 (MinFontSize 까지) */
	void DrawLabelLeftMiddle(const FString& Text, float X, float CenterY, float Size, const FLinearColor& Color, float AlignX, float MaxWidth = 0.f);
	FSlateFontInfo MakeFont(const FString& Text, float Size, float Alpha, float MaxWidth, float& OutWidth);
	/** 설명 글: 숫자(25, +8%, x1.6 …)만 YJJUI::Value 색으로 (색은 모든 설명에서 같다) */
	void DrawValueLabel(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float MaxWidth = 0.f);
	/** 숫자 조각인가: 숫자로 시작하거나 +·-·x 바로 뒤에 숫자 */
	static bool StartsNumber(const FString& Text, int32 Index);
	float MeasureWith(const FString& Text, const FSlateFontInfo& Font) const;
	void DrawText(const FString& Text, const FSlateFontInfo& Font, float Left, float Top, const FLinearColor& Color);
	/** 칸 너비에 맞춰 띄어쓰기 단위로 줄을 나눈다 (글자를 줄이지 않고) */
	TArray<FString> WrapText(const FString& Text, float Size, float MaxWidth);
	void DrawLine(const FVector2f& A, const FVector2f& B, const FLinearColor& Color, float Thickness);
	void AddButton(EButton Kind, int32 Index, float X, float Y, float W, float H);
	const FYJJButton* ButtonAt(const FVector2f& Virtual) const;
	FVector2f MouseScreen() const;
	FVector2f ToVirtual(const FVector2f& Screen) const;
	bool IsMouseOverUI() const;

	// 특성 성좌
	int32 PerkAt(const FVector2f& Virtual) const;
	FString PerkText(int32 Perk) const;
	/** 특성·카드 공통: 능력치 줄 + 특수 효과 줄 */
	FString EffectText(const FYJJPerkDef& Def) const;
	/** 주문 별 설명: 지금 Lv 수치, 다음 Lv, Lv별 특수 효과 */
	FString SpellText(EYJJSpell Spell) const;
	FString SpellStatText(EYJJSpell Spell, const FYJJSpellStats& Stats) const;
	int32 SpellIcon(EYJJSpell Spell) const;
	/** 주문 키·버튼: 조준이 필요한 주문은 커서가 전장 위면 바로, 아니면 조준 상태로 */
	void PressSpell(EYJJSpell Spell);
	static bool NeedsAim(EYJJSpell Spell) { return Spell != EYJJSpell::Rally; }
	void DrawCardPick();
	/** 국자 하나 + 솥: 지금 뜨는 재료가 휙휙 바뀌다 멈추고 그 카드 자리로 날아간다 */
	void DrawScoop(float PotCenterX, const TArray<FVector2f>& CardIcons);
	/** 다 뜬 카드 한 장 (등급 띠·전설 빛줄기·대박/아깝다) */
	void DrawScoopCard(int32 Index, float X, float Y, float Since);
	void UpdateScoop(float DeltaSeconds);
	/** 재료 Index 를 뜨기 시작하는 때 / 국자에서 멈추는 때 / 카드에 떨어지는 때 (연출 시작부터, 국자 하나가 차례로) */
	float ScoopStartTime(int32 Index) const;
	float ScoopLockTime(int32 Index) const;
	float ScoopLandTime(int32 Index) const;
	/** 재료 Index 가 국자에서 도는 시간 */
	float ScoopSpinDuration(int32 Index) const;
	/** 김 색: 등급이 무지개면 돈다 */
	FLinearColor ScoopSteamColor(int32 Grade) const;
	/** 양념 하나를 냄비에 (카드 고르기) + 배너 */
	void PickSeasoning(int32 Choice);
	/** 솥 칸 아래: 이번 판 넣은 양념 그림들 */
	void DrawSeasonings(float X, float CenterY, float W);
	void DrawSeasoningTooltip();
	void DrawCutscene();
	/** 장 제목 카드: 전장을 어둡게 하고 가운데 제목 + 아래 한 줄이 서서히 나타난다 */
	void DrawChapterCard(const FYJJCutLine& Line, float Time);
	void UpdateCutsceneCamera(float Dt);
	void DrawOptions();
	void HandleOption(int32 Index);
	static float* OptionVolume(int32 Row);
	void DrawBanners();
	void UpdateBanners(float Dt);
	/** 알림을 줄에 세운다. 한 번에 한 장씩 뜬다 (Banners[0]) */
	void AddBanner(const FString& Text, EYJJNotice Kind = EYJJNotice::Normal, FName Sound = SoundBanner);
	/** 맨 앞 알림이 지금 떠도 되나: 대사 중에는 즉답만, 국자 뜨기 중에는 아무것도 */
	bool CanShowBanner() const;
	/** 금화가 모자라 못 지을 때 배너로 알린다 (Gold >= Cost 면 안 띄움, 연타는 GoldShortGap 초에 한 번) */
	void WarnGoldShort(int32 Gold, int32 Cost);
	/** 버튼 동작 (누른 뒤 ClickActDelay 만큼 늦게) */
	void ActivateButton(EButton Kind, int32 Index);
	/** 늦춘 버튼 동작을 때가 되면 실행 */
	void RunPendingClick();
	void Shake();
	float PerkRadius(EYJJPerkKind Kind) const;
	FVector2f WorldToVirtual(const FVector2f& World) const;

	// 조작
	void ClickWorld();
	int32 PlotAt(const FVector2f& World) const;

	static FString FormatCount(double Value);
	/** 1~6 키 → 병영 번호 */
	static int32 BuildingIndexForKey(const FKey& Key);
	/** F1·F2·F3 → 주문 번호 */
	static int32 SpellIndexForKey(const FKey& Key);

	UPROPERTY() TObjectPtr<UTexture2D> UnitTexture;
	UPROPERTY() TObjectPtr<UTexture2D> SmoothUnitTexture;
	/** 메뉴에서 도트 그림을 크게 그릴 때 쓰는 점 샘플링 창 */
	FYJJPointTextures PointTextures;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> BigUnitTextures;
	UPROPERTY() TObjectPtr<UTexture2D> FxTexture;
	UPROPERTY() TObjectPtr<UTexture2D> BuildingTexture;
	/** 진지 막사 그림자·밑동 어둡게 (BuildingShadows.png, Tools/Art/make_building_shadows.py) */
	UPROPERTY() TObjectPtr<UTexture2D> BuildingShadowTexture;
	/** 적 진지 그림자·밑동 어둡게 (CampShadows.png, Tools/Art/make_building_shadows.py) */
	UPROPERTY() TObjectPtr<UTexture2D> CampShadowTexture;
	UPROPERTY() TObjectPtr<UTexture2D> UiTexture;
	/** 국밥집 화면 부품 (Shop.png) 과 영웅 포스터 (HeroPoster.png), Tools/Art/shop_ui.py */
	UPROPERTY() TObjectPtr<UTexture2D> ShopTexture;
	UPROPERTY() TObjectPtr<UTexture2D> PosterTexture;
	/** 국밥집 화면을 그리는 중: 글자에 테두리가 없고 판은 납작한 먹 (아직 안 바꾼 창은 예전 나무 틀) */
	bool bShopStyle = false;
	/** 길목 지형 그림 (Props.png) */
	UPROPERTY() TObjectPtr<UTexture2D> PropTexture;
	UPROPERTY() TObjectPtr<UTexture2D> GroundTexture;
	/** 스테이지별 바닥 (파일 이름 → 텍스처) */
	UPROPERTY() TMap<FString, TObjectPtr<UTexture2D>> GroundTextures;
	UPROPERTY() TObjectPtr<UTexture2D> SpotTexture;
	/** 우리 성 (성함·금 감·무너짐 칸) */
	UPROPERTY() TObjectPtr<UTexture2D> CastleTexture;
	/** 바닥을 구운 스테이지 (바뀌면 다시 굽는다) */
	int32 GroundStage = INDEX_NONE;
	/** 결과 창이 뜬 지 (실제 시간, 별 연출) */
	float ResultAge = 0.f;
	int32 StarsSounded = 0;
	/** 국자 뜨기 연출: 카드 제안 번호, 시작부터 실제 시간, 국자마다 아깝다·딸깍 수·멈춤 소리 */
	int32 ScoopSerial = INDEX_NONE;
	float ScoopAge = 0.f;
	TArray<bool> ScoopNearMiss;
	/** 국자마다 리치(크게 느려지며 애태움), 리치가 맞았나 (끓어 넘침) */
	TArray<bool> ScoopReach;
	TArray<bool> ScoopHit;
	/** 이번 판에 국자를 뜬 수 (많이 뜨면 빨리) */
	int32 ScoopsThisBattle = 0;
	/** 소품마다 마지막으로 누른 때 (AnimClock) 와 연달아 누른 수 (DecorPlace 번호) */
	TArray<float> DecorPokedAt;
	TArray<int32> DecorPokes;
	TArray<int32> ScoopTicks;
	TArray<bool> ScoopLocked;
	/** 글꼴을 만든 언어 (바뀌면 다시 만든다) */
	FString GameFontLanguage;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> GroundTarget;
	UPROPERTY() TObjectPtr<UFont> BaseFont;

	FYJJAtlas UnitAtlas;
	/** 매끈한 작은 유닛 (SmoothUnits.png, Units.csv SmoothRow 줄). Units.png 와 같은 배치로 그린다 */
	FYJJAtlas SmoothAtlas;
	/** 방금 누른 버튼 자리 (가상 좌표)와 누른 시각 (AnimClock, 음수 = 없음) */
	FBox2f ClickFlashRect = FBox2f(ForceInit);
	float ClickFlashStart = -1.f;
	/** 번쩍임 뒤 실행할 버튼 (EButton, INDEX_NONE = 없음)과 그 칸·시각 */
	int32 PendingClickKind = INDEX_NONE;
	int32 PendingClickIndex = INDEX_NONE;
	float PendingClickAt = -1.f;
	/** 마지막 입력이 패드면 true (마우스를 움직이거나 누르면 false) */
	bool bPadInput = false;
	/** 금화 부족 배너를 마지막으로 띄운 시각 (AnimClock, 음수 = 없음) */
	float GoldShortAt = -1.f;
	/** 큰 유닛마다 한 장 (Units.csv BigRow 번호, Big_이름.png). 이번 판에 나오는 것만 올라가 있다 (나머지는 Texture 가 비어 있다) */
	TArray<FYJJAtlas> BigAtlases;
	/** 백그라운드로 푸는 중인 큰 유닛 그림 (BigRow, 푼 결과) */
	TArray<TPair<int32, TFuture<FYJJDecodedArt>>> PendingBigArt;
	/** 유닛 그림이 있는 아틀라스와 줄 (큰 유닛은 BigUnits.png) */
	const FYJJAtlas* BigAtlasFor(const FYJJUnitDef& Def) const { return BigAtlases.IsValidIndex(Def.BigRow) && BigAtlases[Def.BigRow].Texture && BigAtlases[Def.BigRow].Texture->GetResource() ? &BigAtlases[Def.BigRow] : nullptr; }
	/** 큰 유닛 그림을 다 읽었나 (일꾼 스레드에서도 부른다: GetResource 는 게임 스레드에서만 부를 수 있어 텍스처만 본다. MakeTexture 가 바로 리소스를 만든다) */
	bool HasBigArt(const FYJJUnitDef& Def) const { return BigAtlases.IsValidIndex(Def.BigRow) && BigAtlases[Def.BigRow].Texture; }
	const FYJJAtlas* SmoothAtlasFor(const FYJJUnitDef& Def) const { return Def.HasSmoothRow() && SmoothAtlas.Texture && SmoothAtlas.Texture->GetResource() ? &SmoothAtlas : nullptr; }
	const FYJJAtlas& AtlasFor(const FYJJUnitDef& Def) const { const FYJJAtlas* Big = BigAtlasFor(Def); const FYJJAtlas* Smooth = SmoothAtlasFor(Def); return Big ? *Big : (Smooth ? *Smooth : UnitAtlas); }
	/** 큰 유닛 그림은 한 장에 한 유닛이라 줄 0 */
	int32 RowFor(const FYJJUnitDef& Def) const { return BigAtlasFor(Def) ? 0 : (SmoothAtlasFor(Def) ? Def.SmoothRow : Def.AtlasRow); }
	/** 부드럽게 보간해 그리는 그림 (매끈한 작은 유닛, 도트 없는 큰 유닛) */
	bool IsSmoothDrawn(const FYJJUnitDef& Def) const { return SmoothAtlasFor(Def) || (BigAtlasFor(Def) && Def.IsSmoothArt()); }
	/** 그림 칸에서 발 세로 위치 (유닛별, 없으면 FootAnchor) */
	float FootYFor(const FYJJUnitDef& Def) const { return Def.FootY > 0.f ? Def.FootY : UI().FootAnchor; }
	/** 큰 유닛만 따로 그리는 목록 (작은 유닛 배치에 섞지 못한 것: 진지·드문 큰 그림) */
	TArray<int32> BigSorted;
	/** 이번 프레임 화면 안 큰 유닛 수 (BigRow 마다, 진지 빼고) */
	TArray<int32> BigRowCount;
	/** BigRow → 작은 유닛 배치에 섞는 큰 그림 번호 (BatchedBig), 아니면 INDEX_NONE */
	TArray<int32> BigRowSlot;
	/** 작은 유닛 배치에 같이 묶는 큰 그림 (셰이더 BigTexture0~3) */
	TArray<const FTexture*, TFixedAllocator<FYJJSpriteInstance::MaxBigSlots>> BatchedBig;
	/** 이번 프레임 화면 안 적 진지 (건물 모양 그림자) */
	TArray<int32> CampSlots;
	/** 이번 프레임 성벽 조각 (밑동 Y 순서) */
	TArray<FYJJWallPiece> WallPieces;
	/** 이번 프레임 불바다 불꽃 */
	TArray<FYJJFlame> Flames;
	/** 유닛 사이에 끼워 그릴 것: (Sorted 번호, 큰 유닛이면 그 번호 / 성벽 조각이면 조각 번호 - 조각 수 / 불꽃이면 Sorted 개수 + 불꽃 번호) */
	TArray<TPair<int32, int32>> DrawEvents;
	FYJJAtlas FxAtlas;
	FYJJAtlas BuildingAtlas;
	FYJJAtlas UiAtlas;
	TSharedPtr<const FCompositeFont> GameFont;

	TArray<FYJJDying> Dying;
	TArray<FYJJScorch> Scorches;
	TArray<FYJJStamp> Stamps;
	bool bGroundReady = false;
	FRandomStream Random;

	// 카메라
	FVector2f CamCenter = FVector2f::ZeroVector;
	float Zoom = 1.f;
	/** 이번 프레임 전장 그림을 점 샘플링·정수 px 로 그리는지 (도트가 1px 이상일 때) */
	bool bPixelSnap = false;
	FVector2f PanInput = FVector2f::ZeroVector;
	bool bDragging = false;
	/** 왼쪽 버튼이 전장에서 눌려 있다 / 그사이 끌어서 화면을 옮겼다 */
	bool bLeftDown = false;
	bool bLeftDragged = false;
	FVector2f DragLast = FVector2f::ZeroVector;
	FVector2f DragStart = FVector2f::ZeroVector;

	// 화면
	FVector2f ScreenSize = FVector2f(1.f, 1.f);
	float ViewScale = 1.f;
	/** 가상 화면 너비 (높이 1080 기준, 화면 비율대로) */
	float VirtualW = 1920.f;
	FVector2f ViewOffset = FVector2f::ZeroVector;
	TArray<FYJJButton> Buttons;

	// 상태
	int32 SelectedBuilding = 0;
	/** 즉시 구매 팝업이 열린 병영 (INDEX_NONE이면 닫힘) */
	int32 BuyPopupFor = INDEX_NONE;
	/** 링 메뉴가 열린 건설 칸 (지은 막사를 누르면 업그레이드·판매 버튼) */
	int32 RingPlot = INDEX_NONE;
	float BuyPopupY = 0.f;
	bool bTreeOpen = false;
	bool bOptionsOpen = false;
	/** 조준 중인 주문 (EYJJSpell 번호, 없으면 INDEX_NONE) */
	int32 AimingSpell = INDEX_NONE;
	bool bShowDebug = false;   // F4: 성능 표시
	// 말풍선 대화
	TArray<int32> TalkQueue;
	TArray<uint8> TalkUsed;
	FYJJTalkPlay TalkNow;
	int32 HoverPlot = INDEX_NONE;
	/** 월드맵에서 열린 창 */
	EYJJMapPanel MapPanel = EYJJMapPanel::None;
	/** 전체 화면 창에서 보고 있는 칸 (영웅·주문 번호) */
	int32 BookView = 0;
	FYJJBookLayout Book;
	/** 전장에서 고른 유닛: 종류와 마지막 자리 (슬롯은 재배치로 바뀌니 자리로 다시 찾는다), 없으면 영웅 */
	int32 PickedType = INDEX_NONE;
	FVector2f PickedPos = FVector2f::ZeroVector;
	/** 아래 유닛 정보: 유닛을 누르면 열리고 빈 곳을 누르면 닫힌다 */
	bool bUnitInfoOpen = false;
	/** 다음 웨이브 버튼을 누르고 있다 (짧게 떼면 부르고, 꾹 누르면 정보만) */
	bool bWaveCallHeld = false;
	float WaveCallPressTime = 0.f;
	static constexpr int32 MapPanelCount = static_cast<int32>(EYJJMapPanel::None);   // 영웅·주문·특성·병영·도감·랭킹
	/** 월드맵 아래 버튼 글자 (EYJJMapPanel 순서) */
	inline static const TCHAR* const MapPanelKeys[MapPanelCount] = { TEXT("Map.Heroes"), TEXT("Map.Spells"), TEXT("Map.Perks"), TEXT("Map.Barracks"), TEXT("Map.Dex"), TEXT("Map.Ranking") };
	/** 랭킹 창 기록 칸: 순위·점수·처치·별·곰탕·영웅·시간·날짜 */
	enum ERankColumn : int32 { RankColPlace, RankColScore, RankColKills, RankColStars, RankColHeat, RankColHero, RankColTime, RankColDate, RankColumnCount };
	/** 칸 너비 비율 */
	static constexpr float RankColumns[RankColumnCount] = { 0.08f, 0.2f, 0.14f, 0.16f, 0.1f, 0.1f, 0.1f, 0.12f };
	inline static const TCHAR* const RankHeadKeys[RankColumnCount] = { TEXT("Rank.ColPlace"), TEXT("Rank.ColScore"), TEXT("Rank.ColKills"), TEXT("Rank.ColStars"), TEXT("Rank.ColHeat"), TEXT("Rank.ColHero"), TEXT("Rank.ColTime"), TEXT("Rank.ColDate") };
	static constexpr int32 SecondsPerMinute = 60;
	/** 성문 하나의 탑 수 (위·아래) */
	/** Castle.png 칸: 성함, 금 감, 무너짐 */
	enum ECastleArt : int32 { CastleWhole, CastleHurt, CastleRuin, NumCastleArt };
	/** 길 이름 번역 키 (YJJLane 순서) */
	inline static const TCHAR* LaneKeys[] = { TEXT("Lane.Top"), TEXT("Lane.Mid"), TEXT("Lane.Bot") };
	int32 HoverPerk = INDEX_NONE;
	int32 ForcedHoverPerk = INDEX_NONE;
	/** 마지막에 누른 별 (손이 별 위에 없으면 차림표에 이 별) */
	int32 TreePick = 0;
	float FrameMs = 0.f;
	float UnitDrawMs = 0.f;
	double HudDrawSeconds = 0.0;
	/** 숨쉬기 그림 시계 (실제 시간) */
	float AnimClock = 0.f;

	// 물량 연출
	TArray<FYJJBanner> Banners;
	float NextMilestone = 0.f;
	/** 연속 처치가 이 수를 넘으면 학살 배너 (넘을 때마다 다음 단계로) */
	int32 NextMassacre = 0;
	/** 학살 배너 단계: MassacreFirst 다음은 이 수 x 10^n (100·200·300·500·1000…) */
	inline static constexpr int32 MassacreMantissas[] = { 1, 2, 3, 5 };
	static constexpr int32 MassacreBase = 10;
	/** After 보다 큰 다음 학살 단계 */
	static int32 NextMassacreStep(int32 After);
	bool bBossSeen = false;
	/** 지난 프레임에 Fever 였나 (막 끓어 넘칠 때 배너 한 번) */
	bool bFeverSeen = false;
	/** 끓기 판 거품이 퍼지는 자리 (번호마다 황금비로 흩는다) */
	/** 끓기 판 효과 글 한 줄에 넣는 효과 수 */
	TArray<FYJJCoinPop> CoinPops;
	float CoinBudget = 0.f;
	int32 ComboCount = 0;
	float ComboTimer = 0.f;
	// 솥 숫자
	TArray<FYJJPotPop> PotPops;
	float LastPotBones = 0.f;
	float PotPending = 0.f;
	float PotPopTimer = 0.f;
	float PotNumberPop = 0.f;
	float ShakeLeft = 0.f;
	/** 지금 흔들림의 세기 배율 */
	float ShakeScale = 1.f;
	FVector2f ShakeOffset = FVector2f::ZeroVector;

	// 그리기용 임시 배열 (매 프레임 다시 쓴다)
	TArray<int32> Visible;
	TArray<int32> Sorted;
	TArray<int32> BucketStart;


	static constexpr float VirtualHeight = 1080.f;
	static constexpr float Half = 0.5f;
	static constexpr float Quarter = 0.25f;
	static constexpr int32 ResultStarSparks = 8;      // 별이 박힐 때 튀는 작은 별 수
	static constexpr float ResultStarSparkSize = 0.28f;   // 작은 별 크기 (별 크기 배율)
	static constexpr float FullTurn = 2.f * UE_PI;
	/** 해바라기 씨 배치: 이만큼씩 돌리며 놓으면 원 안에 고르게 퍼진다 (라디안) */
	static constexpr float GoldenTurn = 2.3999632f;
	static constexpr float RightAngle = 90.f;
	static constexpr float Percent = 100.f;
	static constexpr double MsPerSecond = 1000.0;
	static constexpr double MegaBytes = 1024.0 * 1024.0;
	static constexpr int32 NineSlice = 3;
	static constexpr int32 QuadVertices = 4;
	static constexpr int32 QuadTriangles = 2;
	static constexpr int32 TriVertices = 3;
	/** 사각형 네 모서리(왼위·오른위·왼아래·오른아래)를 삼각형 둘로 */
	static constexpr int32 QuadTriOrder[QuadTriangles][TriVertices] = { { 0, 1, 2 }, { 1, 3, 2 } };
	static constexpr int32 SpriteChunk = 1024;
	static constexpr int32 BakeSmoothPass = 2;     // 피 → 시체 → 매끈한 시체 → 큰 유닛마다 큰 시체
	static constexpr int32 BakeFirstBigPass = 3;
	static constexpr int32 DyingSmoothPass = 1;    // 날아가는 몸: 작은 → 매끈한 → 큰 유닛마다
	static constexpr int32 DyingFirstBigPass = 2;
	static constexpr float Twice = 2.f;        // 양쪽 여백, 반지름 → 지름
	static constexpr float Triple = 3.f;       // 위·가운데·아래 여백
	static constexpr float Quadruple = 4.f;    // 양쪽 두 겹 여백
	static constexpr int32 Alternate = 2;      // 하나 걸러 (줄무늬·안팎 고리·좌우 뒤집기)
	static constexpr int32 SmallBatch = 2;     // 사각형 몇 장뿐인 배치를 미리 잡는 수
	static constexpr int32 ShadowsPerUnit = 2; // 넓은 그림자 + 발밑 접지 그림자
	static constexpr int32 ScoopRayTurns = 2;  // 국자 빛줄기: 직각으로 겹친 두 장
	static constexpr float ParabolaPeak = 4.f; // 4t(1-t): t = 0.5 에서 1이 되는 포물선
	static constexpr float DamagePopSpeed = 3.f;   // 피해 숫자 부풂이 사라지는 빠르기 (수명의 1/이 값 안에)
	static constexpr int32 SideCardColumns = 2;    // 왼쪽 패널 병영 카드 열 수
	static constexpr int32 TipExtraLines = 2;      // 특성 말풍선: 본문 말고 제목·상태 줄
	/** 결과 창 버튼 (다음 스테이지가 없으면 마지막 하나를 뺀다) */
	static constexpr EButton ResultButtonKinds[] = { EButton::ResultMap, EButton::Restart, EButton::NextStage };
	inline static const TCHAR* const ResultButtonKeys[] = { TEXT("UI.WorldMap"), TEXT("UI.Restart"), TEXT("UI.NextStage") };
	static constexpr int32 NumResultButtons = UE_ARRAY_COUNT(ResultButtonKinds);
	/** 숫자 키 1~6 → 병영 칸 */
	inline static const FKey* const BuildingKeys[] = { &EKeys::One, &EKeys::Two, &EKeys::Three, &EKeys::Four, &EKeys::Five, &EKeys::Six };
	static constexpr int32 NumBuildingKeys = UE_ARRAY_COUNT(BuildingKeys);
	/** 전선 표시를 그리는 편 */
	static constexpr EYJJTeam FrontTeams[] = { EYJJTeam::Player, EYJJTeam::Enemy };
	/** 옵션 볼륨 줄 (VolumeKeys 순서) */
	enum EVolumeRow : int32 { VolumeMusic, VolumeSfx, VolumeVoice, VolumeShake };
	/** 말이 아닌 기호 (언어와 상관없다) */
	static constexpr const TCHAR* BackGlyph = TEXT("<");
	/** 출전 체크 표시 꺾은선 (칸 안 비율). 글꼴에 ✔ 가 없어 선으로 그린다 */
	static constexpr float CheckMarkPoints[][2] = { { 0.12f, 0.55f }, { 0.4f, 0.82f }, { 0.88f, 0.18f } };
	static constexpr const TCHAR* AddGlyph = TEXT("+");
	static constexpr const TCHAR* UnknownGlyph = TEXT("?");
	static constexpr const TCHAR* ListSeparator = TEXT(" / ");
	inline static const FName SoundClick = TEXT("Click");
	inline static const FName SoundStar = TEXT("Star");
	inline static const FName SoundScoopTick = TEXT("ScoopTick");
	inline static const FName SoundScoopMiss = TEXT("ScoopMiss");
	inline static const FName SoundScoopDrum = TEXT("ScoopDrum");
	inline static const FName SoundScoopHeart = TEXT("ScoopHeart");
	inline static const FName SoundScoopBoil = TEXT("ScoopBoil");
	/** 국자 뜨기: 재료 가짜 순서를 섞는 소수 */
	static constexpr int32 ScoopHashStep = 7919;
	static constexpr int32 ScoopHashSlot = 104729;
	static constexpr int32 ScoopHashSerial = 31;

	// 옵션 버튼 번호
	static constexpr int32 NumVolumeRows = 4;   // 배경음·효과음·보이스·카메라 진동 (막대 줄)
	static constexpr int32 OptionsExtraRows = 2;   // 언어, 해상도
	static constexpr int32 OptionVolumeDown = 0;
	static constexpr int32 OptionVolumeUp = 10;
	static constexpr int32 OptionLanguage = 20;
	static constexpr int32 OptionResolutionPrev = 30;
	static constexpr int32 OptionResolutionNext = 31;
	static constexpr int32 OptionClose = 40;
	static constexpr int32 OptionGiveUp = 41;
	static constexpr int32 NumLanguages = 2;
	/** 연출 하나가 그리는 사각형 수 어림 (대지 가르기 줄·불꽃이 여러 개) */
	static constexpr int32 EffectQuadsGuess = 12;
	/** 길목 하나를 채우는 바위 줄 수 어림 (배치 예약용) */
	static constexpr int32 BlockerRowsGuess = 16;
	/** 길목 바위 자리 (x, y, 크기, 종류 + 뒤집기). 프레임마다 다시 채운다 */
	TArray<FVector4f> RockSpots;
	/** 불꽃 각도를 자리로 정하는 씨앗 */
	static constexpr float SparkAngleSeed = 0.0137f;
	// 냄비 거품·김·뚜껑 모양 (자리를 번호로 흩는 씨앗과 퍼지는 비율)
	static constexpr float PotBubbleSeedX = 2.1f;
	static constexpr float PotBubbleSeedY = 1.7f;
	static constexpr float PotBubbleSpreadX = 0.35f;
	static constexpr float PotBubbleSpreadY = 0.25f;
	static constexpr float PotBubbleTempo = 0.25f;
	static constexpr float PotSteamSpread = 0.25f;
	static constexpr float PotLidAjarTilt = 0.6f;
	static constexpr float PotLidAjarX = -0.32f;
	static constexpr float PotLidAjarY = 0.14f;
	/** 잠긴 지역 구름을 몇 겹 (겹칠수록 짙다) */
	static constexpr int32 RegionCloudLayers = 3;
	static constexpr int32 BuyCountKeys[] = { 0, 1, 2 };   // 팝업 버튼 3개 (마리 수는 UILayout BuyCountA·B·C)
	inline static const TCHAR* const LanguageCodes[NumLanguages] = { TEXT("ko"), TEXT("en") };
	inline static const TCHAR* const VolumeKeys[NumVolumeRows] = { TEXT("Option.Music"), TEXT("Option.Sfx"), TEXT("Option.Voice"), TEXT("Option.Shake") };
	inline static const FName SoundBanner = TEXT("Banner");
	inline static const FName SoundSelect = TEXT("Select");
	inline static const FName SoundDenied = TEXT("Denied");
	static constexpr const TCHAR* BaseFontPath = TEXT("/Engine/EngineFonts/Roboto.Roboto");
	static constexpr const TCHAR* FontFolder = TEXT("YJJWave/Fonts");
	static constexpr const TCHAR* KoreanFontFile = TEXT("DoHyeon-Regular.ttf");
	static constexpr const TCHAR* FontFileKey = TEXT("Font.File");
	static constexpr int32 HangulFirst = 0x1100;
	static constexpr int32 HangulLast = 0xD7A3;
	static constexpr const TCHAR* DefaultGroundFile = TEXT("Ground.png");
	static constexpr const TCHAR* OuterGroundSuffix = TEXT("_Outer");
	// 터치
	FVector2f TouchPos = FVector2f::ZeroVector;
	bool bTouchPointer = false;
	float PinchStartZoom = 1.f;
	FVector2f PinchLastMid = FVector2f::ZeroVector;
	/** 늘 쓰는 밉 그림 (LoadArt) */
	enum EMipArt : int32 { MipUnits, MipFx, MipBuildings, MipUi, MipProps, MipSmoothUnits, MipBuildingShadows, MipCampShadows, MipShop, MipPoster, MipSpots, MipCastle, NumMipArt };
	inline static const TCHAR* const MipArtFiles[NumMipArt] = { TEXT("Units.png"), TEXT("Fx.png"), TEXT("Buildings.png"), TEXT("UI.png"), TEXT("Props.png"), TEXT("SmoothUnits.png"), TEXT("BuildingShadows.png"), TEXT("CampShadows.png"), TEXT("Shop.png"), TEXT("HeroPoster.png"), TEXT("MapSpots.png"), TEXT("Castle.png") };
	static constexpr const TCHAR* GameFontFace = TEXT("Regular");
	/** 스크린샷·확인용: "X Y 확대" 를 넣으면 카메라를 그 자리에 고정한다 (비우면 평소대로). 예: yjj.ShotCam "520 650 1.6" */
	static TAutoConsoleVariable<FString> ShotCamVar;
	/** 첫 화면에서 맞서는 무리: 왼쪽 졸병 떼, 오른쪽 짐승 떼 */
	static constexpr int32 SignUnitKinds = 3;
	inline static const FName SignUnits[Alternate][SignUnitKinds] = { { TEXT("Grunt"), TEXT("Grunt"), TEXT("Archer") }, { TEXT("Boar"), TEXT("Boar"), TEXT("Squirrel") } };
	static constexpr int32 SignCrowdSeed = 4;
	/** 첫 화면 무리의 자리 (X·Y = 0~1 자리, Z = 번호), 발 높이 차례 */
	TArray<FVector3f> SignCrowdSpots;
	/** 화면 배치를 그린 기준 너비 (16:9) */
	static constexpr float DesignWidth = 1920.f;
	/** 지도 길 하나를 나누는 토막 수와 끊긴 줄의 토막 길이 */
	static constexpr int32 RouteSteps = 48;
	static constexpr int32 RouteDash = 3;
	enum EShotCamField : int32 { ShotCamX, ShotCamY, ShotCamZoom, ShotCamFields };
	/** 큰 유닛 그림 파일: 앞 + 유닛 Id + 뒤 */
	static constexpr const TCHAR* BigArtPrefix = TEXT("Big_");
	static constexpr const TCHAR* BigArtSuffix = TEXT(".png");
};
