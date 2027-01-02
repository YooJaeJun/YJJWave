// 전장 연출: 돌격 예고, 메즈 표시, 영웅 조종, 보스 등장
#include "Audio/YJJAudio.h"
#include "CanvasItem.h"
#include "Data/YJJGameData.h"
#include "Data/YJJLoc.h"
#include "Engine/Canvas.h"
#include "Sim/YJJBattle.h"
#include "UI/YJJUIStyle.h"
#include "UI/YJJWaveHUD.h"
#include "YJJWaveGameMode.h"

void AYJJWaveHUD::DrawChargeLanes()
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	for (const FYJJEffect& Effect : Current->Effects)
	{
		if (Effect.Kind != EYJJEffectKind::ChargeWarn)
		{
			continue;
		}
		const float T = FMath::Clamp(Effect.Age / FMath::Max(Effect.Life, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const float Shown = FMath::Min(1.f, FMath::Sin(T * UE_PI) * Twice);
		const float LaneH = Current->FieldHeight / YJJLane::Count;
		const float Left = Current->CampEdgeX;
		const FVector2f TopLeft = WorldToScreen(FVector2f(Left, LaneH * Effect.Tag + L.PotLaneGap));
		const float Height = (LaneH - L.PotLaneGap * Twice) * Zoom;
		FCanvasTileItem Band(FVector2D(TopLeft.X, TopLeft.Y), FVector2D((Current->FieldWidth - Left) * Zoom, Height), YJJUI::WithAlpha(YJJUI::Bad, L.ChargeBandAlpha * Shown));
		Band.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Band);
		// 적 쪽에서 성 쪽으로 흘러가는 줄: 어디서 어디로 오는지 보인다
		for (float X = Current->FieldWidth - FMath::Fmod(Effect.Age * L.ChargeBarSpeed, L.ChargeBarGap); X > Left + L.ChargeBarW; X -= L.ChargeBarGap)
		{
			const FVector2f At = WorldToScreen(FVector2f(X - L.ChargeBarW, 0.f));
			FCanvasTileItem Bar(FVector2D(At.X, TopLeft.Y), FVector2D(L.ChargeBarW * Zoom, Height), YJJUI::WithAlpha(YJJUI::Bad, L.ChargeBarAlpha * Shown));
			Bar.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Bar);
		}
	}
}

void AYJJWaveHUD::DrawMezMarks()
{
	const FYJJHordeView& Horde = View();
	const TConstArrayView<FYJJRaceDef> Races = YJJData::Races();
	if (!FxAtlas.Texture || Horde.Mez.Num() < Horde.HighWater)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const FYJJQuadBatch Batch = BeginBatch(Canvas->Canvas, FxAtlas.Texture, Races.Num());
	const float Size = L.MezMarkSize * ViewScale;
	for (int32 Slot = 0; Slot < Horde.HighWater; ++Slot)
	{
		if (!Horde.Alive[Slot] || Horde.Mez[Slot] == 0 || !Races.IsValidIndex(Horde.Mez[Slot] - 1))
		{
			continue;
		}
		const FVector2f At = WorldToScreen(Horde.Pos[Slot] - FVector2f(0.f, YJJData::Unit(Horde.Type[Slot]).DrawSize * L.MezMarkLift)) - FVector2f(0.f, FMath::Sin(AnimClock * L.GlowSpeed + Slot) * L.MezMarkBob * ViewScale);
		if (At.X < -Size || At.X > ScreenSize.X + Size || At.Y < -Size || At.Y > ScreenSize.Y + Size)
		{
			continue;
		}
		AddQuad(Batch, At - FVector2f(Size * Half), FVector2f(Size), FxAtlas.UV(Races[Horde.Mez[Slot] - 1].Icon), FxAtlas.CellUV, FLinearColor::White, false);
	}
}

void AYJJWaveHUD::SteerHero(const FVector2f& Stick)
{
	AYJJWaveGameMode* Mode = GetWorld()->GetAuthGameMode<AYJJWaveGameMode>();
	if (Mode)
	{
		const bool bFree = Mode->GetScreen() == EYJJScreen::Battle && !bTreeOpen && !bOptionsOpen && !Mode->CutsceneLine();
		Mode->BattleNoWait().SteerHero(bFree ? Stick : FVector2f::ZeroVector);
	}
}

void AYJJWaveHUD::SendHero(const FVector2f& World)
{
	bAimHero = false;
	if (EditBattle()->SendHero(World))
	{
		FYJJAudio::Play(this, SoundSelect);
	}
}

void AYJJWaveHUD::DrawHeroOrder()
{
	const FYJJBattle* Current = Battle();
	const FYJJUILayout& L = UI();
	const FYJJHordeView& Horde = View();
	if (Horde.HeroHP <= 0.f || !FxAtlas.Texture || Current->bGameOver)
	{
		bAimHero = false;
		return;
	}
	FVector2f Goal;
	const bool bGoing = Current->HeroGoal(Goal);
	if (bGoing || bAimHero)
	{
		const FYJJQuadBatch Batch = BeginPointBatch(Canvas->Canvas, FxAtlas.Texture, 1);
		const float Beat = 1.f + FMath::Sin(AnimClock * L.GlowSpeed) * Quarter * Half;
		const FVector2f Size = FVector2f(L.HeroGoalSize, L.HeroGoalSize * L.BuildingShadowHeight) * Zoom * Beat;
		AddQuad(Batch, (bGoing ? WorldToScreen(Goal) : MouseScreen()) - Size * Half, Size, FxAtlas.UV(FMath::RoundToInt(L.FxRing)), FxAtlas.CellUV, YJJUI::Good, false);
	}
	const bool bHint = Current->Time < L.HeroHintTime;
	const TCHAR* Key = bAimHero ? TEXT("UI.HeroAim") : (Current->IsHeroManual() ? TEXT("UI.HeroManual") : (bHint ? TEXT("UI.HeroHint") : nullptr));
	if (Key)
	{
		const FVector2f At = WorldToVirtual(Horde.HeroPos - FVector2f(0.f, YJJData::Unit(Current->HeroDef().Unit).DrawSize * L.HeroTagLift));
		DrawLabelCentered(YJJLoc::Get(Key), At.X, At.Y, L.SmallText, YJJUI::Highlight);
	}
}

float AYJJWaveHUD::BossShowShare() const
{
	// 들어올 때와 나갈 때 BossCamEdge 초씩 부드럽게 (0 ~ 1)
	const float Left = Battle()->BossIntroLeft;
	const float Edge = FMath::Max(UI().BossCamEdge, KINDA_SMALL_NUMBER);
	return Left <= 0.f ? 0.f : FMath::SmoothStep(0.f, 1.f, FMath::Min(Left, YJJData::Tune().BossIntroTime - Left) / Edge);
}

void AYJJWaveHUD::UpdateBossCamera()
{
	const bool bShow = Battle()->BossIntroLeft > 0.f && View().Star != INDEX_NONE;
	if (!bShow)
	{
		if (bBossCam)
		{
			bBossCam = false;
			FocusWorld(BossCamBack, BossCamBackZoom);
		}
		return;
	}
	if (!bBossCam)
	{
		bBossCam = true;
		BossCamBack = CamCenter;
		BossCamBackZoom = Zoom;
	}
	const float Share = BossShowShare();
	FocusWorld(FMath::Lerp(BossCamBack, View().StarPos - FVector2f(0.f, UI().BossCamLift), Share), FMath::Lerp(BossCamBackZoom, FMath::Max(UI().BossCamZoom, BossCamBackZoom), Share));
}

void AYJJWaveHUD::DrawBossShow()
{
	const float Share = BossShowShare();
	const int32 Star = View().Star;
	if (Share <= 0.f || Star == INDEX_NONE)
	{
		return;
	}
	const FYJJUILayout& L = UI();
	const float H = L.BossBarH * Share;
	DrawBox(0.f, 0.f, VirtualW, H, FLinearColor::Black);
	DrawBox(0.f, VirtualHeight - H, VirtualW, H, FLinearColor::Black);
	const FYJJUnitDef& Def = YJJData::Unit(View().Type[Star]);
	DrawLabelCentered(YJJLoc::Get(Def.NameKey), VirtualW * Half, VirtualHeight - H * Half - L.BossSubSize * Half, L.BossNameSize, YJJUI::WithAlpha(YJJUI::BossText, Share));
	DrawLabelCentered(YJJLoc::Get(TEXT("Boss.Sub")), VirtualW * Half, VirtualHeight - H * Half + L.BossNameSize * Half + L.BossSubSize * Quarter, L.BossSubSize, YJJUI::WithAlpha(YJJUI::Paper, Share));
}
