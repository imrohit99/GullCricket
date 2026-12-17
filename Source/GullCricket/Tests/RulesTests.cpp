#include "Misc/AutomationTest.h"
#include "Rules/BoxCricketRules.h"
#include "Rules/MatchState.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GullCricketRulesTests
{

using E = EDeliveryEventType;
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

const FDeliveryEvent Side = FDeliveryEvent::NetHit(ENetType::Side);
const FDeliveryEvent Straight = FDeliveryEvent::NetHit(ENetType::Straight);
const FDeliveryEvent Keeper = FDeliveryEvent::NetHit(ENetType::Keeper);
const FDeliveryEvent Roof = FDeliveryEvent::NetHit(ENetType::Roof);

FDeliveryResult Score(const TArray<FDeliveryEvent>& Events, bool bFreeHit = false, const FHouseRules& Rules = FHouseRules())
{
	return FBoxCricketRules::Resolve(Rules, Events, bFreeHit);
}

FDeliveryResult BatRuns(int32 Count)
{
	FDeliveryResult Result;
	Result.BatRuns = Count;
	Result.bHitBat = true;
	return Result;
}

FDeliveryResult Wicket()
{
	FDeliveryResult Result;
	Result.Dismissal = EDismissal::Bowled;
	return Result;
}

/** Plays the innings out with the same score off every ball. */
void PlayOut(FInningsState& Innings, const FHouseRules& Rules, int32 RunsPerBall)
{
	while (!Innings.IsOver())
	{
		if (Innings.ApplyDelivery(Rules, BatRuns(RunsPerBall)) && !Innings.IsOver())
		{
			Innings.StartNextOver(Rules);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNetScoringTest, "GullCricket.Rules.NetScoring", TestFlags)
bool FNetScoringTest::RunTest(const FString&)
{
	TestEqual(TEXT("Straight net on the full"), Score({ E::Bounced, E::HitBat, Straight }).BatRuns, 6);
	TestEqual(TEXT("Straight net after a bounce"), Score({ E::Bounced, E::HitBat, E::Bounced, Straight }).BatRuns, 4);
	TestEqual(TEXT("Side net then straight net"), Score({ E::HitBat, Side, Straight }).BatRuns, 4);
	TestEqual(TEXT("Side net"), Score({ E::HitBat, Side }).BatRuns, 1);
	TestEqual(TEXT("Two side nets count once"), Score({ E::HitBat, Side, E::Bounced, Side }).BatRuns, 1);
	TestEqual(TEXT("Keeper net"), Score({ E::HitBat, Keeper }).BatRuns, 1);
	TestEqual(TEXT("Roof scores nothing"), Score({ E::HitBat, Roof }).BatRuns, 0);
	TestEqual(TEXT("Roof ends the ball"), Score({ E::HitBat, Roof, E::Bounced, Straight }).BatRuns, 0);
	TestEqual(TEXT("Net without the bat scores nothing"), Score({ E::Bounced, Keeper }).TotalRuns(), 0);
	TestEqual(TEXT("Completed runs add to a side net"), Score({ E::HitBat, Side, E::RunCompleted }).BatRuns, 2);
	TestEqual(TEXT("Completed runs off a miss are byes"), Score({ E::Bounced, E::RunCompleted }).ByeRuns, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExtrasTest, "GullCricket.Rules.Extras", TestFlags)
bool FExtrasTest::RunTest(const FString&)
{
	const FDeliveryResult Wide = Score({ E::Bounced, E::WideCalled, Keeper });
	TestEqual(TEXT("Wide costs one"), Wide.TotalRuns(), 1);
	TestFalse(TEXT("Wide is not a legal ball"), Wide.IsLegal());
	TestFalse(TEXT("Wide gives no free hit"), Wide.bNextBallIsFreeHit);
	TestTrue(TEXT("A hit ball is never wide"), Score({ E::WideCalled, E::HitBat, Side }).IsLegal());

	const FDeliveryResult NoBall = Score({ E::NoBallCalled, E::Bounced, E::HitBat, Straight });
	TestEqual(TEXT("No-ball adds to the shot"), NoBall.TotalRuns(), 7);
	TestFalse(TEXT("No-ball is not a legal ball"), NoBall.IsLegal());
	TestTrue(TEXT("No-ball gives a free hit"), NoBall.bNextBallIsFreeHit);
	TestTrue(TEXT("A wide free hit is taken again"), Score({ E::WideCalled }, true).bNextBallIsFreeHit);
	TestFalse(TEXT("A legal free hit is used up"), Score({ E::HitBat, Side }, true).bNextBallIsFreeHit);

	TestEqual(TEXT("Wide text"), Wide.ToShortString(), FString(TEXT("1wd")));
	TestEqual(TEXT("No-ball six text"), NoBall.ToShortString(), FString(TEXT("nb+6")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDismissalTest, "GullCricket.Rules.Dismissals", TestFlags)
bool FDismissalTest::RunTest(const FString&)
{
	TestTrue(TEXT("Bowled"), Score({ E::Bounced, E::StumpsBroken }).Dismissal == EDismissal::Bowled);
	TestTrue(TEXT("Played on"), Score({ E::HitBat, E::StumpsBroken }).Dismissal == EDismissal::Bowled);
	TestFalse(TEXT("Not bowled off a net"), Score({ E::HitBat, Side, E::StumpsBroken }).IsWicket());
	TestFalse(TEXT("Not bowled off a no-ball"), Score({ E::NoBallCalled, E::StumpsBroken }).IsWicket());
	TestFalse(TEXT("Not bowled off a free hit"), Score({ E::StumpsBroken }, true).IsWicket());
	TestTrue(TEXT("Run out off a free hit"), Score({ E::HitBat, E::RunOut }, true).Dismissal == EDismissal::RunOut);

	TestTrue(TEXT("Caught"), Score({ E::HitBat, E::Caught }).Dismissal == EDismissal::Caught);
	TestFalse(TEXT("Not caught after a bounce"), Score({ E::HitBat, E::Bounced, E::Caught }).IsWicket());
	TestFalse(TEXT("Not caught off a net"), Score({ E::HitBat, Side, E::Caught }).IsWicket());

	TestEqual(TEXT("A fielded ball cannot score again"), Score({ E::HitBat, E::Bounced, E::Fielded, Straight }).BatRuns, 0);
	TestEqual(TEXT("A side-net run stands when fielded"), Score({ E::HitBat, Side, E::Fielded }).BatRuns, 1);

	FHouseRules Strict;
	Strict.bNetCatchIsOut = true;
	Strict.bOneBounceCatchIsOut = true;
	Strict.bRoofIsOut = true;
	const FDeliveryResult NetCatch = Score({ E::HitBat, Side, E::Caught }, false, Strict);
	TestTrue(TEXT("Net catch when allowed"), NetCatch.Dismissal == EDismissal::Caught);
	TestEqual(TEXT("A catch cancels the net run"), NetCatch.BatRuns, 0);
	TestTrue(TEXT("One-bounce catch when allowed"), Score({ E::HitBat, E::Bounced, E::Caught }, false, Strict).Dismissal == EDismissal::Caught);
	TestTrue(TEXT("Roof when it is out"), Score({ E::HitBat, Roof }, false, Strict).Dismissal == EDismissal::HitRoof);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeTest, "GullCricket.Match.Strike", TestFlags)
bool FStrikeTest::RunTest(const FString&)
{
	const FHouseRules Rules;
	FInningsState Innings;
	Innings.Start(Rules);

	Innings.ApplyDelivery(Rules, BatRuns(1));
	TestEqual(TEXT("Odd runs change strike"), Innings.Striker, 1);
	Innings.ApplyDelivery(Rules, BatRuns(4));
	TestEqual(TEXT("Even runs keep strike"), Innings.Striker, 1);
	Innings.ApplyDelivery(Rules, Score({ E::WideCalled }));
	TestEqual(TEXT("A wide keeps strike"), Innings.Striker, 1);
	TestEqual(TEXT("A wide does not use a ball"), Innings.LegalBalls, 2);

	for (int32 Ball = 0; Ball < 3; ++Ball)
	{
		TestFalse(TEXT("Over is still going"), Innings.ApplyDelivery(Rules, BatRuns(0)));
	}
	TestTrue(TEXT("Sixth legal ball ends the over"), Innings.ApplyDelivery(Rules, BatRuns(0)));
	TestEqual(TEXT("The over lists the wide too"), Innings.ThisOver.Num(), 7);

	Innings.StartNextOver(Rules);
	TestEqual(TEXT("New over changes strike"), Innings.Striker, 0);
	TestEqual(TEXT("New over changes bowler"), Innings.Bowler, 1);
	TestEqual(TEXT("Score"), Innings.Runs, 6);
	TestEqual(TEXT("Overs text"), Innings.OversText(Rules), FString(TEXT("1.0")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLastBatterTest, "GullCricket.Match.LastBatter", TestFlags)
bool FLastBatterTest::RunTest(const FString&)
{
	const FHouseRules Rules;
	FInningsState Innings;
	Innings.Start(Rules);

	for (int32 Out = 0; Out < 5; ++Out)
	{
		Innings.ApplyDelivery(Rules, Wicket());
	}
	TestTrue(TEXT("One batter is left"), Innings.IsLastBatterAlone());
	TestFalse(TEXT("Innings continues"), Innings.IsOver());
	TestEqual(TEXT("The not-out batter stays"), Innings.Striker, 1);
	Innings.ApplyDelivery(Rules, BatRuns(1));
	TestEqual(TEXT("Last batter keeps strike"), Innings.Striker, 1);
	Innings.StartNextOver(Rules);
	TestEqual(TEXT("Last batter keeps strike in a new over"), Innings.Striker, 1);
	Innings.ApplyDelivery(Rules, Wicket());
	TestTrue(TEXT("All out at six"), Innings.End == EInningsEnd::AllOut);

	FHouseRules Usual;
	Usual.bLastBatterStands = false;
	Innings.Start(Usual);
	for (int32 Out = 0; Out < 5; ++Out)
	{
		Innings.ApplyDelivery(Usual, Wicket());
	}
	TestTrue(TEXT("All out at five without the rule"), Innings.End == EInningsEnd::AllOut);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInningsEndTest, "GullCricket.Match.InningsEnd", TestFlags)
bool FInningsEndTest::RunTest(const FString&)
{
	const FHouseRules Rules;
	FMatchState Match;
	Match.Start(Rules);
	PlayOut(Match.Current(), Rules, 2);
	TestTrue(TEXT("Innings ends on overs"), Match.First.End == EInningsEnd::OversFinished);
	TestEqual(TEXT("Six overs of twos"), Match.First.Runs, 72);
	for (const FBowlerFigures& Figures : Match.First.Bowlers)
	{
		TestEqual(TEXT("Each bowler bowled one over"), Figures.LegalBalls, 6);
	}

	Match.StartSecondInnings(Rules);
	TestEqual(TEXT("Target"), Match.Second.Target, 73);
	PlayOut(Match.Current(), Rules, 6);
	TestTrue(TEXT("Chase stops at the target"), Match.Second.End == EInningsEnd::TargetReached);
	TestEqual(TEXT("Chase took 13 balls"), Match.Second.LegalBalls, 13);
	TestTrue(TEXT("Chasing side wins"), Match.Outcome() == EMatchOutcome::SecondSideWins);

	Match.StartSecondInnings(Rules);
	PlayOut(Match.Current(), Rules, 2);
	TestTrue(TEXT("Level scores tie"), Match.Outcome() == EMatchOutcome::Tied);
	return true;
}

}

#endif
