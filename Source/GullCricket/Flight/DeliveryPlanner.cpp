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

EReleaseQuality FDeliveryPlanner::JudgeRelease(const FBowlingTuning& Tuning, float Error)
{
	if (Error > Tuning.OverstepAfter)
	{
		return EReleaseQuality::Overstepped;
	}
	const float Size = FMath::Abs(Error);
	return Size <= Tuning.PerfectRelease ? EReleaseQuality::Perfect : Size <= Tuning.GoodRelease ? EReleaseQuality::Good : EReleaseQuality::Loose;
}

FVector2D FDeliveryPlanner::ClampSpot(const FVector2D& Spot)
{
	return FVector2D(FMath::Clamp(Spot.X, 120.0, 900.0), FMath::Clamp(Spot.Y, -60.0, 70.0));
}

FDeliveryPlan FDeliveryPlanner::PlanChosen(const FBowlingTuning& Tuning, EDeliveryStyle Style, const FVector2D& Spot, float Error, FRandomStream& Random)
{
	const EReleaseQuality Quality = JudgeRelease(Tuning, Error);
	const bool bSpin = Style == EDeliveryStyle::OffSpin || Style == EDeliveryStyle::LegSpin;

	// A poor release scatters the ball and takes pace and spin off it.
	float Scatter = 0.f;
	float Snap = 1.f;
	if (Quality == EReleaseQuality::Good)
	{
		Scatter = 0.35f;
		Snap = 0.95f;
	}
	else if (Quality != EReleaseQuality::Perfect)
	{
		Scatter = 1.f;
		Snap = 0.82f;
	}

	FDeliveryPlan Plan;
	Plan.bNoBall = Quality == EReleaseQuality::Overstepped;
	Plan.Release.Position = ReleasePoint();
	const float Speed = (Style == EDeliveryStyle::Fast ? 2350.f : Style == EDeliveryStyle::Medium ? 1950.f : 1500.f) * Snap;
	// Off spin turns in towards a right-hander's legs, and leg spin turns away.
	Plan.Release.SpinKick = (Style == EDeliveryStyle::OffSpin ? -150.f : Style == EDeliveryStyle::LegSpin ? 150.f : Random.FRandRange(-35.f, 35.f)) * Snap;

	FVector2D Landing = ClampSpot(Spot);
	Landing += FVector2D(Random.FRandRange(-140.f, 140.f), Random.FRandRange(-45.f, 45.f)) * Scatter;
	Landing.X = FMath::Max(Landing.X, 60.0);
	Plan.Release.Velocity = FBallFlight::AimAt(Plan.Release.Position, FVector(Landing.X, Landing.Y, GullBox::BallRadius), Speed);
	FBallFlight::PredictFirstBounce(Plan.Release, Plan.PitchPoint);

	// Pace, sharp spin and a full length all make the ball harder to time, but only when it is let go well.
	const float Full = FMath::Clamp(1.f - FMath::Abs(Landing.X - 260.f) / 260.f, 0.f, 1.f);
	const float Skill = Quality == EReleaseQuality::Perfect ? 1.f : Quality == EReleaseQuality::Good ? 0.5f : 0.f;
	Plan.Difficulty = Skill * ((Style == EDeliveryStyle::Medium ? 0.1f : bSpin ? 0.3f : 0.35f) + 0.4f * Full);
	return Plan;
}
