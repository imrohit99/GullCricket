#include "Rules/MatchState.h"

void FInningsState::Start(const FHouseRules& Rules, int32 InTarget)
{
	*this = FInningsState();
	Target = InTarget;
	Batters.SetNum(Rules.PlayersPerSide);
	Bowlers.SetNum(Rules.PlayersPerSide);
}

bool FInningsState::ApplyDelivery(const FHouseRules& Rules, const FDeliveryResult& Result)
{
	if (IsOver())
	{
		return false;
	}

	const int32 Facing = Striker;
	FBatterFigures& Batter = Batters[Facing];
	FBowlerFigures& BowlerFigures = Bowlers[Bowler];

	ThisOver.Add(Result);
	Runs += Result.TotalRuns();
	Extras += Result.PenaltyRuns + Result.ByeRuns;
	BowlerFigures.Runs += Result.BatRuns + Result.PenaltyRuns;

	Batter.Runs += Result.BatRuns;
	Batter.Balls += Result.Extra == EExtraType::Wide ? 0 : 1;
	if (Result.ScoringNet == ENetType::Straight)
	{
		Batter.Fours += Result.BatRuns == Rules.StraightNetBouncedRuns ? 1 : 0;
		Batter.Sixes += Result.BatRuns == Rules.StraightNetFullRuns ? 1 : 0;
	}

	if (Result.IsLegal())
	{
		++LegalBalls;
		++BowlerFigures.LegalBalls;
	}
	bFreeHit = Result.bNextBallIsFreeHit;

	const int32 Partner = NonStriker;
	const bool bRunOut = Result.Dismissal == EDismissal::RunOut && Partner != INDEX_NONE;
	if (Result.RunsThatMoveStrike() % 2 != 0 && !IsLastBatterAlone() && !bRunOut)
	{
		Swap(Striker, NonStriker);
	}

	if (Result.IsWicket())
	{
		const int32 Out = bRunOut && !Result.bStrikerOut ? Partner : Facing;
		const int32 Survivor = Out == Facing ? Partner : Facing;
		++Wickets;
		Batters[Out].HowOut = Result.Dismissal;
		BowlerFigures.Wickets += Result.Dismissal == EDismissal::RunOut ? 0 : 1;

		if (NextBatter < Rules.PlayersPerSide)
		{
			const int32 NewBatter = NextBatter++;
			if (bRunOut)
			{
				// The new batter starts at the end where the wicket fell.
				Striker = Result.bAtBattersEnd ? NewBatter : Survivor;
				NonStriker = Result.bAtBattersEnd ? Survivor : NewBatter;
			}
			else
			{
				(Striker == Out ? Striker : NonStriker) = NewBatter;
			}
		}
		else if (Wickets < Rules.WicketsToEndInnings())
		{
			// Nobody is left to come in, so the other batter carries on alone.
			Striker = Survivor;
			NonStriker = INDEX_NONE;
		}
	}

	if (Target > 0 && Runs >= Target)
	{
		End = EInningsEnd::TargetReached;
	}
	else if (Wickets >= Rules.WicketsToEndInnings())
	{
		End = EInningsEnd::AllOut;
	}
	else if (LegalBalls >= Rules.OversPerInnings * Rules.BallsPerOver)
	{
		End = EInningsEnd::OversFinished;
	}
	return Result.IsLegal() && LegalBalls % Rules.BallsPerOver == 0;
}

void FInningsState::StartNextOver(const FHouseRules& Rules)
{
	ThisOver.Reset();
	if (!IsLastBatterAlone())
	{
		Swap(Striker, NonStriker);
	}

	const int32 MaxBalls = Rules.MaxOversPerBowler * Rules.BallsPerOver;
	for (int32 Step = 1; Step <= Bowlers.Num(); ++Step)
	{
		const int32 Candidate = (Bowler + Step) % Bowlers.Num();
		if (Bowlers[Candidate].LegalBalls < MaxBalls)
		{
			Bowler = Candidate;
			return;
		}
	}
}

FString FInningsState::OversText(const FHouseRules& Rules) const
{
	return FString::Printf(TEXT("%d.%d"), LegalBalls / Rules.BallsPerOver, LegalBalls % Rules.BallsPerOver);
}

void FMatchState::Start(const FHouseRules& Rules)
{
	*this = FMatchState();
	First.Start(Rules);
}

void FMatchState::StartSecondInnings(const FHouseRules& Rules)
{
	bSecondInnings = true;
	Second.Start(Rules, First.Runs + 1);
}

EMatchOutcome FMatchState::Outcome() const
{
	if (!bSecondInnings || !Second.IsOver())
	{
		return EMatchOutcome::InProgress;
	}
	if (Second.Runs > First.Runs)
	{
		return EMatchOutcome::SecondSideWins;
	}
	return Second.Runs == First.Runs ? EMatchOutcome::Tied : EMatchOutcome::FirstSideWins;
}
