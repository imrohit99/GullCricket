#pragma once

#include "CoreMinimal.h"
#include "Game/CricketerAnim.h"

/**
 * The positions a cricketer moves through, set by eye from match photographs.
 * Places are in the body's own space: it faces +Y, its right is -X, and Z is up. docs/POSES.md describes each one.
 */
namespace CricketPoses
{
	/** A pose with a bat in it. The hands follow the bat. */
	struct FBatting
	{
		FCricketerPose Body;
		/** The middle of the grip. */
		FVector Hands = FVector::ZeroVector;
		/** From the handle towards the toe of the bat. */
		FVector Blade = FVector(0.f, 0.f, -1.f);
		/** The way the face of the bat looks. */
		FVector Face = FVector(1.f, 0.f, 0.f);

		static FBatting Blend(const FBatting& A, const FBatting& B, float Alpha);
		FTransform BatTransform() const;
	};

	/** A right-hander side-on, with the bowler to their left. */
	FBatting BattingStance();

	/** How far to lean out to the off side so the bat meets a ball this far from the batter. Nobody can reach them all. */
	float ReachFor(float BallFromFeet);

	/** Striding out and lifting the bat as the ball comes. TimeToBall is in seconds, and Reach is from ReachFor. */
	FBatting GettingReady(float TimeToBall, float Reach = 0.f);

	/**
	 * The whole shot, starting from how the batter stands now. Time runs from 0, meets the ball at Lead, and settles about a second later.
	 * Angle is the aim in degrees off straight, and positive is the off side. FromTimeToBall is how ready From was, as for GettingReady.
	 */
	FBatting Shot(const FBatting& From, float Time, float Lead, float Angle, bool bLofted, float Reach = 0.f, float FromTimeToBall = 0.15f);

	/** Leaning on the bat at the bowler's end. */
	FBatting WaitingWithBat();

	/** Seconds from release. Negative is before the ball leaves the hand. */
	FCricketerPose BowlingAction(float FromRelease);
	/** The action starts this long before release, and has finished this long after. */
	constexpr float BowlingStart = -0.55f;
	constexpr float BowlingEnd = 1.1f;

	FCricketerPose HoldingBallAtMark();
	FCricketerPose KeeperCrouch();
	FCricketerPose FielderReady();
	FCricketerPose HoldingBall();
	FCricketerPose PickingUp();

	/** Alpha runs from 0, as the arm goes back, to 1, after the follow-through. The ball goes at ThrowRelease. */
	FCricketerPose Throwing(float Alpha);
}
