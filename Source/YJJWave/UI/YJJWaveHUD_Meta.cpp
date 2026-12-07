// 월드맵 병영 창 · 양념 도감 (판과 판 사이에 고르는 것)
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Meta/YJJMeta.h"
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
	DrawBookFrame();
	BookView = FMath::Clamp(BookView, 0, Defs.Num() - 1);
	const FYJJBuildingDef& Def = Defs[BookView];
	const bool bOpen = YJJMeta::IsBuildingOpen(Progress, BookView);
	const float Top = L.BookPad * 2.f + L.BookCloseSize;
	const float Bottom = VirtualHeight - L.BookPad;
	const float Pad = L.BookPad;

	// 왼쪽 목록: 잠긴 병영은 어둡게
	const float ListX = L.BookPad;
	DrawPanel(ListX, Top, L.BookListW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	DrawLabelCentered(YJJLoc::Get(TEXT("Book.BarracksTitle")), ListX + L.BookListW * Half, Top + Pad, L.BigText, YJJUI::Highlight);
	const float GridTop = Top + Pad * 2.f + L.BigText;
	int32 Cols = 1;
	float Tile = L.BookTileSize;
	FitBookTiles(Defs.Num(), Bottom - Pad - GridTop, Cols, Tile);
	const float GridW = Cols * Tile + (Cols - 1) * L.BookTileGap;
	for (int32 Index = 0; Index < Defs.Num(); ++Index)
	{
		const float X = ListX + (L.BookListW - GridW) * Half + (Index % Cols) * (Tile + L.BookTileGap);
		const float Y = GridTop + (Index / Cols) * (Tile + L.BookTileGap);
		DrawBookTile(Index, X, Y, Defs[Index].IconCol, Index == BookView, Loadout.Contains(Index), Tile);
		if (!YJJMeta::IsBuildingOpen(Progress, Index))
		{
			DrawBox(X, Y, Tile, Tile, YJJUI::Shade);
		}
	}

	// 가운데: 그 병영 병사 (병사 없는 건물은 그림) + 출전 칸
	const float InfoX = VirtualW - L.BookPad - L.BookInfoW;
	const float CenterX = (ListX + L.BookListW + InfoX) * Half;
	if (Def.HasUnit())
	{
		DrawUnitSprite(Def.Unit, CenterX, Top + L.BookHeroSize * L.FootAnchor, L.BookHeroSize, false);
	}
	else
	{
		const float Big = L.BookHeroSize * Half;
		DrawIcon(Def.IconCol, CenterX - Big * Half, Top + Pad, Big);
	}
	const float SlotY = Bottom - L.BookSlotSize - Pad;
	DrawLabelCentered(YJJLoc::Format(TEXT("Book.Loadout"), { Loadout.Num(), Slots }), CenterX, SlotY - L.MidText, L.MidText, YJJUI::Highlight);
	const float SlotsLeft = CenterX - (Slots * L.BookSlotSize + (Slots - 1) * L.BookTileGap) * Half;
	for (int32 Slot = 0; Slot < Slots; ++Slot)
	{
		const float X = SlotsLeft + Slot * (L.BookSlotSize + L.BookTileGap);
		const bool bFilled = Loadout.IsValidIndex(Slot);
		DrawPanel(X, SlotY, L.BookSlotSize, L.BookSlotSize, bFilled && Loadout[Slot] == BookView ? YJJUI::Highlight : YJJUI::PanelTint, FMath::RoundToInt(L.UiCard));
		if (bFilled)
		{
			DrawIcon(Defs[Loadout[Slot]].IconCol, X + L.PanelPad, SlotY + L.PanelPad, L.BookSlotSize - L.PanelPad * 2.f);
			DrawLabel(FString::FromInt(Slot + 1), X + L.PanelPad * Half, SlotY + L.PanelPad * Half, L.SmallText, YJJUI::Paper);
			AddButton(EButton::BookPick, Loadout[Slot], X, SlotY, L.BookSlotSize, L.BookSlotSize);
		}
	}

	// 오른쪽 설명
	DrawPanel(InfoX, Top, L.BookInfoW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	float RowY = Top + Pad;
	DrawLabel(YJJLoc::Get(Def.NameKey), InfoX + Pad, RowY, L.TitleText, bOpen ? YJJUI::Highlight : YJJUI::Muted, 0.f, L.BookInfoW - Pad * 2.f);
	RowY += L.TitleText + L.BookTitleGap;
	const float TextW = L.BookInfoW - Pad * 2.f;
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
		DrawLabelCentered(YJJLoc::Get(TEXT("Book.BarracksLocked")), InfoX + L.BookInfoW * Half, ButtonY + L.ResultButtonH * Half, L.MidText, YJJUI::Muted, TextW);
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
	DrawBookFrame();
	BookView = FMath::Clamp(BookView, 0, Recipes.Num() - 1);
	const FYJJRecipeDef& Recipe = Recipes[BookView];
	const bool bKnown = Progress.Recipes.Contains(Recipe.Id);
	const int32 Serving = Progress.Recipes.Contains(Progress.Dish) ? YJJData::RecipeIndex(Progress.Dish) : INDEX_NONE;
	const float Top = L.BookPad * 2.f + L.BookCloseSize;
	const float Bottom = VirtualHeight - L.BookPad;
	const float Pad = L.BookPad;
	const TConstArrayView<FYJJPerkDef> Cards = YJJData::Cards();

	// 왼쪽 목록: 찾은 요리는 첫 양념 그림, 못 찾은 요리는 어두운 냄비
	const float ListX = L.BookPad;
	DrawPanel(ListX, Top, L.BookListW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	DrawLabelCentered(YJJLoc::Get(TEXT("Book.DexTitle")), ListX + L.BookListW * Half, Top + Pad, L.BigText, YJJUI::Highlight);
	const float GridTop = Top + Pad * 2.f + L.BigText;
	int32 Cols = 1;
	float Tile = L.BookTileSize;
	FitBookTiles(Recipes.Num(), Bottom - Pad - GridTop, Cols, Tile);
	const float GridW = Cols * Tile + (Cols - 1) * L.BookTileGap;
	for (int32 Index = 0; Index < Recipes.Num(); ++Index)
	{
		const float X = ListX + (L.BookListW - GridW) * Half + (Index % Cols) * (Tile + L.BookTileGap);
		const float Y = GridTop + (Index / Cols) * (Tile + L.BookTileGap);
		const bool bFound = Progress.Recipes.Contains(Recipes[Index].Id);
		DrawBookTile(Index, X, Y, bFound ? Cards[Recipes[Index].CardA].Icon : FMath::RoundToInt(L.UiPot), Index == BookView, Index == Serving, Tile);
		if (!bFound)
		{
			DrawBox(X, Y, Tile, Tile, YJJUI::Shade);
		}
	}

	// 가운데: 냄비 위에 두 양념 (찾은 요리만), 아래에 대표 요리 칸
	const float InfoX = VirtualW - L.BookPad - L.BookInfoW;
	const float CenterX = (ListX + L.BookListW + InfoX) * Half;
	const float Big = L.BookHeroSize * Half;
	DrawIcon(FMath::RoundToInt(L.UiPot), CenterX - Big * Half, Top + Pad + L.BookSlotSize, Big, bKnown ? FLinearColor::White : YJJUI::Muted);
	if (bKnown)
	{
		const float Icon = L.BookSlotSize;
		DrawIcon(Cards[Recipe.CardA].Icon, CenterX - Icon - L.BookTileGap, Top + Pad, Icon);
		DrawLabelCentered(TEXT("+"), CenterX, Top + Pad + Icon * Half, L.TitleText, YJJUI::Highlight);
		DrawIcon(Cards[Recipe.CardB].Icon, CenterX + L.BookTileGap, Top + Pad, Icon);
	}
	const float SlotY = Bottom - L.BookSlotSize - Pad;
	DrawLabelCentered(YJJLoc::Get(TEXT("Book.Serving")), CenterX, SlotY - L.MidText, L.MidText, YJJUI::Highlight);
	DrawPanel(CenterX - L.BookSlotSize * Half, SlotY, L.BookSlotSize, L.BookSlotSize, Serving != INDEX_NONE ? YJJUI::Highlight : YJJUI::PanelTint, FMath::RoundToInt(L.UiCard));
	if (Serving != INDEX_NONE)
	{
		DrawIcon(Cards[Recipes[Serving].CardA].Icon, CenterX - L.BookSlotSize * Half + L.PanelPad, SlotY + L.PanelPad, L.BookSlotSize - L.PanelPad * 2.f);
	}

	// 오른쪽 설명
	DrawPanel(InfoX, Top, L.BookInfoW, Bottom - Top, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));
	const float TextW = L.BookInfoW - Pad * 2.f;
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
