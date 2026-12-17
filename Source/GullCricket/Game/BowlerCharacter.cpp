#include "Game/BowlerCharacter.h"
#include "Flight/DeliveryPlanner.h"
#include "Game/CricketerBody.h"

namespace
{
	constexpr float MarkX = 2250.f;
	/** How far the bowler jogs on after letting go. */
	constexpr float FollowThrough = 130.f;
	/** The arm starts to come over this long before release. */
	constexpr float ActionSeconds = 0.34f;

	/** The right arm is straight up at release, so the hand meets the release point. The bowler faces -X, so their right is -Y. */
	FVector ReleaseFeet()
	{
		const FVector Release = FDeliveryPlanner::ReleasePoint();
		return FVector(Release.X, Release.Y + 22.f, 0.f);
	}
}

ABowlerCharacter::ABowlerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Body = CreateDefaultSubobject<UCricketerBody>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->BuildParts(this, false, 2);
}

void ABowlerCharacter::Wear(const FTeamKit& Kit)
{
	Body->Wear(Kit);
}

void ABowlerCharacter::StandAtMark()
{
	Elapsed = -1.f;
	bFielding = false;
	bMoving = false;
	SetActorLocationAndRotation(FVector(MarkX, ReleaseFeet().Y, 0.f), FRotator(0.f, 180.f, 0.f));
}

void ABowlerCharacter::StartRunUp(float Seconds)
{
	RunUpSeconds = FMath::Max(Seconds, 0.1f);
	Elapsed = 0.f;
}

void ABowlerCharacter::FieldAt(const FVector& Spot, const FVector& BallPosition)
{
	bFielding = true;
	Elapsed = -1.f;
	const FVector Step = Spot - GetActorLocation();
	bMoving = Step.SizeSquared2D() > 1.f;
	const FVector Look = bMoving ? Step : BallPosition - Spot;
	SetActorLocation(FVector(Spot.X, Spot.Y, 0.f));
	if (Look.SizeSquared2D() > 1.f)
	{
		SetActorRotation(FRotator(0.f, Look.Rotation().Yaw, 0.f));
	}
}

FVector ABowlerCharacter::GetHandLocation() const
{
	return Body->RightHandLocation();
}

void ABowlerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FCricketerPose& Pose = Body->Pose();
	Pose = FCricketerPose();

	if (Elapsed < 0.f)
	{
		Running = FMath::FInterpTo(Running, bMoving ? 1.f : 0.f, DeltaSeconds, 12.f);
		Pose.Run = Running;
		if (!bFielding)
		{
			// Waiting at the mark with the ball held in both hands.
			Pose.RightHand = FVector(-8.f, 30.f, 118.f);
			Pose.LeftHand = FVector(8.f, 30.f, 116.f);
			Pose.RightReach = Pose.LeftReach = 1.f;
		}
		Body->ApplyPose();
		return;
	}

	Elapsed += DeltaSeconds;
	const float Alpha = Elapsed / RunUpSeconds;
	const float ReleaseX = ReleaseFeet().X;
	const float After = FMath::Clamp((Elapsed - RunUpSeconds) / 0.5f, 0.f, 1.f);
	const float X = Alpha < 1.f ? FMath::Lerp(MarkX, ReleaseX, Alpha) : ReleaseX - FollowThrough * FMath::InterpEaseOut(0.f, 1.f, After, 2.f);
	SetActorLocation(FVector(X, ReleaseFeet().Y, 0.f));

	// The arm goes back and over, is straight up at release, then swings on down across the body.
	const float FromRelease = (Elapsed - RunUpSeconds) / ActionSeconds;
	Running = After < 1.f ? 1.f - After : 0.f;
	Pose.Run = FromRelease > -0.6f && FromRelease < 0.4f ? Running * 0.45f : Running;
	if (FromRelease > -1.f)
	{
		Pose.ArmStraight = FMath::Clamp((FromRelease + 1.f) * 6.f, 0.f, 1.f) * FMath::Clamp(2.6f - FromRelease, 0.f, 1.f);
		Pose.ArmAngle = FromRelease < 0.f ? FMath::Lerp(350.f, 180.f, FromRelease + 1.f) : FMath::Lerp(180.f, 25.f, FMath::Min(FromRelease, 1.f));
		const float Near = 1.f - FMath::Min(FMath::Abs(FromRelease), 1.f);
		Pose.Lean = FMath::Lerp(-12.f, 48.f, FMath::Clamp((FromRelease + 1.f) * 0.5f, 0.f, 1.f)) * FMath::Clamp(3.f - FromRelease, 0.f, 1.f);
		Pose.Tilt = 10.f * Near;
		// The front arm points at the batter, then pulls down.
		Pose.LeftHand = FVector(18.f, 40.f, FMath::Lerp(190.f, 90.f, FMath::Clamp((FromRelease + 1.f) * 0.8f, 0.f, 1.f)));
		Pose.LeftReach = FMath::Clamp(1.2f - FromRelease, 0.f, 1.f);
	}
	Body->ApplyPose();
}
