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
	// 병영 창: 왼쪽 출전 식권 (위에서부터 짓기 키 1~4) · 가운데 병영 칸 (잠긴 것은 그림자) · 오른쪽 차림표
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const TConstArrayView<FYJJBuildingDef> Defs = YJJData::Buildings();
	if (!Mode || Defs.Num() == 0)
	{
		return;
	}
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJUILayout& L = UI();
	const FYJJProgress& Progress = Mode->GetProgress();
	const TArray<int32> Loadout = YJJMeta::LoadoutIndices(Progress);
	const int32 Slots = FMath::Max(FMath::RoundToInt(YJJData::Tune().LoadoutSlots), 1);
	BookView = FMath::Clamp(BookView, 0, Defs.Num() - 1);
	DrawBookFrame(YJJLoc::Get(TEXT("Shop.LoadoutHead")), YJJLoc::Format(TEXT("Shop.OutOf"), { Loadout.Num(), Slots }));
	const auto Picture = [this](int32 Building)
	{
		return [this, Building](float X, float Foot, float RoomW, float RoomH, const FLinearColor& Tint) { DrawFitBuilding(Building, X, Foot, RoomW, RoomH, Tint); };
	};
	for (int32 Slot = 0; Slot < Slots; ++Slot)
	{
		const FString Number = FString::FromInt(Slot + 1);
		if (Loadout.IsValidIndex(Slot))
		{
			const FYJJBuildingDef& Def = Defs[Loadout[Slot]];
			DrawPartyTicket(Slot, Slots, Loadout[Slot], Number, YJJLoc::Get(Def.NameKey), YJJLoc::Get(TEXT("Shop.Gold")), FormatCount(Def.Cost), Picture(Loadout[Slot]));
		}
		else
		{
			DrawPartyTicket(Slot, Slots, INDEX_NONE, Number, FString(), FString(), FString(), [](float, float, float, float, const FLinearColor&) {});
		}
	}
	int32 Open = 0;
	for (int32 Index = 0; Index < Defs.Num(); ++Index)
	{
		Open += YJJMeta::IsBuildingOpen(Progress, Index) ? 1 : 0;
	}
	DrawBoxGrid(YJJLoc::Get(TEXT("Book.BarracksTitle")), YJJLoc::Format(TEXT("Shop.OutOf"), { Open, Defs.Num() }), Defs.Num(), [&](int32 Index, float X, float Y, float Cell)
	{
		DrawBoxCell(Index, X, Y, Cell, YJJLoc::Get(Defs[Index].NameKey), Loadout.Contains(Index) ? YJJLoc::Get(TEXT("Book.EquippedNow")) : FString(), Index == BookView, !YJJMeta::IsBuildingOpen(Progress, Index), Picture(Index));
	});

	// 차림표: 이름 · 그림 · 설명 · 값들 · 이웃 효과 · 출전 단추
	const FYJJBuildingDef& Def = Defs[BookView];
	const bool bOpen = YJJMeta::IsBuildingOpen(Progress, BookView);
	const float X0 = Book.TextX;
	const float X1 = Book.TextRight;
	DrawInfoHead(YJJLoc::Get(Def.NameKey), bOpen ? YJJUI::ShopInk : YJJUI::ShopDim);
	DrawFitBuilding(BookView, (X0 + X1) * Half, L.WinArtY + L.WinArtH, X1 - X0, L.WinArtH, bOpen ? FLinearColor::White : YJJUI::WithAlpha(YJJUI::ShopInk, L.WinShadow));
	float Y = DrawInfoText(YJJLoc::Get(Def.DescKey), L.WinDescY, L.ShopNoteText, YJJUI::ShopDim) + L.WinSectionGap;
	const auto Row = [&](const TCHAR* Key, const FString& Value)
	{
		DrawLeader(YJJLoc::Get(Key), Value, X0, X1, Y, L.WinRow, YJJUI::ShopInk);
		Y += L.WinRowStep;
	};
	Row(TEXT("Shop.BuildCost"), YJJLoc::Format(TEXT("Shop.Coins"), { FormatCount(Def.Cost) }));
	if (Def.HasUnit())
	{
		const FYJJUnitDef& Unit = YJJData::Unit(Def.Unit);
		Row(TEXT("Shop.Every"), YJJLoc::Format(TEXT("Shop.EveryValue"), { FString::Printf(TEXT("%.1f"), Def.SpawnInterval), Def.SpawnCount }));
		Row(TEXT("Book.HP"), FormatCount(Unit.HP));
		Row(TEXT("Book.Atk"), FormatCount(Unit.Damage));
	}
	else
	{
		Y = DrawInfoText(BuildingSummary(BookView), Y - L.WinRow * Half, L.WinSmallRow, YJJUI::ShopInk) + L.WinRow * Half;
	}
	// 이 병영이 좋아하는 이웃 (Synergies.csv)
	bool bHead = false;
	for (const FYJJSynergy& Synergy : YJJData::Synergies())
	{
		if (Synergy.Building != BookView || Y + L.WinSmallStep > L.ShopEquipY)
		{
			continue;
		}
		if (!bHead)
		{
			bHead = true;
			DrawBox(X0, Y - L.WinRowStep * Quarter, X1 - X0, Twice, YJJUI::ShopInk);
			Y += L.WinSectionGap;
			DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.Neighbor")), X0, Y, L.WinSection, YJJUI::ShopRed, 0.f, X1 - X0);
			Y += L.WinRowStep;
		}
		const FString Amount = YJJData::IsFlatStat(Synergy.Stat) ? FString::Printf(TEXT("%+d"), FMath::RoundToInt(Synergy.Value)) : FString::Printf(TEXT("%+d%%"), FMath::RoundToInt(Synergy.Value * YJJMeta::Percent));
		const FString Stat = YJJLoc::Format(*(FString(TEXT("Stat.")) + YJJData::StatKey(Synergy.Stat)), { Amount, FString() }).TrimStartAndEnd();
		DrawLeader(YJJLoc::Format(TEXT("Shop.NextTo"), { YJJLoc::Get(Defs[Synergy.Neighbor].NameKey) }), Stat, X0, X1, Y, L.WinSmallRow, YJJUI::ShopInk);
		Y += L.WinSmallStep;
	}
	const bool bIn = Loadout.Contains(BookView);
	DrawInfoSlab(EButton::BookEquip, YJJLoc::Get(!bOpen ? TEXT("Book.BarracksLocked") : bIn ? TEXT("Book.Leave") : TEXT("Book.Join")), bOpen, !bIn, !bOpen);
}

void AYJJWaveHUD::DrawDexBook()
{
	// 요리 도감: 왼쪽 대표 요리와 전사자 기록 · 가운데 요리 칸 (못 찾은 것은 그림자) · 오른쪽 차림표
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const TConstArrayView<FYJJRecipeDef> Recipes = YJJData::Recipes();
	if (!Mode || Recipes.Num() == 0)
	{
		return;
	}
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJUILayout& L = UI();
	const FYJJProgress& Progress = Mode->GetProgress();
	const TConstArrayView<FYJJPerkDef> Cards = YJJData::Cards();
	BookView = FMath::Clamp(BookView, 0, Recipes.Num() - 1);
	const FYJJRecipeDef& Recipe = Recipes[BookView];
	const bool bKnown = Progress.Recipes.Contains(Recipe.Id);
	const int32 Serving = Progress.Recipes.Contains(Progress.Dish) ? YJJData::RecipeIndex(Progress.Dish) : INDEX_NONE;
	DrawBookFrame(YJJLoc::Get(TEXT("Book.Serving")), FString());
	// 요리 그림: 찾은 요리는 첫 양념, 못 찾은 요리는 냄비
	const auto Picture = [this, &L, &Progress, Recipes, Cards](int32 Index)
	{
		const int32 Icon = Progress.Recipes.Contains(Recipes[Index].Id) ? Cards[Recipes[Index].CardA].Icon : FMath::RoundToInt(L.UiPot);
		return [this, Icon](float X, float Foot, float RoomW, float RoomH, const FLinearColor& Tint) { DrawFitIcon(Icon, X, Foot, RoomW, RoomH, Tint); };
	};
	if (Serving != INDEX_NONE)
	{
		DrawPartyTicket(0, 1, Serving, FString(), YJJLoc::Get(Recipes[Serving].NameKey), YJJLoc::Get(Recipes[Serving].DescKey), FString(), Picture(Serving));
	}
	else
	{
		DrawPartyTicket(0, 1, INDEX_NONE, FString(), FString(), YJJLoc::Get(TEXT("Book.DexNoDish")), FString(), [](float, float, float, float, const FLinearColor&) {});
	}
	const float RecordX = L.WinPadX * Book.Fit;
	const float RecordW = Book.ListW - RecordX * Twice;
	DrawLabelLeftMiddle(YJJLoc::Format(TEXT("Book.Fallen"), { FormatCount(static_cast<double>(Progress.Fallen)) }), RecordX, L.WinRecordY, L.ShopNoteText, YJJUI::ShopInk, 0.f, RecordW);
	DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Book.Remember")), RecordX, L.WinRecordY + L.WinRecordStep, L.WinRowNote, YJJUI::ShopDim, 0.f, RecordW);
	DrawLabelLeftMiddle(YJJLoc::Format(TEXT("Book.Aces"), { FormatCount(static_cast<double>(Progress.Aces)) }), RecordX, L.WinRecordY + L.WinRecordStep * Twice, L.ShopNoteText, YJJUI::ShopInk, 0.f, RecordW);

	int32 Found = 0;
	for (const FYJJRecipeDef& Each : Recipes)
	{
		Found += Progress.Recipes.Contains(Each.Id) ? 1 : 0;
	}
	DrawBoxGrid(YJJLoc::Get(TEXT("Shop.DexHead")), YJJLoc::Format(TEXT("Shop.OutOf"), { Found, Recipes.Num() }), Recipes.Num(), [&](int32 Index, float X, float Y, float Cell)
	{
		const bool bFound = Progress.Recipes.Contains(Recipes[Index].Id);
		DrawBoxCell(Index, X, Y, Cell, YJJLoc::Get(bFound ? *Recipes[Index].NameKey : TEXT("Book.DexUnknown")), Index == Serving ? YJJLoc::Get(TEXT("Book.Serving")) : FString(), Index == BookView, !bFound, Picture(Index));
	});

	// 차림표: 이름 · 효과 · 들어가는 양념 둘 · 찾는 법 · 대표 요리로
	const float X0 = Book.TextX;
	DrawInfoHead(YJJLoc::Get(bKnown ? *Recipe.NameKey : TEXT("Book.DexUnknown")), bKnown ? YJJUI::ShopInk : YJJUI::ShopDim);
	float Y = L.WinArtY + L.WinSectionGap;
	if (bKnown)
	{
		Y = DrawInfoText(YJJLoc::Get(Recipe.DescKey), Y, L.WinRow, YJJUI::ShopInk) + L.WinSectionGap;
		DrawBox(X0, Y, Book.TextRight - X0, Twice, YJJUI::ShopInk);
		Y += L.WinSectionGap + L.WinSection * Half;
		DrawLabelLeftMiddle(YJJLoc::Get(TEXT("Shop.Ingredients")), X0, Y, L.WinSection, YJJUI::ShopRed, 0.f, Book.TextRight - X0);
		Y += L.WinSection * Half + L.WinSectionGap;
		const float Icon = L.WinArtH * Half;
		for (const int32 CardIndex : { Recipe.CardA, Recipe.CardB })
		{
			DrawIcon(Cards[CardIndex].Icon, X0, Y, Icon);
			DrawLabelLeftMiddle(YJJLoc::Get(Cards[CardIndex].NameKey), X0 + Icon + L.ShopPad, Y + Icon * Half, L.WinRow, YJJUI::ShopInk, 0.f, Book.TextRight - X0 - Icon - L.ShopPad);
			Y += Icon + L.ShopPad;
		}
		Y += L.WinSectionGap;
	}
	DrawInfoText(YJJLoc::Get(TEXT("Book.DexHint")), Y, L.ShopNoteText, YJJUI::ShopDim);
	const bool bServing = BookView == Serving;
	DrawInfoSlab(EButton::BookEquip, YJJLoc::Get(!bKnown ? TEXT("Book.Locked") : bServing ? TEXT("Book.Serving") : TEXT("Book.Serve")), bKnown && !bServing, bKnown && !bServing, !bKnown);
}

void AYJJWaveHUD::DrawRankingBook()
{
	// 랭킹 창: 왼쪽 스테이지 식권 (열린 곳만) · 오른쪽 그 스테이지 장부
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const TConstArrayView<FYJJStageDef> Stages = YJJData::Stages();
	if (!Mode || Stages.Num() == 0)
	{
		return;
	}
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJUILayout& L = UI();
	// 처음 열면 가장 앞선 열린 스테이지부터
	if (BookView == INDEX_NONE)
	{
		BookView = FMath::Max(Mode->GetProgress().Cleared - 1, 0);
	}
	BookView = FMath::Clamp(BookView, 0, Stages.Num() - 1);
	DrawBookFrame(YJJLoc::Get(TEXT("Map.Ranking")), FString(), false);
	for (int32 Stage = 0; Stage < Stages.Num(); ++Stage)
	{
		const bool bOpen = Mode->IsStageOpen(Stage);
		const int32 Region = Stages[Stage].Region;
		const int32 Heat = YJJMeta::StageHeat(Mode->GetProgress(), Stage);
		DrawPartyTicket(Stage, Stages.Num(), bOpen ? Stage : INDEX_NONE, FString::FromInt(Stage + 1), YJJLoc::Get(Stages[Stage].NameKey), !bOpen ? YJJLoc::Get(TEXT("Book.Locked")) : Heat > 0 ? YJJLoc::Format(TEXT("Shop.ResHeat"), { Heat }) : FString(), FString(),
			[this, Region](float X, float Foot, float RoomW, float RoomH, const FLinearColor& Tint)
			{
				const float Size = FMath::Min(RoomW, RoomH);
				DrawPiece(SpotTexture, YJJUI::SpotCell(Region), X - Size * Half, Foot - (RoomH + Size) * Half, Size, Size, Tint);
			});
	}

	const float X0 = Book.ListW + L.WinGridX * Book.Fit;
	const float X1 = Book.TextRight;
	const float W = X1 - X0;
	const FString Hint = YJJLoc::Format(TEXT("Rank.Hint"), { FMath::RoundToInt(YJJData::Tune().RankHeatScale * YJJMeta::Percent) });
	DrawLabelLeftMiddle(YJJLoc::Format(TEXT("Rank.BoardTitle"), { YJJLoc::Get(Stages[BookView].NameKey) }), X0, L.WinHeadY, L.WinTitle, YJJUI::ShopInk, 0.f, W * Half);
	DrawLabelLeftMiddle(Hint, X1, L.WinHeadY + (L.WinTitle - L.WinRowNote) * Quarter, L.WinRowNote, YJJUI::ShopDim, 1.f, W * Half - L.ShopPad);

	// 장부 머리줄
	float ColMid[RankColumnCount];
	float ColW[RankColumnCount];
	float Cursor = X0;
	for (int32 Col = 0; Col < RankColumnCount; ++Col)
	{
		ColW[Col] = W * RankColumns[Col];
		ColMid[Col] = Cursor + ColW[Col] * Half;
		Cursor += ColW[Col];
	}
	DrawBox(X0, L.RankTopY, W, L.RankHeadH, YJJUI::ShopInk);
	for (int32 Col = 0; Col < RankColumnCount; ++Col)
	{
		DrawLabelCentered(YJJLoc::Get(RankHeadKeys[Col]), ColMid[Col], L.RankTopY + L.RankHeadH * Half, L.RankSmall, YJJUI::ShopPaper, ColW[Col] - L.ShopPad * Half);
	}
	float RowY = L.RankTopY + L.RankHeadH;
	const TArray<FYJJRankEntry> Entries = YJJRanking::Service().Top(BookView);
	const float Bottom = L.ShopBackY - L.ShopBackH;
	if (Entries.Num() == 0)
	{
		DrawLabelCentered(YJJLoc::Get(TEXT("Rank.Empty")), (X0 + X1) * Half, (RowY + Bottom) * Half, L.WinSection, YJJUI::ShopDim, W);
		return;
	}
	const float RowH = FMath::Min((Bottom - RowY) / FMath::Max(FMath::RoundToInt(YJJData::Tune().RankSize), 1), L.RankRowH);
	const float DotR = FMath::Min(L.SpotDotR, ColW[RankColStars] / (L.ResultStarCount * Triple));
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const FYJJRankEntry& Entry = Entries[Index];
		const float Mid = RowY + RowH * Half;
		const FLinearColor Lead = Index == 0 ? YJJUI::ShopRed : YJJUI::ShopInk;
		const auto Cell = [&](ERankColumn Col, const FString& Text, float Size, const FLinearColor& Color) { DrawLabelCentered(Text, ColMid[Col], Mid, Size, Color, ColW[Col] - L.ShopPad * Half); };
		Cell(RankColPlace, FString::FromInt(Index + 1), L.RankText, Lead);
		Cell(RankColScore, FormatCount(static_cast<double>(Entry.Score)), L.RankText, Lead);
		Cell(RankColKills, FormatCount(Entry.Kills), L.RankSmall, YJJUI::ShopInk);
		if (Entry.bVictory)
		{
			const int32 MaxStars = FMath::RoundToInt(L.ResultStarCount);
			for (int32 Star = 0; Star < MaxStars; ++Star)
			{
				DrawRimDisc(ColMid[RankColStars] + (Star - (MaxStars - 1) * Half) * DotR * (Twice + Half), Mid, DotR, L.SpotDotLine, YJJUI::ShopRed, Star < Entry.Stars ? YJJUI::ShopRed : YJJUI::ShopPaper);
			}
		}
		else
		{
			Cell(RankColStars, YJJLoc::Get(TEXT("Rank.Lost")), L.RankSmall, YJJUI::ShopDim);
		}
		Cell(RankColHeat, FString::FromInt(Entry.Heat), L.RankSmall, Entry.Heat > 0 ? YJJUI::ShopRed : YJJUI::ShopDim);
		if (YJJData::Heroes().Num() > 0)
		{
			const FBox2f Face = YJJUI::PosterTicketCell(YJJData::HeroIndex(Entry.Hero));
			const float FaceW = FMath::Min(ColW[RankColHero] - L.ShopPad * Half, (RowH - L.ShopPad * Half) * Face.GetSize().X / Face.GetSize().Y);
			const float FaceH = FaceW * Face.GetSize().Y / Face.GetSize().X;
			DrawPiece(PosterTexture, Face, ColMid[RankColHero] - FaceW * Half, Mid - FaceH * Half, FaceW, FaceH, FLinearColor::White);
		}
		Cell(RankColTime, YJJLoc::Format(TEXT("UI.Timer"), { Entry.Seconds / SecondsPerMinute, FString::Printf(TEXT("%02d"), Entry.Seconds % SecondsPerMinute) }), L.RankSmall, YJJUI::ShopInk);
		// 저장은 UTC, 보여 줄 때는 이 PC 시각으로
		const FDateTime When = FDateTime(Entry.When) + (FDateTime::Now() - FDateTime::UtcNow());
		Cell(RankColDate, YJJLoc::Format(TEXT("Rank.Date"), { FString::Printf(TEXT("%02d"), When.GetMonth()), FString::Printf(TEXT("%02d"), When.GetDay()) }), L.RankSmall, YJJUI::ShopDim);
		RowY += RowH;
		DrawBox(X0, RowY - 1.f, W, Twice, YJJUI::ShopSpent);
	}
}
