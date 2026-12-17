#pragma once

#include "CoreMinimal.h"
#include "Flight/BallFlight.h"
#include "DeliveryPlanner.generated.h"

UENUM(BlueprintType)
enum class EDeliveryStyle : uint8
{
	Fast,
	Medium,
	OffSpin,
	LegSpin
};

/** How well the player let go of the ball. */
UENUM(BlueprintType)
enum class EReleaseQuality : uint8
{
	Perfect,
	Good,
	Loose,
	Overstepped
};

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

	/** Release timing for the player, in seconds either side of the right moment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	float PerfectRelease = 0.045f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	float GoodRelease = 0.11f;

	/** Letting go later than this is a no-ball. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	float OverstepAfter = 0.14f;
};

struct GULLCRICKET_API FDeliveryPlan
{
	/** The ball as it leaves the hand. */
	FBallState Release;
	/** Where it will pitch. */
	FVector PitchPoint = FVector::ZeroVector;
	bool bNoBall = false;
	/** How much harder than usual this ball is to time, from 0 to about 1. */
	float Difficulty = 0.f;
};

class GULLCRICKET_API FDeliveryPlanner
{
public:
	/** A ball chosen by the computer. */
	static FDeliveryPlan Plan(const FBowlingTuning& Tuning, FRandomStream& Random);

	static EReleaseQuality JudgeRelease(const FBowlingTuning& Tuning, float Error);

	/** A ball bowled by the player at a spot on the pitch. Error is release timing in seconds, and late is positive. */
	static FDeliveryPlan PlanChosen(const FBowlingTuning& Tuning, EDeliveryStyle Style, const FVector2D& Spot, float Error, FRandomStream& Random);

	/** Keeps a chosen spot on the pitch. X is the length and Y is the line. */
	static FVector2D ClampSpot(const FVector2D& Spot);

	/** Where the ball leaves the bowler's hand. */
	static FVector ReleasePoint() { return FVector(1690.f, -60.f, 208.f); }
};
