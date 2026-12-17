#pragma once

#include "CoreMinimal.h"
#include "Flight/BallFlight.h"
#include "DeliveryPlanner.generated.h"

/** How the computer bowls. Distances are in cm from the batter's stumps and speeds in cm/s. */
USTRUCT(BlueprintType)
struct GULLCRICKET_API FBowlingTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bowling")
	FVector2D Speed = FVector2D(1600.f, 2300.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bowling")
	FVector2D Length = FVector2D(180.f, 620.f);

	/** Sideways position as the ball reaches the stumps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bowling")
	FVector2D Line = FVector2D(-22.f, 45.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bowling")
	float MaxSpinKick = 110.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bowling", meta = (ClampMin = 0, ClampMax = 1))
	float WideChance = 0.07f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bowling", meta = (ClampMin = 0, ClampMax = 1))
	float NoBallChance = 0.04f;
};

struct GULLCRICKET_API FDeliveryPlan
{
	/** The ball as it leaves the hand. */
	FBallState Release;
	/** Where it will pitch. */
	FVector PitchPoint = FVector::ZeroVector;
	bool bNoBall = false;
};

class GULLCRICKET_API FDeliveryPlanner
{
public:
	static FDeliveryPlan Plan(const FBowlingTuning& Tuning, FRandomStream& Random);

	/** Where the ball leaves the bowler's hand. */
	static FVector ReleasePoint() { return FVector(1690.f, -45.f, 215.f); }
};
