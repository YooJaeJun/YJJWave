#pragma once

#include "CoreMinimal.h"
#include "CanvasTypes.h"
#include "RHIFeatureLevel.h"

class FRHICommandList;
class FTexture;

/** 인스턴스 하나. 셰이더(Shaders/YJJSprite.usf)와 같은 배치: float4 3개 */
struct FYJJSpriteInstance
{
	FVector4f Rect;     // 가운데 x, y, 반너비, 반높이 (화면 픽셀)
	FVector4f UV;       // u0, v0, du, dv (du < 0 이면 좌우 뒤집힘). u0 에 SlotOffset(칸) 을 더하면 그 그림에서 칠한다
	FLinearColor Color;

	/** 셰이더 SlotUVStride 와 같게: UV 는 0~1 이라 (칸 번호 × 이 값) 을 더해 어느 그림인지 표시한다 */
	static constexpr float SlotUVStride = 4.f;
	/** 그림 칸: 첫 그림, 매끈한 유닛, 큰 유닛 그림 (셰이더 BigTexture0~3) */
	static constexpr int32 SlotSmooth = 1;
	static constexpr int32 SlotFirstBig = 2;
	static constexpr int32 MaxBigSlots = 4;
	static constexpr float SlotOffset(int32 Slot) { return Slot * SlotUVStride; }
};

/** 렌더 스레드로 넘기는 한 덩어리 */
struct FYJJSpriteBatchData
{
	TArray<FYJJSpriteInstance> Instances;
	const FTexture* Texture = nullptr;
	/** 둘째 그림 (매끈한 유닛, 보간 샘플링). 없으면 첫 그림을 같이 묶는다 */
	const FTexture* Smooth = nullptr;
	/** 같은 배치에 섞는 큰 유닛 그림 (칸 SlotFirstBig 부터). 없으면 첫 그림을 묶는다 */
	const FTexture* Big[FYJJSpriteInstance::MaxBigSlots] = {};
	FIntPoint ViewSize = FIntPoint::ZeroValue;
	float Gamma = 1.f;
	ERHIFeatureLevel::Type FeatureLevel = ERHIFeatureLevel::SM5;
};

/**
 * 캔버스 안에서 사각형 수만 개를 인스턴싱 한 번으로 그리는 렌더 아이템.
 * CPU는 유닛당 48바이트만 채우고(ParallelFor로), 모서리 4개는 정점 셰이더가 만든다.
 * 캔버스 정렬 목록에 끼워 넣으므로 앞뒤 순서(바닥 → 유닛 → UI)가 그대로 지켜진다.
 */
class FYJJSpriteRenderItem : public FCanvasBaseRenderItem
{
public:
	explicit FYJJSpriteRenderItem(const TSharedRef<FYJJSpriteBatchData>& InData) : Data(InData) {}

	virtual bool Render_RenderThread(FCanvasRenderContext& RenderContext, FMeshPassProcessorRenderState& DrawRenderState, const FCanvas* Canvas) override;
	virtual bool Render_GameThread(const FCanvas* Canvas, FCanvasRenderThreadScope& RenderScope) override;

	/** 캔버스 지금 순서 자리에 덩어리 하나를 붙이고, Count 칸짜리 채울 배열을 돌려준다 */
	static TArray<FYJJSpriteInstance>& Add(FCanvas* Canvas, const FTexture* Texture, int32 Count, const FTexture* Smooth = nullptr, TConstArrayView<const FTexture*> Big = {});

private:
	static void Draw(FRHICommandList& RHICmdList, const FYJJSpriteBatchData& Batch);

	TSharedRef<FYJJSpriteBatchData> Data;

	static constexpr int32 TrianglesPerSprite = 2;
	static constexpr const TCHAR* PassName = TEXT("YJJSprites");
};
