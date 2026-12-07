// 전장 그리기: 바닥 → 진지·성벽 → 그림자 → 유닛 → 날아가는 시체 → 투사체 → 연출
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/PlayerController.h"
#include "Sim/YJJBattle.h"
#include "UI/YJJUIStyle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWaveGameMode.h"
#include "Algo/BinarySearch.h"
#include "Async/ParallelFor.h"
#include "Render/YJJSpriteRenderItem.h"

void AYJJWaveHUD::DrawWorld()
{
	FCanvasTileItem Back(FVector2D::ZeroVector, FVector2D(ScreenSize.X, ScreenSize.Y), YJJUI::Field);
	Back.BlendMode = SE_BLEND_Opaque;
	Canvas->DrawItem(Back);

	HoverPlot = (!bTreeOpen && !IsMouseOverUI()) ? PlotAt(ScreenToWorld(MouseScreen())) : INDEX_NONE;

	DrawGround();
	DrawCamp();
	DrawWall();
	DrawBlockers();
	DrawFrontLines();
	DrawUnits();
	DrawWallBar();
	DrawDying();
	DrawProjectiles();
	DrawEffects();
	DrawSpellAim();
	DrawUnitBars();
}

void AYJJWaveHUD::DrawFrontLines()
{
	const FYJJBattle* Current = Battle();
	if (Current->bGameOver)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJHordeView& Horde = View();
	const EYJJTeam Teams[] = { EYJJTeam::Player, EYJJTeam::Enemy };
	for (const EYJJTeam Team : Teams)
	{
		const float FrontX = Horde.Front[static_cast<int32>(Team)];
		if (FrontX < 0.f || Horde.Num(Team) == 0)
		{
			continue;
		}
		// 전선 띠는 그리지 않고, 아군 앞줄 위에 금화·영혼 보너스 글자만
		const bool bMine = Team == EYJJTeam::Player;
		const FVector2f Top = WorldToVirtual(FVector2f(FrontX, 0.f));
		if (bMine && Current->FrontBonus > 1.f)
		{
			DrawLabel(YJJLoc::Format(TEXT("UI.FrontBonus"), { FMath::RoundToInt((Current->FrontBonus - 1.f) * Percent) }), Top.X, FMath::Max(Top.Y, 0.f) + L.FrontLabelY, L.SmallText, YJJUI::Good, Half);
		}
	}
}

void AYJJWaveHUD::DrawBlockers()
{
	// 길목 지형: 타원 안에 바위·덤불 조각(Props.png 칸들)을 자리·크기·종류·뒤집기를 무작위로 흩뿌린다 (길목마다 씨앗 고정).
	// 위에서 아래 순서로 그려 아래 바위가 위 바위를 덮는다
	const FYJJBattle* Current = Battle();
	if (!PropTexture || Current->StageDef().Blockers.Num() == 0)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const int32 Cols = FMath::Max(L.RockCols, 1);
	const int32 Rows = FMath::Max(L.RockRows, 1);
	const int32 Pieces = FMath::Clamp(L.RockPieces, 1, Cols * Rows);
	const FVector2f CellUV(1.f / Cols, 1.f / Rows);
	RockSpots.Reset();
	for (int32 Index = 0; Index < Current->StageDef().Blockers.Num(); ++Index)
	{
		const FVector4f& Share = Current->StageDef().Blockers[Index];
		FRandomStream Rand(L.RockSeed + Index * L.RockSeedStep);
		const FVector2f Center(Share.X * Current->FieldWidth, Share.Y * Current->FieldHeight);
		const FVector2f Radius(Share.Z * Current->FieldWidth, Share.W * Current->FieldHeight);
		const float Piece = Radius.X * 2.f * L.RockPieceSize;
		const float Step = Piece / FMath::Max(L.RockAspect, 1.f) * L.RockRowOverlap;
		// 전장 위·아래 끝에 닿은 길목은 둘레 배경 끝까지 이어 쌓는다
		const float Top = Center.Y - Radius.Y <= 0.f ? -L.ViewMarginY : Center.Y - Radius.Y;
		const float Bottom = Center.Y + Radius.Y >= Current->FieldHeight ? Current->FieldHeight + L.ViewMarginY : Center.Y + Radius.Y;
		const int32 Lines = FMath::Max(1, FMath::CeilToInt((Bottom - Top) / FMath::Max(Step, 1.f)));
		for (int32 Line = 0; Line < Lines; ++Line)
		{
			const float Y = Top + (Line + Half + Rand.FRandRange(-L.RockJitterY, L.RockJitterY)) * (Bottom - Top) / Lines;
			const float InsideY = FMath::Clamp(Y, 0.f, Current->FieldHeight);
			const float Across = FMath::Sqrt(FMath::Max(1.f - FMath::Square((InsideY - Center.Y) / FMath::Max(Radius.Y, 1.f)), 0.f));
			const float W = FMath::Max(Radius.X * 2.f * L.RockWidthPad * Across, Piece * L.RockSizeMin);
			const int32 Count = FMath::Max(1, FMath::RoundToInt(W / Piece));
			for (int32 K = 0; K < Count; ++K)
			{
				const float X = Center.X - W * Half + (K + Half) * W / Count + Rand.FRandRange(-L.RockJitter, L.RockJitter) * Piece;
				const float Size = FMath::Max(W / Count, Piece * L.RockSizeMin) * Rand.FRandRange(L.RockSizeMin, L.RockSizeMax);
				const int32 Kind = Rand.RandHelper(Pieces);
				const bool bFlip = Rand.FRand() < Half;
				RockSpots.Add(FVector4f(X, Y, Size, Kind + (bFlip ? Pieces : 0)));
			}
		}
	}
	RockSpots.Sort([](const FVector4f& A, const FVector4f& B) { return A.Y < B.Y; });
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, PropTexture, RockSpots.Num());
	for (const FVector4f& Spot : RockSpots)
	{
		const int32 Code = FMath::RoundToInt(Spot.W);
		const int32 Kind = Code % Pieces;
		const FVector2f Feet = WorldToScreen(FVector2f(Spot.X, Spot.Y));
		const FVector2f Size = FVector2f(Spot.Z, Spot.Z / FMath::Max(L.RockAspect, 1.f)) * Zoom;
		AddQuad(Batch, Feet - FVector2f(Size.X * Half, Size.Y), Size, FVector2f((Kind % Cols) * CellUV.X, (Kind / Cols) * CellUV.Y), CellUV, FLinearColor::White, Code >= Pieces);
	}
}

void AYJJWaveHUD::DrawWall()
{
	// 진지 오른쪽 끝을 따라 돌 성벽을 세로로 잇고, 가운데는 열린 성문 (아군이 지나 나간다)
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	if (!BuildingAtlas.Texture)
	{
		return;
	}
	const float Gate = YJJData::Tune().GateHalf;
	const float GateY = Current->FieldHeight * Half;
	const float Seg = L.WallSegment;
	// 멀리 볼 때 보이는 위아래 둘레 배경 끝까지 성벽을 잇는다 (성문 가운데에 칸을 맞춰서)
	const float FirstY = GateY - FMath::CeilToFloat((GateY + L.ViewMarginY) / Seg) * Seg;
	const int32 Count = FMath::CeilToInt((Current->FieldHeight + L.ViewMarginY * 2.f) / Seg) + 2;
	// 성벽 그림자: 성벽 밑동을 따라 끊김 없는 띠 (오른쪽 아래로 조금 비껴 땅에 드리운다). 성문 자리도 탑 그림자가 이어진다
	if (FxAtlas.Texture)
	{
		const FYJJQuadBatch Shadows = BeginBatch(Canvas->Canvas, FxAtlas.Texture, Count + 2);
		const FVector2f Size = FVector2f(L.WallDrawSize * L.WallShadowW, Seg * L.WallShadowH) * Zoom;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2f Feet = WorldToScreen(FVector2f(Current->CampEdgeX + L.WallDrawSize * L.WallShadowShift, FirstY + Index * Seg));
			AddQuad(Shadows, Feet - Size * Half, Size, FxAtlas.UV(FMath::RoundToInt(L.FxShadow)), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, L.WallShadowAlpha), false);
		}
		// 성문 탑 밑동 접지 그림자 (탑이 땅에 박혀 보이게)
		for (const float Side : { -1.f, 1.f })
		{
			const FVector2f Feet = WorldToScreen(FVector2f(Current->CampEdgeX, GateY + Side * Gate));
			const float SW = L.GateTowerSize * Zoom * L.BuildingShadowWidth * L.BuildingContactScale;
			const FVector2f Contact(SW, SW * L.BuildingShadowHeight);
			AddQuad(Shadows, Feet - Contact * Half, Contact, FxAtlas.UV(FMath::RoundToInt(L.FxShadow)), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, L.BuildingContactAlpha), false);
		}
	}
	// 성벽 조각·성문 탑은 유닛과 앞뒤를 맞춰 그린다 (DrawUnits): 성문 뒤쪽을 걷는 병사가 탑에 가려져 성벽을 뚫고 가 보이지 않게
	// 성벽은 세로로 길게 이어진 한 덩어리: 위에서 내려다본 성벽 윗길(양쪽 성가퀴) 칸을 이어 붙이고, 끝에만 마구리를 단다.
	// 윗길은 성벽 높이(정면 높이)만큼 위로 떠 보인다. 앞뒤 정렬 높이 = 그 칸의 밑동(땅) = 칸 아래 + 정면 높이
	WallPieces.Reset();
	const float T = L.WallDrawSize;
	const float Lift = T * L.WallStripFaceH;
	const int32 MidCol = FMath::RoundToInt(L.WallStripMidCol);
	const float TopLimit = -L.ViewMarginY - T;
	const float BottomLimit = Current->FieldHeight + L.ViewMarginY + T;
	// 위쪽 성벽: 위 성문 탑에서 끝난다 (정면 마구리는 탑 뒤에 숨는다)
	const float UpperTower = GateY - Gate;
	float Top = UpperTower - T * L.WallStripBottomGround;
	WallPieces.Add({ FVector2f(Current->CampEdgeX, UpperTower - KINDA_SMALL_NUMBER), false, false, FMath::RoundToInt(L.WallStripBottomCol), Top, T * L.WallStripBottomH });
	while (Top > TopLimit)
	{
		Top -= T;
		WallPieces.Add({ FVector2f(Current->CampEdgeX, Top + T + Lift), false, false, MidCol, Top, T });
	}
	// 아래쪽 성벽: 아래 성문 탑에서 시작해 앞(아래)으로 뻗는다 (탑보다 앞이라 탑 밑동을 덮는다)
	const float LowerTower = GateY + Gate;
	Top = LowerTower - Lift;
	WallPieces.Add({ FVector2f(Current->CampEdgeX, Top + T * L.WallStripTopH + Lift), false, false, FMath::RoundToInt(L.WallStripTopCol), Top, T * L.WallStripTopH });
	Top += T * L.WallStripTopH;
	while (Top < BottomLimit)
	{
		WallPieces.Add({ FVector2f(Current->CampEdgeX, Top + T + Lift), false, false, MidCol, Top, T });
		Top += T;
	}
	for (const float Side : { -1.f, 1.f })
	{
		WallPieces.Add({ FVector2f(Current->CampEdgeX, GateY + Side * Gate), true, Side > 0.f });
	}
	// 밑동 Y 순서: 아래(앞) 성벽이 아래 성문 탑을 덮는다
	WallPieces.Sort([](const FYJJWallPiece& A, const FYJJWallPiece& B) { return A.Feet.Y < B.Feet.Y; });
}

void AYJJWaveHUD::DrawWallPiece(const FYJJWallPiece& Piece)
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	if (!BuildingAtlas.Texture)
	{
		return;
	}
	const FLinearColor Tint = Current->WallFlash > 0.f ? FMath::Lerp(FLinearColor::White, YJJUI::HitTint, Current->WallFlash / FMath::Max(YJJData::Tune().WallFlashTime, KINDA_SMALL_NUMBER)) : FLinearColor::White;
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, BuildingAtlas.Texture, 1);
	if (Piece.bTower)
	{
		const FVector2f Feet = WorldToScreen(Piece.Feet);
		const float Size = L.GateTowerSize * Zoom;
		AddQuad(Batch, FVector2f(Feet.X - Size * Half, Feet.Y - Size * L.WallAnchor), FVector2f(Size), BuildingAtlas.UV(FMath::RoundToInt(L.GateCol), FMath::RoundToInt(L.WallRow)), BuildingAtlas.CellUV, Tint, Piece.bFlip);
		return;
	}
	// 성벽 칸: 칸 위쪽에서 Height 만큼만 (마구리는 칸보다 짧다)
	const float T = L.WallDrawSize;
	const FVector2f TopLeft = WorldToScreen(FVector2f(Piece.Feet.X - T * Half, Piece.Top));
	const FVector2f UVSize(BuildingAtlas.CellUV.X, BuildingAtlas.CellUV.Y * Piece.Height / T);
	AddQuad(Batch, TopLeft, FVector2f(T, Piece.Height) * Zoom, BuildingAtlas.UV(Piece.Col, FMath::RoundToInt(L.WallStripRow)), UVSize, Tint, false);
}

void AYJJWaveHUD::DrawWallBar()
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const float Gate = YJJData::Tune().GateHalf;
	const float GateY = Current->FieldHeight * Half;
	// 성문 위 체력
	const FVector2f Top = WorldToVirtual(FVector2f(Current->CampEdgeX, GateY - Gate)) - FVector2f(0.f, L.GateTowerSize * Zoom / ViewScale * L.WallAnchor + L.WallBarGap);
	const float W = L.WallBarW;
	DrawBar(Top.X - W * Half, Top.Y - L.TextBarH, W, L.TextBarH, Current->WallHP / FMath::Max(Current->WallMaxHP, KINDA_SMALL_NUMBER), YJJUI::Ally);
	DrawBarLabel(YJJLoc::Format(TEXT("UI.WallHP"), { FormatCount(FMath::CeilToFloat(Current->WallHP)), FormatCount(Current->WallMaxHP) }), Top.X - W * Half, Top.Y - L.TextBarH, W, L.TextBarH);
}

void AYJJWaveHUD::UpdateCoinPops(float Dt)
{
	CoinBudget = FMath::Min(CoinBudget + UI().CoinPopsPerSecond * Dt, UI().CoinPopsPerSecond);
	for (int32 Index = CoinPops.Num() - 1; Index >= 0; --Index)
	{
		CoinPops[Index].Age += Dt;
		if (CoinPops[Index].Age >= UI().CoinPopTime)
		{
			CoinPops.RemoveAtSwap(Index, EAllowShrinking::No);
		}
	}
}

void AYJJWaveHUD::DrawCoinPops()
{
	// 위로 튀었다가 떨어지며 사라진다, 옆에 +금액
	const FYJJUILayout& L = UI();
	for (const FYJJCoinPop& Pop : CoinPops)
	{
		const float T = Pop.Age / FMath::Max(L.CoinPopTime, KINDA_SMALL_NUMBER);
		const float Rise = L.CoinPopJump * (4.f * T * (1.f - T)) + L.CoinPopFloat * T;
		const FVector2f At = WorldToVirtual(Pop.Pos + FVector2f(Pop.Side * L.CoinPopDrift * T, -Rise));
		const float Alpha = FMath::Clamp((1.f - T) / FMath::Max(L.CoinPopFade, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const float Size = L.CoinPopSize;
		DrawIcon(FMath::RoundToInt(L.UiCoin), At.X - Size, At.Y - Size * Half, Size, YJJUI::WithAlpha(FLinearColor::White, Alpha));
		DrawLabelLeftMiddle(YJJLoc::Format(TEXT("UI.CoinPop"), { Pop.Value }), At.X + L.CoinPopGap, At.Y, L.SmallText, YJJUI::WithAlpha(YJJUI::Gold, Alpha), 0.f);
	}
}

void AYJJWaveHUD::DrawWavePreview()
{
	// 화면 위 가운데 판: "다음 웨이브 2/3 · 12초" + 올 적 그림과 마리 수 (보스는 붉게)
	const FYJJBattle* Current = Battle();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (Current->bGameOver || bTreeOpen || (Mode && Mode->CutsceneLine()))
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const int32 Next = Current->Level;   // 0부터: 다음 웨이브 번호
	const bool bLast = !Current->StageDef().Waves.IsValidIndex(Next);
	const float Pad = L.TextPad;
	const int32 Seconds = FMath::CeilToInt(FMath::Max(Current->LevelDuration() - Current->LevelTime, 0.f));
	const FString Title = bLast ? YJJLoc::Get(TEXT("UI.LastWave")) : YJJLoc::Format(TEXT("UI.NextWave"), { Next + 1, Current->NumWaves(), Seconds });
	TArray<TPair<int32, int32>> Comers;
	if (!bLast)
	{
		for (const FYJJWaveSpawn& Spawn : Current->StageDef().Waves[Next].Spawns)
		{
			const int32 Count = FMath::RoundToInt(Spawn.Rate * Current->StageDef().Waves[Next].Duration) + Spawn.Burst;
			if (Count > 0)
			{
				Comers.Emplace(Spawn.Unit, Count);
			}
		}
	}
	float TitleW = 0.f;
	MakeFont(Title, L.SmallText, 1.f, 0.f, TitleW);
	const float Item = L.PreviewIcon + L.PreviewCountW;
	const float W = FMath::Max(TitleW, Comers.Num() * Item) + Pad * 2.f;
	const float H = Pad * 2.f + L.SmallText + (Comers.Num() > 0 ? L.PreviewIcon + L.PreviewGap : 0.f);
	const float X = WorldCenterVirtualX() - W * Half;
	const float Y = L.PreviewY;
	DrawPanel(X, Y, W, H, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanelDark));
	DrawLabel(Title, X + W * Half, Y + Pad, L.SmallText, bLast ? YJJUI::Bad : YJJUI::Paper, Half);
	const float RowY = Y + Pad + L.SmallText + L.PreviewGap;
	const float Left = X + (W - Comers.Num() * Item) * Half;
	for (int32 Index = 0; Index < Comers.Num(); ++Index)
	{
		const FYJJUnitDef& Def = YJJData::Unit(Comers[Index].Key);
		const float IX = Left + Index * Item;
		DrawUnitSprite(Comers[Index].Key, IX + L.PreviewIcon * Half, RowY + L.PreviewIcon * L.FootAnchor, L.PreviewIcon, true);
		DrawLabelLeftMiddle(YJJLoc::Format(TEXT("UI.PreviewCount"), { Comers[Index].Value }), IX + L.PreviewIcon, RowY + L.PreviewIcon * Half, L.SmallText, Def.bBoss ? YJJUI::BossText : YJJUI::Paper, 0.f);
	}
}

void AYJJWaveHUD::DrawBoil()
{
	// 적을 몰아 잡으면 냄비가 끓는다: 냄비 → 보글보글 → 팔팔 끓음 → Fever. 단계마다 아군이 빨라지고 보상이 는다
	const FYJJBattle* Current = Battle();
	const TConstArrayView<FYJJBoilStage> Stages = YJJData::Boil();
	if (!Current || Current->bGameOver || !Stages.IsValidIndex(Current->BoilStage))
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJTuning& T = YJJData::Tune();
	const FYJJBoilStage& Stage = Stages[Current->BoilStage];
	const bool bFever = Current->FeverLeft > 0.f;
	const float Heat = Stages.Num() > 1 ? static_cast<float>(Current->BoilStage) / (Stages.Num() - 1) : 0.f;
	const float X = VirtualW - L.BoilRight - L.BoilW;
	const float Y = L.BoilTop;
	DrawPanel(X, Y, L.BoilW, L.BoilH, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanelDark));

	const float PotX = X + L.BoilPad;
	const float PotY = Y + (L.BoilH - L.BoilPotSize) * Half;
	const float Scale = ViewScale;
	DrawIcon(FMath::RoundToInt(L.UiPot), PotX, PotY, L.BoilPotSize);
	// 냄비 밑 장작불 (냄비 앞에): 단계가 오를수록 크고 많이 일렁인다 (Fx 그림은 화면 픽셀로)
	{
		const int32 Flames = Current->BoilStage + 1;
		const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, FxAtlas.Texture, Flames);
		for (int32 Index = 0; Index < Flames; ++Index)
		{
			const float Flicker = 1.f + L.BoilFlameFlicker * FMath::Sin(UE_TWO_PI * L.BoilFlameHz * AnimClock + Index);
			const float Size = L.BoilFlameSize * (1.f + L.BoilFlameGrow * Current->BoilStage) * Flicker;
			const FVector2f Bottom(PotX + L.BoilPotSize * (Index + 1) / (Flames + 1), PotY + L.BoilPotSize * L.BoilFlameY);
			AddQuad(Batch, ViewOffset + (Bottom - FVector2f(Size * Half, Size)) * Scale, FVector2f(Size * Scale), FxAtlas.UV(FMath::RoundToInt(L.FxFlame)), FxAtlas.CellUV, FLinearColor::White, false);
		}
	}
	// 거품: 끓을수록 많이, 단계 색으로 떠올라 터진다
	const int32 Bubbles = FMath::RoundToInt(L.BoilBubbleMax * Heat);
	if (Bubbles > 0)
	{
		const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, FxAtlas.Texture, Bubbles);
		const FLinearColor BubbleColor = FMath::Lerp(Stage.Color, FLinearColor::White, Half);
		for (int32 Index = 0; Index < Bubbles; ++Index)
		{
			const float Phase = FMath::Frac(AnimClock * L.BoilBubbleHz + static_cast<float>(Index) / Bubbles);
			const float BX = PotX + L.BoilPotSize * (Half + L.BoilRimW * (FMath::Frac(Index * BoilBubbleSpread) - Half));
			const float BY = PotY + L.BoilPotSize * L.BoilRimY - L.BoilBubbleRise * Phase;
			const float Size = L.BoilBubbleSize * FMath::Sin(Phase * UE_PI);
			AddQuad(Batch, ViewOffset + FVector2f(BX - Size * Half, BY - Size * Half) * Scale, FVector2f(Size * Scale), FxAtlas.UV(FMath::RoundToInt(L.FxBroth)), FxAtlas.CellUV, BubbleColor, false);
		}
	}

	// 단계 이름 (Fever 중엔 툭툭 뛴다) · 끓기 막대 (Fever 중엔 남은 시간) · 지금 받는 효과
	const float TX = PotX + L.BoilPotSize + L.BoilPad;
	const float TW = X + L.BoilW - L.BoilPad - TX;
	float RowY = Y + L.BoilPad;
	const float Pulse = bFever ? 1.f + L.BoilFeverPulse * FMath::Abs(FMath::Sin(UE_PI * L.BoilFeverHz * AnimClock)) : 1.f;
	DrawLabel(YJJLoc::Get(Stage.NameKey), TX, RowY, L.MidText * Pulse, Stage.Color);
	RowY += L.MidText + L.BoilBarGap;
	const float Fill = bFever ? Current->FeverLeft / FMath::Max(T.FeverTime, KINDA_SMALL_NUMBER) : Current->Boil / FMath::Max(T.BoilMax, KINDA_SMALL_NUMBER);
	DrawBar(TX, RowY, TW, L.BoilBarH, Fill, Stage.Color);
	if (!bFever)
	{
		// 다음 단계 눈금
		for (int32 Index = 1; Index + 1 < Stages.Num(); ++Index)
		{
			const float TickX = TX + TW * Stages[Index].Threshold / FMath::Max(T.BoilMax, KINDA_SMALL_NUMBER);
			DrawBox(TickX - L.BoilTickW * Half, RowY, L.BoilTickW, L.BoilBarH, YJJUI::WithAlpha(YJJUI::Paper, L.BoilTickAlpha));
		}
	}
	RowY += L.BoilBarH + L.BoilBarGap;
	TArray<FString> Parts;
	const TPair<const TCHAR*, float> Effects[] = {
		{ TEXT("Boil.Atk"), Stage.AttackSpeed }, { TEXT("Boil.Move"), Stage.MoveSpeed }, { TEXT("Boil.Gold"), Stage.Gold }, { TEXT("Boil.Bones"), Stage.Bones } };
	for (const TPair<const TCHAR*, float>& Effect : Effects)
	{
		if (Effect.Value > 1.f + KINDA_SMALL_NUMBER)
		{
			Parts.Add(YJJLoc::Format(Effect.Key, { FMath::RoundToInt((Effect.Value - 1.f) * Percent) }));
		}
	}
	// 한 줄에 BoilEffectsPerLine 개씩 (줄 끝에 점이 남지 않게 효과 단위로 끊는다)
	TArray<FString> Lines;
	for (int32 Index = 0; Index < Parts.Num(); Index += BoilEffectsPerLine)
	{
		const int32 Count = FMath::Min(BoilEffectsPerLine, Parts.Num() - Index);
		Lines.Add(FString::Join(TArrayView<const FString>(Parts.GetData() + Index, Count), TEXT(" · ")));
	}
	if (Lines.Num() == 0)
	{
		Lines = WrapText(YJJLoc::Get(TEXT("Boil.Hint")), L.TinyText, TW);
	}
	for (const FString& Line : Lines)
	{
		DrawLabel(Line, TX, RowY, L.TinyText, YJJUI::Paper, 0.f, TW);
		RowY += L.TinyText + L.CardLineGap;
	}
}

void AYJJWaveHUD::DrawSkillTexts()
{
	// 영웅·보스 타격 피해 숫자: 툭 커졌다가 떠오르며 사라진다 (아군 타격 금색, 적 타격 빨강)
	{
		const FYJJUILayout& L = UI();
		for (const FYJJEffect& Effect : Battle()->Effects)
		{
			if (Effect.Kind != EYJJEffectKind::DamageNumber)
			{
				continue;
			}
			const float T = FMath::Clamp(Effect.Age / FMath::Max(Effect.Life, KINDA_SMALL_NUMBER), 0.f, 1.f);
			const FVector2f At = WorldToVirtual(Effect.Pos - FVector2f(0.f, YJJData::Tune().SparkSize * L.DamageNumberLift)) - FVector2f(0.f, L.DamageNumberRise * FMath::Sqrt(T));
			const float Pop = FMath::Square(1.f - FMath::Min(T * 3.f, 1.f));
			const FLinearColor Color = Effect.Side < 0.f ? YJJUI::Bad : YJJUI::Highlight;
			DrawLabel(FString::FromInt(FMath::RoundToInt(Effect.Power)), At.X, At.Y, L.DamageNumberSize * (1.f + Pop * L.DamageNumberPop), YJJUI::WithAlpha(Color, 1.f - T * T), Half);
		}
	}
	// 스킬 한 번에 많이 쓰러뜨리면 그 자리에서 글자가 툭 커졌다가 떠오르며 사라진다
	const FYJJUILayout& L = UI();
	for (const FYJJEffect& Effect : Battle()->Effects)
	{
		if (Effect.Kind != EYJJEffectKind::SkillText)
		{
			continue;
		}
		const float T = FMath::Clamp(Effect.Age / FMath::Max(Effect.Life, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const FVector2f At = WorldToVirtual(Effect.Pos - FVector2f(0.f, Effect.Radius * L.SkillTextLift)) - FVector2f(0.f, L.SkillTextRise * T);
		const float Pop = FMath::Square(FMath::Square(1.f - T));
		const float Size = L.SkillTextSize * (1.f + Pop * L.SkillTextPop);
		const FLinearColor Color = Effect.Side < 0.f ? YJJUI::Bad : YJJUI::Highlight;
		DrawLabel(YJJLoc::Format(TEXT("UI.SkillKills"), { FMath::RoundToInt(Effect.Power) }), At.X, At.Y, Size, YJJUI::WithAlpha(Color, 1.f - T * T * T), Half);
	}
}

void AYJJWaveHUD::DrawUnitBars()
{
	// 영웅은 초록, 보스는 빨강. 그림 위쪽에 작게, 보스는 이름도
	const FYJJUILayout& L = UI();
	for (const FYJJUnitBar& Bar : View().Bars)
	{
		const FYJJUnitDef& Def = YJJData::Unit(Bar.Type);
		const FVector2f Top = WorldToVirtual(Bar.Pos - FVector2f(0.f, Def.DrawSize * L.UnitBarLift));
		const float W = FMath::Max(Def.DrawSize * Zoom / ViewScale * L.UnitBarWidth, L.UnitBarMinW);
		const float H = L.UnitBarH;
		const float X = Top.X - W * Half;
		const float Y = Top.Y - H;
		DrawBar(X, Y, W, H, Bar.HP / FMath::Max(Bar.MaxHP, KINDA_SMALL_NUMBER), Def.Team == EYJJTeam::Enemy ? YJJUI::BossBar : YJJUI::HeroBar);
		if (Def.bBoss || Def.bCamp)
		{
			DrawLabel(YJJLoc::Get(Def.NameKey), Top.X, Y - L.UnitBarNameGap - L.SmallText, L.SmallText, YJJUI::BossText, Half);
		}
	}
}

void AYJJWaveHUD::DrawGround()
{
	const FYJJBattle* Current = Battle();
	// 전장 바깥 둘레 (멀리 볼 때)
	if (UTexture2D* Outer = GroundOuterFor(Current->Stage))
	{
		const FVector2f Margin(UI().ViewMarginX, UI().ViewMarginY);
		const FVector2f OuterTopLeft = WorldToScreen(-Margin);
		const FVector2f OuterSize = (FVector2f(Current->FieldWidth, Current->FieldHeight) + Margin * 2.f) * Zoom;
		FCanvasTileItem OuterItem(FVector2D(OuterTopLeft.X, OuterTopLeft.Y), Outer->GetResource(), FVector2D(OuterSize.X, OuterSize.Y), FLinearColor::White);
		OuterItem.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(OuterItem);
	}
	if (!GroundTarget || !bGroundReady)
	{
		return;
	}
	const FVector2f TopLeft = WorldToScreen(FVector2f::ZeroVector);
	const FVector2f Size = FVector2f(Current->FieldWidth, Current->FieldHeight) * Zoom;
	FCanvasTileItem Item(FVector2D(TopLeft.X, TopLeft.Y), GroundTarget->GetResource(), FVector2D(Size.X, Size.Y), FLinearColor::White);
	Item.BlendMode = SE_BLEND_Opaque;
	Canvas->DrawItem(Item);
}

void AYJJWaveHUD::DrawCamp()
{
	const FYJJBattle* Current = Battle();
	if (!BuildingAtlas.Texture)
	{
		return;
	}
	// 병영 그림자 (땅에 붙어 보이게). 빈 건설 터는 땅에 깔린 흙이라 그림자가 없다
	if (FxAtlas.Texture)
	{
		const FYJJQuadBatch Shadows = BeginBatch(Canvas->Canvas, FxAtlas.Texture, Current->Plots.Num() * 2);
		for (const FYJJPlot& Plot : Current->Plots)
		{
			if (Plot.Building == INDEX_NONE)
			{
				continue;
			}
			const FVector2f Feet = WorldToScreen(Plot.Pos);
			const float SW = UI().PlotDrawSize * Zoom * UI().BuildingShadowWidth;
			const float SH = SW * UI().BuildingShadowHeight;
			AddQuad(Shadows, Feet - FVector2f(SW * Half, SH * Half), FVector2f(SW, SH), FxAtlas.UV(FMath::RoundToInt(UI().FxShadow)), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, UI().BuildingShadowAlpha), false);
			// 밑동에 작고 진한 접지 그림자: 넓은 그림자만 있으면 건물이 땅 위에 떠 보인다
			const FVector2f Contact = FVector2f(SW, SH) * UI().BuildingContactScale;
			AddQuad(Shadows, Feet - Contact * Half, Contact, FxAtlas.UV(FMath::RoundToInt(UI().FxShadow)), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, UI().BuildingContactAlpha), false);
		}
	}
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, BuildingAtlas.Texture, Current->Plots.Num());

	// 진지 칸과 병영. 병사를 내보낼 때 한 번 들썩인다
	for (int32 PlotIndex = 0; PlotIndex < Current->Plots.Num(); ++PlotIndex)
	{
		const FYJJPlot& Plot = Current->Plots[PlotIndex];
		const bool bHover = PlotIndex == HoverPlot;
		const float PulseT = Plot.Pulse / FMath::Max(YJJData::Tune().PlotPulseTime, KINDA_SMALL_NUMBER);
		const float Bounce = 1.f + FMath::Sin(PulseT * UE_PI) * UI().PlotBounce;
		const float Size = UI().PlotDrawSize * Zoom * (bHover ? UI().PlotHoverScale : 1.f);
		const FVector2f Feet = WorldToScreen(Plot.Pos);
		const int32 Column = Plot.Building == INDEX_NONE ? FMath::RoundToInt(UI().EmptyPlotCol) : YJJData::Building(Plot.Building).AtlasCol;
		// 강화 단계마다 다른 그림 (줄 = Lv-1): 돌 기단 → 망루·문장 → 왕관
		const int32 Row = Plot.Building == INDEX_NONE ? 0 : FMath::Clamp(Plot.Level - 1, 0, FMath::RoundToInt(UI().BuildingTiers) - 1);
		const FVector2f QuadSize(Size, Size * Bounce);
		const FVector2f TopLeft(Feet.X - QuadSize.X * Half, Feet.Y - QuadSize.Y * UI().PlotAnchor);
		// 잠긴 땅은 흐리게 (전리품 "새 땅"으로 연다)
		const FLinearColor Tint = Plot.bLocked ? YJJUI::WithAlpha(FLinearColor::White, UI().LockedPlotAlpha) : (bHover ? YJJUI::Highlight : FLinearColor::White);
		AddQuad(Batch, TopLeft, QuadSize, BuildingAtlas.UV(Column, Row), BuildingAtlas.CellUV, Tint, false);
	}

	// 이웃 효과가 붙은 칸 사이에 선 (오른쪽·아래 이웃만 보면 한 쌍을 한 번만 그린다)
	for (int32 PlotIndex = 0; PlotIndex < Current->Plots.Num(); ++PlotIndex)
	{
		for (int32 Side : { 1, 3 })
		{
			const int32 Other = Current->PlotNeighbor(PlotIndex, Side);
			if (Other != INDEX_NONE && PlotsLinked(PlotIndex, Other))
			{
				const FVector2f Lift(0.f, UI().PlotLabelOffset);
				DrawLine(WorldToVirtual(Current->Plots[PlotIndex].Pos + Lift), WorldToVirtual(Current->Plots[Other].Pos + Lift), YJJUI::WithAlpha(YJJUI::Highlight, UI().SynergyLinkAlpha), UI().SynergyLinkWidth);
			}
		}
	}

	// 병영 레벨 글자
	const float LabelSize = UI().PlotLabelSize * FMath::Clamp(Zoom, UI().PlotLabelZoomMin, 1.f);
	for (const FYJJPlot& Plot : Current->Plots)
	{
		if (Plot.Building != INDEX_NONE)
		{
			const FVector2f Label = WorldToVirtual(Plot.Pos + FVector2f(0.f, UI().PlotLabelOffset));
			DrawLabel(YJJLoc::Format(TEXT("UI.LevelShort"), { Plot.Level }), Label.X, Label.Y, LabelSize, YJJUI::Paper, Half);
		}
	}
}

bool AYJJWaveHUD::PlotsLinked(int32 A, int32 B) const
{
	const FYJJBattle* Current = Battle();
	const int32 BuildingA = Current->Plots[A].Building;
	const int32 BuildingB = Current->Plots[B].Building;
	if (BuildingA == INDEX_NONE || BuildingB == INDEX_NONE)
	{
		return false;
	}
	for (const FYJJSynergy& Synergy : YJJData::Synergies())
	{
		if ((Synergy.Building == BuildingA && Synergy.Neighbor == BuildingB) || (Synergy.Building == BuildingB && Synergy.Neighbor == BuildingA))
		{
			return true;
		}
	}
	return false;
}

void AYJJWaveHUD::DrawUnits()
{
	const FYJJBattle* Current = Battle();
	const FYJJHordeView& Horde = View();
	if (!UnitAtlas.Texture || !FxAtlas.Texture || !UnitAtlas.Texture->GetResource() || !FxAtlas.Texture->GetResource())
	{
		return;
	}
	const double StartTime = FPlatformTime::Seconds();

	// 화면 안의 유닛만, 위에서 아래 순서로 (Y 버킷 계수 정렬)
	const FVector2f Margin(UI().CullMargin);
	const FVector2f WorldMin = ScreenToWorld(FVector2f::ZeroVector) - Margin;
	const FVector2f WorldMax = ScreenToWorld(ScreenSize) + Margin;
	Visible.Reset();
	for (int32 Slot = 0; Slot < Horde.HighWater; ++Slot)
	{
		const FVector2f& P = Horde.Pos[Slot];
		if (Horde.Alive[Slot] && P.X >= WorldMin.X && P.X <= WorldMax.X && P.Y >= WorldMin.Y && P.Y <= WorldMax.Y)
		{
			Visible.Add(Slot);
		}
	}
	// 앞뒤 정렬: 세계 높이 SortStep 마다 한 줄 (밀치며 몇 픽셀 흔들려도 같은 줄이면 슬롯 순서로 고정 = 깜빡이지 않는다)
	const float BucketScale = 1.f / FMath::Max(UI().SortStep, KINDA_SMALL_NUMBER);
	const int32 NumBuckets = FMath::Clamp(FMath::CeilToInt((WorldMax.Y - WorldMin.Y) * BucketScale) + 1, 1, FMath::RoundToInt(UI().SortBuckets));
	// SetNumZeroed는 이미 같은 크기면 지우지 않으므로 비우고 다시 채운다
	BucketStart.Reset();
	BucketStart.AddZeroed(NumBuckets + 1);
	for (const int32 Slot : Visible)
	{
		++BucketStart[FMath::Clamp(FMath::FloorToInt((Horde.Pos[Slot].Y - WorldMin.Y) * BucketScale), 0, NumBuckets - 1) + 1];
	}
	for (int32 Bucket = 1; Bucket <= NumBuckets; ++Bucket)
	{
		BucketStart[Bucket] += BucketStart[Bucket - 1];
	}
	Sorted.SetNumUninitialized(Visible.Num());
	for (const int32 Slot : Visible)
	{
		Sorted[BucketStart[FMath::Clamp(FMath::FloorToInt((Horde.Pos[Slot].Y - WorldMin.Y) * BucketScale), 0, NumBuckets - 1)]++] = Slot;
	}
	const int32 Count = Sorted.Num();
	if (Count == 0)
	{
		for (const FYJJWallPiece& Piece : WallPieces)
		{
			DrawWallPiece(Piece);
		}
		UnitDrawMs = 0.f;
		return;
	}
	const TConstArrayView<FYJJUnitDef> Defs = YJJData::Units();
	const FYJJUILayout& L = UI();
	const int32 NumChunks = FMath::DivideAndRoundUp(Count, SpriteChunk);

	// 그림자 (가까이 볼 때만). 인스턴스는 ParallelFor로 채우고 GPU 인스턴싱 한 번으로 그린다
	if (Zoom >= L.ShadowMinZoom)
	{
		// 유닛마다 두 장: 넓고 옅은 그림자 + 발밑의 작고 진한 접지 그림자 (땅에 붙어 보이게)
		TArray<FYJJSpriteInstance>& Shadows = FYJJSpriteRenderItem::Add(Canvas->Canvas, FxAtlas.Texture->GetResource(), Count * 2);
		const FVector2f ShadowUV = FxAtlas.UV(FMath::RoundToInt(L.FxShadow));
		const FLinearColor ShadowColor(1.f, 1.f, 1.f, L.ShadowAlpha);
		const FLinearColor ContactColor(1.f, 1.f, 1.f, L.ContactShadowAlpha);
		ParallelFor(NumChunks, [&](int32 Chunk)
		{
			const int32 End = FMath::Min((Chunk + 1) * SpriteChunk, Count);
			for (int32 Index = Chunk * SpriteChunk; Index < End; ++Index)
			{
				const int32 Slot = Sorted[Index];
				const FYJJUnitDef& Def = Defs[Horde.Type[Slot]];
				const float Size = Def.DrawSize * Zoom;
				const FVector2f Feet = WorldToScreen(Horde.Pos[Slot]);
				// 큰 유닛(AI 원화)은 발 붙은 자리를 진하게: 안 그러면 땅에서 떠 보인다
				const bool bBig = Def.BigRow != INDEX_NONE;
				const float Width = Def.ShadowW > 0.f ? Def.ShadowW : (bBig ? L.BigShadowWidth : L.ShadowWidth);
				const float HalfW = Size * Width * Half;
				const float HalfH = Size * L.ShadowHeight * Width / L.ShadowWidth * Half;
				const FVector4f UV(ShadowUV.X, ShadowUV.Y, FxAtlas.CellUV.X, FxAtlas.CellUV.Y);
				FYJJSpriteInstance& Sprite = Shadows[Index * 2];
				Sprite.Rect = FVector4f(Feet.X, Feet.Y, HalfW, HalfH);
				Sprite.UV = UV;
				Sprite.Color = bBig ? FLinearColor(1.f, 1.f, 1.f, L.BigShadowAlpha) : ShadowColor;
				FYJJSpriteInstance& Contact = Shadows[Index * 2 + 1];
				Contact.Rect = FVector4f(Feet.X, Feet.Y, HalfW * L.ContactShadowScale, HalfH * L.ContactShadowScale);
				Contact.UV = UV;
				Contact.Color = ContactColor;
			}
		});
	}

	// 큰 유닛(보스·영웅)은 고해상도 아틀라스라 따로 그리되, 앞뒤(y) 순서를 지키도록 작은 유닛을 큰 유닛 사이사이로 끊어 그린다.
	// (작은 유닛을 다 그린 뒤 몰아 그리면 앞에 선 졸병까지 영웅 뒤로 깔려 영웅이 땅에서 떠 보인다)
	BigSorted.Reset();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FYJJUnitDef& Def = Defs[Horde.Type[Sorted[Index]]];
		if (BigAtlasFor(Def))
		{
			BigSorted.Add(Index);
		}
		else if (Def.BigRow != INDEX_NONE)
		{
			// 판 준비에서 못 챙긴 큰 유닛: 지금부터 읽고 그동안은 Units.png 작은 그림
			RequestBigArt(Horde.Type[Sorted[Index]]);
		}
	}
	// 큰 유닛과 성벽 조각을 밑동 Y 순서대로 끼워 넣는다: 성벽 조각은 그보다 아래(앞)에 선 첫 유닛 앞에서 그린다
	DrawEvents.Reset();
	for (const int32 BigIndex : BigSorted)
	{
		DrawEvents.Emplace(BigIndex, BigIndex);
	}
	for (int32 Piece = 0; Piece < WallPieces.Num(); ++Piece)
	{
		const float PieceY = WallPieces[Piece].Feet.Y;
		const int32 Before = Algo::UpperBoundBy(Sorted, PieceY, [&Horde](int32 Slot) { return Horde.Pos[Slot].Y; });
		// 조각은 음수 (Piece - 개수): 같은 자리에서 조각끼리도 위 조각부터 (-(Piece + 1) 이면 거꾸로 그려져 아래 조각이 탑을 덮었다)
		DrawEvents.Emplace(Before, Piece - WallPieces.Num());
	}
	// 같은 자리면 성벽 조각(음수)을 먼저: 조각보다 아래에 선 유닛이 조각을 덮는다
	DrawEvents.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
	int32 Cursor = 0;
	for (const TPair<int32, int32>& Event : DrawEvents)
	{
		DrawSmallUnits(Cursor, Event.Key);
		Cursor = FMath::Max(Cursor, Event.Key);
		if (Event.Value < 0)
		{
			DrawWallPiece(WallPieces[Event.Value + WallPieces.Num()]);
		}
		else
		{
			DrawBigUnit(Sorted[Event.Value]);
			Cursor = Event.Value + 1;
		}
	}
	DrawSmallUnits(Cursor, Count);
	UnitDrawMs = static_cast<float>((FPlatformTime::Seconds() - StartTime) * MsPerSecond);
}

void AYJJWaveHUD::DrawSmallUnits(int32 Begin, int32 End)
{
	if (End <= Begin)
	{
		return;
	}
	const FYJJHordeView& Horde = View();
	const TConstArrayView<FYJJUnitDef> Defs = YJJData::Units();
	const FYJJUILayout& L = UI();
	const bool bRally = Battle()->RallyLeft() > 0.f;
	const int32 MotionMode = CodeMotionVar.GetValueOnGameThread();
	TArray<FYJJSpriteInstance>& Sprites = FYJJSpriteRenderItem::Add(Canvas->Canvas, UnitAtlas.Texture->GetResource(), End - Begin);
	ParallelFor(FMath::DivideAndRoundUp(End - Begin, SpriteChunk), [&](int32 Chunk)
	{
		const int32 ChunkEnd = FMath::Min(Begin + (Chunk + 1) * SpriteChunk, End);
		for (int32 Index = Begin + Chunk * SpriteChunk; Index < ChunkEnd; ++Index)
		{
			const int32 Slot = Sorted[Index];
			const FYJJUnitDef& Def = Defs[Horde.Type[Slot]];
			const float Size = Def.DrawSize * Zoom;
			int32 Frame = PickFrame(Horde, Slot);
			const FYJJMotion Motion = MotionMode > 0 ? CodeMotion(Horde, Slot, MotionMode, Frame) : FYJJMotion();
			const FVector2f Feet = WorldToScreen(Horde.Pos[Slot]);
			// AI 원화는 쨍해서 땅 위에 붙여 놓은 듯 뜬다 → 모든 유닛에 땅 빛(조금 어둡고 따뜻하게)을 곱한다
			FLinearColor Color(L.ArtTintR, L.ArtTintG, L.ArtTintB, 1.f);
			if (Horde.Flash[Slot] > 0.f)
			{
				Color = YJJUI::HitTint;
			}
			else if (bRally && Horde.Team[Slot] == static_cast<uint8>(EYJJTeam::Player))
			{
				Color = YJJUI::Highlight;
			}
			const FVector2f UV0 = UnitAtlas.UV(Frame, Def.AtlasRow);
			const bool bFlip = Horde.FaceLeft[Slot] != 0;
			FYJJSpriteInstance& Sprite = Sprites[Index - Begin];
			float FeetY = 0.f;
			Sprite.Rect = UnitRect(Horde, Slot, Size, Feet, Motion, &FeetY);
			Sprite.Shape = FVector4f(Motion.Skew * Size, Motion.Angle, FeetY, 0.f);
			Sprite.UV = bFlip
				? FVector4f(UV0.X + UnitAtlas.CellUV.X, UV0.Y, -UnitAtlas.CellUV.X, UnitAtlas.CellUV.Y)
				: FVector4f(UV0.X, UV0.Y, UnitAtlas.CellUV.X, UnitAtlas.CellUV.Y);
			Sprite.Color = Color;
		}
	});
}

void AYJJWaveHUD::DrawBigUnit(int32 Slot)
{
	const FYJJHordeView& Horde = View();
	const FYJJUnitDef& Def = YJJData::Unit(Horde.Type[Slot]);
	const FYJJUILayout& L = UI();
	const float Size = Def.DrawSize * Zoom;
	const FVector2f Feet = WorldToScreen(Horde.Pos[Slot]);
	float Sub = 0.f;
	const int32 Frame = PickFrame(Horde, Slot, &Sub);
	const FYJJAtlas& BigAtlas = *BigAtlasFor(Def);
	const FVector2f UV0 = BigAtlas.UV(Frame, 0, FMath::Min(FMath::FloorToInt(Sub * BigAtlas.FrameMul), BigAtlas.FrameMul - 1));
	const bool bFlip = Horde.FaceLeft[Slot] != 0;
	FYJJSpriteInstance& Sprite = FYJJSpriteRenderItem::Add(Canvas->Canvas, BigAtlas.Texture->GetResource(), 1)[0];
	Sprite.Rect = UnitRect(Horde, Slot, Size, Feet);
	Sprite.UV = bFlip
		? FVector4f(UV0.X + BigAtlas.CellUV.X, UV0.Y, -BigAtlas.CellUV.X, BigAtlas.CellUV.Y)
		: FVector4f(UV0.X, UV0.Y, BigAtlas.CellUV.X, BigAtlas.CellUV.Y);
	// AI 원화는 쨍해서 땅 위에 붙여 놓은 듯 뜬다 → 땅 빛(조금 어둡고 따뜻하게)을 곱한다
	Sprite.Color = Horde.Flash[Slot] > 0.f ? YJJUI::HitTint : FLinearColor(L.ArtTintR, L.ArtTintG, L.ArtTintB, 1.f);
}

FVector4f AYJJWaveHUD::UnitRect(const FYJJHordeView& Horde, int32 Slot, float Size, const FVector2f& Feet, const FYJJMotion& Motion, float* OutFeetY) const
{
	// 맞는 순간: 가로로 퍼지고 세로로 눌렸다가 돌아온다 (발은 땅에 붙인 채)
	const FYJJUILayout& L = UI();
	const float Hit = Horde.Flash[Slot] > 0.f ? Horde.Flash[Slot] / FMath::Max(YJJData::Tune().HitFlashTime, KINDA_SMALL_NUMBER) : 0.f;
	const float SquashX = (1.f + L.HitSquash * Hit) * Motion.ScaleX;
	const float SquashY = (1.f - L.HitSquash * Hit) * Motion.ScaleY;
	// 세게 밀려 날아가면 땅에서 떠오른다 (그림자는 땅에 남는다)
	const float Lift = FMath::Min(Horde.Knock[Slot] * L.KnockLiftScale, L.KnockLiftMax) * Zoom + Motion.Lift * Size;
	const float Height = Size * SquashY;
	// 그림 속 발이 칸 가운데가 아니면 그만큼 옮겨 발을 유닛 자리(그림자 가운데)에 둔다. 왼쪽을 보면 그림이 뒤집히므로 반대로
	const FYJJUnitDef& Def = YJJData::Unit(Horde.Type[Slot]);
	const float Forward = Horde.FaceLeft[Slot] ? -1.f : 1.f;
	const float FootShift = (Half - Def.FootX) * Size * SquashX * Forward + Motion.Shift * Size * Forward;
	const float FootY = Def.FootY > 0.f ? Def.FootY : L.FootAnchor;
	if (OutFeetY)
	{
		*OutFeetY = Height * (FootY - Half);
	}
	return FVector4f(Feet.X + FootShift, Feet.Y - Height * FootY + Height * Half - Lift, Size * Half * SquashX, Height * Half);
}

FYJJMotion AYJJWaveHUD::CodeMotion(const FYJJHordeView& Horde, int32 Slot, int32 Mode, int32& InOutFrame) const
{
	const FYJJUILayout& L = UI();
	const FYJJUnitDef& Def = YJJData::Unit(Horde.Type[Slot]);
	const float Seed = Horde.WalkPhase[Slot];
	const float Forward = Horde.FaceLeft[Slot] ? -1.f : 1.f;
	FYJJMotion Motion;
	InOutFrame = AnimFor(Def, EYJJAnim::Idle).First;
	if (Horde.Knock[Slot] >= L.AnimDazedImpulse)
	{
		// 세게 밀려 휘청: 발 둘레로 좌우로 흔들린다
		Motion.Angle = L.MotionDazedTilt * FMath::Sin(UE_TWO_PI * (AnimClock * L.MotionDazedHz + Seed));
	}
	else if (Horde.AttackAnim[Slot] > 0.f)
	{
		const float Done = 1.f - Horde.AttackAnim[Slot] / FMath::Max(Horde.AttackLen[Slot], KINDA_SMALL_NUMBER);
		const int32 AttackFirst = AnimFor(Def, EYJJAnim::Attack).First;
		float Lean = 0.f;
		float Crouch = 0.f;
		float Shift = 0.f;
		if (Done < L.MotionWindupEnd)
		{
			// 예비 동작: 느리게 뒤로 젖히며 웅크린다
			const float K = FMath::InterpEaseOut(0.f, 1.f, Done / L.MotionWindupEnd, L.MotionEaseExp);
			Lean = L.MotionWindupLean * K;
			Crouch = L.MotionWindupCrouch * K;
			if (Mode >= 2)
			{
				InOutFrame = AttackFirst + FMath::RoundToInt(L.MotionWindupFrame);
			}
		}
		else if (Done < L.MotionStrikeEnd)
		{
			// 내려치기: 짧고 세게 앞으로 쏠리며 쭉 늘어난다
			const float K = FMath::InterpEaseIn(0.f, 1.f, (Done - L.MotionWindupEnd) / (L.MotionStrikeEnd - L.MotionWindupEnd), L.MotionEaseExp);
			Lean = FMath::Lerp(L.MotionWindupLean, L.MotionStrikeLean, K);
			Crouch = FMath::Lerp(L.MotionWindupCrouch, -L.MotionStrikeStretch, K);
			Shift = L.MotionStrikeShift * K;
			if (Mode >= 2)
			{
				InOutFrame = AttackFirst + FMath::RoundToInt(K < Half ? L.MotionWindupFrame : L.MotionStrikeFrame);
			}
		}
		else
		{
			// 되돌아오기: 출렁이며 잦아든다 (감쇠 진동)
			const float K = (Done - L.MotionStrikeEnd) / FMath::Max(1.f - L.MotionStrikeEnd, KINDA_SMALL_NUMBER);
			const float Spring = FMath::Cos(UE_PI * L.MotionSettleBounces * K) * FMath::Square(1.f - K);
			Lean = L.MotionStrikeLean * Spring;
			Crouch = -L.MotionStrikeStretch * Spring;
			Shift = L.MotionStrikeShift * Spring;
			if (Mode >= 2 && K < L.MotionStrikeHold)
			{
				InOutFrame = AttackFirst + FMath::RoundToInt(L.MotionStrikeFrame);
			}
		}
		Motion.Skew = Lean * Forward;
		Motion.ScaleY = 1.f - Crouch;
		Motion.ScaleX = 1.f + Crouch * Half;
		Motion.Shift = Shift;
	}
	else if (Horde.Flash[Slot] > 0.f)
	{
		// 맞는 순간: 뒤로 휘어진다 (납작함은 UnitRect)
		Motion.Skew = L.MotionHitLean * Forward * Horde.Flash[Slot] / FMath::Max(YJJData::Tune().HitFlashTime, KINDA_SMALL_NUMBER);
	}
	else if (Horde.MoveSpeed[Slot] >= L.AnimIdleSpeed)
	{
		// 통통 걷기: 한 걸음마다 뛰어오르고(뜰 때 늘고 닿을 때 눌림), 좌우로 갸웃, 앞으로 숙인다
		const float Step = Horde.WalkPhase[Slot] * L.MotionWalkHops;
		const float Hop = FMath::Abs(FMath::Sin(UE_PI * Step));
		Motion.Lift = L.MotionWalkHop * Hop;
		const float Squash = L.MotionWalkSquash * (Hop * 2.f - 1.f);
		Motion.ScaleY = 1.f + Squash;
		Motion.ScaleX = 1.f - Squash * Half;
		Motion.Angle = L.MotionWalkTilt * FMath::Sin(UE_PI * Step) * Forward;
		Motion.Skew = L.MotionWalkLean * Forward;
	}
	else
	{
		// 숨쉬기: 발 기준으로 살짝 부풀었다 가라앉는다
		const float Breath = L.MotionBreath * FMath::Sin(UE_TWO_PI * (AnimClock * L.MotionBreathHz + Seed));
		Motion.ScaleY = 1.f + Breath;
		Motion.ScaleX = 1.f - Breath * Half;
	}
	return Motion;
}

int32 AYJJWaveHUD::PickFrame(const FYJJHordeView& Horde, int32 Slot, float* OutSub) const
{
	const FYJJUILayout& L = UI();
	const FYJJTuning& T = YJJData::Tune();
	const FYJJUnitDef& Def = YJJData::Unit(Horde.Type[Slot]);
	// 동작 하나 = 첫 칸 + 칸 수 + 진행(0~1). 칸 안에서 남은 진행은 OutSub (큰 유닛 중간 프레임)
	EYJJAnim Action = EYJJAnim::Idle;
	float Fraction = 0.f;
	if (Horde.Knock[Slot] >= L.AnimDazedImpulse)
	{
		// 세게 밀려 휘청 (헤벌레)
		Action = EYJJAnim::Dazed;
		Fraction = FMath::Frac(AnimClock * L.AnimDazedFps / FMath::Max(AnimFor(Def, Action).Frames, 1) + Horde.WalkPhase[Slot]);
	}
	else if (Horde.AttackAnim[Slot] > 0.f)
	{
		Action = EYJJAnim::Attack;
		Fraction = 1.f - Horde.AttackAnim[Slot] / FMath::Max(Horde.AttackLen[Slot], KINDA_SMALL_NUMBER);
	}
	else if (Horde.Flash[Slot] > 0.f)
	{
		Action = EYJJAnim::Hit;
		Fraction = 1.f - Horde.Flash[Slot] / FMath::Max(T.HitFlashTime, KINDA_SMALL_NUMBER);
	}
	else if (Horde.MoveSpeed[Slot] >= L.AnimIdleSpeed)
	{
		Action = EYJJAnim::Walk;
		Fraction = FMath::Frac(Horde.WalkPhase[Slot]);
	}
	else
	{
		// 숨쉬기: 유닛마다 박자를 조금씩 어긋나게 (걷기 위상을 씨앗으로)
		Fraction = FMath::Frac(AnimClock * L.AnimIdleFps / FMath::Max(AnimFor(Def, Action).Frames, 1) + Horde.WalkPhase[Slot]);
	}
	const FYJJAnimRange& Range = AnimFor(Def, Action);
	const float Scaled = FMath::Clamp(Fraction, 0.f, 1.f) * Range.Frames;
	const int32 Step = FMath::Clamp(FMath::FloorToInt(Scaled), 0, FMath::Max(Range.Frames - 1, 0));
	if (OutSub)
	{
		*OutSub = FMath::Clamp(Scaled - Step, 0.f, 1.f);
	}
	return Range.First + Step;
}

const FYJJAnimRange& AYJJWaveHUD::AnimFor(const FYJJUnitDef& Def, EYJJAnim Action) const
{
	// 큰 유닛 그림을 아직 못 읽었으면 Units.png 의 작은 그림 줄 (예전 공통 배치)로 그린다
	if (Def.BigRow != INDEX_NONE && !BigAtlasFor(Def))
	{
		return FYJJGameDatabase::Get().DefaultAnims[static_cast<int32>(Action)];
	}
	return Def.Anim(Action);
}

void AYJJWaveHUD::DrawDying()
{
	if (!UnitAtlas.Texture || Dying.Num() == 0)
	{
		return;
	}
	// 작은 몸 → 큰 몸 순서로 아틀라스별 배치
	for (int32 Pass = 0; Pass <= BigAtlases.Num(); ++Pass)
	{
		const FYJJAtlas& Atlas = Pass == 0 ? UnitAtlas : BigAtlases[Pass - 1];
		if (!Atlas.Texture)
		{
			continue;
		}
		const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, Atlas.Texture, Dying.Num());
		for (const FYJJDying& Body : Dying)
		{
			const FYJJUnitDef& Def = YJJData::Unit(Body.Type);
			if (&AtlasFor(Def) != &Atlas)
			{
				continue;
			}
			const float Size = Def.DrawSize * Zoom;
			const FVector2f Center = WorldToScreen(Body.Pos - FVector2f(0.f, Body.Height + Def.DrawSize * (UI().FootAnchor - Half)));
			AddQuadRotated(Batch, Center, FVector2f(Size), Body.Angle, Atlas.UV(AnimFor(Def, EYJJAnim::Hit).First, RowFor(Def)), Atlas.CellUV, FLinearColor::White, Body.bFaceLeft);
		}
	}
}

void AYJJWaveHUD::DrawProjectiles()
{
	const FYJJHordeView& Horde = View();
	if (!UnitAtlas.Texture || Horde.Projectiles.Num() == 0)
	{
		return;
	}
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, UnitAtlas.Texture, Horde.Projectiles.Num());
	const int32 Row = FMath::RoundToInt(UI().ProjectileRow);
	const FVector2f Size(UI().ProjectileSize * Zoom);
	for (const FYJJProjectile& Shot : Horde.Projectiles)
	{
		// 포물선: 가는 동안 위로 솟았다가 내려온다 (높이는 거리에 비례)
		const float Total = FVector2f::Distance(Shot.Start, Shot.Aim);
		const float Done = FVector2f::Distance(Shot.Start, Shot.Pos);
		const float T = Total > KINDA_SMALL_NUMBER ? FMath::Clamp(Done / Total, 0.f, 1.f) : 1.f;
		const float Arc = FMath::Min(Total * UI().ArrowArcPerDistance, UI().ArrowArcMax);
		const float Height = FMath::Sin(T * UE_PI) * Arc;
		const float Slope = Total > KINDA_SMALL_NUMBER ? FMath::Cos(T * UE_PI) * UE_PI * Arc / Total : 0.f;
		const FVector2f Dir = (Shot.Aim - Shot.Start).GetSafeNormal();
		const float Angle = FMath::Atan2(Dir.Y - Slope, Dir.X);
		const FVector2f Center = WorldToScreen(Shot.Pos - FVector2f(0.f, Height));
		AddQuadRotated(Batch, Center, Size, Angle, UnitAtlas.UV(Shot.Frame, Row), UnitAtlas.CellUV, FLinearColor::White, false);
	}
}

int32 AYJJWaveHUD::FxFrame(float First, float T) const
{
	const int32 Frames = FMath::Max(FMath::RoundToInt(UI().FxAnimFrames), 1);
	return FMath::RoundToInt(First) + FMath::Clamp(FMath::FloorToInt(T * Frames), 0, Frames - 1);
}

void AYJJWaveHUD::DrawEffects()
{
	const FYJJBattle* Current = Battle();
	if (!FxAtlas.Texture || Current->Effects.Num() == 0)
	{
		return;
	}
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, FxAtlas.Texture, Current->Effects.Num() * EffectQuadsGuess);
	for (const FYJJEffect& Effect : Current->Effects)
	{
		const float T = FMath::Clamp(Effect.Age / FMath::Max(Effect.Life, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const FVector2f Ground = WorldToScreen(Effect.Pos);
		switch (Effect.Kind)
		{
		case EYJJEffectKind::MeteorFall:
		{
			// 떨어질 자리 표시 + 하늘에서 비스듬히 내려오는 운석
			const float RingSize = Effect.Radius * 2.f * Zoom * FMath::Lerp(UI().AimRingStart, 1.f, T);
			AddQuad(Batch, Ground - FVector2f(RingSize * Half), FVector2f(RingSize), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(YJJUI::Bad, T), false);
			const FVector2f Sky = Effect.Pos + FVector2f(UI().MeteorOffsetX, -UI().MeteorFallHeight) * (1.f - T);
			const float Size = UI().MeteorDrawSize * Zoom;
			const float Angle = FMath::Atan2(UI().MeteorFallHeight, -UI().MeteorOffsetX);
			AddQuadRotated(Batch, WorldToScreen(Sky), FVector2f(Size), Angle, FxAtlas.UV(FMath::RoundToInt(UI().FxMeteor)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		case EYJJEffectKind::MeteorBlast:
		{
			const float Size = Effect.Radius * 2.f * Zoom * FMath::Lerp(UI().BlastStartScale, UI().BlastEndScale, T);
			AddQuad(Batch, Ground - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxBlast)), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, 1.f - T), false);
			break;
		}
		case EYJJEffectKind::Rally:
		{
			const float Size = Effect.Radius * Zoom * T * 2.f;
			AddQuad(Batch, Ground - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(YJJUI::Highlight, 1.f - T), false);
			break;
		}
		case EYJJEffectKind::Rescue:
		{
			const float Size = Effect.Radius * Zoom * FMath::Lerp(UI().DustStartScale, UI().DustEndScale, T);
			AddQuad(Batch, Ground - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(YJJUI::Good, 1.f - T), false);
			break;
		}
		case EYJJEffectKind::Raise:
		{
			const float Size = Effect.Radius * Zoom * FMath::Lerp(UI().DustStartScale, UI().DustEndScale, T);
			AddQuad(Batch, Ground - FVector2f(Size * Half, Size * UI().PlotAnchor), FVector2f(Size), FxAtlas.UV(FxFrame(UI().FxDustFirst, T)), FxAtlas.CellUV, YJJUI::PerkKeystone, false);
			break;
		}
		case EYJJEffectKind::Burn:
		{
			// 불꽃 몇 개가 원 안에서 일렁인다. 끝날 즈음 사그라진다
			const int32 Flames = FMath::RoundToInt(UI().BurnFlames);
			const float Fade = FMath::Clamp((1.f - T) / FMath::Max(UI().BurnFadeShare, KINDA_SMALL_NUMBER), 0.f, 1.f);
			for (int32 Index = 0; Index < Flames; ++Index)
			{
				const float Angle = Index * UE_TWO_PI / Flames + Index;
				const float Ring = Effect.Radius * UI().BurnSpread * ((Index % 2) ? 1.f : Half);
				const FVector2f Pos = Effect.Pos + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle) * UI().GroundSquash) * Ring;
				const float Flicker = 1.f + UI().BurnFlicker * FMath::Sin(Effect.Age * UI().BurnFlickerSpeed + Index * UI().BurnFlickerPhase);
				const float Size = Effect.Radius * UI().BurnFlameScale * Flicker * Zoom;
				AddQuad(Batch, WorldToScreen(Pos) - FVector2f(Size * Half, Size), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxFlame)), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, Fade), (Index % 2) != 0);
			}
			break;
		}
		case EYJJEffectKind::Promote:
		{
			// 금빛 빛줄기가 돌며 떠올랐다 사라진다
			const float Size = Effect.Radius * Zoom * FMath::Lerp(UI().DustStartScale, 1.f, T);
			const FVector2f Center = WorldToScreen(Effect.Pos - FVector2f(0.f, UI().PromoteRise * T));
			AddQuadRotated(Batch, Center, FVector2f(Size), T * UI().BoneSpin, FxAtlas.UV(FMath::RoundToInt(UI().FxPromote)), FxAtlas.CellUV, YJJUI::WithAlpha(YJJUI::Highlight, 1.f - T * T), false);
			break;
		}
		case EYJJEffectKind::SmackFall:
		{
			// 머리 위에서 국자가 휘둘러 내려온다 (끝에 쾅: 판이 먼지·고리를 만든다)
			const float Size = UI().SmackDrawSize * Zoom;
			const float Angle = FMath::Lerp(UI().SmackStartAngle, 0.f, T * T);
			const FVector2f Pivot = Ground - FVector2f(0.f, Size * Half);
			AddQuadRotated(Batch, Pivot, FVector2f(Size), Angle, FxAtlas.UV(FMath::RoundToInt(UI().FxLadle)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		case EYJJEffectKind::Slash:
		{
			// 붓으로 휙 그은 초승달이 휘두른 쪽으로 펼쳐지고, 맞은 자리에 먹 튀김이 터진다
			const float Size = Effect.Radius * UI().SlashScale * Zoom;
			const FVector2f Center = Ground - FVector2f(0.f, Effect.Radius * UI().SlashLift * Zoom);
			AddQuadRotated(Batch, Center, FVector2f(Size), 0.f, FxAtlas.UV(FxFrame(UI().FxSlashFirst, T)), FxAtlas.CellUV, FLinearColor::White, Effect.Power < 0.f);
			const float Burst = Effect.Radius * UI().ImpactScale * Zoom;
			AddQuadRotated(Batch, Center, FVector2f(Burst), 0.f, FxAtlas.UV(FxFrame(UI().FxImpactFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		case EYJJEffectKind::SkillWarn:
		{
			// 쓸어 버릴 원: 바깥 원은 그대로, 안쪽 원이 차오른다 (다 차면 쾅). 보스는 빨강, 아군은 금색
			const FLinearColor Color = Effect.Side < 0.f ? YJJUI::Bad : YJJUI::Highlight;
			const float Full = Effect.Radius * 2.f * Zoom;
			AddQuad(Batch, Ground - FVector2f(Full * Half), FVector2f(Full), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(Color, UI().SkillWarnAlpha), false);
			const float Inner = Full * T;
			AddQuad(Batch, Ground - FVector2f(Inner * Half), FVector2f(Inner), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(Color, FMath::Lerp(UI().SkillWarnFillAlpha, 1.f, T)), false);
			break;
		}
		case EYJJEffectKind::SkillBlast:
		{
			const FLinearColor Color = Effect.Side < 0.f ? YJJUI::Bad : YJJUI::Highlight;
			const float Open = FMath::Sqrt(T);
			const float Size = Effect.Radius * 2.f * Zoom * FMath::Lerp(UI().SkillBlastStart, UI().SkillBlastEnd, Open);
			AddQuad(Batch, Ground - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(Color, 1.f - T), false);
			AddQuadRotated(Batch, Ground, FVector2f(Size * UI().SkillBlastImpact), 0.f, FxAtlas.UV(FxFrame(UI().FxImpactFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		case EYJJEffectKind::Spark:
		{
			// 난전 불꽃: 자리마다 다른 각도로 툭 터졌다 사라진다
			const float Size = Effect.Radius * Zoom * FMath::Lerp(UI().SparkStartScale, 1.f, FMath::Sqrt(T));
			const float Angle = FMath::Frac((Effect.Pos.X + Effect.Pos.Y) * SparkAngleSeed) * FullTurn;
			AddQuadRotated(Batch, Ground - FVector2f(0.f, Effect.Radius * UI().SparkLift * Zoom), FVector2f(Size), Angle, FxAtlas.UV(FxFrame(UI().FxImpactFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		case EYJJEffectKind::Build:
		{
			const float Size = Effect.Radius * Zoom * FMath::Lerp(UI().DustStartScale, UI().DustEndScale, T);
			AddQuad(Batch, Ground - FVector2f(Size * Half, Size * UI().PlotAnchor), FVector2f(Size), FxAtlas.UV(FxFrame(UI().FxDustFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		}
	}
}

void AYJJWaveHUD::DrawSpellAim()
{
	if (AimingSpell == INDEX_NONE || !FxAtlas.Texture || IsMouseOverUI())
	{
		return;
	}
	const EYJJSpell Spell = static_cast<EYJJSpell>(AimingSpell);
	const FYJJSpellStats Stats = Battle()->SpellNow(Spell);
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, FxAtlas.Texture, EffectQuadsGuess);
	const FLinearColor Color = YJJUI::WithAlpha(YJJUI::Highlight, UI().AimAlpha);
	const float Size = Stats.Radius * 2.f * Zoom;
	AddQuad(Batch, MouseScreen() - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, Color, false);
}

// ---------------------------------------------------------------------------------------------
// 좌표

FVector2f AYJJWaveHUD::MouseScreen() const
{
	if (bTouchPointer)
	{
		return TouchPos;
	}
	float X = 0.f;
	float Y = 0.f;
	if (PlayerOwner && PlayerOwner->GetMousePosition(X, Y))
	{
		return FVector2f(X, Y);
	}
	return ScreenSize * Half;
}

FVector2f AYJJWaveHUD::ToVirtual(const FVector2f& Screen) const
{
	return (Screen - ViewOffset) / ViewScale;
}

FVector2f AYJJWaveHUD::WorldToVirtual(const FVector2f& World) const
{
	return ToVirtual(WorldToScreen(World));
}

int32 AYJJWaveHUD::PlotAt(const FVector2f& World) const
{
	const FYJJBattle* Current = Battle();
	const float Pick = UI().PlotPickRadius;
	for (int32 PlotIndex = 0; PlotIndex < Current->Plots.Num(); ++PlotIndex)
	{
		// 칸 좌표는 건물 발밑. 눈에 보이는 건물 몸통 가운데로 판정한다
		const FVector2f Body = Current->Plots[PlotIndex].Pos - FVector2f(0.f, UI().PlotPickLift);
		if (FVector2f::DistSquared(Body, World) <= Pick * Pick)
		{
			return PlotIndex;
		}
	}
	return INDEX_NONE;
}
