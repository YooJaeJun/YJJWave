// 옵션 화면: 사운드(배경음·효과음·보이스), 언어, 해상도. 바꾸는 즉시 적용·저장
#include "Audio/YJJAudio.h"
#include "Data/YJJLoc.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Meta/YJJOptions.h"
#include "UI/YJJUIStyle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWaveGameMode.h"

float* AYJJWaveHUD::OptionVolume(int32 Row)
{
	FYJJOptions& Options = FYJJOptions::Get();
	return Row == VolumeMusic ? &Options.Music : Row == VolumeSfx ? &Options.Sfx : Row == VolumeVoice ? &Options.Voice : &Options.Shake;
}

void AYJJWaveHUD::DrawOptions()
{
	// 옵션: 먹 머리띠를 두른 종이 한 장. 줄마다 이름과 조절 단추
	const TGuardValue<bool> Style(bShopStyle, true);
	const FYJJUILayout& L = UI();
	const FYJJOptions& Options = FYJJOptions::Get();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	const bool bInBattle = Mode && Mode->GetScreen() == EYJJScreen::Battle;
	const float Pad = L.OptionsPad;
	const float RowH = L.OptionsRowH;
	const float W = L.OptionsW;
	const float H = L.OptionsHead + Pad * Half + RowH * (NumVolumeRows + OptionsExtraRows) + Pad + L.OptionsSlabH + Pad;
	const float X = (bInBattle ? WorldCenterVirtualX() : VirtualW * Half) - W * Half;
	const float Y = (VirtualHeight - H) * Half;
	DrawBox(0.f, 0.f, VirtualW, VirtualHeight, YJJUI::Shade);
	DrawSlip(X, Y, W, H, YJJUI::ShopPaper);
	DrawBox(X, Y, W, L.OptionsHead, YJJUI::ShopInk);
	DrawLabelCentered(YJJLoc::Get(TEXT("UI.OptionsTitle")), X + W * Half, Y + L.OptionsHead * Half, L.OptionsTitle, YJJUI::ShopPaper);

	const float ControlX = X + Pad + L.OptionsLabelW;
	const float Right = X + W - Pad;
	const float ButtonH = RowH - L.ShopPad;
	float RowY = Y + L.OptionsHead + Pad * Half;
	const auto Mid = [&]() { return RowY + RowH * Half; };
	const auto Name = [&](const TCHAR* Key) { DrawLabelLeftMiddle(YJJLoc::Get(Key), X + Pad, Mid(), L.OptionsText, YJJUI::ShopInk, 0.f, L.OptionsLabelW - L.ShopPad); };
	// 작은 단추: 고른 것은 빨강, 손이 올라가면 빨간 테
	const auto Small = [&](float BX, float BW, const FString& Text, int32 Index, bool bPicked)
	{
		const float BY = Mid() - ButtonH * Half;
		AddButton(EButton::Option, Index, BX, BY, BW, ButtonH);
		DrawBox(BX, BY, BW, ButtonH, bPicked ? YJJUI::ShopRed : YJJUI::ShopInk);
		DrawLabelCentered(Text, BX + BW * Half, Mid(), L.OptionsText, YJJUI::ShopPaper, BW - L.ShopPad * Half);
		if (IsHovered(EButton::Option, Index))
		{
			DrawRing(BX, BY, BW, ButtonH, L.ShopHoverW, YJJUI::ShopRed);
		}
	};
	const float Button = L.OptionsButtonW;

	// 볼륨 줄: [-] 막대 [+]
	for (int32 Row = 0; Row < NumVolumeRows; ++Row)
	{
		const float Value = *OptionVolume(Row);
		Name(VolumeKeys[Row]);
		Small(ControlX, Button, YJJLoc::Get(TEXT("Option.Minus")), OptionVolumeDown + Row, false);
		Small(Right - Button, Button, YJJLoc::Get(TEXT("Option.Plus")), OptionVolumeUp + Row, false);
		const float BarX = ControlX + Button + L.ShopPad;
		const float BarW = Right - Button - L.ShopPad - BarX;
		DrawLabelCentered(YJJLoc::Format(TEXT("UI.Percent"), { FMath::RoundToInt(Value * Percent) }), BarX + BarW * Half, Mid() - L.OptionsBarH, L.MidText, YJJUI::ShopInk);
		DrawThinBar(BarX, Mid() + L.OptionsBarH * Quarter, BarW, L.OptionsBarH, Value, YJJUI::ShopRed, YJJUI::ShopPaper2);
		RowY += RowH;
	}

	// 언어: 단추 하나씩
	Name(TEXT("Option.Language"));
	const float LangW = (Right - ControlX - (NumLanguages - 1) * L.ShopPad) / NumLanguages;
	for (int32 Index = 0; Index < NumLanguages; ++Index)
	{
		const FString Code = LanguageCodes[Index];
		Small(ControlX + Index * (LangW + L.ShopPad), LangW, YJJLoc::Get(*(FString(TEXT("Lang.")) + Code)), OptionLanguage + Index, YJJLoc::Language() == Code);
	}
	RowY += RowH;

	// 해상도: < 1920 x 1080 >
	Name(TEXT("Option.Resolution"));
	Small(ControlX, Button, YJJLoc::Get(TEXT("Option.Prev")), OptionResolutionPrev, false);
	Small(Right - Button, Button, YJJLoc::Get(TEXT("Option.Next")), OptionResolutionNext, false);
	const FIntPoint Size = FYJJOptions::Resolutions().IsValidIndex(Options.Resolution)
		? FYJJOptions::Resolutions()[Options.Resolution]
		: FIntPoint(FMath::RoundToInt(ScreenSize.X), FMath::RoundToInt(ScreenSize.Y));
	DrawLabelCentered(YJJLoc::Format(TEXT("UI.Resolution"), { Size.X, Size.Y }), (ControlX + Right) * Half, Mid(), L.OptionsText, YJJUI::ShopInk);
	RowY += RowH + Pad;

	// 닫기 (판 중이면 왼쪽에 포기 → 월드맵)
	const float CloseW = L.OptionsCloseW;
	const float CloseX = bInBattle ? Right - CloseW : X + (W - CloseW) * Half;
	const auto Slab = [&](float SX, const TCHAR* Key, int32 Index, const FLinearColor& Color)
	{
		AddButton(EButton::Option, Index, SX, RowY, CloseW, L.OptionsSlabH);
		DrawSlab(SX, RowY, CloseW, L.OptionsSlabH, YJJLoc::Get(Key), L.OptionsText, Color, YJJUI::ShopPaper);
		if (IsHovered(EButton::Option, Index))
		{
			DrawRing(SX, RowY, CloseW, L.OptionsSlabH, L.ShopHoverW, YJJUI::ShopRed);
		}
	};
	if (bInBattle)
	{
		Slab(X + Pad, TEXT("Option.GiveUp"), OptionGiveUp, YJJUI::ShopInk);
	}
	Slab(CloseX, TEXT("Option.Close"), OptionClose, YJJUI::ShopRed);
}

void AYJJWaveHUD::HandleOption(int32 Index)
{
	FYJJOptions& Options = FYJJOptions::Get();
	const float Step = UI().OptionsVolumeStep;
	if (Index >= OptionVolumeDown && Index < OptionVolumeDown + NumVolumeRows)
	{
		float* Value = OptionVolume(Index - OptionVolumeDown);
		*Value = FMath::Clamp(FMath::RoundToFloat((*Value - Step) / Step) * Step, 0.f, 1.f);
	}
	else if (Index >= OptionVolumeUp && Index < OptionVolumeUp + NumVolumeRows)
	{
		float* Value = OptionVolume(Index - OptionVolumeUp);
		*Value = FMath::Clamp(FMath::RoundToFloat((*Value + Step) / Step) * Step, 0.f, 1.f);
	}
	else if (Index >= OptionLanguage && Index < OptionLanguage + NumLanguages)
	{
		Options.Language = LanguageCodes[Index - OptionLanguage];
	}
	else if (Index == OptionResolutionPrev || Index == OptionResolutionNext)
	{
		const int32 Count = FYJJOptions::Resolutions().Num();
		int32 Current = Options.Resolution;
		if (!FYJJOptions::Resolutions().IsValidIndex(Current))
		{
			// 지금 창 크기에 가장 가까운 것부터
			Current = 0;
			for (int32 Candidate = 0; Candidate < Count; ++Candidate)
			{
				Current = FYJJOptions::Resolutions()[Candidate].Y <= ScreenSize.Y ? Candidate : Current;
			}
		}
		Options.Resolution = (Current + (Index == OptionResolutionNext ? 1 : Count - 1)) % Count;
	}
	else if (Index == OptionClose)
	{
		bOptionsOpen = false;
		return;
	}
	else if (Index == OptionGiveUp)
	{
		bOptionsOpen = false;
		if (AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>())
		{
			Mode->GiveUp();
		}
		return;
	}
	Options.Save();
	Options.Apply();
}
