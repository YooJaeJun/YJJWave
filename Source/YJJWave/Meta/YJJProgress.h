#pragma once

#include "CoreMinimal.h"

/** 판이 끝나도 남는 것: 영혼과 찍은 특성, 깬 스테이지, 스테이지별 최고 별, 전리품·도감·곰탕 (저장 파일과 주고받는다) */
struct FYJJProgress
{
	double Souls = 0.0;
	TArray<FName> Perks;
	int32 Cleared = 0;   // 깬 스테이지 수 (다음에 열리는 스테이지 = Cleared)
	TArray<int32> Stars; // 스테이지 번호 → 최고 별 (0 = 아직)
	/** 출전할 영웅 (Heroes.csv 이름, 비면 첫 영웅) */
	FName Hero;
	/** 받은 전리품 (Loot.csv 이름, 받은 수만큼) */
	TArray<FName> Loot;
	/** 전리품으로 연 병영·양념 (Buildings.csv·Cards.csv Unlock=1 인 것) */
	TArray<FName> OpenBuildings;
	/** 깬 스테이지 수와 상관없이 쓸 수 있는 영웅 (영웅 지급 도입 전 저장에서 이미 고른 영웅) */
	TArray<FName> OpenHeroes;
	TArray<FName> OpenCards;
	/** 출전 병영 (월드맵 병영 창, 비면 열린 병영 앞에서부터) */
	TArray<FName> Loadout;
	/** 찾은 요리 (Recipes.csv) 와 판 시작에 낼 대표 요리 */
	TArray<FName> Recipes;
	FName Dish;
	/** 진 판에서 넘어온 뼈 육수: 다음 판 냄비에 처음부터 */
	float StockBones = 0.f;
	/** 스테이지 번호 → 곰탕 난이도 (이길 때마다 +1) */
	TArray<int32> Heat;
	/** 도감 기록: 지금까지 쓰러진 아군 병사, 나온 에이스 */
	int64 Fallen = 0;
	int32 Aces = 0;
};
