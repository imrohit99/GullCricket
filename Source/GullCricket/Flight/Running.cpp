#include "Flight/Running.h"
#include "Flight/BoxGeometry.h"

float FRunningPair::CreaseAt(EPitchEnd End)
{
	return End == EPitchEnd::Batter ? GullBox::CreaseX : GullBox::PitchLength - GullBox::CreaseX;
}

float FRunningPair::StumpsAt(EPitchEnd End)
{
	return End == EPitchEnd::Batter ? 0.f : GullBox::PitchLength;
}

float FRunningPair::Remaining(const FRunner& Runner)
{
	const float Crease = CreaseAt(Runner.GoingTo);
	return FMath::Max(0.f, Runner.GoingTo == EPitchEnd::Batter ? Runner.X - Crease : Crease - Runner.X);
}

void FRunningPair::TakeGuard(const FRunningTuning& InTuning)
{
	*this = FRunningPair();
	Tuning = InTuning;
	bActive = true;
	Runners[0].X = GullBox::ContactX - 25.f;
	Runners[0].GoingTo = EPitchEnd::Batter;
	Runners[1].X = CreaseAt(EPitchEnd::Bowler) - Tuning.BackingUp;
	Runners[1].GoingTo = EPitchEnd::Bowler;
}

void FRunningPair::SetOff(float Now)
{
	for (FRunner& Runner : Runners)
	{
		Runner.GoingTo = Other(Runner.GoingTo);
	}
	MoveAt = Now + Tuning.TurnSeconds;
	bRunning = true;
	bGoingBack = false;
	bAnother = false;
}

void FRunningPair::Call(float Now)
{
	if (!bActive)
	{
		return;
	}
	if (bRunning)
	{
		bAnother = !bGoingBack;
		return;
	}
	SetOff(Now);
}

void FRunningPair::SendBack(float Now)
{
	if (!bRunning || bGoingBack)
	{
		return;
	}
	SetOff(Now);
	bGoingBack = true;
}

bool FRunningPair::Advance(float Now, float StepSeconds)
{
	if (!bRunning || Now < MoveAt)
	{
		return false;
	}
	for (FRunner& Runner : Runners)
	{
		const float Move = FMath::Min(Tuning.RunSpeed * StepSeconds, Remaining(Runner));
		Runner.X += Runner.GoingTo == EPitchEnd::Batter ? -Move : Move;
	}
	if (Remaining(Runners[0]) > 0.f || Remaining(Runners[1]) > 0.f)
	{
		return false;
	}

	const bool bCompleted = !bGoingBack;
	const bool bGoAgain = bAnother;
	bRunning = false;
	bGoingBack = false;
	bAnother = false;
	if (bGoAgain)
	{
		SetOff(Now);
	}
	return bCompleted;
}

int32 FRunningPair::OutAt(EPitchEnd End) const
{
	if (!bRunning)
	{
		return INDEX_NONE;
	}
	// Whoever is nearer the broken stumps is out, unless they are past the crease at that end.
	const float Stumps = StumpsAt(End);
	const int32 Nearest = FMath::Abs(Runners[0].X - Stumps) <= FMath::Abs(Runners[1].X - Stumps) ? 0 : 1;
	const float Crease = CreaseAt(End);
	const bool bSafe = End == EPitchEnd::Batter ? Runners[Nearest].X <= Crease + 0.01f : Runners[Nearest].X >= Crease - 0.01f;
	return bSafe ? INDEX_NONE : Nearest;
}

float FRunningPair::SecondsToSafety(EPitchEnd End, float Now) const
{
	if (!bRunning)
	{
		return 0.f;
	}
	const FRunner& Runner = Runners[0].GoingTo == End ? Runners[0] : Runners[1];
	return FMath::Max(0.f, MoveAt - Now) + Remaining(Runner) / Tuning.RunSpeed;
}

float FRunningPair::SecondsForNextRun() const
{
	const float Length = CreaseAt(EPitchEnd::Bowler) - CreaseAt(EPitchEnd::Batter);
	return Tuning.TurnSeconds + Length / Tuning.RunSpeed;
}
