// 국밥집 화면 틀: 강철 판·식권·도장·차림표. 납작한 종이와 먹, 빨강만 쓰고 글자에 테두리를 두르지 않는다
#include "CanvasTypes.h"
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Meta/YJJMeta.h"
#include "Sim/YJJBattle.h"
#include "UI/YJJUIStyle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWaveGameMode.h"

// ---------------------------------------------------------------------------------------------
// 그리기 도구

void AYJJWaveHUD::DrawPiece(UTexture2D* Texture, const FBox2f& Pixels, float X, float Y, float W, float H, const FLinearColor& Color)
{
	if (!Texture || !Texture->GetResource() || W <= 0.f || H <= 0.f || Color.A <= 0.f)
	{
		return;
	}
	const FVector2f Full(Texture->GetSizeX(), Texture->GetSizeY());
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, Texture, 1);
	AddQuad(Batch, ViewOffset + FVector2f(X, Y) * ViewScale, FVector2f(W, H) * ViewScale, Pixels.Min / Full, (Pixels.Max - Pixels.Min) / Full, Color, false);
}

void AYJJWaveHUD::DrawShade(float X, float Y, float W, float H, float Alpha)
{
	// 번진 그림자를 9칸으로 늘린다 (모서리는 그대로)
	const FYJJUILayout& L = UI();
	const float Corner = L.ShopShadeCorner;
	const FBox2f& Cell = YJJUI::ShopShadeCell;
	const float X0 = X - L.ShopShadeOut + L.ShopShadeX;
	const float Y0 = Y - L.ShopShadeOut + L.ShopShadeY;
	const float Xs[NineSlice + 1] = { X0, X0 + Corner, X0 + W + L.ShopShadeOut * Twice - Corner, X0 + W + L.ShopShadeOut * Twice };
	const float Ys[NineSlice + 1] = { Y0, Y0 + Corner, Y0 + H + L.ShopShadeOut * Twice - Corner, Y0 + H + L.ShopShadeOut * Twice };
	const float Us[NineSlice + 1] = { Cell.Min.X, Cell.Min.X + Corner, Cell.Max.X - Corner, Cell.Max.X };
	const float Vs[NineSlice + 1] = { Cell.Min.Y, Cell.Min.Y + Corner, Cell.Max.Y - Corner, Cell.Max.Y };
	for (int32 Row = 0; Row < NineSlice; ++Row)
	{
		for (int32 Column = 0; Column < NineSlice; ++Column)
		{
			DrawPiece(ShopTexture, FBox2f(FVector2f(Us[Column], Vs[Row]), FVector2f(Us[Column + 1], Vs[Row + 1])), Xs[Column], Ys[Row], Xs[Column + 1] - Xs[Column], Ys[Row + 1] - Ys[Row],
				YJJUI::WithAlpha(FLinearColor::White, L.ShopShadeAlpha * Alpha));
		}
	}
}

void AYJJWaveHUD::DrawTear(float X, float Y, float W, bool bUp, const FLinearColor& Color)
{
	// 톱니 한 줄: 폭에 톱니가 딱 떨어지게 나눠, 그림 한 줄(ShopTeethCount 개)이 모자라면 이어 붙인다
	const FYJJUILayout& L = UI();
	const FBox2f& Cell = YJJUI::ShopTeethCell;
	const int32 Count = FMath::Max(FMath::RoundToInt(W / FMath::Max(L.ShopTooth, 1.f)), 1);
	const float Tooth = W / Count;
	const float ToothPx = (Cell.Max.X - Cell.Min.X) / YJJUI::ShopTeethCount;
	for (int32 Done = 0; Done < Count; Done += YJJUI::ShopTeethCount)
	{
		const int32 Now = FMath::Min(Count - Done, YJJUI::ShopTeethCount);
		const FVector2f From(Cell.Min.X, bUp ? Cell.Max.Y : Cell.Min.Y);
		const FVector2f To(Cell.Min.X + ToothPx * Now, bUp ? Cell.Min.Y : Cell.Max.Y);
		FBox2f Pixels(ForceInit);
		Pixels.Min = From;
		Pixels.Max = To;
		DrawPiece(ShopTexture, Pixels, X + Tooth * Done, bUp ? Y - L.ShopTear : Y, Tooth * Now, L.ShopTear, Color);
	}
}

void AYJJWaveHUD::DrawSlip(float X, float Y, float W, float H, const FLinearColor& Color, bool bTornTop)
{
	// 뜯어 낸 종이: 그림자, 종이, 아래(위) 톱니. 톱니까지 넣어 높이 H
	const float Tear = UI().ShopTear;
	const float Top = bTornTop ? Y + Tear : Y;
	DrawShade(X, Y, W, H, Color.A);
	DrawBox(X, Top, W, Y + H - Tear - Top, Color);
	DrawTear(X, Y + H - Tear, W, false, Color);
	if (bTornTop)
	{
		DrawTear(X, Top, W, true, Color);
	}
}

void AYJJWaveHUD::DrawSlab(float X, float Y, float W, float H, const FString& Text, float Size, const FLinearColor& Color, const FLinearColor& TextColor)
{
	// 간판 아크릴판 단추: 납작한 색 한 장, 양 끝에 나사
	const FYJJUILayout& L = UI();
	DrawShade(X, Y, W, H, 1.f);
	DrawBox(X, Y, W, H, Color);
	const FLinearColor Screw = FMath::Lerp(Color, YJJUI::ShopInk, Half);
	DrawBox(X + L.ShopScrewX - L.ShopScrew * Half, Y + (H - L.ShopScrew) * Half, L.ShopScrew, L.ShopScrew, Screw);
	DrawBox(X + W - L.ShopScrewX - L.ShopScrew * Half, Y + (H - L.ShopScrew) * Half, L.ShopScrew, L.ShopScrew, Screw);
	DrawLabelCentered(Text, X + W * Half, Y + H * Half, Size, TextColor, W - (L.ShopScrewX + L.ShopScrew) * Quadruple);
}

void AYJJWaveHUD::DrawLeader(const FString& Name, const FString& Value, float X0, float X1, float CenterY, float Size, const FLinearColor& Color)
{
	// 차림표 한 줄: 이름 ····· 값
	const FYJJUILayout& L = UI();
	float ValueW = 0.f;
	MakeFont(Value, Size, 1.f, 0.f, ValueW);
	const float NameRoom = X1 - X0 - ValueW - L.ShopLeaderGap * Triple;
	float NameW = 0.f;
	MakeFont(Name, Size, 1.f, NameRoom, NameW);
	DrawLabelLeftMiddle(Name, X0, CenterY, Size, Color, 0.f, NameRoom);
	DrawLabelLeftMiddle(Value, X1, CenterY, Size, Color, 1.f);
	const FBox2f& Cell = YJJUI::ShopDotsCell;
	const float DotPx = (Cell.Max.X - Cell.Min.X) / YJJUI::ShopDotsCount;
	const float From = X0 + NameW + L.ShopLeaderGap;
	const int32 Count = FMath::FloorToInt((X1 - ValueW - L.ShopLeaderGap - From) / FMath::Max(L.ShopLeaderDot, 1.f));
	for (int32 Done = 0; Done < Count; Done += YJJUI::ShopDotsCount)
	{
		const int32 Now = FMath::Min(Count - Done, YJJUI::ShopDotsCount);
		DrawPiece(ShopTexture, FBox2f(Cell.Min, FVector2f(Cell.Min.X + DotPx * Now, Cell.Max.Y)), From + Done * L.ShopLeaderDot, CenterY + Size * L.ShopLeaderDrop, Now * L.ShopLeaderDot, L.ShopLeaderH, YJJUI::ShopDim);
	}
}

void AYJJWaveHUD::PushTurn(float CenterX, float CenterY, float Degrees, float Scale)
{
	// 이다음 그리는 것(글자·판·그림)을 가운데 둘레로 돌리고 키운다. PopTurn 까지
	const FVector Pivot(ViewOffset.X + CenterX * ViewScale, ViewOffset.Y + CenterY * ViewScale, 0.f);
	Canvas->Canvas->PushRelativeTransform(FTranslationMatrix(-Pivot) * FScaleMatrix(FVector(Scale, Scale, 1.f)) * FRotationMatrix(FRotator(0.f, Degrees, 0.f)) * FTranslationMatrix(Pivot));
}

void AYJJWaveHUD::PopTurn()
{
	Canvas->Canvas->PopTransform();
}

void AYJJWaveHUD::DrawStamp(const FString& Text, float CenterX, float CenterY, float Size, const FLinearColor& Color, const FLinearColor& PaperColor)
{
	// 네모 도장: 테와 글자, 그 위에 종이색 얼룩을 얹어 잉크가 덜 묻은 것처럼
	const FYJJUILayout& L = UI();
	float TextW = 0.f;
	MakeFont(Text, Size, 1.f, 0.f, TextW);
	const float W = TextW + L.ShopNoticePadX * Twice;
	const float H = Size + L.ShopNoticePadY * Twice;
	const float Line = Size * L.ShopStampLine;
	DrawRing(CenterX - W * Half, CenterY - H * Half, W, H, Line, Color);
	DrawLabelCentered(Text, CenterX, CenterY, Size, Color);
	const FBox2f& Cell = YJJUI::ShopWearCell;
	const FVector2f Room = Cell.GetSize();
	const float Fit = FMath::Min3(Room.X / W, Room.Y / H, 1.f);
	DrawPiece(ShopTexture, FBox2f(Cell.Min, Cell.Min + FVector2f(W, H) * Fit), CenterX - W * Half - Line, CenterY - H * Half - Line, W + Line * Twice, H + Line * Twice, PaperColor);
}

float AYJJWaveHUD::DrawVertical(const FString& Text, float CenterX, float Top, float Size, float MaxH, const FLinearColor& Color)
{
	// 세로 글씨. 한글은 한 글자씩 쌓고, 나머지 글자는 줄째로 눕힌다
	if (Text.IsEmpty())
	{
		return 0.f;
	}
	const bool bHangul = Text[0] >= HangulFirst && Text[0] <= HangulLast;
	if (!bHangul)
	{
		float Width = 0.f;
		MakeFont(Text, Size, 1.f, MaxH, Width);
		PushTurn(CenterX, Top, RightAngle);
		DrawLabelLeftMiddle(Text, CenterX, Top, Size, Color, 0.f, MaxH);
		PopTurn();
		return FMath::Min(Width, MaxH);
	}
	// 띄어쓰기는 반 글자
	float Rows = 0.f;
	for (const TCHAR Letter : Text)
	{
		Rows += FChar::IsWhitespace(Letter) ? Half : 1.f;
	}
	const float Step = FMath::Min(Size, MaxH / FMath::Max(Rows, 1.f));
	float Y = Top;
	for (const TCHAR Letter : Text)
	{
		if (FChar::IsWhitespace(Letter))
		{
			Y += Step * Half;
			continue;
		}
		DrawLabelCentered(FString::Chr(Letter), CenterX, Y + Step * Half, Step, Color);
		Y += Step;
	}
	return Y - Top;
}

void AYJJWaveHUD::DrawRail(float X, float Y, float W)
{
	const FYJJUILayout& L = UI();
	DrawShade(X, Y, W, L.ShopRailH, 1.f);
	DrawPiece(ShopTexture, YJJUI::ShopRailCell, X, Y, W, L.ShopRailH, FLinearColor::White);
	DrawBox(X, Y + L.ShopRailH, W, 1.f, YJJUI::ShopInk);
}

void AYJJWaveHUD::DrawDisc(float CenterX, float CenterY, float Radius, const FLinearColor& Color)
{
	DrawPiece(ShopTexture, YJJUI::ShopDiscCell, CenterX - Radius, CenterY - Radius, Radius * Twice, Radius * Twice, Color);
}

void AYJJWaveHUD::DrawRimDisc(float CenterX, float CenterY, float Radius, float Line, const FLinearColor& Rim, const FLinearColor& Fill)
{
	// 테 두른 동그라미 (두 장을 한 배치로)
	if (!ShopTexture || !ShopTexture->GetResource())
	{
		return;
	}
	const FVector2f Full(ShopTexture->GetSizeX(), ShopTexture->GetSizeY());
	const FBox2f& Cell = YJJUI::ShopDiscCell;
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, ShopTexture, SmallBatch);
	const FVector2f Center = ViewOffset + FVector2f(CenterX, CenterY) * ViewScale;
	const FVector2f Outer(Radius * ViewScale);
	const FVector2f Inner(FMath::Max(Radius - Line, 0.f) * ViewScale);
	AddQuad(Batch, Center - Outer, Outer * Twice, Cell.Min / Full, Cell.GetSize() / Full, Rim, false);
	AddQuad(Batch, Center - Inner, Inner * Twice, Cell.Min / Full, Cell.GetSize() / Full, Fill, false);
}

void AYJJWaveHUD::DrawThinBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Color, const FLinearColor& Back)
{
	DrawBox(X, Y, W, H, Back);
	DrawBox(X, Y, W * FMath::Clamp(Fraction, 0.f, 1.f), H, Color);
}

bool AYJJWaveHUD::IsHovered(EButton Kind, int32 Index) const
{
	const FYJJButton* Button = ButtonAt(ToVirtual(MouseScreen()));
	return Button && Button->Kind == static_cast<int32>(Kind) && Button->Index == Index;
}

// ---------------------------------------------------------------------------------------------
// 전투

void AYJJWaveHUD::DrawTicketUnit(int32 Unit, float CenterX, float FootY, float Height, const FLinearColor& Tint)
{
	// 식권 속 병사: 온몸이 Height 에 들어가는 크기. 유닛마다 그림 칸 여백이 달라 몸 키는 DrawSize 로 어림한다
	if (!YJJData::Units().IsValidIndex(Unit) || !UnitAtlas.Texture || !UnitAtlas.Texture->GetResource())
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJUnitDef& Def = YJJData::Unit(Unit);
	RequestBigArt(Unit);
	if (!BigAtlasFor(Def) && !SmoothAtlasFor(Def))
	{
		DrawBoxUnit(Unit, CenterX, FootY, Tint);
		return;
	}
	const FYJJAtlas& Atlas = AtlasFor(Def);
	const float Size = Def.ArtSize() * Height / FMath::Max(Def.DrawSize * L.ShopTicketBody, 1.f);
	const int32 Frame = AnimFor(Def, EYJJAnim::Idle).LoopFrame(AnimClock, L.AnimIdleFps, CenterX);
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, Atlas.Texture, 1);
	AddQuad(Batch, ViewOffset + FVector2f(CenterX - Size * Def.FootX, FootY - Size * FootYFor(Def)) * ViewScale, FVector2f(Size * ViewScale), Atlas.UV(Frame, RowFor(Def)), Atlas.CellUV, Tint, false);
}

void AYJJWaveHUD::DrawTicket(int32 Slot, int32 Building, float X, float Y, float W, float H)
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const FYJJBuildingDef& Def = YJJData::Building(Building);
	const int32 Cost = Current->BuildCost(Building);
	const bool bPicked = Building == SelectedBuilding;
	const bool bCan = Current->Gold >= Cost;
	// 줄이 늘어 식권이 낮아지면 안의 것도 같이 줄인다
	const float K = FMath::Min(H / FMath::Max(L.ShopTicketH, 1.f), 1.f);
	const float Head = L.ShopTicketHead * K;
	const float Foot = L.ShopTicketFoot * K;
	const float Pad = L.ShopPad * Half;
	DrawSlip(X, Y, W, H, bCan ? YJJUI::ShopPaper : YJJUI::ShopSpent);
	DrawBox(X, Y, W, Head, bPicked ? YJJUI::ShopRed : YJJUI::ShopInk);
	DrawLabelLeftMiddle(FString::FromInt(Slot + 1), X + Pad, Y + Head * Half, L.ShopTicketNo * K, YJJUI::ShopPaper, 0.f);
	const FString Name = YJJLoc::Get(Def.HasUnit() ? YJJData::Unit(Def.Unit).NameKey : Def.NameKey);
	DrawLabelCentered(Name, X + (W + L.ShopTicketNoW * K) * Half, Y + Head * Half, L.ShopTicketName * K, YJJUI::ShopPaper, W - L.ShopTicketNoW * K - Pad * Twice);

	// 병사 온몸 (병사 없는 건물은 건물)
	const float ArtBottom = Y + H - Foot - Pad * Half;
	const float ArtH = ArtBottom - Y - Head - Pad;
	const FLinearColor Tint = YJJUI::WithAlpha(FLinearColor::White, bCan ? 1.f : L.ShopSpentAlpha);
	if (Def.HasUnit())
	{
		DrawTicketUnit(Def.Unit, X + W * L.ShopTicketUnitX, ArtBottom, ArtH, Tint);
	}
	else
	{
		DrawCardBuilding(Building, X + W * L.ShopTicketUnitX, ArtBottom, ArtH / FMath::Max(L.CardBuildingArtH, KINDA_SMALL_NUMBER), Tint);
	}
	const int32 Owned = Current->BuildingCount(Building);
	if (Owned > 0)
	{
		DrawLabelLeftMiddle(YJJLoc::Format(TEXT("UI.Owned"), { Owned }), X + W - Pad, Y + Head + Pad + L.ShopTicketNote * K * Half, L.ShopTicketNote * K, YJJUI::ShopDim, 1.f);
	}

	// 뜯는 선 아래 값
	const float CutY = Y + H - Foot;
	const FBox2f& Cell = YJJUI::ShopDotsCell;
	DrawPiece(ShopTexture, FBox2f(Cell.Min, FVector2f(Cell.Min.X + (Cell.Max.X - Cell.Min.X) * Triple * Quarter, Cell.Max.Y)), X, CutY, W, L.ShopLeaderH, YJJUI::ShopDim);
	const float CostY = CutY + (Foot - L.ShopTear) * Half;
	const FString Gold = YJJLoc::Get(TEXT("Shop.Gold"));
	float GoldW = 0.f;
	MakeFont(Gold, L.ShopTicketNote * K, 1.f, 0.f, GoldW);
	DrawLabelLeftMiddle(Gold, X + Pad, CostY, L.ShopTicketNote * K, YJJUI::ShopDim, 0.f);
	DrawLabelLeftMiddle(Cost == 0 ? YJJLoc::Get(TEXT("UI.FreeBuild")) : FormatCount(Cost), X + W - Pad, CostY, L.ShopTicketCost * K, bCan ? YJJUI::ShopInk : YJJUI::ShopRed, 1.f, W - Pad * Triple - GoldW);
	AddButton(EButton::BuildCard, Building, X, Y, W, H);
	if (IsHovered(EButton::BuildCard, Building))
	{
		DrawRing(X, Y, W, H - L.ShopTear, L.ShopHoverW, YJJUI::ShopRed);
	}
}

void AYJJWaveHUD::DrawSkillTile(int32 Index, float X, float Y, float W, float H)
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const EYJJSpell Spell = static_cast<EYJJSpell>(Index);
	const FString Key = YJJData::SpellKey(Spell);
	const bool bReady = Current->CanCast(Spell);
	const bool bArmed = AimingSpell == Index;
	const float Pad = L.ShopPad * Half;
	DrawShade(X, Y, W, H, 1.f);
	DrawBox(X, Y, W, H, bReady ? YJJUI::ShopPaper : YJJUI::ShopCool);
	DrawBox(X, Y, L.ShopKeyW, L.ShopKeyH, bArmed ? YJJUI::ShopRed : YJJUI::ShopInk);
	DrawLabelCentered(YJJLoc::Get(TEXT("Key.") + Key), X + L.ShopKeyW * Half, Y + L.ShopKeyH * Half, L.ShopKeyText, YJJUI::ShopPaper);
	DrawLabelLeftMiddle(YJJLoc::Format(TEXT("Spell.Lv"), { Current->SpellLevel(Spell) }), X + W - Pad, Y + L.ShopKeyH * Half, L.ShopKeyText, YJJUI::ShopDim, 1.f);
	DrawIcon(SpellIcon(Spell), X + (W - L.ShopSkillIcon) * Half, Y + L.ShopSkillIconY, L.ShopSkillIcon, YJJUI::WithAlpha(FLinearColor::White, bReady ? 1.f : L.ShopSpentAlpha));
	DrawLabelCentered(YJJLoc::Get(TEXT("Spell.") + Key), X + W * Half, Y + L.ShopSkillNameY, L.ShopSkillName, YJJUI::ShopInk, W - Pad);
	const float IconMid = Y + L.ShopSkillIconY + L.ShopSkillIcon * Half;
	if (Spell == EYJJSpell::Ladle)
	{
		// 국자는 횟수: 남은 수와, 다음 하나가 차오르는 줄
		DrawLabelLeftMiddle(YJJLoc::Format(TEXT("Spell.Charges"), { FMath::FloorToInt(Current->SmackCharges()), Current->SmackMax() }), X + W - Pad, IconMid + L.ShopSkillName * Half, L.ShopSkillName, YJJUI::ShopRed, 1.f);
		if (Current->SmackCharges() < Current->SmackMax())
		{
			DrawThinBar(X, Y + H - L.SkillChargeBarH, W, L.SkillChargeBarH, FMath::Frac(Current->SmackCharges()), YJJUI::ShopRed, YJJUI::ShopPaper2);
		}
	}
	else if (!bReady && !Current->bGameOver)
	{
		DrawLabelCentered(FString::FromInt(FMath::CeilToInt(Current->CooldownLeft(Spell))), X + W * Half, IconMid, L.ShopSkillWait, YJJUI::ShopInk);
		DrawThinBar(X, Y + H - L.SkillChargeBarH, W, L.SkillChargeBarH, 1.f - Current->CooldownLeft(Spell) / FMath::Max(Current->CooldownMax(Spell), KINDA_SMALL_NUMBER), YJJUI::ShopRed, YJJUI::ShopDim);
	}
	AddButton(EButton::Spell, Index, X, Y, W, H);
	if (bArmed || IsHovered(EButton::Spell, Index))
	{
		DrawRing(X, Y, W, H, L.ShopHoverW, YJJUI::ShopRed);
	}
}

void AYJJWaveHUD::DrawScoreboard()
{
	// 전장 위 가운데 현황판: 졸병 337 | 132 적, 아래는 수 비율
	const FYJJHordeView& Units = View();
	const FYJJUILayout& L = UI();
	const int32 Allies = Units.Num(EYJJTeam::Player);
	const int32 Foes = Units.Num(EYJJTeam::Enemy);
	const float W = L.ShopScoreW;
	const float Mid = WorldCenterVirtualX();
	const float X = Mid - W * Half;
	const float CenterY = L.ShopScoreH * Half;
	DrawShade(X, 0.f, W, L.ShopScoreH + L.ShopScoreBar, 1.f);
	DrawBox(X, 0.f, W, L.ShopScoreH, YJJUI::ShopInk);
	DrawBox(Mid - 1.f, (L.ShopScoreH - L.ShopScoreLineH) * Half, Twice, L.ShopScoreLineH, YJJUI::ShopLine);
	const FString AllyName = YJJLoc::Get(TEXT("Shop.Ally"));
	const FString EnemyName = YJJLoc::Get(TEXT("Shop.Enemy"));
	float AllyW = 0.f;
	float EnemyW = 0.f;
	MakeFont(AllyName, L.ShopScoreNote, 1.f, 0.f, AllyW);
	MakeFont(EnemyName, L.ShopScoreNote, 1.f, 0.f, EnemyW);
	DrawLabelLeftMiddle(AllyName, X + L.ShopScorePad, CenterY, L.ShopScoreNote, YJJUI::ShopDim, 0.f);
	DrawLabelLeftMiddle(EnemyName, X + W - L.ShopScorePad, CenterY, L.ShopScoreNote, YJJUI::ShopDim, 1.f);
	const float Room = W * Half - L.ShopScoreGap - L.ShopScorePad * Twice;
	DrawLabelLeftMiddle(FormatCount(Allies), Mid - L.ShopScoreGap, CenterY, L.ShopScoreText, YJJUI::ShopPaper, 1.f, Room - AllyW);
	DrawLabelLeftMiddle(FormatCount(Foes), Mid + L.ShopScoreGap, CenterY, L.ShopScoreText, YJJUI::ShopHot, 0.f, Room - EnemyW);
	DrawThinBar(X, L.ShopScoreH, W, L.ShopScoreBar, static_cast<float>(Allies) / FMath::Max(Allies + Foes, 1), YJJUI::ShopPaper, YJJUI::ShopRed);
}

void AYJJWaveHUD::DrawNotice(const FString& Text, float CenterX, float CenterY, float Scale, float Alpha)
{
	// 알림: 위아래가 뜯긴 종이에 빨간 도장, 살짝 비뚤게
	const FYJJUILayout& L = UI();
	float TextW = 0.f;
	MakeFont(Text, L.ShopNoticeText, 1.f, 0.f, TextW);
	const float W = TextW + (L.ShopNoticePadX + L.ShopNoticeOut) * Twice;
	const float H = L.ShopNoticeH;
	PushTurn(CenterX, CenterY, L.ShopNoticeTilt, Scale);
	DrawSlip(CenterX - W * Half, CenterY - H * Half, W, H, YJJUI::WithAlpha(YJJUI::ShopPaper, Alpha), true);
	DrawStamp(Text, CenterX, CenterY, L.ShopNoticeText, YJJUI::WithAlpha(YJJUI::ShopRed, Alpha), YJJUI::WithAlpha(YJJUI::ShopPaper, Alpha));
	PopTurn();
}

// ---------------------------------------------------------------------------------------------
// 영웅 창

void AYJJWaveHUD::DrawHeroPoster(float W, int32 Equipped)
{
	// 왼쪽: 벽에 붙은 포스터. 큰 세로 이름과 한 줄 소개, 영웅 그림, 아래에 영웅 식권
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const TConstArrayView<FYJJHeroDef> Heroes = YJJData::Heroes();
	const FYJJUILayout& L = UI();
	const FYJJHeroDef& Hero = Heroes[BookView];
	const bool bOpen = Hero.bSoon || YJJMeta::IsHeroOpen(Mode->GetProgress(), BookView);
	DrawBox(0.f, 0.f, W, VirtualHeight, YJJUI::ShopPoster);
	DrawBox(0.f, 0.f, W, L.ShopBand, YJJUI::ShopRed);
	DrawBox(0.f, VirtualHeight - L.ShopBand, W, L.ShopBand, YJJUI::ShopRed);
	DrawVertical(YJJLoc::Get(Hero.NameKey), L.ShopNameX, L.ShopNameY, L.ShopNameSize, L.ShopNameLen, YJJUI::ShopPosterName);
	const float TagLineH = DrawVertical(YJJLoc::Get(TEXT("HeroTag.") + Hero.Id.ToString()), L.ShopTagLineX, L.ShopNameY, L.ShopTagLineSize, L.ShopTagLineLen, YJJUI::ShopInk);
	DrawBox(L.ShopTagLineX + L.ShopTagLineBar, L.ShopNameY, L.ShopFrame, TagLineH, YJJUI::ShopInk);
	const float Tone = bOpen ? 1.f : L.ShopLockTint;
	const FLinearColor Tint(Tone, Tone, Tone, 1.f);
	const float Size = FMath::Min(L.ShopPosterSize, W - L.ShopNameX);
	DrawPiece(PosterTexture, YJJUI::PosterCell(BookView), W * L.ShopPosterX - Size * Half, L.ShopPosterBottom - Size, Size, Size, Tint);
	if (BookView == Equipped)
	{
		// 둥근 도장 "출전 중"
		const float CX = W - L.ShopRoundX;
		PushTurn(CX, L.ShopRoundY, L.ShopRoundTilt);
		DrawPiece(ShopTexture, YJJUI::ShopRingCell, CX - L.ShopRoundSize * Half, L.ShopRoundY - L.ShopRoundSize * Half, L.ShopRoundSize, L.ShopRoundSize, YJJUI::ShopRed);
		DrawLabelCentered(YJJLoc::Get(TEXT("Book.EquippedNow")), CX, L.ShopRoundY, L.ShopRoundText, YJJUI::ShopRed, L.ShopRoundSize - L.ShopNoticePadX * Twice);
		PopTurn();
	}

	const int32 Count = Heroes.Num();
	const float TicketW = FMath::Min(L.ShopHeroW, (W - L.ShopHeroX * Twice - (Count - 1) * L.ShopHeroGap) / Count);
	const float ArtH = TicketW * L.ShopHeroArt;
	const float Pad = L.ShopPad;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const bool bPicked = Index == BookView;
		const bool bHere = Heroes[Index].bSoon || YJJMeta::IsHeroOpen(Mode->GetProgress(), Index);
		const float X = L.ShopHeroX + Index * (TicketW + L.ShopHeroGap);
		const float Y = L.ShopHeroY - (bPicked ? L.ShopHeroLift : 0.f);
		const float H = ArtH + L.ShopHeroStrip + L.ShopTear;
		const FLinearColor Strip = bPicked ? YJJUI::ShopRed : YJJUI::ShopInk;
		DrawSlip(X, Y, TicketW, H, bPicked ? YJJUI::ShopRed : YJJUI::ShopPaper);
		const float FaceTone = bHere ? 1.f : L.ShopLockTint;
		DrawPiece(PosterTexture, YJJUI::PosterTicketCell(Index), X, Y, TicketW, ArtH, FLinearColor(FaceTone, FaceTone, FaceTone, 1.f));
		DrawBox(X, Y + ArtH, TicketW, L.ShopHeroStrip, Strip);
		const FString State = !bHere ? YJJLoc::Format(TEXT("Shop.HeroStage"), { YJJMeta::HeroOpenStage(Index) }) : YJJLoc::Get(Heroes[Index].bSoon ? TEXT("Shop.HeroSoon") : Index == Equipped ? TEXT("Book.EquippedNow") : TEXT("Shop.HeroSwap"));
		float StateW = 0.f;
		MakeFont(State, L.ShopHeroNote, 1.f, 0.f, StateW);
		// 상태는 그림 오른쪽 위 꼬리표, 이름은 띠 전체 (이름이 길어도 줄지 않게)
		const float TagW = FMath::Min(StateW + Pad, TicketW);
		DrawBox(X + TicketW - TagW, Y, TagW, L.ShopHeroNote + Pad * Half, Strip);
		DrawLabelCentered(State, X + TicketW - TagW * Half, Y + (L.ShopHeroNote + Pad * Half) * Half, L.ShopHeroNote, bPicked ? YJJUI::ShopPaper : YJJUI::ShopPoster, TagW);
		DrawLabelLeftMiddle(YJJLoc::Get(Heroes[Index].NameKey), X + Pad, Y + ArtH + L.ShopHeroStrip * Half, L.ShopHeroName, YJJUI::ShopPaper, 0.f, TicketW - Pad * Twice);
		AddButton(EButton::BookPick, Index, X, Y, TicketW, H);
		if (!bPicked && IsHovered(EButton::BookPick, Index))
		{
			DrawRing(X, Y, TicketW, H - L.ShopTear, L.ShopHoverW, YJJUI::ShopRed);
		}
	}
}

void AYJJWaveHUD::DrawHeroLineup()
{
	// 영웅 창: 왼쪽 포스터와 영웅 식권, 오른쪽 차림표 (능력치·특선·출전 단추)
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const TConstArrayView<FYJJHeroDef> Heroes = YJJData::Heroes();
	if (!Mode || Heroes.Num() == 0)
	{
		return;
	}
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJUILayout& L = UI();
	const int32 Equipped = YJJData::HeroIndex(Mode->GetProgress().Hero);
	BookView = FMath::Clamp(BookView, 0, Heroes.Num() - 1);
	const FYJJHeroDef& Hero = Heroes[BookView];
	const FYJJUnitDef* Unit = Hero.bSoon ? nullptr : &YJJData::Unit(Hero.Unit);
	const FString Unknown = YJJLoc::Get(TEXT("Shop.Unknown"));
	const float Left = VirtualW * (1.f - L.ShopMenuShare);
	const float X0 = Left + L.ShopMenuPad;
	const float X1 = VirtualW - L.ShopMenuPad;
	const float W = X1 - X0;
	AddButton(EButton::MapClose, 0, X0, L.ShopBackY - L.ShopBackH * Half, W * Half, L.ShopBackH);
	const bool bBackHover = HoverButton(EButton::MapClose);
	DrawHeroPoster(Left, Equipped);

	DrawBox(Left, 0.f, VirtualW - Left, VirtualHeight, YJJUI::ShopPaper);
	DrawBox(Left, 0.f, L.ShopFrame, VirtualHeight, YJJUI::ShopInk);
	const FString Souls = YJJLoc::Format(TEXT("Shop.Souls"), { FormatCount(Mode->GetProgress().Souls) });
	float SoulsW = 0.f;
	MakeFont(Souls, L.ShopSoul, 1.f, 0.f, SoulsW);
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.Menu")), X0, L.ShopTitleY, L.ShopTitle, YJJUI::ShopInk, 0.f, W - SoulsW - L.ShopLeaderGap);
	DrawLabelLeftMiddle(Souls, X1, L.ShopSoulY, L.ShopSoul, YJJUI::ShopRed, 1.f);
	DrawBox(X0, L.ShopRuleY, W, L.ShopHeadLine, YJJUI::ShopInk);
	DrawBox(X0, L.ShopRuleY + L.ShopHeadLine + L.ShopFrame, W, Twice, YJJUI::ShopInk);

	const TPair<const TCHAR*, FString> Stats[] = {
		{ TEXT("Book.HP"), Unit ? FormatCount(Unit->HP) : Unknown },
		{ TEXT("Book.Atk"), Unit ? FormatCount(Unit->Damage) : Unknown },
		{ TEXT("Book.Speed"), Unit ? FormatCount(Unit->Speed) : Unknown },
		{ TEXT("Shop.AtkSpeed"), Unit ? YJJLoc::Format(TEXT("UI.SkillCooldown"), { FString::Printf(TEXT("%.1f"), Unit->AttackInterval) }) : Unknown } };
	float RowY = L.ShopStatY;
	for (const TPair<const TCHAR*, FString>& Stat : Stats)
	{
		DrawLeader(YJJLoc::Get(Stat.Key), Stat.Value, X0, X1, RowY, L.ShopStatText, YJJUI::ShopInk);
		RowY += L.ShopStatStep;
	}
	DrawBox(X0, L.ShopRule2Y, W, Twice, YJJUI::ShopInk);
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.Special")), X0, L.ShopSpecialY, L.ShopSpecialText, YJJUI::ShopRed, 0.f, W * Half);
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.Auto")), X1, L.ShopSpecialY, L.ShopNoteText, YJJUI::ShopDim, 1.f, W * Half - L.ShopLeaderGap);
	RowY = L.ShopSkillRowY;
	if (Hero.bSoon)
	{
		DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.SoonSkill")), X0, RowY, L.ShopNoteText, YJJUI::ShopDim, 0.f, W);
	}
	for (const int32 SkillIndex : Hero.Skills)
	{
		const FYJJSkillDef& Skill = YJJData::Skill(SkillIndex);
		DrawLeader(YJJLoc::Get(Skill.NameKey), YJJLoc::Format(TEXT("UI.SkillCooldown"), { FMath::RoundToInt(Skill.Cooldown) }), X0, X1, RowY, L.ShopSkillRowText, YJJUI::ShopInk);
		DrawLabelLeftMiddle(YJJLoc::Format(*Skill.DescKey, { Skill.SummonCount }), X0, RowY + L.ShopSkillRowNote, L.ShopNoteText, YJJUI::ShopDim, 0.f, W);
		RowY += L.ShopSkillRowStep;
	}
	DrawBox(X0, L.ShopRule3Y, W, Twice, YJJUI::ShopInk);
	RowY = L.ShopDescY;
	for (const FString& Line : WrapText(YJJLoc::Get(Hero.DescKey), L.ShopNoteText, W))
	{
		DrawLabel(Line, X0, RowY, L.ShopNoteText, YJJUI::ShopInk);
		RowY += L.ShopDescStep;
	}

	// 출전 단추. 아직 안 온 영웅은 언제 오는지
	const bool bOn = BookView == Equipped;
	const bool bOpen = YJJMeta::IsHeroOpen(Mode->GetProgress(), BookView);
	const FString Label = Hero.bSoon ? YJJLoc::Get(TEXT("Shop.HeroSoon")) : !bOpen ? YJJLoc::Format(TEXT("UI.HeroSlotLocked"), { YJJMeta::HeroOpenStage(BookView) }) : YJJLoc::Get(bOn ? TEXT("Book.EquippedNow") : TEXT("Book.Equip"));
	AddButton(EButton::BookEquip, 0, X0, L.ShopEquipY, W, L.ShopEquipH);
	const bool bHover = HoverButton(EButton::BookEquip);
	const FLinearColor Ready = bHover ? YJJUI::ShopRedHot : YJJUI::ShopRed;
	DrawSlab(X0, L.ShopEquipY, W, L.ShopEquipH, Label, L.ShopEquipText, !bOpen ? YJJUI::ShopCool : (bOn ? YJJUI::ShopInk : Ready), YJJUI::ShopPaper);
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.Back")), X0, L.ShopBackY, L.ShopNoteText, bBackHover ? YJJUI::ShopRed : YJJUI::ShopDim, 0.f, W * Half);
}
