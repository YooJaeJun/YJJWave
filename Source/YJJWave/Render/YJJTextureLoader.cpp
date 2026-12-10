#include "Render/YJJTextureLoader.h"
#include "Async/ParallelFor.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "IImageWrapperModule.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "TextureResource.h"
#include "YJJWave.h"

FString FYJJTextureLoader::ArtDir()
{
	return FPaths::ProjectContentDir() / ArtFolder;
}

void FYJJTextureLoader::Downsample(const TArray64<uint8>& Source, int32 Width, int32 Height, TArray64<uint8>& Out)
{
	const int32 OutW = FMath::Max(Width / MipScale, 1);
	const int32 OutH = FMath::Max(Height / MipScale, 1);
	Out.SetNumUninitialized(static_cast<int64>(OutW) * OutH * BytesPerPixel);
	for (int32 Y = 0; Y < OutH; ++Y)
	{
		for (int32 X = 0; X < OutW; ++X)
		{
			float Sum[BytesPerPixel] = { 0.f, 0.f, 0.f, 0.f };
			for (int32 Sample = 0; Sample < SamplesPerTexel; ++Sample)
			{
				const int32 SX = FMath::Min(X * MipScale + (Sample & 1), Width - 1);
				const int32 SY = FMath::Min(Y * MipScale + (Sample >> 1), Height - 1);
				const uint8* Texel = &Source[(static_cast<int64>(SY) * Width + SX) * BytesPerPixel];
				const float Alpha = Texel[AlphaChannel] / MaxByte;
				for (int32 Channel = 0; Channel < ColorChannels; ++Channel)
				{
					Sum[Channel] += Texel[Channel] * Alpha;
				}
				Sum[AlphaChannel] += Alpha;
			}
			uint8* Dest = &Out[(static_cast<int64>(Y) * OutW + X) * BytesPerPixel];
			for (int32 Channel = 0; Channel < ColorChannels; ++Channel)
			{
				Dest[Channel] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Sum[AlphaChannel] > 0.f ? Sum[Channel] / Sum[AlphaChannel] : 0.f), 0, MAX_uint8));
			}
			Dest[AlphaChannel] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Sum[AlphaChannel] / SamplesPerTexel * MaxByte), 0, MAX_uint8));
		}
	}
}

void FYJJTextureLoader::PrepareDecoders()
{
	// 모듈 올리기는 게임 스레드에서만 된다: 백그라운드 Decode 가 이미 올라간 모듈을 쓰게 미리
	FModuleManager::LoadModuleChecked<IImageWrapperModule>(ImageWrapperModuleName);
}

FYJJDecodedArt FYJJTextureLoader::Decode(const FString& FileName, bool bMips)
{
	FYJJDecodedArt Art;
	Art.FileName = FileName;
	Art.bMips = bMips;
	const FString Path = ArtDir() / FileName;
	// 압축본(.dds)이 원본 PNG 보다 새것이면 그대로 올린다 (PNG 가 없어도)
	const FString DdsPath = FPaths::ChangeExtension(Path, DdsExtension);
	IFileManager& Files = IFileManager::Get();
	if (Files.FileExists(*DdsPath))
	{
		if (Files.GetTimeStamp(*DdsPath) >= Files.GetTimeStamp(*Path) && ReadDds(DdsPath, bMips, Art))
		{
			return Art;
		}
		UE_LOG(LogYJJWave, Warning, TEXT("[Art] %s 압축본이 낡았거나 읽지 못해 PNG 를 쓴다 (python Tools/Art/compress_art.py %s)"), *DdsPath, *FileName);
	}
	FImage Image;
	if (!FImageUtils::LoadImage(*Path, Image))
	{
		UE_LOG(LogYJJWave, Error, TEXT("[Art] %s 를 읽지 못했다 (python Tools/Art/generate_art.py 로 만든다)"), *Path);
		return Art;
	}
	Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	Art.Width = Image.SizeX;
	Art.Height = Image.SizeY;
	Art.Levels.Add(MoveTemp(Image.RawData));
	if (bMips)
	{
		int32 Width = Art.Width;
		int32 Height = Art.Height;
		while (Width > 1 || Height > 1)
		{
			TArray64<uint8> Smaller;
			Downsample(Art.Levels.Last(), Width, Height, Smaller);
			Width = FMath::Max(Width / MipScale, 1);
			Height = FMath::Max(Height / MipScale, 1);
			Art.Levels.Add(MoveTemp(Smaller));
		}
	}
	return Art;
}

UTexture2D* FYJJTextureLoader::MakeTexture(FYJJDecodedArt&& Art)
{
	check(IsInGameThread());
	if (!Art.IsValid())
	{
		return nullptr;
	}
	UTexture2D* Texture = UTexture2D::CreateTransient(Art.Width, Art.Height, Art.Format, FName(*FPaths::GetBaseFilename(Art.FileName)), Art.Levels[0]);
	if (!Texture)
	{
		return nullptr;
	}
	FTexturePlatformData* Platform = Texture->GetPlatformData();
	int32 Width = Art.Width;
	int32 Height = Art.Height;
	for (int32 Level = 1; Level < Art.Levels.Num(); ++Level)
	{
		Width = FMath::Max(Width / MipScale, 1);
		Height = FMath::Max(Height / MipScale, 1);
		FTexture2DMipMap* Mip = new FTexture2DMipMap(Width, Height, 1);
		Platform->Mips.Add(Mip);
		Mip->BulkData.Lock(LOCK_READ_WRITE);
		void* Dest = Mip->BulkData.Realloc(Art.Levels[Level].Num());
		FMemory::Memcpy(Dest, Art.Levels[Level].GetData(), Art.Levels[Level].Num());
		Mip->BulkData.Unlock();
	}
	Texture->SRGB = true;
	Texture->Filter = Art.bMips ? TF_Trilinear : TF_Bilinear;
	Texture->LODGroup = TEXTUREGROUP_UI;
	Texture->NeverStream = true;
	Texture->UpdateResource();
	return Texture;
}

int64 FYJJTextureLoader::LevelBytes(EPixelFormat Format, int32 Width, int32 Height)
{
	const FPixelFormatInfo& Info = GPixelFormats[Format];
	return static_cast<int64>(FMath::DivideAndRoundUp(Width, Info.BlockSizeX)) * FMath::DivideAndRoundUp(Height, Info.BlockSizeY) * Info.BlockBytes;
}

bool FYJJTextureLoader::ReadDds(const FString& Path, bool bMips, FYJJDecodedArt& Out)
{
	TArray64<uint8> File;
	if (!FFileHelper::LoadFileToArray(File, *Path) || File.Num() < DdsDataOffset)
	{
		return false;
	}
	const auto Read32 = [&File](int32 Offset) { uint32 Value = 0; FMemory::Memcpy(&Value, File.GetData() + Offset, sizeof(Value)); return Value; };
	const uint32 Dxgi = Read32(DdsDxgiFormatOffset);
	if (Read32(0) != DdsMagic || Read32(DdsFourCCOffset) != DdsFourCCDX10 || (Dxgi != DxgiBC7 && Dxgi != DxgiBC7Srgb))
	{
		return false;
	}
	const int32 Width = static_cast<int32>(Read32(DdsWidthOffset));
	const int32 Height = static_cast<int32>(Read32(DdsHeightOffset));
	const int32 FileMips = FMath::Max(static_cast<int32>(Read32(DdsMipCountOffset)), 1);
	const int32 UseMips = bMips ? FileMips : 1;
	Out.Format = PF_BC7;
	Out.Width = Width;
	Out.Height = Height;
	Out.Levels.Reset();
	int64 Offset = DdsDataOffset;
	int32 LevelW = Width;
	int32 LevelH = Height;
	for (int32 Level = 0; Level < UseMips; ++Level)
	{
		const int64 Bytes = LevelBytes(PF_BC7, LevelW, LevelH);
		if (Offset + Bytes > File.Num())
		{
			Out.Levels.Reset();
			return false;
		}
		Out.Levels.Emplace(File.GetData() + Offset, Bytes);
		Offset += Bytes;
		LevelW = FMath::Max(LevelW / MipScale, 1);
		LevelH = FMath::Max(LevelH / MipScale, 1);
	}
	return true;
}

UTexture2D* FYJJTextureLoader::Load(const FString& FileName, bool bMips)
{
	return MakeTexture(Decode(FileName, bMips));
}

TArray<UTexture2D*> FYJJTextureLoader::LoadMany(TConstArrayView<FString> FileNames, bool bMips)
{
	PrepareDecoders();
	TArray<FYJJDecodedArt> Decoded;
	Decoded.SetNum(FileNames.Num());
	ParallelFor(FileNames.Num(), [&](int32 Index)
	{
		Decoded[Index] = Decode(FileNames[Index], bMips);
	});
	TArray<UTexture2D*> Textures;
	for (FYJJDecodedArt& Art : Decoded)
	{
		Textures.Add(MakeTexture(MoveTemp(Art)));
	}
	return Textures;
}

int64 FYJJTextureLoader::MemoryBytes(const UTexture2D* Texture)
{
	const FTexturePlatformData* Platform = Texture ? Texture->GetPlatformData() : nullptr;
	if (!Platform)
	{
		return 0;
	}
	int64 Bytes = 0;
	for (const FTexture2DMipMap& Mip : Platform->Mips)
	{
		Bytes += LevelBytes(Platform->PixelFormat, Mip.SizeX, Mip.SizeY);
	}
	return Bytes;
}
