#include "Flight/DeliveryPlanner.h"
#include "Flight/BoxGeometry.h"

FDeliveryPlan FDeliveryPlanner::Plan(const FBowlingTuning& Tuning, FRandomStream& Random)
{
	FDeliveryPlan Plan;
	Plan.bNoBall = Random.FRand() < Tuning.NoBallChance;
	Plan.Release.Position = ReleasePoint();
	Plan.Release.SpinKick = Random.FRandRange(-Tuning.MaxSpinKick, Tuning.MaxSpinKick);

	const float Speed = Random.FRandRange(Tuning.Speed.X, Tuning.Speed.Y);
	const float Length = Random.FRandRange(Tuning.Length.X, Tuning.Length.Y);
	float Line = Random.FRandRange(Tuning.Line.X, Tuning.Line.Y);
	if (Random.FRand() < Tuning.WideChance)
	{
		Line = GullBox::WideLineY + Random.FRandRange(15.f, 45.f);
	}

	// Aim, see where the ball crosses the stumps after spin, and correct the pitching point to match the line.
	FVector Target(Length, Line, GullBox::BallRadius);
	for (int32 Pass = 0; Pass < 4; ++Pass)
	{
		Plan.Release.Velocity = FBallFlight::AimAt(Plan.Release.Position, Target, Speed);
		FBallState AtStumps;
		if (!FBallFlight::PredictAtX(Plan.Release, 0.f, AtStumps))
		{
			break;
		}
		Target.Y += Line - AtStumps.Position.Y;
	}

	FBallFlight::PredictFirstBounce(Plan.Release, Plan.PitchPoint);
	return Plan;
}
