#include "Flight/Fielding.h"
#include "Flight/BoxGeometry.h"
#include "Rules/BoxCricketRules.h"

namespace
{
	constexpr float LookAheadSeconds = 3.5f;
	/** The bowler is still following through when the ball is hit. */
	constexpr float BowlerExtraReaction = 0.2f;
	constexpr float FumbleSeconds = 0.6f;
	constexpr EFieldRole AllRoles[] = { EFieldRole::Keeper, EFieldRole::Bowler, EFieldRole::Cover, EFieldRole::MidWicket, EFieldRole::LongOff, EFieldRole::LongOn };
}

FVector FFieldingTeam::HomeOf(EFieldRole Role)
{
	switch (Role)
	{
	case EFieldRole::Keeper:
		return FVector(-270.f, 50.f, 0.f);
	case EFieldRole::Bowler:
		return FVector(1560.f, -70.f, 0.f);
	case EFieldRole::Cover:
		return FVector(800.f, 470.f, 0.f);
	case EFieldRole::MidWicket:
		return FVector(800.f, -470.f, 0.f);
	case EFieldRole::LongOff:
		return FVector(2050.f, 440.f, 0.f);
	case EFieldRole::LongOn:
	default:
		return FVector(2050.f, -440.f, 0.f);
	}
}

void FFieldingTeam::TakePositions(const FFieldingTuning& InTuning)
{
	*this = FFieldingTeam();
	Tuning = InTuning;
	for (const EFieldRole Role : AllRoles)
	{
		FFielder& Fielder = Fielders.AddDefaulted_GetRef();
		Fielder.Role = Role;
		Fielder.Position = HomeOf(Role);
	}
}

void FFieldingTeam::PlanChase(const FBallState& Ball, bool bKeeperOnly)
{
	Chaser = INDEX_NONE;
	for (FFielder& Fielder : Fielders)
	{
		Fielder.bRunning = false;
	}

	const float Now = Ball.Time;
	auto ReadyTime = [&](const FFielder& Fielder)
	{
		// The keeper watches an unhit ball all the way, so needs no time to react to it.
		const float Reaction = bKeeperOnly ? 0.f : Tuning.ReactionSeconds + (Fielder.Role == EFieldRole::Bowler ? BowlerExtraReaction : 0.f);
		return FMath::Max(Now + Reaction, Fielder.ReadyAt);
	};

	FBallState Ahead = Ball;
	TArray<FBallContact> Contacts;
	while (Ahead.Time < Now + LookAheadSeconds)
	{
		Contacts.Reset();
		FBallFlight::Step(Ahead, Contacts, false);
		for (const FBallContact& Contact : Contacts)
		{
			if (FBoxCricketRules::NetEndsBall(Contact.Net))
			{
				return;
			}
		}
		if (Ahead.Position.Z > Tuning.ReachHeight)
		{
			continue;
		}

		float Nearest = TNumericLimits<float>::Max();
		for (int32 Index = 0; Index < Fielders.Num(); ++Index)
		{
			const FFielder& Fielder = Fielders[Index];
			const float Ready = ReadyTime(Fielder);
			if ((bKeeperOnly && Fielder.Role != EFieldRole::Keeper) || Ahead.Time < Ready)
			{
				continue;
			}
			const float Distance = FVector::Dist2D(Fielder.Position, Ahead.Position);
			if (Distance <= Tuning.Reach + (Ahead.Time - Ready) * Tuning.RunSpeed && Distance < Nearest)
			{
				Nearest = Distance;
				Chaser = Index;
				ChaseStart = Ready;
			}
		}

		if (Chaser != INDEX_NONE)
		{
			ChaseEnd = Ahead.Time;
			ChaseFrom = Fielders[Chaser].Position;
			const FVector Ground(Ahead.Position.X, Ahead.Position.Y, 0.f);
			const float RunLimit = FMath::Max(0.f, ChaseEnd - ChaseStart) * Tuning.RunSpeed;
			ChaseTo = ChaseFrom + (Ground - ChaseFrom).GetClampedToMaxSize(RunLimit);
			return;
		}
	}
}

bool FFieldingTeam::Advance(const FBallState& Ball)
{
	if (Chaser == INDEX_NONE)
	{
		return false;
	}
	FFielder& Fielder = Fielders[Chaser];
	const float Alpha = ChaseEnd > ChaseStart ? FMath::Clamp((Ball.Time - ChaseStart) / (ChaseEnd - ChaseStart), 0.f, 1.f) : 1.f;
	Fielder.Position = FMath::Lerp(ChaseFrom, ChaseTo, Alpha);
	Fielder.bRunning = Alpha > 0.f && Alpha < 1.f && FVector::Dist2D(ChaseFrom, ChaseTo) > 10.f;
	return Ball.Time >= ChaseEnd - FBallFlight::StepSeconds * 0.5f;
}

void FFieldingTeam::CoverStumps(float StepSeconds)
{
	for (int32 Index = 0; Index < Fielders.Num(); ++Index)
	{
		FFielder& Fielder = Fielders[Index];
		const bool bKeeper = Fielder.Role == EFieldRole::Keeper;
		if (Index == Chaser || (!bKeeper && Fielder.Role != EFieldRole::Bowler))
		{
			continue;
		}
		// The camera is behind the batter, so the keeper waits beside the stumps and not in front of them.
		const FVector Post = bKeeper ? FVector(-60.f, 75.f, 0.f) : FVector(GullBox::PitchLength + 45.f, 0.f, 0.f);
		Fielder.bRunning = !Fielder.Position.Equals(Post, 1.f);
		Fielder.Position += (Post - Fielder.Position).GetClampedToMaxSize(Tuning.RunSpeed * StepSeconds);
	}
}

void FFieldingTeam::StopChase()
{
	Chaser = INDEX_NONE;
}

void FFieldingTeam::Distract(int32 Index, float Now)
{
	if (Fielders.IsValidIndex(Index))
	{
		Fielders[Index].ReadyAt = Now + FumbleSeconds;
	}
}

float FFieldingTeam::TakeChance(const FBallState& Ball, bool bCatch, float SecondsSinceHit) const
{
	const float Speed = Ball.Velocity.Size();
	const float Stretch = FMath::Clamp(FVector::Dist2D(Fielders[Chaser].Position, Ball.Position) / Tuning.Reach, 0.f, 1.f);
	if (!bCatch)
	{
		const float Fast = FMath::Clamp((Speed - 1200.f) / 1600.f, 0.f, 1.f);
		return FMath::Max(0.15f, Tuning.EasyStop - 0.6f * Fast - 0.25f * Stretch);
	}
	const float Fast = FMath::Clamp((Speed - 1000.f) / 1800.f, 0.f, 1.f);
	const float Sudden = FMath::Clamp(1.f - SecondsSinceHit / 0.8f, 0.f, 1.f);
	const float Run = FMath::Clamp(FVector::Dist2D(ChaseFrom, ChaseTo) / 500.f, 0.f, 1.f);
	return FMath::Max(0.15f, Tuning.EasyCatch - 0.35f * Fast - 0.3f * Sudden - 0.2f * Run - 0.15f * Stretch);
}

void FFieldingTeam::Spill(FBallState& Ball, FRandomStream& Random)
{
	FFielder& Fielder = Fielders[Chaser];
	Fielder.bRunning = false;
	Fielder.ReadyAt = Ball.Time + FumbleSeconds;
	Chaser = INDEX_NONE;

	// It keeps some of its pace and goes off at an angle.
	const FVector Onward = FVector(Ball.Velocity.X, Ball.Velocity.Y, 0.f) * Random.FRandRange(0.35f, 0.6f);
	Ball.Velocity = Onward.RotateAngleAxis(Random.FRandRange(-40.f, 40.f), FVector::UpVector);
	Ball.Velocity.Z = Random.FRandRange(0.f, 180.f);
}
