#pragma once

#include "CoreMinimal.h"

class UTexture2D;

/** 백그라운드에서 읽은 그림: 밉 단계들 (0 = 원본, 뒤로 갈수록 반씩). BGRA8 (PNG) 또는 BC7 (DDS). 게임 스레드에서 MakeTexture 로 텍스처가 된다 */
struct FYJJDecodedArt
{
	FString FileName;
	int32 Width = 0;
	int32 Height = 0;
	bool bMips = false;
	EPixelFormat Format = PF_B8G8R8A8;
	TArray<TArray64<uint8>> Levels;
	bool IsValid() const { return Levels.Num() > 0; }
};

/**
 * Content/YJJWave/Art/*.png 를 실행 중에 읽어 텍스처로 만든다 (에셋 임포트 없음).
 * 옆에 같은 이름의 .dds (Tools/Art/compress_art.py 가 만든 BC7 + 밉맵) 가 있고 PNG 보다 새것이면 그것을 그대로 올린다:
 * 그래픽 메모리가 4분의 1 (한 픽셀 4바이트 → 1바이트), 풀기·밉맵 만들기도 없다.
 * PNG 를 쓸 때는 유닛이 화면에서 작게 그려져도 반짝이지 않게 밉맵을 직접 만든다
 * (알파를 곱한 채로 2x2 평균 → 투명 가장자리가 검게 번지지 않는다. compress_art.py 도 같은 방식).
 * 읽기·풀기(Decode)는 어느 스레드에서나, 텍스처 만들기(MakeTexture)는 게임 스레드에서.
 */
class YJJWAVE_API FYJJTextureLoader
{
public:
	/** 실패하면 nullptr (로그에 이유). 돌려준 텍스처는 쓰는 쪽이 UPROPERTY로 붙잡는다 */
	static UTexture2D* Load(const FString& FileName, bool bMips);
	/** 여러 장을 코어마다 동시에 풀고 차례로 텍스처로 (FileNames 와 같은 순서, 실패한 칸은 nullptr) */
	static TArray<UTexture2D*> LoadMany(TConstArrayView<FString> FileNames, bool bMips);
	/** 어느 스레드에서나: PNG 를 풀고 밉맵까지 만든다 (UObject 를 건드리지 않는다). 실패하면 IsValid() == false */
	static FYJJDecodedArt Decode(const FString& FileName, bool bMips);
	/** 게임 스레드: 푼 그림으로 텍스처 (실패하면 nullptr) */
	static UTexture2D* MakeTexture(FYJJDecodedArt&& Art);
	/** 게임 스레드에서 한 번: 백그라운드 Decode 전에 이미지 풀기 모듈을 올려 둔다 */
	static void PrepareDecoders();
	/** 텍스처가 그래픽 메모리에서 차지하는 바이트 (모든 밉) */
	static int64 MemoryBytes(const UTexture2D* Texture);

	static FString ArtDir();

private:
	/** BGRA8 한 단계를 반으로 줄인다 */
	static void Downsample(const TArray64<uint8>& Source, int32 Width, int32 Height, TArray64<uint8>& Out);
	/** BC7 DDS (DX10 머리말) 를 밉 단계별로 읽는다. 형식이 다르거나 잘렸으면 false */
	static bool ReadDds(const FString& Path, bool bMips, FYJJDecodedArt& Out);
	/** 이 형식의 그림 한 단계 바이트 (블록 압축은 블록 단위로 올림) */
	static int64 LevelBytes(EPixelFormat Format, int32 Width, int32 Height);

	static constexpr const TCHAR* DdsExtension = TEXT("dds");
	static constexpr uint32 DdsMagic = 0x20534444;   // "DDS "
	static constexpr int32 DdsHeightOffset = 12;
	static constexpr int32 DdsWidthOffset = 16;
	static constexpr int32 DdsMipCountOffset = 28;
	static constexpr int32 DdsFourCCOffset = 84;
	static constexpr uint32 DdsFourCCDX10 = 0x30315844;   // "DX10"
	static constexpr int32 DdsDxgiFormatOffset = 128;
	static constexpr int32 DdsDataOffset = 148;
	static constexpr uint32 DxgiBC7 = 98;
	static constexpr uint32 DxgiBC7Srgb = 99;

	static constexpr int32 BytesPerPixel = 4;
	static constexpr int32 AlphaChannel = 3;
	static constexpr int32 ColorChannels = 3;
	static constexpr int32 SamplesPerTexel = 4;
	/** 밉 한 단계마다 가로·세로가 이만큼 줄어든다 */
	static constexpr int32 MipScale = 2;
	static constexpr float MaxByte = 255.f;
	static constexpr const TCHAR* ArtFolder = TEXT("YJJWave/Art");
	static constexpr const TCHAR* ImageWrapperModuleName = TEXT("ImageWrapper");
};
