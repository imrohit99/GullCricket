#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CricketBall.generated.h"

class UStaticMeshComponent;

/** Shows the ball. FDeliverySim decides where it is. */
UCLASS()
class GULLCRICKET_API ACricketBall : public AActor
{
	GENERATED_BODY()

public:
	ACricketBall();

	virtual void BeginPlay() override;

	void MoveTo(const FVector& Position);

private:
	UPROPERTY(VisibleAnywhere, Category = "Ball")
	TObjectPtr<UStaticMeshComponent> Ball;

	/** A dark spot on the turf under the ball, which makes its height easier to judge. */
	UPROPERTY(VisibleAnywhere, Category = "Ball")
	TObjectPtr<UStaticMeshComponent> Spot;
};
