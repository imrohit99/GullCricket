#include "Misc/AutomationTest.h"
#include "Flight/BoxGeometry.h"
#include "Flight/ComputerBatter.h"
#include "Rules/BoxCricketRules.h"
#include "Rules/MatchState.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GullCricketFuzzTests
{

constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

FHouseRules RandomRules(FRandomStream& Random)
{
	FHouseRules Rules;
	Rules.PlayersPerSide = Random.RandRange(2, 11);
	Rules.OversPerInnings = Random.RandRange(1, 20);
	Rules.BallsPerOver = Random.RandRange(1, 8);
	Rules.MaxOversPerBowler = Random.RandRange(1, 3);
	Rules.SideNetRuns = Random.RandRange(0, 3);
	Rules.KeeperNetRuns = Random.RandRange(0, 2);
	Rules.WideRuns = Random.RandRange(1, 2);
	Rules.NoBallRuns = Random.RandRange(1, 2);
	Rules.bFreeHitAfterNoBall = Random.FRand() < 0.5f;
	Rules.bLastBatterStands = Random.FRand() < 0.5f;
	Rules.bRoofIsOut = Random.FRand() < 0.5f;
	Rules.bNetCatchIsOut = Random.FRand() < 0.5f;
	Rules.bOneBounceCatchIsOut = Random.FRand() < 0.5f;
	Rules.MakePlayable();
	return Rules;
}

/** Presses everything at random during one ball and looks for anything impossible. */
FString PlayWildBall(FDeliverySim& Sim, FRandomStream& Random)
{
	float Clock = 0.f;
	int32 LastEvents = 0;
	while (!Sim.IsDead())
	{
		if (Random.FRand() < 0.05f)
		{
			Sim.Swing(FVector2D(Random.FRandRange(-1.f, 1.f), Random.FRandRange(-1.f, 1.f)), Random.FRand() < 0.5f);
		}
		if (Random.FRand() < 0.05f)
		{
			Sim.CallRun();
		}
		if (Random.FRand() < 0.02f)
		{
			Sim.SendBack();
		}
		const float Frame = Random.FRandRange(0.001f, 0.05f);
		Sim.Advance(Frame);
		Clock += Frame;
		if (Clock > 18.f)
		{
			return TEXT("the ball never ended");
		}

		const FVector Ball = Sim.GetDisplayPosition();
		if (Ball.ContainsNaN() || FMath::Abs(Ball.Y) > GullBox::HalfWidth + 1.f || Ball.X < GullBox::KeeperNetX - 1.f || Ball.X > GullBox::StraightNetX + 1.f || Ball.Z < -1.f || Ball.Z > GullBox::Height + 1.f)
		{
			return TEXT("the ball left the box at ") + Ball.ToString();
		}
		if (Sim.GetRunners().IsActive())
		{
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const float X = Sim.GetRunners().GetRunner(Index).X;
				if (X < 0.f || X > GullBox::PitchLength)
				{
					return TEXT("a batter ran off the pitch");
				}
			}
		}
	}
	for (const FDeliveryEvent& Event : Sim.GetEvents())
	{
		LastEvents += Event.Type == EDeliveryEventType::RunCompleted ? 1 : 0;
	}
	return LastEvents == Sim.GetRunsCompleted() ? FString() : FString(TEXT("runs completed do not match the events"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWildMatchesTest, "GullCricket.Fuzz.WildMatches", TestFlags)
bool FWildMatchesTest::RunTest(const FString&)
{
	const FBattingTuning Batting;
	const FBowlingTuning Bowling;
	const FFieldingTuning Fielding;
	const FRunningTuning Running;
	int32 Balls = 0;
	for (int32 Seed = 1; Seed <= 120; ++Seed)
	{
		FRandomStream Random(Seed);
		const FHouseRules Rules = RandomRules(Random);
		FMatchState Match;
		Match.Start(Rules);
		for (int32 Turn = 0; Turn < 2; ++Turn)
		{
			FInningsState& Innings = Match.Current();
			for (int32 Guard = 0; Guard < 2000 && !Innings.IsOver(); ++Guard)
			{
				FDeliverySim Sim;
				Sim.Begin(FDeliveryPlanner::Plan(Bowling, Random), Batting, Random.RandRange(0, MAX_int32 - 1), &Fielding, Innings.IsLastBatterAlone() ? nullptr : &Running);
				const FString Problem = PlayWildBall(Sim, Random);
				if (!Problem.IsEmpty())
				{
					AddError(FString::Printf(TEXT("Seed %d: %s"), Seed, *Problem));
					return false;
				}
				const bool bFreeHit = Innings.bFreeHit;
				const FDeliveryResult Result = FBoxCricketRules::Resolve(Rules, Sim.GetEvents(), bFreeHit);
				if (Result.IsWicket() && (bFreeHit || Result.Extra == EExtraType::NoBall) && Result.Dismissal != EDismissal::RunOut)
				{
					AddError(FString::Printf(TEXT("Seed %d: out when only a run out should count"), Seed));
				}
				if (Innings.ApplyDelivery(Rules, Result) && !Innings.IsOver())
				{
					Innings.StartNextOver(Rules);
				}
				++Balls;

				int32 Scored = Innings.Extras;
				int32 Outs = 0;
				int32 Bowled = 0;
				for (const FBatterFigures& Batter : Innings.Batters)
				{
					Scored += Batter.Runs;
					Outs += Batter.HowOut != EDismissal::None ? 1 : 0;
				}
				for (const FBowlerFigures& Bowler : Innings.Bowlers)
				{
					Bowled += Bowler.LegalBalls;
					if (Bowler.LegalBalls > Rules.MaxOversPerBowler * Rules.BallsPerOver)
					{
						AddError(FString::Printf(TEXT("Seed %d: a bowler bowled too many overs"), Seed));
						return false;
					}
				}
				if (Scored != Innings.Runs || Outs != Innings.Wickets || Bowled != Innings.LegalBalls)
				{
					AddError(FString::Printf(TEXT("Seed %d: the scorecard does not add up"), Seed));
					return false;
				}
				if (!Innings.IsOver() && (Innings.Striker == Innings.NonStriker || Innings.Batters[Innings.Striker].HowOut != EDismissal::None))
				{
					AddError(FString::Printf(TEXT("Seed %d: the wrong batter is on strike"), Seed));
					return false;
				}
			}
			TestTrue(TEXT("The innings finishes"), Innings.IsOver());
			if (Turn == 0)
			{
				Match.StartSecondInnings(Rules);
			}
		}
		TestTrue(TEXT("There is a result"), Match.Outcome() != EMatchOutcome::InProgress);
	}
	AddInfo(FString::Printf(TEXT("Per innings: played %d wild balls"), Balls));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayableRulesTest, "GullCricket.Rules.Playable", TestFlags)
bool FPlayableRulesTest::RunTest(const FString&)
{
	FHouseRules Rules;
	Rules.OversPerInnings = 10;
	Rules.MakePlayable();
	TestEqual(TEXT("Ten overs need two each from six bowlers"), Rules.MaxOversPerBowler, 2);
	Rules = FHouseRules();
	Rules.OversPerInnings = 0;
	Rules.BallsPerOver = 0;
	Rules.PlayersPerSide = 0;
	Rules.MakePlayable();
	const FHouseRules Eliminator = FHouseRules().ForEliminator();
	TestTrue(TEXT("An eliminator is one over and two wickets"), Eliminator.OversPerInnings == 1 && Eliminator.WicketsToEndInnings() == 2);
	TestTrue(TEXT("Zeroes are corrected"), Rules.OversPerInnings == 1 && Rules.BallsPerOver == 1 && Rules.PlayersPerSide == 2);
	return true;
}

/** Runs on every ball until it is dead, the way a greedy player would. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGreedyRunsTest, "GullCricket.Fuzz.GreedyRuns", TestFlags)
bool FGreedyRunsTest::RunTest(const FString&)
{
	const FBattingTuning Batting;
	const FBowlingTuning Bowling;
	const FFieldingTuning Fielding;
	const FRunningTuning Running;
	FRandomStream Random(5);
	int32 RunOuts = 0;
	int32 Most = 0;
	int32 FiveOrMore = 0;
	constexpr int32 Balls = 3000;
	for (int32 Ball = 0; Ball < Balls; ++Ball)
	{
		FDeliverySim Sim;
		Sim.Begin(FDeliveryPlanner::Plan(Bowling, Random), Batting, Random.RandRange(0, MAX_int32 - 1), &Fielding, &Running);
		while (!Sim.IsDead())
		{
			if (!Sim.HasSwung() && Sim.TimeToBat() <= Batting.SwingLead)
			{
				Sim.Swing(FVector2D(Random.FRandRange(-1.f, 1.f), 1.f), false);
			}
			if (Sim.WasHit())
			{
				Sim.CallRun();
			}
			Sim.Advance(1.f / 60.f);
		}
		Most = FMath::Max(Most, Sim.GetRunsCompleted());
		FiveOrMore += Sim.GetRunsCompleted() >= 5 ? 1 : 0;
		RunOuts += Sim.GetEvents().Last().Type == EDeliveryEventType::RunOut ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("Per innings: greedy running was run out on %d of %d balls, most runs on one ball %d"), RunOuts, Balls, Most));
	TestTrue(TEXT("Running for everything usually ends in a run out"), RunOuts > Balls / 3);
	TestTrue(TEXT("Five or more on one ball is very rare"), FiveOrMore <= 2);
	return true;
}

}

#endif
