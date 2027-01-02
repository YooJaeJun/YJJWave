// 전장 그리기: 바닥 → 진지·성벽 → 그림자 → 유닛 → 날아가는 시체 → 투사체 → 연출
#include "Audio/YJJAudio.h"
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
	DrawDecor();
	DrawScorches();
	DrawBurnGround();
	DrawAssaultTint();
	DrawChargeLanes();
	DrawCamp();
	DrawWall();
	DrawBlockers();
	DrawFrontLines();
	DrawEliteAuras();
	DrawPickedRing();
	DrawDying(true);
	DrawUnits();
	DrawWallBar();
	DrawDying(false);
	DrawProjectiles();
	DrawEffects();
	DrawPourPots();
	DrawPotAim();
	DrawSpellAim();
	DrawUnitBars();
	DrawMezMarks();
	DrawHeroOrder();
}

void AYJJWaveHUD::DrawScorches()
{
	if (!FxAtlas.Texture || Scorches.Num() == 0)
	{
		return;
	}
	// 바닥 바로 위 (유닛 아래): ScorchHold 동안 그대로, ScorchFade 동안 옅어진다
	const FYJJQuadBatch Batch = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, Scorches.Num());
	const int32 Cell = FMath::RoundToInt(UI().FxScorch);
	for (const FYJJScorch& Scorch : Scorches)
	{
		const float Fade = (Scorch.Age - UI().ScorchHold) / FMath::Max(UI().ScorchFade, KINDA_SMALL_NUMBER);
		const float Alpha = 1.f - FMath::Clamp(Fade, 0.f, 1.f);
		AddQuadRotated(Batch, WorldToScreen(Scorch.Pos), FVector2f(Scorch.Size * Zoom), Scorch.Angle, FxAtlas.UV(Cell), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, Alpha), false);
	}
}

void AYJJWaveHUD::DrawBurnGround()
{
	Flames.Reset();
	const FYJJBattle* Current = Battle();
	if (!FxAtlas.Texture || Current->Effects.Num() == 0)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, FxAtlas.Texture, Current->Effects.Num());
	const int32 Count = FMath::RoundToInt(L.BurnFlames);
	const int32 Frames = FMath::Max(FMath::RoundToInt(L.FxFlameFrames), 1);
	for (const FYJJEffect& Effect : Current->Effects)
	{
		if (Effect.Kind == EYJJEffectKind::Puddle)
		{
			// 떨어진 그릇 하나가 서 있고 (병사와 앞뒤로 겹친다) 둘레로 짜장이 퍼진다
			const float Left = (1.f - Effect.Age / FMath::Max(Effect.Life, KINDA_SMALL_NUMBER)) / FMath::Max(L.BurnFadeShare, KINDA_SMALL_NUMBER);
			const float Spread = FMath::Min(Effect.Age / FMath::Max(L.PuddleSpreadTime, KINDA_SMALL_NUMBER), 1.f);
			const FVector2f Size = FVector2f(1.f, L.GroundSquash) * Effect.Radius * Twice * FMath::Lerp(L.PuddleStart, 1.f, FMath::Sqrt(Spread)) * Zoom;
			AddQuad(Batch, WorldToScreen(Effect.Pos) - Size * Half, Size, FxAtlas.UV(FMath::RoundToInt(L.FxPuddle)), FxAtlas.CellUV, YJJUI::WithAlpha(FLinearColor::White, FMath::Clamp(Left, 0.f, 1.f)), false);
			FYJJFlame& Bowl = Flames.AddDefaulted_GetRef();
			Bowl.Foot = Effect.Pos;
			Bowl.Size = L.BowlDrawSize * FMath::Clamp(Left, 0.f, 1.f);
			Bowl.Cell = FMath::RoundToInt(L.FxBowl);
			continue;
		}
		if (Effect.Kind != EYJJEffectKind::Burn)
		{
			continue;
		}
		// 확 일어났다가 끝 무렵 땅으로 잦아든다
		const float T = FMath::Clamp(Effect.Age / FMath::Max(Effect.Life, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const float Strength = FMath::Min3(1.f, T / FMath::Max(L.BurnGrowShare, KINDA_SMALL_NUMBER), (1.f - T) / FMath::Max(L.BurnFadeShare, KINDA_SMALL_NUMBER));
		const FVector2f GroundSize = FVector2f(1.f, L.GroundSquash) * Effect.Radius * L.BurnGroundScale * Zoom;
		AddQuad(Batch, WorldToScreen(Effect.Pos) - GroundSize * Half, GroundSize, FxAtlas.UV(FMath::RoundToInt(L.FxEmber)), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, Strength), false);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Angle = Index * GoldenTurn;
			const float Ring = Effect.Radius * L.BurnSpread * FMath::Sqrt((Index + Half) / Count);
			FYJJFlame& Flame = Flames.AddDefaulted_GetRef();
			Flame.Foot = Effect.Pos + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle) * L.GroundSquash) * Ring;
			Flame.Size = Effect.Radius * L.BurnFlameScale * (1.f + L.BurnFlameVary * FMath::Sin(Index * Index + Angle)) * Strength;
			Flame.Cell = FMath::RoundToInt(L.FxFlame) + (FMath::FloorToInt(Effect.Age * L.BurnFlickerSpeed) + Index) % Frames;
			Flame.bFlip = Index % Alternate != 0;
		}
	}
}

void AYJJWaveHUD::DrawFlame(const FYJJFlame& Flame)
{
	const float Size = Flame.Size * Zoom;
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, FxAtlas.Texture, 1);
	AddQuad(Batch, WorldToScreen(Flame.Foot) - FVector2f(Size * Half, Size * UI().BurnFoot), FVector2f(Size), FxAtlas.UV(Flame.Cell), FxAtlas.CellUV, FLinearColor::White, Flame.bFlip);
}

void AYJJWaveHUD::DrawAssaultTint()
{
	const FYJJBattle* Current = Battle();
	// 예고 동안은 숨 쉬듯 깜빡이고, 몰려오는 동안은 그대로 붉다
	const float Alpha = Current->AssaultLeft > 0.f ? UI().AssaultTint : (Current->AssaultWarn > 0.f ? UI().AssaultTint * (Half + Half * FMath::Sin(AnimClock * UI().GlowSpeed)) : 0.f);
	if (Alpha <= 0.f)
	{
		return;
	}
	const FVector2f TopLeft = WorldToScreen(FVector2f::ZeroVector);
	const FVector2f Size = FVector2f(Current->FieldWidth, Current->FieldHeight) * Zoom;
	FCanvasTileItem Tint(FVector2D(TopLeft.X, TopLeft.Y), FVector2D(Size.X, Size.Y), YJJUI::WithAlpha(YJJUI::Bad, Alpha));
	Tint.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tint);
}

void AYJJWaveHUD::DrawEliteAuras()
{
	const FYJJUILayout& L = UI();
	if (!FxAtlas.Texture)
	{
		return;
	}
	const FYJJQuadBatch Auras = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, View().Bars.Num());
	for (const FYJJUnitBar& Bar : View().Bars)
	{
		const FYJJUnitDef& Def = YJJData::Unit(Bar.Type);
		if (Def.Rank != EYJJRank::Elite && Def.Rank != EYJJRank::MiniBoss)
		{
			continue;
		}
		const FVector2f Feet = WorldToScreen(Bar.Pos);
		const float W = Def.DrawSize * Zoom * L.EliteAuraScale;
		const FVector2f Size(W, W * L.BuildingShadowHeight);
		AddQuad(Auras, Feet - Size * Half, Size, FxAtlas.UV(FMath::RoundToInt(L.FxShadow)), FxAtlas.CellUV, YJJUI::WithAlpha(YJJUI::Bad, L.EliteAuraAlpha), false);
	}
}

void AYJJWaveHUD::DrawPickedRing()
{
	// 고른 유닛 발밑 고리 (아군 초록·적 빨강). 유닛 아래에 깔린다
	if (!bUnitInfoOpen || !FxAtlas.Texture || Battle()->bGameOver)
	{
		return;
	}
	const int32 Slot = SelectedSlot();
	if (Slot == INDEX_NONE)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJHordeView& Units = View();
	const FYJJUnitDef& Def = YJJData::Unit(Units.Type[Slot]);
	const bool bMine = Units.Team[Slot] == static_cast<uint8>(EYJJTeam::Player);
	const float Width = Def.DrawSize * Zoom * L.PickRingScale;
	const FVector2f Size(Width, Width * L.BuildingShadowHeight);
	const FYJJQuadBatch Batch = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, 1);
	AddQuad(Batch, WorldToScreen(Units.Pos[Slot]) - Size * Half, Size, FxAtlas.UV(FMath::RoundToInt(L.FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(bMine ? YJJUI::Good : YJJUI::Bad, L.PickRingAlpha), false);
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
	for (const EYJJTeam Team : FrontTeams)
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
		const float Piece = Radius.X * Twice * L.RockPieceSize;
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
			const float W = FMath::Max(Radius.X * Twice * L.RockWidthPad * Across, Piece * L.RockSizeMin);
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

void AYJJWaveHUD::DrawDecor()
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const TConstArrayView<FYJJDecorPlace> Places = YJJData::DecorPlaces();
	const TConstArrayView<FYJJDecorDef> Decors = YJJData::Decors();
	if (DecorPokedAt.Num() != Places.Num())
	{
		DecorPokedAt.Init(-BIG_NUMBER, Places.Num());
		DecorPokes.Init(0, Places.Num());
	}
	const int32 Hover = (!bTreeOpen && !IsMouseOverUI() && AimingSpell == INDEX_NONE && !bAimPot) ? DecorAt(ScreenToWorld(MouseScreen())) : INDEX_NONE;
	// 소품 그림마다 한 묶음 (위에서 아래 순서는 표에 적은 순서를 따른다)
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		const FYJJDecorPlace& Place = Places[Index];
		if (Place.Stage != Current->Stage)
		{
			continue;
		}
		const FYJJDecorDef& Def = Decors[Place.Decor];
		UTexture2D* Sheet = DecorSheet(Def.Sheet);
		if (!Sheet || L.DecorCellPixels <= 0.f)
		{
			continue;
		}
		const int32 Cols = FMath::Max(1, FMath::FloorToInt(Sheet->GetSizeX() / L.DecorCellPixels));
		const int32 Rows = FMath::Max(1, FMath::FloorToInt(Sheet->GetSizeY() / L.DecorCellPixels));
		const FVector2f CellUV(1.f / Cols, 1.f / Rows);
		const FVector2f UV0((Def.Cell % Cols) * CellUV.X, (Def.Cell / Cols) * CellUV.Y);
		float Size = Def.Size * Place.Scale;
		FVector2f Feet = Place.Pos;
		float Angle = Def.Sway * FMath::Sin(AnimClock * L.DecorSwaySpeed + Index);
		float Squash = 1.f;
		float Alpha = 1.f;
		bool bFlip = Place.bFlip;
		// 누른 반응 (전투와 상관없는 장난)
		const float Since = AnimClock - DecorPokedAt[Index];
		const bool bAngry = L.DecorAngryTaps > 0 && DecorPokes[Index] >= L.DecorAngryTaps;
		const float PokeTime = L.DecorPokeTime * (bAngry ? L.DecorAngryHops : 1);
		const float T = FMath::Clamp(Since / FMath::Max(PokeTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
		if (Since >= 0.f && Since < (Def.Touch == EYJJDecorTouch::Fly ? L.DecorFlyTime : PokeTime))
		{
			switch (Def.Touch)
			{
			case EYJJDecorTouch::Hop:
			{
				const int32 Hops = bAngry ? L.DecorAngryHops : 1;
				Feet.Y -= FMath::Abs(FMath::Sin(T * Hops * UE_PI)) * Size * L.DecorHopHeight;
				Squash = 1.f + FMath::Sin(T * Hops * FullTurn) * L.DecorHopHeight * Half;
				break;
			}
			case EYJJDecorTouch::Shake:
				Angle += FMath::Sin(Since * L.DecorShakeSpeed) * L.DecorShakeAngle * (1.f - T) * (bAngry ? Twice : 1.f);
				break;
			case EYJJDecorTouch::Spin:
			{
				// 세로 축으로 핑그르르: 폭이 줄었다 뒤집혀 다시 넓어진다
				const float Turn = FMath::Cos(T * FullTurn * (bAngry ? L.DecorAngryHops : 1));
				Squash = FMath::Max(FMath::Abs(Turn), KINDA_SMALL_NUMBER);
				bFlip = Turn < 0.f ? !bFlip : bFlip;
				break;
			}
			case EYJJDecorTouch::Fly:
			{
				// 날아가 사라졌다가 같은 자리에 살며시 다시 나타난다
				const float FlyT = Since / FMath::Max(L.DecorFlyTime, KINDA_SMALL_NUMBER);
				const float Away = FMath::Clamp(FlyT / FMath::Max(L.DecorFlyAway, KINDA_SMALL_NUMBER), 0.f, 1.f);
				const float Back = FMath::Clamp((FlyT - (1.f - L.DecorFlyAway)) / FMath::Max(L.DecorFlyAway, KINDA_SMALL_NUMBER), 0.f, 1.f);
				Feet += FVector2f(Place.bFlip ? -1.f : 1.f, -1.f) * L.DecorFlyDist * FMath::Square(Away) * (1.f - Back);
				Alpha = FlyT < Half ? 1.f - Away : Back;
				break;
			}
			default:
				break;
			}
		}
		const FLinearColor Tint = FMath::Lerp(FLinearColor(L.ArtTintR, L.ArtTintG, L.ArtTintB, 1.f), FLinearColor::White, Index == Hover ? L.DecorHoverGlow : 0.f);
		const FVector2f Box = FVector2f(Size * Squash, Size / Squash) * Zoom;
		// 발을 축으로 기운다: 가운데 = 발 + 위로 반 칸을 돌린 자리
		const FVector2f Up(FMath::Sin(Angle) * Box.Y * Half, -FMath::Cos(Angle) * Box.Y * Half);
		const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, Sheet, 1);
		AddQuadRotated(Batch, WorldToScreen(Feet) + Up, Box, Angle, UV0, CellUV, YJJUI::WithAlpha(Tint, Alpha), bFlip);
	}
}

int32 AYJJWaveHUD::DecorAt(const FVector2f& World) const
{
	const FYJJBattle* Current = Battle();
	const TConstArrayView<FYJJDecorPlace> Places = YJJData::DecorPlaces();
	const TConstArrayView<FYJJDecorDef> Decors = YJJData::Decors();
	// 앞(아래)에 놓인 것부터 본다
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		const FYJJDecorPlace& Place = Places[Index];
		const FYJJDecorDef& Def = Decors[Place.Decor];
		const float Size = Def.Size * Place.Scale;
		const bool bInside = FMath::Abs(World.X - Place.Pos.X) <= Size * Half && World.Y <= Place.Pos.Y && World.Y >= Place.Pos.Y - Size;
		if (Place.Stage == Current->Stage && Def.Touch != EYJJDecorTouch::None && bInside && (Best == INDEX_NONE || Place.Pos.Y > Places[Best].Pos.Y))
		{
			Best = Index;
		}
	}
	return Best;
}

void AYJJWaveHUD::PokeDecor(int32 Place)
{
	if (!DecorPokedAt.IsValidIndex(Place))
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJDecorDef& Def = YJJData::Decors()[YJJData::DecorPlaces()[Place].Decor];
	const float Since = AnimClock - DecorPokedAt[Place];
	// 날아간 새는 돌아올 때까지 못 누른다. 반응이 끝나기 전에 또 누르면 연달아 센다
	if (Def.Touch == EYJJDecorTouch::Fly && Since < L.DecorFlyTime)
	{
		return;
	}
	const bool bAngry = L.DecorAngryTaps > 0 && DecorPokes[Place] >= L.DecorAngryTaps;
	DecorPokes[Place] = bAngry ? 1 : (Since < L.DecorPokeTime * Twice ? DecorPokes[Place] + 1 : 1);
	DecorPokedAt[Place] = AnimClock;
	if (!Def.Sound.IsNone())
	{
		FYJJAudio::Play(this, Def.Sound);
	}
}

void AYJJWaveHUD::DrawWall()
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	WallPieces.Reset();
	for (int32 Castle = 0; Castle < YJJCastle::Count; ++Castle)
	{
		// 밑동 = 땅을 차지하는 타원의 아래 끝: 그보다 아래에 선 유닛만 성 앞에 보인다
		WallPieces.Add({ Current->Horde.CastlePos(Castle) + FVector2f(0.f, YJJData::Tune().CastleHalfH), Castle });
	}
	if (!FxAtlas.Texture)
	{
		return;
	}
	const float W = L.CastleDrawH * L.CastleAspect * Zoom;
	const FVector2f Size(W * L.CastleShadowW, W * L.CastleShadowH);
	const FYJJQuadBatch Shadows = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, WallPieces.Num());
	for (const FYJJWallPiece& Piece : WallPieces)
	{
		AddQuad(Shadows, WorldToScreen(Piece.Feet) + FVector2f(W * L.CastleShadowShift, 0.f) - Size * Half, Size, FxAtlas.UV(FMath::RoundToInt(L.FxShadow)), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, L.CastleShadowAlpha), false);
	}
}

void AYJJWaveHUD::DrawWallPiece(const FYJJWallPiece& Piece)
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	if (!CastleTexture)
	{
		return;
	}
	const float HP = Current->CastleHP[Piece.Castle];
	const int32 Cell = HP <= 0.f ? CastleRuin : HP < Current->CastleMaxHP() * L.CastleHurtShare ? CastleHurt : CastleWhole;
	const float Flash = HP > 0.f ? Current->CastleFlash[Piece.Castle] / FMath::Max(YJJData::Tune().WallFlashTime, KINDA_SMALL_NUMBER) : 0.f;
	const FVector2f Size = FVector2f(L.CastleAspect, 1.f) * L.CastleDrawH * Zoom;
	const FVector2f Feet = WorldToScreen(Piece.Feet);
	const FVector2f CellUV(1.f / static_cast<float>(NumCastleArt), 1.f);
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, CastleTexture, 1);
	AddQuad(Batch, FVector2f(Feet.X - Size.X * Half, Feet.Y - Size.Y * L.CastleAnchor), Size, FVector2f(Cell * CellUV.X, 0.f), CellUV, FMath::Lerp(FLinearColor::White, YJJUI::HitTint, Flash), false);
}

void AYJJWaveHUD::DrawWallBar()
{
	// 성 지붕 위 식당 종이표: 왼쪽 빨간 칸에 '성', 오른쪽에 남은 체력과 가는 줄
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const float W = L.CastleTagW;
	const float H = L.CastleTagH;
	const float Line = L.ShopFrame;
	for (const FYJJWallPiece& Piece : WallPieces)
	{
		const float HP = Current->CastleHP[Piece.Castle];
		if (HP <= 0.f)
		{
			continue;
		}
		const FVector2f Roof = WorldToVirtual(Piece.Feet - FVector2f(0.f, L.CastleDrawH * L.CastleAnchor));
		const float X = Roof.X - W * Half;
		const float Y = Roof.Y - L.CastleTagGap - H;
		const float Share = HP / FMath::Max(Current->CastleMaxHP(), KINDA_SMALL_NUMBER);
		DrawBox(X - Line, Y - Line, W + Line * Twice, H + Line * Twice, YJJUI::ShopInk);
		DrawBox(X, Y, W, H, YJJUI::ShopPaper);
		DrawBox(X, Y, L.CastleTagHeadW, H, YJJUI::ShopRed);
		DrawLabelCentered(YJJLoc::Get(TEXT("UI.Castle")), X + L.CastleTagHeadW * Half, Y + H * Half, L.CastleTagText, YJJUI::ShopPaper, L.CastleTagHeadW - Line * Twice);
		const float InX = X + L.CastleTagHeadW + L.CastleTagPad;
		const float InW = W - L.CastleTagHeadW - L.CastleTagPad * Twice;
		const float BarY = Y + H - L.CastleTagPad - L.CastleTagBarH;
		DrawLabelCentered(FormatCount(FMath::CeilToFloat(HP)), InX + InW * Half, (Y + BarY) * Half, L.CastleTagText, YJJUI::ShopInk, InW);
		DrawThinBar(InX, BarY, InW, L.CastleTagBarH, Share, Share < L.CastleHurtShare ? YJJUI::ShopRed : YJJUI::ShopInk, YJJUI::ShopPaper2);
	}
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
		const float Rise = L.CoinPopJump * (ParabolaPeak * T * (1.f - T)) + L.CoinPopFloat * T;
		const FVector2f At = WorldToVirtual(Pop.Pos + FVector2f(Pop.Side * L.CoinPopDrift * T, -Rise));
		const float Alpha = FMath::Clamp((1.f - T) / FMath::Max(L.CoinPopFade, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const float Size = L.CoinPopSize;
		DrawIcon(FMath::RoundToInt(L.UiCoin), At.X - Size, At.Y - Size * Half, Size, YJJUI::WithAlpha(FLinearColor::White, Alpha));
		DrawLabelLeftMiddle(YJJLoc::Format(TEXT("UI.CoinPop"), { Pop.Value }), At.X + L.CoinPopGap, At.Y, L.SmallText, YJJUI::WithAlpha(YJJUI::Gold, Alpha), 0.f);
	}
}

void AYJJWaveHUD::DrawWaveButton()
{
	const TGuardValue<bool> Style(bShopStyle, true);
	// 화면 오른쪽 위: 때가 되면 "다음 웨이브" 버튼이 뜬다. 누르면 바로, 안 누르면 게이지가 다 찰 때 저절로
	const FYJJBattle* Current = Battle();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (Current->bGameOver || bTreeOpen || (Mode && Mode->CutsceneLine()) || !Current->CanCallWave())
	{
		bWaveCallHeld = false;
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJTuning& T = YJJData::Tune();
	// 화면 오른쪽 위 식권: 빨간 칸에 다음 번호, 옆에 지금 부르면 받는 금화와 남은 시간 줄
	const float Pad = L.ShopPad;
	const float W = L.ShopWaveW;
	const float H = L.ShopWaveH;
	const float X = VirtualW - L.ShopTagRight - W;
	const float Y = L.ShopWaveY;
	AddButton(EButton::CallWave, 0, X, Y, W, H);
	const bool bHover = HoverButton(EButton::CallWave);
	const float Glow = Half + Half * FMath::Sin(AnimClock * L.GlowSpeed);
	DrawSlip(X, Y, W, H, YJJUI::ShopPaper);
	DrawBox(X, Y, L.ShopWaveNoW, H - L.ShopTear, FMath::Lerp(YJJUI::ShopRed, YJJUI::ShopRedHot, bHover ? 1.f : Glow));
	DrawLabelCentered(FString::FromInt(Current->Level + 1), X + L.ShopWaveNoW * Half, Y + (H - L.ShopTear) * Half, L.ShopWaveNo, YJJUI::ShopPaper, L.ShopWaveNoW - L.ShopTear * Twice);
	const float TX = X + L.ShopWaveNoW + Pad;
	const float TW = X + W - Pad - TX;
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.NextWave")), TX, Y + L.ShopWaveNameY, L.ShopWaveName, YJJUI::ShopInk, 0.f, TW);
	const float Left = FMath::Max(Current->WaveDuration() - Current->LevelTime, 0.f);
	DrawLabelLeftMiddle(YJJLoc::Format(TEXT("UI.CallWaveGold"), { FMath::RoundToInt(Left * T.WaveCallGold) }), TX, Y + L.ShopWaveNoteY, L.ShopWaveNote, YJJUI::ShopDim, 0.f, TW);
	// 다 차면 저절로 시작
	DrawThinBar(TX, Y + L.ShopWaveBarY, TW, L.ShopWaveBar, Current->LevelTime / FMath::Max(Current->WaveDuration(), KINDA_SMALL_NUMBER), YJJUI::ShopRed, YJJUI::ShopPaper2);
	if (bHover)
	{
		DrawRing(X, Y, W, H - L.ShopTear, L.ShopHoverW, YJJUI::ShopRed);
	}
	// 마우스를 올리면, 손가락이면 꾹 누르고 있으면 길별 적
	const bool bTouchHold = bTouchPointer && bWaveCallHeld && AnimClock - WaveCallPressTime >= L.LongPressTime;
	if (bHover && (!bTouchPointer || bTouchHold))
	{
		DrawWaveInfo(X + W * Half, Y + H + L.CardGap);
	}
}

void AYJJWaveHUD::DrawWaveInfo(float CenterX, float Top)
{
	// 길마다 한 줄: 길 이름 + 적 그림 × 마리 수 (한꺼번에 오는 무리 + 게이지 동안 나오는 수)
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const int32 Next = Current->Level;
	if (!Current->StageDef().Waves.IsValidIndex(Next))
	{
		return;
	}
	const FYJJWaveLevel& Wave = Current->StageDef().Waves[Next];
	const float Span = Wave.Duration > 0.f ? Wave.Duration : L.WaveInfoSpan;
	TArray<TPair<int32, int32>> Rows[YJJLane::Count];
	int32 MostItems = 0;
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		for (const FYJJWaveSpawn& Spawn : Wave.Spawns)
		{
			if (Spawn.Lane != INDEX_NONE && Spawn.Lane != Lane)
			{
				continue;
			}
			const int32 Count = FMath::RoundToInt(Spawn.Rate * Span + Spawn.Burst);
			if (Count <= 0)
			{
				continue;
			}
			TPair<int32, int32>* Same = Rows[Lane].FindByPredicate([&Spawn](const TPair<int32, int32>& Item) { return Item.Key == Spawn.Unit; });
			if (Same)
			{
				Same->Value += Count;
			}
			else
			{
				Rows[Lane].Emplace(Spawn.Unit, Count);
			}
		}
		MostItems = FMath::Max(MostItems, Rows[Lane].Num());
	}
	const float Pad = L.TextPad;
	const FString Title = YJJLoc::Get(TEXT("UI.WaveInfo"));
	float TitleW = 0.f;
	MakeFont(Title, L.SmallText, 1.f, 0.f, TitleW);
	const float Item = L.PreviewIcon + L.PreviewCountW;
	const float NameW = L.WaveInfoLaneW;
	const float W = FMath::Max(TitleW, NameW + MostItems * Item) + Pad * Twice;
	const float H = Pad * Twice + L.SmallText + L.PreviewGap + YJJLane::Count * L.PreviewIcon;
	const float X = FMath::Min(CenterX - W * Half, VirtualW - L.ShopTagRight - W);
	DrawPanel(X, Top, W, H, YJJUI::PanelTint);
	DrawLabel(Title, X + W * Half, Top + Pad, L.SmallText, YJJUI::ShopPink, Half);
	for (int32 Lane = 0; Lane < YJJLane::Count; ++Lane)
	{
		const float RowY = Top + Pad + L.SmallText + L.PreviewGap + Lane * L.PreviewIcon;
		DrawLabelLeftMiddle(YJJLoc::Get(LaneKeys[Lane]), X + Pad, RowY + L.PreviewIcon * Half, L.SmallText, YJJUI::ShopDimPaper, 0.f);
		for (int32 Index = 0; Index < Rows[Lane].Num(); ++Index)
		{
			const FYJJUnitDef& Def = YJJData::Unit(Rows[Lane][Index].Key);
			const float IX = X + Pad + NameW + Index * Item;
			DrawUnitSprite(Rows[Lane][Index].Key, IX + L.PreviewIcon * Half, RowY + L.PreviewIcon * L.FootAnchor, L.PreviewIcon, true);
			DrawLabelLeftMiddle(YJJLoc::Format(TEXT("UI.PreviewCount"), { Rows[Lane][Index].Value }), IX + L.PreviewIcon, RowY + L.PreviewIcon * Half, L.SmallText, Def.bBoss || Def.Rank != EYJJRank::Normal ? YJJUI::ShopHot : YJJUI::ShopPaper, 0.f);
		}
	}
}

void AYJJWaveHUD::DrawBoilRow(float X, float W, float NameX)
{
	// 솥 칸 오른쪽 한 줄과 그 아래 한 줄: 적을 몰아 잡으면 불이 세진다 (보글보글 → 팔팔 → Fever). 단계 이름 · 끓기 막대 / 지금 받는 효과
	const FYJJBattle* Current = Battle();
	const TConstArrayView<FYJJBoilStage> Stages = YJJData::Boil();
	if (!Current || !Stages.IsValidIndex(Current->BoilStage))
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJTuning& T = YJJData::Tune();
	const FYJJBoilStage& Stage = Stages[Current->BoilStage];
	const bool bFever = Current->FeverLeft > 0.f;
	const float Pulse = bFever ? 1.f + L.BoilFeverPulse * FMath::Abs(FMath::Sin(UE_PI * L.BoilFeverHz * AnimClock)) : 1.f;
	// 끓을수록 종이색에서 붉게
	const FLinearColor Color = FMath::Lerp(YJJUI::ShopPaper2, YJJUI::ShopHot, static_cast<float>(Current->BoilStage) / FMath::Max(Stages.Num() - 1, 1));
	const float Right = X + W;
	const float RowY = L.ShopPotY + L.ShopBoilY;
	const FString Name = YJJLoc::Get(Stage.NameKey);
	float NameW = 0.f;
	MakeFont(Name, L.ShopBoilText, 1.f, (Right - NameX) * Half, NameW);
	DrawLabelLeftMiddle(Name, NameX, RowY, L.ShopBoilText * Pulse, Color, 0.f, (Right - NameX) * Half * Pulse);
	const float BarX = NameX + NameW + L.IconGap * Twice;
	const float BarW = Right - BarX;
	const float BarY = RowY - L.ShopBoilH * Half;
	DrawThinBar(BarX, BarY, BarW, L.ShopBoilH, bFever ? Current->FeverLeft / FMath::Max(T.FeverTime, KINDA_SMALL_NUMBER) : Current->Boil / FMath::Max(T.BoilMax, KINDA_SMALL_NUMBER), Color, YJJUI::ShopGaugeBack);
	if (!bFever)
	{
		// 다음 단계 눈금
		for (int32 Index = 1; Index + 1 < Stages.Num(); ++Index)
		{
			DrawBox(BarX + BarW * Stages[Index].Threshold / FMath::Max(T.BoilMax, KINDA_SMALL_NUMBER) - L.BoilTickW * Half, BarY, L.BoilTickW, L.ShopBoilH, YJJUI::ShopPotBack);
		}
	}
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
	const FString Line = Parts.Num() > 0 ? FString::Join(Parts, ListSeparator) : YJJLoc::Get(TEXT("Boil.Hint"));
	DrawLabelLeftMiddle(Line, X, L.ShopPotY + L.ShopBoilNoteY, L.SmallText, Parts.Num() > 0 ? YJJUI::ShopPaper2 : YJJUI::ShopDim, 0.f, W);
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
			const float Pop = FMath::Square(1.f - FMath::Min(T * DamagePopSpeed, 1.f));
			const FLinearColor Color = Effect.Side < 0.f ? YJJUI::Bad : YJJUI::Highlight;
			DrawLabel(FString::FromInt(FMath::RoundToInt(Effect.Power)), At.X, At.Y, L.DamageNumberSize * (1.f + Pop * L.DamageNumberPop), YJJUI::WithAlpha(Color, 1.f - T * T), Half);
		}
	}
	// 보스 비명: 발을 구를 때마다 글자가 커지고 떨린다. 돌격 엘리트가 멈추거나 갑옷이 깨진 자리도 글자로
	for (const FYJJEffect& Effect : Battle()->Effects)
	{
		const float T = FMath::Clamp(Effect.Age / FMath::Max(Effect.Life, KINDA_SMALL_NUMBER), 0.f, 1.f);
		if (Effect.Kind == EYJJEffectKind::Quake && Effect.Tag == 0)
		{
			const int32 Last = static_cast<int32>(UE_ARRAY_COUNT(BossScreamKeys)) - 1;
			const FVector2f At = WorldToVirtual(Effect.Pos - FVector2f(0.f, UI().ScreamLift)) + FVector2f(FMath::Sin(AnimClock * FullTurn * UI().ScreamShake), FMath::Cos(AnimClock * FullTurn * UI().ScreamShake)) * UI().ScreamShake * Effect.Power;
			DrawLabelCentered(YJJLoc::Get(BossScreamKeys[FMath::Clamp(FMath::RoundToInt(Effect.Power * (Last + 1)) - 1, 0, Last)]), At.X, At.Y, UI().ScreamSize + UI().ScreamGrow * Effect.Power, YJJUI::WithAlpha(YJJUI::Bad, 1.f - T * T * T));
		}
		else if (Effect.Kind == EYJJEffectKind::Halt)
		{
			const FVector2f At = WorldToVirtual(Effect.Pos - FVector2f(0.f, Effect.Radius)) - FVector2f(0.f, UI().SkillTextRise * T);
			DrawLabelCentered(YJJLoc::Get(Effect.Tag > 0 ? TEXT("UI.ChargerBroken") : TEXT("UI.ChargerStopped")), At.X, At.Y, UI().SkillTextSize, YJJUI::WithAlpha(YJJUI::Highlight, 1.f - T * T * T));
		}
	}
	// 스킬 한 번에 많이 쓰러뜨리면 그 자리에서 글자가 툭 커졌다가 떠오르며 사라진다
	const FYJJUILayout& L = UI();
	// 에이스 전사: 발치 별이 떠오르며 사라진다
	for (const FYJJEffect& Effect : Battle()->Effects)
	{
		if (Effect.Kind != EYJJEffectKind::AceFallen)
		{
			continue;
		}
		const float T = FMath::Clamp(Effect.Age / FMath::Max(Effect.Life, KINDA_SMALL_NUMBER), 0.f, 1.f);
		DrawAceStar(Effect.Pos, Effect.Radius, L.AceStarRise * T, 1.f - T * T);
	}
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
		if (Def.bBoss || Def.bCamp || Def.Rank == EYJJRank::MiniBoss)
		{
			DrawLabel(YJJLoc::Get(Def.NameKey), Top.X, Y - L.UnitBarNameGap - L.SmallText, L.SmallText, YJJUI::BossText, Half);
		}
	}
	// 에이스: 발치 왼쪽에 작은 별 하나
	const FYJJHordeView& Horde = View();
	for (int32 Slot = 0; Slot < Horde.HighWater; ++Slot)
	{
		if (Horde.Alive[Slot] && Horde.AceTag[Slot] != 0)
		{
			DrawAceStar(Horde.Pos[Slot], YJJData::Unit(Horde.Type[Slot]).DrawSize, 0.f, 1.f);
		}
	}
}

void AYJJWaveHUD::DrawAceStar(const FVector2f& Pos, float UnitSize, float Rise, float Alpha)
{
	const FYJJUILayout& L = UI();
	const float Size = FMath::Max(UnitSize * L.AceStarSize * Zoom / ViewScale, L.AceStarMin);
	const FVector2f Top = WorldToVirtual(Pos - FVector2f(L.AceStarSide, L.AceStarLift) * UnitSize) - FVector2f(0.f, Rise);
	if (Top.X < 0.f || Top.X > VirtualW || Top.Y < 0.f || Top.Y > VirtualHeight)
	{
		return;
	}
	DrawIcon(FMath::RoundToInt(L.UiAceStar), Top.X - Size * Half, Top.Y - Size, Size, YJJUI::WithAlpha(FLinearColor::White, Alpha));
}

void AYJJWaveHUD::DrawGround()
{
	const FYJJBattle* Current = Battle();
	// 전장 바깥 둘레 (멀리 볼 때)
	if (UTexture2D* Outer = GroundOuterFor(Current->Stage))
	{
		const FVector2f Margin(UI().ViewMarginX, UI().ViewMarginY);
		const FVector2f OuterTopLeft = WorldToScreen(-Margin);
		const FVector2f OuterSize = (FVector2f(Current->FieldWidth, Current->FieldHeight) + Margin * Twice) * Zoom;
		FCanvasTileItem OuterItem(FVector2D(OuterTopLeft.X, OuterTopLeft.Y), Outer->GetResource(), FVector2D(OuterSize.X, OuterSize.Y), FLinearColor::White);
		OuterItem.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(OuterItem);
	}
	if (!GroundTarget || !bGroundReady)
	{
		return;
	}
	// 피가 쌓이는 전장 바닥: 가운데는 한 장으로 불투명하게, 가장자리 띠는 들쭉날쭉하게 옅어지며 바깥 풀밭에 섞인다
	// (사각형을 그대로 덮으면 경계가 칼로 자른 듯 곧게 보인다)
	const FYJJUILayout& L = UI();
	const FVector2f Field(Current->FieldWidth, Current->FieldHeight);
	const FTexture* GroundResource = GroundTarget->GetResource();
	const int32 Cols = FMath::Max(FMath::CeilToInt(Field.X / FMath::Max(L.GroundFeatherCell, KINDA_SMALL_NUMBER)), 1);
	const int32 Rows = FMath::Max(FMath::CeilToInt(Field.Y / FMath::Max(L.GroundFeatherCell, KINDA_SMALL_NUMBER)), 1);
	const FVector2f CellSize(Field.X / Cols, Field.Y / Rows);
	const int32 Band = FMath::CeilToInt(L.GroundFeather / FMath::Max(FMath::Min(CellSize.X, CellSize.Y), KINDA_SMALL_NUMBER));
	const bool bFeather = L.GroundFeather > 0.f && Cols > Band * Alternate && Rows > Band * Alternate;
	const FVector2f InnerMin = bFeather ? CellSize * static_cast<float>(Band) : FVector2f::ZeroVector;
	const FVector2f InnerMax = Field - InnerMin;
	const FVector2f TopLeft = WorldToScreen(InnerMin);
	const FVector2f Size = (InnerMax - InnerMin) * Zoom;
	FCanvasTileItem Item(FVector2D(TopLeft.X, TopLeft.Y), GroundResource, FVector2D(Size.X, Size.Y), FLinearColor::White);
	Item.UV0 = FVector2D(InnerMin.X / Field.X, InnerMin.Y / Field.Y);
	Item.UV1 = FVector2D(InnerMax.X / Field.X, InnerMax.Y / Field.Y);
	Item.BlendMode = SE_BLEND_Opaque;
	Canvas->DrawItem(Item);
	if (!bFeather)
	{
		return;
	}
	TArray<FCanvasUVTri> Tris;
	Tris.Reserve((Cols * Rows - (Cols - Band * Alternate) * (Rows - Band * Alternate)) * QuadTriangles);
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		for (int32 Col = 0; Col < Cols; ++Col)
		{
			if (Col >= Band && Col < Cols - Band && Row >= Band && Row < Rows - Band)
			{
				continue;
			}
			FVector2D Corner[QuadVertices];
			FVector2D CornerUV[QuadVertices];
			FLinearColor CornerColor[QuadVertices];
			for (int32 K = 0; K < QuadVertices; ++K)
			{
				const FVector2f World(CellSize.X * (Col + K % Alternate), CellSize.Y * (Row + K / Alternate));
				const float Edge = FMath::Min(FMath::Min(World.X, Field.X - World.X), FMath::Min(World.Y, Field.Y - World.Y));
				const float Wave = FMath::PerlinNoise2D(FVector2D(World.X, World.Y) * L.GroundFeatherNoise) * Half + Half;
				const float Width = L.GroundFeather * FMath::Lerp(L.GroundFeatherMin, 1.f, FMath::Clamp(Wave, 0.f, 1.f));
				const FVector2f Screen = WorldToScreen(World);
				Corner[K] = FVector2D(Screen.X, Screen.Y);
				CornerUV[K] = FVector2D(World.X / Field.X, World.Y / Field.Y);
				CornerColor[K] = YJJUI::WithAlpha(FLinearColor::White, FMath::Clamp(Edge / FMath::Max(Width, KINDA_SMALL_NUMBER), 0.f, 1.f));
			}
			for (const auto& Tri : QuadTriOrder)
			{
				FCanvasUVTri& Out = Tris.AddDefaulted_GetRef();
				Out.V0_Pos = Corner[Tri[0]]; Out.V0_UV = CornerUV[Tri[0]]; Out.V0_Color = CornerColor[Tri[0]];
				Out.V1_Pos = Corner[Tri[1]]; Out.V1_UV = CornerUV[Tri[1]]; Out.V1_Color = CornerColor[Tri[1]];
				Out.V2_Pos = Corner[Tri[2]]; Out.V2_UV = CornerUV[Tri[2]]; Out.V2_Color = CornerColor[Tri[2]];
			}
		}
	}
	FCanvasTriangleItem Edges(Tris, GroundResource);
	Edges.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Edges);
}

void AYJJWaveHUD::DrawCamp()
{
	const FYJJBattle* Current = Battle();
	if (!BuildingAtlas.Texture)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	// 병영 그림자: 밑동에 좁고 진한 접지 그림자 + 건물 모양을 눌러 오른쪽 뒤로 드리운 그림자 (BuildingShadows.png).
	// 둥근 얼룩만 깔면 건물이 그 위에 떠 보인다. 빈 건설 터는 땅에 깔린 흙이라 그림자가 없다
	if (FxAtlas.Texture)
	{
		const FYJJQuadBatch Contacts = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, Current->Plots.Num());
		for (const FYJJPlot& Plot : Current->Plots)
		{
			if (Plot.Building != INDEX_NONE)
			{
				const FVector2f Contact = FVector2f(L.PlotContactW, L.PlotContactH) * L.PlotDrawSize * Zoom;
				AddQuad(Contacts, WorldToScreen(Plot.Pos) - Contact * Half, Contact, FxAtlas.UV(FMath::RoundToInt(L.FxShadow)), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, L.PlotContactAlpha), false);
			}
		}
	}
	const bool bCast = BuildingShadowTexture && BuildingShadowTexture->GetResource();
	if (bCast)
	{
		const FYJJQuadBatch Casts = BeginBatch(Canvas->Canvas, BuildingShadowTexture, Current->Plots.Num());
		for (int32 PlotIndex = 0; PlotIndex < Current->Plots.Num(); ++PlotIndex)
		{
			const FYJJPlot& Plot = Current->Plots[PlotIndex];
			if (Plot.Building == INDEX_NONE)
			{
				continue;
			}
			const float Size = L.PlotDrawSize * Zoom * (PlotIndex == HoverPlot ? L.PlotHoverScale : 1.f);
			const FVector2f Feet = WorldToScreen(Plot.Pos);
			const FVector2f TopLeft(Feet.X - Size * Half, Feet.Y - Size * L.PlotAnchor);
			FVector2f UVSize;
			const FVector2f UV = BuildingShadowUV(YJJData::Building(Plot.Building).AtlasCol, PlotTier(Plot), false, UVSize);
			AddQuad(Casts, TopLeft, FVector2f(Size * L.BuildingShadowWide, Size), UV, UVSize, FLinearColor(1.f, 1.f, 1.f, L.PlotCastAlpha), false);
		}
	}
	const FYJJQuadBatch Batch = bPixelSnap ? BeginPointBatch(Canvas->Canvas, BuildingAtlas.Texture, Current->Plots.Num()) : BeginBatch(Canvas->Canvas, BuildingAtlas.Texture, Current->Plots.Num());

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
		const int32 Row = PlotTier(Plot);
		const FVector2f QuadSize(Size, Size * Bounce);
		const FVector2f TopLeft(Feet.X - QuadSize.X * Half, Feet.Y - QuadSize.Y * UI().PlotAnchor);
		// 잠긴 땅은 흐리게 (전리품 "새 땅"으로 연다)
		const FLinearColor Tint = Plot.bLocked ? YJJUI::WithAlpha(FLinearColor::White, UI().LockedPlotAlpha) : (bHover ? YJJUI::Highlight : FLinearColor::White);
		AddQuad(Batch, TopLeft, QuadSize, BuildingAtlas.UV(Column, Row), BuildingAtlas.CellUV, Tint, false);
	}

	// 밑동을 살짝 어둡게 (건물 그림 안에서만): 땅에 묻힌 듯 붙어 보인다
	if (bCast)
	{
		const FYJJQuadBatch Aos = BeginBatch(Canvas->Canvas, BuildingShadowTexture, Current->Plots.Num());
		for (int32 PlotIndex = 0; PlotIndex < Current->Plots.Num(); ++PlotIndex)
		{
			const FYJJPlot& Plot = Current->Plots[PlotIndex];
			if (Plot.Building == INDEX_NONE || Plot.bLocked)
			{
				continue;
			}
			const float PulseT = Plot.Pulse / FMath::Max(YJJData::Tune().PlotPulseTime, KINDA_SMALL_NUMBER);
			const float Size = L.PlotDrawSize * Zoom * (PlotIndex == HoverPlot ? L.PlotHoverScale : 1.f);
			const FVector2f QuadSize(Size, Size * (1.f + FMath::Sin(PulseT * UE_PI) * L.PlotBounce));
			const FVector2f Feet = WorldToScreen(Plot.Pos);
			FVector2f UVSize;
			const FVector2f UV = BuildingShadowUV(YJJData::Building(Plot.Building).AtlasCol, PlotTier(Plot), true, UVSize);
			AddQuad(Aos, FVector2f(Feet.X - QuadSize.X * Half, Feet.Y - QuadSize.Y * L.PlotAnchor), QuadSize, UV, UVSize, FLinearColor(1.f, 1.f, 1.f, L.PlotAoAlpha), false);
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

int32 AYJJWaveHUD::PlotTier(const FYJJPlot& Plot) const
{
	return Plot.Building == INDEX_NONE ? 0 : FMath::Clamp(Plot.Level - 1, 0, FMath::RoundToInt(UI().BuildingTiers) - 1);
}

FVector2f AYJJWaveHUD::BuildingShadowUV(int32 Column, int32 Tier, bool bAo, FVector2f& OutUVSize) const
{
	// 덩이 하나 = 그림자 (칸 × Wide) + 밑동 어둡게 (칸 하나). make_building_shadows.py 배치
	const FYJJUILayout& L = UI();
	const FVector2f Tex(BuildingShadowTexture->GetSizeX(), BuildingShadowTexture->GetSizeY());
	const float Cell = L.BuildingShadowCell;
	const float ShadowW = FMath::RoundToFloat(Cell * L.BuildingShadowWide);
	const FVector2f Origin(Column * (ShadowW + Cell) + (bAo ? ShadowW : 0.f), Tier * Cell);
	OutUVSize = FVector2f(bAo ? Cell : ShadowW, Cell) / Tex;
	return Origin / Tex;
}

FVector4f AYJJWaveHUD::CampShadowUV(int32 Type, bool bFaceLeft, bool bAo) const
{
	// 열 = Units.csv 진지 줄 순서, 줄 0 그대로 · 줄 1 뒤집은 그림. 덩이 = 그림자 (칸 × Wide) + 밑동 어둡게 (칸 하나)
	int32 Column = 0;
	const TConstArrayView<FYJJUnitDef> Defs = YJJData::Units();
	for (int32 Index = 0; Index < Type; ++Index)
	{
		Column += Defs[Index].bCamp ? 1 : 0;
	}
	const FYJJUILayout& L = UI();
	const FVector2f Tex(CampShadowTexture->GetSizeX(), CampShadowTexture->GetSizeY());
	const float Cell = L.CampShadowCell;
	const float ShadowW = FMath::RoundToFloat(Cell * L.CampShadowWide);
	const FVector2f Origin(Column * (ShadowW + Cell) + (bAo ? ShadowW : 0.f), bFaceLeft ? Cell : 0.f);
	return FVector4f(Origin.X / Tex.X, Origin.Y / Tex.Y, (bAo ? Cell : ShadowW) / Tex.X, Cell / Tex.Y);
}

void AYJJWaveHUD::DrawCampShadow(int32 Slot, bool bAo)
{
	const FYJJHordeView& Horde = View();
	const FYJJUnitDef& Def = YJJData::Unit(Horde.Type[Slot]);
	const FYJJUILayout& L = UI();
	// 그림 칸과 같은 자리: 그림자 덩이는 칸 왼쪽에서 시작해 오른쪽으로 Wide 배, 밑동 어둡게는 칸 그대로 (맞을 때 눌림도 같이)
	const FVector4f Rect = UnitRect(Horde, Slot, Def.ArtSize() * Zoom, WorldToScreen(Horde.Pos[Slot]));
	const float Wide = bAo ? 1.f : L.CampShadowWide;
	FYJJSpriteInstance& Sprite = FYJJSpriteRenderItem::Add(Canvas->Canvas, CampShadowTexture->GetResource(), 1)[0];
	Sprite.Rect = FVector4f(Rect.X - Rect.Z + Rect.Z * Wide, Rect.Y, Rect.Z * Wide, Rect.W);
	Sprite.UV = CampShadowUV(Horde.Type[Slot], Horde.FaceLeft[Slot] != 0, bAo);
	Sprite.Color = FLinearColor(1.f, 1.f, 1.f, bAo ? L.CampAoAlpha : L.CampCastAlpha);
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
	// 도트가 정수 px 이면 점 샘플링 + 정수 자리 (보간으로 도트가 번지지 않게)
	bPixelSnap = DotPixels(Zoom) >= UI().ZoomSnapMinPx && FMath::IsNearlyEqual(DotPixels(Zoom), FMath::RoundToFloat(DotPixels(Zoom)), UI().ZoomSnapTolerance);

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
	const TConstArrayView<FYJJUnitDef> Defs = YJJData::Looks();
	const FYJJUILayout& L = UI();
	const int32 NumChunks = FMath::DivideAndRoundUp(Count, SpriteChunk);

	// 그림자 (가까이 볼 때만). 인스턴스는 ParallelFor로 채우고 GPU 인스턴싱 한 번으로 그린다
	if (Zoom >= L.ShadowMinZoom)
	{
		// 유닛마다 두 장: 넓고 옅은 그림자 + 발밑의 작고 진한 접지 그림자 (땅에 붙어 보이게)
		TArray<FYJJSpriteInstance>& Shadows = FYJJSpriteRenderItem::Add(Canvas->Canvas, FxPointResource(), Count * ShadowsPerUnit);
		const FVector2f ShadowUV = FxAtlas.UV(FMath::RoundToInt(L.FxShadow));
		const FLinearColor ShadowColor(1.f, 1.f, 1.f, L.ShadowAlpha);
		const FLinearColor ContactColor(1.f, 1.f, 1.f, L.ContactShadowAlpha);
		ParallelFor(NumChunks, [&](int32 Chunk)
		{
			const int32 End = FMath::Min((Chunk + 1) * SpriteChunk, Count);
			for (int32 Index = Chunk * SpriteChunk; Index < End; ++Index)
			{
				const int32 Slot = Sorted[Index];
				const FYJJUnitDef& Def = Defs[Horde.Look[Slot]];
				const float Size = Def.ArtSize() * Zoom;
				const FVector2f Feet = WorldToScreen(Horde.Pos[Slot]);
				// 큰 유닛(AI 원화)은 발 붙은 자리를 진하게: 안 그러면 땅에서 떠 보인다
				const bool bBig = Def.BigRow != INDEX_NONE;
				const float Width = Def.ShadowW > 0.f ? Def.ShadowW : (bBig ? L.BigShadowWidth : L.ShadowWidth);
				const float HalfW = Size * Width * Half;
				const float HalfH = Size * L.ShadowHeight * Width / L.ShadowWidth * Half;
				const FVector4f UV(ShadowUV.X, ShadowUV.Y, FxAtlas.CellUV.X, FxAtlas.CellUV.Y);
				FYJJSpriteInstance& Sprite = Shadows[Index * ShadowsPerUnit];
				Sprite.Rect = FVector4f(Feet.X, Feet.Y, HalfW, HalfH);
				Sprite.UV = UV;
				Sprite.Color = bBig ? FLinearColor(1.f, 1.f, 1.f, L.BigShadowAlpha) : ShadowColor;
				FYJJSpriteInstance& Contact = Shadows[Index * ShadowsPerUnit + 1];
				Contact.Rect = FVector4f(Feet.X, Feet.Y, HalfW * L.ContactShadowScale, HalfH * L.ContactShadowScale);
				Contact.UV = UV;
				Contact.Color = ContactColor;
				if (Def.bCamp && CampShadowTexture)
				{
					// 적 진지는 건물: 둥근 얼룩 대신 좁고 진한 접지만 (건물 모양 그림자는 DrawCampShadow)
					Sprite.Rect = FVector4f(Feet.X, Feet.Y, Size * Def.ShadowW * L.CampContactW * Half, Size * L.CampContactH * Half);
					Sprite.Color = FLinearColor(1.f, 1.f, 1.f, L.CampContactAlpha);
					Contact.Rect = FVector4f(Feet.X, Feet.Y, 0.f, 0.f);
				}
			}
		});
	}

	// 큰 유닛(보스·영웅)은 고해상도 아틀라스라 따로 그리되, 앞뒤(y) 순서를 지키도록 작은 유닛을 큰 유닛 사이사이로 끊어 그린다.
	// (작은 유닛을 다 그린 뒤 몰아 그리면 앞에 선 졸병까지 영웅 뒤로 깔려 영웅이 땅에서 떠 보인다)
	BigSorted.Reset();
	CampSlots.Reset();
	BigRowCount.Init(0, BigAtlases.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FYJJUnitDef& Def = Defs[Horde.Look[Sorted[Index]]];
		if (Def.bCamp)
		{
			CampSlots.Add(Sorted[Index]);
		}
		if (BigAtlasFor(Def))
		{
			BigSorted.Add(Index);
			if (!Def.bCamp)
			{
				++BigRowCount[Def.BigRow];
			}
		}
		else if (Def.BigRow != INDEX_NONE)
		{
			// 판 준비에서 못 챙긴 큰 유닛: 지금부터 읽고 그동안은 Units.png 작은 그림
			RequestBigArt(Horde.Type[Sorted[Index]]);
		}
	}
	// 화면에 많은 큰 그림(승급한 베테랑·장군 등)은 작은 유닛 배치에 섞는다:
	// 한 마리씩 따로 그리면 배치가 수천 번 끊겨 렌더 스레드·GPU 가 막힌다 (1만 대 1만에서 40fps → 섞으면 수백 fps)
	PickBatchedBigArt();
	BigSorted.RemoveAll([this, &Horde, &Defs](int32 Index) { return BatchedBigSlot(Defs[Horde.Look[Sorted[Index]]]) != INDEX_NONE; });
	// 적 진지 그림자: 건물 모양을 눌러 오른쪽 뒤로 (진지 막사와 같은 방식). 유닛보다 먼저 땅에 깐다
	if (CampShadowTexture && CampShadowTexture->GetResource())
	{
		for (const int32 Slot : CampSlots)
		{
			DrawCampShadow(Slot, false);
		}
	}
	// 큰 유닛과 성을 밑동 Y 순서대로 끼워 넣는다: 성은 그보다 아래(앞)에 선 첫 유닛 앞에서 그린다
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
	for (int32 Index = 0; Index < Flames.Num(); ++Index)
	{
		const int32 Before = Algo::UpperBoundBy(Sorted, Flames[Index].Foot.Y, [&Horde](int32 Slot) { return Horde.Pos[Slot].Y; });
		DrawEvents.Emplace(Before, Count + Index);
	}
	// 같은 자리면 성(음수)을 먼저: 조각보다 아래에 선 유닛이 조각을 덮는다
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
		else if (Event.Value >= Count)
		{
			DrawFlame(Flames[Event.Value - Count]);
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
	const TConstArrayView<FYJJUnitDef> Defs = YJJData::Looks();
	const FYJJUILayout& L = UI();
	const bool bRally = Battle()->RallyLeft() > 0.f;
	const FLinearColor AceColor = AceTint();
	// 매끈한 작은 유닛(SmoothUnits.png)도 같은 배치에 섞어 앞뒤 순서를 지킨다 (u0 표시로 둘째 그림·보간)
	// 많이 보이는 큰 그림도 같은 배치에 (그림 칸 SlotFirstBig 부터)
	const FTexture* SmoothResource = SmoothAtlas.Texture ? SmoothAtlas.Texture->GetResource() : nullptr;
	TArray<FYJJSpriteInstance>& Sprites = FYJJSpriteRenderItem::Add(Canvas->Canvas, WorldSpriteResource(UnitAtlas.Texture), End - Begin, SmoothResource, BatchedBig);
	ParallelFor(FMath::DivideAndRoundUp(End - Begin, SpriteChunk), [&](int32 Chunk)
	{
		const int32 ChunkEnd = FMath::Min(Begin + (Chunk + 1) * SpriteChunk, End);
		for (int32 Index = Begin + Chunk * SpriteChunk; Index < ChunkEnd; ++Index)
		{
			const int32 Slot = Sorted[Index];
			const FYJJUnitDef& Def = Defs[Horde.Look[Slot]];
			const int32 BigSlot = BatchedBigSlot(Def);
			if (BigSlot != INDEX_NONE)
			{
				FillBigSprite(Sprites[Index - Begin], Horde, Slot, BigAtlases[Def.BigRow], FYJJSpriteInstance::SlotFirstBig + BigSlot);
				continue;
			}
			const float Size = Def.ArtSize() * Zoom;
			const int32 Frame = PickFrame(Horde, Slot);
			const FVector2f Feet = WorldToScreen(Horde.Pos[Slot]);
			// AI 원화는 쨍해서 땅 위에 붙여 놓은 듯 뜬다 → 모든 유닛에 땅 빛(조금 어둡고 따뜻하게)을 곱한다
			FLinearColor Color = FLinearColor(L.ArtTintR, L.ArtTintG, L.ArtTintB, 1.f) * Def.Tint;
			if (Horde.Flash[Slot] > 0.f)
			{
				Color = YJJUI::HitTint;
			}
			else if (Horde.AceTag[Slot] != 0)
			{
				Color = AceColor;
			}
			else if (bRally && Horde.Team[Slot] == static_cast<uint8>(EYJJTeam::Player))
			{
				Color = YJJUI::Highlight;
			}
			const bool bSmooth = Def.HasSmoothRow() && SmoothResource;
			const FYJJAtlas& Atlas = bSmooth ? SmoothAtlas : UnitAtlas;
			const FVector2f UV0 = Atlas.UV(Frame, bSmooth ? Def.SmoothRow : Def.AtlasRow);
			const bool bFlip = Horde.FaceLeft[Slot] != 0;
			const float U0 = UV0.X + (bFlip ? Atlas.CellUV.X : 0.f) + (bSmooth ? FYJJSpriteInstance::SlotOffset(FYJJSpriteInstance::SlotSmooth) : 0.f);
			FYJJSpriteInstance& Sprite = Sprites[Index - Begin];
			const FVector4f Rect = UnitRect(Horde, Slot, Size, Feet);
			Sprite.Rect = bSmooth ? Rect : SnapRect(Rect);
			Sprite.UV = FVector4f(U0, UV0.Y, bFlip ? -Atlas.CellUV.X : Atlas.CellUV.X, Atlas.CellUV.Y);
			Sprite.Color = Color;
		}
	});
}

void AYJJWaveHUD::DrawBigUnit(int32 Slot)
{
	const FYJJHordeView& Horde = View();
	const FYJJUnitDef& Def = YJJData::Look(Horde.Look[Slot]);
	const FYJJAtlas& BigAtlas = *BigAtlasFor(Def);
	// 매끈한 그림은 확대해도 보간 (점 샘플링하면 계단이 진다)
	FYJJSpriteInstance& Sprite = FYJJSpriteRenderItem::Add(Canvas->Canvas, Def.IsSmoothArt() ? BigAtlas.Texture->GetResource() : WorldSpriteResource(BigAtlas.Texture), 1)[0];
	FillBigSprite(Sprite, Horde, Slot, BigAtlas, 0);
	// 적 진지는 밑동을 살짝 어둡게 (그림 안에서만): 땅에 묻힌 듯 붙어 보인다
	if (Def.bCamp && CampShadowTexture && CampShadowTexture->GetResource())
	{
		DrawCampShadow(Slot, true);
	}
}

void AYJJWaveHUD::FillBigSprite(FYJJSpriteInstance& Sprite, const FYJJHordeView& Horde, int32 Slot, const FYJJAtlas& BigAtlas, int32 TextureSlot) const
{
	const FYJJUnitDef& Def = YJJData::Look(Horde.Look[Slot]);
	const FYJJUILayout& L = UI();
	const float Size = Def.ArtSize() * Zoom;
	const FVector2f Feet = WorldToScreen(Horde.Pos[Slot]);
	float Sub = 0.f;
	const int32 Frame = PickFrame(Horde, Slot, &Sub);
	const FVector2f UV0 = BigAtlas.UV(Frame, 0, FMath::Min(FMath::FloorToInt(Sub * BigAtlas.FrameMul), BigAtlas.FrameMul - 1));
	const bool bFlip = Horde.FaceLeft[Slot] != 0;
	// 매끈한 그림은 자리를 정수 px 로 끊지 않는다
	const FVector4f Rect = UnitRect(Horde, Slot, Size, Feet);
	Sprite.Rect = Def.IsSmoothArt() ? Rect : SnapRect(Rect);
	const float U0 = UV0.X + (bFlip ? BigAtlas.CellUV.X : 0.f) + FYJJSpriteInstance::SlotOffset(TextureSlot);
	Sprite.UV = FVector4f(U0, UV0.Y, bFlip ? -BigAtlas.CellUV.X : BigAtlas.CellUV.X, BigAtlas.CellUV.Y);
	// AI 원화는 쨍해서 땅 위에 붙여 놓은 듯 뜬다 → 땅 빛(조금 어둡고 따뜻하게)을 곱한다
	Sprite.Color = Horde.Flash[Slot] > 0.f ? YJJUI::HitTint : (Horde.AceTag[Slot] != 0 ? AceTint() : FLinearColor(L.ArtTintR, L.ArtTintG, L.ArtTintB, 1.f) * Def.Tint);
}

FLinearColor AYJJWaveHUD::AceTint() const
{
	const FYJJUILayout& L = UI();
	const FLinearColor Gold(L.AceTintR, L.AceTintG, L.AceTintB, 1.f);
	const FLinearColor Ground(L.ArtTintR, L.ArtTintG, L.ArtTintB, 1.f);
	const float Wave = FMath::Sin(static_cast<float>(GetWorld()->GetRealTimeSeconds()) * L.AcePulseSpeed) * Half + Half;
	return FMath::Lerp(Gold, Ground, Wave * L.AcePulse);
}

FString AYJJWaveHUD::AceName(int32 Tag)
{
	return YJJLoc::Get(*FString::Printf(TEXT("Ace.Name%d"), Tag - 1));
}

void AYJJWaveHUD::PickBatchedBigArt()
{
	BigRowSlot.Init(INDEX_NONE, BigAtlases.Num());
	BatchedBig.Reset();
	while (BatchedBig.Num() < FYJJSpriteInstance::MaxBigSlots)
	{
		int32 Best = INDEX_NONE;
		for (int32 Row = 0; Row < BigRowCount.Num(); ++Row)
		{
			if (BigRowSlot[Row] == INDEX_NONE && BigRowCount[Row] > 0 && (Best == INDEX_NONE || BigRowCount[Row] > BigRowCount[Best]))
			{
				Best = Row;
			}
		}
		if (Best == INDEX_NONE)
		{
			return;
		}
		const FYJJUnitDef* ArtOwner = YJJData::Units().FindByPredicate([Best](const FYJJUnitDef& Unit) { return Unit.BigRow == Best; });
		UTexture2D* Texture = BigAtlases[Best].Texture;
		BigRowSlot[Best] = BatchedBig.Num();
		BatchedBig.Add(ArtOwner && ArtOwner->IsSmoothArt() ? Texture->GetResource() : WorldSpriteResource(Texture));
	}
}

FVector4f AYJJWaveHUD::UnitRect(const FYJJHordeView& Horde, int32 Slot, float Size, const FVector2f& Feet) const
{
	// 맞는 순간: 가로로 퍼지고 세로로 눌렸다가 돌아온다 (발은 땅에 붙인 채)
	const FYJJUILayout& L = UI();
	const float Hit = Horde.Flash[Slot] > 0.f ? Horde.Flash[Slot] / FMath::Max(YJJData::Tune().HitFlashTime, KINDA_SMALL_NUMBER) : 0.f;
	const float SquashX = 1.f + L.HitSquash * Hit;
	const float SquashY = 1.f - L.HitSquash * Hit;
	// 세게 밀려 날아가면 땅에서 떠오른다 (그림자는 땅에 남는다)
	const float Lift = (Slot == Horde.Star ? Horde.StarLift * L.StarLiftHeight : 0.f) * Zoom + FMath::Min(Horde.Knock[Slot] * L.KnockLiftScale, L.KnockLiftMax) * Zoom;
	const float Height = Size * SquashY;
	// 그림 속 발이 칸 가운데가 아니면 그만큼 옮겨 발을 유닛 자리(그림자 가운데)에 둔다. 왼쪽을 보면 그림이 뒤집히므로 반대로
	const FYJJUnitDef& Def = YJJData::Look(Horde.Look[Slot]);
	const float Forward = Horde.FaceLeft[Slot] ? -1.f : 1.f;
	const float FootShift = (Half - Def.FootX) * Size * SquashX * Forward;
	const float FootY = Def.FootY > 0.f ? Def.FootY : L.FootAnchor;
	return FVector4f(Feet.X + FootShift, Feet.Y - Height * FootY + Height * Half - Lift, Size * Half * SquashX, Height * Half);
}

int32 AYJJWaveHUD::PickFrame(const FYJJHordeView& Horde, int32 Slot, float* OutSub) const
{
	const FYJJUILayout& L = UI();
	const FYJJTuning& T = YJJData::Tune();
	const FYJJUnitDef& Def = YJJData::Look(Horde.Look[Slot]);
	// 동작 하나 = 첫 칸 + 칸 수 + 진행(0~1). 칸 안에서 남은 진행은 OutSub (큰 유닛 중간 프레임)
	EYJJAnim Action = EYJJAnim::Idle;
	float Fraction = 0.f;
	if (Def.bCamp)
	{
		// 적 진지는 건물: 숨쉬기·맞기 칸으로 흔들면 땅에서 떠 보인다 → 늘 첫 칸 (맞을 때 눌림은 발을 붙인 채 UnitRect 가)
	}
	else if (Slot == Horde.Dasher && AnimFor(Def, EYJJAnim::Dash).Frames > 0)
	{
		// 내달리는 중 (Dash 동작이 있는 영웅만, 없으면 걷기)
		Action = EYJJAnim::Dash;
		Fraction = FMath::Frac(AnimClock / AnimFor(Def, Action).CycleSeconds(L.AnimIdleFps));
	}
	else if (Horde.Knock[Slot] >= L.AnimDazedImpulse)
	{
		// 세게 밀려 휘청 (헤벌레)
		Action = EYJJAnim::Dazed;
		Fraction = FMath::Frac(AnimClock / AnimFor(Def, Action).CycleSeconds(L.AnimDazedFps) + Horde.WalkPhase[Slot]);
	}
	else if (Horde.AttackAnim[Slot] > 0.f)
	{
		Action = EYJJAnim::Attack;
		Fraction = 1.f - Horde.AttackAnim[Slot] / FMath::Max(Horde.AttackLen[Slot], KINDA_SMALL_NUMBER);
	}
	else if (Horde.Flash[Slot] > 0.f || (Horde.MoveSpeed[Slot] < L.AnimIdleSpeed && T.HitFlashTime - Horde.Flash[Slot] < FMath::Min(AnimFor(Def, EYJJAnim::Hit).Seconds, T.HitFlashTime + T.HitAnimTail)))
	{
		// 맞는 동작이 깜빡임보다 길면(Anims.csv Fps) 서 있는 동안 마저 보여 준다
		Action = EYJJAnim::Hit;
		Fraction = (T.HitFlashTime - Horde.Flash[Slot]) / FMath::Max(FMath::Max(AnimFor(Def, Action).Seconds, T.HitFlashTime), KINDA_SMALL_NUMBER);
	}
	else if (Horde.MoveSpeed[Slot] >= L.AnimIdleSpeed)
	{
		Action = EYJJAnim::Walk;
		Fraction = FMath::Frac(Horde.WalkPhase[Slot]);
	}
	else
	{
		// 숨쉬기: 유닛마다 박자를 조금씩 어긋나게 (걷기 위상을 씨앗으로)
		Fraction = FMath::Frac(AnimClock / AnimFor(Def, Action).CycleSeconds(L.AnimIdleFps) + Horde.WalkPhase[Slot]);
	}
	const FYJJAnimRange& Range = AnimFor(Def, Action);
	float Sub = 0.f;
	const int32 Step = Range.Step(Fraction, Sub);
	if (OutSub)
	{
		*OutSub = Sub;
	}
	return Range.First + Step;
}

const FYJJAnimRange& AYJJWaveHUD::AnimFor(const FYJJUnitDef& Def, EYJJAnim Action) const
{
	// 큰 유닛 그림을 아직 못 읽었으면 Units.png 의 작은 그림 줄 (예전 공통 배치)로 그린다
	if (Def.BigRow != INDEX_NONE && !HasBigArt(Def))
	{
		return FYJJGameDatabase::Get().DefaultAnims[static_cast<int32>(Action)];
	}
	return Def.Anim(Action);
}

void AYJJWaveHUD::DrawDying(bool bUnder)
{
	if (!UnitAtlas.Texture || !Dying.ContainsByPredicate([bUnder](const FYJJDying& Body) { return Body.bLanded == bUnder; }))
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FLinearColor Ground(L.ArtTintR, L.ArtTintG, L.ArtTintB, 1.f);
	const FLinearColor Shade(L.CorpseShade, L.CorpseShade, L.CorpseShade, 1.f);
	// 작은 몸 → 큰 몸 순서로 아틀라스별 배치
	for (int32 Pass = 0; Pass < DyingFirstBigPass + BigAtlases.Num(); ++Pass)
	{
		const int32 BigRow = Pass - DyingFirstBigPass;
		const FYJJAtlas& Atlas = Pass == 0 ? UnitAtlas : (Pass == DyingSmoothPass ? SmoothAtlas : BigAtlases[BigRow]);
		if (!Atlas.Texture)
		{
			continue;
		}
		const FYJJUnitDef* BigOwner = BigRow < 0 ? nullptr : YJJData::Units().FindByPredicate([BigRow](const FYJJUnitDef& Unit) { return Unit.BigRow == BigRow; });
		const bool bSmooth = Pass == DyingSmoothPass || (BigOwner && BigOwner->IsSmoothArt());
		const FYJJQuadBatch Batch = bPixelSnap && !bSmooth ? BeginPointBatch(Canvas->Canvas, Atlas.Texture, Dying.Num()) : BeginBatch(Canvas->Canvas, Atlas.Texture, Dying.Num());
		for (const FYJJDying& Body : Dying)
		{
			const FYJJUnitDef& Def = YJJData::Look(Body.Look);
			if (Body.bLanded != bUnder || &AtlasFor(Def) != &Atlas)
			{
				continue;
			}
			const float Size = Def.ArtSize() * Zoom;
			if (Def.HasDeathAnim())
			{
				// 쓰러지는 동작: 발 자리에 맞춰 칸을 넘긴다. 누우면 바닥에 구울 때 밝기로 서서히
				const FYJJAnimRange& Fall = Def.Anim(EYJJAnim::Death);
				const float Done = FMath::Clamp(Body.Age / Fall.CycleSeconds(L.AnimIdleFps), 0.f, 1.f);
				float Sub = 0.f;
				const float Shift = (Half - Def.FootX) * Def.ArtSize() * (Body.bFaceLeft ? -1.f : 1.f);
				const FVector2f Middle = WorldToScreen(Body.Pos + FVector2f(Shift, (Half - FootYFor(Def)) * Def.ArtSize()));
				const FLinearColor Color = FMath::Lerp(Ground, Shade, FMath::Clamp((Done - L.DeathLandAt) / FMath::Max(1.f - L.DeathLandAt, KINDA_SMALL_NUMBER), 0.f, 1.f));
				AddQuadRotated(Batch, Middle, FVector2f(Size), 0.f, Atlas.UV(Fall.First + Fall.Step(Done, Sub), RowFor(Def)), Atlas.CellUV, Color, Body.bFaceLeft);
				continue;
			}
			const FVector2f Center = WorldToScreen(Body.Pos - FVector2f(0.f, Body.Height + Def.ArtSize() * (FootYFor(Def) - Half)));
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
	// 화살·혼불은 손그림이라 부드럽게 줄여 그린다
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, UnitAtlas.Texture, Horde.Projectiles.Num());
	const int32 Row = FMath::RoundToInt(UI().ProjectileRow);
	for (const FYJJProjectile& Shot : Horde.Projectiles)
	{
		// 투사체마다 그림 크기·회전 (Units.csv ProjectileSize·ProjectileSpin, 0이면 화살 기본)
		const FYJJUnitDef* Source = Shot.SourceType != INDEX_NONE ? &YJJData::Unit(Shot.SourceType) : nullptr;
		const float Spin = Source ? Source->ProjectileSpin : 0.f;
		const FVector2f Size((Source && Source->ProjectileSize > 0.f ? Source->ProjectileSize : UI().ProjectileSize) * Zoom);
		// 포물선: 가는 동안 위로 솟았다가 내려온다 (높이는 거리에 비례)
		const float Total = FVector2f::Distance(Shot.Start, Shot.Aim);
		const float Done = FVector2f::Distance(Shot.Start, Shot.Pos);
		const float T = Total > KINDA_SMALL_NUMBER ? FMath::Clamp(Done / Total, 0.f, 1.f) : 1.f;
		const float Arc = FMath::Min(Total * UI().ArrowArcPerDistance, UI().ArrowArcMax);
		const float Height = FMath::Sin(T * UE_PI) * Arc;
		const float Slope = Total > KINDA_SMALL_NUMBER ? FMath::Cos(T * UE_PI) * UE_PI * Arc / Total : 0.f;
		const FVector2f Dir = (Shot.Aim - Shot.Start).GetSafeNormal();
		// 도는 투사체(폭탄)는 날아온 시간만큼 굴러간다, 나머지는 나는 방향으로 기울인다
		const float Flown = Shot.Speed > KINDA_SMALL_NUMBER ? Done / Shot.Speed : 0.f;
		const float Angle = Spin != 0.f ? FMath::Sign(Dir.X) * Flown * Spin * UE_TWO_PI : FMath::Atan2(Dir.Y - Slope, Dir.X);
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
	const FYJJQuadBatch Batch = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, Current->Effects.Num() * EffectQuadsGuess);
	for (const FYJJEffect& Effect : Current->Effects)
	{
		const float T = FMath::Clamp(Effect.Age / FMath::Max(Effect.Life, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const FVector2f Ground = WorldToScreen(Effect.Pos);
		switch (Effect.Kind)
		{
		case EYJJEffectKind::MeteorFall:
		{
			// 떨어질 자리 표시 + 하늘에서 비스듬히 내려오는 운석
			const float RingSize = Effect.Radius * Twice * Zoom * FMath::Lerp(UI().AimRingStart, 1.f, T);
			AddQuad(Batch, Ground - FVector2f(RingSize * Half), FVector2f(RingSize), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(YJJUI::Bad, T), false);
			const FVector2f Sky = Effect.Pos + FVector2f(UI().MeteorOffsetX, -UI().MeteorFallHeight) * (1.f - T);
			const float Size = UI().MeteorDrawSize * Zoom;
			const float Angle = FMath::Atan2(UI().MeteorFallHeight, -UI().MeteorOffsetX);
			AddQuadRotated(Batch, WorldToScreen(Sky), FVector2f(Size), Angle, FxAtlas.UV(FMath::RoundToInt(UI().FxMeteor)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		case EYJJEffectKind::ChargeWave:
		{
			// 내달리는 발밑에서 퍼지는 먼지 고리
			const float Size = Effect.Radius * Twice * Zoom * FMath::Lerp(Half, 1.f, FMath::Sqrt(T));
			AddQuad(Batch, Ground - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(YJJUI::Bad, 1.f - T), false);
			AddQuad(Batch, Ground - FVector2f(Size * Half, Size * UI().PlotAnchor), FVector2f(Size), FxAtlas.UV(FxFrame(UI().FxDustFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		case EYJJEffectKind::Halt:
		{
			const float Size = Effect.Radius * Twice * Zoom;
			const float Burst = FMath::Min(T * Twice, 1.f);
			if (Burst < 1.f)
			{
				AddQuadRotated(Batch, Ground - FVector2f(0.f, Effect.Radius * Half * Zoom), FVector2f(Size), 0.f, FxAtlas.UV(FxFrame(Effect.Tag > 0 ? UI().FxInkBlastFirst : UI().FxImpactFirst, Burst)), FxAtlas.CellUV, FLinearColor::White, false);
			}
			break;
		}
		case EYJJEffectKind::Quake:
		{
			// 발구르기: 겹겹이 퍼지는 고리 셋과 먼지. 내려찍기(Tag 1)는 먹 기둥까지
			const int32 Rings = YJJData::Tune().BossStomps - 1;
			for (int32 Ring = 0; Ring < Rings; ++Ring)
			{
				const float Late = T - static_cast<float>(Ring) / (Rings * Twice);
				if (Late <= 0.f)
				{
					continue;
				}
				const float Size = Effect.Radius * Twice * Zoom * FMath::Sqrt(FMath::Min(Late * Twice, 1.f));
				AddQuad(Batch, Ground - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(YJJUI::Bad, 1.f - T), false);
			}
			const float Dust = Effect.Radius * Twice * Zoom;
			AddQuad(Batch, Ground - FVector2f(Dust * Half, Dust * UI().PlotAnchor), FVector2f(Dust), FxAtlas.UV(FxFrame(UI().FxDustFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
			if (Effect.Tag > 0)
			{
				const float Tall = Effect.Radius * UI().PillarScale * Zoom;
				AddQuad(Batch, Ground - FVector2f(Tall * Half, Tall * UI().PillarBase), FVector2f(Tall), FxAtlas.UV(FxFrame(UI().FxInkBlastFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
			}
			break;
		}
		case EYJJEffectKind::LeapShadow:
		{
			// 내려올 자리: 그림자가 점점 커지고 붉은 고리가 조여 온다
			const float Shade = Effect.Radius * Twice * Zoom * FMath::Lerp(Quarter, 1.f, T);
			AddQuad(Batch, Ground - FVector2f(Shade * Half, Shade * Quarter), FVector2f(Shade, Shade * Half), FxAtlas.UV(FMath::RoundToInt(UI().FxShadow)), FxAtlas.CellUV, FLinearColor::White, false);
			const float Ring = Effect.Radius * Twice * Zoom * FMath::Lerp(UI().AimRingStart, 1.f, T);
			AddQuad(Batch, Ground - FVector2f(Ring * Half), FVector2f(Ring), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(YJJUI::Bad, FMath::Max(T, Half)), false);
			break;
		}
		case EYJJEffectKind::MeteorBlast:
		{
			const float Size = Effect.Radius * Twice * Zoom * FMath::Lerp(UI().BlastStartScale, UI().BlastEndScale, T);
			AddQuad(Batch, Ground - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FxFrame(UI().FxBlastFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		case EYJJEffectKind::Rally:
		{
			const float Size = Effect.Radius * Zoom * T * Twice;
			AddQuad(Batch, Ground - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(FLinearColor::White, 1.f - T), false);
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
		case EYJJEffectKind::Promote:
		{
			// 사방에서 몸으로 모여드는 집중선이 번쩍했다 흩어진다
			const float Size = Effect.Radius * Zoom;
			AddQuad(Batch, WorldToScreen(Effect.Pos - FVector2f(0.f, UI().PromoteLift)) - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FxFrame(UI().FxPromoteFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		case EYJJEffectKind::SoupFall:
		{
			// 진지에서 포물선으로 날아가는 국물 덩어리 + 떨어질 자리 표시
			const float RingSize = Effect.Radius * Twice * Zoom * FMath::Lerp(UI().AimRingStart, 1.f, T);
			AddQuad(Batch, Ground - FVector2f(RingSize * Half), FVector2f(RingSize), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(YJJUI::Gold, T), false);
			const float Arc = FVector2f::Distance(Effect.From, Effect.Pos) * UI().SoupArcHeight * ParabolaPeak * T * (1.f - T);
			const FVector2f Flying = FMath::Lerp(Effect.From, Effect.Pos, T) - FVector2f(0.f, Arc);
			const float Size = UI().SoupDrawSize * Zoom;
			AddQuadRotated(Batch, WorldToScreen(Flying), FVector2f(Size), T * UI().SoupSpin * UE_TWO_PI, FxAtlas.UV(FMath::RoundToInt(UI().FxSoup)), FxAtlas.CellUV, FLinearColor::White, false);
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
			// 영웅마다 다른 휘두르기: 칼 붓 초승달, 국자 먹 튀김, 냄비 먼지 쾅, 양념 붉은 먼지 (Units.csv SwingFx·SwingTint)
			const int32 SwingType = FMath::RoundToInt(Effect.Side);
			const bool bHasType = SwingType >= 0 && SwingType < YJJData::Units().Num();
			// 공격 그림 안에 이미 폭발이 그려진 영웅은 따로 터뜨리지 않는다
			if (bHasType && YJJData::Unit(SwingType).SwingFx < 0)
			{
				break;
			}
			const float SwingFirst = bHasType && YJJData::Unit(SwingType).SwingFx > 0 ? static_cast<float>(YJJData::Unit(SwingType).SwingFx) : UI().FxSlashFirst;
			const FLinearColor SwingTint = bHasType ? YJJData::Unit(SwingType).SwingTint : FLinearColor::White;
			const float Size = Effect.Radius * (bHasType && YJJData::Unit(SwingType).SwingFx > 0 ? UI().SwingFxScale : UI().SlashScale) * Zoom;
			const FVector2f Center = Ground - FVector2f(0.f, Effect.Radius * UI().SlashLift * Zoom);
			AddQuadRotated(Batch, Center, FVector2f(Size), 0.f, FxAtlas.UV(FxFrame(SwingFirst, T)), FxAtlas.CellUV, SwingTint, Effect.Power < 0.f);
			const float Burst = Effect.Radius * UI().ImpactScale * Zoom;
			// 자리마다 다른 각도라 같은 모양이 되풀이돼 보이지 않는다
			AddQuadRotated(Batch, Center, FVector2f(Burst), FMath::Frac((Effect.Pos.X + Effect.Pos.Y) * SparkAngleSeed) * FullTurn, FxAtlas.UV(FxFrame(UI().FxImpactFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
			break;
		}
		case EYJJEffectKind::SkillWarn:
		{
			// 쓸어 버릴 원: 바깥 원은 그대로, 안쪽 원이 차오른다 (다 차면 쾅). 보스는 빨강, 아군은 흰색
			const FLinearColor Color = Effect.Side < 0.f ? YJJUI::Bad : FLinearColor::White;
			const float Full = Effect.Radius * Twice * Zoom;
			AddQuad(Batch, Ground - FVector2f(Full * Half), FVector2f(Full), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(Color, UI().SkillWarnAlpha), false);
			const float Inner = Full * T;
			AddQuad(Batch, Ground - FVector2f(Inner * Half), FVector2f(Inner), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(Color, FMath::Lerp(UI().SkillWarnFillAlpha, UI().SkillWarnFillMax, T)), false);
			if (Effect.Tag > 0)
			{
				// 하늘에서 그릇이 점점 빠르게 떨어져 원이 다 찰 때 땅에 닿는다
				const float Size = UI().BowlDrawSize * Zoom;
				const FVector2f Foot = WorldToScreen(Effect.Pos - FVector2f(0.f, UI().BowlFallHeight * (1.f - T * T)));
				AddQuad(Batch, Foot - FVector2f(Size * Half, Size * UI().BurnFoot), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxBowl)), FxAtlas.CellUV, FLinearColor::White, false);
			}
			break;
		}
		case EYJJEffectKind::SkillBlast:
		{
			const FLinearColor Color = Effect.Side < 0.f ? YJJUI::Bad : FLinearColor::White;
			const float Open = FMath::Sqrt(T);
			const float Size = Effect.Radius * Twice * Zoom * FMath::Lerp(UI().SkillBlastStart, UI().SkillBlastEnd, Open);
			const bool bInk = Effect.Tag > 0;
			if (!bInk)
			{
				AddQuad(Batch, Ground - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxRing)), FxAtlas.CellUV, YJJUI::WithAlpha(Color, 1.f - T), false);
			}
			if (Effect.Power <= 0.f && !bInk)
			{
				AddQuadRotated(Batch, Ground, FVector2f(Size * UI().SkillBlastImpact), Effect.Radius, FxAtlas.UV(FxFrame(UI().FxImpactFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
				break;
			}
			// 궁극기: 땅이 갈라지며 빛이 솟는다 (번개의 스킬은 먹 기둥)
			const float Tall = Effect.Radius * UI().PillarScale * Zoom;
			AddQuad(Batch, Ground - FVector2f(Tall * Half, Tall * UI().PillarBase), FVector2f(Tall), FxAtlas.UV(FxFrame(bInk ? UI().FxInkBlastFirst : UI().FxPillarFirst, T)), FxAtlas.CellUV, FLinearColor::White, false);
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
		case EYJJEffectKind::SoupFade:
		{
			// 국물 병사가 김이 되어 위로 흩어진다
			const float Size = Effect.Radius * Zoom * FMath::Lerp(UI().DustStartScale, UI().DustEndScale, T);
			AddQuad(Batch, Ground - FVector2f(Size * Half, Size * (Half + T)), FVector2f(Size), FxAtlas.UV(FMath::RoundToInt(UI().FxSteam)), FxAtlas.CellUV, YJJUI::WithAlpha(FLinearColor::White, UI().SoupFadeAlpha * (1.f - T)), false);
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
	const FYJJQuadBatch Batch = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, EffectQuadsGuess);
	const FLinearColor Color = YJJUI::WithAlpha(YJJUI::Highlight, UI().AimAlpha);
	const float Size = Stats.Radius * Twice * Zoom;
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
