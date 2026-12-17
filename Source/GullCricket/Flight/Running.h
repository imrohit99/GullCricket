#pragma once

#include "CoreMinimal.h"
#include "Running.generated.h"

/** Running and throwing numbers to tune by playing. Distances are in cm and times in seconds. */
USTRUCT(BlueprintType)
struct GULLCRICKET_API FRunningTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Running")
	float RunSpeed = 820.f;

	/** Time to set off, and to turn for another run or go back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Running")
	float TurnSeconds = 0.12f;

	/** How far the non-striker has walked in when the ball is hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Running")
	float BackingUp = 120.f;

	/** Time from picking the ball up to throwing it. Nobody running by then makes the ball dead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwing")
	float PickUpSeconds = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwing")
	float ThrowSpeed = 1500.f;

	/** Chance that a throw is gathered at the stumps when someone is there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwing", meta = (ClampMin = 0, ClampMax = 1))
	float GoodThrow = 0.85f;

	/** Chance of a direct hit when nobody is at the stumps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwing", meta = (ClampMin = 0, ClampMax = 1))
	float DirectHit = 0.4f;

	/** Chance that a throw is good once there has already been a wild one on the same ball. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwing", meta = (ClampMin = 0, ClampMax = 1))
	float CarefulThrow = 0.97f;

	/** Chance of being stumped after missing a lofted shot, when the keeper takes the ball. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stumping", meta = (ClampMin = 0, ClampMax = 1))
	float StumpingChance = 0.35f;
};

enum class EPitchEnd : uint8
{
	Batter,
	Bowler
};

struct GULLCRICKET_API FRunner
{
	float X = 0.f;
	EPitchEnd GoingTo = EPitchEnd::Batter;
};

/** The two batters running. Runner 0 faced the ball. Works without a world. */
class GULLCRICKET_API FRunningPair
{
public:
	void TakeGuard(const FRunningTuning& InTuning);

	/** Sets off, or asks for one more run when they are already going. */
	void Call(float Now);

	/** Both turn round and go back. The run does not count. */
	void SendBack(float Now);

	/** Moves them one step. Returns true at the moment a run is completed. */
	bool Advance(float Now, float StepSeconds);

	bool IsActive() const { return bActive; }
	bool IsRunning() const { return bRunning; }
	bool IsGoingBack() const { return bRunning && bGoingBack; }
	const FRunner& GetRunner(int32 Index) const { return Runners[Index]; }

	/** The runner who would be out if the stumps at this end were broken now, or INDEX_NONE. */
	int32 OutAt(EPitchEnd End) const;

	/** Seconds until whoever is heading for this end is safe. */
	float SecondsToSafety(EPitchEnd End, float Now) const;

	/** Seconds to finish a run called now. */
	float SecondsForNextRun() const;

	static float CreaseAt(EPitchEnd End);
	static float StumpsAt(EPitchEnd End);

private:
	void SetOff(float Now);
	static EPitchEnd Other(EPitchEnd End) { return End == EPitchEnd::Batter ? EPitchEnd::Bowler : EPitchEnd::Batter; }
	static float Remaining(const FRunner& Runner);

	FRunningTuning Tuning;
	FRunner Runners[2];
	float MoveAt = 0.f;
	bool bActive = false;
	bool bRunning = false;
	bool bGoingBack = false;
	bool bAnother = false;
};
