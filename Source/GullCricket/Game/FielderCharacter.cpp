#include "Game/FielderCharacter.h"
#include "Game/CricketerBody.h"

namespace
{
	/** A little faster than anyone runs in the simulation, so the body keeps up with it. */
	constexpr float BodySpeed = 950.f;
	constexpr float ThrowSeconds = 0.4f;

	/** Bodies are built before roles are known, so looks are handed out in turn. */
	int32 NextLook()
	{
		static int32 Count = 0;
		return Count++ % 5;
	}
}

AFielderCharacter::AFielderCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Body = CreateDefaultSubobject<UCricketerBody>(TEXT("Body"));
	Body->SetupAttachment(Root);
	bIsBatter = GetClass()->GetFName() == TEXT("PartnerCharacter");
	Body->BuildParts(this, bIsBatter, bIsBatter ? 3 : NextLook());
}

void AFielderCharacter::Wear(const FTeamKit& Kit)
{
	Body->Wear(Kit);
}

void AFielderCharacter::PlaceAt(const FVector& Spot)
{
	Target = FVector(Spot.X, Spot.Y, 0.f);
	SetActorLocation(Target);
}

void AFielderCharacter::TakeRole(EFieldRole InRole)
{
	Role = InRole;
	PlaceAt(FFieldingTeam::HomeOf(Role));
	SetActorRotation(FRotator(0.f, Role == EFieldRole::Keeper ? 0.f : 180.f, 0.f));
}

bool AFielderCharacter::IsCrouching() const
{
	return !bIsBatter && Role == EFieldRole::Keeper && GetActorLocation().X < 100.f;
}

void AFielderCharacter::GoTo(const FVector& Spot, const FVector& BallPosition)
{
	Target = FVector(Spot.X, Spot.Y, 0.f);
	Watching = BallPosition;
}

void AFielderCharacter::SetHolding(bool bHas)
{
	if (bHolding && !bHas)
	{
		ThrowTime = 0.f;
	}
	bHolding = bHas;
}

FVector AFielderCharacter::GetHandLocation() const
{
	return Body->RightHandLocation();
}

void AFielderCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const FVector Here = GetActorLocation();
	const bool bRunning = FVector::Dist2D(Here, Target) > 5.f;
	SetActorLocation(FMath::VInterpConstantTo(Here, Target, DeltaSeconds, BodySpeed));

	const FVector Look = bRunning ? Target - Here : Watching - Here;
	if (Look.SizeSquared2D() > 100.f)
	{
		const FRotator Facing(0.f, Look.Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, 12.f));
	}
	Running = FMath::FInterpTo(Running, bRunning ? 1.f : 0.f, DeltaSeconds, 14.f);

	// Low in front of the camera for the keeper, and a ready crouch for everyone else.
	const float WantedCrouch = bIsBatter ? 4.f : IsCrouching() ? 48.f : bRunning ? 0.f : bHolding ? 6.f : 20.f;
	Crouch = FMath::FInterpTo(Crouch, WantedCrouch, DeltaSeconds, 9.f);

	FCricketerPose& Pose = Body->Pose();
	Pose = FCricketerPose();
	Pose.Run = IsCrouching() ? Running * 0.35f : Running;
	Pose.Crouch = Crouch;
	Pose.Stance = FMath::Min(Crouch * 0.6f, 20.f) * (1.f - Running);
	Pose.Lean = Crouch * 0.75f;

	if (bIsBatter)
	{
		// The bat hangs from the right hand and swings forward a little on the run.
		const FVector Hand = GetActorTransform().TransformPosition(FVector(22.f, 30.f, 86.f));
		const FRotator Hang(Running * 55.f - 12.f, GetActorRotation().Yaw, 0.f);
		Body->HoldBat(FTransform(Hang, Hand), false);
	}
	else if (ThrowTime >= 0.f)
	{
		ThrowTime += DeltaSeconds;
		const float Alpha = FMath::Min(ThrowTime / ThrowSeconds, 1.f);
		Pose.ArmStraight = FMath::Clamp(3.f - Alpha * 3.f, 0.f, 1.f);
		Pose.ArmAngle = FMath::Lerp(200.f, 40.f, FMath::Min(Alpha * 1.6f, 1.f));
		Pose.Lean = 25.f * FMath::Sin(Alpha * PI);
		ThrowTime = Alpha < 1.f ? ThrowTime : -1.f;
	}
	else if (bHolding)
	{
		Pose.RightHand = FVector(-26.f, 18.f, 128.f);
		Pose.RightReach = 1.f;
	}
	else if (!bRunning)
	{
		// Hands together in front, following how far the body has dropped.
		const float Height = FMath::Max(40.f, 104.f - Crouch * 1.15f);
		Pose.RightHand = FVector(-9.f, 46.f, Height);
		Pose.LeftHand = FVector(9.f, 46.f, Height);
		Pose.RightReach = Pose.LeftReach = 1.f - Running;
	}
	Body->ApplyPose();
}
