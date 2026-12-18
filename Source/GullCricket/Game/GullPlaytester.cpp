#include "Game/GullPlaytester.h"
#include "Engine/World.h"
#include "Flight/BoxGeometry.h"
#include "Game/BatterPawn.h"
#include "Game/BowlerCharacter.h"
#include "Misc/Crc.h"
#include "Game/BoxArena.h"
#include "Game/CricketerBody.h"
#include "Game/BoxCricketGameMode.h"
#include "Game/CricketBall.h"
#include "Game/FielderCharacter.h"
#include "Game/ScoreboardWidget.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlaytest, Log, All);

AGullPlaytester::AGullPlaytester()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void AGullPlaytester::StartIfAsked(ABoxCricketGameMode& GameMode)
{
#if !UE_BUILD_SHIPPING
	FString Name;
	if (!FParse::Value(FCommandLine::Get(), TEXT("GullPlaytest="), Name))
	{
		return;
	}
	AGullPlaytester* Tester = GameMode.GetWorld()->SpawnActor<AGullPlaytester>();
	Tester->Game = &GameMode;
	Tester->AddTickPrerequisiteActor(&GameMode);

	int32 Seed = 1;
	FParse::Value(FCommandLine::Get(), TEXT("GullSeed="), Seed);
	FParse::Value(FCommandLine::Get(), TEXT("GullMatches="), Tester->MatchesWanted);
	Tester->bRecord = FParse::Param(FCommandLine::Get(), TEXT("GullRecord"));
	Tester->Random.Initialize(Seed);
	GameMode.Random.Initialize(Seed * 7919);
	// Long enough for every ball of both innings, then some.
	Tester->ClockLimit = Tester->MatchesWanted * 4000.f;
	if (!Tester->SetStyle(Name))
	{
		UE_LOG(LogPlaytest, Error, TEXT("PLAYTEST unknown style %s"), *Name);
		FPlatformMisc::RequestExit(false);
	}
#endif
}

bool AGullPlaytester::SetStyle(const FString& Name)
{
	StyleName = Name;
	Style = FStyle();
	if (Name == TEXT("BatFirst")) { Style.Choice = 1; }
	else if (Name == TEXT("Chase")) { Style.Choice = 2; }
	else if (Name == TEXT("Slogger")) { Style.LoftChance = 1.f; Style.Error = 0.13f; }
	else if (Name == TEXT("Leaver")) { Style.Bat = EBat::Never; Style.Skip = ESkip::Immediately; }
	else if (Name == TEXT("Masher")) { Style.Bat = EBat::Mash; Style.Run = ERun::Never; Style.Skip = ESkip::Immediately; }
	else if (Name == TEXT("DoubleTapper")) { Style.Bat = EBat::DoubleTap; Style.Run = ERun::Never; Style.Skip = ESkip::Immediately; }
	else if (Name == TEXT("Holder")) { Style.Bat = EBat::Hold; Style.Run = ERun::Never; Style.Skip = ESkip::Immediately; }
	else if (Name == TEXT("Greedy")) { Style.Run = ERun::Greedy; Style.Skip = ESkip::Immediately; }
	else if (Name == TEXT("Ditherer")) { Style.Run = ERun::Dither; Style.Skip = ESkip::Immediately; }
	else if (Name == TEXT("Skipper")) { Style.Skip = ESkip::AnyTime; }
	else if (Name == TEXT("Restarter")) { Style.RestartsPerSecond = 0.02f; Style.Skip = ESkip::AnyTime; }
	else if (Name == TEXT("Chaos")) { Style.RandomKeysPerSecond = 25.f; Style.Error = 0.15f; Style.Skip = ESkip::AnyTime; }
	else if (Name == TEXT("MenuFiddler")) { Style.bFiddlesWithRules = true; Style.Skip = ESkip::AnyTime; }
	else if (Name == TEXT("Pauser")) { Style.PausesPerSecond = 0.4f; }
	else if (Name == TEXT("WildBowler")) { Style.BowlingError = 0.5f; Style.Choice = 2; }
	else if (Name == TEXT("CoverDriver")) { Style.Choice = 1; Style.Error = 0.f; Style.Early = 0.03f; Style.LoftChance = 0.f; Style.Run = ERun::Never; Style.bCoverDrives = true; }
	else { return false; }
	Style.bCoverDrives |= FParse::Param(FCommandLine::Get(), TEXT("GullCoverOnly"));
	Style.LoftChance = Style.bCoverDrives ? 0.f : Style.LoftChance;
	return true;
}

void AGullPlaytester::Press(const FKey& Key)
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && !Down.Contains(Key))
	{
		Down.Add(Key);
		Player->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
	}
}

void AGullPlaytester::Release(const FKey& Key)
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Down.Contains(Key))
	{
		Down.Remove(Key);
		Player->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
	}
}

void AGullPlaytester::Tap(const FKey& Key)
{
	// A person lets go between presses, so skip a frame after each one.
	if (!Down.Contains(Key) && !LastTaps.Contains(Key))
	{
		Press(Key);
		Taps.AddUnique(Key);
	}
}

void AGullPlaytester::ReleaseTaps()
{
	for (const FKey& Key : Taps)
	{
		Release(Key);
	}
	LastTaps = MoveTemp(Taps);
	Taps.Reset();
}

void AGullPlaytester::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Game || !Game->Ball)
	{
		return;
	}
	++Frames;
	Clock += DeltaSeconds;
	Check(DeltaSeconds);
	LastMatch = Game->State().Match;
	LastPhase = Game->State().Phase;

	if (Matches >= MatchesWanted || Clock > ClockLimit)
	{
		Expect(Matches >= MatchesWanted, TEXT("ran out of time before finishing its matches"));
		Finish();
		return;
	}
	ReleaseTaps();
	Drive(DeltaSeconds);
	if (bRecord)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Playtest/frames/frame%06lld.png"), Frames), true, false);
	}
}

void AGullPlaytester::Drive(float DeltaSeconds)
{
	bRestarted = false;
	// The skip arrives on the next frame, so remember it for two.
	bSkipped = SkipFrames > 0;
	bExpectSkip = SkipFrames == 1 && Style.RandomKeysPerSecond <= 0.f;
	SkipFrames = FMath::Max(0, SkipFrames - 1);
	const ABoxCricketGameState& State = Game->State();

	if (Style.RestartsPerSecond > 0.f && Random.FRand() < Style.RestartsPerSecond * DeltaSeconds)
	{
		Seen.FindOrAdd(FString::Printf(TEXT("restart in %s"), *UEnum::GetDisplayValueAsText(State.Phase).ToString()))++;
		bRestarted = true;
		Tap(EKeys::R);
		return;
	}
	if (Style.RandomKeysPerSecond > 0.f && Random.FRand() < Style.RandomKeysPerSecond * DeltaSeconds)
	{
		const FKey Keys[] = { EKeys::SpaceBar, EKeys::LeftShift, EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right,
			EKeys::Q, EKeys::Enter, EKeys::One, EKeys::Two, EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::Three, EKeys::Four, EKeys::Escape, EKeys::P, EKeys::R };
		const FKey Key = Keys[Random.RandRange(0, UE_ARRAY_COUNT(Keys) - 1)];
		// R and the pause menu can end the match, so press them only now and then or no match would finish.
		const bool bRare = Key == EKeys::R || Key == EKeys::Escape || Key == EKeys::P;
		const bool bAims = Key == EKeys::W || Key == EKeys::A || Key == EKeys::S || Key == EKeys::D || Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::LeftShift;
		const bool bKeepAim = bAims && Style.bCoverDrives && State.IsPlayerBatting() && State.Menu == EGullMenu::None;
		if (!bKeepAim && (!bRare || Random.FRand() < 0.01f))
		{
			bRestarted |= Key == EKeys::R;
			bSkipped |= Key == EKeys::Enter;
			Down.Contains(Key) ? Release(Key) : Press(Key);
		}
	}

	if (State.Menu != EGullMenu::None)
	{
		DriveMenu();
		return;
	}
	if (Style.PausesPerSecond > 0.f && Random.FRand() < Style.PausesPerSecond * DeltaSeconds)
	{
		Seen.FindOrAdd(FString::Printf(TEXT("pause in %s"), *UEnum::GetDisplayValueAsText(State.Phase).ToString()))++;
		Tap(EKeys::Escape);
		return;
	}

	switch (State.Phase)
	{
	case EMatchPhase::MainMenu:
		break;

	case EMatchPhase::Toss:
		if (PhaseSeconds > 0.4f)
		{
			Tap(Random.FRand() < 0.5f ? EKeys::One : EKeys::Two);
		}
		break;

	case EMatchPhase::ChooseInnings:
		if (PhaseSeconds > 0.4f)
		{
			const int32 Choice = Style.Choice != 0 ? Style.Choice : Random.RandRange(1, 2);
			Tap(Choice == 1 ? EKeys::One : EKeys::Two);
		}
		break;

	case EMatchPhase::TossLost:
		Seen.FindOrAdd(TEXT("toss lost")) += PhaseSeconds == 0.f ? 1 : 0;
		break;

	case EMatchPhase::InningsBreak:
		if (PhaseSeconds > 0.5f && Style.Skip != ESkip::Watch)
		{
			Tap(EKeys::Enter);
		}
		break;

	case EMatchPhase::Finished:
		if (PhaseSeconds > 1.f)
		{
			// The match was already counted when it finished. Let go first, in case it is still held down.
			Down.Contains(EKeys::R) && !Taps.Contains(EKeys::R) ? Release(EKeys::R) : Tap(EKeys::R);
			bRestarted = true;
		}
		break;

	default:
		if (State.IsPlayerBatting())
		{
			DriveBall();
			break;
		}
		if (Style.Skip == ESkip::Immediately || (Style.Skip == ESkip::AnyTime && Random.FRand() < 0.06f * DeltaSeconds))
		{
			Seen.FindOrAdd(FString::Printf(TEXT("skip in %s"), *UEnum::GetDisplayValueAsText(State.Phase).ToString()))++;
			bSkipped = true;
			if (Down.Contains(EKeys::Enter))
			{
				Release(EKeys::Enter);
			}
			Tap(EKeys::Enter);
			SkipFrames = Taps.Contains(EKeys::Enter) ? 2 : 0;
			break;
		}
		DriveBowling();
		break;
	}
}

void AGullPlaytester::DriveMenu()
{
	const ABoxCricketGameState& State = Game->State();
	// One key every few frames, so each one is a separate press.
	if (Frames % 4 != 0)
	{
		return;
	}
	auto GoTo = [&](int32 Item)
	{
		Tap(State.MenuChoice == Item ? EKeys::Enter : State.MenuChoice > Item ? EKeys::Up : EKeys::Down);
	};
	const bool bFiddle = (Style.bFiddlesWithRules || Style.PausesPerSecond > 0.f || Style.RandomKeysPerSecond > 0.f) && Random.FRand() < 0.9f;

	switch (State.Menu)
	{
	case EGullMenu::Main:
		if (bFiddle && Style.bFiddlesWithRules)
		{
			const FKey Keys[] = { EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::Enter, EKeys::SpaceBar };
			Tap(Keys[Random.RandRange(0, UE_ARRAY_COUNT(Keys) - 1)]);
			break;
		}
		GoTo(0);
		break;

	case EGullMenu::HouseRules:
		if (bFiddle)
		{
			Seen.FindOrAdd(TEXT("house rules changed")) += 1;
			Tap(Random.FRand() < 0.5f ? EKeys::Down : EKeys::Right);
			break;
		}
		Tap(EKeys::Escape);
		break;

	default:
		// Look around the pause menu, then go back to the game.
		if (bFiddle && Random.FRand() < 0.6f)
		{
			Tap(Random.FRand() < 0.5f ? EKeys::Down : EKeys::Up);
			break;
		}
		Random.FRand() < 0.5f ? Tap(EKeys::Escape) : GoTo(0);
		break;
	}
}

void AGullPlaytester::DriveBowling()
{
	const ABoxCricketGameState& State = Game->State();
	if (Style.Bat == EBat::Mash)
	{
		if (Frames % 3 == 0)
		{
			Tap(EKeys::SpaceBar);
		}
		return;
	}
	if (Style.Bat == EBat::Hold)
	{
		// Holding one key forever would never start the next ball, so let go in between.
		State.Phase == EMatchPhase::BallDead ? Release(EKeys::SpaceBar) : Press(EKeys::SpaceBar);
		return;
	}

	if (State.Phase == EMatchPhase::DeliverySetup)
	{
		if (!bPlannedBall && Style.RandomKeysPerSecond <= 0.f)
		{
			bPlannedBall = true;
			Error = Random.FRandRange(-1.f, 1.f) * Style.BowlingError;
			const FKey Styles[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
			Tap(Styles[Random.RandRange(0, 3)]);
			for (const FKey& Key : { EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::LeftShift })
			{
				Release(Key);
			}
			if (Random.FRand() < 0.8f)
			{
				Press(Random.FRand() < 0.5f ? EKeys::W : EKeys::S);
				Press(Random.FRand() < 0.5f ? EKeys::A : EKeys::D);
			}
		}
		if (PhaseSeconds > 0.45f)
		{
			Tap(EKeys::SpaceBar);
		}
		return;
	}
	if (bPlannedBall)
	{
		bPlannedBall = false;
		for (const FKey& Key : { EKeys::W, EKeys::A, EKeys::S, EKeys::D })
		{
			Release(Key);
		}
	}
	// The bar takes about 1.4 seconds to fill.
	if (State.Phase == EMatchPhase::RunUp && !State.bReleased && State.ReleaseBar >= 1.f + Error / 1.38f)
	{
		Tap(EKeys::SpaceBar);
	}
}

void AGullPlaytester::DriveBall()
{
	const FDeliverySim& Sim = Game->Sim;
	const EMatchPhase Phase = Game->State().Phase;

	if (Style.bCoverDrives)
	{
		for (const FKey& Key : { EKeys::S, EKeys::A, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::LeftShift })
		{
			Release(Key);
		}
		Press(EKeys::W);
		Press(EKeys::D);
	}
	if (Style.Bat == EBat::Mash)
	{
		if (Frames % 3 == 0)
		{
			Tap(EKeys::SpaceBar);
		}
		return;
	}
	if (Style.Bat == EBat::Hold)
	{
		Press(EKeys::SpaceBar);
		return;
	}

	if (Phase != EMatchPhase::BallLive)
	{
		if (!bPlannedBall && Style.RandomKeysPerSecond <= 0.f)
		{
			// Choose the shot early and hold the aim, the way a person would.
			for (const FKey& Key : { EKeys::W, EKeys::A, EKeys::D, EKeys::LeftShift })
			{
				Release(Key);
			}
			bPlannedBall = true;
			Error = (Random.FRandRange(-0.5f, 0.5f) + Random.FRandRange(-0.5f, 0.5f)) * Style.Error;
			bLofted = Random.FRand() < Style.LoftChance;
			const int32 Direction = Style.bCoverDrives ? 2 : Random.RandRange(0, 4);
			if (Direction <= 2) { Press(EKeys::W); }
			if (Direction == 1 || Direction == 3) { Press(EKeys::A); }
			if (Direction == 2 || Direction == 4) { Press(EKeys::D); }
			if (bLofted) { Press(EKeys::LeftShift); }
		}
		return;
	}
	bPlannedBall = false;

	if (Style.Bat == EBat::DoubleTap && Sim.HasSwung() && SecondTapAt > 0.f && Clock >= SecondTapAt)
	{
		SecondTapAt = -1.f;
		Tap(EKeys::SpaceBar);
	}
	if ((Style.Bat == EBat::Timed || Style.Bat == EBat::DoubleTap) && !Sim.HasSwung() && !Sim.CanRun())
	{
		if (Sim.TimeToBat() <= Game->Batting.SwingLead - Error + Style.Early)
		{
			Tap(EKeys::SpaceBar);
			SecondTapAt = Clock + 0.16f;
		}
		return;
	}

	if (!Sim.CanRun())
	{
		return;
	}
	const FRunningPair& Pair = Sim.GetRunners();
	switch (Style.Run)
	{
	case ERun::Sensible:
		if (!Pair.IsRunning() && Sim.HasSettled() && Sim.GetHolder() == INDEX_NONE && Sim.SecondsUntilThrownIn() > Pair.SecondsForNextRun() + 0.1f)
		{
			Tap(EKeys::SpaceBar);
		}
		break;
	case ERun::Greedy:
		if (Frames % 10 == 0)
		{
			Tap(EKeys::SpaceBar);
		}
		break;
	case ERun::Dither:
		if (Random.FRand() < 0.08f)
		{
			Tap(Random.FRand() < 0.5f ? EKeys::SpaceBar : EKeys::Q);
		}
		break;
	default:
		break;
	}
}

void AGullPlaytester::Expect(bool bOk, const FString& Problem)
{
	if (bOk)
	{
		return;
	}
	int32& Count = Problems.FindOrAdd(Problem);
	if (++Count == 1)
	{
		const ABoxCricketGameState& State = Game->State();
		UE_LOG(LogPlaytest, Error, TEXT("PLAYTEST PROBLEM [%s] %s. At %.1f s, %s, score %d/%d after %s"), *StyleName, *Problem, Clock,
			*UEnum::GetDisplayValueAsText(State.Phase).ToString(), State.Innings().Runs, State.Innings().Wickets, *State.Innings().OversText(State.Rules));
	}
}

void AGullPlaytester::Check(float DeltaSeconds)
{
	const ABoxCricketGameState& State = Game->State();
	const bool bNewPhase = State.Phase != LastPhase;
	// Time stands still while a menu is open.
	PhaseSeconds = bNewPhase ? 0.f : State.Menu != EGullMenu::None ? PhaseSeconds : PhaseSeconds + DeltaSeconds;

	// Nothing may hang.
	float Longest = 0.f;
	switch (State.Phase)
	{
	// The bowler waits for the player, who may take a moment.
	case EMatchPhase::DeliverySetup: Longest = State.IsPlayerBatting() ? 1.5f : 6.f; break;
	case EMatchPhase::RunUp: Longest = 2.f; break;
	case EMatchPhase::BallLive: Longest = 15.f; break;
	case EMatchPhase::BallDead: Longest = 2.2f; break;
	case EMatchPhase::InningsBreak: Longest = 8.5f; break;
	default: Longest = 4.f; break;
	}
	Expect(PhaseSeconds < Longest + 0.2f, FString::Printf(TEXT("stuck in %s"), *UEnum::GetDisplayValueAsText(State.Phase).ToString()));

	const bool bBefore = State.Phase < EMatchPhase::DeliverySetup;
	const bool bFresh = bBefore || bRestarted || State.Eliminator != LastEliminator;
	LastEliminator = State.Eliminator;
	CheckInnings(State.Match.First, TEXT("first innings"));
	if (State.Match.bSecondInnings)
	{
		CheckInnings(State.Match.Second, TEXT("second innings"));
		Expect(State.Match.Second.Target == State.Match.First.Runs + 1, TEXT("the target is not one more than the first innings"));
		Expect(State.Match.First.IsOver(), TEXT("the second innings began before the first ended"));
	}

	if (bBefore)
	{
		Expect(State.Match.First.LegalBalls == 0 && State.Match.First.Runs == 0 && !State.Match.bSecondInnings, TEXT("a new match did not start from nothing"));
	}
	else if (!bFresh && LastPhase >= EMatchPhase::DeliverySetup)
	{
		if (State.Match.bSecondInnings && LastMatch.bSecondInnings)
		{
			Expect(State.Match.First.Runs == LastMatch.First.Runs && State.Match.First.Wickets == LastMatch.First.Wickets, TEXT("the first innings changed after it ended"));
		}
		if (State.Match.bSecondInnings == LastMatch.bSecondInnings)
		{
			CheckBallScored(LastMatch.Current(), State.Innings());
		}
	}

	if (bExpectSkip)
	{
		bExpectSkip = false;
		Expect(State.IsPlayerBatting() || State.Phase == EMatchPhase::Finished || State.Phase == EMatchPhase::InningsBreak || bBefore || State.Menu != EGullMenu::None, TEXT("Enter did not skip the computer's innings"));
	}
	if (bNewPhase && State.Phase == EMatchPhase::Finished)
	{
		NoteFinish();
	}
	CheckScreen();
	CheckPlaces();
	CheckJoints();
	CheckShot(DeltaSeconds);
}

void AGullPlaytester::CheckInnings(const FInningsState& Innings, const TCHAR* Name)
{
	const FHouseRules& Rules = Game->State().Rules;
	if (Innings.Batters.IsEmpty())
	{
		return;
	}
	auto Bad = [Name](const TCHAR* What) { return FString::Printf(TEXT("%s: %s"), Name, What); };

	int32 BatterRuns = 0;
	int32 Outs = 0;
	for (const FBatterFigures& Batter : Innings.Batters)
	{
		BatterRuns += Batter.Runs;
		Outs += Batter.HowOut != EDismissal::None ? 1 : 0;
	}
	int32 BowlerBalls = 0;
	int32 BowlerRuns = 0;
	for (const FBowlerFigures& Bowler : Innings.Bowlers)
	{
		BowlerBalls += Bowler.LegalBalls;
		BowlerRuns += Bowler.Runs;
		Expect(Bowler.LegalBalls <= Rules.MaxOversPerBowler * Rules.BallsPerOver, Bad(TEXT("a bowler bowled too many overs")));
	}
	Expect(BatterRuns + Innings.Extras == Innings.Runs, Bad(TEXT("batters' runs and extras do not add up to the score")));
	Expect(BowlerBalls == Innings.LegalBalls, Bad(TEXT("bowlers' balls do not add up to the overs")));
	Expect(BowlerRuns <= Innings.Runs, Bad(TEXT("bowlers conceded more than the score")));
	Expect(Outs == Innings.Wickets, Bad(TEXT("batters out do not match the wickets")));
	Expect(Innings.Wickets <= Rules.WicketsToEndInnings(), Bad(TEXT("too many wickets")));
	Expect(Innings.LegalBalls <= Rules.OversPerInnings * Rules.BallsPerOver, Bad(TEXT("too many balls")));

	if (!Innings.IsOver())
	{
		Expect(Innings.Batters.IsValidIndex(Innings.Striker) && Innings.Batters[Innings.Striker].HowOut == EDismissal::None, Bad(TEXT("the batter on strike is already out")));
		Expect(Innings.Striker != Innings.NonStriker, Bad(TEXT("the same batter is at both ends")));
		Expect(Innings.IsLastBatterAlone() || Innings.Batters[Innings.NonStriker].HowOut == EDismissal::None, Bad(TEXT("the batter at the other end is already out")));
		Expect(Innings.Target == 0 || Innings.Runs < Innings.Target, Bad(TEXT("still playing after reaching the target")));
	}
}

void AGullPlaytester::CheckBallScored(const FInningsState& Before, const FInningsState& After)
{
	Expect(After.Runs >= Before.Runs, TEXT("the score went down"));
	Expect(After.Wickets >= Before.Wickets, TEXT("wickets went down"));
	Expect(After.LegalBalls >= Before.LegalBalls, TEXT("balls went down"));
	if (Before.IsOver())
	{
		Expect(After.Runs == Before.Runs && After.Wickets == Before.Wickets && After.LegalBalls == Before.LegalBalls, TEXT("the score changed after the innings ended"));
		return;
	}

	const int32 NewBalls = After.LegalBalls - Before.LegalBalls;
	const bool bScored = After.Runs != Before.Runs || After.Wickets != Before.Wickets || NewBalls != 0;
	if (!bScored || bSkipped)
	{
		return;
	}
	const FDeliveryResult& Result = Game->State().LastResult;
	++Balls;
	Expect(NewBalls <= 1, TEXT("one ball counted as several"));
	Expect(Game->Sim.GetRunsCompleted() < 5, TEXT("the batters ran five or more on one ball"));
	if (Game->Sim.GetRunsCompleted() > 3)
	{
		// Rare enough to be worth reading back event by event.
		FString Story;
		for (const FDeliveryEvent& Event : Game->Sim.GetEvents())
		{
			Story += FString::Printf(TEXT("%.2f %s; "), Event.Time, *UEnum::GetDisplayValueAsText(Event.Type).ToString());
		}
		UE_LOG(LogPlaytest, Display, TEXT("PLAYTEST LONG BALL [%s] ran %d, ball at %s: %s"), *StyleName, Game->Sim.GetRunsCompleted(), *Game->Sim.GetBall().Position.ToCompactString(), *Story);
	}
	Expect(After.Wickets - Before.Wickets <= 1, TEXT("two wickets fell on one ball"));
	Expect(After.Runs - Before.Runs == Result.TotalRuns(), TEXT("the score did not go up by the ball's runs"));
	Expect(LastPhase == EMatchPhase::BallLive, TEXT("a ball was scored while it was not live"));
	if (Before.bFreeHit)
	{
		Seen.FindOrAdd(TEXT("free hit"))++;
		Expect(!Result.IsWicket() || Result.Dismissal == EDismissal::RunOut, TEXT("out on a free hit without being run out"));
		Seen.FindOrAdd(TEXT("wide or no-ball on a free hit")) += Result.IsLegal() ? 0 : 1;
	}
	if (Style.Bat == EBat::DoubleTap && Game->Sim.WasHit())
	{
		Expect(!Game->Sim.GetRunners().IsRunning() && Game->Sim.GetRunsCompleted() == 0, TEXT("a double tap started a run"));
	}
	if (!Game->State().IsPlayerBatting())
	{
		Seen.FindOrAdd(TEXT("bowled ") + UEnum::GetDisplayValueAsText(Game->State().Style).ToString())++;
		Seen.FindOrAdd(TEXT("release ") + UEnum::GetDisplayValueAsText(Game->State().ReleaseQuality).ToString())++;
		Expect((Game->State().ReleaseQuality == EReleaseQuality::Overstepped) == (Result.Extra == EExtraType::NoBall), TEXT("overstepping and no-balls do not match"));
	}
	if (Before.IsLastBatterAlone())
	{
		Seen.FindOrAdd(TEXT("ball faced by the last batter alone"))++;
		Expect(Game->Sim.GetRunsCompleted() == 0, TEXT("a batter left alone ran"));
	}
	if (Result.IsWicket())
	{
		Seen.FindOrAdd(TEXT("out ") + UEnum::GetDisplayValueAsText(Result.Dismissal).ToString())++;
	}
	if (!Result.IsLegal())
	{
		Seen.FindOrAdd(UEnum::GetDisplayValueAsText(Result.Extra).ToString())++;
	}
	Seen.FindOrAdd(FString::Printf(TEXT("ran %d"), Game->Sim.GetRunsCompleted()))++;
	Seen.FindOrAdd(TEXT("four")) += Result.ScoringNet == ENetType::Straight && Result.BatRuns == 4 ? 1 : 0;
	Seen.FindOrAdd(TEXT("six")) += Result.ScoringNet == ENetType::Straight && Result.BatRuns == 6 ? 1 : 0;
	Seen.FindOrAdd(TEXT("overthrow")) += Game->Sim.WasOverthrown() ? 1 : 0;
	Seen.FindOrAdd(TEXT("byes")) += Result.ByeRuns > 0 ? 1 : 0;
}

void AGullPlaytester::CheckScreen()
{
	const ABoxCricketGameState& State = Game->State();
	if (!Game->Scoreboard || State.Phase < EMatchPhase::DeliverySetup)
	{
		return;
	}
	const FString Want = FString::Printf(TEXT("%d / %d"), State.Innings().Runs, State.Innings().Wickets);
	Expect(Game->Scoreboard->GetScoreText() == Want, TEXT("the scoreboard shows the wrong score"));
}

void AGullPlaytester::CheckPlaces()
{
	using namespace GullBox;
	const ABoxCricketGameState& State = Game->State();
	const FVector Ball = Game->Ball->GetActorLocation();
	Expect(!Ball.ContainsNaN(), TEXT("the ball's position is not a number"));
	Expect(Ball.X > KeeperNetX - 20.f && Ball.X < StraightNetX + 20.f && FMath::Abs(Ball.Y) < HalfWidth + 20.f && Ball.Z > -5.f && Ball.Z < Height + 20.f, TEXT("the ball left the box"));

	for (const AFielderCharacter* Fielder : Game->Fielders)
	{
		if (Fielder)
		{
			const FVector Place = Fielder->GetActorLocation();
			Expect(Fielder != Game->Fielders[0] || Place.X > 100.f || Fielder->IsCrouching(), TEXT("the keeper stood up in front of the camera"));
			Expect(FMath::Abs(Place.Y) < HalfWidth + 5.f && Place.X > KeeperNetX - 5.f && Place.X < StraightNetX + 5.f, TEXT("a fielder went through a net"));
		}
	}

	const bool bJustReleased = State.Phase == EMatchPhase::BallLive && LastPhase == EMatchPhase::RunUp;
	if (bJustReleased)
	{
		const float Gap = FVector::Dist(Game->Bowler->GetHandLocation(), Game->Plan.Release.Position);
		// The arm keeps moving for the rest of the frame, so a long frame leaves a longer gap.
		Expect(Gap < 45.f + GetWorld()->GetDeltaSeconds() * 1300.f, FString::Printf(TEXT("the ball did not leave the bowler's hand, gap %.0f cm"), Gap));
		for (int32 Index = 0; Index < Game->Fielders.Num(); ++Index)
		{
			const AFielderCharacter* Fielder = Game->Fielders[Index];
			Expect(!Fielder || FVector::Dist2D(Fielder->GetActorLocation(), FFieldingTeam::HomeOf(static_cast<EFieldRole>(Index))) < 60.f, TEXT("a fielder was not back in place when the ball was bowled"));
		}
	}
	if (State.Phase == EMatchPhase::RunUp && PhaseSeconds > 0.5f)
	{
		Expect(State.ReleaseBar < 0.f || !State.IsPlayerBatting(), TEXT("the release bar shows while batting"));
		Expect(Game->Batter->IsAtHome(), TEXT("the batter is not back in place for the next ball"));
		Expect(FMath::Abs(Game->Partner->GetActorLocation().X - FRunningPair::CreaseAt(EPitchEnd::Bowler)) < 30.f, TEXT("the partner is not back in place for the next ball"));
		Expect(Game->Partner->IsHidden() == State.Innings().IsLastBatterAlone(), TEXT("the partner shows at the wrong time"));
		Expect(!State.bSwung, TEXT("a shot was played before the ball was bowled"));
	}
}

void AGullPlaytester::CheckJoints()
{
	auto CheckBody = [&](const TCHAR* Who, const UCricketerBody* Body)
	{
		for (const FJointReading& Reading : Body ? Body->ReadJoints() : TArray<FJointReading>())
		{
			const FString Name = FString::Printf(TEXT("%s %s"), Who, *Reading.Joint.ToString().RightChop(6));
			auto Note = [&](const TCHAR* Way, float Value)
			{
				float& Most = JointExtremes.FindOrAdd(Name + Way, 0.f);
				Most = FMath::Max(Most, Value);
			};
			Note(TEXT(" bend"), Reading.Bend);
			Note(TEXT(" back"), -Reading.Bend);
			Note(TEXT(" side"), FMath::Abs(Reading.Sideways));
			Note(TEXT(" twist"), FMath::Abs(Reading.Twist));

			// A little more than CricketerAnim allows, for two poses blending.
			const FString Joint = Reading.Joint.ToString();
			const bool bHinge = Joint.EndsWith(TEXT("Forearm")) || Joint.EndsWith(TEXT("Calf"));
			const float MostBend = bHinge ? 155.f : Joint.EndsWith(TEXT("Hand")) ? 70.f : Joint.EndsWith(TEXT("Foot")) ? 60.f : 92.f;
			const float MostTwist = bHinge ? 90.f : Joint.EndsWith(TEXT("Hand")) ? 45.f : Joint.EndsWith(TEXT("Foot")) ? 40.f : 92.f;
			Expect(Reading.Bend > -8.f && Reading.Bend < MostBend, FString::Printf(TEXT("%s bends too far"), *Name));
			Expect(FMath::Abs(Reading.Sideways) < 15.f, FString::Printf(TEXT("%s bends sideways"), *Name));
			Expect(FMath::Abs(Reading.Twist) < MostTwist, FString::Printf(TEXT("%s twists too far"), *Name));
		}
	};
	CheckBody(TEXT("batter"), Game->Batter->GetBody());
	CheckBody(TEXT("bowler"), Game->Bowler->GetBody());
	CheckBody(TEXT("partner"), Game->Partner->GetBody());
	for (const AFielderCharacter* Fielder : Game->Fielders)
	{
		if (Fielder)
		{
			CheckBody(Fielder->IsCrouching() ? TEXT("keeper") : TEXT("fielder"), Fielder->GetBody());
		}
	}
}

void AGullPlaytester::CheckShot(float DeltaSeconds)
{
	const ABoxCricketGameState& State = Game->State();
	const UCricketerBody* Body = Game->Batter->GetBody();
	const FDeliverySim& Sim = Game->Sim;
	const bool bPlaying = State.Phase == EMatchPhase::BallLive || State.Phase == EMatchPhase::BallDead || State.Phase == EMatchPhase::RunUp;
	if (!Body || !State.IsPlayerBatting() || !bPlaying || !Game->Batter->IsAtHome() || State.Menu != EGullMenu::None || DeltaSeconds <= 0.f || Sim.GetRunners().IsRunning())
	{
		LastBones.Reset();
		ShotSeconds = -1.f;
		return;
	}

	const FVector Arrives = Sim.GetPlaceAtBat();
	auto Note = [&](const FString& What, float Value)
	{
		float* Most = ShotExtremes.Find(What);
		if (!Most || Value > *Most)
		{
			ShotExtremes.Add(What, Value);
			ShotNotes.Add(What, FString::Printf(TEXT("frame %lld, shot %.2f, ball %.0f across %.0f up, aim %.0f"), Frames, ShotSeconds, Arrives.Y, Arrives.Z, FMath::RadiansToDegrees(FMath::Atan2(Game->Batter->ReadAim().X, Game->Batter->ReadAim().Y))));
		}
	};

	// The blade of the bat, from its shoulder to its toe.
	const CricketPoses::FBatting& Held = Body->GetHeld();
	const FTransform Place = Body->GetComponentTransform();
	const FVector Blade = Place.TransformVectorNoScale(Held.Blade);
	const FVector Shoulder = Place.TransformPosition(Held.Hands) + Blade * 22.f;
	const FVector Toe = Place.TransformPosition(Held.Hands) + Blade * 76.f;
	Note(TEXT("toe below the turf"), -Toe.Z);
	Expect(Toe.Z > -1.f, TEXT("the bat went into the ground"));
	if (FMath::Abs(Toe.X) < 4.f && FMath::Abs(Toe.Y) < GullBox::StumpHalfWidth && Toe.Z < GullBox::StumpHeight)
	{
		Expect(false, TEXT("the bat went through the stumps"));
	}

	// One shot, from the key to the next ball.
	const float Swing = Game->Batter->GetSwingSeconds();
	const bool bSwinging = Swing >= 0.f;
	if (!bSwinging || Swing < LastSwing)
	{
		bShotJudged = false;
		ClosestToBall = 1000.f;
	}
	ShotSeconds = Swing;
	LastSwing = Swing;
	// Only the cover drive has been fitted to video so far. Other shots turn it round, and are only counted.
	const bool bCoverDrive = !Game->Batter->IsSwingLofted() && FMath::Abs(Game->Batter->GetSwingAngle() - 38.f) < 30.f;
	const auto Check = [&](bool bOk, const FString& Problem)
	{
		if (bCoverDrive || !bSwinging)
		{
			Expect(bOk, Problem);
		}
		else if (!bOk)
		{
			Seen.FindOrAdd(TEXT("other shot: ") + Problem)++;
		}
	};
	// Pressing long before the ball hurries the whole stride into the swing.
	const bool bHurried = bSwinging && Game->Batter->GetSwingReadiness() > 0.2f;
	const float SinceContact = ShotSeconds - Game->Batter->GetSwingLead();
	if (bSwinging && FMath::Abs(SinceContact) < 0.07f)
	{
		// The bat crosses the ball between frames, so join up where it was and where it is.
		for (float Between = 0.f; Between <= 1.f; Between += 0.1f)
		{
			const FVector To = LastBones.Num() ? FMath::Lerp(LastToe, Toe, Between) : Toe;
			ClosestToBall = FMath::Min(ClosestToBall, static_cast<float>(FMath::PointDistToSegment(Arrives, Shoulder, To)));
		}
	}
	const FName FrontAnkle(TEXT("Bip01-L-Foot"));
	const FName BackAnkle(TEXT("Bip01-R-Foot"));
	if (bSwinging && SinceContact >= 0.07f && !bShotJudged)
	{
		bShotJudged = true;
		FrontFootAtContact = Body->GetBoneLocation(FrontAnkle);
		BackFootAtContact = Body->GetBoneLocation(BackAnkle);
		if (Sim.WasHit())
		{
			Seen.FindOrAdd(TEXT("shot that met the ball"))++;
			const TCHAR* Where = Arrives.Y < -30.f ? TEXT("leg side") : Arrives.Y < 12.f ? TEXT("straight") : Arrives.Y < 45.f ? TEXT("off side") : TEXT("wide");
			const TCHAR* High = Arrives.Z < 25.f ? TEXT("low") : Arrives.Z < 75.f ? TEXT("middling") : TEXT("high");
			Seen.FindOrAdd(FString::Printf(TEXT("hit %s %s"), High, Where))++;
			Note(FString::Printf(TEXT("bat missed the ball, %s %s"), High, Where), ClosestToBall);
			// Half a blade and half a ball, and a little for the frames between.
			Check(ClosestToBall < (Arrives.Y > 80.f ? 17.f : 12.f), TEXT("a ball was hit without the bat touching it"));
			UE_LOG(LogPlaytest, Verbose, TEXT("SHOTLINE %.0f %.0f %.1f %.3f"), Arrives.Y, Arrives.Z, ClosestToBall, Sim.GetTimingError());
		}
		else
		{
			Seen.FindOrAdd(TEXT("shot that missed the ball"))++;
		}
	}
	if (bShotJudged && SinceContact < 0.65f)
	{
		Note(TEXT("front foot slid"), FVector::Dist2D(Body->GetBoneLocation(FrontAnkle), FrontFootAtContact));
		Note(TEXT("back foot slid"), FVector::Dist2D(Body->GetBoneLocation(BackAnkle), BackFootAtContact));
		Note(TEXT("front foot off the ground"), Body->GetBoneLocation(FrontAnkle).Z);
		// The back foot drags up on its toe after the drive, as Kohli's does, but only towards the bowler and not far.
		const FVector Dragged = Place.InverseTransformVector(Body->GetBoneLocation(BackAnkle) - BackFootAtContact);
		Check(FVector::Dist2D(Body->GetBoneLocation(FrontAnkle), FrontFootAtContact) < 3.f && FMath::Abs(Dragged.Y) < 4.f && Dragged.X > -3.f && Dragged.X < 20.f, TEXT("a planted foot slid during the shot"));
		if (FVector::Dist2D(Body->GetBoneLocation(FrontAnkle), FrontFootAtContact) >= 3.f || FVector::Dist2D(Body->GetBoneLocation(BackAnkle), BackFootAtContact) >= 3.f)
		{
			UE_LOG(LogPlaytest, Verbose, TEXT("SLID front %.1f back %.1f, swing %.3f, readiness %.2f, phase %s, frame %lld"), FVector::Dist2D(Body->GetBoneLocation(FrontAnkle), FrontFootAtContact), FVector::Dist2D(Body->GetBoneLocation(BackAnkle), BackFootAtContact), ShotSeconds, Game->Batter->GetSwingReadiness(), *UEnum::GetDisplayValueAsText(State.Phase).ToString(), Frames);
		}
	}
	for (const FName& Ankle : { FrontAnkle, BackAnkle })
	{
		Note(TEXT("ankle below where it stands"), 10.f - Body->GetBoneLocation(Ankle).Z);
		Expect(Body->GetBoneLocation(Ankle).Z > 7.f, TEXT("a foot went into the ground"));
	}

	// Nothing may jump from one frame to the next. Speeds are in cm/s.
	// Speeds are in real time, so the pause on a perfect hit does not look like a leap.
	const float RealSeconds = static_cast<float>(FApp::GetDeltaTime());
	const bool bSmooth = LastBones.Num() > 0 && RealSeconds < 0.04f;
	for (const TCHAR* Name : { TEXT("Bip01-Head"), TEXT("Bip01-Pelvis"), TEXT("Bip01-L-Forearm"), TEXT("Bip01-R-Forearm"), TEXT("Bip01-L-Hand"), TEXT("Bip01-R-Hand"), TEXT("Bip01-L-Calf"), TEXT("Bip01-R-Calf"), TEXT("Bip01-L-Foot"), TEXT("Bip01-R-Foot") })
	{
		const FName Bone(Name);
		const FVector Now = Body->GetBoneLocation(Bone);
		if (bSmooth)
		{
			const TCHAR* When = ShotSeconds < 0.f ? TEXT("waiting") : SinceContact < 0.2f ? TEXT("hitting") : TEXT("after");
			const float Speed = FVector::Dist(Now, LastBones.FindRef(Bone)) / RealSeconds;
			Note(FString::Printf(TEXT("speed %s %s"), When, Name + 6), Speed);
			// A drive moves the hands at about 7 metres a second. Anything much quicker is a joint snapping across.
			const float Most = bHurried ? 2500.f : SinceContact < 0.2f ? 1000.f : 550.f;
			// At high frame rates, a couple of centimetres of wobble looks like speed.
			Check(Speed < Most || Speed * RealSeconds < 3.f, FString::Printf(TEXT("the batter's %s jumped while %s"), Name + 6, When));
			if (Speed >= Most && Speed * RealSeconds >= 3.f)
			{
				UE_LOG(LogPlaytest, Verbose, TEXT("JUMP %s %.0f cm/s, %.1f cm, swing %.3f, readiness %.2f, frame %lld"), Name + 6, Speed, Speed * RealSeconds, ShotSeconds, Game->Batter->GetSwingReadiness(), Frames);
			}
		}
		LastBones.Add(Bone, Now);
	}
	LastToe = Toe;
	if (bSwinging)
	{
		auto At = [&](const TCHAR* Bone) { const FVector Spot = Place.InverseTransformPosition(Body->GetBoneLocation(FName(Bone))); return FString::Printf(TEXT("%.0f %.0f %.0f"), Spot.X, Spot.Y, Spot.Z); };
		UE_LOG(LogPlaytest, Verbose, TEXT("SHOTTRACE %lld %.3f ball %.0f hips %s front %s knee %s back %s elbows %s, %s hands %s, %s head %s shoulders %s, %s backknee %s neck %s grip %s toe %s"), Frames, SinceContact, Arrives.Y, *At(TEXT("Bip01-Pelvis")), *At(TEXT("Bip01-L-Foot")), *At(TEXT("Bip01-L-Calf")), *At(TEXT("Bip01-R-Foot")), *At(TEXT("Bip01-L-Forearm")), *At(TEXT("Bip01-R-Forearm")), *At(TEXT("Bip01-L-Hand")), *At(TEXT("Bip01-R-Hand")), *At(TEXT("Bip01-Head")), *At(TEXT("Bip01-L-UpperArm")), *At(TEXT("Bip01-R-UpperArm")), *At(TEXT("Bip01-R-Calf")), *At(TEXT("Bip01-Neck")), *FString::Printf(TEXT("%.0f %.0f %.0f"), Held.Hands.X, Held.Hands.Y, Held.Hands.Z), *FString::Printf(TEXT("%.0f %.0f %.0f"), (Held.Hands + Held.Blade * 76.f).X, (Held.Hands + Held.Blade * 76.f).Y, (Held.Hands + Held.Blade * 76.f).Z));
	}
}

void AGullPlaytester::NoteFinish()
{
	const ABoxCricketGameState& State = Game->State();
	const FMatchState& Match = State.Match;
	++Matches;
	const EMatchOutcome Outcome = Match.Outcome();
	Expect(Outcome != EMatchOutcome::InProgress, TEXT("the match finished with no result"));
	Expect(Outcome != EMatchOutcome::Tied, TEXT("the match finished level, with no eliminator"));
	Seen.FindOrAdd(TEXT("eliminator")) += State.Eliminator > 0 ? 1 : 0;
	Seen.FindOrAdd(TEXT("second eliminator")) += State.Eliminator > 1 ? 1 : 0;
	Expect((Match.Second.Runs > Match.First.Runs) == (Outcome == EMatchOutcome::SecondSideWins), TEXT("the wrong side won"));
	Expect((Match.Second.Runs == Match.First.Runs) == (Outcome == EMatchOutcome::Tied), TEXT("level scores were not a tie"));

	Seen.FindOrAdd(State.bPlayerBatsFirst ? TEXT("match batting first") : TEXT("match chasing"))++;
	Seen.FindOrAdd(Outcome == EMatchOutcome::Tied ? TEXT("tie") : (Outcome == EMatchOutcome::FirstSideWins) == State.bPlayerBatsFirst ? TEXT("player won") : TEXT("computer won"))++;
	for (const FInningsState* Innings : { &Match.First, &Match.Second })
	{
		Seen.FindOrAdd(TEXT("innings ended: ") + UEnum::GetDisplayValueAsText(Innings->End).ToString())++;
	}
	Seen.FindOrAdd(TEXT("won or lost on the last ball")) += Match.Second.BallsLeft(State.Rules) == 0 && FMath::Abs(Match.Second.Runs - Match.First.Runs) <= 6 ? 1 : 0;
	UE_LOG(LogPlaytest, Display, TEXT("PLAYTEST MATCH [%s] %d: player %d/%d, computer %d/%d. %s"), *StyleName, Matches,
		State.PlayerInnings().Runs, State.PlayerInnings().Wickets, State.ComputerInnings().Runs, State.ComputerInnings().Wickets, *Game->Scoreboard->GetMessageText());
}

void AGullPlaytester::Finish()
{
	TArray<FKey> Held = Down.Array();
	for (const FKey& Key : Held)
	{
		Release(Key);
	}
	FString Things;
	Seen.KeySort(TLess<FString>());
	for (const TPair<FString, int32>& Pair : Seen)
	{
		if (Pair.Value > 0)
		{
			Things += FString::Printf(TEXT("%s %d; "), *Pair.Key, Pair.Value);
		}
	}
	UE_LOG(LogPlaytest, Display, TEXT("PLAYTEST SEEN [%s] %s"), *StyleName, *Things);
	FString Joints;
	JointExtremes.KeySort(TLess<FString>());
	for (const TPair<FString, float>& Pair : JointExtremes)
	{
		Joints += FString::Printf(TEXT("%s %.0f; "), *Pair.Key, Pair.Value);
	}
	UE_LOG(LogPlaytest, Display, TEXT("PLAYTEST JOINTS [%s] %s"), *StyleName, *Joints);
	ShotExtremes.KeySort(TLess<FString>());
	for (const TPair<FString, float>& Pair : ShotExtremes)
	{
		UE_LOG(LogPlaytest, Display, TEXT("PLAYTEST SHOT [%s] %s %.1f (%s)"), *StyleName, *Pair.Key, Pair.Value, *ShotNotes.FindRef(Pair.Key));
	}
	for (const TPair<FString, int32>& Pair : Problems)
	{
		UE_LOG(LogPlaytest, Display, TEXT("PLAYTEST COUNT [%s] %s: %d frames"), *StyleName, *Pair.Key, Pair.Value);
	}
	UE_LOG(LogPlaytest, Display, TEXT("PLAYTEST DONE [%s] %d matches, %d balls, %.0f s of play, %d kinds of problem"), *StyleName, Matches, Balls, Clock, Problems.Num());
	SetActorTickEnabled(false);
	FPlatformMisc::RequestExit(false);
}
