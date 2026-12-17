#include "Flight/DeliverySim.h"
#include "Flight/BoxGeometry.h"
#include "Rules/BoxCricketRules.h"

namespace
{
	constexpr float DeadSpeed = 150.f;
	constexpr float MaxSecondsAfterHit = 3.5f;
	constexpr float MaxSecondsWithoutHit = 3.5f;
	/** Taken above this height, the ball was in the air and not picked up off the turf. */
	constexpr float CatchHeight = 15.f;
}

void FDeliverySim::Begin(const FDeliveryPlan& Plan, const FBattingTuning& InTuning, int32 Seed, const FFieldingTuning* Fielding)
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

	if (Fielding)
	{
		Team.TakePositions(*Fielding);
	}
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
	if (Holder != INDEX_NONE)
	{
		return;
	}

	TArray<FBallContact> Contacts;
	FBallFlight::Step(Ball, Contacts, !bStumpsBroken);

	for (const FBallContact& Contact : Contacts)
	{
		bStumpsBroken |= Contact.Type == EDeliveryEventType::StumpsBroken;
		if (bDead)
		{
			continue;
		}
		bOnTheFull = false;
		Events.Add(FDeliveryEvent(Contact.Type, Contact.Time, Contact.Net));
		const bool bPastKeeper = Contact.Net == ENetType::Keeper && !bHit;
		bDead = Contact.Type == EDeliveryEventType::StumpsBroken || FBoxCricketRules::NetEndsBall(Contact.Net) || bPastKeeper;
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
		Team.PlanChase(Ball, true);
	}

	if (Team.Advance(Ball))
	{
		TakeBall();
		if (bDead)
		{
			return;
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
	bOnTheFull = true;
	HitTime = Ball.Time;
	Ball.SpinKick = 0.f;
	Ball.Velocity = FBattingModel::Strike(Tuning, PendingSwing, Quality, Random);
	Events.Add(FDeliveryEvent(EDeliveryEventType::HitBat, Ball.Time));
	Team.PlanChase(Ball, false);
}

void FDeliverySim::TakeBall()
{
	const float SinceHit = bHit ? Ball.Time - HitTime : 1.f;
	if (Random.FRand() >= Team.TakeChance(Ball, bOnTheFull, SinceHit))
	{
		bDropped |= bOnTheFull;
		Team.Spill(Ball, Random);
		Team.PlanChase(Ball, !bHit);
		return;
	}

	const bool bInTheAir = bHit && Ball.Position.Z > CatchHeight;
	Holder = Team.GetChaser();
	Events.Add(FDeliveryEvent(bInTheAir ? EDeliveryEventType::Caught : EDeliveryEventType::Fielded, Ball.Time));
	bDead = true;
}
