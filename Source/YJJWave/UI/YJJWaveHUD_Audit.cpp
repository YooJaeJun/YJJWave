// UI 검사: 스크린샷과 같은 프레임에 그린 판·글자·그림의 화면 사각형과 도트 크기를 JSON 으로 남긴다.
// Tools/Check/audit_ui.py 가 튀어나옴·여백·간격·가운데 정렬·도트 배율을 검사한다.
#include "UI/YJJWaveHUD.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "YJJWave.h"

void AYJJWaveHUD::AuditAdd(EYJJAuditKind Kind, const FVector2f& TopLeft, const FVector2f& Size) const
{
	FYJJAuditItem& Item = AuditItems.AddDefaulted_GetRef();
	Item.Kind = Kind;
	Item.Min = FVector2f(FMath::Min(TopLeft.X, TopLeft.X + Size.X), FMath::Min(TopLeft.Y, TopLeft.Y + Size.Y));
	Item.Max = FVector2f(FMath::Max(TopLeft.X, TopLeft.X + Size.X), FMath::Max(TopLeft.Y, TopLeft.Y + Size.Y));
	Item.bWorld = bAuditWorld;
}

void AYJJWaveHUD::AuditUnit(const FYJJUnitDef& Def, const FVector4f& Rect, float CellPixels, float Dot, bool bWorld) const
{
	// 전장 유닛은 종류마다 하나만 (수만 마리를 다 적지 않는다)
	if (AuditUnitsSeen.Contains(Def.Id))
	{
		return;
	}
	AuditUnitsSeen.Add(Def.Id);
	const FVector2f Size(Rect.Z * Twice, Rect.W * Twice);
	AuditAdd(EYJJAuditKind::Unit, FVector2f(Rect.X, Rect.Y) - Size * Half, Size);
	FYJJAuditItem& Item = AuditItems.Last();
	Item.Name = Def.Id;
	Item.DotPx = Size.X / FMath::Max(CellPixels / FMath::Max(Dot, 1.f), 1.f);
	Item.bWorld = bWorld;
}

void AYJJWaveHUD::WriteAudit()
{
	static const TCHAR* const KindNames[] = { TEXT("panel"), TEXT("box"), TEXT("quad"), TEXT("text"), TEXT("unit") };
	auto Pair = [](const FVector2f& V)
	{
		return TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(V.X), MakeShared<FJsonValueNumber>(V.Y) };
	};
	TArray<TSharedPtr<FJsonValue>> Items;
	Items.Reserve(AuditItems.Num());
	for (const FYJJAuditItem& Item : AuditItems)
	{
		const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
		Object->SetStringField(TEXT("k"), KindNames[static_cast<int32>(Item.Kind)]);
		Object->SetArrayField(TEXT("min"), Pair(Item.Min));
		Object->SetArrayField(TEXT("max"), Pair(Item.Max));
		if (!Item.Name.IsNone())
		{
			Object->SetStringField(TEXT("name"), Item.Name.ToString());
		}
		if (!Item.TexelPx.IsZero())
		{
			Object->SetArrayField(TEXT("texel"), Pair(Item.TexelPx));
			Object->SetArrayField(TEXT("uv"), Pair(Item.UV0));
		}
		if (Item.DotPx > 0.f)
		{
			Object->SetNumberField(TEXT("dot"), Item.DotPx);
		}
		if (Item.bPoint)
		{
			Object->SetBoolField(TEXT("point"), true);
		}
		if (Item.bWorld)
		{
			Object->SetBoolField(TEXT("world"), true);
		}
		if (Item.AlignX >= 0.f)
		{
			Object->SetNumberField(TEXT("align"), Item.AlignX);
		}
		if (Item.Cell != INDEX_NONE)
		{
			Object->SetNumberField(TEXT("cell"), Item.Cell);
		}
		if (!Item.Text.IsEmpty())
		{
			Object->SetStringField(TEXT("text"), Item.Text);
		}
		Items.Add(MakeShared<FJsonValueObject>(Object));
	}
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetArrayField(TEXT("screen"), Pair(ScreenSize));
	Root->SetNumberField(TEXT("scale"), ViewScale);
	Root->SetArrayField(TEXT("items"), Items);
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
	FJsonSerializer::Serialize(Root, Writer);
	FFileHelper::SaveStringToFile(Out, *AuditPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogYJJWave, Display, TEXT("[Run] UI 검사 기록 %s (%d개)"), *AuditPath, AuditItems.Num());
	AuditItems.Reset();
}
