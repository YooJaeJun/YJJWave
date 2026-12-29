// 첫 화면 ("국거리 디펜스") → 월드맵 → 전투, 그리고 월드맵 위 전체 화면 창의 공통 틀
#include "CanvasTypes.h"
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Sim/YJJBattle.h"
#include "UI/YJJUIStyle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWaveGameMode.h"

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
	const int32 Frame = Idle.LoopFrame(AnimClock, L.AnimIdleFps, CenterX);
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
	const int32 Frame = Idle.LoopFrame(AnimClock, L.AnimIdleFps, CenterX);
	if ((Big && Def.IsSmoothArt()) || SmoothRow)
	{
		// 매끈한 그림: 도트 정수 배 없이 전장 크기에 비례해 부드럽게 (상자보다 큰 영웅은 BoxSmoothMax 까지만)
		const float Smooth = FMath::Min(Def.ArtSize() * L.BoxMapScale, L.BoxSmoothMax) * ViewScale * DotScale;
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

void AYJJWaveHUD::DrawCardBuilding(int32 Building, float CenterX, float FootY, float Size, const FLinearColor& Tint)
{
	if (!YJJData::Buildings().IsValidIndex(Building) || !BuildingAtlas.Texture || !BuildingAtlas.Texture->GetResource() || Size <= 0.f)
	{
		return;
	}
	const float Screen = Size * ViewScale;
	const FVector2f TopLeft = SnapToScreen(FVector2f(CenterX, FootY)) - FVector2f(Screen * Half, Screen * UI().PlotAnchor);
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, BuildingAtlas.Texture, 1);
	AddQuad(Batch, TopLeft, FVector2f(Screen), BuildingAtlas.UV(YJJData::Building(Building).AtlasCol, 0), BuildingAtlas.CellUV, Tint, false);
}

void AYJJWaveHUD::DrawTitle()
{
	// 첫 화면: 빨간 간판, 간판에 매단 식권 셋, 아래에서 졸병 떼와 짐승 떼가 솥을 사이에 두고 맞선다
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJUILayout& L = UI();
	const float CenterX = VirtualW * Half;
	UTexture2D* Ground = GroundFor(0);
	if (Ground && Ground->GetResource())
	{
		const FVector2f Tex(Ground->GetSizeX(), Ground->GetSizeY());
		const float High = Tex.Y * L.SignGroundShare;
		const float Wide = FMath::Min(High * VirtualW / VirtualHeight, Tex.X);
		const FVector2f From((Tex.X - Wide) * Half, FMath::Clamp(Tex.Y * L.SignGroundY - High * Half, 0.f, Tex.Y - High));
		DrawPiece(Ground, FBox2f(From, From + FVector2f(Wide, High)), 0.f, 0.f, VirtualW, VirtualHeight, FLinearColor::White);
	}

	// 양쪽 무리: 자리는 한 번 정해 두고 발 높이 차례로 그린다 (X·Y = 자리 비율, Z = 종류)
	if (SignCrowdSpots.Num() == 0)
	{
		FRandomStream Spots(SignCrowdSeed);
		for (int32 Index = 0; Index < FMath::RoundToInt(L.SignCrowd); ++Index)
		{
			SignCrowdSpots.Add(FVector3f(Spots.FRand(), Spots.FRand(), static_cast<float>(Index)));
		}
		SignCrowdSpots.Sort([](const FVector3f& A, const FVector3f& B) { return A.Y < B.Y; });
	}
	for (const FVector3f& Spot : SignCrowdSpots)
	{
		const int32 Index = FMath::RoundToInt(Spot.Z);
		const bool bFoe = Index % Alternate != 0;
		const FName Wanted = SignUnits[bFoe ? 1 : 0][Index / Alternate % SignUnitKinds];
		const int32 Unit = YJJData::Units().IndexOfByPredicate([Wanted](const FYJJUnitDef& Def) { return Def.Id == Wanted; });
		if (Unit == INDEX_NONE)
		{
			continue;
		}
		const float Side = FMath::Lerp(L.SignCrowdIn, L.SignCrowdOut, Spot.X);
		DrawUnitSprite(Unit, VirtualW * (bFoe ? 1.f - Side : Side), FMath::Lerp(L.SignCrowdTop, L.SignCrowdBottom, Spot.Y), YJJData::Unit(Unit).DrawSize * L.SignUnitScale, bFoe);
	}
	if (BuildingAtlas.Texture && FxAtlas.Texture)
	{
		const float PotSize = L.TitlePotSize;
		const FVector2f PotTopLeft(CenterX - PotSize * Half, VirtualHeight * L.TitlePotY - PotSize * L.PotAnchorY);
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

	// 간판
	DrawShade(0.f, 0.f, VirtualW, L.SignH, 1.f);
	DrawBox(0.f, 0.f, VirtualW, L.SignH, YJJUI::ShopRed);
	DrawBox(0.f, L.SignH, VirtualW, L.SignLine, YJJUI::ShopInk);
	for (const float ScrewX : { L.SignScrewX, VirtualW - L.SignScrewX })
	{
		DrawDisc(ScrewX, L.SignH * Half, L.SignScrew, FMath::Lerp(YJJUI::ShopRed, YJJUI::ShopInk, Half));
	}
	const float Room = VirtualW - L.SignScrewX * Quadruple;
	DrawLabelCentered(YJJLoc::Get(TEXT("Title.Name")), CenterX, L.SignNameY, L.SignName, YJJUI::ShopPaper, Room);
	DrawLabelCentered(YJJLoc::Get(TEXT("Title.Tagline")), CenterX, L.SignTagY, L.SignTag, YJJUI::ShopPink, Room);

	// 간판에 매단 식권 단추: 시작 · 옵션 · 종료
	const TPair<EButton, const TCHAR*> Tickets[] = { { EButton::TitleStart, TEXT("Title.Start") }, { EButton::OpenOptions, TEXT("Shop.Options") }, { EButton::TitleQuit, TEXT("Title.Quit") } };
	const int32 Count = UE_ARRAY_COUNT(Tickets);
	const float W = L.SignTicketW;
	const float Y = L.SignTicketY;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float X = CenterX + (Index - Count * Half) * (W + L.SignTicketGap) + L.SignTicketGap * Half;
		const bool bMain = Index == 0;
		AddButton(Tickets[Index].Key, 0, X, Y, W, L.SignTicketH);
		const bool bHover = IsHovered(Tickets[Index].Key, 0);
		for (const float StringX : { X + L.SignStringIn, X + W - L.SignStringIn })
		{
			DrawBox(StringX - L.SignString * Half, L.SignH + L.SignLine, L.SignString, Y - L.SignH - L.SignLine, YJJUI::ShopInk);
		}
		DrawSlip(X, Y, W, L.SignTicketH, bMain ? (bHover ? YJJUI::ShopRedHot : YJJUI::ShopRed) : YJJUI::ShopPaper);
		DrawLabelCentered(YJJLoc::Get(Tickets[Index].Value), X + W * Half, Y + (L.SignTicketH - L.ShopTear) * Half, L.SignTicketText, bMain ? YJJUI::ShopPaper : YJJUI::ShopInk, W - L.ShopPad * Twice);
		if (bHover)
		{
			DrawRing(X, Y, W, L.SignTicketH - L.ShopTear, L.ShopHoverW, bMain ? YJJUI::ShopInk : YJJUI::ShopRed);
		}
	}

	// 오른쪽 아래 조작 안내
	const FString Hint = YJJLoc::Get(TEXT("Title.Hint"));
	float HintW = 0.f;
	MakeFont(Hint, L.SmallText, 1.f, 0.f, HintW);
	const float PlateW = HintW + L.ShopPad * Twice;
	const float PlateH = L.SmallText + L.ShopPad;
	DrawBox(VirtualW - PlateW, VirtualHeight - PlateH, PlateW, PlateH, YJJUI::ShopInk);
	DrawLabelCentered(Hint, VirtualW - PlateW * Half, VirtualHeight - PlateH * Half, L.SmallText, YJJUI::ShopDimPaper);
}

float AYJJWaveHUD::MapFit() const
{
	// 지도 동그라미 크기: 좁은 화면에서는 가로 비율만큼 (SpotMin 까지) 줄인다
	return FMath::Clamp(VirtualW / DesignWidth, UI().SpotMin, 1.f);
}

void AYJJWaveHUD::DrawRoute(const FVector2f& From, const FVector2f& To, float Bend, bool bOpen)
{
	// 지역 사이 길: 살짝 휜 줄. 아직 못 가는 길은 끊긴 줄
	const FYJJUILayout& L = UI();
	FVector2f Before = From;
	for (int32 Step = 1; Step <= RouteSteps; ++Step)
	{
		const float T = static_cast<float>(Step) / RouteSteps;
		const FVector2f Now = FMath::Lerp(From, To, T) + FVector2f(FMath::Sin(T * UE_PI) * Bend, 0.f);
		if (bOpen || Step / RouteDash % Alternate == 0)
		{
			DrawLine(Before, Now, bOpen ? YJJUI::ShopRed : YJJUI::ShopDim, bOpen ? L.RouteW : L.RouteDotW);
		}
		Before = Now;
	}
}

void AYJJWaveHUD::DrawStageSpot(int32 Stage, const FVector2f& At, float Fit)
{
	// 스테이지 하나: 동그란 지역 그림, 그 아래를 덮는 이름표 (이름, 곰탕·전리품, 별 도장 셋)
	const FYJJUILayout& L = UI();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const FYJJStageDef& Def = YJJData::Stages()[Stage];
	const bool bOpen = Mode->IsStageOpen(Stage);
	const int32 Stars = Mode->StageStars(Stage);
	const float R = L.SpotR * Fit;
	const float W = L.SpotSlipW * Fit;
	const float H = L.SpotSlipH * Fit;
	const float X = At.X - W * Half;
	const float Y = At.Y + R - L.SpotSlipUp * Fit;
	if (bOpen)
	{
		AddButton(EButton::WorldStage, Stage, At.X - R, At.Y - R, R * Twice, Y + H - At.Y + R);
		if (IsHovered(EButton::WorldStage, Stage))
		{
			DrawDisc(At.X, At.Y, R + L.SpotRing * Twice * Fit, YJJUI::ShopRed);
		}
	}
	const float Tone = bOpen ? 1.f : L.SpotLockTint;
	const float Cell = R * Twice * YJJUI::SpotCellScale;
	DrawPiece(SpotTexture, YJJUI::SpotCell(Def.Region), At.X - Cell * Half, At.Y - Cell * Half, Cell, Cell, FLinearColor(Tone, Tone, Tone, 1.f));

	const float Head = L.SpotSlipHead * Fit;
	const float Pad = L.ShopPad * Fit;
	DrawSlip(X, Y, W, H, bOpen ? YJJUI::ShopPaper : YJJUI::ShopSpent);
	DrawBox(X, Y, W, Head, !bOpen ? YJJUI::ShopCool : (Stars > 0 ? YJJUI::ShopInk : YJJUI::ShopRed));
	DrawLabelCentered(YJJLoc::Get(Def.NameKey), At.X, Y + Head * Half, L.SpotName * Fit, YJJUI::ShopPaper, W - Pad * Twice);
	const int32 MaxStars = FMath::RoundToInt(L.ResultStarCount);
	const float DotStep = L.SpotDotStep * Fit;
	const float DotR = L.SpotDotR * Fit;
	const float NoteY = Y + L.SpotNoteY * Fit;
	const float DotsX = X + W - Pad - DotR - (MaxStars - 1) * DotStep;
	for (int32 Index = 0; Index < MaxStars; ++Index)
	{
		DrawRimDisc(DotsX + Index * DotStep, NoteY, DotR, L.SpotDotLine, bOpen ? YJJUI::ShopRed : YJJUI::ShopDim, Index < Stars ? YJJUI::ShopRed : (bOpen ? YJJUI::ShopPaper : YJJUI::ShopSpent));
	}
	int32 Taken = 0;
	int32 Total = 0;
	YJJMeta::StageTrophies(Mode->GetProgress(), Stage, Taken, Total);
	const int32 Heat = YJJMeta::StageHeat(Mode->GetProgress(), Stage);
	const FString Note = !bOpen ? YJJLoc::Get(TEXT("Book.Locked")) : Heat <= 0 ? FString() : Total > 0 ? YJJLoc::Format(TEXT("Map.StageHeatTrophy"), { Heat, Taken, Total }) : YJJLoc::Format(TEXT("Map.StageHeat"), { Heat });
	DrawLabelLeftMiddle(Note, X + Pad, NoteY, L.SpotNote * Fit, YJJUI::ShopDim, 0.f, DotsX - DotR - X - Pad * Twice);
}

void AYJJWaveHUD::DrawWorldMap()
{
	// 월드맵: 종이 한 장. 동그란 지역 그림들을 빨간 길이 잇는다
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJUILayout& L = UI();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	DrawBox(0.f, 0.f, VirtualW, VirtualHeight, YJJUI::ShopPoster);
	if (!Mode || MapPanel != EYJJMapPanel::None)
	{
		return;
	}
	DrawBox(0.f, 0.f, VirtualW, L.ShopBand, YJJUI::ShopRed);
	DrawBox(0.f, VirtualHeight - L.ShopBand, VirtualW, L.ShopBand, YJJUI::ShopRed);
	const TConstArrayView<FYJJStageDef> Stages = YJJData::Stages();
	const TConstArrayView<FYJJRegionDef> Regions = YJJData::Regions();
	const FVector2f Paper(VirtualW, VirtualHeight);
	const float Fit = MapFit();

	// 길: 스테이지를 차례로 잇고, 그 뒤로 아직 없는 지역까지
	TArray<TPair<FVector2f, bool>> Stops;
	for (int32 Stage = 0; Stage < Stages.Num(); ++Stage)
	{
		Stops.Emplace(Stages[Stage].MapPos * Paper, Mode->IsStageOpen(Stage));
	}
	for (const FYJJRegionDef& Region : Regions)
	{
		if (!Region.bOpen)
		{
			Stops.Emplace(Region.MapPos * Paper, false);
		}
	}
	for (int32 Index = 1; Index < Stops.Num(); ++Index)
	{
		DrawRoute(Stops[Index - 1].Key, Stops[Index].Key, Index % Alternate ? -L.RouteBend : L.RouteBend, Stops[Index].Value);
	}

	// 아직 없는 지역: 빈 동그라미에 "준비 중" 도장
	const float EmptyR = L.SpotEmptyR * Fit;
	for (const FYJJRegionDef& Region : Regions)
	{
		if (Region.bOpen)
		{
			continue;
		}
		const FVector2f At = Region.MapPos * Paper;
		const float Cell = EmptyR * Twice * YJJUI::SpotCellScale;
		DrawPiece(SpotTexture, YJJUI::SpotCell(YJJUI::SpotEmpty), At.X - Cell * Half, At.Y - Cell * Half, Cell, Cell, FLinearColor::White);
		DrawLabelCentered(YJJLoc::Get(Region.NameKey), At.X, At.Y - L.SpotEmptyNameY * Fit, L.SpotEmptyName * Fit, YJJUI::ShopDim, EmptyR * Twice - L.ShopPad * Twice);
		const float StampY = At.Y + L.SpotEmptyStampY * Fit;
		PushTurn(At.X, StampY, -L.SpotTilt, Fit);
		DrawStamp(YJJLoc::Get(TEXT("Map.Soon")), At.X, StampY, L.SpotEmptyStamp, YJJUI::ShopDim, YJJUI::ShopPosterName);
		PopTurn();
	}
	for (int32 Stage = 0; Stage < Stages.Num(); ++Stage)
	{
		DrawStageSpot(Stage, Stops[Stage].Key, Fit);
	}

	// 머리글: 왼쪽 위 제목, 오른쪽 위 영혼, 왼쪽 아래 돌아가기
	const float X = L.MapTitleX;
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Map.Title")), X, L.MapTitleY, L.MapTitle, YJJUI::ShopInk, 0.f, VirtualW * Half - X);
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Map.Hint")), X, L.MapHintY, L.MapHintText, YJJUI::ShopDim, 0.f, VirtualW * Quarter);
	DrawLabelLeftMiddle(YJJLoc::Format(TEXT("Shop.Souls"), { FormatCount(Mode->GetProgress().Souls) }), VirtualW - X, L.MapSoulY, L.MapSoulText, YJJUI::ShopRed, 1.f, VirtualW * Quarter);
	DrawBackText(EButton::WorldBack, X, VirtualW * Quarter);
}

void AYJJWaveHUD::DrawMapButtons()
{
	// 월드맵 오른쪽 아래: 걸이에 걸린 창 식권 여섯 (영웅 · 주문 · 특성 · 병영 · 도감 · 랭킹)
	if (MapPanel != EYJJMapPanel::None)
	{
		return;
	}
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJUILayout& L = UI();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const int32 Icons[MapPanelCount] = { INDEX_NONE, FMath::RoundToInt(L.UiMeteor), FMath::RoundToInt(L.UiBigStar), INDEX_NONE, FMath::RoundToInt(L.UiPot), FMath::RoundToInt(L.UiRank) };
	const float W = L.RailTicketW;
	const float H = L.RailTicketH;
	const float Total = MapPanelCount * W + (MapPanelCount - 1) * L.RailTicketGap;
	const float Left = VirtualW - L.RailRight - Total;
	const float Y = L.RailY + L.ShopTicketHang;
	DrawRail(Left - L.RailEnd, L.RailY, Total + L.RailEnd * Twice);
	for (int32 Index = 0; Index < MapPanelCount; ++Index)
	{
		const float X = Left + Index * (W + L.RailTicketGap);
		const float StripY = Y + H - L.ShopTear - L.RailStrip;
		AddButton(EButton::MapPanel, Index, X, Y, W, H);
		const bool bHover = IsHovered(EButton::MapPanel, Index);
		DrawSlip(X, Y, W, H, YJJUI::ShopPaper);
		if (static_cast<EYJJMapPanel>(Index) == EYJJMapPanel::Heroes && Mode && YJJData::Heroes().Num() > 0)
		{
			// 출전 중인 영웅 얼굴 (식권 위쪽을 꽉 채운다)
			const FBox2f Face = YJJUI::PosterTicketCell(YJJData::HeroIndex(Mode->GetProgress().Hero));
			const float Tall = StripY - Y;
			const float Wide = Tall * Face.GetSize().X / Face.GetSize().Y;
			const float Cut = Wide > W ? Face.GetSize().X * (1.f - W / Wide) * Half : 0.f;
			DrawPiece(PosterTexture, FBox2f(Face.Min + FVector2f(Cut, 0.f), Face.Max - FVector2f(Cut, 0.f)), X, Y, W, Tall, FLinearColor::White);
		}
		else if (static_cast<EYJJMapPanel>(Index) == EYJJMapPanel::Barracks && YJJData::Buildings().Num() > 0)
		{
			DrawTicketUnit(YJJData::Building(0).Unit, X + W * Half, StripY - L.ShopPad * Quarter, L.RailIcon, FLinearColor::White);
		}
		else
		{
			DrawIcon(Icons[Index], X + (W - L.RailIcon) * Half, Y + L.RailIconY, L.RailIcon);
		}
		DrawBox(X, StripY, W, L.RailStrip, bHover ? YJJUI::ShopRed : YJJUI::ShopInk);
		DrawLabelCentered(YJJLoc::Get(MapPanelKeys[Index]), X + W * Half, StripY + L.RailStrip * Half, L.RailText, YJJUI::ShopPaper, W - L.ShopPad);
		if (bHover)
		{
			DrawRing(X, Y, W, H - L.ShopTear, L.ShopHoverW, YJJUI::ShopRed);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// 전체 화면 창 공통: 왼쪽 식권 줄 · 가운데 칸 · 오른쪽 차림표

void AYJJWaveHUD::LayoutBook()
{
	// 가운데가 BookCenterMin 보다 좁아지면 양옆을 같이 줄인다 (BookSideMin 비율까지)
	const FYJJUILayout& L = UI();
	Book.Fit = FMath::Clamp((VirtualW - L.BookCenterMin) / (L.BookListW + L.BookInfoW), L.BookSideMin, 1.f);
	Book.ListW = L.BookListW * Book.Fit;
	Book.InfoW = L.BookInfoW * Book.Fit;
	Book.InfoX = VirtualW - Book.InfoW;
	Book.TextX = Book.InfoX + L.WinInfoX * Book.Fit;
	Book.TextRight = VirtualW - L.WinInfoX * Book.Fit;
	Book.CenterX = (Book.ListW + Book.InfoX) * Half;
	Book.CenterW = Book.InfoX - Book.ListW;
}

void AYJJWaveHUD::DrawBackText(EButton Kind, float X, float W)
{
	// "ESC 돌아가기": 글자뿐인 단추
	const FYJJUILayout& L = UI();
	AddButton(Kind, 0, X, L.ShopBackY - L.ShopBackH * Half, W * Half, L.ShopBackH);
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.Back")), X, L.ShopBackY, L.ShopNoteText, IsHovered(Kind, 0) ? YJJUI::ShopRed : YJJUI::ShopDim, 0.f, W * Half);
}

void AYJJWaveHUD::DrawHeadPair(const FString& Head, const FString& Note, float X0, float X1, const FLinearColor& NoteColor)
{
	// 줄 제목과 오른쪽 끝 숫자
	const FYJJUILayout& L = UI();
	float NoteW = 0.f;
	MakeFont(Note, L.WinHeadNote, 1.f, 0.f, NoteW);
	DrawLabelLeftMiddle(Head, X0, L.WinHeadY, L.WinHead, YJJUI::ShopInk, 0.f, X1 - X0 - NoteW - L.ShopLeaderGap);
	DrawLabelLeftMiddle(Note, X1, L.WinHeadY, L.WinHeadNote, NoteColor, 1.f);
}

void AYJJWaveHUD::DrawBookFrame(const FString& Head, const FString& Note, bool bInfo)
{
	const FYJJUILayout& L = UI();
	LayoutBook();
	DrawBox(0.f, 0.f, VirtualW, VirtualHeight, YJJUI::ShopPaper);
	DrawBox(0.f, 0.f, Book.ListW, VirtualHeight, YJJUI::ShopPoster);
	DrawBox(0.f, 0.f, VirtualW, L.ShopBand, YJJUI::ShopRed);
	DrawBox(Book.ListW, L.ShopBand, L.ShopFrame, VirtualHeight - L.ShopBand, YJJUI::ShopInk);
	const float Pad = L.WinPadX * Book.Fit;
	DrawHeadPair(Head, Note, Pad, Book.ListW - Pad, YJJUI::ShopRed);
	DrawRail(Pad - L.RailEnd, L.WinRailY, Book.ListW - Pad * Twice + L.RailEnd * Twice);
	if (bInfo)
	{
		DrawBox(Book.InfoX, L.ShopBand, L.ShopFrame, VirtualHeight - L.ShopBand, YJJUI::ShopInk);
	}
	const float BackX = bInfo ? Book.TextX : Book.ListW + L.WinGridX * Book.Fit;
	DrawBackText(EButton::MapClose, BackX, Book.TextRight - BackX);
}

void AYJJWaveHUD::DrawInfoHead(const FString& Title, const FLinearColor& Color)
{
	// 차림표 머리: 제목과 두 줄
	const FYJJUILayout& L = UI();
	const float W = Book.TextRight - Book.TextX;
	DrawLabelLeftMiddle(Title, Book.TextX, L.WinHeadY, L.WinTitle, Color, 0.f, W);
	DrawBox(Book.TextX, L.ShopRuleY, W, L.ShopHeadLine, YJJUI::ShopInk);
	DrawBox(Book.TextX, L.ShopRuleY + L.ShopHeadLine + L.ShopFrame, W, Twice, YJJUI::ShopInk);
}

float AYJJWaveHUD::DrawInfoText(const FString& Text, float Y, float Size, const FLinearColor& Color)
{
	// 차림표 설명: 폭에 맞춰 줄을 나누고 다음 줄 높이를 돌려준다
	const FYJJUILayout& L = UI();
	const float W = Book.TextRight - Book.TextX;
	for (const FString& Line : WrapText(Text, Size, W))
	{
		DrawValueLabel(Line, Book.TextX, Y, Size, Color, W);
		Y += Size + L.ShopDescStep - L.ShopNoteText;
	}
	return Y;
}

void AYJJWaveHUD::DrawInfoSlab(EButton Kind, const FString& Text, bool bCan, bool bMain, bool bDim)
{
	// 차림표 맨 아래 단추 (bCan = 눌린다, bMain = 빨강, bDim = 흐린 판에 까닭만)
	const FYJJUILayout& L = UI();
	const float W = Book.TextRight - Book.TextX;
	if (bCan)
	{
		AddButton(Kind, 0, Book.TextX, L.ShopEquipY, W, L.ShopEquipH);
	}
	const FLinearColor Ready = IsHovered(Kind, 0) ? YJJUI::ShopRedHot : YJJUI::ShopRed;
	DrawSlab(Book.TextX, L.ShopEquipY, W, L.ShopEquipH, Text, L.ShopEquipText, bDim ? YJJUI::ShopCool : (bMain ? Ready : YJJUI::ShopInk), YJJUI::ShopPaper);
	if (bCan && !bMain && IsHovered(Kind, 0))
	{
		DrawRing(Book.TextX, L.ShopEquipY, W, L.ShopEquipH, L.ShopHoverW, YJJUI::ShopRed);
	}
}

void AYJJWaveHUD::FitBoxGrid(int32 Count, int32& OutCols, float& OutCell) const
{
	// 칸이 가장 커지는 열 수를 고른다 (BoxCell 보다 크지 않게, 같으면 줄이 적은 쪽, 그래도 같으면 열이 적은 쪽)
	const FYJJUILayout& L = UI();
	const float Width = Book.CenterW - L.WinGridX * Book.Fit * Twice;
	const float Tall = VirtualHeight - L.WinGridEnd - L.WinGridY;
	OutCols = 1;
	OutCell = 0.f;
	int32 BestRows = 0;
	for (int32 Cols = 1; Cols <= FMath::Max(FMath::RoundToInt(L.BoxCols), 1); ++Cols)
	{
		const int32 Rows = FMath::DivideAndRoundUp(FMath::Max(Count, 1), Cols);
		const float Cell = FMath::Min3(L.BoxCell, (Width - (Cols - 1) * L.BoxGap) / Cols, ((Tall + L.BoxGap) / Rows - L.BoxGap) / FMath::Max(L.BoxTall, KINDA_SMALL_NUMBER));
		if (Cell > OutCell || (Cell == OutCell && Rows < BestRows))
		{
			BestRows = Rows;
			OutCols = Cols;
			OutCell = Cell;
		}
	}
}

void AYJJWaveHUD::DrawBoxGrid(const FString& Head, const FString& Note, int32 Count, TFunctionRef<void(int32, float, float, float)> DrawCell)
{
	// 가운데 칸들: 줄 제목을 칸 줄 폭에 맞추고 칸마다 DrawCell(번호, x, y, 칸 너비)
	const FYJJUILayout& L = UI();
	int32 Cols = 1;
	float Cell = L.BoxCell;
	FitBoxGrid(Count, Cols, Cell);
	const float Wide = Cols * Cell + (Cols - 1) * L.BoxGap;
	const float Left = Book.CenterX - Wide * Half;
	DrawHeadPair(Head, Note, Left, Left + Wide, YJJUI::ShopDim);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		DrawCell(Index, Left + Index % Cols * (Cell + L.BoxGap), L.WinGridY + Index / Cols * (Cell * L.BoxTall + L.BoxGap), Cell);
	}
}

void AYJJWaveHUD::DrawBoxCell(int32 Index, float X, float Y, float Cell, const FString& Name, const FString& Tag, bool bPicked, bool bLocked, TFunctionRef<void(float, float, float, float, const FLinearColor&)> DrawSprite)
{
	const FYJJUILayout& L = UI();
	const float H = Cell * L.BoxTall;
	const float Strip = Cell * L.WinCellStrip;
	const float StripY = Y + H - L.ShopTear - Strip;
	const float Pad = Cell * L.WinCellHead;
	AddButton(EButton::BookPick, Index, X, Y, Cell, H);
	DrawSlip(X, Y, Cell, H, bLocked ? YJJUI::ShopSpent : YJJUI::ShopPaper);
	// 잠긴 것은 그림자만 (무엇이 있는지는 보이게)
	DrawSprite(X + Cell * Half, StripY - Pad * Half, Cell - Pad, StripY - Y - Pad * (1.f + Half), bLocked ? YJJUI::WithAlpha(YJJUI::ShopInk, L.WinShadow) : FLinearColor::White);
	DrawBox(X, StripY, Cell, Strip, bPicked ? YJJUI::ShopRed : (bLocked ? YJJUI::ShopCool : YJJUI::ShopInk));
	DrawLabelCentered(Name, X + Cell * Half, StripY + Strip * Half, Cell * L.WinCellName, YJJUI::ShopPaper, Cell - Pad * Half);
	if (bLocked)
	{
		const float StampX = X + Cell * Half;
		const float StampY = (Y + StripY) * Half;
		PushTurn(StampX, StampY, L.WinCellTilt);
		DrawStamp(YJJLoc::Get(TEXT("Book.Locked")), StampX, StampY, Cell * L.WinCellStamp, YJJUI::ShopDim, YJJUI::ShopSpent);
		PopTurn();
	}
	if (!Tag.IsEmpty())
	{
		const float TagText = Cell * L.WinCellTag;
		float TagW = 0.f;
		MakeFont(Tag, TagText, 1.f, 0.f, TagW);
		TagW = FMath::Min(TagW + Pad, Cell);
		DrawBox(X + Cell - TagW, Y, TagW, TagText + Pad * Half, YJJUI::ShopRed);
		DrawLabelCentered(Tag, X + Cell - TagW * Half, Y + (TagText + Pad * Half) * Half, TagText, YJJUI::ShopPaper, TagW);
	}
	if (bPicked || IsHovered(EButton::BookPick, Index))
	{
		DrawRing(X, Y, Cell, H - L.ShopTear, L.ShopHoverW, YJJUI::ShopRed);
	}
}

void AYJJWaveHUD::DrawPartyTicket(int32 Slot, int32 Count, int32 Pick, const FString& Number, const FString& Name, const FString& Note, const FString& Value, TFunctionRef<void(float, float, float, float, const FLinearColor&)> DrawSprite)
{
	// 왼쪽 식권 줄 한 장: 번호 토막 · 그림 · 이름과 값. Pick 이 INDEX_NONE 이면 빈 자리
	const FYJJUILayout& L = UI();
	const float Pitch = FMath::Min(L.WinRowPitch, (VirtualHeight - L.WinRowY) / FMath::Max(Count, 1));
	const float H = FMath::Min(L.WinRowH, Pitch - L.WinRowGap);
	const float Y = L.WinRowY + Slot * Pitch;
	const float X = L.WinPadX * Book.Fit;
	const float W = Book.ListW - X * Twice;
	const float Stub = L.WinRowNoW * Book.Fit;
	const float Pad = L.ShopPad * Half;
	const bool bEmpty = Pick == INDEX_NONE;
	const bool bPicked = !bEmpty && Pick == BookView;
	DrawSlip(X, Y, W, H, bEmpty ? YJJUI::ShopSpent : YJJUI::ShopPaper);
	DrawBox(X, Y, Stub, H - L.ShopTear, bPicked ? YJJUI::ShopRed : (bEmpty ? YJJUI::ShopCool : YJJUI::ShopInk));
	DrawLabelCentered(Number, X + Stub * Half, Y + (H - L.ShopTear) * Half, L.WinRowNo * Book.Fit, YJJUI::ShopPaper, Stub - Pad);
	const float TextX = X + W * L.WinRowArt;
	const float Right = X + W - Pad * Twice;
	const float Bottom = Y + H - L.ShopTear;
	DrawSprite((X + Stub + TextX) * Half, Bottom - Pad, TextX - X - Stub - Pad * Triple, H - L.ShopTear - Pad * Twice, FLinearColor::White);
	// 값이 있으면 이름 아래 작은 이름표와 값, 없으면 설명을 줄 나눠
	float NameY = Y + H * Quarter + Pad;
	if (Value.IsEmpty() && !Name.IsEmpty())
	{
		// 값이 없는 식권은 긴 이름을 두 줄로
		const TArray<FString> NameLines = WrapText(Name, L.WinRowName, Right - TextX);
		for (int32 Line = 0; Line + 1 < NameLines.Num(); ++Line)
		{
			DrawLabelLeftMiddle(NameLines[Line], TextX, NameY, L.WinRowName, bEmpty ? YJJUI::ShopDim : YJJUI::ShopInk, 0.f, Right - TextX);
			NameY += L.WinRowName + Pad;
		}
		DrawLabelLeftMiddle(NameLines.Last(), TextX, NameY, L.WinRowName, bEmpty ? YJJUI::ShopDim : YJJUI::ShopInk, 0.f, Right - TextX);
	}
	else
	{
		DrawLabelLeftMiddle(Name, TextX, NameY, L.WinRowName, bEmpty ? YJJUI::ShopDim : YJJUI::ShopInk, 0.f, Right - TextX);
	}
	const float ValueY = Bottom - H * Quarter - Pad;
	if (!Value.IsEmpty())
	{
		float NoteW = 0.f;
		MakeFont(Note, L.WinRowNote, 1.f, 0.f, NoteW);
		DrawLabelLeftMiddle(Note, TextX, ValueY, L.WinRowNote, YJJUI::ShopDim, 0.f);
		DrawLabelLeftMiddle(Value, Right, ValueY, L.WinRowValue * Book.Fit, YJJUI::ShopInk, 1.f, Right - TextX - NoteW - Pad);
	}
	else
	{
		float LineY = NameY + L.WinRowName * Half + Pad;
		for (const FString& Line : WrapText(Note, L.WinRowNote, Right - TextX))
		{
			if (LineY + L.WinRowNote > Bottom)
			{
				break;
			}
			DrawLabel(Line, TextX, LineY, L.WinRowNote, YJJUI::ShopDim, 0.f, Right - TextX);
			LineY += L.WinRowNote + L.CardLineGap;
		}
	}
	if (!bEmpty)
	{
		AddButton(EButton::BookPick, Pick, X, Y, W, H);
		if (!bPicked && IsHovered(EButton::BookPick, Pick))
		{
			DrawRing(X, Y, W, H - L.ShopTear, L.ShopHoverW, YJJUI::ShopRed);
		}
	}
}

void AYJJWaveHUD::DrawFitIcon(int32 Icon, float CenterX, float FootY, float RoomW, float RoomH, const FLinearColor& Tint)
{
	const float Size = FMath::Min(RoomW, RoomH) * UI().WinIconArt;
	DrawIcon(Icon, CenterX - Size * Half, FootY - (RoomH + Size) * Half, Size, Tint);
}

void AYJJWaveHUD::DrawFitBuilding(int32 Building, float CenterX, float FootY, float RoomW, float RoomH, const FLinearColor& Tint)
{
	const float Share = FMath::Max(UI().CardBuildingArtH, KINDA_SMALL_NUMBER);
	DrawCardBuilding(Building, CenterX, FootY, FMath::Min(RoomW, RoomH) / Share, Tint);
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

void AYJJWaveHUD::DrawHeroSkills()
{
	// 주문 창: 왼쪽 장착 주문 (F1·F2·F3 고정) · 가운데 주문 칸 · 오른쪽 차림표 (설명·Lv 수치)
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJUILayout& L = UI();
	const FYJJBattle* Current = Battle();
	const int32 Count = static_cast<int32>(EYJJSpell::Count);
	BookView = FMath::Clamp(BookView, 0, Count - 1);
	const FString Total = YJJLoc::Format(TEXT("Shop.OutOf"), { Count, Count });
	DrawBookFrame(YJJLoc::Get(TEXT("Shop.SpellHead")), Total);
	const auto NameOf = [](int32 Index) { return YJJLoc::Get(FString(TEXT("Spell.")) + YJJData::SpellKey(static_cast<EYJJSpell>(Index))); };
	const auto LevelOf = [Current](int32 Index)
	{
		const EYJJSpell Spell = static_cast<EYJJSpell>(Index);
		return YJJLoc::Format(TEXT("Shop.OutOf"), { Current->SpellLevel(Spell), YJJData::SpellMaxLevel(Spell) });
	};
	const auto Picture = [this](int32 Index)
	{
		return [this, Index](float X, float Foot, float RoomW, float RoomH, const FLinearColor& Tint) { DrawFitIcon(SpellIcon(static_cast<EYJJSpell>(Index)), X, Foot, RoomW, RoomH, Tint); };
	};
	for (int32 Index = 0; Index < Count; ++Index)
	{
		DrawPartyTicket(Index, Count, Index, YJJLoc::Get(FString(TEXT("Key.")) + YJJData::SpellKey(static_cast<EYJJSpell>(Index))), NameOf(Index), YJJLoc::Get(TEXT("Shop.Level")), LevelOf(Index), Picture(Index));
	}
	DrawBoxGrid(YJJLoc::Get(TEXT("Book.Spells")), Total, Count, [&](int32 Index, float X, float Y, float Cell)
	{
		DrawBoxCell(Index, X, Y, Cell, NameOf(Index), FString(), Index == BookView, false, Picture(Index));
	});

	const EYJJSpell Spell = static_cast<EYJJSpell>(BookView);
	DrawInfoHead(NameOf(BookView), YJJUI::ShopInk);
	DrawFitIcon(SpellIcon(Spell), (Book.TextX + Book.TextRight) * Half, L.WinArtY + L.WinArtH, L.WinArtH, L.WinArtH, FLinearColor::White);
	float Y = DrawInfoText(YJJLoc::Get(FString(TEXT("SpellDesc.")) + YJJData::SpellKey(Spell)), L.WinDescY, L.ShopNoteText, YJJUI::ShopInk) + L.WinSectionGap;
	DrawBox(Book.TextX, Y, Book.TextRight - Book.TextX, Twice, YJJUI::ShopInk);
	Y += L.WinSectionGap;
	TArray<FString> Stats;
	SpellText(Spell).ParseIntoArray(Stats, TEXT("\n"));
	for (const FString& Stat : Stats)
	{
		Y = DrawInfoText(Stat, Y, L.ShopNoteText, YJJUI::ShopInk) + L.CardLineGap;
	}
}
