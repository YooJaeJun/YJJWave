#include "Render/YJJPointTexture.h"
#include "Engine/Texture2D.h"
#include "RenderingThread.h"
#include "RHIStaticStates.h"

void FYJJPointTexture::InitRHI(FRHICommandListBase& RHICmdList)
{
	// 원본 초기화가 먼저 렌더 스레드에 들어가 있다 (원본 UpdateResource 뒤에 만든다)
	TextureRHI = Source ? Source->TextureRHI : nullptr;
	SamplerStateRHI = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
	bSRGB = Source && Source->bSRGB;
	bGreyScaleFormat = Source && Source->bGreyScaleFormat;
}

const FTexture* FYJJPointTextures::Get(UTexture2D* Texture)
{
	const FTexture* Source = Texture ? Texture->GetResource() : nullptr;
	if (!Source)
	{
		return nullptr;
	}
	if (FYJJPointTexture* const* Found = Views.Find(Texture))
	{
		return *Found;
	}
	// 판마다 바뀌는 큰 그림: 원본이 사라진 창은 놓는다
	for (auto It = Views.CreateIterator(); It; ++It)
	{
		if (!It->Key.ResolveObjectPtr())
		{
			FYJJPointTexture* Old = It->Value;
			BeginReleaseResource(Old);
			ENQUEUE_RENDER_COMMAND(YJJDeletePointTexture)([Old](FRHICommandListImmediate&) { delete Old; });
			It.RemoveCurrent();
		}
	}
	FYJJPointTexture* View = new FYJJPointTexture(Source);
	BeginInitResource(View);
	Views.Add(Texture, View);
	return View;
}

void FYJJPointTextures::Release()
{
	for (const TPair<TObjectKey<UTexture2D>, FYJJPointTexture*>& Pair : Views)
	{
		FYJJPointTexture* View = Pair.Value;
		BeginReleaseResource(View);
		ENQUEUE_RENDER_COMMAND(YJJDeletePointTexture)([View](FRHICommandListImmediate&) { delete View; });
	}
	Views.Reset();
}
