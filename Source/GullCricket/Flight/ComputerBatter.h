#pragma once

#include "CoreMinimal.h"
#include "Flight/DeliverySim.h"
#include "ComputerBatter.generated.h"

/** How well and how boldly the computer bats. */
USTRUCT(BlueprintType)
struct GULLCRICKET_API FComputerBattingTuning
{
	GENERATED_BODY()

	/** Typical timing error in seconds. Smaller is a better batter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Computer")
	float TimingSpread = 0.072f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Computer", meta = (ClampMin = 0, ClampMax = 1))
	float LoftChance = 0.3f;

	/** Added to the loft chance when the runs needed are climbing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Computer", meta = (ClampMin = 0, ClampMax = 1))
	float ExtraLoftUnderPressure = 0.35f;

	/** Seconds in hand it likes to have before running. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Computer")
	float RunCaution = 0.12f;

	/** How far it can misjudge a run, in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Computer")
	float RunMisjudgement = 0.5f;
};

/** Plays one ball for the computer: picks a shot when the ball is bowled and swings at the right moment. */
class GULLCRICKET_API FComputerBatter
{
public:
	/** Pressure runs from 0, with nothing to chase, to 1, when nearly every ball must go for six. */
	void Face(const FComputerBattingTuning& Tuning, const FDeliveryPlan& Plan, float Pressure, FRandomStream& Random);

	/** True once, at the moment to swing. */
	bool WantsToSwing(const FDeliverySim& Sim, float SwingLead) const;

	/** True when a run looks safe enough. Ask every frame while the ball is live. */
	bool WantsToRun(const FDeliverySim& Sim) const;

	FVector2D GetAim() const { return Aim; }
	bool IsLofted() const { return bLofted; }

	/** Plays a whole ball at once, with no waiting. */
	static void PlayOut(FDeliverySim& Sim, const FComputerBatter& Batter, float SwingLead);

	/** Pressure from the runs needed for each ball left. */
	static float PressureFor(int32 RunsNeeded, int32 BallsLeft);

private:
	FVector2D Aim = FVector2D(0.f, 1.f);
	float Error = 0.f;
	/** Seconds in hand the computer wants before it runs. */
	float Caution = 0.f;
	bool bLofted = false;
	bool bLeaves = false;
};
