#pragma once

#include "CoreMinimal.h"
#include "Flight/BallFlight.h"
#include "Flight/Batting.h"
#include "Flight/DeliveryPlanner.h"
#include "Rules/DeliveryTypes.h"

/**
 * One ball from release to dead, including the swing. It needs no world, so tests can play whole overs.
 * It only records facts. FBoxCricketRules decides what they are worth.
 */
class GULLCRICKET_API FDeliverySim
{
public:
	void Begin(const FDeliveryPlan& Plan, const FBattingTuning& InTuning, int32 Seed);

	/** Swings the bat. Only the first swing of each ball counts. Returns false if it was ignored. */
	bool Swing(const FVector2D& Aim, bool bLofted);

	/** Moves time on in fixed steps. The ball keeps rolling for show after it is dead. */
	void Advance(float Seconds);

	bool IsDead() const { return bDead; }
	bool HasSwung() const { return bSwung; }
	bool WasHit() const { return bHit; }
	bool AreStumpsBroken() const { return bStumpsBroken; }
	ETimingQuality GetQuality() const { return Quality; }
	float GetTimingError() const { return PendingSwing.TimingError; }
	const TArray<FDeliveryEvent>& GetEvents() const { return Events; }
	const FBallState& GetBall() const { return Ball; }

	/** Position smoothed between fixed steps. */
	FVector GetDisplayPosition() const;

	/** Seconds until the ball reaches the bat. Negative once it has gone past. */
	float TimeToBat() const { return BatArrival - Ball.Time; }

private:
	void StepOnce();
	void MeetBat();

	FBattingTuning Tuning;
	FRandomStream Random;
	FBallState Ball;
	FVector PreviousPosition = FVector::ZeroVector;
	TArray<FDeliveryEvent> Events;
	FSwing PendingSwing;
	ETimingQuality Quality = ETimingQuality::Miss;
	float Leftover = 0.f;
	float BatArrival = 0.f;
	float HitTime = 0.f;
	bool bSwung = false;
	bool bSwingResolved = false;
	bool bHit = false;
	bool bPassedStumps = false;
	bool bStumpsBroken = false;
	bool bDead = true;
};
