#pragma once

#include "CoreMinimal.h"
#include "Flight/Fielding.h"
#include "GameFramework/Actor.h"
#include "FielderCharacter.generated.h"

class UStaticMeshComponent;

/** A fielder's placeholder body. FFieldingTeam decides where they go. */
UCLASS()
class GULLCRICKET_API AFielderCharacter : public AActor
{
	GENERATED_BODY()

public:
	AFielderCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Puts them in their place at once. The keeper crouches. */
	void TakeRole(EFieldRole InRole);

	void SetShirt(const FLinearColor& Color);

	/** Moves them at once, without running. */
	void PlaceAt(const FVector& Spot);

	/** Puts a bat in their hands, for the batter at the bowler's end. */
	void GiveBat();

	/** Runs to a spot on the turf while watching the ball. */
	void GoTo(const FVector& Spot, const FVector& BallPosition);

	FVector GetHandLocation() const;
	bool IsCrouching() const;

private:
	UPROPERTY(VisibleAnywhere, Category = "Fielder")
	TArray<TObjectPtr<UStaticMeshComponent>> Body;

	UPROPERTY(VisibleAnywhere, Category = "Fielder")
	TObjectPtr<USceneComponent> Upper;

	UPROPERTY(VisibleAnywhere, Category = "Fielder")
	TArray<TObjectPtr<USceneComponent>> Hips;

	UPROPERTY(VisibleAnywhere, Category = "Fielder")
	TObjectPtr<UStaticMeshComponent> Bat;

	EFieldRole Role = EFieldRole::Cover;
	FVector Target = FVector::ZeroVector;
	FVector Watching = FVector::ZeroVector;
	float StrideTime = 0.f;
};
