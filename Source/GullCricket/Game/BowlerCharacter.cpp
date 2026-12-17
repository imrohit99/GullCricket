#include "Game/BowlerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Flight/DeliveryPlanner.h"
#include "Game/ShapeBuilder.h"

namespace
{
	using GullShapes::EShape;

	constexpr float ShoulderHeight = 145.f;
	constexpr float ArmLength = 70.f;
	constexpr float MarkX = 2250.f;
	/** How far the bowler jogs on after letting go. */
	constexpr float FollowThrough = 130.f;

	/** The arm is straight up at release, so the hand meets the release point. */
	FVector ReleaseFeet()
	{
		const FVector Release = FDeliveryPlanner::ReleasePoint();
		return FVector(Release.X, Release.Y - 25.f, 0.f);
	}
}

ABowlerCharacter::ABowlerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Body.Add(GullShapes::Add(this, Root, TEXT("Torso"), EShape::Cylinder, FVector(34.f, 44.f, 62.f), FVector(0.f, 0.f, 118.f)));
	Body.Add(GullShapes::Add(this, Root, TEXT("Head"), EShape::Sphere, FVector(25.f), FVector(0.f, 0.f, 166.f)));
	for (const float Side : { -1.f, 1.f })
	{
		USceneComponent* Hip = CreateDefaultSubobject<USceneComponent>(Side < 0.f ? TEXT("HipLeft") : TEXT("HipRight"));
		Hip->SetupAttachment(Root);
		Hip->SetRelativeLocation(FVector(0.f, Side * 12.f, 90.f));
		Hips.Add(Hip);
		Body.Add(GullShapes::Add(this, Hip, Side < 0.f ? TEXT("LegLeft") : TEXT("LegRight"), EShape::Cylinder, FVector(16.f, 16.f, 88.f), FVector(0.f, 0.f, -45.f)));
	}

	Shoulder = CreateDefaultSubobject<USceneComponent>(TEXT("Shoulder"));
	Shoulder->SetupAttachment(Root);
	Shoulder->SetRelativeLocation(FVector(0.f, 25.f, ShoulderHeight));
	Body.Add(GullShapes::Add(this, Shoulder, TEXT("Arm"), EShape::Cylinder, FVector(10.f, 10.f, ArmLength), FVector(0.f, 0.f, ArmLength * 0.5f)));
}

void ABowlerCharacter::BeginPlay()
{
	Super::BeginPlay();
	const FLinearColor Skin(0.32f, 0.17f, 0.09f);
	const FLinearColor Trousers(0.06f, 0.06f, 0.09f);
	const FLinearColor Colors[] = { FLinearColor::White, Skin, Trousers, Trousers, Skin };
	for (int32 Index = 0; Index < Body.Num(); ++Index)
	{
		GullShapes::Paint(Body[Index], Colors[Index]);
	}
	StandAtMark();
}

void ABowlerCharacter::StandAtMark()
{
	Elapsed = -1.f;
	SetActorLocation(FVector(MarkX, ReleaseFeet().Y, 0.f));
	Shoulder->SetRelativeRotation(FRotator(170.f, 0.f, 0.f));
	for (USceneComponent* Hip : Hips)
	{
		Hip->SetRelativeRotation(FRotator::ZeroRotator);
	}
}

void ABowlerCharacter::SetShirt(const FLinearColor& Color)
{
	GullShapes::Paint(Body[0], Color);
}

void ABowlerCharacter::FieldAt(const FVector& Spot)
{
	const bool bMoved = !GetActorLocation().Equals(Spot, 0.5f);
	SetActorLocation(Spot);
	Elapsed = -1.f;
	const float Stride = bMoved ? FMath::Sin(GetWorld()->GetTimeSeconds() * 15.f) * 40.f : 0.f;
	Hips[0]->SetRelativeRotation(FRotator(Stride, 0.f, 0.f));
	Hips[1]->SetRelativeRotation(FRotator(-Stride, 0.f, 0.f));
	Shoulder->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
}

void ABowlerCharacter::StartRunUp(float Seconds)
{
	RunUpSeconds = FMath::Max(Seconds, 0.1f);
	Elapsed = 0.f;
}

FVector ABowlerCharacter::GetHandLocation() const
{
	return Shoulder->GetComponentTransform().TransformPosition(FVector(0.f, 0.f, ArmLength));
}

void ABowlerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Elapsed < 0.f)
	{
		return;
	}
	Elapsed += DeltaSeconds;

	const float Alpha = Elapsed / RunUpSeconds;
	const float ReleaseX = ReleaseFeet().X;
	const float After = FMath::Clamp((Elapsed - RunUpSeconds) / 0.5f, 0.f, 1.f);
	const float X = Alpha < 1.f ? FMath::Lerp(MarkX, ReleaseX, Alpha) : ReleaseX - FollowThrough * FMath::InterpEaseOut(0.f, 1.f, After, 2.f);
	SetActorLocation(FVector(X, ReleaseFeet().Y, 0.f));

	const float Stride = After < 1.f ? FMath::Sin(Elapsed * 14.f) * 35.f * (1.f - After) : 0.f;
	Hips[0]->SetRelativeRotation(FRotator(Stride, 0.f, 0.f));
	Hips[1]->SetRelativeRotation(FRotator(-Stride, 0.f, 0.f));

	// The arm comes over in the last 0.3 seconds, reaches the top at release and swings on down.
	const float FromRelease = (Elapsed - RunUpSeconds) / 0.3f;
	const float ArmAngle = FromRelease < -1.f ? -190.f : FMath::Lerp(-190.f, 0.f, FMath::Min(FromRelease + 1.f, 1.f)) + FMath::Clamp(FromRelease, 0.f, 1.f) * 140.f;
	Shoulder->SetRelativeRotation(FRotator(ArmAngle, 0.f, 0.f));
}
