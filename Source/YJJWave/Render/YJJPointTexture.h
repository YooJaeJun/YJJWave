#pragma once

#include "CoreMinimal.h"
#include "RenderResource.h"

class UTexture2D;

/**
 * 같은 텍스처를 최근접(점) 샘플링으로 보는 창. 메모리는 원본과 함께 쓴다.
 * 도트 그림을 메뉴에서 크게 키울 때 보간으로 도트가 번지지 않게 한다 (전장은 원본 그대로 보간).
 */
class FYJJPointTexture : public FTexture
{
public:
	explicit FYJJPointTexture(const FTexture* InSource) : Source(InSource), SizeX(InSource->GetSizeX()), SizeY(InSource->GetSizeY()) {}

	virtual void InitRHI(FRHICommandListBase& RHICmdList) override;
	virtual uint32 GetSizeX() const override { return SizeX; }
	virtual uint32 GetSizeY() const override { return SizeY; }
	virtual FString GetFriendlyName() const override { return TEXT("YJJPointTexture"); }

private:
	const FTexture* Source = nullptr;
	uint32 SizeX = 0;
	uint32 SizeY = 0;
};

/** 원본 텍스처마다 점 샘플링 창 하나 (HUD 가 들고 있다가 끝날 때 놓는다) */
class FYJJPointTextures
{
public:
	~FYJJPointTextures() { Release(); }
	/** 원본의 점 샘플링 창 (처음이면 만든다, 원본이 아직 없으면 nullptr) */
	const FTexture* Get(UTexture2D* Texture);
	void Release();

private:
	TMap<TObjectKey<UTexture2D>, FYJJPointTexture*> Views;
};
