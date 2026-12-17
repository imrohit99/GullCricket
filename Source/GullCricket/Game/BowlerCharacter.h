#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BowlerCharacter.generated.h"

class UStaticMeshComponent;

/** The computer bowler's placeholder body and run-up. FDeliveryPlanner chooses the ball. */
UCLASS()
class GULLCRICKET_API ABowlerCharacter : public AActor
{
	GENERATED_BODY()

public:
	ABowlerCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void StandAtMark();
	void SetShirt(const FLinearColor& Color);

	/** Stops the follow-through and chases the ball. */
	void FieldAt(const FVector& Spot);

	/** Runs in and releases the ball after this many seconds. */
	void StartRunUp(float Seconds);

	/** Where the ball is while the bowler holds it. */
	FVector GetHandLocation() const;

private:
	UPROPERTY(VisibleAnywhere, Category = "Bowler")
	TArray<TObjectPtr<UStaticMeshComponent>> Body;

	UPROPERTY(VisibleAnywhere, Category = "Bowler")
	TObjectPtr<USceneComponent> Shoulder;

	UPROPERTY(VisibleAnywhere, Category = "Bowler")
	TArray<TObjectPtr<USceneComponent>> Hips;

	float RunUpSeconds = 1.f;
	float Elapsed = -1.f;
};
