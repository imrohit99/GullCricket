#include "Game/BatterPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Batting.h"
#include "Flight/BoxGeometry.h"
#include "Game/CricketPoses.h"
#include "Game/CricketerBody.h"
#include "Game/ShapeBuilder.h"
#include "Game/MetaHumanBatter.h"
#include "Game/StickFigure.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace
{
	/** A right-hander stands on the leg side of the ball, side-on. */
	const FVector StanceFeet(GullBox::ContactX - 25.f, -66.f, 0.f);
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
	Body->BuildParts(this, true, 3);
	Stick = CreateDefaultSubobject<UStickFigure>(TEXT("Stick"));
	Stick->SetupAttachment(Root);
	MetaHuman = CreateDefaultSubobject<UMetaHumanBatter>(TEXT("MetaHuman"));
	MetaHuman->SetupAttachment(Root);

	AimPivot = CreateDefaultSubobject<USceneComponent>(TEXT("AimPivot"));
	AimPivot->SetupAttachment(Root);
	AimPivot->SetRelativeLocation(FVector(GullBox::ContactX, 0.f, 1.6f));
	AimArrow = GullShapes::Add(this, AimPivot, TEXT("AimArrow"), GullShapes::EShape::Cube, FVector(170.f, 9.f, 0.6f), FVector(235.f, 0.f, 0.f));
	AimArrow->SetCastShadow(false);
}

static TAutoConsoleVariable<FString> CVarView(
	TEXT("gull.View"), TEXT(""),
	TEXT("For checking poses. Holds the camera at \"x y z pitch yaw fov\". Empty gives the normal view."));

static TAutoConsoleVariable<float> CVarShot(
	TEXT("gull.Shot"), -999.f,
	TEXT("For checking poses. Plays the same shot over and over, at this many degrees off straight. Positive is the off side."));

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

void ABatterPawn::SetTimeToBall(float Seconds, float Line)
{
	TimeToBall = Seconds;
	// Make up your mind while the ball is still coming, and do not change it.
	if (SwingTime < 0.f && Seconds > 0.2f && Seconds < 1.f)
	{
		Reach = CricketPoses::ReachFor(Line - StanceFeet.Y);
	}
}

void ABatterPawn::ResetStance()
{
	Reach = 0.f;
	SwingTime = -1.f;
	TimeToBall = 10.f;
	ReadyFor = 1.f;
	bRunningNow = false;
	Running = 0.f;
	LastX = StanceFeet.X;
	BodyRoot->SetRelativeLocation(StanceFeet);
}

void ABatterPawn::PlaySwing(const FVector2D& InAim, bool bLofted, float LeadSeconds)
{
	SwingTime = 0.f;
	// A swing far too early for the ball is a miss whatever happens. Rather than rush the whole stride into a blur, take a little longer over it.
	constexpr float SureMiss = 0.15f;
	const float Early = ReadyFor - LeadSeconds - SureMiss;
	SwingLead = FMath::Max(LeadSeconds + FMath::Max(Early, 0.f) * 0.6f, 0.01f);
	SwingYaw = FMath::Clamp(FBattingModel::AimToAngle(InAim), -100.f, 100.f);
	BallYaw = SwingYaw;
	bSwingLofted = bLofted;
}

void ABatterPawn::FollowBall(float Angle)
{
	if (SwingTime >= 0.f)
	{
		BallYaw = FMath::Clamp(Angle, -100.f, 100.f);
	}
}

void ABatterPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AimPivot->SetRelativeRotation(FRotator(0.f, FBattingModel::AimToAngle(ReadAim()), 0.f));
	Stick->Draw(Body);
	MetaHuman->Draw(Body);

	TArray<FString> View;
	if (CVarView.GetValueOnGameThread().ParseIntoArrayWS(View) == 6)
	{
		Camera->SetRelativeLocationAndRotation(FVector(FCString::Atof(*View[0]), FCString::Atof(*View[1]), FCString::Atof(*View[2])), FRotator(FCString::Atof(*View[3]), FCString::Atof(*View[4]), 0.f));
		Camera->SetFieldOfView(FCString::Atof(*View[5]));
	}

	Running = FMath::FInterpTo(Running, bRunningNow ? 1.f : 0.f, DeltaSeconds, 14.f);
	const bool bAway = !IsAtHome();
	Body->SetRelativeRotation(FRotator(0.f, bAway ? RunFacing : 0.f, 0.f));

	if (bAway)
	{
		Body->HoldBat(CricketPoses::WaitingWithBat(), Running);
		return;
	}
	if (CVarShot.GetValueOnGameThread() > -180.f)
	{
		const float WaitSeconds = 1.f - SwingLead;
		ShotLoop = FMath::Fmod(ShotLoop + DeltaSeconds, 2.4f);
		const CricketPoses::FBatting Lifted = CricketPoses::GettingReady(1.f - ShotLoop);
		Body->HoldBat(ShotLoop < WaitSeconds ? Lifted : CricketPoses::Shot(Lifted, ShotLoop - WaitSeconds, SwingLead, CVarShot.GetValueOnGameThread(), false), 0.f, true);
		return;
	}
	const CricketPoses::FBatting Ready = CricketPoses::GettingReady(ReadyFor, Reach);
	if (SwingTime >= 0.f)
	{
		SwingTime += DeltaSeconds;
		// Turn towards where the ball went over a moment, not in one frame.
		SwingYaw = FMath::FInterpConstantTo(SwingYaw, BallYaw, DeltaSeconds, 250.f);
		Body->HoldBat(CricketPoses::Shot(Ready, SwingTime, SwingLead, SwingYaw, bSwingLofted, Reach, ReadyFor), 0.f, true);
		return;
	}
	// Straight after the ball, or once it has gone by, settle back without a jump.
	const float Wanted = FMath::Clamp(TimeToBall, 0.f, 1.f);
	ReadyFor = Wanted < ReadyFor ? FMath::Max(Wanted, ReadyFor - DeltaSeconds * 2.5f) : FMath::Min(Wanted, ReadyFor + DeltaSeconds * 1.2f);
	Body->HoldBat(Ready, 0.f, true);
}
