#pragma once

#include "CoreMinimal.h"
#include "Flight/BallFlight.h"
#include "Flight/Batting.h"
#include "Flight/DeliveryPlanner.h"
#include "Flight/Fielding.h"
#include "Flight/Running.h"
#include "Rules/DeliveryTypes.h"

/**
 * One ball from release to dead, including the swing, the fielding and the running.
 * It needs no world, so tests can play whole matches. It only records facts. FBoxCricketRules decides what they are worth.
 */
class GULLCRICKET_API FDeliverySim
{
public:
	/** Leave Fielding empty to play without fielders, and Running empty when nobody can run. */
	void Begin(const FDeliveryPlan& Plan, const FBattingTuning& InTuning, int32 Seed, const FFieldingTuning* Fielding = nullptr, const FRunningTuning* InRunning = nullptr);

	/** Swings the bat. Only the first swing of each ball counts. Returns false if it was ignored. */
	bool Swing(const FVector2D& Aim, bool bLofted);

	/** Calls a run, or one more while they are running. Returns false if they cannot run now. */
	bool CallRun();

	/** Tells the batters to go back. */
	void SendBack();

	/** Moves time on in fixed steps. A loose ball keeps rolling for show after it is dead. */
	void Advance(float Seconds);

	bool IsDead() const { return bDead; }
	bool HasSwung() const { return bSwung; }
	bool WasHit() const { return bHit; }
	bool WasDropped() const { return bDropped; }
	bool WasOverthrown() const { return bOverthrown; }
	bool AreStumpsBroken() const { return bStumpsBroken; }
	ETimingQuality GetQuality() const { return Quality; }
	float GetTimingError() const { return PendingSwing.TimingError; }
	const TArray<FDeliveryEvent>& GetEvents() const { return Events; }
	const FBallState& GetBall() const { return Ball; }
	const FFieldingTeam& GetTeam() const { return Team; }
	const FRunningPair& GetRunners() const { return Pair; }
	int32 GetRunsCompleted() const { return RunsCompleted; }

	/** The fielder with the ball in hand, or INDEX_NONE. */
	int32 GetHolder() const { return Holder; }

	/** Position smoothed between fixed steps. */
	FVector GetDisplayPosition() const;

	/** Seconds until the ball reaches the bat. Negative once it has gone past. */
	float TimeToBat() const { return BatArrival - Ball.Time; }

	/** Where the ball is when it reaches the bat. */
	const FVector& GetPlaceAtBat() const { return PlaceAtBat; }

	bool CanRun() const;

	/** A large number when the ball has not been hit. */
	float SecondsSinceHit() const { return bHit ? Ball.Time - HitTime : 100.f; }

	/** True once a hit ball can no longer be caught on the full, or an unhit one has got past the keeper. */
	bool HasSettled() const { return bHit ? !bOnTheFull : bTouched; }

	/** A fair guess at how long before the ball could be at the stumps. */
	float SecondsUntilThrownIn() const;

private:
	void StepOnce();
	void StepLooseBall();
	void StepHeldBall();
	void StepThrow();
	void MeetBat();
	void TakeBall();
	void Throw(EPitchEnd End);
	void RunOut(EPitchEnd End, int32 Runner);

	/** The fielder standing at these stumps, or INDEX_NONE. */
	int32 ReceiverAt(EPitchEnd End) const;
	float ThrowSeconds(const FVector& From, EPitchEnd End) const;

	FBattingTuning Tuning;
	FRunningTuning Running;
	FRandomStream Random;
	FBallState Ball;
	FFieldingTeam Team;
	FRunningPair Pair;
	FVector PreviousPosition = FVector::ZeroVector;
	TArray<FDeliveryEvent> Events;
	FSwing PendingSwing;
	ETimingQuality Quality = ETimingQuality::Miss;
	int32 Holder = INDEX_NONE;
	int32 RunsCompleted = 0;
	float Leftover = 0.f;
	float BatArrival = 0.f;
	FVector PlaceAtBat = FVector::ZeroVector;
	float HitTime = 0.f;
	float ThrowReadyAt = 0.f;
	float NextPlanAt = 0.f;

	FVector ThrowFrom = FVector::ZeroVector;
	float ThrowStart = 0.f;
	float ThrowEnd = 0.f;
	EPitchEnd ThrowTarget = EPitchEnd::Batter;
	bool bThrown = false;

	bool bSwung = false;
	bool bSwingResolved = false;
	bool bHit = false;
	/** Off the bat and not yet touched the turf or a net. */
	bool bOnTheFull = false;
	/** A fielder has touched it, even if they did not hold it. */
	bool bTouched = false;
	bool bDropped = false;
	bool bOverthrown = false;
	bool bPassedStumps = false;
	bool bStumpsBroken = false;
	bool bDead = true;
};
