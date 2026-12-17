#include "Misc/AutomationTest.h"
#include "Flight/DeliverySim.h"
#include "Rules/BoxCricketRules.h"
#include "Rules/MatchState.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GullCricketOverTests
{

constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

/** Plays one over. Error is the timing error, and a batter who never swings passes a huge one. */
FInningsState PlayOver(int32 Seed, bool bSwing, float Error, bool bLofted, int32& OutBallsWithoutEnd)
{
	FHouseRules Rules;
	Rules.OversPerInnings = 1;
	const FBattingTuning Batting;
	const FBowlingTuning Bowling;
	FRandomStream Random(Seed);
	FInningsState Innings;
	Innings.Start(Rules);

	for (int32 Ball = 0; Ball < 60 && !Innings.IsOver(); ++Ball)
	{
		FDeliverySim Sim;
		Sim.Begin(FDeliveryPlanner::Plan(Bowling, Random), Batting, Random.RandRange(0, MAX_int32 - 1));
		float Clock = 0.f;
		while (!Sim.IsDead() && Clock < 10.f)
		{
			if (bSwing && !Sim.HasSwung() && Sim.TimeToBat() <= Batting.SwingLead - Error)
			{
				Sim.Swing(FVector2D(Random.FRandRange(-1.f, 1.f), 1.f), bLofted);
			}
			// An uneven frame time, as in a real game.
			const float Frame = Random.FRandRange(0.008f, 0.03f);
			Sim.Advance(Frame);
			Clock += Frame;
		}
		OutBallsWithoutEnd += Sim.IsDead() ? 0 : 1;
		Innings.ApplyDelivery(Rules, FBoxCricketRules::Resolve(Rules, Sim.GetEvents(), Innings.bFreeHit));
	}
	return Innings;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWholeOverTest, "GullCricket.Over.Simulated", TestFlags)
bool FWholeOverTest::RunTest(const FString&)
{
	constexpr int32 Overs = 100;
	int32 Stuck = 0;
	int32 GoodRuns = 0;
	int32 GoodWickets = 0;
	int32 LeaveWickets = 0;
	int32 LeaveBatRuns = 0;
	int32 LateRuns = 0;
	for (int32 Seed = 1; Seed <= Overs; ++Seed)
	{
		const FInningsState Good = PlayOver(Seed, true, 0.f, Seed % 2 == 0, Stuck);
		TestTrue(TEXT("Over finishes"), Good.IsOver());
		GoodRuns += Good.Runs;
		GoodWickets += Good.Wickets;

		const FInningsState Leave = PlayOver(Seed, false, 0.f, false, Stuck);
		TestTrue(TEXT("Over of leaves finishes"), Leave.IsOver());
		LeaveWickets += Leave.Wickets;
		LeaveBatRuns += Leave.Runs - Leave.Extras;

		LateRuns += PlayOver(Seed, true, 0.1f, false, Stuck).Runs;
	}
	AddInfo(FString::Printf(TEXT("Per over: well timed %.1f runs %.2f wickets, late %.1f runs, no shot %.2f wickets"),
		GoodRuns / float(Overs), GoodWickets / float(Overs), LateRuns / float(Overs), LeaveWickets / float(Overs)));
	TestEqual(TEXT("Every ball ends"), Stuck, 0);
	TestEqual(TEXT("No shot means no runs off the bat"), LeaveBatRuns, 0);
	TestTrue(TEXT("Never playing a shot gets you bowled"), LeaveWickets > Overs / 2);
	TestTrue(TEXT("Good timing beats late timing"), GoodRuns > LateRuns * 2);
	return true;
}

}

#endif
