#include "Player/YJJWavePlayerController.h"
#include "InputKeyEventArgs.h"
#include "UI/YJJWaveHUD.h"
#include "Data/YJJGameData.h"

AYJJWavePlayerController::AYJJWavePlayerController()
{
	bShowMouseCursor = true;
}

void AYJJWavePlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
	}
}

AYJJWaveHUD* AYJJWavePlayerController::WaveHUD() const
{
	return Cast<AYJJWaveHUD>(GetHUD());
}

void AYJJWavePlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (AYJJWaveHUD* HUD = WaveHUD())
	{
		// WASD 로 시점 이동 (누르고 있는 동안), 화살표·오른쪽 스틱으로 영웅 조종
		FVector2f Pan = FVector2f::ZeroVector;
		Pan.X += IsInputKeyDown(EKeys::D) ? 1.f : 0.f;
		Pan.X -= IsInputKeyDown(EKeys::A) ? 1.f : 0.f;
		Pan.Y += IsInputKeyDown(EKeys::S) ? 1.f : 0.f;
		Pan.Y -= IsInputKeyDown(EKeys::W) ? 1.f : 0.f;
		HUD->SetPanInput(Pan);
		FVector2f Stick(GetInputAnalogKeyState(EKeys::Gamepad_RightX), -GetInputAnalogKeyState(EKeys::Gamepad_RightY));
		Stick = Stick.Size() > StickDead ? Stick : FVector2f::ZeroVector;
		Stick.X += IsInputKeyDown(EKeys::Right) ? 1.f : 0.f;
		Stick.X -= IsInputKeyDown(EKeys::Left) ? 1.f : 0.f;
		Stick.Y += IsInputKeyDown(EKeys::Down) ? 1.f : 0.f;
		Stick.Y -= IsInputKeyDown(EKeys::Up) ? 1.f : 0.f;
		HUD->SteerHero(Stick);
		// 터치를 한 번 쓴 뒤라도 마우스가 움직이면 다시 마우스 자리로
		float MouseX = 0.f;
		float MouseY = 0.f;
		if (Touches.Num() == 0 && GetMousePosition(MouseX, MouseY))
		{
			const FVector2f Mouse(MouseX, MouseY);
			if (!Mouse.Equals(LastMouse))
			{
				HUD->SetPadInput(false);
				if (HUD->UsingTouchPointer())
				{
					HUD->ClearTouchPointer();
				}
			}
			LastMouse = Mouse;
		}
	}
}

float AYJJWavePlayerController::TouchSpread(FVector2f& OutMid) const
{
	TArray<FVector2f> Points;
	Touches.GenerateValueArray(Points);
	if (Points.Num() < PinchFingers)
	{
		OutMid = Points.Num() > 0 ? Points[0] : FVector2f::ZeroVector;
		return 0.f;
	}
	OutMid = (Points[0] + Points[1]) * Half;
	return FVector2f::Distance(Points[0], Points[1]);
}

bool AYJJWavePlayerController::InputTouch(const FTouchId TouchId, const ETouchType::Type Type, const FVector2D& TouchLocation, const float Force, const uint64 Timestamp)
{
	AYJJWaveHUD* HUD = WaveHUD();
	if (!HUD)
	{
		return Super::InputTouch(TouchId, Type, TouchLocation, Force, Timestamp);
	}
	const FVector2f Where(TouchLocation.X, TouchLocation.Y);
	FVector2f Mid;
	if (Type == ETouchType::Began)
	{
		Touches.Add(TouchId, Where);
		if (Touches.Num() == 1)
		{
			HUD->SetTouchPointer(Where);
			HUD->HandleMouseDown(false);
		}
		else if (Touches.Num() == PinchFingers)
		{
			// 두 번째 손가락: 클릭은 취소하고 확대 시작
			HUD->CancelPointer();
			PinchStartDist = FMath::Max(TouchSpread(Mid), YJJData::Layout().PinchMinPixels);
			HUD->PinchBegin(Mid);
		}
	}
	else if (Type == ETouchType::Moved)
	{
		if (FVector2f* Found = Touches.Find(TouchId))
		{
			*Found = Where;
		}
		if (Touches.Num() == 1)
		{
			HUD->SetTouchPointer(Where);
		}
		else if (Touches.Num() >= PinchFingers)
		{
			const float Spread = TouchSpread(Mid);
			HUD->PinchUpdate(Spread / FMath::Max(PinchStartDist, KINDA_SMALL_NUMBER), Mid);
		}
	}
	else if (Type == ETouchType::Ended)
	{
		const bool bSingle = Touches.Num() == 1;
		Touches.Remove(TouchId);
		if (bSingle)
		{
			HUD->SetTouchPointer(Where);
			HUD->HandleMouseUp(false);
		}
		else if (Touches.Num() >= PinchFingers)
		{
			// 셋 이상에서 하나를 뗐다: 남은 둘로 다시 시작
			PinchStartDist = FMath::Max(TouchSpread(Mid), YJJData::Layout().PinchMinPixels);
			HUD->PinchBegin(Mid);
		}
	}
	return true;
}

bool AYJJWavePlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (AYJJWaveHUD* HUD = WaveHUD())
	{
		const bool bPressed = Params.Event == IE_Pressed || Params.Event == IE_DoubleClick;
		// 마지막에 쓴 입력 장치: 패드 버튼을 누르면 패드, 마우스를 누르면 마우스 (금테 포커스를 보일지 정한다)
		if (bPressed && Params.Key.IsGamepadKey())
		{
			HUD->SetPadInput(true);
		}
		else if (Params.Key.IsMouseButton())
		{
			HUD->SetPadInput(false);
		}
		if (Params.Key.IsMouseButton() && Touches.Num() == 0)
		{
			HUD->ClearTouchPointer();
		}
		if (Params.Key == EKeys::LeftMouseButton || Params.Key == EKeys::RightMouseButton)
		{
			const bool bRight = Params.Key == EKeys::RightMouseButton;
			if (bPressed)
			{
				HUD->HandleMouseDown(bRight);
			}
			else if (Params.Event == IE_Released)
			{
				HUD->HandleMouseUp(bRight);
			}
		}
		else if (Params.Key == EKeys::MouseScrollUp && bPressed)
		{
			HUD->HandleWheel(1.f);
		}
		else if (Params.Key == EKeys::MouseScrollDown && bPressed)
		{
			HUD->HandleWheel(-1.f);
		}
		else if (Params.Event == IE_Pressed)
		{
			HUD->HandleKey(Params.Key);
		}
	}
	return Super::InputKey(Params);
}
