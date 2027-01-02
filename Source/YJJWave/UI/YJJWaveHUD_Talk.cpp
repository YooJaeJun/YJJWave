// 게임 중 말풍선 대화 (Dialogues.csv): 판 사건(시작·웨이브·보스·진급·냄비·영웅 위기)을 듣고
// 조건이 맞는 대화를 한 판에 한 번, 화자 머리 위 말풍선으로 주고받는다. 컷씬 중에는 멈춘다
#include "Audio/YJJAudio.h"
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Engine/Canvas.h"
#include "Sim/YJJBattle.h"
#include "UI/YJJUIStyle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWaveGameMode.h"

bool AYJJWaveHUD::TalkMatches(const FYJJTalk& Talk, const FYJJBattleEvent& Event) const
{
	const FYJJBattle* Current = Battle();
	return Talk.Trigger == Event.Trigger
		&& (Talk.Stage == INDEX_NONE || Talk.Stage == Current->Stage)
		&& (Talk.Wave == 0 || Talk.Wave == Event.Wave)
		&& (Talk.MinWave == 0 || Event.Wave >= Talk.MinWave)
		&& (Talk.Param == INDEX_NONE || Talk.Param == Event.Unit);
}

void AYJJWaveHUD::TakeEvents()
{
	FYJJBattle* Current = Battle();
	const TConstArrayView<FYJJTalk> Talks = YJJData::Talks();
	if (TalkUsed.Num() != Talks.Num())
	{
		TalkUsed.Init(0, Talks.Num());
	}
	for (const FYJJBattleEvent& Event : Current->Events)
	{
		// 큰 일만 화면 배너 (진급·양념·함성은 말풍선과 화면으로 보인다)
		if (Event.Trigger == EYJJTalkTrigger::CampDown)
		{
			AddBanner(Event.Unit > 0 ? YJJLoc::Format(TEXT("UI.CampDown"), { Event.Unit }) : YJJLoc::Get(TEXT("UI.CampsAllDown")));
		}
		else if (Event.Trigger == EYJJTalkTrigger::WaveStart && Current->Level > 1)
		{
			// 웨이브마다 한 줄 (마지막은 진지와 보스를 부수라고)
			AddBanner(Current->Level >= Current->NumWaves() ? YJJLoc::Get(TEXT("UI.LastWave")) : YJJLoc::Format(TEXT("UI.WaveBanner"), { Current->Level, Current->NumWaves() }), Current->Level >= Current->NumWaves() ? EYJJNotice::Urgent : EYJJNotice::Normal);
		}
		else if (Event.Trigger == EYJJTalkTrigger::Stall)
		{
			// 늘어짐은 하늘색·북소리와 함께 글로도 알린다
			AddBanner(YJJLoc::Format(TEXT("UI.Stall"), { FMath::RoundToInt(YJJData::Tune().StallBoost * Event.Unit * Percent) }));
		}
		else if (Event.Trigger == EYJJTalkTrigger::Flank && Event.Unit >= 0 && Event.Unit < YJJLane::Count)
		{
			AddBanner(YJJLoc::Format(TEXT("UI.Flank"), { YJJLoc::Get(LaneKeys[Event.Unit]) }), EYJJNotice::Urgent);
		}
		else if (Event.Trigger == EYJJTalkTrigger::CastleDown)
		{
			AddBanner(YJJLoc::Get(TEXT("UI.CastleDown")), EYJJNotice::Urgent);
		}
		else if (Event.Trigger == EYJJTalkTrigger::MiniBossAppear && YJJData::Units().IsValidIndex(Event.Unit))
		{
			AddBanner(YJJLoc::Format(TEXT("UI.MiniBoss"), { YJJLoc::Get(YJJData::Unit(Event.Unit).NameKey) }), EYJJNotice::Urgent);
		}
		else if (Event.Trigger == EYJJTalkTrigger::PotOverflow)
		{
			AddBanner(YJJLoc::Get(TEXT("Pot.OverflowBanner")));
		}
		else if (Event.Trigger == EYJJTalkTrigger::RecipeFound && YJJData::Recipes().IsValidIndex(Event.Unit))
		{
			AddBanner(YJJLoc::Format(TEXT("UI.RecipeFound"), { YJJLoc::Get(YJJData::Recipes()[Event.Unit].NameKey) }));
		}
		for (int32 Index = 0; Index < Talks.Num(); ++Index)
		{
			if (!TalkUsed[Index] && Talks[Index].Lines.Num() > 0 && TalkMatches(Talks[Index], Event))
			{
				TalkUsed[Index] = 1;
				if (Random.FRand() <= Talks[Index].Chance)
				{
					TalkQueue.Add(Index);
				}
			}
		}
	}
	Current->Events.Reset();
}

void AYJJWaveHUD::UpdateTalks(float Dt)
{
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (Mode && Mode->CutsceneLine())
	{
		return;
	}
	const TConstArrayView<FYJJTalk> Talks = YJJData::Talks();
	if (TalkNow.Talk == INDEX_NONE || !Talks.IsValidIndex(TalkNow.Talk))
	{
		if (TalkQueue.Num() == 0)
		{
			return;
		}
		TalkNow = FYJJTalkPlay();
		TalkNow.Talk = TalkQueue[0];
		TalkQueue.RemoveAt(0);
		TalkNow.Age = -Talks[TalkNow.Talk].Lines[0].Delay;
	}
	const FYJJTalk& Talk = Talks[TalkNow.Talk];
	TalkNow.Age += Dt;
	const FYJJTalkLine& Line = Talk.Lines[TalkNow.Line];
	if (TalkNow.Age >= 0.f && !TalkNow.bVoiced)
	{
		// 대사에 정해 둔 소리가 있을 때만 (지금은 대사 목소리를 쓰지 않는다)
		TalkNow.bVoiced = true;
		if (FYJJAudio::Has(Line.VoiceKey))
		{
			FYJJAudio::Play(this, Line.VoiceKey);
		}
	}
	if (TalkNow.Age >= Line.Duration)
	{
		++TalkNow.Line;
		TalkNow.bVoiced = false;
		if (Talk.Lines.IsValidIndex(TalkNow.Line))
		{
			TalkNow.Age = -Talk.Lines[TalkNow.Line].Delay;
		}
		else
		{
			TalkNow = FYJJTalkPlay();
		}
	}
}

int32 AYJJWaveHUD::FindSpeaker(int32 Unit) const
{
	const FYJJHordeView& Horde = View();
	int32 Best = INDEX_NONE;
	float BestDist = TNumericLimits<float>::Max();
	for (int32 Slot = 0; Slot < Horde.HighWater; ++Slot)
	{
		if (Horde.Alive[Slot] && Horde.Type[Slot] == Unit)
		{
			const float Dist = FVector2f::DistSquared(Horde.Pos[Slot], CamCenter);
			if (Dist < BestDist)
			{
				BestDist = Dist;
				Best = Slot;
			}
		}
	}
	return Best;
}

void AYJJWaveHUD::DrawTalks()
{
	const TGuardValue<bool> Style(bShopStyle, true);
	TalkTop = 0.f;
	TalkBottom = 0.f;
	const TConstArrayView<FYJJTalk> Talks = YJJData::Talks();
	const AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (!Talks.IsValidIndex(TalkNow.Talk) || TalkNow.Age < 0.f || (Mode && Mode->CutsceneLine()) || bTreeOpen)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJTalkLine& Line = Talks[TalkNow.Talk].Lines[TalkNow.Line];
	// 표의 "Hero" 대사는 이번 판에 나간 영웅이 한다 (대장이 아닌 영웅을 골라도 그 영웅 머리 위에)
	const int32 HeroUnit = Battle() ? Battle()->HeroDef().Unit : YJJData::HeroUnit();
	const int32 SpeakerUnit = Line.Speaker == YJJData::HeroUnit() ? HeroUnit : Line.Speaker;
	if (!YJJData::Units().IsValidIndex(SpeakerUnit))
	{
		return;
	}
	const FYJJUnitDef& Speaker = YJJData::Unit(SpeakerUnit);

	// 꼬리 끝: 화자 머리 위. 화자가 아직 없으면 (졸병이 나오기 전) 영웅 곁에서 이름만 달고
	int32 Slot = FindSpeaker(SpeakerUnit);
	if (Slot == INDEX_NONE)
	{
		Slot = FindSpeaker(HeroUnit);
	}
	const float Left = L.SidePanelW + L.BubbleScreenMargin;
	FVector2f Head(WorldCenterVirtualX(), L.BubbleScreenMargin * Twice + L.BubbleMaxW * Half);
	if (Slot != INDEX_NONE)
	{
		const FYJJUnitDef& Anchor = YJJData::Unit(View().Type[Slot]);
		Head = WorldToVirtual(View().Pos[Slot] - FVector2f(0.f, Anchor.DrawSize * L.BubbleHeadShare));
	}

	// 크기는 다 나온 글 기준 (치는 동안 상자가 커지지 않게). 글자는 작게, 안쪽 여백은 넉넉히, 꼬리 없이
	const FString& Full = YJJLoc::Get(Line.TextKey);
	const FString Name = YJJLoc::Get(Speaker.NameKey);
	const float PadX = L.BubblePad;
	const float PadY = L.BubblePadY;
	const TArray<FString> Rows = WrapText(Full, L.BubbleText, L.BubbleMaxW - PadX * Twice);
	float TextW = 0.f;
	for (const FString& Row : Rows)
	{
		float RowW = 0.f;
		MakeFont(Row, L.BubbleText, 1.f, 0.f, RowW);
		TextW = FMath::Max(TextW, RowW);
	}
	float NameW = 0.f;
	MakeFont(Name, L.BubbleNameText, 1.f, 0.f, NameW);
	const float W = FMath::Min(FMath::Max(TextW, NameW) + PadX * Twice, L.BubbleMaxW);
	const float H = PadY * Twice + L.BubbleNameText + L.BubbleNameGap + L.BubbleLineH * Rows.Num();
	const float X = FMath::Clamp(Head.X - W * Half, Left, VirtualW - W - L.BubbleScreenMargin);
	const float Y = FMath::Max(Head.Y - L.BubbleGap - H, L.BubbleScreenMargin);

	// 나타났다 사라진다
	const float Fade = FMath::Max(L.BubbleFade, KINDA_SMALL_NUMBER);
	const float Alpha = FMath::Clamp(FMath::Min(TalkNow.Age / Fade, (Line.Duration - TalkNow.Age) / Fade), 0.f, 1.f);
	DrawPanel(X, Y, W, H, YJJUI::WithAlpha(YJJUI::PanelTint, Alpha));
	TalkTop = Y;
	TalkBottom = Y + H;
	DrawLabel(Name, X + PadX, Y + PadY, L.BubbleNameText, YJJUI::WithAlpha(Speaker.Team == EYJJTeam::Enemy ? YJJUI::ShopHot : YJJUI::ShopPink, Alpha));

	// 글자가 하나씩 (줄을 넘어가며)
	int32 CharsLeft = FMath::FloorToInt(TalkNow.Age * L.BubbleTypeSpeed);
	const float TextTop = Y + PadY + L.BubbleNameText + L.BubbleNameGap;
	for (int32 Row = 0; Row < Rows.Num() && CharsLeft > 0; ++Row)
	{
		DrawLabel(Rows[Row].Left(CharsLeft), X + PadX, TextTop + L.BubbleLineH * Row, L.BubbleText, YJJUI::WithAlpha(YJJUI::ShopPaper, Alpha));
		CharsLeft -= Rows[Row].Len();
	}
}
