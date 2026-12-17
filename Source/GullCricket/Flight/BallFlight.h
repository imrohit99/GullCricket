#pragma once

#include "CoreMinimal.h"
#include "Rules/DeliveryTypes.h"

struct GULLCRICKET_API FBallState
{
	FVector Position = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	/** Sideways speed added when the ball first pitches, in cm/s. */
	float SpinKick = 0.f;
	/** Seconds since release. */
	float Time = 0.f;
};

struct GULLCRICKET_API FBallContact
{
	EDeliveryEventType Type = EDeliveryEventType::Bounced;
	ENetType Net = ENetType::None;
	FVector Position = FVector::ZeroVector;
	float Time = 0.f;
	float Speed = 0.f;
};

/**
 * Tennis-ball flight inside the box: gravity, drag, bounce and nets.
 * The live ball, the pitch marker and the bowler's aim all use this, so predictions match what happens.
 */
class GULLCRICKET_API FBallFlight
{
public:
	static constexpr float StepSeconds = 1.f / 240.f;

	/** Moves the ball one fixed step and adds anything it touched to OutContacts. */
	static void Step(FBallState& Ball, TArray<FBallContact>& OutContacts, bool bStumpsStanding = true);

	/** Runs the ball on until it crosses the given X, moving either way. Returns false if it never does. */
	static bool PredictAtX(FBallState Ball, float X, FBallState& OutAtX, float MaxSeconds = 4.f);

	/** Finds where the ball first bounces. Returns false if it never does. */
	static bool PredictFirstBounce(FBallState Ball, FVector& OutPoint, float MaxSeconds = 4.f);

	/** Velocity that pitches the ball on Target when released from Start at Speed. */
	static FVector AimAt(const FVector& Start, const FVector& Target, float Speed);

private:
	static void Accelerate(FBallState& Ball);
};
