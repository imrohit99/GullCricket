#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CricketBall.generated.h"

class UCricketerBody;
class UStaticMeshComponent;

/** Shows the ball. FDeliverySim decides where it is. */
UCLASS()
class GULLCRICKET_API ACricketBall : public AActor
{
	GENERATED_BODY()

public:
	ACricketBall();

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	/** Puts the ball here, out of anyone's hand. */
	void MoveTo(const FVector& Position);

	/** Keeps the ball in this cricketer's right hand until it is moved. */
	void StayInHandOf(const UCricketerBody* Cricketer);

private:
	void Place(const FVector& Position);

	UPROPERTY(VisibleAnywhere, Category = "Ball")
	TObjectPtr<UStaticMeshComponent> Ball;

	/** A dark spot on the turf under the ball, which makes its height easier to judge. */
	UPROPERTY(VisibleAnywhere, Category = "Ball")
	TObjectPtr<UStaticMeshComponent> Spot;

	TWeakObjectPtr<const UCricketerBody> Hand;
};
