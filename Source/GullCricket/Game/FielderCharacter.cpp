#include "Game/FielderCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Game/ShapeBuilder.h"

namespace
{
	using GullShapes::EShape;

	/** A little faster than anyone runs in the simulation, so the body keeps up with it. */
	constexpr float BodySpeed = 950.f;
	constexpr float HipHeight = 88.f;
	constexpr float CrouchDrop = 58.f;
}

AFielderCharacter::AFielderCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Upper = CreateDefaultSubobject<USceneComponent>(TEXT("Upper"));
	Upper->SetupAttachment(Root);
	Upper->SetRelativeLocation(FVector(0.f, 0.f, HipHeight));
	Body.Add(GullShapes::Add(this, Upper, TEXT("Torso"), EShape::Cylinder, FVector(32.f, 44.f, 60.f), FVector(0.f, 0.f, 28.f)));
	Body.Add(GullShapes::Add(this, Upper, TEXT("Head"), EShape::Sphere, FVector(25.f), FVector(0.f, 0.f, 76.f)));
	for (const float Side : { -1.f, 1.f })
	{
		Body.Add(GullShapes::Add(this, Upper, Side < 0.f ? TEXT("ArmLeft") : TEXT("ArmRight"), EShape::Cylinder, FVector(10.f, 10.f, 52.f), FVector(24.f, Side * 20.f, 32.f), FRotator(-70.f, Side * -12.f, 0.f)));
	}
	Bat = GullShapes::Add(this, Upper, TEXT("Bat"), EShape::Cube, FVector(5.f, 11.f, 80.f), FVector(48.f, 20.f, -20.f), FRotator(15.f, 0.f, 0.f));
	Bat->SetVisibility(false);
	for (const float Side : { -1.f, 1.f })
	{
		USceneComponent* Hip = CreateDefaultSubobject<USceneComponent>(Side < 0.f ? TEXT("HipLeft") : TEXT("HipRight"));
		Hip->SetupAttachment(Root);
		Hip->SetRelativeLocation(FVector(0.f, Side * 12.f, HipHeight));
		Hips.Add(Hip);
		Body.Add(GullShapes::Add(this, Hip, Side < 0.f ? TEXT("LegLeft") : TEXT("LegRight"), EShape::Cylinder, FVector(16.f, 16.f, HipHeight - 2.f), FVector(0.f, 0.f, -HipHeight * 0.5f)));
	}
}

void AFielderCharacter::BeginPlay()
{
	Super::BeginPlay();
	const FLinearColor Skin(0.32f, 0.17f, 0.09f);
	const FLinearColor Trousers(0.06f, 0.06f, 0.09f);
	for (int32 Index = 1; Index < Body.Num(); ++Index)
	{
		GullShapes::Paint(Body[Index], Index < 4 ? Skin : Trousers);
	}
}

void AFielderCharacter::SetShirt(const FLinearColor& Color)
{
	GullShapes::Paint(Body[0], Color);
}

void AFielderCharacter::PlaceAt(const FVector& Spot)
{
	Target = FVector(Spot.X, Spot.Y, 0.f);
	SetActorLocation(Target);
}

void AFielderCharacter::GiveBat()
{
	GullShapes::Paint(Bat, FLinearColor(0.75f, 0.55f, 0.3f));
	Bat->SetVisibility(true);
}

void AFielderCharacter::TakeRole(EFieldRole InRole)
{
	Role = InRole;
	PlaceAt(FFieldingTeam::HomeOf(Role));
}

bool AFielderCharacter::IsCrouching() const
{
	return Role == EFieldRole::Keeper && GetActorLocation().X < 100.f;
}

void AFielderCharacter::GoTo(const FVector& Spot, const FVector& BallPosition)
{
	Target = FVector(Spot.X, Spot.Y, 0.f);
	Watching = BallPosition;
}

FVector AFielderCharacter::GetHandLocation() const
{
	return Upper->GetComponentTransform().TransformPosition(FVector(50.f, 0.f, 24.f));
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

	StrideTime = bRunning ? StrideTime + DeltaSeconds : 0.f;
	const float Stride = FMath::Sin(StrideTime * 15.f) * 40.f;
	Hips[0]->SetRelativeRotation(FRotator(Stride, 0.f, 0.f));
	Hips[1]->SetRelativeRotation(FRotator(-Stride, 0.f, 0.f));

	// The keeper stays low near the stumps, where standing up would block the camera. Everyone leans forward a little, ready to move.
	const bool bCrouch = IsCrouching();
	const float Drop = bCrouch ? CrouchDrop : 0.f;
	Upper->SetRelativeLocation(FVector(0.f, 0.f, HipHeight - Drop));
	Upper->SetRelativeRotation(FRotator(bCrouch ? -25.f : -12.f, 0.f, 0.f));
	for (USceneComponent* Hip : Hips)
	{
		FVector Place = Hip->GetRelativeLocation();
		Place.Z = HipHeight - Drop;
		Hip->SetRelativeLocation(Place);
		Hip->SetRelativeScale3D(FVector(1.f, 1.f, (HipHeight - Drop) / HipHeight));
	}
}
