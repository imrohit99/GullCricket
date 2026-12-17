#include "Game/CricketBall.h"
#include "Components/StaticMeshComponent.h"
#include "Flight/BoxGeometry.h"
#include "Game/ShapeBuilder.h"

ACricketBall::ACricketBall()
{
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
	GullShapes::Paint(Ball, FLinearColor(0.75f, 1.f, 0.08f), 0.8f);
	GullShapes::Paint(Spot, FLinearColor(0.004f, 0.004f, 0.004f));
}

void ACricketBall::MoveTo(const FVector& Position)
{
	SetActorLocation(Position);
	Spot->SetWorldLocation(FVector(Position.X, Position.Y, 1.4f));
}
