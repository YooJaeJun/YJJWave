// 월드맵 병영 창 · 양념 도감 · 랭킹 (판과 판 사이)
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Meta/YJJMeta.h"
#include "Meta/YJJRanking.h"
#include "UI/YJJUIStyle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWaveGameMode.h"

void AYJJWaveHUD::DrawBarracksBook()
{
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const TConstArrayView<FYJJBuildingDef> Defs = YJJData::Buildings();
	if (!Mode || Defs.Num() == 0)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJProgress& Progress = Mode->GetProgress();
	const TArray<int32> Loadout = YJJMeta::LoadoutIndices(Progress);
	const int32 Slots = FMath::Max(FMath::RoundToInt(YJJData::Tune().LoadoutSlots), 1);
	DrawBookFrame(Slots);
	BookView = FMath::Clamp(BookView, 0, Defs.Num() - 1);
	const FYJJBuildingDef& Def = Defs[BookView];
	const bool bOpen = YJJMeta::IsBuildingOpen(Progress, BookView);
	const float Top = Book.Top;
	const float Bottom = Book.Bottom;
	const float Pad = L.BookPad;

	// 병사가 있으면 병사, 없으면 건물 그림 (전투와 같은 비율 크기)
	const auto SpriteFor = [this](int32 Building)
	{
		return [this, Building](float X, float Foot, const FLinearColor& Tint)
		{
			const FYJJBuildingDef& Shown = YJJData::Building(Building);
			if (Shown.HasUnit())
			{
				DrawBoxUnit(Shown.Unit, X, Foot, Tint);
			}
			else
			{
				DrawBoxBuilding(Building, X, Foot, Tint);
			}
		};
	};

	// 왼쪽: 출전 병영 줄 (포켓몬 파티처럼 세로로, 위에서부터 짓기 키 1~4)
	const float ListX = Book.ListX;
	DrawPanel(ListX, Top, Book.ListW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	DrawLabelCentered(YJJLoc::Format(TEXT("Book.Loadout"), { Loadout.Num(), Slots }), ListX + Book.ListW * Half, Top + Pad, L.BigText, YJJUI::Highlight, Book.ListW - Pad * Twice);
	const float RowW = Book.ListW - Pad * Twice;
	const float RowsTop = Top + Pad * Twice + L.BigText;
	const float RowH = FMath::Min(L.PartyRowH, (Bottom - Pad - RowsTop + L.BookTileGap) / Slots - L.BookTileGap);
	for (int32 Slot = 0; Slot < Slots; ++Slot)
	{
		const float Y = RowsTop + Slot * (RowH + L.BookTileGap);
		if (Loadout.IsValidIndex(Slot))
		{
			DrawPartyRow(Loadout[Slot], ListX + Pad, Y, RowW, RowH, YJJLoc::Get(Defs[Loadout[Slot]].NameKey), BuildingSummary(Loadout[Slot]), Loadout[Slot] == BookView, SpriteFor(Loadout[Slot]));
			DrawLabel(FString::FromInt(Slot + 1), ListX + Pad + L.PanelPad * Half, Y + L.PanelPad * Half, L.SmallText, YJJUI::Paper);
		}
		else
		{
			DrawPanel(ListX + Pad, Y, RowW, RowH, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanelDark));
		}
	}

	// 가운데: 병영 상자. 잠긴 것은 그림자, 출전 중은 표시
	const float InfoX = Book.InfoX;
	const float CenterLeft = Book.CenterX - Book.CenterW * Half;
	DrawPanel(CenterLeft, Top, Book.CenterW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	DrawLabelCentered(YJJLoc::Get(TEXT("Book.BarracksTitle")), Book.CenterX, Top + Pad, L.BigText, YJJUI::Highlight, Book.CenterW - Pad * Twice);
	const float GridTop = Top + Pad * Twice + L.BigText;
	int32 Cols = 1;
	float Cell = L.BoxCell;
	FitBoxGrid(Defs.Num(), L.BoxCell, Bottom - Pad - GridTop, Cols, Cell);
	const float GridLeft = Book.CenterX - (Cols * Cell + (Cols - 1) * L.BoxGap) * Half;
	for (int32 Index = 0; Index < Defs.Num(); ++Index)
	{
		DrawBoxCell(Index, GridLeft + (Index % Cols) * (Cell + L.BoxGap), GridTop + (Index / Cols) * (Cell + L.BoxGap), Cell, Index == BookView, Loadout.Contains(Index), !YJJMeta::IsBuildingOpen(Progress, Index), SpriteFor(Index));
	}

	// 오른쪽 설명
	DrawPanel(InfoX, Top, Book.InfoW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	float RowY = Top + Pad;
	DrawLabel(YJJLoc::Get(Def.NameKey), InfoX + Pad, RowY, L.TitleText, bOpen ? YJJUI::Highlight : YJJUI::Muted, 0.f, Book.InfoW - Pad * Twice);
	RowY += L.TitleText + L.BookTitleGap;
	const float TextW = Book.InfoW - Pad * Twice;
	for (const FString& Line : WrapText(YJJLoc::Get(Def.DescKey), L.SmallText, TextW))
	{
		DrawLabel(Line, InfoX + Pad, RowY, L.SmallText, YJJUI::Paper);
		RowY += L.TipLineH;
	}
	RowY += Pad * Half;
	DrawLabel(YJJLoc::Format(TEXT("Book.BuildingCost"), { FormatCount(Def.Cost), FString::Printf(TEXT("%.1f"), Def.SpawnInterval) }), InfoX + Pad, RowY, L.SmallText, YJJUI::Gold, 0.f, TextW);
	RowY += L.TipLineH;
	if (Def.HasUnit())
	{
		const FYJJUnitDef& Unit = YJJData::Unit(Def.Unit);
		DrawLabel(YJJLoc::Format(TEXT("UI.PlotSpawn"), { Def.SpawnCount, FString::Printf(TEXT("%.1f"), Def.SpawnInterval) }), InfoX + Pad, RowY, L.SmallText, YJJUI::Muted, 0.f, TextW);
		RowY += L.TipLineH;
		DrawLabel(YJJLoc::Get(Unit.NameKey) + FString::Printf(TEXT(" · %s %d · %s %d"), *YJJLoc::Get(TEXT("Book.HP")), FMath::RoundToInt(Unit.HP), *YJJLoc::Get(TEXT("Book.Atk")), FMath::RoundToInt(Unit.Damage)),
			InfoX + Pad, RowY, L.SmallText, YJJUI::Paper, 0.f, TextW);
		RowY += L.TipLineH;
	}
	else if (Def.Throws())
	{
		DrawLabel(YJJLoc::Format(TEXT("UI.PlotThrow"), { FMath::RoundToInt(Def.ThrowDamage), Def.ThrowCap, FString::Printf(TEXT("%.1f"), Def.SpawnInterval) }), InfoX + Pad, RowY, L.SmallText, YJJUI::Muted, 0.f, TextW);
		RowY += L.TipLineH;
	}
	else if (Def.Yield != EYJJYield::None)
	{
		DrawLabel(YJJLoc::Format(Def.Yield == EYJJYield::Gold ? TEXT("UI.PlotYieldGold") : TEXT("UI.PlotYieldBones"), { FMath::RoundToInt(Def.YieldAmount), FString::Printf(TEXT("%.1f"), Def.SpawnInterval) }),
			InfoX + Pad, RowY, L.SmallText, YJJUI::Muted, 0.f, TextW);
		RowY += L.TipLineH;
	}
	// 이 병영이 좋아하는 이웃 (Synergies.csv)
	RowY += Pad * Half;
	for (const FYJJSynergy& Synergy : YJJData::Synergies())
	{
		if (Synergy.Building != BookView)
		{
			continue;
		}
		const FString Amount = YJJData::IsFlatStat(Synergy.Stat) ? FString::Printf(TEXT("%+d"), FMath::RoundToInt(Synergy.Value)) : FString::Printf(TEXT("%+d%%"), FMath::RoundToInt(Synergy.Value * YJJMeta::Percent));
		const FString Stat = YJJLoc::Format(*(FString(TEXT("Stat.")) + YJJData::StatKey(Synergy.Stat)), { Amount, FString() });
		DrawLabel(YJJLoc::Get(Defs[Synergy.Neighbor].NameKey) + TEXT(" → ") + YJJLoc::Format(TEXT("UI.Synergy"), { Stat }), InfoX + Pad, RowY, L.SmallText, YJJUI::Highlight, 0.f, TextW);
		RowY += L.TipLineH;
	}
	// 출전 · 빼기 (잠겼으면 글자만)
	const float ButtonY = Bottom - Pad - L.ResultButtonH;
	if (!bOpen)
	{
		DrawLabelCentered(YJJLoc::Get(TEXT("Book.BarracksLocked")), InfoX + Book.InfoW * Half, ButtonY + L.ResultButtonH * Half, L.MidText, YJJUI::Muted, TextW);
		return;
	}
	const bool bIn = Loadout.Contains(BookView);
	DrawMenuButton(EButton::BookEquip, 0, InfoX + Pad, ButtonY, TextW, L.ResultButtonH, YJJLoc::Get(bIn ? TEXT("Book.Leave") : TEXT("Book.Join")), !bIn);
}

void AYJJWaveHUD::DrawDexBook()
{
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const TConstArrayView<FYJJRecipeDef> Recipes = YJJData::Recipes();
	if (!Mode || Recipes.Num() == 0)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJProgress& Progress = Mode->GetProgress();
	DrawBookFrame(DexCenterSlots);
	BookView = FMath::Clamp(BookView, 0, Recipes.Num() - 1);
	const FYJJRecipeDef& Recipe = Recipes[BookView];
	const bool bKnown = Progress.Recipes.Contains(Recipe.Id);
	const int32 Serving = Progress.Recipes.Contains(Progress.Dish) ? YJJData::RecipeIndex(Progress.Dish) : INDEX_NONE;
	const float Top = Book.Top;
	const float Bottom = Book.Bottom;
	const float Pad = L.BookPad;
	const TConstArrayView<FYJJPerkDef> Cards = YJJData::Cards();

	// 왼쪽 목록: 찾은 요리는 첫 양념 그림, 못 찾은 요리는 어두운 냄비
	const float ListX = Book.ListX;
	DrawPanel(ListX, Top, Book.ListW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	DrawLabelCentered(YJJLoc::Get(TEXT("Book.DexTitle")), ListX + Book.ListW * Half, Top + Pad, L.BigText, YJJUI::Highlight, Book.ListW - Pad * Twice);
	const float GridTop = Top + Pad * Twice + L.BigText;
	int32 Cols = 1;
	float Tile = L.BookTileSize;
	FitBookTiles(Recipes.Num(), Bottom - Pad - GridTop, Cols, Tile);
	const float GridW = Cols * Tile + (Cols - 1) * L.BookTileGap;
	for (int32 Index = 0; Index < Recipes.Num(); ++Index)
	{
		const float X = ListX + (Book.ListW - GridW) * Half + (Index % Cols) * (Tile + L.BookTileGap);
		const float Y = GridTop + (Index / Cols) * (Tile + L.BookTileGap);
		const bool bFound = Progress.Recipes.Contains(Recipes[Index].Id);
		DrawBookTile(Index, X, Y, bFound ? Cards[Recipes[Index].CardA].Icon : FMath::RoundToInt(L.UiPot), Index == BookView, Index == Serving, Tile);
		if (!bFound)
		{
			DrawBox(X, Y, Tile, Tile, YJJUI::Shade);
		}
	}

	// 가운데: 냄비 위에 두 양념 (찾은 요리만), 아래에 대표 요리 칸
	const float InfoX = Book.InfoX;
	const float CenterX = Book.CenterX;
	const float Big = Book.HeroSize * Half;
	DrawIcon(FMath::RoundToInt(L.UiPot), CenterX - Big * Half, Top + Pad + Book.SlotSize, Big, bKnown ? FLinearColor::White : YJJUI::Muted);
	if (bKnown)
	{
		const float Icon = Book.SlotSize;
		DrawIcon(Cards[Recipe.CardA].Icon, CenterX - Icon - L.BookTileGap, Top + Pad, Icon);
		DrawLabelCentered(AddGlyph, CenterX, Top + Pad + Icon * Half, L.TitleText, YJJUI::Highlight);
		DrawIcon(Cards[Recipe.CardB].Icon, CenterX + L.BookTileGap, Top + Pad, Icon);
	}
	const float SlotY = Bottom - Book.SlotSize - Pad;
	DrawLabelCentered(YJJLoc::Get(TEXT("Book.Serving")), CenterX, SlotY - L.MidText, L.MidText, YJJUI::Highlight);
	DrawPanel(CenterX - Book.SlotSize * Half, SlotY, Book.SlotSize, Book.SlotSize, Serving != INDEX_NONE ? YJJUI::Highlight : YJJUI::PanelTint, FMath::RoundToInt(L.UiCard));
	if (Serving != INDEX_NONE)
	{
		DrawIcon(Cards[Recipes[Serving].CardA].Icon, CenterX - Book.SlotSize * Half + L.PanelPad, SlotY + L.PanelPad, Book.SlotSize - L.PanelPad * Twice);
	}

	// 오른쪽 설명
	DrawPanel(InfoX, Top, Book.InfoW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	const float TextW = Book.InfoW - Pad * Twice;
	float RowY = Top + Pad;
	DrawLabel(bKnown ? YJJLoc::Get(Recipe.NameKey) : YJJLoc::Get(TEXT("Book.DexUnknown")), InfoX + Pad, RowY, L.TitleText, bKnown ? YJJUI::Highlight : YJJUI::Muted, 0.f, TextW);
	RowY += L.TitleText + L.BookTitleGap;
	if (bKnown)
	{
		DrawLabel(YJJLoc::Get(Recipe.DescKey), InfoX + Pad, RowY, L.MidText, YJJUI::Good, 0.f, TextW);
		RowY += L.MidText + Pad * Half;
		DrawLabel(YJJLoc::Get(Cards[Recipe.CardA].NameKey) + TEXT(" + ") + YJJLoc::Get(Cards[Recipe.CardB].NameKey), InfoX + Pad, RowY, L.SmallText, YJJUI::Paper, 0.f, TextW);
		RowY += L.TipLineH + Pad * Half;
	}
	for (const FString& Line : WrapText(YJJLoc::Get(TEXT("Book.DexHint")), L.SmallText, TextW))
	{
		DrawLabel(Line, InfoX + Pad, RowY, L.SmallText, YJJUI::Muted);
		RowY += L.TipLineH;
	}
	if (!bKnown)
	{
		return;
	}
	const bool bServing = BookView == Serving;
	DrawMenuButton(EButton::BookEquip, 0, InfoX + Pad, Bottom - Pad - L.ResultButtonH, TextW, L.ResultButtonH, YJJLoc::Get(bServing ? TEXT("Book.Serving") : TEXT("Book.Serve")), !bServing);
}

void AYJJWaveHUD::DrawRankingBook()
{
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const TConstArrayView<FYJJStageDef> Stages = YJJData::Stages();
	if (!Mode || Stages.Num() == 0)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	DrawBookFrame(DexCenterSlots);
	// 처음 열면 가장 앞선 열린 스테이지부터
	if (BookView == INDEX_NONE)
	{
		BookView = FMath::Max(Mode->GetProgress().Cleared - 1, 0);
	}
	BookView = FMath::Clamp(BookView, 0, Stages.Num() - 1);
	const float Top = Book.Top;
	const float Bottom = Book.Bottom;
	const float Pad = L.BookPad;

	// 왼쪽: 스테이지 목록 (열린 곳만 누를 수 있다)
	const float ListX = Book.ListX;
	DrawPanel(ListX, Top, Book.ListW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	DrawLabelCentered(YJJLoc::Get(TEXT("Map.Ranking")), ListX + Book.ListW * Half, Top + Pad, L.BigText, YJJUI::Highlight, Book.ListW - Pad * Twice);
	const float ListTop = Top + Pad * Twice + L.BigText;
	const float RowGap = L.BookTileGap;
	const float StageRowH = FMath::Min(L.RankStageRowH, (Bottom - Pad - ListTop + RowGap) / Stages.Num() - RowGap);
	const FYJJButton* Hover = ButtonAt(ToVirtual(MouseScreen()));
	for (int32 Stage = 0; Stage < Stages.Num(); ++Stage)
	{
		const float X = ListX + Pad;
		const float Y = ListTop + Stage * (StageRowH + RowGap);
		const float W = Book.ListW - Pad * Twice;
		const bool bOpen = Mode->IsStageOpen(Stage);
		const bool bHover = bOpen && Hover && Hover->Kind == static_cast<int32>(EButton::BookPick) && Hover->Index == Stage;
		const FLinearColor Tint = Stage == BookView ? YJJUI::Highlight : (bHover ? FMath::Lerp(YJJUI::PanelTint, YJJUI::Highlight, Half) : YJJUI::PanelTint);
		DrawPanel(X, Y, W, StageRowH, Tint, FMath::RoundToInt(L.UiCard));
		DrawLabelCentered(YJJLoc::Get(Stages[Stage].NameKey), X + W * Half, Y + StageRowH * Half, L.MidText, bOpen ? YJJUI::Paper : YJJUI::Muted, W - L.PanelPad * Twice);
		if (bOpen)
		{
			AddButton(EButton::BookPick, Stage, X, Y, W, StageRowH);
		}
	}

	// 오른쪽: 고른 스테이지의 상위 기록
	const float BoardX = ListX + Book.ListW + Pad;
	const float BoardW = VirtualW - Pad - BoardX;
	DrawPanel(BoardX, Top, BoardW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	const float InnerX = BoardX + Pad;
	const float InnerW = BoardW - Pad * Twice;
	float RowY = Top + Pad;
	DrawLabel(YJJLoc::Format(TEXT("Rank.BoardTitle"), { YJJLoc::Get(Stages[BookView].NameKey) }), InnerX, RowY, L.TitleText, YJJUI::Highlight, 0.f, InnerW);
	RowY += L.TitleText + Pad * Half;
	DrawLabel(YJJLoc::Format(TEXT("Rank.Hint"), { FMath::RoundToInt(YJJData::Tune().RankHeatScale * YJJMeta::Percent) }), InnerX, RowY, L.SmallText, YJJUI::Muted, 0.f, InnerW);
	RowY += L.TipLineH + Pad * Half;

	// 칸 머리
	float ColX[RankColumnCount];
	float ColW[RankColumnCount];
	float Cursor = InnerX;
	for (int32 Col = 0; Col < RankColumnCount; ++Col)
	{
		ColX[Col] = Cursor;
		ColW[Col] = InnerW * RankColumns[Col];
		Cursor += ColW[Col];
	}
	for (int32 Col = 0; Col < RankColumnCount; ++Col)
	{
		DrawLabelCentered(YJJLoc::Get(RankHeadKeys[Col]), ColX[Col] + ColW[Col] * Half, RowY + L.SmallText * Half, L.SmallText, YJJUI::Muted, ColW[Col]);
	}
	RowY += L.SmallText + Pad * Half;

	const TArray<FYJJRankEntry> Entries = YJJRanking::Service().Top(BookView);
	if (Entries.Num() == 0)
	{
		DrawLabelCentered(YJJLoc::Get(TEXT("Rank.Empty")), InnerX + InnerW * Half, (RowY + Bottom) * Half, L.MidText, YJJUI::Muted, InnerW);
		return;
	}
	const int32 Size = FMath::Max(1, FMath::RoundToInt(YJJData::Tune().RankSize));
	const float RowH = FMath::Min(L.RankRowH, (Bottom - Pad - RowY) / Size);
	const float Icon = FMath::Min(RowH - L.PanelPad, ColW[RankColStars] / FMath::Max(L.ResultStarCount, 1.f));
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const FYJJRankEntry& Entry = Entries[Index];
		const float Mid = RowY + RowH * Half;
		if (Index % Alternate == 0)
		{
			DrawBox(InnerX, RowY, InnerW, RowH, YJJUI::WithAlpha(YJJUI::Ink, L.ResultStarEmptyAlpha));
		}
		const FLinearColor Text = Index == 0 ? YJJUI::Highlight : YJJUI::Paper;
		DrawLabelCentered(FString::FromInt(Index + 1), ColX[RankColPlace] + ColW[RankColPlace] * Half, Mid, L.MidText, Text, ColW[RankColPlace]);
		DrawLabelCentered(FormatCount(static_cast<double>(Entry.Score)), ColX[RankColScore] + ColW[RankColScore] * Half, Mid, L.MidText, Text, ColW[RankColScore]);
		DrawLabelCentered(FormatCount(Entry.Kills), ColX[RankColKills] + ColW[RankColKills] * Half, Mid, L.SmallText, YJJUI::Paper, ColW[RankColKills]);
		if (Entry.bVictory)
		{
			const int32 MaxStars = FMath::RoundToInt(L.ResultStarCount);
			const float StarsLeft = ColX[RankColStars] + (ColW[RankColStars] - MaxStars * Icon) * Half;
			for (int32 Star = 0; Star < MaxStars; ++Star)
			{
				DrawIcon(FMath::RoundToInt(L.UiStar), StarsLeft + Star * Icon, Mid - Icon * Half, Icon, Star < Entry.Stars ? YJJUI::PerkTaken : YJJUI::WithAlpha(YJJUI::Ink, L.ResultStarEmptyAlpha));
			}
		}
		else
		{
			DrawLabelCentered(YJJLoc::Get(TEXT("Rank.Lost")), ColX[RankColStars] + ColW[RankColStars] * Half, Mid, L.SmallText, YJJUI::Bad, ColW[RankColStars]);
		}
		DrawLabelCentered(FString::FromInt(Entry.Heat), ColX[RankColHeat] + ColW[RankColHeat] * Half, Mid, L.SmallText, Entry.Heat > 0 ? YJJUI::Highlight : YJJUI::Paper, ColW[RankColHeat]);
		if (YJJData::Heroes().Num() > 0)
		{
			const float Face = FMath::Min(RowH - L.PanelPad, ColW[RankColHero]);
			DrawIcon(YJJData::Heroes()[YJJData::HeroIndex(Entry.Hero)].Portrait, ColX[RankColHero] + (ColW[RankColHero] - Face) * Half, Mid - Face * Half, Face);
		}
		DrawLabelCentered(YJJLoc::Format(TEXT("UI.Timer"), { Entry.Seconds / SecondsPerMinute, FString::Printf(TEXT("%02d"), Entry.Seconds % SecondsPerMinute) }), ColX[RankColTime] + ColW[RankColTime] * Half, Mid, L.SmallText, YJJUI::Paper, ColW[RankColTime]);
		// 저장은 UTC, 보여 줄 때는 이 PC 시각으로
		const FDateTime When = FDateTime(Entry.When) + (FDateTime::Now() - FDateTime::UtcNow());
		DrawLabelCentered(YJJLoc::Format(TEXT("Rank.Date"), { FString::Printf(TEXT("%02d"), When.GetMonth()), FString::Printf(TEXT("%02d"), When.GetDay()) }), ColX[RankColDate] + ColW[RankColDate] * Half, Mid, L.SmallText, YJJUI::Muted, ColW[RankColDate]);
		RowY += RowH;
	}
}
