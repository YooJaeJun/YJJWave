#pragma once

#include "CoreMinimal.h"

/** 화면 색 (아트 팔레트 Tools/Art/palette.py 와 맞춘다) */
namespace YJJUI
{
	inline const FLinearColor Ink = FLinearColor(0.027f, 0.012f, 0.008f, 1.f);          // 먹선 (진한 고동)
	inline const FLinearColor Paper = FLinearColor(1.f, 0.955f, 0.86f, 1.f);            // 글자 기본 (따뜻한 흰색)
	inline const FLinearColor Gold = FLinearColor(1.f, 0.72f, 0.1f, 1.f);
	inline const FLinearColor Soul = FLinearColor(0.35f, 0.95f, 0.75f, 1.f);
	inline const FLinearColor Ally = FLinearColor(0.3f, 0.62f, 1.f, 1.f);
	inline const FLinearColor Enemy = FLinearColor(1.f, 0.25f, 0.18f, 1.f);
	inline const FLinearColor Good = FLinearColor(0.45f, 0.95f, 0.3f, 1.f);
	inline const FLinearColor Bad = FLinearColor(1.f, 0.3f, 0.25f, 1.f);
	inline const FLinearColor Muted = FLinearColor(0.55f, 0.5f, 0.45f, 1.f);
	inline const FLinearColor PanelTint = FLinearColor(1.f, 1.f, 1.f, 1.f);
	inline const FLinearColor Shade = FLinearColor(0.f, 0.f, 0.f, 0.55f);
	inline const FLinearColor BarBack = FLinearColor(0.06f, 0.03f, 0.02f, 0.85f);
	// 게이지 색은 화면에 보이는 색(sRGB)으로 적는다. 선형 값으로 적으면 화면에서 흐린 파스텔이 된다
	inline const FLinearColor LevelBar = FLinearColor(FColor(255, 190, 40));          // 남은 시간 글자와 같은 노랑
	inline const FLinearColor HeroBar = FLinearColor(FColor(46, 146, 52));            // 진한 초록: 흰 숫자가 잘 보이게
	inline const FLinearColor BossBar = FLinearColor(FColor(190, 30, 52));
	inline const FLinearColor BossText = FLinearColor(FColor(255, 96, 110));          // 보스 이름: 게이지와 같은 붉은 계열
	inline const FLinearColor Highlight = FLinearColor(1.f, 0.9f, 0.35f, 1.f);
	inline const FLinearColor Value = FLinearColor(FColor(120, 230, 255));               // 설명 속 숫자 (모든 설명 같은 색)
	inline const FLinearColor HitTint = FLinearColor(1.f, 0.35f, 0.3f, 1.f);
	inline const FLinearColor Field = FLinearColor(0.09f, 0.16f, 0.05f, 1.f);           // 전장 밖 바탕
	inline const FLinearColor PerkLocked = FLinearColor(0.35f, 0.33f, 0.4f, 1.f);
	inline const FLinearColor PerkReach = FLinearColor(0.75f, 0.9f, 1.f, 1.f);
	inline const FLinearColor PerkKeystone = FLinearColor(0.85f, 0.45f, 1.f, 1.f);
	inline const FLinearColor PerkTaken = FLinearColor(1.f, 0.78f, 0.25f, 1.f);
	inline const FLinearColor LinkIdle = FLinearColor(0.25f, 0.23f, 0.3f, 1.f);
	inline const FLinearColor LinkTaken = FLinearColor(1.f, 0.7f, 0.2f, 1.f);
	inline const FLinearColor TreeBack = FLinearColor(0.02f, 0.02f, 0.05f, 0.92f);
	/** 도감 뒤 월드맵 덮개: 나무 UI 결의 짙은 갈색 */
	inline const FLinearColor BookBack = FLinearColor(FColor(28, 20, 14, 199));
	/** 월드맵 그림 둘레 바다 (화면 비율이 그림과 다를 때) */
	inline const FLinearColor MapSea = FLinearColor(0.07f, 0.25f, 0.46f, 1.f);

	// ---- 국밥집 화면: 먹·종이·빨강만 (화면에 보이는 색으로 적는다) ----
	inline const FLinearColor ShopInk = FLinearColor(FColor(26, 23, 21));
	inline const FLinearColor ShopPaper = FLinearColor(FColor(243, 235, 216));
	inline const FLinearColor ShopPaper2 = FLinearColor(FColor(228, 217, 192));
	inline const FLinearColor ShopRed = FLinearColor(FColor(206, 38, 28));
	inline const FLinearColor ShopRedHot = FLinearColor(FColor(232, 62, 46));         // 손이 올라갔거나 누를 때가 된 빨강
	inline const FLinearColor ShopHot = FLinearColor(FColor(255, 112, 92));           // 먹 위의 빨간 글자
	inline const FLinearColor ShopPink = FLinearColor(FColor(255, 206, 196));         // 빨강 위의 작은 글자
	inline const FLinearColor ShopDim = FLinearColor(FColor(136, 126, 110));
	inline const FLinearColor ShopDimPaper = FLinearColor(FColor(176, 166, 146));     // 먹 위의 흐린 글자
	inline const FLinearColor ShopSpent = FLinearColor(FColor(206, 197, 178));        // 아직 못 사는 식권
	inline const FLinearColor ShopCool = FLinearColor(FColor(150, 144, 132));         // 식는 중인 칸
	inline const FLinearColor ShopPotBack = FLinearColor(FColor(34, 31, 29));
	inline const FLinearColor ShopGaugeBack = FLinearColor(FColor(72, 66, 60));
	inline const FLinearColor ShopEdge = FLinearColor(FColor(150, 152, 154));
	inline const FLinearColor ShopLine = FLinearColor(FColor(90, 84, 78));
	inline const FLinearColor ShopPoster = FLinearColor(FColor(222, 209, 180));
	inline const FLinearColor ShopPosterName = FLinearColor(FColor(204, 188, 154));

	// Shop.png · HeroPoster.png 안의 자리 (Tools/Art/shop_ui.py 와 같게)
	inline const FBox2f ShopSteelCell = FBox2f(FVector2f(0.f, 0.f), FVector2f(420.f, 1024.f));
	inline const FBox2f ShopRailCell = FBox2f(FVector2f(442.f, 1.f), FVector2f(478.f, 39.f));
	inline const FBox2f ShopShadeCell = FBox2f(FVector2f(500.f, 0.f), FVector2f(564.f, 64.f));
	inline const FBox2f ShopTeethCell = FBox2f(FVector2f(440.f, 80.f), FVector2f(944.f, 90.f));
	inline const FBox2f ShopDotsCell = FBox2f(FVector2f(440.f, 100.f), FVector2f(944.f, 106.f));
	inline const FBox2f ShopWearCell = FBox2f(FVector2f(440.f, 128.f), FVector2f(952.f, 384.f));
	inline const FBox2f ShopRingCell = FBox2f(FVector2f(440.f, 400.f), FVector2f(760.f, 720.f));
	inline const FBox2f ShopDiscCell = FBox2f(FVector2f(440.f, 740.f), FVector2f(696.f, 996.f));
	/** MapSpots.png: 지역마다 동그란 그림 한 칸 (Regions.csv 순서), 마지막 칸은 아직 없는 지역 */
	inline constexpr float SpotCellSize = 512.f;
	inline constexpr int32 SpotColumns = 4;
	inline constexpr int32 SpotEmpty = 7;
	inline constexpr float SpotCellScale = 360.f / 330.f;   // 칸 너비 / 동그라미 지름
	inline FBox2f SpotCell(int32 Region) { const FVector2f Min(Region % SpotColumns * SpotCellSize, Region / SpotColumns * SpotCellSize); return FBox2f(Min, Min + FVector2f(SpotCellSize)); }
	inline constexpr int32 ShopTeethCount = 28;
	inline constexpr int32 ShopDotsCount = 28;
	inline constexpr float PosterCellSize = 1024.f;
	/** 작게 줄여 그릴 때 옆 칸이나 반대쪽 끝이 비쳐 들지 않게 칸 안쪽으로 들인다 */
	inline constexpr float CellInset = 3.f;
	inline constexpr int32 PosterColumns = 3;
	inline constexpr int32 PosterRows = 2;
	inline const FVector2f PosterTicketSize = FVector2f(512.f, 304.f);
	/** 영웅 포스터 그림 (Heroes.csv 순서, 세 칸씩 두 줄) */
	inline FBox2f PosterCell(int32 Hero) { const FVector2f Min(Hero % PosterColumns * PosterCellSize, Hero / PosterColumns * PosterCellSize); return FBox2f(Min + FVector2f(CellInset), Min + FVector2f(PosterCellSize - CellInset)); }
	/** 영웅 식권 그림 (맨 아랫줄) */
	inline FBox2f PosterTicketCell(int32 Hero) { const FVector2f Min(Hero * PosterTicketSize.X, PosterCellSize * PosterRows); return FBox2f(Min + FVector2f(CellInset), Min + PosterTicketSize - FVector2f(CellInset)); }

	inline FLinearColor WithAlpha(const FLinearColor& Color, float Alpha) { return FLinearColor(Color.R, Color.G, Color.B, Color.A * Alpha); }
}
