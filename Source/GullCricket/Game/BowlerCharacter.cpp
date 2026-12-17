#include "Game/BowlerCharacter.h"
#include "Flight/DeliveryPlanner.h"
#include "Game/CricketPoses.h"
#include "Game/CricketerBody.h"

namespace
{
	constexpr float MarkX = 2250.f;
	/** How far the bowler runs on after letting go. */
	constexpr float FollowThrough = 130.f;

	/** The bowler faces -X, so their right is -Y. At release the arm is up, and the body is tilted away from it and ahead of the feet. */
	FVector ReleaseFeet()
	{
		const FVector Release = FDeliveryPlanner::ReleasePoint();
		return FVector(Release.X + 34.f, Release.Y + 14.f, 0.f);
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
	Watching = BallPosition;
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

	if (Elapsed < 0.f)
	{
		Running = FMath::FInterpTo(Running, bMoving ? 1.f : 0.f, DeltaSeconds, 12.f);
		FCricketerPose Still = bFielding ? CricketPoses::FielderReady() : CricketPoses::HoldingBallAtMark();
		Still.LookAt = Body->ToBody(bFielding ? Watching : FVector(0.f, 0.f, 120.f));
		Still.Look = 1.f;
		FCricketerPose Jogging;
		Jogging.Run = 1.f;
		Body->Pose() = FCricketerPose::Blend(Still, Jogging, Running);
		Body->ApplyPose();
		return;
	}

	Elapsed += DeltaSeconds;
	const float FromRelease = Elapsed - RunUpSeconds;
	const float ReleaseX = ReleaseFeet().X;
	const float After = FMath::Clamp(FromRelease / 0.6f, 0.f, 1.f);
	const float X = FromRelease < 0.f ? FMath::Lerp(MarkX, ReleaseX, Elapsed / RunUpSeconds) : ReleaseX - FollowThrough * FMath::InterpEaseOut(0.f, 1.f, After, 2.f);
	SetActorLocation(FVector(X, ReleaseFeet().Y, 0.f));
	SetActorRotation(FRotator(0.f, 180.f, 0.f));

	// Running in with the ball in the right hand, then into the action with a small jump.
	FCricketerPose Jogging;
	Jogging.Run = FMath::Min(Elapsed / 0.2f, 1.f);
	Jogging.RightCurl = 0.55f;
	Jogging.Lean = 6.f;
	Running = FromRelease < CricketPoses::BowlingStart ? 1.f : 0.f;
	const float IntoAction = FMath::SmoothStep(CricketPoses::BowlingStart, CricketPoses::BowlingStart + 0.12f, FromRelease);
	Body->Pose() = FCricketerPose::Blend(Jogging, CricketPoses::BowlingAction(FromRelease), IntoAction);
	if (FromRelease > 0.4f)
	{
		Body->Pose().LookAt = Body->ToBody(FVector(100.f, 0.f, 80.f));
		Body->Pose().Look = 1.f;
	}
	Body->ApplyPose();
}
