#include "Flight/ComputerBatter.h"
#include "Flight/BoxGeometry.h"

void FComputerBatter::Face(const FComputerBattingTuning& Tuning, const FDeliveryPlan& Plan, float Pressure, FRandomStream& Random)
{
	*this = FComputerBatter();

	// Two random numbers added together make small errors common and big ones rare.
	Error = (Random.FRandRange(-1.f, 1.f) + Random.FRandRange(-1.f, 1.f)) * Tuning.TimingSpread * 1.22f * (1.f + Plan.Difficulty);
	bLofted = Random.FRand() < Tuning.LoftChance + Tuning.ExtraLoftUnderPressure * Pressure;

	Caution = Tuning.RunCaution * (1.f - Pressure) + Random.FRandRange(-Tuning.RunMisjudgement, Tuning.RunMisjudgement);

	FBallState AtStumps;
	const bool bReaches = FBallFlight::PredictAtX(Plan.Release, 0.f, AtStumps);
	bLeaves = bReaches && FMath::Abs(AtStumps.Position.Y) > GullBox::WideLineY && Random.FRand() < 0.8f;

	// Aim between the fielders more often than not: straight, either side of cover and mid-wicket, or square.
	const float Gaps[] = { 0.f, 14.f, -14.f, 55.f, -55.f, 85.f, -85.f };
	const float Degrees = Gaps[Random.RandRange(0, UE_ARRAY_COUNT(Gaps) - 1)] + Random.FRandRange(-12.f, 12.f);
	Aim = FVector2D(FMath::Sin(FMath::DegreesToRadians(Degrees)), FMath::Cos(FMath::DegreesToRadians(Degrees)));
}

bool FComputerBatter::WantsToSwing(const FDeliverySim& Sim, float SwingLead) const
{
	return !bLeaves && !Sim.HasSwung() && !Sim.IsDead() && Sim.TimeToBat() <= SwingLead - Error;
}

bool FComputerBatter::WantsToRun(const FDeliverySim& Sim) const
{
	// Never run on a ball in the air, which might be caught, or once a fielder has it.
	if (!Sim.CanRun() || Sim.GetRunners().IsRunning() || Sim.GetHolder() != INDEX_NONE || !Sim.HasSettled())
	{
		return false;
	}
	return Sim.SecondsUntilThrownIn() - Sim.GetRunners().SecondsForNextRun() > Caution;
}

void FComputerBatter::PlayOut(FDeliverySim& Sim, const FComputerBatter& Batter, float SwingLead)
{
	// The limit is far longer than any ball lasts. It only guards against a ball that never dies.
	for (float Clock = 0.f; !Sim.IsDead() && Clock < 20.f; Clock += FBallFlight::StepSeconds)
	{
		if (Batter.WantsToSwing(Sim, SwingLead))
		{
			Sim.Swing(Batter.GetAim(), Batter.IsLofted());
		}
		if (Batter.WantsToRun(Sim))
		{
			Sim.CallRun();
		}
		Sim.Advance(FBallFlight::StepSeconds * 1.001f);
	}
}

float FComputerBatter::PressureFor(int32 RunsNeeded, int32 BallsLeft)
{
	if (RunsNeeded <= 0 || BallsLeft <= 0)
	{
		return 0.f;
	}
	const float PerBall = RunsNeeded / float(BallsLeft);
	return FMath::Clamp((PerBall - 1.f) / 2.5f, 0.f, 1.f);
}
