#include "Game/CricketBall.h"
#include "Components/StaticMeshComponent.h"
#include "Flight/BoxGeometry.h"
#include "Game/CricketerBody.h"
#include "Game/ShapeBuilder.h"
#include "Materials/MaterialInstanceDynamic.h"

ACricketBall::ACricketBall()
{
	// After the bodies have moved, so a held ball stays in the hand.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Drawn larger than it plays, so it is easy to see from behind the batter.
	const float Shown = GullBox::BallRadius * 2.f * 1.7f;
	Ball = GullShapes::Add(this, Root, TEXT("Ball"), GullShapes::EShape::Sphere, FVector(Shown), FVector::ZeroVector);
	Spot = GullShapes::Add(this, Root, TEXT("Spot"), GullShapes::EShape::Cylinder, FVector(14.f, 14.f, 0.4f), FVector::ZeroVector);
	Spot->SetCastShadow(false);
}

void ACricketBall::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* Felt = GullShapes::PaintTextured(Ball, TEXT("Fabric086"), FLinearColor(1.5f, 2.1f, 0.18f), 6.f))
	{
		Felt->SetScalarParameterValue(TEXT("Glow"), 0.35f);
	}
	GullShapes::Paint(Spot, FLinearColor(0.004f, 0.004f, 0.004f));
}

void ACricketBall::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Hand.IsValid())
	{
		Place(Hand->RightHandLocation());
	}
}

void ACricketBall::Place(const FVector& Position)
{
	SetActorLocation(Position);
	Spot->SetWorldLocation(FVector(Position.X, Position.Y, 1.4f));
}

void ACricketBall::MoveTo(const FVector& Position)
{
	Hand = nullptr;
	Place(Position);
}

void ACricketBall::StayInHandOf(const UCricketerBody* Cricketer)
{
	Hand = Cricketer;
}
