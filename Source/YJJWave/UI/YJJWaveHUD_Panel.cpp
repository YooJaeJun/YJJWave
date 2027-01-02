// 좌측 패널: 모든 UI가 여기 있다. 전장은 패널 오른쪽 전부를 쓴다
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Sim/YJJBattle.h"
#include "UI/YJJUIStyle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWaveGameMode.h"

float AYJJWaveHUD::DrawMetaLines(float X, float Y, float W)
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	TArray<TPair<FString, FLinearColor>> Lines;
	if (Current->Heat > 0)
	{
		Lines.Emplace(YJJLoc::Format(TEXT("UI.Heat"), { Current->Heat }), YJJUI::ShopPink);
	}
	if (YJJData::Modifiers().IsValidIndex(Current->Modifier))
	{
		const FYJJModifierDef& Mod = YJJData::Modifiers()[Current->Modifier];
		Lines.Emplace(YJJLoc::Format(TEXT("UI.TodayEnemy"), { YJJLoc::Get(Mod.NameKey) + ListSeparator + YJJLoc::Get(Mod.DescKey) }), YJJUI::ShopHot);
	}
	if (YJJData::Recipes().IsValidIndex(Current->Dish))
	{
		const FYJJRecipeDef& Dish = YJJData::Recipes()[Current->Dish];
		Lines.Emplace(YJJLoc::Format(TEXT("UI.DishServed"), { YJJLoc::Get(Dish.NameKey) + ListSeparator + YJJLoc::Get(Dish.DescKey) }), YJJUI::ShopPaper2);
	}
	if (Lines.Num() == 0)
	{
		return Y;
	}
	const float Pad = L.PanelPad;
	const float H = Lines.Num() * (L.SmallText + L.HeatLineGap) - L.HeatLineGap + Pad * Twice;
	DrawPanel(X, Y, W, H, YJJUI::PanelTint);
	float RowY = Y + Pad;
	for (const TPair<FString, FLinearColor>& Line : Lines)
	{
		DrawLabel(Line.Key, X + Pad, RowY, L.SmallText, Line.Value, 0.f, W - Pad * Twice);
		RowY += L.SmallText + L.HeatLineGap;
	}
	return Y + H + L.SectionGap;
}

int32 AYJJWaveHUD::LoadoutBuilding(int32 Slot) const
{
	const FYJJBattle* Current = Battle();
	return Current && Current->Loadout.IsValidIndex(Slot) ? Current->Loadout[Slot] : INDEX_NONE;
}

void AYJJWaveHUD::DrawSidePanel()
{
	// 주방 벽: 빨간 간판 → 돈·성벽 → 식권 걸이 → 스킬 → 솥
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const float Pad = L.ShopPad;
	const float PanelW = L.SidePanelW;
	const float X = Pad;
	const float W = PanelW - Pad * Twice;
	DrawShade(0.f, 0.f, PanelW, VirtualHeight, 1.f);
	DrawPiece(ShopTexture, YJJUI::ShopSteelCell, 0.f, 0.f, PanelW, VirtualHeight, FLinearColor::White);
	DrawBox(PanelW - L.ShopEdgeW, 0.f, L.ShopEdgeW, VirtualHeight, YJJUI::ShopEdge);

	// ---- 간판: 스테이지 이름 / 웨이브 a/b, 판 시간 ----
	{
		DrawBox(0.f, 0.f, PanelW, L.ShopHeadH, YJJUI::ShopRed);
		DrawBox(0.f, L.ShopHeadH, PanelW, L.ShopHeadLine, YJJUI::ShopInk);
		const float TextX = X + Pad * Half;
		const float TextW = W - Pad;
		DrawLabelLeftMiddle(YJJLoc::Get(Current->StageDef().NameKey), TextX, L.ShopHeadNameY, L.ShopHeadName, YJJUI::ShopPaper, 0.f, TextW);
		DrawLabelLeftMiddle(YJJLoc::Format(TEXT("UI.Level"), { Current->Level, Current->NumWaves() }), TextX, L.ShopHeadSubY, L.ShopHeadSub, YJJUI::ShopPink, 0.f);
		const int32 Seconds = FMath::FloorToInt(Current->Time);
		DrawLabelLeftMiddle(YJJLoc::Format(TEXT("UI.Timer"), { Seconds / SecondsPerMinute, FString::Printf(TEXT("%02d"), Seconds % SecondsPerMinute) }), TextX + TextW, L.ShopHeadSubY, L.ShopHeadSub, YJJUI::ShopPink, 1.f);
		// 오늘의 적·대표 요리·곰탕 단계는 간판에 마우스를 올리면 오른쪽에
		const FVector2f Mouse = ToVirtual(MouseScreen());
		bHeaderHover = Mouse.X >= 0.f && Mouse.X <= PanelW && Mouse.Y >= 0.f && Mouse.Y <= L.ShopHeadH;
		HeaderY = Pad;
	}

	// ---- 금화 · 영혼 ----
	{
		const float Icon = L.ShopMoneyIcon;
		const float CenterY = L.ShopMoneyY + L.ShopMoneyH * Half;
		DrawBox(X, L.ShopMoneyY, W, L.ShopMoneyH, YJJUI::ShopInk);
		const float Room = W * Half - Pad * Twice - Icon - L.IconGap;
		DrawIcon(FMath::RoundToInt(L.UiCoin), X + Pad, CenterY - Icon * Half, Icon);
		DrawLabelLeftMiddle(FormatCount(Current->Gold), X + Pad + Icon + L.IconGap, CenterY, L.ShopMoneyText, YJJUI::ShopPaper, 0.f, Room);
		DrawIcon(FMath::RoundToInt(L.UiSoul), X + W * Half + Pad, CenterY - Icon * Half, Icon);
		DrawLabelLeftMiddle(FormatCount(Current->Souls), X + W * Half + Pad + Icon + L.IconGap, CenterY, L.ShopMoneyText, YJJUI::ShopPaper, 0.f, Room);
	}

	// ---- 성 두 채 체력 (둘 다 0이 되면 패배) ----
	{
		const float CenterY = L.ShopWallY + L.ShopWallH * Half;
		const float LabelW = L.WallLabelW;
		DrawLabelLeftMiddle(YJJLoc::Get(TEXT("UI.Wall")), X, CenterY, L.ShopTicketNote, YJJUI::ShopPaper2, 0.f, LabelW - L.IconGap);
		const float Line = L.ShopFrame;
		const float BarW = (W - LabelW - L.IconGap * (YJJCastle::Count - 1)) / YJJCastle::Count;
		for (int32 Castle = 0; Castle < YJJCastle::Count; ++Castle)
		{
			const float HP = Current->CastleHP[Castle];
			const float BarX = X + LabelW + Castle * (BarW + L.IconGap);
			DrawBox(BarX, L.ShopWallY, BarW, L.ShopWallH, YJJUI::ShopInk);
			DrawThinBar(BarX + Line, L.ShopWallY + Line, BarW - Line * Twice, L.ShopWallH - Line * Twice, HP / FMath::Max(Current->CastleMaxHP(), KINDA_SMALL_NUMBER), YJJUI::ShopPaper, YJJUI::ShopRed);
			DrawLabelCentered(FormatCount(FMath::CeilToFloat(HP)), BarX + BarW * Half, CenterY, L.ShopWallText, YJJUI::ShopInk, BarW - Line * Twice);
		}
	}

	// ---- 식권 (2열, 월드맵에서 고른 출전 병영만). 봉은 식권 위에 걸치게 나중에 ----
	{
		const TArray<int32>& Slots = Current->Loadout;
		const float TicketW = (W - L.ShopTicketGap) * Half;
		const int32 Rows = FMath::Max(FMath::DivideAndRoundUp(Slots.Num(), SideCardColumns), 1);
		// 스킬 칸 위까지를 줄 수로 나눈다. 줄이 늘면 식권이 낮아진다
		const float Pitch = (L.ShopSkillY - L.ShopRailY) / Rows;
		const float TicketH = FMath::Min(Pitch - L.ShopTicketHang - L.ShopTicketGap, L.ShopTicketH);
		for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
		{
			const float Y = L.ShopRailY + (Slot / SideCardColumns) * Pitch + L.ShopTicketHang;
			DrawTicket(Slot, Slots[Slot], X + (Slot % SideCardColumns) * (TicketW + L.ShopTicketGap), Y, TicketW, TicketH);
			if (Slots[Slot] == BuyPopupFor)
			{
				BuyPopupY = Y + TicketH;
			}
		}
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			DrawRail(X * Half, L.ShopRailY + Row * Pitch, PanelW - Pad);
		}
	}

	// ---- 냄비 + 넣은 양념 ---- (던져 올린 뚜껑이 스킬 칸 글자를 가리지 않게 먼저 그린다)
	DrawPotPanel(X, W);
	DrawSeasonings(X, L.ShopPotY + L.ShopSeasonY, W);

	// ---- 스킬 F1·F2·F3 ----
	{
		const int32 NumSpells = static_cast<int32>(EYJJSpell::Count);
		const float TileW = (W - L.ShopSkillGap * (NumSpells - 1)) / NumSpells;
		for (int32 Index = 0; Index < NumSpells; ++Index)
		{
			DrawSkillTile(Index, X + Index * (TileW + L.ShopSkillGap), L.ShopSkillY, TileW, L.ShopSkillH);
		}
	}

	DrawBuyPopup(X, W);
	DrawSpeedButton();
	DrawScoreboard();
	if (bHeaderHover)
	{
		DrawMetaLines(PanelW + Pad, HeaderY, W);
	}
}

void AYJJWaveHUD::DrawSpeedButton()
{
	// 화면 오른쪽 위에 매달린 꼬리표 둘: 배속 (누르면 바뀜) · 옵션
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const FYJJUILayout& L = UI();
	const float W = L.ShopTagW;
	const float H = L.ShopTagH;
	const float OptionsX = VirtualW - L.ShopTagRight - W;
	const float SpeedX = OptionsX - L.ShopTagGap - W;
	const bool bPaused = Mode && Mode->IsPaused();
	// 2배속이면 빨간 꼬리표로 켜져 있음을 알린다 (누르면 1배속 ↔ 2배속)
	const bool bFast = Mode && !bPaused && Mode->SpeedToggle() > 1.f;
	const FString Speed = bPaused ? YJJLoc::Get(TEXT("UI.Paused")) : YJJLoc::Format(TEXT("UI.Speed"), { Mode ? FMath::RoundToInt(Mode->SpeedToggle()) : 1 });
	for (const bool bOptions : { true, false })
	{
		const float X = bOptions ? OptionsX : SpeedX;
		const EButton Kind = bOptions ? EButton::OpenOptions : EButton::Speed;
		const bool bOn = bOptions ? bOptionsOpen : bFast;
		AddButton(Kind, 0, X, 0.f, W, H);
		DrawShade(X, 0.f, W, H, 1.f);
		DrawBox(X, 0.f, W, H, bOn ? YJJUI::ShopRed : YJJUI::ShopPaper);
		DrawLabelCentered(bOptions ? YJJLoc::Get(TEXT("Shop.Options")) : Speed, X + W * Half, H * Half, L.ShopTagText, bOn ? YJJUI::ShopPaper : YJJUI::ShopInk, W - L.ShopPad);
		if (HoverButton(Kind))
		{
			DrawBox(X, H - L.ShopHoverW, W, L.ShopHoverW, bOn ? YJJUI::ShopInk : YJJUI::ShopRed);
		}
	}
}

void AYJJWaveHUD::DrawBuyPopup(float X, float W)
{
	// 병영 카드를 누르면 그 카드 바로 아래에 x3 · x5 · x10 + 금화 (다른 카드를 누르면 사라진다)
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	if (!YJJData::Buildings().IsValidIndex(BuyPopupFor))
	{
		return;
	}
	const float Pad = L.PanelPad;
	const int32 NumButtons = UE_ARRAY_COUNT(BuyCountKeys);
	const float H = L.BuyH;
	const float Y = BuyPopupY + L.BuyPopupGap;
	DrawPanel(X - Pad * Half, Y - Pad * Half, W + Pad, H + Pad, YJJUI::PanelTint);
	const float ButtonW = (W - L.CardGap * (NumButtons - 1)) / NumButtons;
	for (int32 Index = 0; Index < NumButtons; ++Index)
	{
		const int32 Count = FMath::RoundToInt(BuyCountOf(Index));
		const int32 Cost = Current->BuyCost(BuyPopupFor, Count);
		const bool bCan = Current->CanBuy(BuyPopupFor, Count);
		const float BX = X + Index * (ButtonW + L.CardGap);
		DrawSlip(BX, Y, ButtonW, H, bCan ? YJJUI::ShopPaper : YJJUI::ShopSpent);
		const float RowH = H * Half;
		DrawLabelCentered(YJJLoc::Format(TEXT("UI.BuyCount"), { Count }), BX + ButtonW * Half, Y + RowH * L.BuyTopRow, L.MidText, YJJUI::ShopInk, ButtonW - Pad);
		const float CostCY = Y + H - RowH * L.BuyBottomRow;
		DrawIcon(FMath::RoundToInt(L.UiCoin), BX + Pad, CostCY - L.SmallText * Half, L.SmallText);
		DrawLabelLeftMiddle(FormatCount(Cost), BX + ButtonW - Pad, CostCY, L.SmallText, bCan ? YJJUI::ShopInk : YJJUI::ShopRed, 1.f, FMath::Max(ButtonW - Pad * Twice - L.SmallText - L.IconGap, 1.f));
		AddButton(EButton::Buy, Count, BX, Y, ButtonW, H);
	}
}

void AYJJWaveHUD::DrawPlotRing()
{
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJBattle* Current = Battle();
	if (!Current->Plots.IsValidIndex(RingPlot) || Current->Plots[RingPlot].Building == INDEX_NONE || Current->bGameOver)
	{
		RingPlot = INDEX_NONE;
		return;
	}
	const FYJJUILayout& L = UI();
	const float Pad = L.PanelPad;
	// 막사 위쪽 둘레에 두 버튼: 왼쪽 업그레이드, 오른쪽 판매 (각도는 위에서 RingAngle 만큼 벌림)
	const FVector2f Center = WorldToVirtual(Current->Plots[RingPlot].Pos) - FVector2f(0.f, L.RingLift);
	const float Angle = FMath::DegreesToRadians(L.RingAngle);
	const int32 UpgradeCost = Current->UpgradeCost(RingPlot);
	const bool bMax = UpgradeCost <= 0;
	const bool bCanUpgrade = Current->CanUpgrade(RingPlot);
	const int32 Refund = Current->SellValue(RingPlot);
	for (const bool bSell : { false, true })
	{
		const float Side = bSell ? 1.f : -1.f;
		const FVector2f Mid = Center + FVector2f(Side * FMath::Sin(Angle), -FMath::Cos(Angle)) * L.RingRadius;
		const float BX = Mid.X - L.RingButtonW * Half;
		const float BY = Mid.Y - L.RingButtonH * Half;
		const bool bOn = bSell || bCanUpgrade;
		DrawSlip(BX, BY, L.RingButtonW, L.RingButtonH, bOn ? YJJUI::ShopPaper : YJJUI::ShopSpent);
		const float RowH = L.RingButtonH * Half;
		const FString Title = YJJLoc::Get(bSell ? TEXT("Ring.Sell") : (bMax ? TEXT("Ring.Max") : TEXT("Ring.Upgrade")));
		DrawLabelCentered(Title, Mid.X, BY + RowH * L.BuyTopRow, L.SmallText, YJJUI::ShopInk, L.RingButtonW - Pad);
		if (bSell || !bMax)
		{
			// 업그레이드는 내는 돈, 판매는 받는 돈 (+)
			const float CostCY = BY + L.RingButtonH - RowH * L.BuyBottomRow;
			const FString Amount = bSell ? YJJLoc::Format(TEXT("Ring.Refund"), { Refund }) : FormatCount(UpgradeCost);
			DrawIcon(FMath::RoundToInt(L.UiCoin), BX + Pad * Half, CostCY - L.SmallText * Half, L.SmallText);
			DrawLabelLeftMiddle(Amount, BX + L.RingButtonW - Pad * Half, CostCY, L.SmallText, bOn ? YJJUI::ShopInk : YJJUI::ShopRed, 1.f, FMath::Max(L.RingButtonW - Pad * Twice - L.SmallText, 1.f));
		}
		if (bOn && !(bMax && !bSell))
		{
			AddButton(bSell ? EButton::PlotSell : EButton::PlotUpgrade, RingPlot, BX, BY, L.RingButtonW, L.RingButtonH);
		}
	}
}

float AYJJWaveHUD::BuyCountOf(int32 Index) const
{
	const FYJJUILayout& L = UI();
	return Index == 0 ? L.BuyCountA : Index == 1 ? L.BuyCountB : L.BuyCountC;
}
