#include "Misc/AutomationTest.h"
#include "Flight/BallFlight.h"
#include "Flight/Batting.h"
#include "Flight/BoxGeometry.h"
#include "Flight/DeliveryPlanner.h"
#include "Rules/BoxCricketRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GullCricketFlightTests
{

constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

TArray<FDeliveryEvent> Fly(FBallState Ball, float Seconds, bool bOffBat)
{
	TArray<FDeliveryEvent> Events;
	if (bOffBat)
	{
		Events.Add(EDeliveryEventType::HitBat);
	}
	TArray<FBallContact> Contacts;
	while (Ball.Time < Seconds)
	{
		FBallFlight::Step(Ball, Contacts);
	}
	for (const FBallContact& Contact : Contacts)
	{
		Events.Add(FDeliveryEvent(Contact.Type, Contact.Time, Contact.Net));
	}
	return Events;
}

int32 ScoreShot(const FVector2D& Aim, bool bLofted, int32 Seed)
{
	const FBattingTuning Tuning;
	FRandomStream Random(Seed);
	FSwing Swing;
	Swing.Aim = Aim;
	Swing.bLofted = bLofted;
	FBallState Ball;
	Ball.Position = FVector(GullBox::ContactX, 10.f, 60.f);
	Ball.Velocity = FBattingModel::Strike(Tuning, Swing, ETimingQuality::Perfect, Random);
	return FBoxCricketRules::Resolve(FHouseRules(), Fly(Ball, 4.f, true), false).BatRuns;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAimTest, "GullCricket.Flight.Aim", TestFlags)
bool FAimTest::RunTest(const FString&)
{
	const FVector Start = FDeliveryPlanner::ReleasePoint();
	for (const float Length : { 300.f, 500.f, 800.f })
	{
		for (const float Speed : { 1600.f, 2300.f })
		{
			FBallState Ball;
			Ball.Position = Start;
			Ball.Velocity = FBallFlight::AimAt(Start, FVector(Length, 20.f, 0.f), Speed);
			FVector Landing;
			TestTrue(TEXT("Ball bounces"), FBallFlight::PredictFirstBounce(Ball, Landing));
			TestTrue(FString::Printf(TEXT("Lands within 15 cm of %.0f at %.0f, got %.0f"), Length, Speed, Landing.X), FMath::Abs(Landing.X - Length) < 15.f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStumpsTest, "GullCricket.Flight.Stumps", TestFlags)
bool FStumpsTest::RunTest(const FString&)
{
	FBallState Ball;
	Ball.Position = FVector(300.f, 0.f, 40.f);
	// Far faster than any real ball, to prove it cannot pass through between steps.
	Ball.Velocity = FVector(-9000.f, 0.f, 0.f);
	TestTrue(TEXT("Fast straight ball bowls"), FBoxCricketRules::Resolve(FHouseRules(), Fly(Ball, 1.f, false), false).Dismissal == EDismissal::Bowled);
	Ball.Position.Y = 40.f;
	TestFalse(TEXT("Ball outside off misses"), FBoxCricketRules::Resolve(FHouseRules(), Fly(Ball, 1.f, false), false).IsWicket());
	Ball.Position = FVector(300.f, 0.f, 110.f);
	TestFalse(TEXT("Ball over the top misses"), FBoxCricketRules::Resolve(FHouseRules(), Fly(Ball, 1.f, false), false).IsWicket());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShotTest, "GullCricket.Flight.Shots", TestFlags)
bool FShotTest::RunTest(const FString&)
{
	for (int32 Seed = 0; Seed < 25; ++Seed)
	{
		TestEqual(TEXT("Perfect lofted straight shot is six"), ScoreShot(FVector2D(0.f, 1.f), true, Seed), 6);
		TestEqual(TEXT("Perfect straight ground shot is four"), ScoreShot(FVector2D(0.f, 1.f), false, Seed), 4);
		TestTrue(TEXT("Square shot scores off the side net"), ScoreShot(FVector2D(1.f, 0.f), false, Seed) >= 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTimingTest, "GullCricket.Flight.Timing", TestFlags)
bool FTimingTest::RunTest(const FString&)
{
	const FBattingTuning Tuning;
	const FVector Reachable(100.f, 10.f, 60.f);
	TestTrue(TEXT("Perfect"), FBattingModel::Judge(Tuning, 0.03f, Reachable) == ETimingQuality::Perfect);
	TestTrue(TEXT("Good"), FBattingModel::Judge(Tuning, -0.07f, Reachable) == ETimingQuality::Good);
	TestTrue(TEXT("Edge"), FBattingModel::Judge(Tuning, 0.12f, Reachable) == ETimingQuality::Edge);
	TestTrue(TEXT("Miss"), FBattingModel::Judge(Tuning, 0.2f, Reachable) == ETimingQuality::Miss);
	TestTrue(TEXT("Out of reach"), FBattingModel::Judge(Tuning, 0.f, FVector(100.f, 120.f, 60.f)) == ETimingQuality::Miss);
	TestEqual(TEXT("Right is the off side"), FBattingModel::AimToAngle(FVector2D(1.f, 0.f)), 90.f, 0.01f);
	TestEqual(TEXT("No aim is straight"), FBattingModel::AimToAngle(FVector2D::ZeroVector), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBowlingTest, "GullCricket.Flight.Bowling", TestFlags)
bool FBowlingTest::RunTest(const FString&)
{
	const FBowlingTuning Tuning;
	FRandomStream Random(7);
	int32 Wides = 0;
	int32 Hitting = 0;
	float Shortest = 10.f;
	constexpr int32 Balls = 300;
	for (int32 Index = 0; Index < Balls; ++Index)
	{
		const FDeliveryPlan Plan = FDeliveryPlanner::Plan(Tuning, Random);
		FBallState AtBat;
		FBallState AtStumps;
		if (!TestTrue(TEXT("Ball reaches the batter"), FBallFlight::PredictAtX(Plan.Release, GullBox::ContactX, AtBat) && FBallFlight::PredictAtX(Plan.Release, 0.f, AtStumps)))
		{
			return false;
		}
		Shortest = FMath::Min(Shortest, AtBat.Time);
		Wides += FMath::Abs(AtStumps.Position.Y) > GullBox::WideLineY ? 1 : 0;
		Hitting += FMath::Abs(AtStumps.Position.Y) < GullBox::StumpHalfWidth && AtStumps.Position.Z < GullBox::StumpHeight ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("wides %d, hitting stumps %d of %d, fastest arrival %.2f s"), Wides, Hitting, Balls, Shortest));
	TestTrue(TEXT("Wides are occasional"), Wides > 5 && Wides < 45);
	TestTrue(TEXT("Some balls hit the stumps"), Hitting > 30);
	TestTrue(TEXT("There is time to react"), Shortest > 0.6f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerBowlingTest, "GullCricket.Flight.PlayerBowling", TestFlags)
bool FPlayerBowlingTest::RunTest(const FString&)
{
	const FBowlingTuning Tuning;
	FRandomStream Random(3);
	TestTrue(TEXT("On time is perfect"), FDeliveryPlanner::JudgeRelease(Tuning, 0.f) == EReleaseQuality::Perfect);
	TestTrue(TEXT("Slightly early is good"), FDeliveryPlanner::JudgeRelease(Tuning, -0.08f) == EReleaseQuality::Good);
	TestTrue(TEXT("Very early is loose"), FDeliveryPlanner::JudgeRelease(Tuning, -0.3f) == EReleaseQuality::Loose);
	TestTrue(TEXT("Very late is a no-ball"), FDeliveryPlanner::JudgeRelease(Tuning, 0.2f) == EReleaseQuality::Overstepped);

	for (const EDeliveryStyle Style : { EDeliveryStyle::Fast, EDeliveryStyle::Medium, EDeliveryStyle::OffSpin, EDeliveryStyle::LegSpin })
	{
		const FDeliveryPlan Plan = FDeliveryPlanner::PlanChosen(Tuning, Style, FVector2D(400.f, 10.f), 0.f, Random);
		TestTrue(TEXT("A perfect ball lands on the spot"), FVector2D::Distance(FVector2D(Plan.PitchPoint), FVector2D(400.f, 10.f)) < 20.f);
		TestFalse(TEXT("A perfect ball is legal"), Plan.bNoBall);
		FBallState AtStumps;
		TestTrue(TEXT("It reaches the stumps"), FBallFlight::PredictAtX(Plan.Release, 0.f, AtStumps));
	}
	auto LineAtStumps = [&](EDeliveryStyle Style)
	{
		FBallState AtStumps;
		FBallFlight::PredictAtX(FDeliveryPlanner::PlanChosen(Tuning, Style, FVector2D(400.f, 0.f), 0.f, Random).Release, 0.f, AtStumps);
		return AtStumps.Position.Y;
	};
	TestTrue(TEXT("Off spin turns in and leg spin turns away"), LineAtStumps(EDeliveryStyle::LegSpin) - LineAtStumps(EDeliveryStyle::OffSpin) > 60.f);
	TestTrue(TEXT("Overstepping is a no-ball"), FDeliveryPlanner::PlanChosen(Tuning, EDeliveryStyle::Fast, FVector2D(400.f, 0.f), 0.2f, Random).bNoBall);
	return true;
}

}

#endif
