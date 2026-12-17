#include "Misc/AutomationTest.h"
#include "Flight/BoxGeometry.h"
#include "Flight/ComputerBatter.h"
#include "Rules/BoxCricketRules.h"
#include "Rules/MatchState.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GullCricketMatchTests
{

constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

struct FTally
{
	int32 Stuck = 0;
	int32 Catches = 0;
	int32 Drops = 0;
	int32 Bowled = 0;
	int32 Fours = 0;
	int32 Sixes = 0;
	int32 Dots = 0;
	int32 Balls = 0;
};

void PlayInnings(FMatchState& Match, const FHouseRules& Rules, FRandomStream& Random, FTally& Tally)
{
	const FBattingTuning Batting;
	const FBowlingTuning Bowling;
	const FFieldingTuning Fielding;
	const FComputerBattingTuning Computer;
	FInningsState& Innings = Match.Current();
	for (int32 Guard = 0; Guard < 500 && !Innings.IsOver(); ++Guard)
	{
		const FDeliveryPlan Plan = FDeliveryPlanner::Plan(Bowling, Random);
		FDeliverySim Sim;
		Sim.Begin(Plan, Batting, Random.RandRange(0, MAX_int32 - 1), &Fielding);
		FComputerBatter Batter;
		Batter.Face(Computer, Plan, FComputerBatter::PressureFor(Innings.RunsNeeded(), Innings.BallsLeft(Rules)), Random);
		FComputerBatter::PlayOut(Sim, Batter, Batting.SwingLead);

		const FDeliveryResult Result = FBoxCricketRules::Resolve(Rules, Sim.GetEvents(), Innings.bFreeHit);
		Tally.Stuck += Sim.IsDead() ? 0 : 1;
		Tally.Drops += Sim.WasDropped() ? 1 : 0;
		Tally.Catches += Result.Dismissal == EDismissal::Caught ? 1 : 0;
		Tally.Bowled += Result.Dismissal == EDismissal::Bowled ? 1 : 0;
		Tally.Fours += Result.BatRuns == 4 ? 1 : 0;
		Tally.Sixes += Result.BatRuns == 6 ? 1 : 0;
		Tally.Dots += Result.TotalRuns() == 0 ? 1 : 0;
		++Tally.Balls;
		if (Innings.ApplyDelivery(Rules, Result) && !Innings.IsOver())
		{
			Innings.StartNextOver(Rules);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWholeMatchTest, "GullCricket.Over.WholeMatch", TestFlags)
bool FWholeMatchTest::RunTest(const FString&)
{
	constexpr int32 Matches = 150;
	const FHouseRules Rules;
	FTally Tally;
	int32 FirstRuns = 0;
	int32 FirstWickets = 0;
	int32 Chased = 0;
	int32 Ties = 0;
	for (int32 Seed = 1; Seed <= Matches; ++Seed)
	{
		FRandomStream Random(Seed);
		FMatchState Match;
		Match.Start(Rules);
		PlayInnings(Match, Rules, Random, Tally);
		Match.StartSecondInnings(Rules);
		PlayInnings(Match, Rules, Random, Tally);
		TestTrue(TEXT("Match finishes"), Match.Outcome() != EMatchOutcome::InProgress);
		FirstRuns += Match.First.Runs;
		FirstWickets += Match.First.Wickets;
		Chased += Match.Outcome() == EMatchOutcome::SecondSideWins ? 1 : 0;
		Ties += Match.Outcome() == EMatchOutcome::Tied ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("Per innings: %.1f runs for %.1f. Chases won %d of %d, ties %d"), FirstRuns / float(Matches), FirstWickets / float(Matches), Chased, Matches, Ties));
	AddInfo(FString::Printf(TEXT("Per innings of 100 balls: %.1f fours, %.1f sixes, %.1f dots, %.1f caught, %.1f dropped, %.1f bowled"),
		Tally.Fours * 100.f / Tally.Balls, Tally.Sixes * 100.f / Tally.Balls, Tally.Dots * 100.f / Tally.Balls,
		Tally.Catches * 100.f / Tally.Balls, Tally.Drops * 100.f / Tally.Balls, Tally.Bowled * 100.f / Tally.Balls));

	TestEqual(TEXT("Every ball ends"), Tally.Stuck, 0);
	TestTrue(TEXT("Fielders take catches"), Tally.Catches > Matches);
	TestTrue(TEXT("Fielders sometimes drop them"), Tally.Drops > 0);
	TestTrue(TEXT("Totals are sensible"), FirstRuns / Matches > 25 && FirstRuns / Matches < 90);
	TestTrue(TEXT("Either side can win"), Chased > Matches / 5 && Chased < Matches * 4 / 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFieldingTest, "GullCricket.Flight.Fielding", TestFlags)
bool FFieldingTest::RunTest(const FString&)
{
	const FFieldingTuning Tuning;

	// A gentle ball hit straight to cover.
	FBallState Ball;
	Ball.Position = FVector(GullBox::ContactX, 0.f, 60.f);
	Ball.Velocity = (FFieldingTeam::HomeOf(EFieldRole::Cover) - FVector(GullBox::ContactX, 0.f, 0.f)).GetSafeNormal() * 1100.f;
	FFieldingTeam Team;
	Team.TakePositions(Tuning);
	TestEqual(TEXT("Six fielders"), Team.GetFielders().Num(), 6);
	Team.PlanChase(Ball, false);
	if (!TestTrue(TEXT("Someone goes for it"), Team.GetChaser() != INDEX_NONE))
	{
		return false;
	}
	TestTrue(TEXT("It is cover"), Team.GetFielders()[Team.GetChaser()].Role == EFieldRole::Cover);

	TArray<FBallContact> Contacts;
	bool bArrived = false;
	while (!bArrived && Ball.Time < 4.f)
	{
		FBallFlight::Step(Ball, Contacts, false);
		bArrived = Team.Advance(Ball);
	}
	TestTrue(TEXT("The fielder arrives"), bArrived);
	TestTrue(TEXT("The ball is within reach"), FVector::Dist2D(Team.GetFielders()[Team.GetChaser()].Position, Ball.Position) <= Tuning.Reach + 10.f);
	TestTrue(TEXT("A slow stop is easier than a fast catch"), Team.TakeChance(Ball, false, 1.f) > Team.TakeChance(Ball, true, 0.2f));

	// Well over everyone's head.
	Ball = FBallState();
	Ball.Position = FVector(GullBox::ContactX, 0.f, 100.f);
	Ball.Velocity = FVector(2800.f, 0.f, 800.f);
	Team.TakePositions(Tuning);
	Team.PlanChase(Ball, false);
	TestEqual(TEXT("Nobody reaches a high six"), Team.GetChaser(), static_cast<int32>(INDEX_NONE));
	return true;
}

}

#endif
