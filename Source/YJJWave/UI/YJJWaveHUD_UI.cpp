// 화면 UI (1920x1080 가상 좌표), 특성 성좌 화면, 마우스·키 처리
#include "Algo/AnyOf.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Rendering/SlateRenderer.h"
#include "Sim/YJJBattle.h"
#include "UI/YJJUIStyle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWaveGameMode.h"
#include "Audio/YJJAudio.h"

// ---------------------------------------------------------------------------------------------
// 그리기 도구

void AYJJWaveHUD::DrawBox(float X, float Y, float W, float H, const FLinearColor& Color)
{
	FCanvasTileItem Item(FVector2D(ViewOffset.X + X * ViewScale, ViewOffset.Y + Y * ViewScale), FVector2D(W * ViewScale, H * ViewScale), Color);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AYJJWaveHUD::DrawPanel(float X, float Y, float W, float H, const FLinearColor& Color)
{
	// 납작한 먹판 (색은 진하기만 따른다)
	DrawShade(X, Y, W, H, Color.A);
	DrawBox(X, Y, W, H, YJJUI::WithAlpha(YJJUI::ShopInk, Color.A));
}

void AYJJWaveHUD::DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Color)
{
	if (bShopStyle)
	{
		DrawThinBar(X, Y, W, H, Fraction, Color, YJJUI::ShopGaugeBack);
		return;
	}
	const float Border = UI().BarBorder;
	DrawBox(X - Border, Y - Border, W + Border * Twice, H + Border * Twice, YJJUI::Ink);
	DrawBox(X, Y, W, H, YJJUI::BarBack);
	DrawBox(X, Y, W * FMath::Clamp(Fraction, 0.f, 1.f), H, Color);
	// 윗부분 반짝 띠
	DrawBox(X, Y, W * FMath::Clamp(Fraction, 0.f, 1.f), H * UI().BarShineHeight, YJJUI::WithAlpha(FLinearColor::White, UI().BarShineAlpha));
}

void AYJJWaveHUD::DrawBarLabel(const FString& Text, float X, float Y, float W, float H)
{
	// 게이지 높이에 맞춘 글자 크기, 세로 가운데. 흰 글자 + 진한 외곽선 (게이지 색과 겹치지 않게)
	DrawLabelCentered(Text, X + W * Half, Y + H * Half, H * UI().BarTextScale, YJJUI::Paper, W - UI().PanelPad);
}

void AYJJWaveHUD::DrawIcon(int32 Cell, float X, float Y, float Size, const FLinearColor& Color)
{
	if (!UiAtlas.Texture)
	{
		return;
	}
	// UI.png 는 손그림 그대로라 크기 그대로 부드럽게 (도트 정수 배로 맞춰 점 샘플링하면 계단처럼 깨져 보인다)
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, UiAtlas.Texture, 1);
	AddQuad(Batch, ViewOffset + FVector2f(X, Y) * ViewScale, FVector2f(Size * ViewScale), UiAtlas.UV(Cell), UiAtlas.CellUV, Color, false);
}

FSlateFontInfo AYJJWaveHUD::MakeFont(const FString& Text, float Size, float Alpha, float MaxWidth, float& OutWidth)
{
	const int32 FontSize = FMath::Max(FMath::RoundToInt(Size * ViewScale * UI().FontPointScale), FMath::RoundToInt(UI().MinFontSize));
	const TSharedPtr<const FCompositeFont> Composite = GetGameFont();
	FSlateFontInfo Font = Composite.IsValid() ? FSlateFontInfo(Composite, FontSize) : FSlateFontInfo(BaseFont, FontSize);
	Font.OutlineSettings.OutlineSize = bShopStyle ? 0 : FMath::Max(FMath::RoundToInt(Size * UI().TextOutline * ViewScale), 1);
	Font.OutlineSettings.OutlineColor = YJJUI::WithAlpha(YJJUI::Ink, Alpha);

	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	OutWidth = Measure->Measure(Text, Font).X / ViewScale;
	if (MaxWidth > 0.f && OutWidth > MaxWidth)
	{
		// 비율로 한 번 줄이고, 외곽선·도트 글꼴 반올림 때문에 아직 넘치면 한 포인트씩 더 (최소 크기까지)
		Font.Size = FMath::Max(FMath::FloorToFloat(Font.Size * MaxWidth / OutWidth), UI().MinFontSize);
		OutWidth = Measure->Measure(Text, Font).X / ViewScale;
		while (OutWidth > MaxWidth && Font.Size > UI().MinFontSize)
		{
			Font.Size = FMath::Max(Font.Size - 1.f, UI().MinFontSize);
			OutWidth = Measure->Measure(Text, Font).X / ViewScale;
		}
	}
	return Font;
}

void AYJJWaveHUD::DrawText(const FString& Text, const FSlateFontInfo& Font, float Left, float Top, const FLinearColor& Color)
{
	// FCanvasTextItem은 UFont가 있어야 그려진다. 실제 글꼴은 게임 글꼴 컴포지트
	FCanvasTextItem Item(FVector2D(ViewOffset.X + Left * ViewScale, ViewOffset.Y + Top * ViewScale), FText::FromString(Text), Font, Color);
	Item.Font = BaseFont;
	Item.SlateFontInfo = Font;
	Canvas->DrawItem(Item);
}

TArray<FString> AYJJWaveHUD::WrapText(const FString& Text, float Size, float MaxWidth)
{
	TArray<FString> Out;
	TArray<FString> Paragraphs;
	Text.ParseIntoArrayLines(Paragraphs);
	for (const FString& Paragraph : Paragraphs)
	{
		TArray<FString> Words;
		Paragraph.ParseIntoArrayWS(Words);
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Candidate = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			float Width = 0.f;
			MakeFont(Candidate, Size, 1.f, 0.f, Width);
			if (Width > MaxWidth && !Line.IsEmpty())
			{
				Out.Add(Line);
				Line = Word;
			}
			else
			{
				Line = Candidate;
			}
		}
		if (!Line.IsEmpty())
		{
			Out.Add(Line);
		}
	}
	return Out;
}

void AYJJWaveHUD::DrawLabel(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float AlignX, float MaxWidth)
{
	if (!BaseFont || Text.IsEmpty() || Color.A <= 0.f)
	{
		return;
	}
	float Width = 0.f;
	const FSlateFontInfo Font = MakeFont(Text, Size, Color.A, MaxWidth, Width);
	DrawText(Text, Font, X - Width * AlignX, Y, Color);
}

bool AYJJWaveHUD::HoverButton(EButton Kind) const
{
	const FYJJButton* Button = ButtonAt(ToVirtual(MouseScreen()));
	return Button && Button->Kind == static_cast<int32>(Kind);
}

bool AYJJWaveHUD::StartsNumber(const FString& Text, int32 Index)
{
	if (FChar::IsDigit(Text[Index]))
	{
		return true;
	}
	const bool bSign = Text[Index] == TCHAR('+') || Text[Index] == TCHAR('-') || Text[Index] == TCHAR('x');
	return bSign && Text.IsValidIndex(Index + 1) && FChar::IsDigit(Text[Index + 1]) && (Index == 0 || !FChar::IsAlpha(Text[Index - 1]));
}

float AYJJWaveHUD::MeasureWith(const FString& Text, const FSlateFontInfo& Font) const
{
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font).X / ViewScale;
}

void AYJJWaveHUD::DrawValueLabel(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float MaxWidth)
{
	if (!BaseFont || Text.IsEmpty() || Color.A <= 0.f)
	{
		return;
	}
	// 글 전체로 크기를 정한 뒤 (칸을 넘으면 줄인다), 숫자 조각과 나머지를 번갈아 이어 그린다
	float Width = 0.f;
	const FSlateFontInfo Font = MakeFont(Text, Size, Color.A, MaxWidth, Width);
	const FLinearColor ValueColor = YJJUI::WithAlpha(bShopStyle ? (Color.GetLuminance() < Half ? YJJUI::ShopRed : YJJUI::ShopHot) : YJJUI::Value, Color.A);
	float Left = X;
	int32 Start = 0;
	while (Start < Text.Len())
	{
		const bool bNumber = StartsNumber(Text, Start);
		int32 End = Start + 1;
		if (bNumber)
		{
			// 숫자, 소수점·쉼표, 끝의 % 까지
			while (End < Text.Len() && (FChar::IsDigit(Text[End]) || ((Text[End] == TCHAR('.') || Text[End] == TCHAR(',')) && Text.IsValidIndex(End + 1) && FChar::IsDigit(Text[End + 1]))))
			{
				++End;
			}
			if (End < Text.Len() && Text[End] == TCHAR('%'))
			{
				++End;
			}
		}
		else
		{
			while (End < Text.Len() && !StartsNumber(Text, End))
			{
				++End;
			}
		}
		const FString Piece = Text.Mid(Start, End - Start);
		DrawText(Piece, Font, Left, Y, bNumber ? ValueColor : Color);
		Left += MeasureWith(Piece, Font);
		Start = End;
	}
}

void AYJJWaveHUD::DrawLabelLeftMiddle(const FString& Text, float X, float CenterY, float Size, const FLinearColor& Color, float AlignX, float MaxWidth)
{
	// 가로는 AlignX(0 왼쪽, 1 오른쪽), 세로는 CenterY에 글자 몸통 가운데
	float Width = 0.f;
	if (!BaseFont || Text.IsEmpty())
	{
		return;
	}
	MakeFont(Text, Size, Color.A, MaxWidth, Width);
	DrawLabelCentered(Text, X - Width * AlignX + Width * Half, CenterY, Size, Color, MaxWidth);
}

void AYJJWaveHUD::DrawLabelCentered(const FString& Text, float CenterX, float CenterY, float Size, const FLinearColor& Color, float MaxWidth)
{
	if (!BaseFont || Text.IsEmpty() || Color.A <= 0.f)
	{
		return;
	}
	float Width = 0.f;
	const FSlateFontInfo Font = MakeFont(Text, Size, Color.A, MaxWidth, Width);
	// 줄 상자 위 → 기준선 = 최대 글자 높이 + 기준선(아래로 음수). 글자 몸통 가운데 = 기준선 - 글자 높이 / 2
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float BaselinePx = static_cast<float>(Measure->GetMaxCharacterHeight(Font) + Measure->GetBaseline(Font));
	const float GlyphPx = Font.Size * UI().TextCapPerPoint;
	const float Top = CenterY - (BaselinePx - GlyphPx * Half) / ViewScale;
	DrawText(Text, Font, CenterX - Width * Half, Top, Color);
}

void AYJJWaveHUD::DrawLine(const FVector2f& A, const FVector2f& B, const FLinearColor& Color, float Thickness)
{
	FCanvasLineItem Item(FVector2D(ViewOffset.X + A.X * ViewScale, ViewOffset.Y + A.Y * ViewScale), FVector2D(ViewOffset.X + B.X * ViewScale, ViewOffset.Y + B.Y * ViewScale));
	Item.SetColor(Color);
	Item.LineThickness = FMath::Max(Thickness * ViewScale, 1.f);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AYJJWaveHUD::AddButton(EButton Kind, int32 Index, float X, float Y, float W, float H)
{
	FYJJButton& Button = Buttons.AddDefaulted_GetRef();
	Button.Rect = FBox2f(FVector2f(X, Y), FVector2f(X + W, Y + H));
	Button.Kind = static_cast<int32>(Kind);
	Button.Index = Index;
}

const FYJJButton* AYJJWaveHUD::ButtonAt(const FVector2f& Virtual) const
{
	// 나중에 그린 것(팝업)이 위에 있으므로 뒤에서부터 찾는다
	for (int32 Index = Buttons.Num() - 1; Index >= 0; --Index)
	{
		if (Buttons[Index].Rect.IsInside(Virtual))
		{
			return &Buttons[Index];
		}
	}
	return nullptr;
}

bool AYJJWaveHUD::IsMouseOverUI() const
{
	const FVector2f Virtual = ToVirtual(MouseScreen());
	return ButtonAt(Virtual) != nullptr || Virtual.X < UI().SidePanelW;
}

FString AYJJWaveHUD::FormatCount(double Value)
{
	const FYJJUILayout& L = YJJData::Layout();
	if (Value >= L.NumberEok)
	{
		return YJJLoc::Format(TEXT("Num.Eok"), { FString::Printf(TEXT("%.2f"), Value / L.NumberEok) });
	}
	if (Value >= L.NumberMan)
	{
		return YJJLoc::Format(TEXT("Num.Man"), { FString::Printf(TEXT("%.1f"), Value / L.NumberMan) });
	}
	return FText::AsNumber(FMath::FloorToInt64(Value)).ToString();
}

void AYJJWaveHUD::DrawPlotTooltip()
{
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJBattle* Current = Battle();
	if (HoverPlot == INDEX_NONE || Current->bGameOver || HoverPlot == RingPlot)
	{
		return;
	}
	const FYJJPlot& Plot = Current->Plots[HoverPlot];
	TArray<TPair<FString, FLinearColor>> Lines;
	if (Plot.bLocked)
	{
		Lines.Emplace(YJJLoc::Get(TEXT("UI.PlotLocked")), YJJUI::ShopDimPaper);
	}
	else if (Plot.Building == INDEX_NONE)
	{
		const FYJJBuildingDef& Def = YJJData::Building(SelectedBuilding);
		Lines.Emplace(YJJLoc::Format(TEXT("UI.PlotBuild"), { YJJLoc::Get(Def.NameKey) }), YJJUI::ShopPaper);
		Lines.Emplace(YJJLoc::Get(Def.DescKey), YJJUI::ShopDimPaper);
		const int32 Cost = Current->BuildCost(SelectedBuilding);
		Lines.Emplace(YJJLoc::Format(TEXT("UI.Cost"), { FormatCount(Cost) }), Current->Gold >= Cost ? YJJUI::ShopPaper2 : YJJUI::ShopHot);
	}
	else
	{
		const FYJJBuildingDef& Def = YJJData::Building(Plot.Building);
		Lines.Emplace(YJJLoc::Format(TEXT("UI.PlotTitle"), { YJJLoc::Get(Def.NameKey), Plot.Level }), YJJUI::ShopPaper);
		const FString Every = FString::Printf(TEXT("%.1f"), Current->SpawnInterval(HoverPlot));
		const float YieldNow = Def.YieldAmount * (1.f + Def.StatPerLevel * (Plot.Level - 1));
		if (Def.HasUnit())
		{
			Lines.Emplace(YJJLoc::Format(TEXT("UI.PlotSpawn"), { Current->SpawnCount(HoverPlot), Every }), YJJUI::ShopDimPaper);
		}
		else if (Def.Throws())
		{
			Lines.Emplace(YJJLoc::Format(TEXT("UI.PlotThrow"), { FMath::RoundToInt(Def.ThrowDamage * (1.f + Def.StatPerLevel * (Plot.Level - 1))), Def.ThrowCap, Every }), YJJUI::ShopDimPaper);
		}
		else if (Def.Yield != EYJJYield::None)
		{
			Lines.Emplace(YJJLoc::Format(Def.Yield == EYJJYield::Gold ? TEXT("UI.PlotYieldGold") : TEXT("UI.PlotYieldBones"), { FMath::RoundToInt(YieldNow), Every }), YJJUI::ShopDimPaper);
		}
		else
		{
			Lines.Emplace(YJJLoc::Get(TEXT("UI.PlotAura")), YJJUI::ShopDimPaper);
		}
		// 이웃 효과: 지금 붙어 있는 것만
		for (int32 StatIndex = 0; StatIndex < static_cast<int32>(EYJJStat::Count); ++StatIndex)
		{
			const EYJJStat Stat = static_cast<EYJJStat>(StatIndex);
			const float Value = Current->SynergyBonus(HoverPlot, Stat);
			if (Value != 0.f)
			{
				const FString Amount = YJJData::IsFlatStat(Stat) ? FString::Printf(TEXT("%+d"), FMath::RoundToInt(Value)) : FString::Printf(TEXT("%+d%%"), FMath::RoundToInt(Value * Percent));
				Lines.Emplace(YJJLoc::Format(TEXT("UI.Synergy"), { YJJLoc::Format(*(FString(TEXT("Stat.")) + YJJData::StatKey(Stat)), { Amount, FString() }) }), YJJUI::ShopPink);
			}
		}
		const int32 Cost = Current->UpgradeCost(HoverPlot);
		if (Cost > 0)
		{
			Lines.Emplace(YJJLoc::Format(TEXT("UI.PlotUpgrade"), { FormatCount(Cost) }), Current->Gold >= Cost ? YJJUI::ShopPaper2 : YJJUI::ShopHot);
		}
		else
		{
			Lines.Emplace(YJJLoc::Get(TEXT("UI.PlotMax")), YJJUI::ShopPink);
		}
	}

	const FVector2f Mouse = ToVirtual(MouseScreen());
	const float Pad = UI().TextPad;
	const float LineH = UI().TipLineH;
	const float W = UI().TipW;
	const float H = Pad * Twice + LineH * Lines.Num();
	const float X = FMath::Min(Mouse.X + UI().TipOffset, VirtualW - W);
	const float Y = FMath::Clamp(Mouse.Y - H * Half, 0.f, VirtualHeight - H);
	DrawPanel(X, Y, W, H, YJJUI::PanelTint);
	for (int32 Line = 0; Line < Lines.Num(); ++Line)
	{
		DrawValueLabel(Lines[Line].Key, X + Pad, Y + Pad + LineH * Line, UI().SmallText, Lines[Line].Value, W - Pad * Twice);
	}
}

float AYJJWaveHUD::ResultStep(float Start) const
{
	return FMath::Clamp((ResultAge - Start) / FMath::Max(UI().ResultStepTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
}

void AYJJWaveHUD::DrawCut(float X, float Y, float W)
{
	// 종이 위 뜯는 점선
	const FBox2f& Cell = YJJUI::ShopDotsCell;
	const float DotPx = (Cell.Max.X - Cell.Min.X) / YJJUI::ShopDotsCount;
	const float Step = FMath::Max(UI().ShopLeaderDot, 1.f);
	const int32 Count = FMath::FloorToInt(W / Step);
	for (int32 Done = 0; Done < Count; Done += YJJUI::ShopDotsCount)
	{
		const int32 Now = FMath::Min(Count - Done, YJJUI::ShopDotsCount);
		DrawPiece(ShopTexture, FBox2f(Cell.Min, FVector2f(Cell.Min.X + DotPx * Now, Cell.Max.Y)), X + Done * Step, Y, Now * Step, UI().ShopLeaderH, YJJUI::ShopDim);
	}
}

void AYJJWaveHUD::DrawGameOver()
{
	const FYJJBattle* Current = Battle();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (!Current->bGameOver || !Mode)
	{
		return;
	}
	// 결과: 왼쪽에 영수증이 올라오고 줄이 하나씩 찍힌 뒤 도장과 별, 오른쪽에 전리품 식권 (다 고르면 단추)
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJUILayout& L = UI();
	const float Pop = FMath::Clamp(ResultAge / FMath::Max(L.ResultPopTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
	DrawBox(0.f, 0.f, VirtualW, VirtualHeight, YJJUI::WithAlpha(YJJUI::Shade, Pop));
	const bool bWon = Current->bVictory;
	const float Room = bWon ? L.ResRoom : L.ResRoomLost;
	const float K = FMath::Min((VirtualW - L.ResEdge * Twice) / Room, 1.f);
	const float X = (VirtualW - Room * K) * Half;
	const float Top = (VirtualHeight - L.ResH * K) * Half;
	const float LootAt = DrawReceipt(X, Top + (VirtualHeight - Top) * FMath::Square(1.f - Pop), K);
	const float SideT = ResultStep(LootAt);
	if (Pop < 1.f || SideT <= 0.f)
	{
		return;
	}
	const float SideX = X + (L.ResW + L.ResGap) * K;
	const float SideW = X + Room * K - SideX;
	const float Slide = (1.f - SideT) * L.ResultSlide;
	if (Mode->LootPicksLeft() > 0 && Mode->LootOffer().Num() > 0)
	{
		DrawResultLoot(SideX, SideW, Top + Slide, K);
		return;
	}
	// 단추: 다 나온 뒤에야 누를 수 있다. 다음 스테이지가 있으면 그것이 맨 위 빨간 단추
	const int32 Count = Mode->HasNextStage() ? NumResultButtons : NumResultButtons - 1;
	const float W = FMath::Min(L.ResSlabW * K, SideW);
	const float H = L.ResSlabH * K;
	const float Gap = L.ResSlabGap * K;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const int32 Which = Count - 1 - Index;
		const float SlabX = SideX + (SideW - W) * Half;
		const float SlabY = (VirtualHeight - Count * H - (Count - 1) * Gap) * Half + Index * (H + Gap) + Slide;
		AddButton(ResultButtonKinds[Which], 0, SlabX, SlabY, W, H);
		const bool bHover = IsHovered(ResultButtonKinds[Which], 0);
		DrawSlab(SlabX, SlabY, W, H, YJJLoc::Get(ResultButtonKeys[Which]), L.ResSlabText * K, Index == 0 ? (bHover ? YJJUI::ShopRedHot : YJJUI::ShopRed) : YJJUI::ShopInk, YJJUI::ShopPaper);
		if (bHover && Index > 0)
		{
			DrawRing(SlabX, SlabY, W, H, L.ShopHoverW, YJJUI::ShopRed);
		}
	}
}

TArray<TPair<FString, FString>> AYJJWaveHUD::ReceiptRows() const
{
	// 영수증에 찍힐 줄들 (이름, 값)
	const FYJJBattle* Current = Battle();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const FYJJTuning& T = YJJData::Tune();
	TArray<TPair<FString, FString>> Rows;
	const auto Add = [&Rows](const TCHAR* Key, const FString& Value) { Rows.Emplace(YJJLoc::Get(Key), Value); };
	Add(TEXT("Shop.ResKills"), YJJLoc::Format(TEXT("Shop.ResCount"), { FormatCount(Current->Kills) }));
	Add(TEXT("Shop.ResFallen"), YJJLoc::Format(TEXT("Shop.ResHead"), { FormatCount(Current->Fallen) }));
	if (Current->BestAceTag != 0)
	{
		Add(TEXT("Shop.ResAce"), YJJLoc::Format(TEXT("Shop.ResAceValue"), { AceName(Current->BestAceTag), Current->BestAceKills }));
	}
	// 점수는 줄이지 않고 쉼표 숫자 그대로 (2.0만 → 20,000)
	const FString Score = FText::AsNumber(Mode->RankScore()).ToString();
	Add(TEXT("Shop.ResScore"), Mode->RankPlace() == INDEX_NONE ? Score : YJJLoc::Format(TEXT("Shop.ResPlace"), { Score, Mode->RankPlace() + 1 }));
	if (Mode->HeatRaisedTo() > 0)
	{
		const int32 Heat = Mode->HeatRaisedTo();
		Add(TEXT("Shop.ResHeatUp"), YJJLoc::Format(TEXT("Shop.ResHeatValue"), { Heat, FMath::RoundToInt(T.HeatEnemyRate * Heat * YJJMeta::Percent), FMath::RoundToInt(T.HeatReward * Heat * YJJMeta::Percent) }));
	}
	if (YJJData::Heroes().IsValidIndex(Mode->NewHeroJoined()))
	{
		Add(TEXT("Shop.ResHero"), YJJLoc::Get(YJJData::Unit(YJJData::Heroes()[Mode->NewHeroJoined()].Unit).NameKey));
	}
	if (Mode->GetProgress().StockBones > 0.f)
	{
		Add(TEXT("Shop.ResStock"), YJJLoc::Format(TEXT("Shop.ResGain"), { FMath::RoundToInt(Mode->GetProgress().StockBones) }));
	}
	return Rows;
}

float AYJJWaveHUD::DrawReceipt(float X, float Y, float K)
{
	// 영수증 한 장 (K = 좁은 화면에서 줄이는 비율). 다 찍히는 때를 돌려준다
	const FYJJBattle* Current = Battle();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const FYJJUILayout& L = UI();
	const bool bWon = Current->bVictory;
	const float W = L.ResW * K;
	const float Mid = X + W * Half;
	const float X0 = X + L.ResPad * K;
	const float X1 = X + W - L.ResPad * K;
	DrawSlip(X, Y, W, L.ResH * K, YJJUI::ShopPaper, true);
	DrawBox(X, Y + L.ShopTear, W, L.ResHead * K - L.ShopTear, bWon ? YJJUI::ShopRed : YJJUI::ShopInk);
	DrawLabelCentered(YJJLoc::Get(TEXT("Shop.Receipt")), Mid, Y + L.ResHead * K * Half, L.ResHeadText * K, YJJUI::ShopPaper, W - L.ResPad * K * Twice);
	const FString Stage = YJJLoc::Get(Current->StageDef().NameKey) + (Current->Heat > 0 ? TEXT("  ") + YJJLoc::Format(TEXT("Shop.ResHeat"), { Current->Heat }) : FString());
	DrawLabelCentered(Stage, Mid, Y + L.ResStageY * K, L.ResStage * K, YJJUI::ShopInk, W * Half);
	const int32 Seconds = FMath::RoundToInt(Current->Time);
	const FString Clock = YJJLoc::Format(TEXT("UI.Timer"), { Seconds / SecondsPerMinute, FString::Printf(TEXT("%02d"), Seconds % SecondsPerMinute) });
	DrawLabelCentered(YJJLoc::Get(TEXT("Shop.ResTime")) + TEXT("  ") + Clock, Mid, Y + L.ResSayY * K, L.ResSay * K, YJJUI::ShopDim, W * Half);
	DrawCut(X, Y + L.ResLine1 * K, W);

	// 줄이 하나씩 찍힌다. 줄이 많으면 사이를 좁힌다
	const TArray<TPair<FString, FString>> Rows = ReceiptRows();
	const float RowStep = FMath::Min(L.ResRowStep, (L.ResRowEnd - L.ResRowY) / FMath::Max(Rows.Num() - 1, 1)) * K;
	float At = L.ResultPopTime + L.ResultStepTime;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		if (ResultAge >= At)
		{
			DrawLeader(Rows[Index].Key, Rows[Index].Value, X0, X1, Y + L.ResRowY * K + Index * RowStep, L.ResRow * K, YJJUI::ShopInk);
		}
		At += L.ResultStepTime * Half;
	}
	DrawCut(X, Y + L.ResLine2 * K, W);
	if (ResultAge >= At)
	{
		const FString Souls = YJJLoc::Format(TEXT("Shop.ResGain"), { FormatCount(Current->SoulsEarned) });
		float SoulsW = 0.f;
		MakeFont(Souls, L.ResSoul * K, 1.f, 0.f, SoulsW);
		DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.ResSouls")), X0, Y + L.ResSoulY * K, L.ResSoulName * K, YJJUI::ShopInk, 0.f, X1 - X0 - SoulsW - L.ShopLeaderGap);
		DrawLabelLeftMiddle(Souls, X1, Y + L.ResSoulY * K, L.ResSoul * K, YJJUI::ShopRed, 1.f);
	}
	At += L.ResultStepTime;
	DrawCut(X, Y + L.ResLine3 * K, W);
	// 새 최고 기록이면 그 말을, 아니면 추모 한 줄
	const bool bBest = Mode->RankPlace() == 0;
	DrawLabelCentered(YJJLoc::Get(bBest ? TEXT("UI.NewBest") : TEXT("Book.Remember")), Mid, Y + L.ResRememberY * K, L.ResSay * K, bBest ? YJJUI::ShopRed : YJJUI::ShopDim, W - L.ResPad * K * Twice);

	// 돌파·실패 도장: 크게 떠 있다가 쾅
	const float StampT = ResultStep(At);
	if (StampT > 0.f)
	{
		const float StampX = X1 + (L.ResPad - L.ResStampX) * K;
		const float StampY = Y + L.ResStampY * K;
		const FLinearColor Color = YJJUI::WithAlpha(bWon ? YJJUI::ShopRed : YJJUI::ShopInk, StampT);
		PushTurn(StampX, StampY, L.ResStampTilt, K * FMath::Lerp(L.ResultStarPopScale, 1.f, StampT));
		DrawStamp(YJJLoc::Get(bWon ? TEXT("Shop.Won") : TEXT("Shop.Lost")), StampX, StampY, L.ResStamp, Color, YJJUI::WithAlpha(YJJUI::ShopPaper, StampT));
		PopTurn();
	}
	At += L.ResultStepTime;
	const int32 Stars = bWon ? Current->Stars : 0;
	DrawResultStars(Mid, Y + L.ResDotY * K, At, Stars, K);
	return At + L.ResultStepTime + Stars * L.ResultStarDelay;
}

void AYJJWaveHUD::DrawResultLoot(float X, float W, float Top, float K)
{
	// 오른쪽: 걸이에 걸린 전리품 식권. 하나 고르기
	const FYJJUILayout& L = UI();
	const FYJJBattle* Current = Battle();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const TConstArrayView<FYJJLootOffer> Offer = Mode->LootOffer();
	// 이 스테이지 고유 전리품을 몇 개 모았나 (다 모으려면 이 스테이지를 그만큼 깨야 한다)
	int32 Taken = 0;
	int32 Total = 0;
	YJJMeta::StageTrophies(Mode->GetProgress(), Current->Stage, Taken, Total);
	const FString Title = Total > 0 ? YJJLoc::Format(TEXT("Loot.StageTitle"), { YJJLoc::Get(Current->StageDef().NameKey), Taken, Total }) : YJJLoc::Format(TEXT("Loot.Title"), { Mode->LootPicksLeft() });
	const float Shift = Top - L.ResY * K;
	DrawLabelLeftMiddle(Title, X, Shift + L.ResTitleY * K, L.ResTitle * K, YJJUI::ShopPaper, 0.f, W);
	DrawRail(X, Shift + L.ResRailY * K, W);
	const int32 Count = Offer.Num();
	const float CardW = FMath::Min(L.LootCardW * K, (W - (Count - 1) * L.LootGap * K) / Count);
	const float CardH = L.LootCardH * K;
	const float Y = Shift + L.ResRailY * K + L.ShopTicketHang;
	const float Left = X + (W - Count * CardW - (Count - 1) * L.LootGap * K) * Half;
	const float Pad = L.ShopPad * K;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float CX = Left + Index * (CardW + L.LootGap * K);
		const float Mid = CX + CardW * Half;
		AddButton(EButton::Loot, Index, CX, Y, CardW, CardH);
		const bool bHover = IsHovered(EButton::Loot, Index);
		DrawSlip(CX, Y, CardW, CardH, YJJUI::ShopPaper);
		DrawBox(CX, Y, CardW, L.LootHead * K, bHover ? YJJUI::ShopRed : YJJUI::ShopInk);
		DrawLabelCentered(YJJMeta::LootName(Offer[Index]), Mid, Y + L.LootHead * K * Half, L.LootName * K, YJJUI::ShopPaper, CardW - Pad * Twice);
		// 병영 전리품은 그 건물 그림, 나머지는 아이콘
		const float Art = L.LootIconSize * K;
		const float ArtY = Y + L.LootIconY * K;
		const FYJJLootDef& Def = YJJData::Loot()[Offer[Index].Loot];
		if (Def.Kind == EYJJLootKind::Barracks && YJJData::Buildings().IsValidIndex(Offer[Index].Target))
		{
			DrawFitBuilding(Offer[Index].Target, Mid, ArtY + Art, CardW, Art, FLinearColor::White);
		}
		else
		{
			DrawIcon(YJJMeta::LootIcon(Offer[Index]), Mid - Art * Half, ArtY, Art);
		}
		DrawCut(CX, Y + L.LootCutY * K, CardW);
		float TextY = Y + L.LootTextY * K;
		for (const FString& Line : WrapText(YJJMeta::LootDesc(Offer[Index]), L.LootText * K, CardW - Pad * Twice))
		{
			DrawLabelCentered(Line, Mid, TextY, L.LootText * K, YJJUI::ShopInk, CardW - Pad * Twice);
			TextY += L.LootTextStep * K;
		}
		if (bHover)
		{
			DrawRing(CX, Y, CardW, CardH - L.ShopTear, L.ShopHoverW, YJJUI::ShopRed);
		}
	}
}

void AYJJWaveHUD::DrawResultStars(float CenterX, float CenterY, float Start, int32 Stars, float K)
{
	// 별 도장: 빈 동그라미 셋에 얻은 만큼 빨간 도장이 하나씩 쾅 찍힌다
	const FYJJUILayout& L = UI();
	const int32 MaxStars = FMath::RoundToInt(L.ResultStarCount);
	const float R = L.ResDotR * K;
	for (int32 Index = 0; Index < MaxStars; ++Index)
	{
		const float X = CenterX + (Index - (MaxStars - 1) * Half) * L.ResDotStep * K;
		DrawRimDisc(X, CenterY, R, L.ResDotLine * K, YJJUI::ShopDim, YJJUI::ShopPaper);
		const float Local = ResultAge - (Start + Index * L.ResultStarDelay);
		if (Index >= Stars || Local <= 0.f)
		{
			continue;
		}
		if (StarsSounded <= Index)
		{
			StarsSounded = Index + 1;
			FYJJAudio::Play(this, SoundStar);
		}
		const float T = FMath::Clamp(Local / FMath::Max(L.ResultStepTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const float Grow = FMath::Lerp(L.ResultStarPopScale, 1.f, T * T);
		DrawDisc(X, CenterY, R * Grow, YJJUI::WithAlpha(YJJUI::ShopRed, T));
		DrawLabelCentered(YJJLoc::Get(TEXT("Shop.Star")), X, CenterY, L.ResDotText * K * Grow, YJJUI::WithAlpha(YJJUI::ShopPaper, T));
	}
}

void AYJJWaveHUD::DrawDebugLine()
{
	if (!bShowDebug)
	{
		return;
	}
	// 좌측 패널 맨 아래 두 줄
	const FYJJHordeView& Horde = View();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const int32 Fps = FMath::RoundToInt(static_cast<float>(MsPerSecond) / FMath::Max(FrameMs, KINDA_SMALL_NUMBER));
	const float X = UI().PanelPad;
	const float W = UI().SidePanelW - UI().PanelPad * Twice;
	const float Bottom = VirtualHeight - UI().PanelPad;
	DrawLabel(YJJLoc::Format(TEXT("UI.Debug1"), { Horde.Num(EYJJTeam::Player) + Horde.Num(EYJJTeam::Enemy), Fps, Horde.Projectiles.Num() }),
		X, Bottom - UI().TinyText * Twice - UI().DebugLineGap, UI().TinyText, YJJUI::Muted, 0.f, W);
	DrawLabel(YJJLoc::Format(TEXT("UI.Debug2"), {
			FString::Printf(TEXT("%.1f"), Horde.StepMs),
			FString::Printf(TEXT("%.1f"), UnitDrawMs),
			FString::Printf(TEXT("%.1f"), Mode ? Mode->LastSimWaitMs() : 0.f) }),
		X, Bottom - UI().TinyText, UI().TinyText, YJJUI::Muted, 0.f, W);
}

// ---------------------------------------------------------------------------------------------
// 특성 성좌

float AYJJWaveHUD::TreeLeft() const
{
	// 월드맵에서는 화면 왼쪽 끝부터, 전투 중에는 왼쪽 판 오른쪽부터
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	return Mode && Mode->GetScreen() != EYJJScreen::Battle ? 0.f : UI().SidePanelW;
}

float AYJJWaveHUD::TreeFitScale(FVector2f& OutOrigin) const
{
	// 별이 놓인 네모를 차림표 왼쪽 빈자리에 꽉 차게 (가로세로 비율 유지). OutOrigin = 별 자리 (0, 0) 이 놓일 화면 자리
	const FYJJUILayout& L = UI();
	FBox2f Stars(ForceInit);
	for (const FYJJPerkDef& Perk : YJJData::Perks())
	{
		Stars += Perk.Pos;
	}
	const FBox2f Room(FVector2f(TreeLeft() + L.TreeEdge, L.TreeTop), FVector2f(VirtualW - L.BookInfoW * FMath::Clamp((VirtualW - L.BookCenterMin) / (L.BookListW + L.BookInfoW), L.BookSideMin, 1.f) - L.TreeEdge, VirtualHeight - L.TreeEdge));
	const FVector2f Size = FVector2f::Max(Stars.GetSize(), FVector2f::UnitVector);
	const float Scale = FMath::Max(FMath::Min(Room.GetSize().X / Size.X, Room.GetSize().Y / Size.Y), KINDA_SMALL_NUMBER);
	OutOrigin = Room.GetCenter() - Stars.GetCenter() * Scale;
	return Scale;
}

int32 AYJJWaveHUD::PerkAt(const FVector2f& Virtual) const
{
	// 별이 작아 둘레 PerkReachPad 까지 눌린다. 여럿이 걸리면 가장 가까운 별
	const TConstArrayView<FYJJPerkDef> Perks = YJJData::Perks();
	FVector2f Origin;
	const float Scale = TreeFitScale(Origin);
	int32 Best = INDEX_NONE;
	float BestDistance = 0.f;
	for (int32 Perk = 0; Perk < Perks.Num(); ++Perk)
	{
		const float Distance = FVector2f::Distance(Origin + Perks[Perk].Pos * Scale, Virtual) - PerkRadius(Perks[Perk].Kind) - UI().PerkReachPad;
		if (Distance <= BestDistance)
		{
			Best = Perk;
			BestDistance = Distance;
		}
	}
	return Best;
}

FString AYJJWaveHUD::PerkTitle(int32 Perk) const
{
	const FYJJPerkDef& Def = YJJData::Perks()[Perk];
	return YJJLoc::Get(!Def.NameKey.IsEmpty() ? *Def.NameKey : (Def.Kind == EYJJPerkKind::Start ? TEXT("Perk.Start") : TEXT("Perk.Small")));
}

FString AYJJWaveHUD::PerkText(int32 Perk) const
{
	return EffectText(YJJData::Perks()[Perk]);
}

FString AYJJWaveHUD::EffectText(const FYJJPerkDef& Def) const
{
	TArray<FString> Lines;
	for (const FYJJPerkDef::FMod& Mod : Def.Mods)
	{
		const FString Target = Mod.Building == INDEX_NONE ? YJJLoc::Get(TEXT("Target.All")) : YJJLoc::Get(YJJData::Building(Mod.Building).NameKey);
		// 쐐기는 깎이는 값도 있어 부호를 그대로 붙인다
		const FString Value = YJJData::IsFlatStat(Mod.Stat)
			? FString::Printf(TEXT("%+d"), FMath::RoundToInt(Mod.Value))
			: FString::Printf(TEXT("%+d%%"), FMath::RoundToInt(Mod.Value * Percent));
		Lines.Add(YJJLoc::Format(*(FString(TEXT("Stat.")) + YJJData::StatKey(Mod.Stat)), { Value, Target }));
	}
	const FYJJPerkDef::FSpecial& Special = Def.Special;
	if (Special.Kind != EYJJSpecial::None)
	{
		const FString Target = Special.Target == INDEX_NONE ? YJJLoc::Get(TEXT("Target.All"))
			: Special.Target == FYJJPerkDef::HeroTarget ? YJJLoc::Get(YJJData::Unit(Battle() ? Battle()->HeroDef().Unit : YJJData::HeroUnit()).NameKey)
			: YJJLoc::Get(YJJData::Unit(YJJData::Building(Special.Target).Unit).NameKey);
		const FString A = FString::Printf(TEXT("%d"), FMath::RoundToInt(Special.A * Percent));
		const FString B = FString::Printf(TEXT("%d"), FMath::RoundToInt(Special.B * Percent));
		const FString RawA = FString::Printf(TEXT("%g"), Special.A);
		const FString RawB = FString::Printf(TEXT("%g"), Special.B);
		// 서식 자리: {0} 대상, {1} A%, {2} B%, {3} A 그대로, {4} B 그대로
		Lines.Add(YJJLoc::Format(*(FString(TEXT("Special.")) + YJJData::SpecialKey(Special.Kind)), { Target, A, B, RawA, RawB }));
	}
	return FString::Join(Lines, TEXT("\n"));
}

float AYJJWaveHUD::PerkRadius(EYJJPerkKind Kind) const
{
	switch (Kind)
	{
	case EYJJPerkKind::Small: return UI().PerkSmall;
	case EYJJPerkKind::Keystone: return UI().PerkKeystone;
	default: return UI().PerkBig;
	}
}

void AYJJWaveHUD::DrawTree()
{
	// 특성 창: 종이 위 별자리. 찍은 별과 길은 빨강, 다음에 찍을 수 있는 별은 먹 테, 나머지는 흐리게. 오른쪽은 고른 별 차림표
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const TConstArrayView<FYJJPerkDef> Perks = YJJData::Perks();
	const float Left = TreeLeft();
	LayoutBook();
	DrawBox(Left, 0.f, VirtualW - Left, VirtualHeight, YJJUI::ShopPaper);
	DrawBox(Left, 0.f, VirtualW - Left, L.ShopBand, YJJUI::ShopRed);
	FVector2f Origin;
	const float Scale = TreeFitScale(Origin);
	const auto Spot = [&Origin, Scale, Perks](int32 Perk) { return Origin + Perks[Perk].Pos * Scale; };

	for (int32 Perk = 0; Perk < Perks.Num(); ++Perk)
	{
		for (const int32 Link : Perks[Perk].Links)
		{
			if (Link >= Perk)
			{
				const bool bBoth = Current->IsAllocated(Perk) && Current->IsAllocated(Link);
				DrawLine(Spot(Perk), Spot(Link), bBoth ? YJJUI::ShopRed : YJJUI::ShopSpent, bBoth ? L.LinkTakenWidth : L.LinkWidth);
			}
		}
	}

	HoverPerk = ForcedHoverPerk != INDEX_NONE ? ForcedHoverPerk : PerkAt(ToVirtual(MouseScreen()));
	TreePick = Perks.IsValidIndex(TreePick) ? TreePick : 0;
	const int32 Shown = HoverPerk != INDEX_NONE ? HoverPerk : TreePick;
	const float Pulse = Half + Half * FMath::Sin(GetWorld()->GetRealTimeSeconds() * L.GlowSpeed);
	for (int32 Perk = 0; Perk < Perks.Num(); ++Perk)
	{
		const FYJJPerkDef& Def = Perks[Perk];
		const FVector2f At = Spot(Perk);
		const float Radius = PerkRadius(Def.Kind);
		const bool bTaken = Current->IsAllocated(Perk);
		const bool bReach = Current->IsReachable(Perk);
		const bool bSolid = Def.Kind == EYJJPerkKind::Small || Def.Kind == EYJJPerkKind::Start;
		if (Perk == Shown)
		{
			DrawRimDisc(At.X, At.Y, Radius + L.PerkPickGap + L.PerkPickLine, L.PerkPickLine, YJJUI::ShopInk, YJJUI::ShopPaper);
		}
		// 영혼이 모여 지금 찍을 수 있는 별은 테가 붉게 숨 쉰다
		const FLinearColor Rim = bTaken ? YJJUI::ShopRed : (bReach ? FMath::Lerp(YJJUI::ShopInk, YJJUI::ShopRed, Current->CanAllocate(Perk) ? Pulse : 0.f) : YJJUI::ShopDim);
		DrawRimDisc(At.X, At.Y, Radius, bTaken && !bSolid ? L.PerkLineTaken : L.PerkLine, Rim, bTaken && bSolid ? YJJUI::ShopRed : (bTaken || bReach ? YJJUI::ShopPaper : YJJUI::ShopPaper2));
		const bool bLit = bTaken || bReach;
		const float IconSize = Radius * Twice * L.PerkIconScale;
		if (Def.Kind == EYJJPerkKind::Start || Def.Kind == EYJJPerkKind::Keystone)
		{
			DrawLabelCentered(YJJLoc::Get(Def.Kind == EYJJPerkKind::Start ? TEXT("Perk.StartMark") : TEXT("Perk.KeystoneMark")), At.X, At.Y, IconSize, Def.Kind == EYJJPerkKind::Start ? YJJUI::ShopPaper : (bTaken ? YJJUI::ShopRed : (bLit ? YJJUI::ShopInk : YJJUI::ShopDim)));
		}
		else if (const int32 Icon = PerkIcon(Perk); Icon != INDEX_NONE)
		{
			DrawIcon(Icon, At.X - IconSize * Half, At.Y - IconSize * Half, IconSize, YJJUI::WithAlpha(FLinearColor::White, bLit ? 1.f : L.PerkIconDim));
		}
		if (const EYJJSpell Spell = static_cast<EYJJSpell>(Def.Spell); Def.Kind == EYJJPerkKind::Spell && Current->SpellLevel(Spell) < YJJData::SpellMaxLevel(Spell))
		{
			// 주문 별: 아래에 Lv (다 올렸으면 적지 않는다. 옆 별과 겹치고 오른쪽 설명에 나온다)
			DrawLabelCentered(YJJLoc::Format(TEXT("Spell.LvOf"), { Current->SpellLevel(Spell), YJJData::SpellMaxLevel(Spell) }), At.X, At.Y + Radius + L.SpellNodeLvGap + L.TinyText * Half, L.TinyText, YJJUI::ShopInk);
		}
	}
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Map.Perks")), Left + L.TreeHeadX, L.TreeHeadY, L.TreeHead, YJJUI::ShopInk, 0.f, (Book.InfoX - Left) * Quarter);
	DrawPerkInfo(Shown);
}

int32 AYJJWaveHUD::PerkIcon(int32 Perk) const
{
	const FYJJPerkDef& Def = YJJData::Perks()[Perk];
	return Def.Kind == EYJJPerkKind::Spell ? SpellIcon(static_cast<EYJJSpell>(Def.Spell)) : Def.Icon;
}

void AYJJWaveHUD::DrawPerkInfo(int32 Perk)
{
	// 특성 창 오른쪽 차림표: 이름 · 그림과 효과 · 영혼 · 이어진 별 · 찍기 단추 (단추는 마지막에 누른 별을 찍는다)
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const TConstArrayView<FYJJPerkDef> Perks = YJJData::Perks();
	const FYJJPerkDef& Def = Perks[Perk];
	const bool bSpell = Def.Kind == EYJJPerkKind::Spell;
	const float X0 = Book.TextX;
	const float X1 = Book.TextRight;
	DrawBox(Book.InfoX, 0.f, Book.InfoW, VirtualHeight, YJJUI::ShopPaper);
	DrawBox(Book.InfoX, 0.f, Book.InfoW, L.ShopBand, YJJUI::ShopRed);
	DrawBox(Book.InfoX, L.ShopBand, L.ShopFrame, VirtualHeight - L.ShopBand, YJJUI::ShopInk);
	DrawInfoHead(PerkTitle(Perk), YJJUI::ShopInk);

	// 그림 옆에 종류와 효과. 그림이 없는 별은 글만
	const int32 Icon = PerkIcon(Perk);
	float TextX = X0;
	if (Icon != INDEX_NONE)
	{
		const float Size = L.TreeInfoIcon * Book.Fit;
		DrawIcon(Icon, X0, L.WinArtY, Size);
		TextX += Size + L.ShopPad;
	}
	const FString KindName = YJJLoc::Get(Def.Kind == EYJJPerkKind::Notable ? TEXT("Perk.KindNotable") : Def.Kind == EYJJPerkKind::Keystone ? TEXT("Perk.KindKeystone") : bSpell ? TEXT("Perk.KindSpell") : TEXT("Perk.KindSmall"));
	float Y = L.WinArtY;
	DrawLabel(KindName, TextX, Y, L.ShopNoteText, YJJUI::ShopDim, 0.f, X1 - TextX);
	Y += L.ShopDescStep + L.ShopPad * Half;
	const float BodySize = bSpell ? L.WinRowNote : L.WinSmallRow;
	TArray<FString> Body;
	(bSpell ? SpellText(static_cast<EYJJSpell>(Def.Spell)) : PerkText(Perk)).ParseIntoArray(Body, TEXT("\n"));
	for (const FString& Text : Body)
	{
		for (const FString& Line : WrapText(Text, BodySize, X1 - TextX))
		{
			DrawValueLabel(Line, TextX, Y, BodySize, YJJUI::ShopInk, X1 - TextX);
			Y += BodySize + L.ShopDescStep - L.ShopNoteText;
		}
	}
	Y = FMath::Max(Y, L.WinArtY + (Icon != INDEX_NONE ? L.TreeInfoIcon * Book.Fit : 0.f)) + L.WinSectionGap + L.WinRow * Half;

	const TPair<const TCHAR*, FString> Rows[] = {
		{ TEXT("Shop.Needs"), FormatCount(Current->PerkCost()) },
		{ TEXT("Shop.Have"), FormatCount(Current->Souls) },
		{ TEXT("Shop.TakenCount"), FString::FromInt(Current->NumAllocated()) } };
	for (const TPair<const TCHAR*, FString>& Row : Rows)
	{
		DrawLeader(YJJLoc::Get(Row.Key), Row.Value, X0, X1, Y, L.WinRow, YJJUI::ShopInk);
		Y += L.WinRowStep;
	}
	Y += L.WinSectionGap * Half - L.WinRowStep * Half;
	DrawBox(X0, Y, X1 - X0, Twice, YJJUI::ShopInk);
	Y += L.WinSectionGap + L.WinSection * Half;
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.Linked")), X0, Y, L.WinSection, YJJUI::ShopRed, 0.f, X1 - X0);
	Y += L.WinSection * Half + L.WinSectionGap;
	for (const int32 Link : Def.Links)
	{
		if (Y + L.WinSmallStep > L.ShopEquipY)
		{
			break;
		}
		// 작은 별은 이름이 없어 효과를 적는다
		const bool bTaken = Current->IsAllocated(Link);
		const FString Name = Perks[Link].Kind == EYJJPerkKind::Small ? PerkText(Link).Replace(TEXT("\n"), ListSeparator) : PerkTitle(Link);
		DrawLeader(Name, YJJLoc::Get(bTaken ? TEXT("Shop.Learned") : TEXT("Shop.NotYet")), X0, X1, Y, L.WinSmallRow, bTaken ? YJJUI::ShopRed : YJJUI::ShopInk);
		Y += L.WinSmallStep;
	}

	const FString Cost = FormatCount(Current->PerkCost());
	const bool bReach = Current->IsReachable(Perk);
	const bool bCan = Current->CanAllocate(Perk);
	const FString Label = bCan ? (bSpell ? YJJLoc::Format(TEXT("Spell.LevelUp"), { Cost }) : YJJLoc::Get(TEXT("Perk.Take")))
		: bReach ? YJJLoc::Format(TEXT("Perk.NeedSouls"), { Cost })
		: YJJLoc::Get(Current->IsAllocated(Perk) ? (bSpell ? TEXT("Spell.Max") : TEXT("Perk.Taken")) : TEXT("Perk.Locked"));
	DrawInfoSlab(EButton::PerkTake, Label, bCan && Perk == TreePick, true, !bCan);
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	DrawBackText(Mode && Mode->GetScreen() != EYJJScreen::Battle ? EButton::MapClose : EButton::TreeClose, X0, X1 - X0);
}

void AYJJWaveHUD::TakePerk(int32 Perk)
{
	// 별 찍기: 별을 누르거나 차림표 단추로. 누른 별은 차림표에 남는다
	if (!YJJData::Perks().IsValidIndex(Perk))
	{
		return;
	}
	TreePick = Perk;
	if (EditBattle()->Allocate(Perk))
	{
		GetWorld()->GetAuthGameMode<AYJJWaveGameMode>()->SaveProgress();
	}
}

// ---------------------------------------------------------------------------------------------
// 입력

void AYJJWaveHUD::HandleMouseDown(bool bRight)
{
	FYJJBattle* Current = EditBattle();
	AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (!Current || !Mode)
	{
		return;
	}
	// 앞서 누른 버튼이 아직 동작 전이면 새 입력은 받지 않는다
	if (PendingClickKind != INDEX_NONE)
	{
		return;
	}
	const FVector2f Mouse = MouseScreen();
	if (bRight)
	{
		if (AimingSpell != INDEX_NONE || RingPlot != INDEX_NONE || bAimPot)
		{
			AimingSpell = INDEX_NONE;
			bAimPot = false;
			RingPlot = INDEX_NONE;
			return;
		}
		bDragging = true;
		DragLast = DragStart = Mouse;
		return;
	}

	if (const FYJJButton* Button = ButtonAt(ToVirtual(Mouse)))
	{
		// 고르는 버튼(막사·주문·영웅·칸·스테이지)은 고르는 소리, 양념 카드는 판에서 고른 소리, 나머지는 딸깍
		const EButton Kind = static_cast<EButton>(Button->Kind);
		const bool bSelect = Kind == EButton::BuildCard || Kind == EButton::Spell || Kind == EButton::HeroPick || Kind == EButton::BookPick || Kind == EButton::WorldStage || Kind == EButton::Seasoning || Kind == EButton::Loot;
		if (Kind != EButton::Card)
		{
			FYJJAudio::Play(this, bSelect ? SoundSelect : SoundClick);
		}
		ClickFlashRect = Button->Rect;
		ClickFlashStart = AnimClock;
		// 번쩍임을 잠깐 보여 준 뒤 동작한다 (창이 바로 닫혀 효과만 허공에 남지 않게). 웨이브 부르기는 꾹 누르기라 바로
		if (Kind == EButton::CallWave)
		{
			ActivateButton(Kind, Button->Index);
		}
		else
		{
			PendingClickKind = Button->Kind;
			PendingClickIndex = Button->Index;
			PendingClickAt = AnimClock + UI().ClickActDelay;
		}
		return;
	}
	if (Mode->GetScreen() == EYJJScreen::WorldMap && bTreeOpen)
	{
		// 월드맵 특성 창: 별을 눌러 찍는다 (아웃게임에서만)
		TakePerk(PerkAt(ToVirtual(Mouse)));
		return;
	}
	if (Mode->GetScreen() != EYJJScreen::Battle)
	{
		return;
	}

	if (bOptionsOpen)
	{
		return;
	}
	if (Mode->CutsceneLine())
	{
		if (!FinishCutsceneTyping())
		{
			Mode->NextCutsceneLine();
		}
		return;
	}
	if (bTreeOpen)
	{
		TakePerk(PerkAt(ToVirtual(Mouse)));
		return;
	}
	bLeftDown = true;
	bLeftDragged = false;
	DragLast = DragStart = Mouse;
}

void AYJJWaveHUD::RunPendingClick()
{
	if (PendingClickKind == INDEX_NONE || AnimClock < PendingClickAt)
	{
		return;
	}
	const EButton Kind = static_cast<EButton>(PendingClickKind);
	PendingClickKind = INDEX_NONE;
	ActivateButton(Kind, PendingClickIndex);
}

void AYJJWaveHUD::ActivateButton(EButton Kind, int32 Index)
{
	FYJJBattle* Current = EditBattle();
	AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (!Current || !Mode)
	{
		return;
	}
	switch (Kind)
	{
	case EButton::BuildCard:
		// 누르면 그 카드 아래 구매 팝업, 같은 카드나 다른 카드를 누르면 닫힌다
		// 병사 없는 건물(금고·부엌·북)은 즉시 구매가 없다
		SelectedBuilding = Index;
		BuyPopupFor = BuyPopupFor == INDEX_NONE && YJJData::Building(Index).HasUnit() ? Index : INDEX_NONE;
		break;
	case EButton::Spell:
		PressSpell(static_cast<EYJJSpell>(Index));
		break;
	case EButton::CallWave:
		// 떼는 순간 부른다 (손가락으로 꾹 누르고 있으면 정보만 보고 뗀다)
		bWaveCallHeld = true;
		WaveCallPressTime = AnimClock;
		break;
	case EButton::Tree:
		bTreeOpen = true;
		break;
	case EButton::TreeClose:
		bTreeOpen = false;
		break;
	case EButton::Speed:
		Mode->CycleSpeed();
		break;
	case EButton::Restart:
		Mode->Restart();
		break;
	case EButton::NextStage:
		Mode->NextStage();
		break;
	case EButton::Card:
		PickSeasoning(Index);
		break;
	case EButton::Buy:
		if (!Current->Buy(BuyPopupFor, Index))
		{
			WarnGoldShort(Current->Gold, Current->BuyCost(BuyPopupFor, Index));
		}
		break;
	case EButton::PlotUpgrade:
		if (!Current->Upgrade(RingPlot))
		{
			WarnGoldShort(Current->Gold, Current->UpgradeCost(RingPlot));
		}
		break;
	case EButton::PlotSell:
		Current->Sell(RingPlot);
		RingPlot = INDEX_NONE;
		break;
	case EButton::Option:
		HandleOption(Index);
		break;
	case EButton::OpenOptions:
		bOptionsOpen = !bOptionsOpen;
		break;
	case EButton::Pot:
		OpenPot();
		break;
	case EButton::Charge:
		TryHeroCharge();
		break;
	case EButton::HeroPick:
		if (YJJData::Heroes().IsValidIndex(Index))
		{
			Mode->SetHero(YJJData::Heroes()[Index].Id);
		}
		break;
	case EButton::PerkTake:
		TakePerk(TreePick);
		break;
	case EButton::MapPanel:
		// 같은 버튼을 다시 누르면 닫는다
		OpenMapPanel(MapPanel == static_cast<EYJJMapPanel>(Index) ? EYJJMapPanel::None : static_cast<EYJJMapPanel>(Index));
		break;
	case EButton::MapClose:
		OpenMapPanel(EYJJMapPanel::None);
		break;
	case EButton::BookPick:
		BookView = Index;
		break;
	case EButton::BookEquip:
		if (MapPanel == EYJJMapPanel::Heroes && YJJData::Heroes().IsValidIndex(BookView))
		{
			Mode->SetHero(YJJData::Heroes()[BookView].Id);
			Mode->SaveProgress();
		}
		else if (MapPanel == EYJJMapPanel::Barracks)
		{
			Mode->ToggleLoadout(BookView);
		}
		else if (MapPanel == EYJJMapPanel::Dex && YJJData::Recipes().IsValidIndex(BookView))
		{
			Mode->SetDish(YJJData::Recipes()[BookView].Id);
		}
		break;
	case EButton::TitleStart:
		Mode->GoToWorldMap();
		break;
	case EButton::TitleQuit:
		if (APlayerController* Player = GetOwningPlayerController())
		{
			Player->ConsoleCommand(TEXT("quit"));
		}
		break;
	case EButton::WorldStage:
		if (Mode->IsStageOpen(Index))
		{
			Mode->StartStage(Index);
		}
		break;
	case EButton::WorldBack:
		Mode->GoToTitle();
		break;
	case EButton::ResultMap:
		Mode->GoToWorldMap();
		break;
	case EButton::Loot:
		if (Mode->LootOffer().IsValidIndex(Index))
		{
			const FString Name = YJJMeta::LootName(Mode->LootOffer()[Index]);
			if (Mode->PickLoot(Index))
			{
				AddBanner(YJJLoc::Format(TEXT("Loot.Taken"), { Name }));
			}
		}
		break;
	}
}

void AYJJWaveHUD::HandleMouseUp(bool bRight)
{
	if (bRight)
	{
		// 끌지 않고 뗐으면 영웅을 그 자리로 보낸다
		const bool bSend = bDragging && FVector2f::Distance(MouseScreen(), DragStart) <= UI().DragStartPixels * ViewScale;
		bDragging = false;
		const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
		if (bSend && Mode && Mode->GetScreen() == EYJJScreen::Battle && !IsMouseOverUI() && !bTreeOpen && !bOptionsOpen)
		{
			SendHero(ScreenToWorld(MouseScreen()));
		}
		return;
	}
	if (bWaveCallHeld)
	{
		bWaveCallHeld = false;
		const bool bShort = !bTouchPointer || AnimClock - WaveCallPressTime < UI().LongPressTime;
		if (bShort && HoverButton(EButton::CallWave))
		{
			EditBattle()->CallWave();
		}
	}
	// 끌지 않고 뗐으면 전장 클릭 (짓기·강화·냄비·주문 조준)
	const bool bClick = bLeftDown && !bLeftDragged;
	bLeftDown = bLeftDragged = false;
	if (bClick)
	{
		ClickWorld();
	}
}

void AYJJWaveHUD::HandleWheel(float Delta)
{
	if (bTreeOpen || FMath::IsNearlyZero(Delta))
	{
		return;
	}
	// 커서 아래 지점을 붙잡고 확대·축소
	const FVector2f Mouse = MouseScreen();
	const FVector2f Before = ScreenToWorld(Mouse);
	// 도트가 1px 이상인 구간은 정수 px 단계로 한 칸씩 (1.2배씩 곱하면 다시 같은 단계로 반올림돼 안 움직인다)
	const float Px = DotPixels(Zoom);
	const float Step = Delta > 0.f ? 1.f : -1.f;
	if (Px >= UI().ZoomSnapMinPx && (Step > 0.f || FMath::RoundToInt(Px) > 1))
	{
		Zoom = ZoomForDots(FMath::RoundToInt(Px) + FMath::RoundToInt(Step));
		Zoom = Zoom > UI().ZoomMax ? ZoomForDots(FMath::RoundToInt(Px)) : Zoom;
	}
	else if (Step > 0.f && DotPixels(Zoom * UI().ZoomStep) >= UI().ZoomSnapMinPx)
	{
		Zoom = ZoomForDots(1);
	}
	else
	{
		Zoom = FMath::Clamp(Zoom * FMath::Pow(UI().ZoomStep, Delta), UI().ZoomMin, UI().ZoomMax);
	}
	CamCenter += Before - ScreenToWorld(Mouse);
	ClampCamera();
}

void AYJJWaveHUD::PinchBegin(const FVector2f& Mid)
{
	PinchStartZoom = Zoom;
	PinchLastMid = Mid;
}

void AYJJWaveHUD::PinchUpdate(float Ratio, const FVector2f& Mid)
{
	if (bTreeOpen)
	{
		return;
	}
	// 두 손가락 가운데 지점을 붙잡고 확대·축소, 가운데가 움직인 만큼 화면도 따라간다
	const FVector2f Before = ScreenToWorld(Mid);
	Zoom = FMath::Clamp(PinchStartZoom * Ratio, UI().ZoomMin, UI().ZoomMax);
	CamCenter += Before - ScreenToWorld(Mid);
	CamCenter -= (Mid - PinchLastMid) / Zoom;
	PinchLastMid = Mid;
	ClampCamera();
}

void AYJJWaveHUD::ClickWorld()
{
	FYJJBattle* Current = EditBattle();
	if (Current->bGameOver || IsMouseOverUI())
	{
		return;
	}
	const FVector2f World = ScreenToWorld(MouseScreen());
	if (bAimPot)
	{
		PourPot(Current->Horde.LaneOf(World.Y));
		return;
	}
	if (AimingSpell != INDEX_NONE)
	{
		Current->Cast(static_cast<EYJJSpell>(AimingSpell), World);
		AimingSpell = INDEX_NONE;
		return;
	}
	const int32 Plot = PlotAt(World);
	if (bAimHero && Plot == INDEX_NONE)
	{
		SendHero(World);
		return;
	}
	// 영웅을 누르면 다음에 누르는 자리로 보낸다
	bAimHero = Plot == INDEX_NONE && View().HeroHP > 0.f && FVector2f::Distance(View().HeroPos, World) < UI().HeroPickRadius;
	BuyPopupFor = INDEX_NONE;
	// 링 메뉴 밖을 누르면 닫는다 (같은 막사를 다시 누르면 닫힌 채로)
	const bool bRingWasOpen = RingPlot == Plot && Plot != INDEX_NONE;
	RingPlot = INDEX_NONE;
	if (bRingWasOpen)
	{
		return;
	}
	// 유닛 고르기: 누르면 아래에 유닛 정보 (국자는 F3·주문 칸으로만, 클릭으로는 내려치지 않는다)
	const FYJJHordeView& Units = View();
	int32 Nearest = INDEX_NONE;
	float NearestSq = FMath::Square(UI().UnitPickRadius);
	for (int32 Slot = 0; Slot < Units.HighWater; ++Slot)
	{
		const float DistSq = FVector2f::DistSquared(Units.Pos[Slot], World);
		if (Units.Alive[Slot] && DistSq < NearestSq)
		{
			NearestSq = DistSq;
			Nearest = Slot;
		}
	}
	// 아래 유닛 정보: 유닛을 누르면 열고, 빈 곳을 누르면 닫는다
	bUnitInfoOpen = Nearest != INDEX_NONE && Plot == INDEX_NONE;
	if (bUnitInfoOpen)
	{
		PickedType = Units.Type[Nearest];
		PickedPos = Units.Pos[Nearest];
	}
	// 빈 땅의 소품을 누르면 짧은 장난 (주문 조준·병영 짓기·유닛 고르기가 먼저)
	if (Plot == INDEX_NONE && Nearest == INDEX_NONE)
	{
		PokeDecor(DecorAt(World));
	}
	if (Plot == INDEX_NONE)
	{
		return;
	}
	if (Current->Plots[Plot].Building == INDEX_NONE)
	{
		// 잠긴 칸·고르지 않은 막사는 금화 탓이 아니니 알리지 않는다
		if (!Current->Build(Plot, SelectedBuilding) && !Current->bGameOver && !Current->Plots[Plot].bLocked && Current->Loadout.Contains(SelectedBuilding))
		{
			WarnGoldShort(Current->Gold, Current->BuildCost(SelectedBuilding));
		}
	}
	else
	{
		// 지은 막사는 바로 업그레이드하지 않고 링 메뉴를 연다
		RingPlot = Plot;
		FYJJAudio::Play(this, SoundSelect);
	}
}

void AYJJWaveHUD::HandleKey(const FKey& Key)
{
	FYJJBattle* Current = EditBattle();
	AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (!Current || !Mode)
	{
		return;
	}
	// 타이틀: 엔터·스페이스 시작 / 월드맵: ESC 는 열린 창부터 닫고, 아무 창도 없을 때만 타이틀
	if (Mode->GetScreen() == EYJJScreen::Title)
	{
		if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
		{
			Mode->GoToWorldMap();
		}
		else if (Key == EKeys::Escape)
		{
			bOptionsOpen = !bOptionsOpen;
		}
		return;
	}
	if (Mode->GetScreen() == EYJJScreen::WorldMap)
	{
		if (Key == EKeys::Escape)
		{
			if (bOptionsOpen)
			{
				bOptionsOpen = false;
			}
			else if (MapPanel != EYJJMapPanel::None || bTreeOpen)
			{
				OpenMapPanel(EYJJMapPanel::None);
			}
			else
			{
				Mode->GoToTitle();
			}
		}
		return;
	}
	// 컷씬: 스페이스·엔터 다음 줄, ESC 건너뛰기
	if (Mode->CutsceneLine())
	{
		if (Key == EKeys::Escape)
		{
			Mode->SkipCutscene();
		}
		else if ((Key == EKeys::SpaceBar || Key == EKeys::Enter) && !FinishCutsceneTyping())
		{
			Mode->NextCutsceneLine();
		}
		return;
	}
	const int32 BuildingIndex = BuildingIndexForKey(Key);
	// 카드를 고르는 중이면 1·2·3 은 카드
	if (Current->bCardPending && BuildingIndex != INDEX_NONE)
	{
		PickSeasoning(BuildingIndex);
		return;
	}
	if (LoadoutBuilding(BuildingIndex) != INDEX_NONE)
	{
		SelectedBuilding = LoadoutBuilding(BuildingIndex);
		return;
	}

	const int32 SpellIndex = SpellIndexForKey(Key);
	if (SpellIndex != INDEX_NONE)
	{
		PressSpell(static_cast<EYJJSpell>(SpellIndex));
	}
	else if (Key == EKeys::E)
	{
		TryHeroCharge();
	}
	else if (Key == EKeys::H)
	{
		Current->ReleaseHero();
	}
	else if (Key == EKeys::Q)
	{
		OpenPot();
	}
	else if (Key == EKeys::Escape)
	{
		// ESC: 열린 것을 닫고, 아무것도 없으면 옵션을 연다
		if (bOptionsOpen || bTreeOpen || bAimPot || bAimHero || AimingSpell != INDEX_NONE || BuyPopupFor != INDEX_NONE || RingPlot != INDEX_NONE)
		{
			bOptionsOpen = bTreeOpen = bAimPot = bAimHero = false;
			AimingSpell = INDEX_NONE;
			BuyPopupFor = INDEX_NONE;
			RingPlot = INDEX_NONE;
		}
		else
		{
			bOptionsOpen = true;
		}
	}
	else if (Key == EKeys::F)
	{
		Mode->CycleSpeed();
	}
	else if (Key == EKeys::P || Key == EKeys::SpaceBar)
	{
		Mode->TogglePause();
	}
	else if (Key == EKeys::R && Current->bGameOver && Mode->LootPicksLeft() == 0)
	{
		Mode->Restart();
	}
	else if (Key == EKeys::N && Current->bGameOver && Mode->LootPicksLeft() == 0)
	{
		Mode->NextStage();
	}
	else if (Key == EKeys::F4)
	{
		bShowDebug = !bShowDebug;
	}
	else if (Key == EKeys::Home)
	{
		// 전선으로 시점 이동
		const float Front = View().Front[static_cast<int32>(EYJJTeam::Enemy)];
		FocusWorld(FVector2f(Front > 0.f ? Front : Current->CampEdgeX, Current->FieldHeight * Half), Zoom);
	}
}

int32 AYJJWaveHUD::SpellIndexForKey(const FKey& Key)
{
	if (Key == EKeys::F1) { return static_cast<int32>(EYJJSpell::Meteor); }
	if (Key == EKeys::F2) { return static_cast<int32>(EYJJSpell::Rally); }
	if (Key == EKeys::F3) { return static_cast<int32>(EYJJSpell::Ladle); }
	return INDEX_NONE;
}

void AYJJWaveHUD::PressSpell(EYJJSpell Spell)
{
	FYJJBattle* Current = EditBattle();
	const int32 Index = static_cast<int32>(Spell);
	if (!NeedsAim(Spell))
	{
		Current->Cast(Spell, FVector2f::ZeroVector);
		AimingSpell = INDEX_NONE;
	}
	else
	{
		// 조준 상태로: 전장을 클릭한 자리에 떨어진다 (같은 주문을 다시 누르면 취소, 오른쪽 클릭·ESC도 취소)
		AimingSpell = AimingSpell == Index || !Current->CanCast(Spell) ? INDEX_NONE : Index;
		bAimPot = false;
	}
}

int32 AYJJWaveHUD::SpellIcon(EYJJSpell Spell) const
{
	switch (Spell)
	{
	case EYJJSpell::Rally: return FMath::RoundToInt(UI().UiRally);
	case EYJJSpell::Ladle: return FMath::RoundToInt(UI().UiLadle);
	default: return FMath::RoundToInt(UI().UiMeteor);
	}
}

FString AYJJWaveHUD::SpellStatText(EYJJSpell Spell, const FYJJSpellStats& Stats) const
{
	// 서식 자리: {0} 위력, {1} 반경, {2} 재사용 대기, {3} 지속, {4} 폭 (반경 x 2)
	const FString Key = FString(TEXT("SpellStat.")) + YJJData::SpellKey(Spell);
	return YJJLoc::Format(*Key, {
		FString::Printf(TEXT("%g"), Stats.Power),
		FString::Printf(TEXT("%g"), Stats.Radius),
		FString::Printf(TEXT("%g"), Stats.Cooldown),
		FString::Printf(TEXT("%g"), Stats.Duration),
		FString::Printf(TEXT("%g"), Stats.Radius * Twice) });
}

FString AYJJWaveHUD::SpellText(EYJJSpell Spell) const
{
	const FYJJBattle* Current = Battle();
	const int32 Level = Current->SpellLevel(Spell);
	const int32 MaxLevel = YJJData::SpellMaxLevel(Spell);
	TArray<FString> Lines;
	Lines.Add(YJJLoc::Format(TEXT("Spell.LvOf"), { Level, MaxLevel }));
	Lines.Add(SpellStatText(Spell, YJJData::SpellStats(Spell, Level)));
	if (Level < MaxLevel)
	{
		Lines.Add(YJJLoc::Format(TEXT("Spell.Next"), { Level + 1, SpellStatText(Spell, YJJData::SpellStats(Spell, Level + 1)) }));
	}
	// Lv별 특수 효과: 서식 자리 {0} A, {1} B, {2} A%, {3} B%
	for (const FYJJSpellLevel& Row : YJJData::SpellLevels(Spell))
	{
		if (Row.Fx == EYJJSpellFx::None)
		{
			continue;
		}
		const FString FxKey = FString(TEXT("SpellFx.")) + YJJData::SpellFxKey(Row.Fx);
		const FString Fx = YJJLoc::Format(*FxKey, {
			FString::Printf(TEXT("%g"), Row.A),
			FString::Printf(TEXT("%g"), Row.B),
			FString::Printf(TEXT("%d"), FMath::RoundToInt(Row.A * Percent)),
			FString::Printf(TEXT("%d"), FMath::RoundToInt(Row.B * Percent)) });
		Lines.Add(YJJLoc::Format(Row.Level <= Level ? TEXT("Spell.FxOn") : TEXT("Spell.FxLocked"), { Row.Level, Fx }));
	}
	return FString::Join(Lines, TEXT("\n"));
}

int32 AYJJWaveHUD::BuildingIndexForKey(const FKey& Key)
{
	for (int32 Index = 0; Index < NumBuildingKeys; ++Index)
	{
		if (Key == *BuildingKeys[Index])
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

// ---------------------------------------------------------------------------------------------
// 카드·배너

void AYJJWaveHUD::DrawCardPick()
{
	// 국자 뜨기: 카드 아래 솥에서 국자 하나가 재료를 하나씩 떠 올린다. 국자 안 재료가 슬롯처럼 휙휙 바뀌다 탁 멈추고
	// (김 색이 등급을 미리 흘린다: 하양 → 금빛 → 무지개, 금빛이 오르다 꺼지면 아깝다) 그 카드 자리로 던져진다. 셋 다 뜨면 하나를 고른다
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const float Pad = L.ShopPad;
	// 정비 시간: 전투는 멈추지 않는다 → 화면은 살짝만 어둡게, 남은 시간 막대
	DrawBox(0.f, 0.f, VirtualW, VirtualHeight, YJJUI::WithAlpha(YJJUI::Ink, L.ScoopShade));
	const float CenterX = WorldCenterVirtualX();
	// 정비 시간이 끝나 저절로 고르는 중: 국자가 덜 떴으면 바로 다 뜬 것으로
	if (Current->AutoPickChoice != INDEX_NONE && ScoopSerial == Current->CardOfferSerial && Current->CardOffer.Num() > 0)
	{
		ScoopAge = FMath::Max(ScoopAge, ScoopLandTime(Current->CardOffer.Num() - 1));
		for (bool& Locked : ScoopLocked)
		{
			Locked = true;
		}
	}
	const bool bDone = IsScoopDone();
	// 먹판: 제목 · 안내 · 남은 시간 막대
	const float PlateX = CenterX - L.CardPlateW * Half;
	DrawShade(PlateX, L.CardPlateY, L.CardPlateW, L.CardPlateH + L.RefitBarH, 1.f);
	DrawBox(PlateX, L.CardPlateY, L.CardPlateW, L.CardPlateH, YJJUI::ShopInk);
	DrawLabelCentered(YJJLoc::Get(bDone ? TEXT("UI.CardTitle") : TEXT("UI.ScoopTitle")), CenterX, L.CardPlateY + L.CardPlateTitleY, L.CardPlateText, YJJUI::ShopPaper, L.CardPlateW - Pad * Twice);
	const FString Sub = YJJLoc::Format(TEXT("UI.RefitSub"), { FMath::RoundToInt(YJJData::Tune().RefitDiscount * Percent) });
	DrawLabelCentered(Sub, CenterX, L.CardPlateY + L.CardPlateNoteY, L.CardPlateNote, YJJUI::ShopDimPaper, L.CardPlateW - Pad * Twice);
	const float Left = Current->RefitLeft() / FMath::Max(YJJData::Tune().RefitTime, KINDA_SMALL_NUMBER);
	DrawThinBar(PlateX, L.CardPlateY + L.CardPlateH, L.CardPlateW, L.RefitBarH, Left, Left < L.RefitBarWarn ? YJJUI::ShopHot : YJJUI::ShopRed, YJJUI::ShopGaugeBack);

	const int32 Count = Current->CardOffer.Num();
	// 좁은 화면에서는 식권 사이를 좁힌다
	const float Gap = FMath::Clamp((VirtualW - L.SidePanelW - L.RailEnd * Twice - Count * L.CardW) / FMath::Max(Count - 1, 1), 0.f, L.CardPickGap);
	const float Total = Count * L.CardW + (Count - 1) * Gap;
	const float Y = L.CardRailY + L.ShopTicketHang;
	DrawRail(CenterX - Total * Half - L.RailEnd, L.CardRailY, Total + L.RailEnd * Twice);
	if (!bDone)
	{
		// 식권 자리를 누르면 바로 다 뜬다 (전장은 그대로 누를 수 있게 식권 자리만)
		AddButton(EButton::Card, INDEX_NONE, CenterX - Total * Half, Y, Total, L.CardPickH);
	}
	TArray<FVector2f> Icons;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float X = CenterX - Total * Half + Index * (L.CardW + Gap);
		Icons.Add(FVector2f(X + L.CardW * Half, Y + L.CardIconY + L.CardIconSize * Half));
		const float Since = ScoopAge - ScoopLandTime(Index);
		if (Since >= 0.f)
		{
			DrawScoopCard(Index, X, Y, Since);
			// 고른 것(저절로든 직접이든): 빨간 테와 '선택!' 도장, 나머지는 어둡게
			if (Index == Current->AutoPickChoice)
			{
				const float Pulse = Half + Half * FMath::Sin(AnimClock * L.AutoPickPulse);
				DrawRing(X, Y, L.CardW, L.CardPickH - L.ShopTear, L.PerkLineTaken, FMath::Lerp(YJJUI::ShopRed, YJJUI::ShopHot, Pulse));
				const float StampY = Y + L.CardIconY + L.CardIconSize * Half;
				PushTurn(X + L.CardW * Half, StampY, L.WinCellTilt);
				DrawStamp(YJJLoc::Get(Current->bPlayerPicked ? TEXT("UI.PlayerPick") : TEXT("UI.AutoPick")), X + L.CardW * Half, StampY, L.CardName, YJJUI::ShopRed, YJJUI::ShopPaper);
				PopTurn();
			}
			else if (Current->AutoPickChoice != INDEX_NONE)
			{
				DrawBox(X, Y, L.CardW, L.CardPickH, YJJUI::WithAlpha(YJJUI::Ink, L.AutoPickDim));
			}
			continue;
		}
		// 아직 안 뜬 자리: 빈 식권에 물음표. 지금 뜨고 있는 자리는 조금 밝게
		const bool bNext = ScoopAge >= ScoopStartTime(Index);
		DrawSlip(X, Y, L.CardW, L.CardPickH, bNext ? YJJUI::ShopPaper2 : YJJUI::ShopSpent);
		DrawBox(X, Y, L.CardW, L.ScoopBandH, YJJUI::ShopCool);
		DrawLabelCentered(UnknownGlyph, X + L.CardW * Half, Y + L.CardPickH * Half, L.TitleText * Twice, bNext ? YJJUI::ShopRed : YJJUI::ShopDim);
	}
	DrawScoop(CenterX, Icons);
}

void AYJJWaveHUD::DrawScoopCard(int32 Index, float X, float Y, float Since)
{
	// 양념 식권: 등급 띠 · 그림 · 이름 · 맛 한 줄 · 뜯는 선 · 효과
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const TConstArrayView<FYJJCardGrade> Grades = YJJData::CardGrades();
	const int32 GradeIndex = Current->CardOfferGrades.IsValidIndex(Index) ? Current->CardOfferGrades[Index] : 0;
	const FYJJCardGrade* Grade = Grades.IsValidIndex(GradeIndex) ? &Grades[GradeIndex] : nullptr;
	const FYJJPerkDef Def = FYJJBattle::GradedCard(Current->CardOffer[Index], GradeIndex);
	const bool bDone = IsScoopDone();

	// 전설: 식권 뒤에서 무지개 빛줄기가 돈다, 떨어질 때 덜컹
	if (Grade && Grade->bRainbow)
	{
		if (FxAtlas.Texture)
		{
			const float Ray = L.CardW * L.ScoopRaySize;
			const FYJJQuadBatch Rays = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, ScoopRayTurns);
			const FVector2f Mid = ViewOffset + FVector2f(X + L.CardW * Half, Y + L.CardPickH * Half) * ViewScale;
			for (int32 Turn = 0; Turn < ScoopRayTurns; ++Turn)
			{
				AddQuadRotated(Rays, Mid, FVector2f(Ray * ViewScale), ScoopAge * L.ScoopRaySpin + Turn * UE_HALF_PI, FxAtlas.UV(FMath::RoundToInt(L.FxRays)), FxAtlas.CellUV, YJJUI::WithAlpha(ScoopSteamColor(GradeIndex), L.ScoopRayAlpha), false);
			}
		}
		const float ShakeT = 1.f - FMath::Clamp(Since / FMath::Max(L.ScoopShakeTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
		X += FMath::Sin(Since * L.ScoopWobbleSpeed) * L.ScoopShake * ShakeT;
		Y += FMath::Cos(Since * L.ScoopWobbleSpeed * Half) * L.ScoopShake * ShakeT;
	}

	if (bDone)
	{
		AddButton(EButton::Card, Index, X, Y, L.CardW, L.CardPickH);
	}
	const float Mid = X + L.CardW * Half;
	const float Pad = L.ShopPad;
	const float TextW = L.CardW - Pad * Twice;
	const bool bRare = GradeIndex > 0;
	DrawSlip(X, Y, L.CardW, L.CardPickH, YJJUI::ShopPaper);
	DrawBox(X, Y, L.CardW, L.ScoopBandH, bRare ? YJJUI::ShopRed : YJJUI::ShopInk);
	const float BandMid = Y + L.ScoopBandH * Half;
	DrawLabelLeftMiddle(FString::FromInt(Index + 1), X + Pad, BandMid, L.CardNo, YJJUI::ShopPaper, 0.f);
	if (Grade)
	{
		const FString Band = Grade->Mult > 1.f ? YJJLoc::Get(Grade->NameKey) + ListSeparator + YJJLoc::Format(TEXT("UI.GradeMult"), { FString::Printf(TEXT("%g"), Grade->Mult) }) : YJJLoc::Get(Grade->NameKey);
		DrawLabelLeftMiddle(Band, X + L.CardW - Pad, BandMid, L.CardGradeText, bRare ? YJJUI::ShopPink : YJJUI::ShopDimPaper, 1.f, TextW - L.CardNo);
	}
	if (Def.Icon != INDEX_NONE)
	{
		// 막 떨어져 툭 튄다
		const float Pop = FMath::Clamp(Since / FMath::Max(L.ScoopShakeTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const float Size = L.CardIconSize * FMath::Lerp(L.ScoopLockPop, 1.f, 1.f - FMath::Square(1.f - Pop));
		DrawIcon(Def.Icon, Mid - Size * Half, Y + L.CardIconY + (L.CardIconSize - Size) * Half, Size);
	}
	DrawLabelCentered(YJJLoc::Get(Def.NameKey), Mid, Y + L.CardNameY, L.CardName, YJJUI::ShopInk, TextW);
	float RowY = Y + L.CardFlavorY;
	if (!Def.FlavorKey.IsEmpty())
	{
		for (const FString& Line : WrapText(YJJLoc::Get(Def.FlavorKey), L.CardFlavor, TextW))
		{
			DrawLabelCentered(Line, Mid, RowY, L.CardFlavor, YJJUI::ShopDim, TextW);
			RowY += L.CardFlavorStep;
		}
	}
	RowY += L.CardCutGap - L.CardFlavorStep * Half;
	DrawCut(X, RowY, L.CardW);
	RowY += L.CardCutGap;
	// 효과가 아래로 넘치면 글자를 조금씩 줄여 다시 맞춘다
	const FString Effect = EffectText(Def);
	const float Room = Y + L.CardPickH - L.ShopTear - L.CardCutGap - RowY;
	float Scale = 1.f;
	TArray<FString> Lines = WrapText(Effect, L.CardEffect, TextW);
	while (Lines.Num() * L.CardEffectStep * Scale > Room && Scale > L.CardTextMinScale)
	{
		Scale = FMath::Max(Scale - L.CardTextShrinkStep, L.CardTextMinScale);
		Lines = WrapText(Effect, L.CardEffect * Scale, TextW);
	}
	RowY += FMath::Max(Room - Lines.Num() * L.CardEffectStep * Scale, 0.f) * Half;
	for (const FString& Line : Lines)
	{
		float LineW = 0.f;
		MakeFont(Line, L.CardEffect * Scale, 1.f, TextW, LineW);
		DrawValueLabel(Line, Mid - LineW * Half, RowY, L.CardEffect * Scale, YJJUI::ShopInk, TextW);
		RowY += L.CardEffectStep * Scale;
	}
	if (bDone && IsHovered(EButton::Card, Index) && Current->AutoPickChoice == INDEX_NONE)
	{
		DrawRing(X, Y, L.CardW, L.CardPickH - L.ShopTear, L.ShopHoverW, YJJUI::ShopRed);
	}
}

void AYJJWaveHUD::DrawScoop(float PotCenterX, const TArray<FVector2f>& CardIcons)
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const TConstArrayView<FYJJCardGrade> Grades = YJJData::CardGrades();
	const TConstArrayView<FYJJPerkDef> Cards = YJJData::Cards();
	const int32 Count = Current->CardOffer.Num();
	if (!UiAtlas.Texture || !BuildingAtlas.Texture || Count == 0)
	{
		return;
	}
	// 지금 뜨는 재료 (다 떴으면 마지막 것, 국자는 빈 채로 솥 위에 있다)
	int32 Index = 0;
	while (Index < Count - 1 && ScoopAge >= ScoopLandTime(Index))
	{
		++Index;
	}
	const bool bFinished = ScoopAge >= ScoopLandTime(Count - 1);
	const float Local = ScoopAge - ScoopStartTime(Index);
	const float LockAt = ScoopLockTime(Index) - ScoopStartTime(Index);
	const int32 GradeIndex = Current->CardOfferGrades.IsValidIndex(Index) ? Current->CardOfferGrades[Index] : 0;
	const bool bMiss = ScoopNearMiss.IsValidIndex(Index) && ScoopNearMiss[Index];
	const bool bReach = !bFinished && ScoopReach.IsValidIndex(Index) && ScoopReach[Index];
	const bool bHit = ScoopHit.IsValidIndex(Index) && ScoopHit[Index];
	const bool bTease = bReach && !bHit;

	// 솥 자리와 국자 오목한 곳 자리: 들고 있기 → 솥에 푹 → 다시 들기 → 덜덜 → 카드 쪽으로 튕겨 던지기
	const float PotSize = L.ScoopPotSize;
	// 뜨기 전 솥이 덜컹덜컹 (북소리와 함께)
	const float Intro = 1.f - FMath::Clamp(ScoopAge / FMath::Max(L.ScoopIntroTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
	const FVector2f PotTopLeft(PotCenterX - PotSize * Half + FMath::Sin(ScoopAge * L.ScoopWobbleSpeed) * L.ScoopIntroShake * Intro, VirtualHeight - L.ScoopPotBottom - PotSize);
	const float MouthY = PotTopLeft.Y + PotSize * L.PotRimY;
	const FVector2f Hold(PotCenterX, MouthY - L.ScoopHoldLift);
	const FVector2f Dipped(PotCenterX, MouthY + L.ScoopDipDepth);
	const float Dip = FMath::Clamp(Local / FMath::Max(L.ScoopDipTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
	const float Rise = FMath::Clamp((Local - L.ScoopDipTime) / FMath::Max(L.ScoopRiseTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
	const float Toss = FMath::Clamp((Local - LockAt) / FMath::Max(L.ScoopTossTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
	FVector2f Bowl = bFinished ? Hold : FMath::Lerp(FMath::Lerp(Hold, Dipped, FMath::SmoothStep(0.f, 1.f, Dip)), Hold, 1.f - FMath::Square(1.f - Rise));
	const FVector2f Target = CardIcons.IsValidIndex(Index) ? CardIcons[Index] : Hold;
	const float Side = FMath::Sign(Target.X - PotCenterX);
	float Angle = L.ScoopHoldTilt;
	if (!bFinished)
	{
		const float Spin = FMath::Clamp(Local / FMath::Max(LockAt, KINDA_SMALL_NUMBER), 0.f, 1.f);
		Angle += FMath::Sin(Local * L.ScoopWobbleSpeed) * L.ScoopWobble * (Rise >= 1.f && Toss <= 0.f ? 1.f - Spin : 0.f);
		// 던질 때 카드 쪽으로 홱 튕겼다 돌아온다
		Angle += FMath::Sin(Toss * UE_PI) * L.ScoopTossTilt * (Side == 0.f ? -1.f : Side);
	}

	// 리치: 마지막 칸이 크게 느려지는 동안 둘레가 어두워진다 (국자·솥만 밝게)
	const float SpinNow = FMath::Clamp(Local / FMath::Max(LockAt, KINDA_SMALL_NUMBER), 0.f, 1.f);
	const float Tense = bReach ? FMath::SmoothStep(L.ScoopReachHint, 1.f, SpinNow) * (1.f - Toss) : 0.f;
	if (Tense > 0.f)
	{
		DrawBox(0.f, 0.f, VirtualW, VirtualHeight, YJJUI::WithAlpha(YJJUI::Ink, L.ScoopReachShade * Tense));
	}

	// 국자 (솥이 앞에서 가리도록 먼저 그린다)
	float Sin = 0.f;
	float Cos = 1.f;
	FMath::SinCos(&Sin, &Cos, Angle);
	const float Ladle = L.ScoopLadleSize;
	const FVector2f Off((Half - L.ScoopBowlX) * Ladle, (Half - L.ScoopBowlY) * Ladle);
	const FVector2f LadleCenter = Bowl + FVector2f(Cos * Off.X - Sin * Off.Y, Sin * Off.X + Cos * Off.Y);
	{
		const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, UiAtlas.Texture, 1);
		AddQuadRotated(Batch, ViewOffset + LadleCenter * ViewScale, FVector2f(Ladle * ViewScale), Angle, UiAtlas.UV(FMath::RoundToInt(L.UiLadle)), UiAtlas.CellUV, FLinearColor::White, false);
	}

	// 국자 속 재료 릴: 처음엔 빠르게, 갈수록 느리게. 마지막 칸이 진짜 카드. 바뀔 때 위에서 툭 떨어져 들어온다
	const float Size = L.ScoopItemSize;
	if (!bFinished && Toss <= 0.f && Cards.Num() > 0)
	{
		const float Spin = FMath::Clamp(Local / FMath::Max(LockAt, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const int32 Steps = L.ScoopReelSteps + Index * L.ScoopReelStepsExtra + (bReach ? L.ScoopReachSteps : 0);
		const float Reel = Steps * (1.f - FMath::Square(1.f - Spin));
		const int32 Step = FMath::Min(FMath::FloorToInt(Reel), Steps);
		const float Slide = Step >= Steps ? 1.f : FMath::Frac(Reel);
		if (ScoopTicks.IsValidIndex(Index) && ScoopTicks[Index] < Step && Rise > 0.f)
		{
			ScoopTicks[Index] = Step;
			// 리치 끝무렵엔 딸깍 대신 심장 소리
			FYJJAudio::Play(this, bReach && Spin >= L.ScoopReachHint ? SoundScoopHeart : SoundScoopTick);
		}
		const int32 Shown = Step >= Steps ? Current->CardOffer[Index] : (Step * ScoopHashStep + Index * ScoopHashSlot + ScoopSerial * ScoopHashSerial) % Cards.Num();
		if (Cards[Shown].Icon != INDEX_NONE)
		{
			const float In = FMath::Min(Slide * Twice, 1.f);
			const float Drop = (1.f - In) * Size * L.ScoopReelShift;
			DrawIcon(Cards[Shown].Icon, Bowl.X - Size * Half, Bowl.Y - Size * (Half + L.ScoopItemLift) - Drop, Size, YJJUI::WithAlpha(FLinearColor::White, FMath::Lerp(Half, 1.f, In)));
		}
	}

	// 솥 (국자 아래쪽을 가린다)
	{
		const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, BuildingAtlas.Texture, 1);
		AddQuad(Batch, ViewOffset + PotTopLeft * ViewScale, FVector2f(PotSize * ViewScale), BuildingAtlas.UV(FMath::RoundToInt(L.PotCell), 0), BuildingAtlas.CellUV, FLinearColor::White, false);
	}
	if (bFinished)
	{
		return;
	}

	// 김: 도는 동안 등급을 흘린다. 아깝다면 금빛까지 오르다가 멈추는 순간 피식 꺼진다
	const float Spin = FMath::Clamp(Local / FMath::Max(LockAt, KINDA_SMALL_NUMBER), 0.f, 1.f);
	// 리치는 맞든 아니든 금빛까지 오른다 (안 맞으면 멈추는 순간 꺼진다)
	const int32 GoldGrade = FMath::Min(1, Grades.Num() - 1);
	const int32 HintGrade = bMiss || bReach ? FMath::Max(GradeIndex, GoldGrade) : GradeIndex;
	const float Hint = FMath::SmoothStep(L.ScoopHintStart, 1.f, Spin) * ((bMiss || bTease) && Toss > 0.f ? 1.f - Toss : 1.f);
	if (FxAtlas.Texture && Rise > 0.f)
	{
		const int32 Puffs = L.ScoopSteamPuffs;
		const FLinearColor SteamColor = FMath::Lerp(FLinearColor::White, ScoopSteamColor(HintGrade), Hint);
		const float Grow = 1.f + HintGrade * L.ScoopHintGrow * Hint;
		const FYJJQuadBatch Steam = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, Puffs);
		for (int32 Puff = 0; Puff < Puffs; ++Puff)
		{
			const float Phase = FMath::Frac(ScoopAge * L.ScoopSteamSpeed + static_cast<float>(Puff) / FMath::Max(Puffs, 1));
			const float PuffSize = L.ScoopSteamSize * Grow * FMath::Lerp(Half, 1.f, Phase);
			const FVector2f Spot = Bowl + FVector2f(FMath::Sin(Phase * FullTurn + Puff) * Size * PotSteamSpread, -Size * L.ScoopItemLift - L.ScoopSteamRise * Grow * Phase);
			AddQuad(Steam, ViewOffset + (Spot - FVector2f(PuffSize * Half)) * ViewScale, FVector2f(PuffSize * ViewScale), FxAtlas.UV(FMath::RoundToInt(L.FxSteam)), FxAtlas.CellUV, YJJUI::WithAlpha(SteamColor, L.ScoopSteamAlpha * FMath::Sin(Phase * UE_PI) * Rise * (1.f - Toss)), false);
		}
	}

	// 던진 재료: 국자에서 카드 그림 자리로 포물선 (커지면서)
	if (Toss > 0.f && Cards.IsValidIndex(Current->CardOffer[Index]) && Cards[Current->CardOffer[Index]].Icon != INDEX_NONE)
	{
		const FVector2f From(Bowl.X, Bowl.Y - Size * L.ScoopItemLift);
		const FVector2f At = FMath::Lerp(From, Target, Toss) - FVector2f(0.f, L.ScoopTossArc * FMath::Sin(Toss * UE_PI));
		const float Flying = FMath::Lerp(Size, L.CardIconSize, Toss);
		DrawIcon(Cards[Current->CardOffer[Index]].Icon, At.X - Flying * Half, At.Y - Flying * Half, Flying);
	}

	// 대박! / 아깝다! (국자 위로 떠올랐다 사라진다)
	const FYJJCardGrade* Grade = Grades.IsValidIndex(GradeIndex) ? &Grades[GradeIndex] : nullptr;
	const float Since = Local - LockAt;
	const bool bReachEnd = ScoopReach.IsValidIndex(Index) && ScoopReach[Index];
	// 끓어 넘침: 리치가 맞으면 솥에서 김이 분수처럼 솟는다
	if (bHit && bReachEnd && Since >= 0.f && Since < L.ScoopShoutTime && FxAtlas.Texture)
	{
		const float T = Since / FMath::Max(L.ScoopShoutTime, KINDA_SMALL_NUMBER);
		const int32 Puffs = L.ScoopBoilPuffs;
		const FYJJQuadBatch Boil = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, Puffs);
		for (int32 Puff = 0; Puff < Puffs; ++Puff)
		{
			const float Fan = (static_cast<float>(Puff) / FMath::Max(Puffs - 1, 1) - Half) * Twice;
			const float PuffSize = L.ScoopSteamSize * FMath::Lerp(Half, 1.f, T);
			const FVector2f Spot(PotCenterX + Fan * PotSize * Half * T, MouthY - L.ScoopBoilRise * FMath::Sin(T * UE_HALF_PI) * (1.f - FMath::Abs(Fan) * Half));
			AddQuad(Boil, ViewOffset + (Spot - FVector2f(PuffSize * Half)) * ViewScale, FVector2f(PuffSize * ViewScale), FxAtlas.UV(FMath::RoundToInt(L.FxSteam)), FxAtlas.CellUV, YJJUI::WithAlpha(ScoopSteamColor(FMath::Max(GradeIndex, GoldGrade)), L.ScoopSteamAlpha * (1.f - T)), false);
		}
	}
	if ((bMiss || bReachEnd || (Grade && Grade->bRainbow)) && Since >= 0.f && Since < L.ScoopShoutTime)
	{
		const float T = Since / FMath::Max(L.ScoopShoutTime, KINDA_SMALL_NUMBER);
		const bool bSad = bMiss || (bReachEnd && !bHit);
		const FLinearColor Shout = bSad ? YJJUI::Muted : ScoopSteamColor(FMath::Max(GradeIndex, GoldGrade));
		DrawLabelCentered(YJJLoc::Get(bSad ? TEXT("UI.ScoopMiss") : (bReachEnd ? TEXT("UI.ScoopBoilOver") : TEXT("UI.ScoopJackpot"))), Hold.X, Hold.Y - Size - L.ScoopSteamRise - L.ScoopShoutRise * T, L.ScoopShoutText, YJJUI::WithAlpha(Shout, 1.f - T * T));
	}
}

void AYJJWaveHUD::UpdateScoop(float DeltaSeconds)
{
	const FYJJBattle* Current = Battle();
	if (!Current->bCardPending)
	{
		return;
	}
	const int32 Count = Current->CardOffer.Num();
	if (ScoopSerial != Current->CardOfferSerial)
	{
		ScoopSerial = Current->CardOfferSerial;
		ScoopAge = 0.f;
		ScoopNearMiss.Init(false, Count);
		ScoopTicks.Init(0, Count);
		ScoopLocked.Init(false, Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			ScoopNearMiss[Index] = YJJData::CardGrades().Num() > 1 && Current->CardOfferGrades.IsValidIndex(Index) && Current->CardOfferGrades[Index] == 0 && Random.FRand() < UI().ScoopNearMissChance;
		}
		// 마지막 칸 리치: 그 재료를 넣으면 요리가 되거나 (이번 판 넣은 양념과 짝), 세 칸이 모두 같은 귀한 등급이면 맞는 리치.
		// 아니어도 가끔 리치가 걸린다 (결과는 이미 정해져 있다. 애태우는 연출만)
		ScoopReach.Init(false, Count);
		ScoopHit.Init(false, Count);
		const int32 Last = Count - 1;
		if (Last > 0)
		{
			const int32 LastCard = Current->CardOffer[Last];
			bool bHit = !Current->CardsTaken.Contains(LastCard) && Algo::AnyOf(YJJData::Recipes(), [Current, LastCard](const FYJJRecipeDef& Recipe)
			{
				return (Recipe.CardA == LastCard && Current->CardsTaken.Contains(Recipe.CardB)) || (Recipe.CardB == LastCard && Current->CardsTaken.Contains(Recipe.CardA));
			});
			const int32 FirstGrade = Current->CardOfferGrades.IsValidIndex(0) ? Current->CardOfferGrades[0] : 0;
			bool bSameGrade = FirstGrade > 0;
			for (int32 Index = 1; Index < Count; ++Index)
			{
				bSameGrade = bSameGrade && Current->CardOfferGrades.IsValidIndex(Index) && Current->CardOfferGrades[Index] == FirstGrade;
			}
			bHit = bHit || bSameGrade;
			ScoopHit[Last] = bHit;
			ScoopReach[Last] = bHit || Random.FRand() < UI().ScoopReachTease;
		}
		++ScoopsThisBattle;
		FYJJAudio::Play(this, SoundScoopDrum);
	}
	ScoopAge += DeltaSeconds * (ScoopsThisBattle > UI().ScoopFastAfter ? UI().ScoopFastSpeed : 1.f);
	// 국자에서 멈추는 순간 소리: 등급 소리 (아깝다면 김 빠지는 소리도)
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (ScoopLocked[Index] || ScoopAge < ScoopLockTime(Index))
		{
			continue;
		}
		ScoopLocked[Index] = true;
		const int32 Grade = Current->CardOfferGrades.IsValidIndex(Index) ? Current->CardOfferGrades[Index] : 0;
		if (YJJData::CardGrades().IsValidIndex(Grade) && !YJJData::CardGrades()[Grade].Sound.IsNone())
		{
			FYJJAudio::Play(this, YJJData::CardGrades()[Grade].Sound);
		}
		if (ScoopNearMiss[Index] || (ScoopReach[Index] && !ScoopHit[Index]))
		{
			FYJJAudio::Play(this, SoundScoopMiss);
		}
		if (ScoopHit[Index])
		{
			FYJJAudio::Play(this, SoundScoopBoil);
		}
	}
}

float AYJJWaveHUD::ScoopSpinDuration(int32 Index) const
{
	const FYJJUILayout& L = UI();
	const bool bMiss = ScoopNearMiss.IsValidIndex(Index) && ScoopNearMiss[Index];
	const bool bReach = ScoopReach.IsValidIndex(Index) && ScoopReach[Index];
	return FMath::Max(L.ScoopSpinTime + Index * L.ScoopSpinExtra + (bMiss ? L.ScoopNearMissExtra : 0.f) + (bReach ? L.ScoopReachExtra : 0.f), L.ScoopDipTime + L.ScoopRiseTime);
}

float AYJJWaveHUD::ScoopStartTime(int32 Index) const
{
	float Start = UI().ScoopIntroTime;
	for (int32 Before = 0; Before < Index; ++Before)
	{
		Start += ScoopSpinDuration(Before) + UI().ScoopTossTime;
	}
	return Start;
}

float AYJJWaveHUD::ScoopLockTime(int32 Index) const
{
	return ScoopStartTime(Index) + ScoopSpinDuration(Index);
}

float AYJJWaveHUD::ScoopLandTime(int32 Index) const
{
	return ScoopLockTime(Index) + UI().ScoopTossTime;
}

bool AYJJWaveHUD::IsScoopDone() const
{
	const FYJJBattle* Current = Battle();
	if (!Current || !Current->bCardPending || ScoopSerial != Current->CardOfferSerial || Current->CardOffer.Num() == 0)
	{
		return false;
	}
	return ScoopAge >= ScoopLandTime(Current->CardOffer.Num() - 1);
}

FLinearColor AYJJWaveHUD::ScoopSteamColor(int32 Grade) const
{
	const TConstArrayView<FYJJCardGrade> Grades = YJJData::CardGrades();
	if (!Grades.IsValidIndex(Grade))
	{
		return FLinearColor::White;
	}
	if (Grades[Grade].bRainbow)
	{
		const float Hue = FMath::Frac(AnimClock * UI().ScoopRainbowSpeed);
		return FLinearColor::MakeFromHSV8(static_cast<uint8>(Hue * MAX_uint8), static_cast<uint8>(MAX_uint8 * Half), MAX_uint8);
	}
	return Grades[Grade].Steam;
}

void AYJJWaveHUD::PickSeasoning(int32 Choice)
{
	FYJJBattle* Current = EditBattle();
	// 국자가 아직 뜨는 중이면: 누르면 바로 다 뜬다 (남은 것 중 가장 좋은 등급 소리 하나만)
	if (Current->bCardPending && !IsScoopDone())
	{
		if (ScoopSerial == Current->CardOfferSerial && Current->CardOffer.Num() > 0)
		{
			int32 Best = INDEX_NONE;
			for (int32 Index = 0; Index < Current->CardOffer.Num(); ++Index)
			{
				if (ScoopLocked.IsValidIndex(Index) && !ScoopLocked[Index])
				{
					ScoopLocked[Index] = true;
					Best = FMath::Max(Best, Current->CardOfferGrades.IsValidIndex(Index) ? Current->CardOfferGrades[Index] : 0);
				}
			}
			if (YJJData::CardGrades().IsValidIndex(Best) && !YJJData::CardGrades()[Best].Sound.IsNone())
			{
				FYJJAudio::Play(this, YJJData::CardGrades()[Best].Sound);
			}
			ScoopAge = FMath::Max(ScoopAge, ScoopLandTime(Current->CardOffer.Num() - 1));
		}
		return;
	}
	if (!Current->CardOffer.IsValidIndex(Choice))
	{
		return;
	}
	Current->ChooseCard(Choice);
}

void AYJJWaveHUD::DrawSeasonings(float X, float CenterY, float W)
{
	// 솥 칸 아래 한 줄: 이번 판 냄비에 넣은 양념 (제목 옆에 그림, 넘치면 +N)
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const float Icon = L.ShopSeasonIcon;
	const FString Title = YJJLoc::Get(TEXT("UI.Seasonings"));
	float TitleW = 0.f;
	MakeFont(Title, L.SmallText, 1.f, 0.f, TitleW);
	DrawLabelLeftMiddle(Title, X, CenterY, L.SmallText, YJJUI::ShopDim, 0.f);
	const float IconsX = X + TitleW + L.ShopPad;
	const float IconsW = X + W - IconsX;
	const int32 Taken = Current->CardsTaken.Num();
	if (Taken == 0)
	{
		DrawLabelLeftMiddle(YJJLoc::Get(TEXT("UI.SeasoningsNone")), IconsX, CenterY, L.TinyText, YJJUI::ShopDim, 0.f, IconsW);
		return;
	}
	const int32 Fit = FMath::Max(FMath::FloorToInt((IconsW + L.SeasoningGap) / (Icon + L.SeasoningGap)), 1);
	const int32 Shown = Taken > Fit ? Fit - 1 : Taken;
	for (int32 Index = 0; Index < Shown; ++Index)
	{
		const FYJJPerkDef& Def = YJJData::Cards()[Current->CardsTaken[Index]];
		const float IX = IconsX + Index * (Icon + L.SeasoningGap);
		const float IY = CenterY - Icon * Half;
		if (Def.Icon != INDEX_NONE)
		{
			DrawIcon(Def.Icon, IX, IY, Icon);
		}
		AddButton(EButton::Seasoning, Index, IX, IY, Icon, Icon);
	}
	if (Shown < Taken)
	{
		DrawLabelCentered(FString::Printf(TEXT("+%d"), Taken - Shown), IconsX + Shown * (Icon + L.SeasoningGap) + Icon * Half, CenterY, L.SmallText, YJJUI::ShopPaper);
	}
}

void AYJJWaveHUD::DrawSeasoningTooltip()
{
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJButton* Hover = ButtonAt(ToVirtual(MouseScreen()));
	const FYJJBattle* Current = Battle();
	if (!Hover || Hover->Kind != static_cast<int32>(EButton::Seasoning) || !Current->CardsTaken.IsValidIndex(Hover->Index))
	{
		return;
	}
	const FYJJPerkDef& Def = YJJData::Cards()[Current->CardsTaken[Hover->Index]];
	const FYJJUILayout& L = UI();
	const float Pad = L.TextPad;
	const float W = L.TipW;
	TArray<TPair<FString, FLinearColor>> Lines;
	Lines.Emplace(YJJLoc::Get(Def.NameKey), YJJUI::ShopPink);
	if (!Def.FlavorKey.IsEmpty())
	{
		for (const FString& Line : WrapText(YJJLoc::Get(Def.FlavorKey), L.SmallText, W - Pad * Twice))
		{
			Lines.Emplace(Line, YJJUI::ShopDimPaper);
		}
	}
	for (const FString& Line : WrapText(EffectText(Def), L.SmallText, W - Pad * Twice))
	{
		Lines.Emplace(Line, YJJUI::ShopPaper);
	}
	const FVector2f Mouse = ToVirtual(MouseScreen());
	const float H = Pad * Twice + L.TipLineH * Lines.Num();
	const float X = FMath::Min(Mouse.X + L.TipOffset, VirtualW - W);
	const float Y = FMath::Clamp(Mouse.Y - H, 0.f, VirtualHeight - H);
	DrawPanel(X, Y, W, H, YJJUI::PanelTint);
	for (int32 Line = 0; Line < Lines.Num(); ++Line)
	{
		DrawValueLabel(Lines[Line].Key, X + Pad, Y + Pad + L.TipLineH * Line, L.SmallText, Lines[Line].Value, W - Pad * Twice);
	}
}

int32 AYJJWaveHUD::NextMassacreStep(int32 After)
{
	for (int32 Scale = MassacreBase; Scale < TNumericLimits<int32>::Max() / MassacreBase; Scale *= MassacreBase)
	{
		for (const int32 Mantissa : MassacreMantissas)
		{
			if (Mantissa * Scale > After)
			{
				return Mantissa * Scale;
			}
		}
	}
	return TNumericLimits<int32>::Max();
}

void AYJJWaveHUD::AddBanner(const FString& Text, EYJJNotice Kind, FName Sound)
{
	if (Kind == EYJJNotice::Minor && Banners.Num() > 0)
	{
		return;
	}
	int32 At = 0;
	if (Kind == EYJJNotice::Instant)
	{
		// 앞선 즉답은 지우고, 떠 있던 알림은 뒤로 밀려 남은 시간만큼 이어서 뜬다
		Banners.RemoveAll([](const FYJJBanner& Banner) { return Banner.Kind == EYJJNotice::Instant; });
	}
	else
	{
		// 떠 있는 것 뒤로, 급한 것부터 온 차례대로
		while (At < Banners.Num() && (Banners[At].bShown || Banners[At].Kind >= Kind))
		{
			++At;
		}
	}
	FYJJBanner& Banner = Banners.InsertDefaulted_GetRef(At);
	Banner.Text = Text;
	Banner.Kind = Kind;
	Banner.Sound = Sound;
	// 줄이 길면 맨 뒤(가장 덜 급한 것)부터 버린다
	Banners.SetNum(FMath::Min(Banners.Num(), FMath::Max(FMath::RoundToInt(UI().BannerMax), 1)));
}

bool AYJJWaveHUD::CanShowBanner() const
{
	return Banners.Num() > 0 && !Battle()->bCardPending && (TalkNow.Talk == INDEX_NONE || Banners[0].Kind == EYJJNotice::Instant);
}

void AYJJWaveHUD::Shake()
{
	ShakeLeft = UI().ShakeTime;
}

void AYJJWaveHUD::WarnGoldShort(int32 Gold, int32 Cost)
{
	if (Gold >= Cost || (GoldShortAt >= 0.f && AnimClock - GoldShortAt < UI().GoldShortGap))
	{
		return;
	}
	GoldShortAt = AnimClock;
	AddBanner(YJJLoc::Format(TEXT("UI.GoldShort"), { FormatCount(Cost - Gold) }), EYJJNotice::Instant, SoundDenied);
}

void AYJJWaveHUD::UpdateBanners(float Dt)
{
	const FYJJUILayout& L = UI();
	ShakeLeft = FMath::Max(ShakeLeft - Dt, 0.f);
	const FYJJBattle* Current = Battle();
	// 한 장씩: 맨 앞만 시간이 가고 나머지는 기다린다. 너무 오래 밀린 소식은 버린다 (국자 뜨기 동안은 모두 멈춤)
	const bool bShow = CanShowBanner();
	for (int32 Index = Banners.Num() - 1; Index >= 0 && !Current->bCardPending; --Index)
	{
		FYJJBanner& Banner = Banners[Index];
		if (Index == 0 && bShow)
		{
			if (!Banner.bShown)
			{
				Banner.bShown = true;
				FYJJAudio::Play(this, Banner.Sound);
			}
			Banner.Age += Dt;
		}
		else
		{
			Banner.Wait += Dt;
		}
		if (Banner.Age >= L.BannerTime || (Banner.Kind != EYJJNotice::Urgent && Banner.Wait >= L.BannerWaitMax))
		{
			Banners.RemoveAt(Index);
		}
	}

	const FYJJHordeView& Units = View();
	// 아군 수가 처음으로 500·1000·2000… 을 넘을 때
	const int32 Allies = Units.Num(EYJJTeam::Player);
	if (NextMilestone > 0.f && Allies >= NextMilestone)
	{
		AddBanner(YJJLoc::Format(TEXT("UI.Milestone"), { FormatCount(NextMilestone) }), EYJJNotice::Minor);
		NextMilestone *= FMath::Max(L.MilestoneFactor, 1.f + KINDA_SMALL_NUMBER);
	}
	// 연속 처치가 50·100·200·300·500·1000… 을 넘는 순간에만 학살
	if (NextMassacre > 0 && ComboCount >= NextMassacre)
	{
		AddBanner(YJJLoc::Format(TEXT("UI.Massacre"), { FormatCount(NextMassacre) }), EYJJNotice::Minor);
		while (ComboCount >= NextMassacre)
		{
			NextMassacre = NextMassacreStep(NextMassacre);
		}
	}
	// 끓어 넘치는 순간 (Fever)
	const bool bFever = Current->FeverLeft > 0.f;
	if (bFever && !bFeverSeen)
	{
		AddBanner(YJJLoc::Get(TEXT("UI.Fever")));
	}
	bFeverSeen = bFever;
	// 보스가 사라지면 (쓰러뜨림)
	if (Units.Boss != INDEX_NONE)
	{
		bBossSeen = true;
	}
	else if (bBossSeen)
	{
		bBossSeen = false;
		if (!Current->bGameOver || Current->bVictory)
		{
			AddBanner(YJJLoc::Get(TEXT("UI.BossDown")), EYJJNotice::Urgent);
		}
	}
}

void AYJJWaveHUD::DrawBanners()
{
	const TGuardValue<bool> Style(bShopStyle, true);
	if (!CanShowBanner() || !Banners[0].bShown)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJBanner& Banner = Banners[0];
	// 대사 상자와 겹치면 (금화 부족처럼 바로 뜨는 알림) 상자 아래로
	float Top = L.BannerY;
	const float HalfH = L.ShopNoticeH * Half;
	if (TalkBottom > TalkTop && TalkTop < Top + HalfH && TalkBottom > Top - HalfH)
	{
		Top = TalkBottom + L.BannerTalkGap + HalfH;
	}
	const float T = Banner.Age / FMath::Max(L.BannerTime, KINDA_SMALL_NUMBER);
	// 도장을 찍듯 처음엔 크게 나왔다가 끝에 사라진다
	const float Pop = 1.f + FMath::Max(0.f, 1.f - T * L.BannerPopSpeed) * L.BannerPop;
	const float Alpha = FMath::Clamp((1.f - T) * L.BannerFadeSharpness, 0.f, 1.f);
	DrawNotice(Banner.Text, WorldCenterVirtualX(), Top, Pop, Alpha);
}
