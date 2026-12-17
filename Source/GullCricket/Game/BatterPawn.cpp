#include "Game/BatterPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Flight/Batting.h"
#include "Flight/BoxGeometry.h"
#include "Game/ShapeBuilder.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace
{
	using GullShapes::EShape;

	const FRotator StanceRotation(-25.f, 0.f, 12.f);
	const FRotator BackliftRotation(-120.f, 0.f, 12.f);
	const FRotator CarryRotation(35.f, 0.f, 0.f);
}

ABatterPawn::ABatterPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetRelativeLocationAndRotation(FVector(-560.f, 25.f, 300.f), FRotator(-11.f, 0.f, 0.f));
	Camera->SetFieldOfView(62.f);

	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot"));
	BodyRoot->SetupAttachment(Root);

	// A right-hander stands on the leg side of the ball, side-on.
	const FVector Feet(GullBox::ContactX - 25.f, -62.f, 0.f);
	Body.Add(GullShapes::Add(this, BodyRoot, TEXT("Torso"), EShape::Cylinder, FVector(42.f, 32.f, 60.f), Feet + FVector(0.f, 4.f, 112.f), FRotator(0.f, 0.f, 12.f)));
	Body.Add(GullShapes::Add(this, BodyRoot, TEXT("Head"), EShape::Sphere, FVector(27.f), Feet + FVector(0.f, 14.f, 158.f)));
	Body.Add(GullShapes::Add(this, BodyRoot, TEXT("LegFront"), EShape::Cylinder, FVector(19.f, 19.f, 86.f), Feet + FVector(20.f, 0.f, 43.f)));
	Body.Add(GullShapes::Add(this, BodyRoot, TEXT("LegBack"), EShape::Cylinder, FVector(19.f, 19.f, 86.f), Feet + FVector(-20.f, 0.f, 43.f)));

	Hands = CreateDefaultSubobject<USceneComponent>(TEXT("Hands"));
	Hands->SetupAttachment(BodyRoot);
	Hands->SetRelativeLocation(Feet + FVector(8.f, 42.f, 98.f));
	Hands->SetRelativeRotation(StanceRotation);
	Body.Add(GullShapes::Add(this, Hands, TEXT("Blade"), EShape::Cube, FVector(5.f, 11.f, 58.f), FVector(0.f, 0.f, -52.f)));
	Body.Add(GullShapes::Add(this, Hands, TEXT("Handle"), EShape::Cylinder, FVector(4.f, 4.f, 30.f), FVector(0.f, 0.f, -10.f)));

	AimPivot = CreateDefaultSubobject<USceneComponent>(TEXT("AimPivot"));
	AimPivot->SetupAttachment(Root);
	AimPivot->SetRelativeLocation(FVector(GullBox::ContactX, 0.f, 1.6f));
	AimArrow = GullShapes::Add(this, AimPivot, TEXT("AimArrow"), EShape::Cube, FVector(170.f, 9.f, 0.6f), FVector(235.f, 0.f, 0.f));
	AimArrow->SetCastShadow(false);
}

void ABatterPawn::BeginPlay()
{
	Super::BeginPlay();
	const FLinearColor Helmet(0.02f, 0.06f, 0.25f);
	const FLinearColor Pads(0.8f, 0.8f, 0.78f);
	const FLinearColor Willow(0.75f, 0.55f, 0.3f);
	const FLinearColor Grip(0.05f, 0.05f, 0.05f);
	const FLinearColor Colors[] = { FLinearColor::White, Helmet, Pads, Pads, Willow, Grip };
	for (int32 Index = 0; Index < Body.Num(); ++Index)
	{
		GullShapes::Paint(Body[Index], Colors[Index]);
	}
	GullShapes::Paint(AimArrow, FLinearColor(1.f, 0.9f, 0.2f), 0.8f);
}

void ABatterPawn::CreateControls()
{
	if (Controls)
	{
		return;
	}

	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};
	AimAction = MakeAction(TEXT("IA_Aim"), EInputActionValueType::Axis2D);
	PlayAction = MakeAction(TEXT("IA_Play"), EInputActionValueType::Boolean);
	PlayLoftedAction = MakeAction(TEXT("IA_PlayLofted"), EInputActionValueType::Boolean);
	LoftAction = MakeAction(TEXT("IA_Loft"), EInputActionValueType::Boolean);
	RestartAction = MakeAction(TEXT("IA_Restart"), EInputActionValueType::Boolean);
	BatFirstAction = MakeAction(TEXT("IA_BatFirst"), EInputActionValueType::Boolean);
	BowlFirstAction = MakeAction(TEXT("IA_BowlFirst"), EInputActionValueType::Boolean);
	SkipAction = MakeAction(TEXT("IA_Skip"), EInputActionValueType::Boolean);
	SendBackAction = MakeAction(TEXT("IA_SendBack"), EInputActionValueType::Boolean);
	Controls = NewObject<UInputMappingContext>(this, TEXT("IMC_Batting"));

	auto MapAim = [this](const FKey& Key, bool bVertical, bool bNegative)
	{
		FEnhancedActionKeyMapping& Mapping = Controls->MapKey(AimAction, Key);
		if (bVertical)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
		}
		if (bNegative)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(this));
		}
	};
	MapAim(EKeys::W, true, false);
	MapAim(EKeys::S, true, true);
	MapAim(EKeys::D, false, false);
	MapAim(EKeys::A, false, true);
	MapAim(EKeys::Up, true, false);
	MapAim(EKeys::Down, true, true);
	MapAim(EKeys::Right, false, false);
	MapAim(EKeys::Left, false, true);
	Controls->MapKey(AimAction, EKeys::Gamepad_Left2D);

	for (const FKey& Key : { EKeys::SpaceBar, EKeys::LeftMouseButton, EKeys::Gamepad_FaceButton_Bottom })
	{
		Controls->MapKey(PlayAction, Key);
	}
	for (const FKey& Key : { EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Right })
	{
		Controls->MapKey(PlayLoftedAction, Key);
	}
	Controls->MapKey(LoftAction, EKeys::LeftShift);
	Controls->MapKey(LoftAction, EKeys::RightShift);
	Controls->MapKey(RestartAction, EKeys::R);
	Controls->MapKey(RestartAction, EKeys::Gamepad_FaceButton_Top);
	Controls->MapKey(BatFirstAction, EKeys::One);
	Controls->MapKey(BatFirstAction, EKeys::Gamepad_DPad_Left);
	Controls->MapKey(BowlFirstAction, EKeys::Two);
	Controls->MapKey(BowlFirstAction, EKeys::Gamepad_DPad_Right);
	Controls->MapKey(SendBackAction, EKeys::Q);
	Controls->MapKey(SendBackAction, EKeys::Gamepad_FaceButton_Left);
	Controls->MapKey(SkipAction, EKeys::Enter);
	Controls->MapKey(SkipAction, EKeys::Gamepad_Special_Right);
}

void ABatterPawn::PawnClientRestart()
{
	Super::PawnClientRestart();
	CreateControls();

	APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player)
	{
		return;
	}
	Player->SetInputMode(FInputModeGameOnly());
	Player->bShowMouseCursor = false;
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()))
	{
		Input->ClearAllMappings();
		Input->AddMappingContext(Controls, 0);
	}
}

void ABatterPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	CreateControls();

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	Input->BindAction(AimAction, ETriggerEvent::Triggered, this, &ABatterPawn::HandleAim);
	Input->BindAction(AimAction, ETriggerEvent::Completed, this, &ABatterPawn::HandleAimReleased);
	Input->BindAction(PlayAction, ETriggerEvent::Started, this, &ABatterPawn::HandlePlay);
	Input->BindAction(PlayLoftedAction, ETriggerEvent::Started, this, &ABatterPawn::HandlePlayLofted);
	Input->BindAction(LoftAction, ETriggerEvent::Triggered, this, &ABatterPawn::HandleLoftHeld);
	Input->BindAction(LoftAction, ETriggerEvent::Completed, this, &ABatterPawn::HandleLoftHeld);
	Input->BindAction(RestartAction, ETriggerEvent::Started, this, &ABatterPawn::HandleRestart);
	Input->BindAction(BatFirstAction, ETriggerEvent::Started, this, &ABatterPawn::HandleBatFirst);
	Input->BindAction(BowlFirstAction, ETriggerEvent::Started, this, &ABatterPawn::HandleBowlFirst);
	Input->BindAction(SkipAction, ETriggerEvent::Started, this, &ABatterPawn::HandleSkip);
	Input->BindAction(SendBackAction, ETriggerEvent::Started, this, &ABatterPawn::HandleSendBack);
}

void ABatterPawn::HandleAim(const FInputActionValue& Value)
{
	Aim = Value.Get<FVector2D>().GetClampedToMaxSize(1.0);
}

void ABatterPawn::HandleAimReleased()
{
	Aim = FVector2D::ZeroVector;
}

void ABatterPawn::ReadHeldControls()
{
	const APlayerController* Player = Cast<APlayerController>(GetController());
	const UEnhancedInputLocalPlayerSubsystem* Input = Player ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()) : nullptr;
	if (const UEnhancedPlayerInput* Keys = Input ? Input->GetPlayerInput() : nullptr)
	{
		Aim = Keys->GetActionValue(AimAction).Get<FVector2D>().GetClampedToMaxSize(1.0);
		bLoftHeld = Keys->GetActionValue(LoftAction).Get<bool>();
	}
}

void ABatterPawn::HandlePlay()
{
	ReadHeldControls();
	OnSwing.ExecuteIfBound(Aim, bLoftHeld);
}

void ABatterPawn::HandlePlayLofted()
{
	ReadHeldControls();
	OnSwing.ExecuteIfBound(Aim, true);
}

void ABatterPawn::HandleLoftHeld(const FInputActionValue& Value)
{
	bLoftHeld = Value.Get<bool>();
}

void ABatterPawn::HandleRestart()
{
	OnRestart.ExecuteIfBound();
}

void ABatterPawn::HandleBatFirst()
{
	OnChoice.ExecuteIfBound(true);
}

void ABatterPawn::HandleBowlFirst()
{
	OnChoice.ExecuteIfBound(false);
}

void ABatterPawn::HandleSkip()
{
	OnSkip.ExecuteIfBound();
}

bool ABatterPawn::IsAtHome() const
{
	return BodyRoot->GetRelativeLocation().IsNearlyZero(1.f);
}

void ABatterPawn::HandleSendBack()
{
	OnSendBack.ExecuteIfBound();
}

void ABatterPawn::RunTo(float X, bool bRunning)
{
	BodyRoot->SetRelativeLocation(FVector(X - (GullBox::ContactX - 25.f), 0.f, 0.f));
	const float Stride = bRunning ? FMath::Sin(GetWorld()->GetTimeSeconds() * 16.f) * 35.f : 0.f;
	if (bRunning)
	{
		// The shot is over, so carry the bat low.
		SwingTime = -1.f;
		Hands->SetRelativeRotation(CarryRotation);
	}
	// The legs are the third and fourth parts of the body.
	Body[2]->SetRelativeRotation(FRotator(Stride, 0.f, 0.f));
	Body[3]->SetRelativeRotation(FRotator(-Stride, 0.f, 0.f));
}

void ABatterPawn::SetShirt(const FLinearColor& Color)
{
	GullShapes::Paint(Body[0], Color);
}

void ABatterPawn::ShowAim(bool bShow)
{
	AimArrow->SetVisibility(bShow);
}

void ABatterPawn::PlaySwing(const FVector2D& InAim, bool bLofted, float LeadSeconds)
{
	SwingTime = 0.f;
	SwingLead = FMath::Max(LeadSeconds, 0.01f);
	SwingYaw = FMath::Clamp(FBattingModel::AimToAngle(InAim), -100.f, 100.f);
	bSwingLofted = bLofted;
}

void ABatterPawn::ResetStance()
{
	SwingTime = -1.f;
	Hands->SetRelativeRotation(StanceRotation);
	RunTo(GullBox::ContactX - 25.f, false);
}

void ABatterPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AimPivot->SetRelativeRotation(FRotator(0.f, FBattingModel::AimToAngle(Aim), 0.f));

	if (SwingTime < 0.f)
	{
		return;
	}
	SwingTime += DeltaSeconds;

	// Back, down through the ball at SwingLead, then up into the follow-through.
	const float Backlift = SwingLead * 0.4f;
	const FRotator Finish(bSwingLofted ? 150.f : 95.f, SwingYaw * 0.6f, 0.f);
	const FRotator Contact(8.f, SwingYaw * 0.5f, 0.f);
	FRotator Pose;
	if (SwingTime < Backlift)
	{
		Pose = FMath::Lerp(StanceRotation, BackliftRotation, SwingTime / Backlift);
	}
	else if (SwingTime < SwingLead)
	{
		Pose = FMath::Lerp(BackliftRotation, Contact, (SwingTime - Backlift) / (SwingLead - Backlift));
	}
	else
	{
		Pose = FMath::Lerp(Contact, Finish, FMath::InterpEaseOut(0.f, 1.f, FMath::Min((SwingTime - SwingLead) / 0.25f, 1.f), 2.f));
	}
	Hands->SetRelativeRotation(Pose);
}
