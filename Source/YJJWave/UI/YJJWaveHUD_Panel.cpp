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
		Lines.Emplace(YJJLoc::Format(TEXT("UI.Heat"), { Current->Heat }), YJJUI::Highlight);
	}
	if (YJJData::Modifiers().IsValidIndex(Current->Modifier))
	{
		const FYJJModifierDef& Mod = YJJData::Modifiers()[Current->Modifier];
		Lines.Emplace(YJJLoc::Format(TEXT("UI.TodayEnemy"), { YJJLoc::Get(Mod.NameKey) + ListSeparator + YJJLoc::Get(Mod.DescKey) }), YJJUI::Bad);
	}
	if (YJJData::Recipes().IsValidIndex(Current->Dish))
	{
		const FYJJRecipeDef& Dish = YJJData::Recipes()[Current->Dish];
		Lines.Emplace(YJJLoc::Format(TEXT("UI.DishServed"), { YJJLoc::Get(Dish.NameKey) + ListSeparator + YJJLoc::Get(Dish.DescKey) }), YJJUI::Good);
	}
	if (Lines.Num() == 0)
	{
		return Y;
	}
	const float Pad = L.PanelPad;
	const float H = Lines.Num() * (L.SmallText + L.HeatLineGap) - L.HeatLineGap + Pad * Twice;
	DrawPanel(X, Y, W, H, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanelDark));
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
	const FYJJBattle* Current = Battle();
	const FYJJHordeView& Units = View();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const FYJJUILayout& L = UI();
	const float Pad = L.PanelPad;
	const float X = Pad;
	const float W = L.SidePanelW - Pad * Twice;
	const int32 DarkCell = FMath::RoundToInt(L.UiPanelDark);
	float Y = Pad;

	DrawPanel(0.f, 0.f, L.SidePanelW, VirtualHeight, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanel));

	// ---- 물결 레벨 + 남은 시간 ----
	{
		const float H = L.HeaderH;
		DrawPanel(X, Y, W, H, YJJUI::PanelTint, DarkCell);
		// 스테이지 이름 / 웨이브 a/b, 남은 시간
		DrawLabel(YJJLoc::Get(Current->StageDef().NameKey), X + Pad, Y + Pad, L.SmallText, YJJUI::Muted);
		const float WaveY = Y + Pad + L.SmallText;
		// 다음 웨이브는 화면 위 버튼과 게이지. 오른쪽은 판 시간
		DrawLabel(YJJLoc::Format(TEXT("UI.Level"), { Current->Level, Current->NumWaves() }), X + Pad, WaveY, L.BigText, YJJUI::Paper);
		const int32 Seconds = FMath::FloorToInt(Current->Time);
		DrawLabel(YJJLoc::Format(TEXT("UI.Timer"), { Seconds / SecondsPerMinute, FString::Printf(TEXT("%02d"), Seconds % SecondsPerMinute) }), X + W - Pad, WaveY, L.BigText, YJJUI::Muted, 1.f);
		// 오늘의 적·대표 요리·곰탕 단계는 이 칸에 마우스를 올리면 오른쪽에 (왼쪽 판이 화면 아래로 넘치지 않게)
		const FVector2f Mouse = ToVirtual(MouseScreen());
		bHeaderHover = Mouse.X >= X && Mouse.X <= X + W && Mouse.Y >= Y && Mouse.Y <= Y + H;
		HeaderY = Y;
		Y += H + L.SectionGap;
	}

	// ---- 아군 VS 적 (영웅·보스 체력은 머리 위) ----
	{
		const float H = L.IconSize + Pad * Twice;
		const float Icon = L.IconSize;
		DrawPanel(X, Y, W, H, YJJUI::PanelTint, DarkCell);
		DrawIcon(FMath::RoundToInt(L.UiSword), X + Pad, Y + Pad, Icon);
		const float CountRoom = FMath::Max(W * Half - Pad - Icon - L.IconGap * Twice - L.MidText, 1.f);
		DrawLabelLeftMiddle(FormatCount(Units.Num(EYJJTeam::Player)), X + Pad + Icon + L.IconGap, Y + Pad + Icon * Half, L.BigText, YJJUI::Ally, 0.f, CountRoom);
		DrawLabelCentered(YJJLoc::Get(TEXT("UI.VS")), X + W * Half, Y + Pad + Icon * Half, L.MidText, YJJUI::Paper);
		DrawIcon(FMath::RoundToInt(L.UiSkull), X + W - Pad - Icon, Y + Pad, Icon);
		DrawLabelLeftMiddle(FormatCount(Units.Num(EYJJTeam::Enemy)), X + W - Pad - Icon - L.IconGap, Y + Pad + Icon * Half, L.BigText, YJJUI::Enemy, 1.f, CountRoom);
		Y += H + L.SectionGap;
	}

	// ---- 성벽 체력 (0이 되면 패배) + 아래 줄에 금화 · 영혼 ----
	{
		const float H = L.TextBarH + L.IconGap + L.ResRowH + Pad * Twice;
		DrawPanel(X, Y, W, H, YJJUI::PanelTint, DarkCell);
		DrawLabelLeftMiddle(YJJLoc::Get(TEXT("UI.Wall")), X + Pad, Y + Pad + L.TextBarH * Half, L.SmallText, YJJUI::Paper, 0.f, FMath::Max(L.WallLabelW - L.IconGap, 1.f));
		const float BarX = X + Pad + L.WallLabelW;
		const float BarW = X + W - Pad - BarX;
		DrawBar(BarX, Y + Pad, BarW, L.TextBarH, Current->WallHP / FMath::Max(Current->WallMaxHP, KINDA_SMALL_NUMBER), YJJUI::Ally);
		DrawBarLabel(YJJLoc::Format(TEXT("UI.WallHP"), { FormatCount(FMath::CeilToFloat(Current->WallHP)), FormatCount(Current->WallMaxHP) }), BarX, Y + Pad, BarW, L.TextBarH);
		const float Icon = L.ResRowH;
		const float RowY = Y + Pad + L.TextBarH + L.IconGap;
		const float CY = RowY + Icon * Half;
		DrawIcon(FMath::RoundToInt(L.UiCoin), X + Pad, RowY, Icon);
		const float ResRoom = FMath::Max(W * Half - Pad * Twice - Icon - L.IconGap, 1.f);
		DrawLabelLeftMiddle(FormatCount(Current->Gold), X + Pad + Icon + L.IconGap, CY, L.MidText, YJJUI::Gold, 0.f, ResRoom);
		DrawIcon(FMath::RoundToInt(L.UiSoul), X + W * Half + Pad, RowY, Icon);
		DrawLabelLeftMiddle(FormatCount(Current->Souls), X + W * Half + Pad + Icon + L.IconGap, CY, L.MidText, YJJUI::Soul, 0.f, ResRoom);
		Y += H + L.SectionGap;
	}

	// ---- 병영 카드 (2열, 월드맵에서 고른 출전 병영만) ----
	{
		const TArray<int32>& Slots = Current->Loadout;
		const float CardW = (W - L.CardGap) * Half;
		// 카드 아래 (주문·솥·양념) 자리를 남기고 화면 안에 들어오게 카드 높이를 줄인다
		const int32 CardRows = FMath::Max(FMath::DivideAndRoundUp(Slots.Num(), SideCardColumns), 1);
		const float Below = L.SpellH + L.CardGap + L.PotUiH + L.PotBoilH + L.SectionGap + L.SeasoningIcon + Pad + Pad * Half;
		const float CardH = FMath::Min(L.CardH, (VirtualHeight - Y - Below - L.SectionGap - (CardRows - 1) * L.CardGap) / CardRows);
		// 막사는 카드 안에 들어가는 가장 큰 정수 배 (보이는 그림 높이 = 칸 × CardBuildingArtH)
		const float BuildingCellDots = BuildingAtlas.Texture ? BuildingAtlas.CellUV.X * BuildingAtlas.Texture->GetSizeX() / FMath::Max(L.BuildingDot, 1.f) : 0.f;
		const float BuildingCell = BuildingCellDots * BoxDotPixels(L.PlotDrawSize, BuildingCellDots) / ViewScale;
		for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
		{
			const int32 Index = Slots[Slot];
			const FYJJBuildingDef& Def = YJJData::Building(Index);
			const float CX = X + (Slot % SideCardColumns) * (CardW + L.CardGap);
			const float CY = Y + (Slot / SideCardColumns) * (CardH + L.CardGap);
			const int32 Cost = Current->BuildCost(Index);
			DrawPanel(CX, CY, CardW, CardH, Index == SelectedBuilding ? YJJUI::Highlight : YJJUI::PanelTint, FMath::RoundToInt(L.UiCard));
			// 막사 그림과 그 앞에 서 있는 병사 (병사 없는 건물은 건물만)
			// 막사는 상자 창의 정수배로 크게 뒤에, 병사는 그 앞(조금 아래)에 상자 창 크기로
			const float FootY = CY + CardH - Pad - L.SmallText - L.CardLineGap;
			int32 BuildingScale = FMath::Max(FMath::RoundToInt(L.CardDotScale), 1);
			const float BuildingRoom = FootY - L.CardBuildingLift - CY - Pad * Half;
			while (BuildingScale > 1 && BuildingCell * BuildingScale * L.CardBuildingArtH > BuildingRoom)
			{
				--BuildingScale;
			}
			DrawBoxBuilding(Index, CX + CardW * (Def.HasUnit() ? L.CardBuildingX : Half), FootY - L.CardBuildingLift, FLinearColor::White, BuildingScale);
			if (Def.HasUnit())
			{
				DrawBoxUnit(Def.Unit, CX + CardW * L.CardUnitX, FootY, FLinearColor::White);
			}
			// 위 줄: 짓기 키 번호 (왼쪽), 금화 아이콘과 비용 (오른쪽), 그 아래 오른쪽에 지은 수. 아래 줄: 이름만 카드 폭 전체 (모자라면 줄인다)
			const float TopCY = CY + Pad + L.SmallText * Half;
			const FString KeyText = FString::FromInt(Slot + 1);
			float KeyW = 0.f;
			MakeFont(KeyText, L.SmallText, 1.f, 0.f, KeyW);
			DrawLabelLeftMiddle(KeyText, CX + Pad, TopCY, L.SmallText, YJJUI::Paper, 0.f);
			const FString CostText = Cost == 0 ? YJJLoc::Get(TEXT("UI.FreeBuild")) : FormatCount(Cost);
			float CostW = 0.f;
			MakeFont(CostText, L.SmallText, 1.f, 0.f, CostW);
			const float CoinX = CX + CardW - Pad - CostW - L.IconGap - L.SmallText;
			const int32 Owned = Current->BuildingCount(Index);
			if (Owned > 0)
			{
				DrawLabelLeftMiddle(YJJLoc::Format(TEXT("UI.Owned"), { Owned }), CX + CardW - Pad, TopCY + L.SmallText + L.CardLineGap, L.SmallText, YJJUI::Highlight, 1.f, CardW * Half - Pad);
			}
			DrawIcon(FMath::RoundToInt(L.UiCoin), CoinX, TopCY - L.SmallText * Half, L.SmallText);
			DrawLabelLeftMiddle(CostText, CX + CardW - Pad, TopCY, L.SmallText, Current->Gold >= Cost ? YJJUI::Gold : YJJUI::Bad, 1.f);
			DrawLabelCentered(YJJLoc::Get(Def.NameKey), CX + CardW * Half, CY + CardH - Pad - L.SmallText * Half, L.SmallText, YJJUI::Paper, CardW - Pad * Twice);
			AddButton(EButton::BuildCard, Index, CX, CY, CardW, CardH);
			if (Index == BuyPopupFor)
			{
				BuyPopupY = CY + CardH;
			}
		}
		const int32 Rows = FMath::DivideAndRoundUp(Slots.Num(), SideCardColumns);
		Y += Rows * (CardH + L.CardGap) - L.CardGap + L.SectionGap;

	}

	// ---- 주문 F1·F2·F3 (3칸) + 특성 T (가로 막대) ----
	{
		const int32 NumSpells = static_cast<int32>(EYJJSpell::Count);
		const float SlotW = (W - L.CardGap * (NumSpells - 1)) / NumSpells;
		const float H = L.SpellH;
		for (int32 Index = 0; Index < NumSpells; ++Index)
		{
			const EYJJSpell Spell = static_cast<EYJJSpell>(Index);
			const float SX = X + Index * (SlotW + L.CardGap);
			const bool bReady = Current->CanCast(Spell);
			const bool bArmed = AimingSpell == Index;
			const FString Key = YJJData::SpellKey(Spell);
			DrawPanel(SX, Y, SlotW, H, bArmed ? YJJUI::Highlight : YJJUI::PanelTint, FMath::RoundToInt(L.UiCard));
			DrawIcon(SpellIcon(Spell), SX + (SlotW - L.CardIcon) * Half, Y + Pad, L.CardIcon, bReady ? FLinearColor::White : YJJUI::Muted);
			DrawLabel(YJJLoc::Get(TEXT("Key.") + Key), SX + Pad, Y + Pad * Half, L.SmallText, YJJUI::Paper);
			DrawLabel(YJJLoc::Format(TEXT("Spell.Lv"), { Current->SpellLevel(Spell) }), SX + SlotW - Pad, Y + Pad * Half, L.SmallText, YJJUI::Highlight, 1.f);
			DrawLabelCentered(YJJLoc::Get(TEXT("Spell.") + Key), SX + SlotW * Half, Y + Pad + L.CardIcon + L.SmallText * Half, L.SmallText, YJJUI::Paper, SlotW - Pad);
			if (!bReady && !Current->bGameOver)
			{
				const float Fraction = Current->CooldownLeft(Spell) / FMath::Max(Current->CooldownMax(Spell), KINDA_SMALL_NUMBER);
				DrawBox(SX + Pad, Y + Pad + L.CardIcon * (1.f - Fraction), SlotW - Pad * Twice, L.CardIcon * Fraction, YJJUI::Shade);
				if (Spell != EYJJSpell::Ladle)
				{
					DrawLabelCentered(FString::FromInt(FMath::CeilToInt(Current->CooldownLeft(Spell))), SX + SlotW * Half, Y + Pad + L.CardIcon * Half, L.MidText, YJJUI::Paper);
				}
			}
			if (Spell == EYJJSpell::Ladle)
			{
				// 국자는 횟수: 그림 위에 "남은 수", 다음 하나가 차오르는 막대는 그림 아래
				DrawLabelCentered(YJJLoc::Format(TEXT("Spell.Charges"), { FMath::FloorToInt(Current->SmackCharges()), Current->SmackMax() }), SX + SlotW * Half, Y + Pad + L.CardIcon * Half, L.MidText, YJJUI::Highlight);
				const float Next = FMath::Frac(Current->SmackCharges());
				if (Current->SmackCharges() < Current->SmackMax())
				{
					DrawBar(SX + Pad, Y + Pad + L.CardIcon - L.SkillChargeBarH, SlotW - Pad * Twice, L.SkillChargeBarH, Next, YJJUI::Highlight);
				}
			}
			AddButton(EButton::Spell, Index, SX, Y, SlotW, H);
		}

		Y += H + L.CardGap;

	}

	// ---- 냄비 + 넣은 양념 ----
	Y += DrawPotPanel(X, Y, W) + L.SectionGap;
	Y += DrawSeasonings(X, Y, W) + L.SectionGap;


	DrawBuyPopup(X, W);
	DrawSpeedButton();
	if (bHeaderHover)
	{
		DrawMetaLines(L.SidePanelW + Pad, HeaderY, W);
	}
}

void AYJJWaveHUD::DrawSpeedButton()
{
	// 화면 오른쪽 위: 배속 (누르면 바뀜) · 일시정지 표시
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const FYJJUILayout& L = UI();
	const float W = L.SpeedButtonW;
	const float H = L.SpeedButtonH;
	const float X = VirtualW - L.PanelPad - W;
	const float Y = L.PanelPad;
	// 옵션 버튼은 배속 왼쪽
	const float OptionsW = L.OptionsButtonTopW;
	const float OptionsX = X - L.CardGap - OptionsW;
	DrawPanel(OptionsX, Y, OptionsW, H, bOptionsOpen ? YJJUI::Highlight : YJJUI::PanelTint, FMath::RoundToInt(L.UiCard));
	DrawLabelCentered(YJJLoc::Get(TEXT("UI.Options")), OptionsX + OptionsW * Half, Y + H * Half, L.MidText, YJJUI::Paper, OptionsW - L.PanelPad);
	AddButton(EButton::OpenOptions, 0, OptionsX, Y, OptionsW, H);
	const FString Speed = Mode && Mode->IsPaused() ? YJJLoc::Get(TEXT("UI.Paused")) : YJJLoc::Format(TEXT("UI.Speed"), { Mode ? FMath::RoundToInt(Mode->SpeedToggle()) : 1 });
	// 2배속이면 금빛으로 깜빡여 켜져 있음을 알린다 (누르면 1배속 ↔ 2배속)
	const bool bFast = Mode && !Mode->IsPaused() && Mode->SpeedToggle() > 1.f;
	const float Glow = bFast ? Half + Half * FMath::Sin(AnimClock * L.GlowSpeed) : 0.f;
	DrawPanel(X, Y, W, H, FMath::Lerp(YJJUI::PanelTint, YJJUI::Highlight, Glow), FMath::RoundToInt(L.UiCard));
	DrawLabelCentered(Speed, X + W * Half, Y + H * Half, L.MidText, YJJUI::Paper, W - L.PanelPad);
	AddButton(EButton::Speed, 0, X, Y, W, H);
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
	DrawPanel(X - Pad * Half, Y - Pad * Half, W + Pad, H + Pad, YJJUI::PanelTint, FMath::RoundToInt(L.UiPanelDark));
	const float ButtonW = (W - L.CardGap * (NumButtons - 1)) / NumButtons;
	for (int32 Index = 0; Index < NumButtons; ++Index)
	{
		const int32 Count = FMath::RoundToInt(BuyCountOf(Index));
		const int32 Cost = Current->BuyCost(BuyPopupFor, Count);
		const bool bCan = Current->CanBuy(BuyPopupFor, Count);
		const float BX = X + Index * (ButtonW + L.CardGap);
		DrawPanel(BX, Y, ButtonW, H, bCan ? YJJUI::PanelTint : YJJUI::Muted, FMath::RoundToInt(L.UiCard));
		const float RowH = H * Half;
		DrawLabelCentered(YJJLoc::Format(TEXT("UI.BuyCount"), { Count }), BX + ButtonW * Half, Y + RowH * L.BuyTopRow, L.MidText, YJJUI::Paper, ButtonW - Pad);
		const float CostCY = Y + H - RowH * L.BuyBottomRow;
		DrawIcon(FMath::RoundToInt(L.UiCoin), BX + Pad, CostCY - L.SmallText * Half, L.SmallText);
		DrawLabelLeftMiddle(FormatCount(Cost), BX + ButtonW - Pad, CostCY, L.SmallText, bCan ? YJJUI::Gold : YJJUI::Bad, 1.f, FMath::Max(ButtonW - Pad * Twice - L.SmallText - L.IconGap, 1.f));
		AddButton(EButton::Buy, Count, BX, Y, ButtonW, H);
	}
}

void AYJJWaveHUD::DrawPlotRing()
{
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
		DrawPanel(BX, BY, L.RingButtonW, L.RingButtonH, bOn ? YJJUI::PanelTint : YJJUI::Muted, FMath::RoundToInt(L.UiCard));
		const float RowH = L.RingButtonH * Half;
		const FString Title = YJJLoc::Get(bSell ? TEXT("Ring.Sell") : (bMax ? TEXT("Ring.Max") : TEXT("Ring.Upgrade")));
		DrawLabelCentered(Title, Mid.X, BY + RowH * L.BuyTopRow, L.SmallText, YJJUI::Paper, L.RingButtonW - Pad);
		if (bSell || !bMax)
		{
			// 업그레이드는 내는 돈, 판매는 받는 돈 (+)
			const float CostCY = BY + L.RingButtonH - RowH * L.BuyBottomRow;
			const FString Amount = bSell ? YJJLoc::Format(TEXT("Ring.Refund"), { Refund }) : FormatCount(UpgradeCost);
			DrawIcon(FMath::RoundToInt(L.UiCoin), BX + Pad * Half, CostCY - L.SmallText * Half, L.SmallText);
			DrawLabelLeftMiddle(Amount, BX + L.RingButtonW - Pad * Half, CostCY, L.SmallText, bSell ? YJJUI::Good : (bCanUpgrade ? YJJUI::Gold : YJJUI::Bad), 1.f, FMath::Max(L.RingButtonW - Pad * Twice - L.SmallText, 1.f));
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
