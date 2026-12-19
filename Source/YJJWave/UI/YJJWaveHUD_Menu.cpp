// 타이틀 ("국거리 디펜스") → 월드맵 (지역 7곳, 지금은 숲지·공동묘지만 열림) → 전투
#include "CanvasTypes.h"
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Sim/YJJBattle.h"
#include "UI/YJJUIStyle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWaveGameMode.h"

void AYJJWaveHUD::DrawTexture(UTexture2D* Texture, float X, float Y, float W, float H, const FLinearColor& Color)
{
	if (!Texture || !Texture->GetResource())
	{
		return;
	}
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, Texture, 1);
	AddQuad(Batch, ViewOffset + FVector2f(X, Y) * ViewScale, FVector2f(W, H) * ViewScale, FVector2f::ZeroVector, FVector2f::UnitVector, Color, false);
}

void AYJJWaveHUD::DrawUnitSprite(int32 Unit, float CenterX, float FootY, float Size, bool bFaceLeft)
{
	if (!YJJData::Units().IsValidIndex(Unit))
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJUnitDef& Def = YJJData::Unit(Unit);
	// 메뉴(영웅 고르기 등)에 나온 큰 유닛: 큰 그림을 읽기 시작하고 그동안은 작은 그림
	RequestBigArt(Unit);
	const FYJJAtlas& Atlas = AtlasFor(Def);
	if (!Atlas.Texture || !Atlas.Texture->GetResource())
	{
		return;
	}
	// 숨쉬기 그림 (유닛마다 박자를 조금 다르게)
	const FYJJAnimRange& Idle = AnimFor(Def, EYJJAnim::Idle);
	const int32 Frame = Idle.First + FMath::FloorToInt(AnimClock * L.AnimIdleFps + CenterX) % FMath::Max(Idle.Frames, 1);
	// 크게 그리면 도트 하나가 화면 정수 픽셀이 되게 크기를 맞추고 점 샘플링 (보간으로 도트가 번지지 않게)
	float Drawn = Size * Def.ArtScale;
	const float CellPixels = Atlas.CellUV.X * Atlas.Texture->GetSizeX();
	const bool bSmoothArt = IsSmoothDrawn(Def);
	const bool bSnap = !bSmoothArt && SnapDotSize(Drawn, CellPixels, BigAtlasFor(Def) ? Def.BigDot : Def.Dot);
	const FYJJQuadBatch Batch = bSnap ? BeginPointBatch(Canvas->Canvas, Atlas.Texture, 1) : BeginBatch(Canvas->Canvas, Atlas.Texture, 1);
	// 매끈한 그림은 발 위치가 유닛마다 달라 그 자리에 맞춘다 (도트 그림은 공통 배치)
	const float FootShift = bSmoothArt ? (Half - Def.FootX) * Drawn * (bFaceLeft ? -1.f : 1.f) : 0.f;
	const FVector2f TopLeft(CenterX - Drawn * Half + FootShift, FootY - Drawn * (bSmoothArt ? FootYFor(Def) : L.FootAnchor));
	AddQuad(Batch, bSnap ? SnapToScreen(TopLeft) : ViewOffset + TopLeft * ViewScale, FVector2f(Drawn * ViewScale), Atlas.UV(Frame, RowFor(Def)), Atlas.CellUV, FLinearColor::White, bFaceLeft);
}

void AYJJWaveHUD::DrawUnitPortrait(int32 Unit, float X, float Y, float Box)
{
	// 따로 그린 초상화는 전장 그림과 달라 보여서, 칸 안에 전장과 같은 유닛 그림을 세운다
	const FYJJUILayout& L = UI();
	DrawUnitSprite(Unit, X + Box * Half, Y + Box * L.PortraitFootY, Box * L.PortraitUnitScale, false);
}

void AYJJWaveHUD::DrawMenuButton(EButton Kind, int32 Index, float X, float Y, float W, float H, const FString& Text, bool bHighlight)
{
	const FYJJButton* Hover = ButtonAt(ToVirtual(MouseScreen()));
	const bool bHover = Hover && Hover->Kind == static_cast<int32>(Kind) && Hover->Index == Index && Hover->Rect.Min == FVector2f(X, Y);
	const FLinearColor Tint = bHighlight ? YJJUI::Highlight : (bHover ? FMath::Lerp(YJJUI::PanelTint, YJJUI::Highlight, Half) : YJJUI::PanelTint);
	DrawPanel(X, Y, W, H, Tint, FMath::RoundToInt(UI().UiCard));
	// 금테 포커스는 패드로 고를 때만 (마우스면 손 가는 곳이 곧 포커스라 테가 거슬린다)
	if (bHighlight && bPadInput)
	{
		DrawPickedFrame(X, Y, W, H);
	}
	DrawLabelCentered(Text, X + W * Half, Y + H * Half, UI().MidText, YJJUI::Paper, W - UI().PanelPad);
	AddButton(Kind, Index, X, Y, W, H);
}

void AYJJWaveHUD::DrawTitle()
{
	const FYJJUILayout& L = UI();
	const float CenterX = VirtualW * Half;

	// 바닥: 첫 스테이지 땅을 화면 가득 (가로세로 비율 그대로 가운데를 잘라, 도트 하나 = 화면 정수 px), 살짝 어둡게
	UTexture2D* Ground = GroundFor(0);
	if (Ground && Ground->GetResource())
	{
		const FVector2f Tex(Ground->GetSizeX(), Ground->GetSizeY());
		const FVector2f Dots = Tex / FMath::Max(L.GroundDot, 1.f);
		const float PerDot = FMath::Max(FMath::Max(FMath::CeilToFloat(ScreenSize.Y / Dots.Y), FMath::CeilToFloat(ScreenSize.X / Dots.X)), 1.f);
		const FVector2f UVSize = ScreenSize / PerDot / Dots;
		const FYJJQuadBatch Batch = BeginPointBatch(Canvas->Canvas, Ground, 1);
		AddQuad(Batch, ViewOffset, ScreenSize, (FVector2f::UnitVector - UVSize) * Half, UVSize, FLinearColor::White, false);
	}
	DrawBox(0.f, 0.f, VirtualW, VirtualHeight, YJJUI::WithAlpha(YJJUI::Ink, L.TitleShade));

	// 가운데 아래 마지막 냄비 (김이 오른다), 양옆에 졸병 무리와 해골 무리가 노려본다
	const float PotSize = L.TitlePotSize;
	const float PotFoot = VirtualHeight * L.TitlePotY;
	if (BuildingAtlas.Texture && FxAtlas.Texture)
	{
		const FVector2f PotTopLeft(CenterX - PotSize * Half, PotFoot - PotSize * L.PotAnchorY);
		{
			const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, BuildingAtlas.Texture, SmallBatch);
			AddQuad(Batch, ViewOffset + PotTopLeft * ViewScale, FVector2f(PotSize * ViewScale), BuildingAtlas.UV(FMath::RoundToInt(L.PotCell), 0), BuildingAtlas.CellUV, FLinearColor::White, false);
		}
		const int32 Puffs = FMath::RoundToInt(L.PotSteamPuffs);
		const FYJJQuadBatch Steam = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, Puffs);
		const FVector2f Rim = PotTopLeft + FVector2f(PotSize * Half, PotSize * L.PotRimY);
		for (int32 Index = 0; Index < Puffs; ++Index)
		{
			const float Phase = FMath::Frac(AnimClock * Half + static_cast<float>(Index) / FMath::Max(Puffs, 1));
			const float Puff = PotSize * L.TitleSteamScale * FMath::Lerp(Half, 1.f, Phase);
			const FVector2f Spot = Rim + FVector2f(FMath::Sin(Phase * FullTurn + Index) * PotSize * PotSteamSpread, -PotSize * L.TitleSteamRise * Phase);
			AddQuad(Steam, ViewOffset + (Spot - FVector2f(Puff * Half)) * ViewScale, FVector2f(Puff * ViewScale), FxAtlas.UV(FMath::RoundToInt(L.FxSteam)), FxAtlas.CellUV, YJJUI::WithAlpha(FLinearColor::White, L.PotSteamAlpha * FMath::Sin(Phase * UE_PI)), false);
		}
	}
	const int32 Grunt = YJJData::Buildings().Num() > 0 ? YJJData::Building(0).Unit : INDEX_NONE;
	// 첫 스테이지 적(멧돼지)이 맞선다 (예전 해골 그림은 지금 화풍과 안 맞는다)
	const int32 Skeleton = YJJData::Units().IndexOfByPredicate([](const FYJJUnitDef& Def) { return Def.Id == TitleEnemyUnit; });
	const int32 Rows = FMath::RoundToInt(L.TitleArmyRows);
	const int32 Cols = FMath::RoundToInt(L.TitleArmyCols);
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		const float FootY = VirtualHeight * L.TitleArmyY + Row * L.TitleArmyRowGap;
		for (int32 Col = 0; Col < Cols; ++Col)
		{
			const float Offset = PotSize * Half + L.TitleArmyGap * (Col + Half) + Row * L.TitleArmyGap * Half;
			DrawUnitSprite(Grunt, CenterX - Offset, FootY, L.TitleUnitSize, false);
			DrawUnitSprite(Skeleton, CenterX + Offset, FootY, L.TitleUnitSize, true);
		}
	}

	// 제목 + 한 줄
	const float TitleY = VirtualHeight * L.TitleLogoY;
	DrawLabelCentered(YJJLoc::Get(TEXT("Title.Name")), CenterX, TitleY, L.TitleLogoSize, YJJUI::Highlight, VirtualW - L.PanelPad * Quadruple);
	DrawLabelCentered(YJJLoc::Get(TEXT("Title.Tagline")), CenterX, TitleY + L.TitleLogoSize * Half + L.TitleTaglineGap, L.BigText, YJJUI::Paper);

	// 버튼: 시작 · 옵션 · 종료
	const float W = L.TitleButtonW;
	const float H = L.TitleButtonH;
	float Y = VirtualHeight * L.TitleButtonsY;
	DrawMenuButton(EButton::TitleStart, 0, CenterX - W * Half, Y, W, H, YJJLoc::Get(TEXT("Title.Start")), true);
	Y += H + L.TitleButtonGap;
	DrawMenuButton(EButton::OpenOptions, 0, CenterX - W * Half, Y, W, H, YJJLoc::Get(TEXT("UI.Options")), false);
	Y += H + L.TitleButtonGap;
	DrawMenuButton(EButton::TitleQuit, 0, CenterX - W * Half, Y, W, H, YJJLoc::Get(TEXT("Title.Quit")), false);
	DrawLabel(YJJLoc::Get(TEXT("Title.Hint")), VirtualW - L.PanelPad, VirtualHeight - L.PanelPad - L.TinyText, L.TinyText, YJJUI::Muted, 1.f);
}

void AYJJWaveHUD::DrawWorldMap()
{
	const FYJJUILayout& L = UI();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (!Mode)
	{
		return;
	}
	FVector2f MapOrigin, MapSize;
	MapFit(MapOrigin, MapSize);
	DrawBox(0.f, 0.f, VirtualW, VirtualHeight, YJJUI::MapSea);
	DrawTexture(WorldMapTexture, MapOrigin.X, MapOrigin.Y, MapSize.X, MapSize.Y, FLinearColor::White);

	// 아직 없는 지역은 구름이 덮는다 (천천히 일렁인다). 열리면 걷힌다
	if (FxAtlas.Texture)
	{
		const int32 Puffs = FMath::RoundToInt(L.RegionCloudPuffs);
		const FYJJQuadBatch Batch = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, Puffs * YJJData::Regions().Num());
		for (const FYJJRegionDef& Region : YJJData::Regions())
		{
			if (Region.bOpen)
			{
				continue;
			}
			const FVector2f P = MapOrigin + Region.MapPos * MapSize;
			for (int32 Index = 0; Index < Puffs * RegionCloudLayers; ++Index)
			{
				// 가운데 하나 + 안쪽·바깥 고리 (겹쳐 짙게), 번호마다 다른 박자로 부풀었다 줄었다
				const int32 Slot = Index % Puffs;
				const float Angle = Slot * FullTurn / FMath::Max(Puffs - 1, 1) + Index;
				const float Ring = Slot == 0 ? 0.f : L.RegionCloudRadius * (Slot % Alternate ? Half : 1.f);
				const float Breath = 1.f + FMath::Sin(AnimClock * L.RegionCloudSpeed + Index) * L.RegionCloudBreath;
				const float Size = L.RegionCloudSize * Breath;
				const FVector2f Spot = P + FVector2f(FMath::Cos(Angle) * Ring * L.RegionCloudWide, FMath::Sin(Angle) * Ring);
				AddQuad(Batch, ViewOffset + (Spot - FVector2f(Size * Half)) * ViewScale, FVector2f(Size * ViewScale), FxAtlas.UV(FMath::RoundToInt(L.FxSteam)), FxAtlas.CellUV, FLinearColor::White, false);
			}
		}
	}
	// 창이 열려 있으면 지도 그림만 (이름·깃발·머리글이 창 뒤로 비치지 않게)
	if (MapPanel != EYJJMapPanel::None)
	{
		return;
	}
	// 지역 이름 (어두운 띠 위), 잠긴 곳은 "준비 중"
	for (const FYJJRegionDef& Region : YJJData::Regions())
	{
		const FVector2f P = MapOrigin + Region.MapPos * MapSize;
		const FString Name = YJJLoc::Get(Region.NameKey);
		float NameW = 0.f;
		MakeFont(Name, L.BigText, 1.f, 0.f, NameW);
		const float BandW = NameW + L.PanelPad * Twice;
		const float BandY = P.Y - L.RegionLabelLift - L.BigText * Half - L.PanelPad * Half;
		DrawPanel(P.X - BandW * Half, BandY, BandW, L.BigText + L.PanelPad, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanelDark));
		DrawLabelCentered(Name, P.X, P.Y - L.RegionLabelLift, L.BigText, Region.bOpen ? YJJUI::Highlight : YJJUI::Muted);
		if (!Region.bOpen)
		{
			DrawLabelCentered(YJJLoc::Get(TEXT("Map.Soon")), P.X, P.Y, L.MidText, YJJUI::Ink);
		}
	}

	// 스테이지 깃발 (킹덤러쉬식): 새 곳은 빨간 깃발(통통 뛴다), 깬 곳은 파란 깃발, 잠긴 곳은 회색. 발밑에 이름과 별
	const TConstArrayView<FYJJStageDef> Stages = YJJData::Stages();
	const FVector2f Mouse = ToVirtual(MouseScreen());
	const float Pulse = Half + Half * FMath::Sin(AnimClock * L.GlowSpeed);
	for (int32 Stage = 0; Stage < Stages.Num(); ++Stage)
	{
		const FVector2f P = MapOrigin + Stages[Stage].MapPos * MapSize;
		const bool bOpen = Mode->IsStageOpen(Stage);
		const bool bCleared = Mode->StageStars(Stage) > 0;
		// P = 깃대가 꽂힌 흙더미 자리. 깃발 그림은 그 위로 선다
		// 깃대 밑동이 P (땅)에 꽂힌다. 떠 있지 않게 발밑에 그림자, 새 곳은 깃발만 바람에 살랑 (통통 뛰지 않는다)
		const FVector2f FlagCenter = P - FVector2f(0.f, L.StageFlagSize * Half);
		const bool bHover = bOpen && FVector2f::Distance(Mouse, FlagCenter) <= L.StageFlagSize * Half;
		const float Size = L.StageFlagSize * (bHover ? L.StageNodeHover : 1.f);
		const bool bNew = bOpen && !bCleared;
		const int32 Flag = FMath::RoundToInt(!bOpen ? L.UiFlagLocked : bCleared ? L.UiFlagCleared : L.UiFlagNew);
		if (FxAtlas.Texture)
		{
			const FYJJQuadBatch Shadow = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, 1);
			const float SW = Size * L.StageFlagShadowW;
			AddQuad(Shadow, ViewOffset + (P - FVector2f(SW * Half, SW * L.BuildingShadowHeight * Half)) * ViewScale, FVector2f(SW, SW * L.BuildingShadowHeight) * ViewScale, FxAtlas.UV(FMath::RoundToInt(L.FxShadow)), FxAtlas.CellUV, FLinearColor(1.f, 1.f, 1.f, L.BuildingShadowAlpha), false);
		}
		const float Sway = bNew ? FMath::Sin(AnimClock * L.StageFlagBobSpeed) * L.StageFlagSway : 0.f;
		if (UiAtlas.Texture)
		{
			// 밑동을 축으로 살짝 기울인다 (밑동은 땅에 그대로)
			const FYJJQuadBatch FlagBatch = BeginBatch(Canvas->Canvas, UiAtlas.Texture, 1);
			// 흙더미 가운데(StageFlagFootX·StageFlagFoot)가 P = 그림자 가운데에 오게 칸을 옮긴다
			const FVector2f Pivot = P + FVector2f(Size * (Half - L.StageFlagFootX), -Size * (L.StageFlagFoot - Half)).GetRotated(FMath::RadiansToDegrees(Sway));
			AddQuadRotated(FlagBatch, ViewOffset + Pivot * ViewScale, FVector2f(Size * ViewScale), Sway, UiAtlas.UV(Flag), UiAtlas.CellUV, bNew ? FMath::Lerp(FLinearColor::White, YJJUI::Highlight, Pulse * L.StageFlagGlow) : FLinearColor::White, false);
		}
		// 이름 + 별 (어두운 띠 위)
		const FString Name = YJJLoc::Get(Stages[Stage].NameKey);
		float NameW = 0.f;
		MakeFont(Name, L.SmallText, 1.f, 0.f, NameW);
		const int32 MaxStars = FMath::RoundToInt(L.ResultStarCount);
		const float Star = L.StageStarSize;
		const float BandW = FMath::Max(NameW, MaxStars * Star) + L.PanelPad * Twice;
		const float BandY = P.Y + L.StageNameGap;
		DrawPanel(P.X - BandW * Half, BandY, BandW, L.SmallText + Star + L.PanelPad, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanelDark));
		DrawLabelCentered(Name, P.X, BandY + L.PanelPad * Half + L.SmallText * Half, L.SmallText, bOpen ? YJJUI::Paper : YJJUI::Muted);
		const float StarsLeft = P.X - MaxStars * Star * Half;
		for (int32 Index = 0; Index < MaxStars; ++Index)
		{
			const bool bEarned = Index < Mode->StageStars(Stage);
			DrawIcon(FMath::RoundToInt(L.UiStar), StarsLeft + Index * Star, BandY + L.PanelPad * Half + L.SmallText, Star, bEarned ? YJJUI::PerkTaken : YJJUI::WithAlpha(YJJUI::Ink, L.ResultStarEmptyAlpha));
		}
		const int32 StageHeat = YJJMeta::StageHeat(Mode->GetProgress(), Stage);
		// 깬 곳: 곰탕 단계와 이 스테이지 고유 전리품 모은 수
		int32 Taken = 0;
		int32 Total = 0;
		YJJMeta::StageTrophies(Mode->GetProgress(), Stage, Taken, Total);
		if (StageHeat > 0)
		{
			DrawLabelCentered(Total > 0 ? YJJLoc::Format(TEXT("Map.StageHeatTrophy"), { StageHeat, Taken, Total }) : YJJLoc::Format(TEXT("Map.StageHeat"), { StageHeat }), P.X, BandY + L.SmallText + Star + L.PanelPad + L.SmallText * Half, L.SmallText, YJJUI::Highlight);
		}
		if (bOpen && MapPanel == EYJJMapPanel::None)
		{
			AddButton(EButton::WorldStage, Stage, P.X - Size * Half, P.Y - Size, Size, Size + L.StageNameGap + L.SmallText + Star + L.PanelPad);
		}
	}

	// 머리글 + 타이틀로
	const float Pad = L.PanelPad;
	// 머리글은 어두운 판 위에 (지도 가장자리 구름이 희어서)
	DrawPanel(Pad, Pad, L.MapHeaderW, L.TitleText + L.SmallText + L.TextPad * Twice + Pad, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanelDark));
	DrawLabel(YJJLoc::Get(TEXT("Map.Title")), Pad + L.TextPad, Pad + L.TextPad, L.TitleText, YJJUI::Highlight);
	DrawLabel(YJJLoc::Get(TEXT("Map.Hint")), Pad + L.TextPad, Pad + L.TextPad + L.TitleText + Pad, L.SmallText, YJJUI::Paper, 0.f, L.MapHeaderW - L.TextPad * Twice);
	DrawMenuButton(EButton::WorldBack, 0, VirtualW - Pad - L.TitleButtonW, Pad, L.TitleButtonW, L.TitleButtonH, YJJLoc::Get(TEXT("Map.Back")), false);
}

void AYJJWaveHUD::MapFit(FVector2f& OutOrigin, FVector2f& OutSize) const
{
	// 그림 비율을 지킨다. 화면을 꽉 채우려면(cover) 넘치는 쪽이 잘리는데, 지역·스테이지 자리(+여백)가 잘리면 그만큼 덜 키운다
	const FYJJUILayout& L = UI();
	const FVector2f Art = WorldMapTexture ? FVector2f(WorldMapTexture->GetSizeX(), WorldMapTexture->GetSizeY()) : FVector2f(VirtualW, VirtualHeight);
	FVector2f Min(1.f), Max(0.f);
	for (const FYJJRegionDef& Region : YJJData::Regions())
	{
		Min = FVector2f::Min(Min, Region.MapPos);
		Max = FVector2f::Max(Max, Region.MapPos);
	}
	for (const FYJJStageDef& Stage : YJJData::Stages())
	{
		Min = FVector2f::Min(Min, Stage.MapPos);
		Max = FVector2f::Max(Max, Stage.MapPos);
	}
	const FVector2f Span = FVector2f::Max(Max - Min + FVector2f(L.MapSafeX, L.MapSafeY) * Twice, FVector2f(KINDA_SMALL_NUMBER));
	const float Contain = FMath::Min(VirtualW / Art.X, VirtualHeight / Art.Y);
	const float Cover = FMath::Max(VirtualW / Art.X, VirtualHeight / Art.Y);
	const float Safe = FMath::Min(VirtualW / (Art.X * FMath::Min(Span.X, 1.f)), VirtualHeight / (Art.Y * FMath::Min(Span.Y, 1.f)));
	const float Scale = FMath::Max(Contain, FMath::Min(Cover, Safe));
	OutSize = Art * Scale;
	// 가운데에 두되, 지역들 가운데가 화면 가운데에 오도록 잘림 쪽을 옮긴다
	const FVector2f Mid = (Min + Max) * Half;
	OutOrigin = FVector2f(VirtualW, VirtualHeight) * Half - Mid * OutSize;
	OutOrigin.X = OutSize.X >= VirtualW ? FMath::Clamp(OutOrigin.X, VirtualW - OutSize.X, 0.f) : (VirtualW - OutSize.X) * Half;
	OutOrigin.Y = OutSize.Y >= VirtualHeight ? FMath::Clamp(OutOrigin.Y, VirtualHeight - OutSize.Y, 0.f) : (VirtualHeight - OutSize.Y) * Half;
}

void AYJJWaveHUD::DrawMapButtons()
{
	// 월드맵 우측 하단: 그림 + 아래 글자 버튼 (영웅 · 주문 · 특성 · 병영 · 도감 · 랭킹). 창이 열려 있으면 왼쪽 위 닫기만
	const FYJJUILayout& L = UI();
	if (MapPanel != EYJJMapPanel::None)
	{
		if (MapPanel == EYJJMapPanel::Perks)
		{
			DrawMenuButton(EButton::MapClose, 0, L.BookPad, L.BookPad, L.BookCloseSize, L.BookCloseSize, BackGlyph, false);
		}
		return;
	}
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const int32 HeroFace = Mode && YJJData::Heroes().Num() > 0 ? YJJData::Heroes()[YJJData::HeroIndex(Mode->GetProgress().Hero)].Portrait : FMath::RoundToInt(L.UiHero);
	const int32 BarracksIcon = YJJData::Buildings().Num() > 0 ? YJJData::Building(0).IconCol : FMath::RoundToInt(L.UiSword);
	const int32 Icons[MapPanelCount] = { HeroFace, FMath::RoundToInt(L.UiMeteor), FMath::RoundToInt(L.UiBigStar), BarracksIcon, FMath::RoundToInt(L.UiPot), FMath::RoundToInt(L.UiRank) };
	const float Size = L.MapButtonSize;
	const float LabelH = L.MidText + L.PanelPad;
	const float Y = VirtualHeight - L.MapButtonMargin - Size - LabelH;
	for (int32 Index = 0; Index < MapPanelCount; ++Index)
	{
		const float X = VirtualW - L.MapButtonMargin - (MapPanelCount - Index) * Size - (MapPanelCount - 1 - Index) * L.MapButtonGap;
		const bool bHover = HoverButton(EButton::MapPanel) && ButtonAt(ToVirtual(MouseScreen()))->Index == Index;
		DrawPanel(X, Y, Size, Size, bHover ? FMath::Lerp(YJJUI::PanelTint, YJJUI::Highlight, Half) : YJJUI::PanelTint, FMath::RoundToInt(L.UiCard));
		const float Icon = Size * L.MapButtonIcon;
		if (Index == 0 && Mode && YJJData::Heroes().Num() > 0)
		{
			DrawUnitPortrait(YJJData::Heroes()[YJJData::HeroIndex(Mode->GetProgress().Hero)].Unit, X + (Size - Icon) * Half, Y + (Size - Icon) * Half, Icon);
		}
		else
		{
			DrawIcon(Icons[Index], X + (Size - Icon) * Half, Y + (Size - Icon) * Half, Icon);
		}
		// 글자는 버튼 아래 작은 판에
		DrawPanel(X - L.PanelPad * Half, Y + Size - L.PanelPad, Size + L.PanelPad, LabelH, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanelDark));
		DrawLabelCentered(YJJLoc::Get(MapPanelKeys[Index]), X + Size * Half, Y + Size - L.PanelPad + LabelH * Half, L.MidText, YJJUI::Highlight, Size);
		AddButton(EButton::MapPanel, Index, X, Y, Size, Size + LabelH);
	}
}

void AYJJWaveHUD::LayoutBook(int32 CenterSlots)
{
	// 목록·설명은 디자인 폭으로 두되, 가운데가 BookCenterMin 보다 좁아지면 둘을 같이 줄인다 (BookSideMin 비율까지)
	const FYJJUILayout& L = UI();
	const float Pad = L.BookPad;
	Book.Top = Pad * Twice + L.BookCloseSize;
	Book.Bottom = VirtualHeight - Pad;
	const float Fit = FMath::Clamp((VirtualW - Pad * Twice - L.BookCenterMin) / (L.BookListW + L.BookInfoW), L.BookSideMin, 1.f);
	Book.ListX = Pad;
	Book.ListW = L.BookListW * Fit;
	Book.InfoW = L.BookInfoW * Fit;
	Book.InfoX = VirtualW - Pad - Book.InfoW;
	Book.CenterW = Book.InfoX - (Book.ListX + Book.ListW);
	Book.CenterX = Book.ListX + Book.ListW + Book.CenterW * Half;
	// 가운데 아래 칸 줄이 가운데 폭에 들어가게, 큰 그림은 그 칸 줄(제목 글자 포함) 위에서 발이 끝나게
	const int32 Slots = FMath::Max(CenterSlots, 1);
	Book.SlotSize = FMath::Min(L.BookSlotSize, (Book.CenterW - Pad - (Slots - 1) * L.BookTileGap) / Slots);
	const float SlotTop = Book.Bottom - Pad - Book.SlotSize - L.MidText - Pad;
	Book.HeroSize = FMath::Min3(L.BookHeroSize, Book.CenterW - Pad, (SlotTop - Book.Top) / FMath::Max(L.FootAnchor, KINDA_SMALL_NUMBER));
}

void AYJJWaveHUD::DrawBookFrame(int32 CenterSlots)
{
	const FYJJUILayout& L = UI();
	LayoutBook(CenterSlots);
	DrawBox(0.f, 0.f, VirtualW, VirtualHeight, YJJUI::BookBack);
	DrawMenuButton(EButton::MapClose, 0, L.BookPad, L.BookPad, L.BookCloseSize, L.BookCloseSize, BackGlyph, false);
}

void AYJJWaveHUD::FitBookTiles(int32 Count, float Avail, int32& OutCols, float& OutSize) const
{
	const FYJJUILayout& L = UI();
	// 양옆 여백을 넉넉히 두고, 넘치면 먼저 칸을 줄이고 (최소 크기까지) 그래도 넘치면 한 줄에 하나 더
	const float Width = Book.ListW - L.BookPad * Twice;
	OutCols = FMath::Max(1, FMath::FloorToInt((Width + L.BookTileGap) / (L.BookTileSize + L.BookTileGap)));
	for (;; ++OutCols)
	{
		const int32 Rows = FMath::DivideAndRoundUp(Count, OutCols);
		const float FitW = (Width - (OutCols - 1) * L.BookTileGap) / OutCols;
		const float FitH = (Avail + L.BookTileGap) / Rows - L.BookTileGap;
		OutSize = FMath::Min3(L.BookTileSize, FitW, FitH);
		if (OutSize >= L.BookTileMin || OutCols >= Count)
		{
			return;
		}
	}
}

void AYJJWaveHUD::FitBoxGrid(int32 Count, float Cell, float Avail, int32& OutCols, float& OutCell) const
{
	const FYJJUILayout& L = UI();
	const float Width = Book.CenterW - L.BookPad * Twice;
	OutCols = FMath::Clamp(FMath::FloorToInt((Width + L.BoxGap) / (Cell + L.BoxGap)), 1, FMath::Max(FMath::RoundToInt(L.BoxCols), 1));
	const int32 Rows = FMath::DivideAndRoundUp(FMath::Max(Count, 1), OutCols);
	OutCell = FMath::Min3(Cell, (Width - (OutCols - 1) * L.BoxGap) / OutCols, (Avail + L.BoxGap) / Rows - L.BoxGap);
}

float AYJJWaveHUD::BoxDotPixels(float DrawSize, float CellDots) const
{
	// 전투에서 도트 하나가 차지하는 크기에 비례하되, 화면에서는 정수 px (점 샘플링으로 또렷하게)
	// 큰 유닛(영웅)도 상자 칸을 넘지 않게 BoxMaxDot 까지만
	const float Virtual = FMath::Clamp(FMath::RoundToFloat(DrawSize / FMath::Max(CellDots, 1.f) * UI().BoxMapScale), 1.f, FMath::Max(UI().BoxMaxDot, 1.f));
	return FMath::Max(FMath::RoundToFloat(Virtual * ViewScale), 1.f);
}

void AYJJWaveHUD::DrawBoxUnit(int32 Unit, float CenterX, float FootY, const FLinearColor& Tint, int32 DotScale)
{
	if (!YJJData::Units().IsValidIndex(Unit) || !UnitAtlas.Texture || !UnitAtlas.Texture->GetResource())
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJUnitDef& Def = YJJData::Unit(Unit);
	// 큰 유닛(영웅)은 전장과 같은 큰 그림 (읽는 동안만 Units.png 작은 그림, 그 줄은 공통 배치)
	RequestBigArt(Unit);
	const FYJJAtlas* Big = BigAtlasFor(Def);
	const FYJJAtlas* SmoothRow = Big ? nullptr : SmoothAtlasFor(Def);
	const FYJJAtlas& Atlas = Big ? *Big : (SmoothRow ? *SmoothRow : UnitAtlas);
	const FYJJAnimRange& Idle = Big || SmoothRow ? AnimFor(Def, EYJJAnim::Idle) : (Def.BigRow != INDEX_NONE ? FYJJGameDatabase::Get().DefaultAnims[static_cast<int32>(EYJJAnim::Idle)] : Def.Anim(EYJJAnim::Idle));
	const int32 Frame = Idle.First + FMath::FloorToInt(AnimClock * L.AnimIdleFps + CenterX) % FMath::Max(Idle.Frames, 1);
	if ((Big && Def.IsSmoothArt()) || SmoothRow)
	{
		// 매끈한 그림: 도트 정수 배 없이 전장 크기에 비례해 부드럽게
		const float Smooth = Def.ArtSize() * L.BoxMapScale * ViewScale * DotScale;
		const FVector2f SmoothTopLeft = SnapToScreen(FVector2f(CenterX, FootY)) - FVector2f(Smooth * Half - (Half - Def.FootX) * Smooth, Smooth * FootYFor(Def));
		const FYJJQuadBatch SmoothBatch = BeginBatch(Canvas->Canvas, Atlas.Texture, 1);
		AddQuad(SmoothBatch, SmoothTopLeft, FVector2f(Smooth), Atlas.UV(Frame, RowFor(Def)), Atlas.CellUV, Tint, false);
		return;
	}
	const float CellDots = Atlas.CellUV.X * Atlas.Texture->GetSizeX() / FMath::Max(Big ? Def.BigDot : Def.Dot, 1);
	const float Screen = CellDots * BoxDotPixels(Def.DrawSize, CellDots) * DotScale;
	// 발 가운데가 칸 가운데에 오게 (전장 그리기와 같은 FootX 보정, 큰 유닛의 작은 그림은 공통 배치라 그대로)
	const float FootShift = (Def.BigRow != INDEX_NONE && !Big) ? 0.f : FMath::RoundToFloat((Half - Def.FootX) * Screen);
	const FVector2f TopLeft = SnapToScreen(FVector2f(CenterX, FootY)) - FVector2f(FMath::RoundToFloat(Screen * Half) - FootShift, FMath::RoundToFloat(Screen * L.FootAnchor));
	const FYJJQuadBatch Batch = BeginPointBatch(Canvas->Canvas, Atlas.Texture, 1);
	AddQuad(Batch, TopLeft, FVector2f(Screen), Atlas.UV(Frame, Big ? 0 : Def.AtlasRow), Atlas.CellUV, Tint, false);
}

void AYJJWaveHUD::DrawBoxBuilding(int32 Building, float CenterX, float FootY, const FLinearColor& Tint, int32 DotScale)
{
	if (!YJJData::Buildings().IsValidIndex(Building) || !BuildingAtlas.Texture || !BuildingAtlas.Texture->GetResource())
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const float CellDots = BuildingAtlas.CellUV.X * BuildingAtlas.Texture->GetSizeX() / FMath::Max(L.BuildingDot, 1.f);
	// 병영 그림은 손그림 그대로라 부드럽게 (점 샘플링하면 도트처럼 깨져 보인다)
	const float Screen = CellDots * BoxDotPixels(L.PlotDrawSize, CellDots) * DotScale;
	const FVector2f TopLeft = SnapToScreen(FVector2f(CenterX, FootY)) - FVector2f(FMath::RoundToFloat(Screen * Half), FMath::RoundToFloat(Screen * L.PlotAnchor));
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, BuildingAtlas.Texture, 1);
	AddQuad(Batch, TopLeft, FVector2f(Screen), BuildingAtlas.UV(YJJData::Building(Building).AtlasCol, 0), BuildingAtlas.CellUV, Tint, false);
}

void AYJJWaveHUD::DrawCardBuilding(int32 Building, float CenterX, float FootY, float Size)
{
	if (!YJJData::Buildings().IsValidIndex(Building) || !BuildingAtlas.Texture || !BuildingAtlas.Texture->GetResource() || Size <= 0.f)
	{
		return;
	}
	const float Screen = Size * ViewScale;
	const FVector2f TopLeft = SnapToScreen(FVector2f(CenterX, FootY)) - FVector2f(Screen * Half, Screen * UI().PlotAnchor);
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, BuildingAtlas.Texture, 1);
	AddQuad(Batch, TopLeft, FVector2f(Screen), BuildingAtlas.UV(YJJData::Building(Building).AtlasCol, 0), BuildingAtlas.CellUV, FLinearColor::White, false);
}

void AYJJWaveHUD::DrawCheckMark(float Right, float Bottom)
{
	const FYJJUILayout& L = UI();
	const FVector2f Origin(Right - L.CheckMarkSize, Bottom - L.CheckMarkSize);
	for (const bool bInk : { true, false })
	{
		for (int32 Point = 1; Point < UE_ARRAY_COUNT(CheckMarkPoints); ++Point)
		{
			DrawLine(Origin + FVector2f(CheckMarkPoints[Point - 1][0], CheckMarkPoints[Point - 1][1]) * L.CheckMarkSize, Origin + FVector2f(CheckMarkPoints[Point][0], CheckMarkPoints[Point][1]) * L.CheckMarkSize,
				bInk ? YJJUI::Ink : YJJUI::Good, L.CheckMarkThick + (bInk ? L.BarBorder * Twice : 0.f));
		}
	}
}

void AYJJWaveHUD::DrawBoxCell(int32 Index, float X, float Y, float Size, bool bPicked, bool bEquipped, bool bLocked, TFunctionRef<void(float, float, const FLinearColor&)> DrawSprite)
{
	const FYJJUILayout& L = UI();
	const bool bHover = HoverButton(EButton::BookPick) && ButtonAt(ToVirtual(MouseScreen()))->Index == Index;
	DrawPanel(X, Y, Size, Size, bPicked ? YJJUI::Highlight : (bHover ? FMath::Lerp(YJJUI::PanelTint, YJJUI::Highlight, Half) : YJJUI::PanelTint), FMath::RoundToInt(L.UiCard));
	if (bPicked)
	{
		DrawPickedFrame(X, Y, Size, Size);
	}
	// 잠긴 것은 그림자만 (무엇이 있는지는 보이게)
	DrawSprite(X + Size * Half, Y + Size * L.BoxFoot, bLocked ? YJJUI::WithAlpha(YJJUI::Ink, L.BoxLockedAlpha) : FLinearColor::White);
	if (bEquipped)
	{
		// 그림(발이 아래쪽)을 가리지 않게 오른쪽 위에
		DrawCheckMark(X + Size - L.PanelPad, Y + L.PanelPad + L.CheckMarkSize);
	}
	AddButton(EButton::BookPick, Index, X, Y, Size, Size);
}

void AYJJWaveHUD::DrawPartyRow(int32 Index, float X, float Y, float W, float H, const FString& Name, const FString& Sub, bool bPicked, TFunctionRef<void(float, float, const FLinearColor&)> DrawSprite)
{
	const FYJJUILayout& L = UI();
	DrawPanel(X, Y, W, H, bPicked ? YJJUI::Highlight : YJJUI::PanelTint, FMath::RoundToInt(L.UiCard));
	if (bPicked)
	{
		DrawPickedFrame(X, Y, W, H);
	}
	// 왼쪽 정사각 그림 자리, 오른쪽 이름 · 한 줄
	const float Pad = L.PanelPad;
	const float Box = FMath::Min(H - Pad * Twice, W * L.PartySpriteShare);
	DrawPanel(X + Pad, Y + Pad, Box, H - Pad * Twice, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanelDark));
	DrawSprite(X + Pad + Box * Half, Y + Pad + (H - Pad * Twice) * L.BoxFoot, FLinearColor::White);
	const float TextX = X + Pad * Twice + Box;
	const float TextW = W - (TextX - X) - Pad;
	DrawLabel(Name, TextX, Y + H * Half - L.MidText, L.MidText, YJJUI::Paper, 0.f, TextW);
	DrawLabel(Sub, TextX, Y + H * Half + Pad * Quarter, L.SmallText, YJJUI::Muted, 0.f, TextW);
	if (Index != INDEX_NONE)
	{
		AddButton(EButton::BookPick, Index, X, Y, W, H);
	}
}

FString AYJJWaveHUD::BuildingSummary(int32 Building) const
{
	const FYJJBuildingDef& Def = YJJData::Building(Building);
	const FString Every = FString::Printf(TEXT("%.1f"), Def.SpawnInterval);
	if (Def.HasUnit())
	{
		return YJJLoc::Format(TEXT("UI.PlotSpawn"), { Def.SpawnCount, Every });
	}
	if (Def.Throws())
	{
		return YJJLoc::Format(TEXT("UI.PlotThrow"), { FMath::RoundToInt(Def.ThrowDamage), Def.ThrowCap, Every });
	}
	if (Def.Yield != EYJJYield::None)
	{
		return YJJLoc::Format(Def.Yield == EYJJYield::Gold ? TEXT("UI.PlotYieldGold") : TEXT("UI.PlotYieldBones"), { FMath::RoundToInt(Def.YieldAmount), Every });
	}
	return YJJLoc::Get(TEXT("UI.PlotAura"));
}

void AYJJWaveHUD::DrawBookTile(int32 Index, float X, float Y, int32 Icon, bool bPicked, bool bEquipped, float InSize)
{
	const FYJJUILayout& L = UI();
	const float Size = InSize > 0.f ? InSize : L.BookTileSize;
	const bool bHover = HoverButton(EButton::BookPick) && ButtonAt(ToVirtual(MouseScreen()))->Index == Index;
	DrawPanel(X, Y, Size, Size, bPicked ? YJJUI::Highlight : (bHover ? FMath::Lerp(YJJUI::PanelTint, YJJUI::Highlight, Half) : YJJUI::PanelTint), FMath::RoundToInt(L.UiCard));
	if (bPicked)
	{
		DrawPickedFrame(X, Y, Size, Size);
	}
	const float Inner = Size - L.PanelPad * Twice;
	DrawIcon(Icon, X + L.PanelPad, Y + L.PanelPad, Inner);
	if (bEquipped)
	{
		DrawCheckMark(X + Size - L.PanelPad, Y + Size - L.PanelPad);
	}
	AddButton(EButton::BookPick, Index, X, Y, Size, Size);
}

void AYJJWaveHUD::DrawHeroLineup()
{
	// 킹덤러쉬식 영웅 창: 왼쪽 영웅 목록 · 가운데 큰 영웅 + 출전 자리 둘 · 오른쪽 이름·설명·능력치·스킬·출전 버튼
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const TConstArrayView<FYJJHeroDef> Heroes = YJJData::Heroes();
	if (!Mode || Heroes.Num() == 0)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	DrawBookFrame(HeroSlotCount);
	const int32 Equipped = YJJData::HeroIndex(Mode->GetProgress().Hero);
	BookView = FMath::Clamp(BookView, 0, Heroes.Num() - 1);
	const FYJJHeroDef& Hero = Heroes[BookView];
	const FYJJUnitDef& Unit = YJJData::Unit(Hero.Unit);
	const float Top = Book.Top;
	const float Bottom = Book.Bottom;
	// 왼쪽: 출전 영웅 줄 (포켓몬 파티처럼 세로로). 두 번째 자리는 스테이지를 깨야 열린다
	const float ListX = Book.ListX;
	const float Pad = L.BookPad;
	DrawPanel(ListX, Top, Book.ListW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	DrawLabelCentered(YJJLoc::Get(TEXT("Book.Equipped")), ListX + Book.ListW * Half, Top + Pad, L.BigText, YJJUI::Highlight, Book.ListW - Pad * Twice);
	const float RowW = Book.ListW - Pad * Twice;
	float RowY = Top + Pad * Twice + L.BigText;
	{
		const int32 HeroUnit = Heroes[Equipped].Unit;
		DrawPartyRow(Equipped, ListX + Pad, RowY, RowW, L.PartyHeroRowH, YJJLoc::Get(YJJData::Unit(HeroUnit).NameKey), YJJLoc::Get(TEXT("Book.EquippedNow")), Equipped == BookView,
			[this, HeroUnit](float X, float Foot, const FLinearColor& Tint) { DrawBoxUnit(HeroUnit, X, Foot, Tint); });
	}
	// 가운데: 영웅 상자 (전투와 같은 비율 크기)
	const float InfoX = Book.InfoX;
	const float CenterLeft = Book.CenterX - Book.CenterW * Half;
	DrawPanel(CenterLeft, Top, Book.CenterW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	DrawLabelCentered(YJJLoc::Get(TEXT("Book.Heroes")), Book.CenterX, Top + Pad, L.BigText, YJJUI::Highlight, Book.CenterW - Pad * Twice);
	const float GridTop = Top + Pad * Twice + L.BigText;
	int32 Cols = 1;
	float Cell = L.BoxHeroCell;
	FitBoxGrid(Heroes.Num(), L.BoxHeroCell, Bottom - Pad - GridTop, Cols, Cell);
	const float GridLeft = Book.CenterX - (Cols * Cell + (Cols - 1) * L.BoxGap) * Half;
	for (int32 Index = 0; Index < Heroes.Num(); ++Index)
	{
		const int32 HeroUnit = Heroes[Index].Unit;
		DrawBoxCell(Index, GridLeft + (Index % Cols) * (Cell + L.BoxGap), GridTop + (Index / Cols) * (Cell + L.BoxGap), Cell, Index == BookView, Index == Equipped, !YJJMeta::IsHeroOpen(Mode->GetProgress(), Index),
			[this, HeroUnit](float X, float Foot, const FLinearColor& Tint) { DrawBoxUnit(HeroUnit, X, Foot, Tint); });
	}
	// 오른쪽 설명
	DrawPanel(InfoX, Top, Book.InfoW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	RowY = Top + Pad;
	DrawLabel(YJJLoc::Get(Unit.NameKey), InfoX + Pad, RowY, L.TitleText, YJJUI::Highlight, 0.f, Book.InfoW - Pad * Twice);
	RowY += L.TitleText + L.BookTitleGap;
	for (const FString& Line : WrapText(YJJLoc::Get(Hero.DescKey), L.SmallText, Book.InfoW - Pad * Twice))
	{
		DrawLabel(Line, InfoX + Pad, RowY, L.SmallText, YJJUI::Paper);
		RowY += L.TipLineH;
	}
	RowY += Pad * Half;
	// 능력치 막대 (영웅들 중 가장 높은 값 기준)
	float MaxHP = 1.f, MaxAtk = 1.f, MaxSpeed = 1.f;
	for (const FYJJHeroDef& Other : Heroes)
	{
		const FYJJUnitDef& O = YJJData::Unit(Other.Unit);
		MaxHP = FMath::Max(MaxHP, O.HP);
		MaxAtk = FMath::Max(MaxAtk, O.Damage / FMath::Max(O.AttackInterval, KINDA_SMALL_NUMBER));
		MaxSpeed = FMath::Max(MaxSpeed, O.Speed);
	}
	const TPair<const TCHAR*, float> Stats[] = {
		{ TEXT("Book.HP"), Unit.HP / MaxHP },
		{ TEXT("Book.Atk"), Unit.Damage / FMath::Max(Unit.AttackInterval, KINDA_SMALL_NUMBER) / MaxAtk },
		{ TEXT("Book.Speed"), Unit.Speed / MaxSpeed } };
	const float StatBarW = FMath::Min(L.BookStatBarW, (Book.InfoW - Pad * Twice) * Half);
	for (const TPair<const TCHAR*, float>& Stat : Stats)
	{
		DrawLabel(YJJLoc::Get(Stat.Key), InfoX + Pad, RowY, L.SmallText, YJJUI::Paper);
		DrawBar(InfoX + Book.InfoW - Pad - StatBarW, RowY + L.SmallText * Quarter, StatBarW, L.BarH, Stat.Value, YJJUI::Gold);
		RowY += L.TipLineH;
	}
	RowY += Pad * Half;
	DrawLabel(YJJLoc::Get(TEXT("Book.Skills")), InfoX + Pad, RowY, L.MidText, YJJUI::Highlight);
	RowY += L.MidText + Pad * Half;
	for (const int32 SkillIndex : Hero.Skills)
	{
		const FYJJSkillDef& Skill = YJJData::Skill(SkillIndex);
		const float Icon = L.TipLineH + Pad * Half;
		DrawIcon(Skill.Icon, InfoX + Pad, RowY, Icon);
		// 쿨타임 (오른쪽 끝) 글자 폭을 먼저 재고, 이름은 남은 자리에 (넘치면 줄인다)
		const FString Cooldown = YJJLoc::Format(TEXT("Book.Cooldown"), { FMath::RoundToInt(Skill.Cooldown) });
		float CooldownW = 0.f;
		MakeFont(Cooldown, L.SmallText, 1.f, 0.f, CooldownW);
		DrawLabel(Cooldown, InfoX + Book.InfoW - Pad, RowY + (Icon - L.SmallText) * Half, L.SmallText, YJJUI::Highlight, 1.f);
		// "이름 · 종류" 가 그대로 안 들어가면 종류를 빼고 이름만 (넘치면 줄인다)
		const float NameW = Book.InfoW - Pad * (Twice + Half) - Icon - CooldownW - L.BookCooldownGap;
		const FString Name = YJJLoc::Get(Skill.NameKey);
		const FString WithKind = Name + ListSeparator + YJJLoc::Get(*(FString(TEXT("SkillKind.")) + YJJData::SkillKindKey(Skill.Kind)));
		float WithKindW = 0.f;
		MakeFont(WithKind, L.SmallText, 1.f, 0.f, WithKindW);
		DrawLabel(WithKindW <= NameW ? WithKind : Name, InfoX + Pad * (1.f + Half) + Icon, RowY + (Icon - L.SmallText) * Half, L.SmallText, YJJUI::Paper, 0.f, NameW);
		RowY += Icon + Pad * Quarter;
	}
	// 출전 버튼
	// 아직 안 온 영웅은 언제 오는지 (그 스테이지를 깨면 합류)
	const bool bOn = BookView == Equipped;
	const bool bOpen = YJJMeta::IsHeroOpen(Mode->GetProgress(), BookView);
	const FString Label = !bOpen ? YJJLoc::Format(TEXT("UI.HeroSlotLocked"), { YJJMeta::HeroOpenStage(BookView) }) : YJJLoc::Get(bOn ? TEXT("Book.EquippedNow") : TEXT("Book.Equip"));
	DrawMenuButton(EButton::BookEquip, 0, InfoX + Pad, Bottom - Pad - L.ResultButtonH, Book.InfoW - Pad * Twice, L.ResultButtonH, Label, bOpen && !bOn);
}

void AYJJWaveHUD::DrawHeroSkills()
{
	// 주문 창: 영웅·병영·요리 창과 같은 3칸. 왼쪽 장착 주문 줄 (F1·F2·F3 고정) · 가운데 주문 상자 · 오른쪽 이름·설명·Lv 수치
	const FYJJUILayout& L = UI();
	const int32 Count = static_cast<int32>(EYJJSpell::Count);
	DrawBookFrame(SpellCenterSlots);
	BookView = FMath::Clamp(BookView, 0, Count - 1);
	const EYJJSpell Spell = static_cast<EYJJSpell>(BookView);
	const FString Key = YJJData::SpellKey(Spell);
	const float Top = Book.Top;
	const float Bottom = Book.Bottom;
	const float Pad = L.BookPad;
	const FYJJBattle* Current = Battle();

	// 주문 그림: 칸 발 위치에 맞춰 가운데 (요리 창과 같은 방식)
	const auto SpellPicture = [this](int32 Index, float Size)
	{
		const int32 Icon = SpellIcon(static_cast<EYJJSpell>(Index));
		return [this, Icon, Size](float X, float Foot, const FLinearColor& Tint)
		{
			DrawIcon(Icon, X - Size * Half, Foot - Size, Size, Tint);
		};
	};

	// 왼쪽: 장착 주문 줄 (병영 창 출전 줄처럼, 위에서부터 F1·F2·F3)
	const float ListX = Book.ListX;
	DrawPanel(ListX, Top, Book.ListW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	DrawLabelCentered(YJJLoc::Get(TEXT("Book.EquippedSpells")), ListX + Book.ListW * Half, Top + Pad, L.BigText, YJJUI::Highlight, Book.ListW - Pad * Twice);
	const float RowW = Book.ListW - Pad * Twice;
	const float RowsTop = Top + Pad * Twice + L.BigText;
	const float RowH = FMath::Min(L.PartyRowH, (Bottom - Pad - RowsTop + L.BookTileGap) / Count - L.BookTileGap);
	const float RowIcon = (RowH - L.PanelPad * Twice) * L.DexIconShare;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const EYJJSpell Each = static_cast<EYJJSpell>(Index);
		const float Y = RowsTop + Index * (RowH + L.BookTileGap);
		const FString Level = Current ? YJJLoc::Format(TEXT("Spell.LvOf"), { Current->SpellLevel(Each), YJJData::SpellMaxLevel(Each) }) : FString();
		DrawPartyRow(Index, ListX + Pad, Y, RowW, RowH, YJJLoc::Get(FString(TEXT("Spell.")) + YJJData::SpellKey(Each)), Level, Index == BookView, SpellPicture(Index, RowIcon));
		DrawLabel(FString::Printf(TEXT("F%d"), Index + 1), ListX + Pad + L.PanelPad * Half, Y + L.PanelPad * Half, L.SmallText, YJJUI::Paper);
	}

	// 가운데: 주문 상자 (모두 장착 중)
	const float CenterLeft = Book.CenterX - Book.CenterW * Half;
	DrawPanel(CenterLeft, Top, Book.CenterW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	DrawLabelCentered(YJJLoc::Get(TEXT("Book.Spells")), Book.CenterX, Top + Pad, L.BigText, YJJUI::Highlight, Book.CenterW - Pad * Twice);
	const float GridTop = Top + Pad * Twice + L.BigText;
	int32 Cols = 1;
	float Cell = L.BoxCell;
	FitBoxGrid(Count, L.BoxCell, Bottom - Pad - GridTop, Cols, Cell);
	const float GridLeft = Book.CenterX - (Cols * Cell + (Cols - 1) * L.BoxGap) * Half;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		DrawBoxCell(Index, GridLeft + (Index % Cols) * (Cell + L.BoxGap), GridTop + (Index / Cols) * (Cell + L.BoxGap), Cell, Index == BookView, true, false, SpellPicture(Index, Cell * L.DexIconShare));
	}

	// 오른쪽 설명
	const float InfoX = Book.InfoX;
	DrawPanel(InfoX, Top, Book.InfoW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	float RowY = Top + Pad;
	DrawLabel(YJJLoc::Get(TEXT("Spell.") + Key), InfoX + Pad, RowY, L.TitleText, YJJUI::Highlight, 0.f, Book.InfoW - Pad * Twice);
	RowY += L.TitleText + L.BookTitleGap;
	for (const FString& Line : WrapText(YJJLoc::Get(TEXT("SpellDesc.") + Key), L.SmallText, Book.InfoW - Pad * Twice))
	{
		DrawLabel(Line, InfoX + Pad, RowY, L.SmallText, YJJUI::Paper);
		RowY += L.TipLineH;
	}
	RowY += Pad * Half;
	TArray<FString> Stats;
	SpellText(Spell).ParseIntoArray(Stats, TEXT("\n"));
	for (const FString& Stat : Stats)
	{
		for (const FString& Line : WrapText(Stat, L.SmallText, Book.InfoW - Pad * Twice))
		{
			DrawValueLabel(Line, InfoX + Pad, RowY, L.SmallText, YJJUI::Muted, Book.InfoW - Pad * Twice);
			RowY += L.TipLineH;
		}
	}
}
