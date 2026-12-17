#include "Game/FielderCharacter.h"
#include "Game/CricketPoses.h"
#include "Game/CricketerBody.h"

namespace
{
	/** A little faster than anyone runs in the simulation, so the body keeps up with it. */
	constexpr float BodySpeed = 950.f;
	constexpr float ThrowSeconds = 0.55f;
	constexpr float PickUpSeconds = 0.45f;

	/** Bodies are built before roles are known, so looks are handed out in turn. */
	int32 NextLook()
	{
		static int32 Count = 0;
		const int32 Looks[] = { 0, 1, 4, 6, 5 };
		return Looks[Count++ % UE_ARRAY_COUNT(Looks)];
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
	Body->BuildParts(this, bIsBatter, bIsBatter ? 5 : NextLook());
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
	if (bHas && !bHolding)
	{
		// Bend down for a ball on the turf, but not for one taken in the air.
		PickUpTime = Watching.Z < 45.f ? 0.f : -1.f;
		ThrowTime = -1.f;
	}
	else if (bHolding && !bHas)
	{
		ThrowTime = 0.f;
		PickUpTime = -1.f;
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
	Alert = FMath::FInterpTo(Alert, bAlert ? 1.f : 0.f, DeltaSeconds, 5.f);
	const FVector Ball = Body->ToBody(Watching);

	if (bIsBatter)
	{
		CricketPoses::FBatting Waiting = CricketPoses::WaitingWithBat();
		Waiting.Body.LookAt = Ball;
		Waiting.Body.Look = 1.f;
		Body->HoldBat(Waiting, Running);
		return;
	}

	// Standing easily between balls, then down and ready when the bowler runs in.
	FCricketerPose Easy;
	Easy.Planted = 1.f;
	Easy.LeftFoot = FVector(6.f, 6.f, 0.f);
	Easy.RightFoot = FVector(-6.f, 0.f, 0.f);
	FCricketerPose Still = IsCrouching() ? CricketPoses::KeeperCrouch() : FCricketerPose::Blend(Easy, CricketPoses::FielderReady(), Alert);

	// Hands go to a ball that is nearly there.
	const float Distance = FVector::Dist(Watching, Here + FVector(0.f, 0.f, 100.f));
	if (bAlert && !bHolding && Distance < 320.f && Ball.Y > -20.f)
	{
		const float Near = 1.f - FMath::Clamp((Distance - 110.f) / 210.f, 0.f, 1.f);
		const FVector Chest(0.f, 12.f, 118.f);
		const FVector Meet = Chest + (Ball - Chest).GetClampedToMaxSize(58.f);
		Still.RightHand = FMath::Lerp(Still.RightHand, Meet + FVector(-6.f, 0.f, 0.f), Near);
		Still.LeftHand = FMath::Lerp(Still.LeftHand, Meet + FVector(6.f, 0.f, 0.f), Near);
		Still.Lean = FMath::Lerp(Still.Lean, FMath::GetMappedRangeValueClamped(FVector2f(20.f, 170.f), FVector2f(52.f, 0.f), static_cast<float>(Ball.Z)), Near);
	}

	if (PickUpTime >= 0.f)
	{
		PickUpTime += DeltaSeconds;
		const float Alpha = PickUpTime / PickUpSeconds;
		Still = FCricketerPose::Blend(CricketPoses::PickingUp(), CricketPoses::HoldingBall(), FMath::SmoothStep(0.35f, 1.f, Alpha));
		PickUpTime = Alpha < 1.f ? PickUpTime : -1.f;
	}
	else if (bHolding)
	{
		Still = CricketPoses::HoldingBall();
		if (IsCrouching())
		{
			// Still low, so the keeper does not stand up in front of the camera.
			Still = CricketPoses::KeeperCrouch();
			Still.RightCurl = 0.55f;
		}
	}
	else if (ThrowTime >= 0.f)
	{
		ThrowTime += DeltaSeconds;
		const float Alpha = ThrowTime / ThrowSeconds;
		const FCricketerPose Throw = CricketPoses::Throwing(Alpha);
		Still = FCricketerPose::Blend(Throw, Still, FMath::SmoothStep(0.75f, 1.f, Alpha));
		ThrowTime = Alpha < 1.f ? ThrowTime : -1.f;
	}
	Still.LookAt = Ball;
	Still.Look = bHolding ? 0.f : 1.f;

	FCricketerPose Jogging;
	Jogging.Run = IsCrouching() ? 0.35f : 1.f;
	Jogging.Lean = 8.f;
	if (IsCrouching())
	{
		// Shuffling sideways, still low.
		Jogging.Hips = FVector(0.f, -10.f, -44.f);
		Jogging.Planted = 0.8f;
		Jogging.Lean = 34.f;
	}
	Body->Pose() = FCricketerPose::Blend(Still, Jogging, Running);
	Body->ApplyPose();
}
