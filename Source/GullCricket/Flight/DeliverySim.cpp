#include "Flight/DeliverySim.h"
#include "Flight/BoxGeometry.h"
#include "Rules/BoxCricketRules.h"

namespace
{
	constexpr float DeadSpeed = 150.f;
	constexpr float MaxSecondsAfterHit = 3.5f;
	constexpr float MaxSecondsWithoutHit = 3.5f;
	/** Longest a ball can last once the batters have run. */
	constexpr float MaxSecondsWithRunning = 14.f;
	/** Taken above this height, the ball was in the air and not picked up off the turf. */
	constexpr float CatchHeight = 15.f;
	constexpr float HandHeight = 110.f;
	/** A fielder this close to the stumps can take a throw. */
	constexpr float ReceiverRange = 150.f;
	constexpr float StumpAimHeight = 55.f;
}

void FDeliverySim::Begin(const FDeliveryPlan& Plan, const FBattingTuning& InTuning, int32 Seed, const FFieldingTuning* Fielding, const FRunningTuning* InRunning)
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
	PlaceAtBat = BatArrival < MaxSecondsWithoutHit ? AtBat.Position : Ball.Position;

	if (Fielding)
	{
		Team.TakePositions(*Fielding);
	}
	if (InRunning)
	{
		Running = *InRunning;
		Pair.TakeGuard(Running);
	}
}

bool FDeliverySim::Swing(const FVector2D& Aim, bool bLofted)
{
	if (bSwung || bDead || bPassedStumps)
	{
		return false;
	}
	bSwung = true;
	PendingSwing.Aim = Aim;
	PendingSwing.bLofted = bLofted;
	PendingSwing.TimingError = Ball.Time + Tuning.SwingLead - BatArrival;
	return true;
}

bool FDeliverySim::CanRun() const
{
	return !bDead && Pair.IsActive() && (bHit || bPassedStumps);
}

bool FDeliverySim::CallRun()
{
	if (!CanRun())
	{
		return false;
	}
	Pair.Call(Ball.Time);
	return true;
}

void FDeliverySim::SendBack()
{
	if (CanRun())
	{
		Pair.SendBack(Ball.Time);
	}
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

	if (!bDead)
	{
		if (bHit || Pair.IsRunning())
		{
			Team.CoverStumps(FBallFlight::StepSeconds);
		}
		if (Pair.Advance(Ball.Time, FBallFlight::StepSeconds))
		{
			++RunsCompleted;
			Events.Add(FDeliveryEvent(EDeliveryEventType::RunCompleted, Ball.Time));
		}
	}

	if (Holder != INDEX_NONE)
	{
		StepHeldBall();
	}
	else if (bThrown)
	{
		StepThrow();
	}
	else
	{
		StepLooseBall();
	}
}

void FDeliverySim::StepLooseBall()
{
	TArray<FBallContact> Contacts;
	// Once a fielder has touched it, or it has gone past without being hit, the ball cannot bowl the batter.
	const bool bCanBowl = !bStumpsBroken && !bTouched && (bHit || !bPassedStumps) && !Pair.IsRunning() && RunsCompleted == 0;
	FBallFlight::Step(Ball, Contacts, bCanBowl);

	for (const FBallContact& Contact : Contacts)
	{
		bStumpsBroken |= Contact.Type == EDeliveryEventType::StumpsBroken;
		if (bDead)
		{
			continue;
		}
		bOnTheFull = false;
		Events.Add(FDeliveryEvent(Contact.Type, Contact.Time, Contact.Net));
		const bool bPastKeeper = Contact.Net == ENetType::Keeper && !bHit && !Pair.IsRunning();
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

	if (Pair.IsRunning())
	{
		// Somebody has to fetch it, however slowly it is rolling.
		if (Team.GetChaser() == INDEX_NONE && !Team.IsEmpty() && Ball.Time >= NextPlanAt)
		{
			NextPlanAt = Ball.Time + 0.2f;
			Team.PlanChase(Ball, false);
		}
		bDead = Ball.Time > MaxSecondsWithRunning;
		return;
	}
	const bool bStopped = Ball.Velocity.Size() < DeadSpeed && Ball.Position.Z < GullBox::BallRadius * 3.f && Team.GetChaser() == INDEX_NONE;
	const float Limit = RunsCompleted > 0 ? MaxSecondsWithRunning : bHit ? HitTime + MaxSecondsAfterHit : MaxSecondsWithoutHit;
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
	const bool bFirstTouch = bHit && !bTouched;
	bTouched = true;
	if (Random.FRand() >= Team.TakeChance(Ball, bOnTheFull, SinceHit))
	{
		bDropped |= bOnTheFull;
		Team.Spill(Ball, Random);
		Team.PlanChase(Ball, !bHit && !Pair.IsRunning());
		return;
	}

	Holder = Team.GetChaser();
	ThrowReadyAt = Ball.Time + Running.PickUpSeconds;

	// A shot still on the full is a catch. The rules decide about one taken in the air off a net or a bounce.
	if (bOnTheFull || (bFirstTouch && Ball.Position.Z > CatchHeight))
	{
		Events.Add(FDeliveryEvent(EDeliveryEventType::Caught, Ball.Time));
		bDead = bOnTheFull || !Pair.IsActive();
		return;
	}
	if (!bHit && bSwung && PendingSwing.bLofted && Pair.IsActive() && !Pair.IsRunning() && Random.FRand() < Running.StumpingChance)
	{
		Events.Add(FDeliveryEvent(EDeliveryEventType::Stumped, Ball.Time));
		bStumpsBroken = true;
		bDead = true;
		return;
	}
	Events.Add(FDeliveryEvent(EDeliveryEventType::Fielded, Ball.Time));
	bDead = !Pair.IsActive() || (!bHit && !Pair.IsRunning());
}

void FDeliverySim::StepHeldBall()
{
	Ball.Time += FBallFlight::StepSeconds;
	Ball.Position = Team.GetFielders()[Holder].Position + FVector(0.f, 0.f, HandHeight);
	if (bDead || Ball.Time < ThrowReadyAt)
	{
		return;
	}
	if (!Pair.IsRunning())
	{
		bDead = true;
		return;
	}

	// Standing at the stumps already, the fielder just has to break them.
	for (const EPitchEnd End : { EPitchEnd::Batter, EPitchEnd::Bowler })
	{
		const int32 Out = Pair.OutAt(End);
		if (Out != INDEX_NONE && ReceiverAt(End) == Holder)
		{
			RunOut(End, Out);
			return;
		}
	}

	// Throw to the end with the better chance, and hold on to the ball when there is none.
	const FVector From = Ball.Position;
	const float ToBatter = Pair.SecondsToSafety(EPitchEnd::Batter, Ball.Time) - ThrowSeconds(From, EPitchEnd::Batter);
	const float ToBowler = Pair.SecondsToSafety(EPitchEnd::Bowler, Ball.Time) - ThrowSeconds(From, EPitchEnd::Bowler);
	if (FMath::Max(ToBatter, ToBowler) > -0.25f)
	{
		Throw(ToBatter > ToBowler ? EPitchEnd::Batter : EPitchEnd::Bowler);
	}
}

float FDeliverySim::ThrowSeconds(const FVector& From, EPitchEnd End) const
{
	return FVector::Dist(From, FVector(FRunningPair::StumpsAt(End), 0.f, StumpAimHeight)) / Running.ThrowSpeed;
}

int32 FDeliverySim::ReceiverAt(EPitchEnd End) const
{
	const FVector Stumps(FRunningPair::StumpsAt(End), 0.f, 0.f);
	const TArray<FFielder>& Fielders = Team.GetFielders();
	for (int32 Index = 0; Index < Fielders.Num(); ++Index)
	{
		if (FVector::Dist2D(Fielders[Index].Position, Stumps) < ReceiverRange)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void FDeliverySim::Throw(EPitchEnd End)
{
	Holder = INDEX_NONE;
	bThrown = true;
	ThrowTarget = End;
	ThrowFrom = Ball.Position;
	ThrowStart = Ball.Time;
	ThrowEnd = Ball.Time + FMath::Max(0.05f, ThrowSeconds(ThrowFrom, End));
	Team.StopChase();
}

void FDeliverySim::StepThrow()
{
	Ball.Time += FBallFlight::StepSeconds;
	const FVector Target(FRunningPair::StumpsAt(ThrowTarget), 0.f, StumpAimHeight);
	const float Alpha = FMath::Clamp((Ball.Time - ThrowStart) / (ThrowEnd - ThrowStart), 0.f, 1.f);
	Ball.Position = FMath::Lerp(ThrowFrom, Target, Alpha);
	// A gentle arc that grows with the length of the throw.
	Ball.Position.Z += FMath::Sin(Alpha * PI) * 70.f * (ThrowEnd - ThrowStart);
	if (bDead || Alpha < 1.f)
	{
		return;
	}

	bThrown = false;
	const int32 Receiver = ReceiverAt(ThrowTarget);
	// After one wild throw they take more care, so a single ball cannot give away run after run.
	const float Chance = bOverthrown ? Running.CarefulThrow : Receiver != INDEX_NONE ? Running.GoodThrow : Running.DirectHit;
	const bool bOnTarget = Random.FRand() < Chance;
	const int32 Out = Pair.OutAt(ThrowTarget);
	if (bOnTarget && Out != INDEX_NONE)
	{
		RunOut(ThrowTarget, Out);
		return;
	}
	if (bOnTarget && Receiver != INDEX_NONE)
	{
		Holder = Receiver;
		ThrowReadyAt = Ball.Time + Running.PickUpSeconds * 0.5f;
		return;
	}

	// Past the stumps and away. The batters can take more runs.
	bOverthrown = true;
	const FVector Onward = (FVector(Target.X, Target.Y, 0.f) - FVector(ThrowFrom.X, ThrowFrom.Y, 0.f)).GetSafeNormal();
	Ball.Velocity = Onward.RotateAngleAxis(Random.FRandRange(-20.f, 20.f), FVector::UpVector) * Random.FRandRange(500.f, 800.f);
	Team.Distract(Receiver, Ball.Time);
	Team.PlanChase(Ball, false);
}

void FDeliverySim::RunOut(EPitchEnd End, int32 Runner)
{
	FDeliveryEvent Event(EDeliveryEventType::RunOut, Ball.Time);
	Event.bStrikerOut = Runner == 0;
	Event.bAtBattersEnd = End == EPitchEnd::Batter;
	Events.Add(Event);
	bStumpsBroken |= End == EPitchEnd::Batter;
	bDead = true;
}

float FDeliverySim::SecondsUntilThrownIn() const
{
	const float Now = Ball.Time;
	if (bThrown)
	{
		return ThrowEnd - Now;
	}
	const bool bHeld = Holder != INDEX_NONE;
	if (!bHeld && Team.GetChaser() == INDEX_NONE)
	{
		return 3.f;
	}
	const FVector From = bHeld ? Ball.Position : Team.GetChasePoint();
	const float Ready = bHeld ? ThrowReadyAt : Team.GetChaseEnd() + Running.PickUpSeconds;
	return FMath::Max(0.f, Ready - Now) + FMath::Min(ThrowSeconds(From, EPitchEnd::Batter), ThrowSeconds(From, EPitchEnd::Bowler));
}
