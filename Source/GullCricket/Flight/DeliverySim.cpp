#include "Flight/DeliverySim.h"
#include "Flight/BoxGeometry.h"
#include "Rules/BoxCricketRules.h"

namespace
{
	constexpr float DeadSpeed = 150.f;
	constexpr float MaxSecondsAfterHit = 3.5f;
	constexpr float MaxSecondsWithoutHit = 3.5f;
}

void FDeliverySim::Begin(const FDeliveryPlan& Plan, const FBattingTuning& InTuning, int32 Seed)
{
	*this = FDeliverySim();
	Tuning = InTuning;
	Random.Initialize(Seed);
	Ball = Plan.Release;
	PreviousPosition = Ball.Position;
	bDead = false;

	if (Plan.bNoBall)
	{
		Events.Add(FDeliveryEvent(EDeliveryEventType::NoBallCalled));
	}

	FBallState AtBat;
	BatArrival = FBallFlight::PredictAtX(Ball, GullBox::ContactX, AtBat) ? AtBat.Time : MaxSecondsWithoutHit;
}

bool FDeliverySim::Swing(const FVector2D& Aim, bool bLofted)
{
	if (bSwung || bDead)
	{
		return false;
	}
	bSwung = true;
	PendingSwing.Aim = Aim;
	PendingSwing.bLofted = bLofted;
	PendingSwing.TimingError = Ball.Time + Tuning.SwingLead - BatArrival;
	return true;
}

void FDeliverySim::Advance(float Seconds)
{
	Leftover += Seconds;
	while (Leftover >= FBallFlight::StepSeconds)
	{
		Leftover -= FBallFlight::StepSeconds;
		StepOnce();
	}
}

FVector FDeliverySim::GetDisplayPosition() const
{
	return FMath::Lerp(PreviousPosition, Ball.Position, Leftover / FBallFlight::StepSeconds);
}

void FDeliverySim::StepOnce()
{
	PreviousPosition = Ball.Position;
	TArray<FBallContact> Contacts;
	FBallFlight::Step(Ball, Contacts, !bStumpsBroken);

	for (const FBallContact& Contact : Contacts)
	{
		bStumpsBroken |= Contact.Type == EDeliveryEventType::StumpsBroken;
		if (bDead)
		{
			continue;
		}
		Events.Add(FDeliveryEvent(Contact.Type, Contact.Time, Contact.Net));
		const bool bKeeperTakesIt = Contact.Net == ENetType::Keeper && !bHit;
		bDead = Contact.Type == EDeliveryEventType::StumpsBroken || FBoxCricketRules::NetEndsBall(Contact.Net) || bKeeperTakesIt;
	}
	if (bDead)
	{
		return;
	}

	if (bSwung && !bSwingResolved && Ball.Time >= BatArrival)
	{
		MeetBat();
	}

	if (!bHit && !bPassedStumps && Ball.Position.X <= 0.f)
	{
		bPassedStumps = true;
		if (FMath::Abs(Ball.Position.Y) > GullBox::WideLineY || Ball.Position.Z > GullBox::WideHeight)
		{
			Events.Add(FDeliveryEvent(EDeliveryEventType::WideCalled, Ball.Time));
		}
	}

	const bool bStopped = Ball.Velocity.Size() < DeadSpeed && Ball.Position.Z < GullBox::BallRadius * 3.f;
	const float Limit = bHit ? HitTime + MaxSecondsAfterHit : MaxSecondsWithoutHit;
	bDead = bStopped || Ball.Time > Limit;
}

void FDeliverySim::MeetBat()
{
	bSwingResolved = true;
	Quality = FBattingModel::Judge(Tuning, PendingSwing.TimingError, Ball.Position);
	if (Quality == ETimingQuality::Miss)
	{
		return;
	}
	bHit = true;
	HitTime = Ball.Time;
	Ball.SpinKick = 0.f;
	Ball.Velocity = FBattingModel::Strike(Tuning, PendingSwing, Quality, Random);
	Events.Add(FDeliveryEvent(EDeliveryEventType::HitBat, Ball.Time));
}
