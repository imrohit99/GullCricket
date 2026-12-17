#include "Game/BatterPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Batting.h"
#include "Flight/BoxGeometry.h"
#include "Game/CricketerBody.h"
#include "Game/ShapeBuilder.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace
{
	/** A right-hander stands on the leg side of the ball, side-on. */
	const FVector StanceFeet(GullBox::ContactX - 25.f, -66.f, 0.f);

	/** Where the hands are, from the feet, and how the bat is turned. */
	struct FGrip
	{
		FVector Hands;
		FRotator Bat;
	};
	const FGrip Stance = { FVector(4.f, 38.f, 86.f), FRotator(-26.f, 0.f, 4.f) };
	const FGrip Backlift = { FVector(-30.f, 30.f, 112.f), FRotator(-150.f, 0.f, 12.f) };

	FGrip Blend(const FGrip& A, const FGrip& B, float Alpha)
	{
		return { FMath::Lerp(A.Hands, B.Hands, Alpha), FMath::Lerp(A.Bat, B.Bat, Alpha) };
	}
}

ABatterPawn::ABatterPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	LookFromBowlersEnd(false);

	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot"));
	BodyRoot->SetupAttachment(Root);
	BodyRoot->SetRelativeLocation(StanceFeet);
	Body = CreateDefaultSubobject<UCricketerBody>(TEXT("Body"));
	Body->SetupAttachment(BodyRoot);
	// Side-on, facing the off side.
	Body->SetRelativeRotation(FRotator::ZeroRotator);
	Body->BuildParts(this, true, 1 + 2);

	AimPivot = CreateDefaultSubobject<USceneComponent>(TEXT("AimPivot"));
	AimPivot->SetupAttachment(Root);
	AimPivot->SetRelativeLocation(FVector(GullBox::ContactX, 0.f, 1.6f));
	AimArrow = GullShapes::Add(this, AimPivot, TEXT("AimArrow"), GullShapes::EShape::Cube, FVector(170.f, 9.f, 0.6f), FVector(235.f, 0.f, 0.f));
	AimArrow->SetCastShadow(false);
}

void ABatterPawn::LookFromBowlersEnd(bool bBowlersEnd)
{
	if (bBowlersEnd)
	{
		Camera->SetRelativeLocationAndRotation(FVector(2360.f, 20.f, 350.f), FRotator(-10.f, 180.f, 0.f));
		Camera->SetFieldOfView(50.f);
	}
	else
	{
		Camera->SetRelativeLocationAndRotation(FVector(-560.f, 25.f, 300.f), FRotator(-11.f, 0.f, 0.f));
		Camera->SetFieldOfView(62.f);
	}
}

void ABatterPawn::Wear(const FTeamKit& Kit)
{
	Body->Wear(Kit);
	GullShapes::Paint(AimArrow, FLinearColor(1.f, 0.8f, 0.1f), 0.5f);
}

void ABatterPawn::ShowAim(bool bShow)
{
	AimArrow->SetVisibility(bShow);
}

void ABatterPawn::CreateControls()
{
	if (Controls)
	{
		return;
	}

	auto MakeAction = [this](const FString& Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, FName(*Name));
		Action->ValueType = Type;
		Action->bTriggerWhenPaused = true;
		return Action;
	};
	Controls = NewObject<UInputMappingContext>(this, TEXT("IMC_GullCricket"));
	AimAction = MakeAction(TEXT("IA_Aim"), EInputActionValueType::Axis2D);
	LoftAction = MakeAction(TEXT("IA_Loft"), EInputActionValueType::Boolean);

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
	Controls->MapKey(LoftAction, EKeys::LeftShift);
	Controls->MapKey(LoftAction, EKeys::RightShift);

	// In the same order as EGullCommand.
	const TArray<TArray<FKey>> Keys = {
		{ EKeys::SpaceBar, EKeys::LeftMouseButton, EKeys::Gamepad_FaceButton_Bottom },
		{ EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Right },
		{ EKeys::Q, EKeys::Gamepad_FaceButton_Left },
		{ EKeys::Enter, EKeys::Gamepad_Special_Left },
		{ EKeys::R, EKeys::Gamepad_FaceButton_Top },
		{ EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right },
		{ EKeys::One, EKeys::Gamepad_LeftShoulder },
		{ EKeys::Two, EKeys::Gamepad_RightShoulder },
		{ EKeys::Three, EKeys::Gamepad_LeftTrigger },
		{ EKeys::Four, EKeys::Gamepad_RightTrigger },
		{ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up },
		{ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down },
		{ EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left },
		{ EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right },
	};
	for (int32 Index = 0; Index < Keys.Num(); ++Index)
	{
		UInputAction* Action = MakeAction(FString::Printf(TEXT("IA_Command%d"), Index), EInputActionValueType::Boolean);
		CommandActions.Add(Action);
		for (const FKey& Key : Keys[Index])
		{
			Controls->MapKey(Action, Key);
		}
	}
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
	for (int32 Index = 0; Index < CommandActions.Num(); ++Index)
	{
		Input->BindAction(CommandActions[Index], ETriggerEvent::Started, this, &ABatterPawn::HandleCommand, static_cast<EGullCommand>(Index));
	}
}

FVector2D ABatterPawn::ReadAim() const
{
	const APlayerController* Player = Cast<APlayerController>(GetController());
	const UEnhancedInputLocalPlayerSubsystem* Input = Player ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()) : nullptr;
	const UEnhancedPlayerInput* Keys = Input ? Input->GetPlayerInput() : nullptr;
	return Keys ? Keys->GetActionValue(AimAction).Get<FVector2D>().GetClampedToMaxSize(1.0) : FVector2D::ZeroVector;
}

void ABatterPawn::HandleCommand(EGullCommand Command)
{
	if (Command == EGullCommand::Hit)
	{
		// Read the loft key now, so it counts even when both are pressed in the same frame.
		const APlayerController* Player = Cast<APlayerController>(GetController());
		const UEnhancedInputLocalPlayerSubsystem* Input = Player ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()) : nullptr;
		const UEnhancedPlayerInput* Keys = Input ? Input->GetPlayerInput() : nullptr;
		if (Keys && Keys->GetActionValue(LoftAction).Get<bool>())
		{
			Command = EGullCommand::HitLofted;
		}
	}
	OnCommand.ExecuteIfBound(Command);
}

bool ABatterPawn::IsAtHome() const
{
	return BodyRoot->GetRelativeLocation().Equals(StanceFeet, 1.f);
}

void ABatterPawn::RunTo(float X, bool bRunning)
{
	if (bRunning && FMath::Abs(X - LastX) > 0.1f)
	{
		RunFacing = X > LastX ? -90.f : 90.f;
	}
	LastX = X;
	bRunningNow = bRunning;
	if (bRunning)
	{
		SwingTime = -1.f;
	}
	BodyRoot->SetRelativeLocation(FVector(X, StanceFeet.Y, 0.f));
}

void ABatterPawn::ResetStance()
{
	SwingTime = -1.f;
	bRunningNow = false;
	Running = 0.f;
	LastX = StanceFeet.X;
	BodyRoot->SetRelativeLocation(StanceFeet);
}

void ABatterPawn::PlaySwing(const FVector2D& InAim, bool bLofted, float LeadSeconds)
{
	SwingTime = 0.f;
	SwingLead = FMath::Max(LeadSeconds, 0.01f);
	SwingYaw = FMath::Clamp(FBattingModel::AimToAngle(InAim), -100.f, 100.f);
	bSwingLofted = bLofted;
}

void ABatterPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AimPivot->SetRelativeRotation(FRotator(0.f, FBattingModel::AimToAngle(ReadAim()), 0.f));

	Running = FMath::FInterpTo(Running, bRunningNow ? 1.f : 0.f, DeltaSeconds, 14.f);
	const bool bAway = !IsAtHome();
	Body->SetRelativeRotation(FRotator(0.f, bAway ? RunFacing : 0.f, 0.f));

	FCricketerPose& Pose = Body->Pose();
	Pose = FCricketerPose();
	const FVector Feet = BodyRoot->GetComponentLocation();

	if (bAway)
	{
		// Carrying the bat in the right hand.
		Pose.Run = Running;
		const FVector Hand = Body->GetComponentTransform().TransformPosition(FVector(-30.f, 22.f, 86.f));
		Body->HoldBat(FTransform(FRotator(Running * 55.f - 12.f, RunFacing + 90.f, 0.f), Hand), false);
		Body->ApplyPose();
		return;
	}

	// Back, down through the ball at SwingLead, then up into the follow-through.
	const FGrip Contact = { FVector(16.f, 42.f, 84.f), FRotator(10.f, SwingYaw * 0.4f, 0.f) };
	const FGrip Finish = { bSwingLofted ? FVector(26.f, 20.f, 152.f) : FVector(32.f, 32.f, 120.f), FRotator(bSwingLofted ? 175.f : 105.f, SwingYaw * 0.6f, 0.f) };
	FGrip Now = Stance;
	float Through = 0.f;
	if (SwingTime >= 0.f)
	{
		SwingTime += DeltaSeconds;
		const float BackliftEnd = SwingLead * 0.4f;
		if (SwingTime < BackliftEnd)
		{
			Now = Blend(Stance, Backlift, SwingTime / BackliftEnd);
			Through = -SwingTime / BackliftEnd;
		}
		else if (SwingTime < SwingLead)
		{
			const float Alpha = (SwingTime - BackliftEnd) / (SwingLead - BackliftEnd);
			Now = Blend(Backlift, Contact, Alpha);
			Through = Alpha - 1.f;
		}
		else
		{
			Through = FMath::InterpEaseOut(0.f, 1.f, FMath::Min((SwingTime - SwingLead) / 0.28f, 1.f), 2.f);
			Now = Blend(Contact, Finish, Through);
		}
	}

	Pose.Crouch = 13.f;
	Pose.Stance = 14.f;
	Pose.Lean = 20.f - 12.f * FMath::Max(Through, 0.f);
	// The shoulders turn away for the backlift and come round with the shot.
	Pose.Twist = Through * (Through < 0.f ? 18.f : 48.f);
	// Watching the bowler, who is to the left of a right-hander standing side-on.
	Pose.HeadTurn = 68.f - FMath::Max(Through, 0.f) * 30.f;
	Body->HoldBat(FTransform(Now.Bat, Feet + Now.Hands), true);
	Body->ApplyPose();
}
