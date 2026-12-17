#pragma once

#include "CoreMinimal.h"
#include "Flight/BallFlight.h"
#include "Fielding.generated.h"

/** Fielding numbers to tune by playing. Distances are in cm and times in seconds. */
USTRUCT(BlueprintType)
struct GULLCRICKET_API FFieldingTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fielding")
	float RunSpeed = 480.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fielding")
	float ReactionSeconds = 0.28f;

	/** How far a fielder can stretch sideways without running. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fielding")
	float Reach = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fielding")
	float ReachHeight = 220.f;

	/** Chance of holding the easiest catch. Harder ones go down from here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fielding", meta = (ClampMin = 0, ClampMax = 1))
	float EasyCatch = 0.95f;

	/** Chance of stopping the slowest ground ball. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fielding", meta = (ClampMin = 0, ClampMax = 1))
	float EasyStop = 0.98f;
};

enum class EFieldRole : uint8
{
	Keeper,
	Bowler,
	Cover,
	MidWicket,
	LongOff,
	LongOn
};

struct GULLCRICKET_API FFielder
{
	EFieldRole Role = EFieldRole::Cover;
	FVector Position = FVector::ZeroVector;
	/** Cannot move or touch the ball before this time. */
	float ReadyAt = 0.f;
	bool bRunning = false;
};

/** Six fielders, and the one who goes for the ball. Works without a world. */
class GULLCRICKET_API FFieldingTeam
{
public:
	void TakePositions(const FFieldingTuning& InTuning);

	/** Finds who can reach the ball first by running its real flight ahead. Set bKeeperOnly for a ball that was not hit. */
	void PlanChase(const FBallState& Ball, bool bKeeperOnly);

	/** Moves everyone. Returns true at the moment the chaser gets to the ball. */
	bool Advance(const FBallState& Ball);

	/** The keeper and the bowler run to the stumps, ready for a throw, unless they are after the ball. */
	void CoverStumps(float StepSeconds);

	void StopChase();

	/** This fielder missed a throw and needs a moment. INDEX_NONE does nothing. */
	void Distract(int32 Index, float Now);

	/** The chance that the chaser holds on to it. */
	float TakeChance(const FBallState& Ball, bool bCatch, float SecondsSinceHit) const;

	/** The chaser fumbles: the ball spills loose and they need a moment to recover. */
	void Spill(FBallState& Ball, FRandomStream& Random);

	const TArray<FFielder>& GetFielders() const { return Fielders; }
	int32 GetChaser() const { return Chaser; }
	/** Where and when the chaser will reach the ball. */
	FVector GetChasePoint() const { return ChaseTo; }
	float GetChaseEnd() const { return ChaseEnd; }
	bool IsEmpty() const { return Fielders.IsEmpty(); }

	static FVector HomeOf(EFieldRole Role);

private:
	FFieldingTuning Tuning;
	TArray<FFielder> Fielders;
	int32 Chaser = INDEX_NONE;
	FVector ChaseFrom = FVector::ZeroVector;
	FVector ChaseTo = FVector::ZeroVector;
	float ChaseStart = 0.f;
	float ChaseEnd = 0.f;
};
