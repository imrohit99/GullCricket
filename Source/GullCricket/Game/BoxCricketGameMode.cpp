#include "Game/BoxCricketGameMode.h"
#include "Blueprint/UserWidget.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BatterPawn.h"
#include "Game/BatterRig.h"
#include "Game/BowlerCharacter.h"
#include "Game/BoxArena.h"
#include "Game/CricketBall.h"
#include "Game/CricketerBody.h"
#include "Game/FielderCharacter.h"
#include "Game/GullPlaytester.h"
#include "Game/GullSounds.h"
#include "Game/ScoreboardWidget.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Rules/BoxCricketRules.h"

DEFINE_LOG_CATEGORY_STATIC(LogGullCricket, Log, All);

static TAutoConsoleVariable<int32> CVarAutoBat(
	TEXT("gull.AutoBat"), 0,
	TEXT("For testing. 1 plays the match by itself, both batting and bowling. 2 also starts new matches."));

static TAutoConsoleVariable<int32> CVarOvers(
	TEXT("gull.Overs"), 0,
	TEXT("Overs an innings in the next match. 0 uses the number in the menu."));

namespace
{
	constexpr float BreakSeconds = 8.f;
	constexpr float RunCallDelay = 0.2f;
	/** The partner runs on the off side of the pitch, clear of the bowler and the other batter. */
	constexpr float PartnerY = 125.f;
	/** The release bar is full this long before the ball really leaves the hand, so a late press can still count. */
	constexpr float ReleaseLead = 0.22f;

	const TCHAR* SettingsSection = TEXT("GullCricket");

	FVector PartnerHome()
	{
		return FVector(FRunningPair::CreaseAt(EPitchEnd::Bowler), PartnerY, 0.f);
	}
}

ABoxCricketGameMode::ABoxCricketGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	GameStateClass = ABoxCricketGameState::StaticClass();
	DefaultPawnClass = ABatterPawn::StaticClass();
	HouseRules = TSoftObjectPtr<UHouseRulesAsset>(FSoftObjectPath(TEXT("/Game/Data/DA_HouseRules_Default.DA_HouseRules_Default")));
}

ABoxCricketGameState& ABoxCricketGameMode::State() const
{
	return *CastChecked<ABoxCricketGameState>(GameState);
}

void ABoxCricketGameMode::StartPlay()
{
	Super::StartPlay();

	FString Style;
	bTesting = FParse::Value(FCommandLine::Get(), TEXT("GullPlaytest="), Style);
	UWorld* World = GetWorld();
	// After a hitch, slow everything down together, so the ball does not skip past the bat or leave the bowler behind.
	World->GetWorldSettings()->MaxUndilatedFrameTime = 1.f / 20.f;
	const TActorIterator<ABoxArena> Placed(World);
	Arena = Placed ? *Placed : World->SpawnActor<ABoxArena>();
	Ball = World->SpawnActor<ACricketBall>();
	Bowler = World->SpawnActor<ABowlerCharacter>();
	Partner = World->SpawnActor<APartnerCharacter>();

	FFieldingTeam Team;
	Team.TakePositions(Fielding);
	for (const FFielder& Place : Team.GetFielders())
	{
		AFielderCharacter* Fielder = nullptr;
		if (Place.Role != EFieldRole::Bowler)
		{
			Fielder = World->SpawnActor<AFielderCharacter>();
			Fielder->TakeRole(Place.Role);
		}
		Fielders.Add(Fielder);
	}

	LoadSettings();
	APlayerController* Player = World->GetFirstPlayerController();
	Batter = Player ? Cast<ABatterPawn>(Player->GetPawn()) : nullptr;
	if (Batter)
	{
		// The batter and camera are laid out from the stumps, wherever the player start was placed.
		Batter->SetActorTransform(FTransform::Identity);
		Player->SetControlRotation(FRotator::ZeroRotator);
		Batter->OnCommand.BindUObject(this, &ABoxCricketGameMode::HandleCommand);
	}
	if (Player && Player->IsLocalController())
	{
		Scoreboard = CreateWidget<UScoreboardWidget>(Player);
		Scoreboard->AddToViewport();
	}

	Random.GenerateNewSeed();
	AGullPlaytester::StartIfAsked(*this);
	ABatterRigStage::StartIfAsked(*GetWorld());
	ShowMainMenu();
}

void ABoxCricketGameMode::EnterPhase(EMatchPhase Phase)
{
	PhaseTime = 0.f;
	State().Phase = Phase;
	State().OnMatchChanged.Broadcast();
}

// ---------------------------------------------------------------- menus

void ABoxCricketGameMode::LoadSettings()
{
	const UHouseRulesAsset* Asset = HouseRules.LoadSynchronous();
	Chosen = Asset ? Asset->Rules : FHouseRules();
	bool bSound = true;
	if (!bTesting)
	{
		GConfig->GetInt(SettingsSection, TEXT("Overs"), Chosen.OversPerInnings, GGameUserSettingsIni);
		GConfig->GetBool(SettingsSection, TEXT("RoofIsOut"), Chosen.bRoofIsOut, GGameUserSettingsIni);
		GConfig->GetBool(SettingsSection, TEXT("NetCatchIsOut"), Chosen.bNetCatchIsOut, GGameUserSettingsIni);
		GConfig->GetBool(SettingsSection, TEXT("OneBounceCatchIsOut"), Chosen.bOneBounceCatchIsOut, GGameUserSettingsIni);
		GConfig->GetBool(SettingsSection, TEXT("LastBatterStands"), Chosen.bLastBatterStands, GGameUserSettingsIni);
		GConfig->GetBool(SettingsSection, TEXT("FreeHit"), Chosen.bFreeHitAfterNoBall, GGameUserSettingsIni);
		GConfig->GetBool(SettingsSection, TEXT("Sound"), bSound, GGameUserSettingsIni);
	}
	Chosen.OversPerInnings = FMath::Clamp(Chosen.OversPerInnings, 1, 20);

	Sounds = NewObject<UGullSounds>(this);
	Sounds->Load(this);
	Sounds->SetEnabled(bSound);
}

void ABoxCricketGameMode::SaveSettings() const
{
	if (bTesting)
	{
		return;
	}
	GConfig->SetInt(SettingsSection, TEXT("Overs"), Chosen.OversPerInnings, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("RoofIsOut"), Chosen.bRoofIsOut, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("NetCatchIsOut"), Chosen.bNetCatchIsOut, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("OneBounceCatchIsOut"), Chosen.bOneBounceCatchIsOut, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("LastBatterStands"), Chosen.bLastBatterStands, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("FreeHit"), Chosen.bFreeHitAfterNoBall, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("Sound"), Sounds->IsEnabled(), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void ABoxCricketGameMode::OpenMenu(EGullMenu Menu)
{
	State().Menu = Menu;
	State().MenuChoice = 0;
	UGameplayStatics::SetGamePaused(this, Menu == EGullMenu::Pause);
	ListMenu();
}

void ABoxCricketGameMode::CloseMenu()
{
	State().Menu = EGullMenu::None;
	State().MenuItems.Reset();
	UGameplayStatics::SetGamePaused(this, false);
	State().OnMatchChanged.Broadcast();
}

void ABoxCricketGameMode::ListMenu()
{
	TArray<FString>& Items = State().MenuItems;
	const FString Sound = FString::Printf(TEXT("Sound:  %s"), Sounds->IsEnabled() ? TEXT("on") : TEXT("off"));
	switch (State().Menu)
	{
	case EGullMenu::Main:
		Items = { TEXT("Play"), FString::Printf(TEXT("Overs each:  %d"), Chosen.OversPerInnings), TEXT("House rules"), Sound, TEXT("Quit") };
		break;
	case EGullMenu::HouseRules:
		Items = {
			FString::Printf(TEXT("Hitting the roof:  %s"), Chosen.bRoofIsOut ? TEXT("out") : TEXT("dead ball")),
			FString::Printf(TEXT("Catch off a net:  %s"), Chosen.bNetCatchIsOut ? TEXT("out") : TEXT("not out")),
			FString::Printf(TEXT("One-bounce catch:  %s"), Chosen.bOneBounceCatchIsOut ? TEXT("out") : TEXT("not out")),
			FString::Printf(TEXT("Last batter:  %s"), Chosen.bLastBatterStands ? TEXT("bats on alone") : TEXT("innings ends")),
			FString::Printf(TEXT("Free hit after a no-ball:  %s"), Chosen.bFreeHitAfterNoBall ? TEXT("yes") : TEXT("no")),
			TEXT("Back"),
		};
		break;
	case EGullMenu::Pause:
		Items = { TEXT("Resume"), TEXT("New match"), Sound, TEXT("Main menu"), TEXT("Quit") };
		break;
	default:
		Items.Reset();
		break;
	}
	State().OnMatchChanged.Broadcast();
}

/** Step is -1 or 1 for the left and right keys, and 0 to press the item. */
void ABoxCricketGameMode::ChooseMenuItem(int32 Step)
{
	const int32 Item = State().MenuChoice;
	auto Quit = [this]()
	{
		if (bTesting)
		{
			ShowMainMenu();
			return;
		}
		UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
	};
	auto ToggleSound = [this]()
	{
		Sounds->SetEnabled(!Sounds->IsEnabled());
		SaveSettings();
		ListMenu();
	};

	switch (State().Menu)
	{
	case EGullMenu::Main:
		if (Item == 1)
		{
			Chosen.OversPerInnings = (Chosen.OversPerInnings + (Step < 0 ? 18 : 0)) % 20 + 1;
			SaveSettings();
			ListMenu();
		}
		else if (Item == 3)
		{
			ToggleSound();
		}
		else if (Step == 0)
		{
			Item == 0 ? StartToss() : Item == 2 ? OpenMenu(EGullMenu::HouseRules) : Quit();
		}
		break;

	case EGullMenu::HouseRules:
		if (Item < 5)
		{
			bool* const Switches[] = { &Chosen.bRoofIsOut, &Chosen.bNetCatchIsOut, &Chosen.bOneBounceCatchIsOut, &Chosen.bLastBatterStands, &Chosen.bFreeHitAfterNoBall };
			*Switches[Item] = !*Switches[Item];
			SaveSettings();
			ListMenu();
		}
		else if (Step == 0)
		{
			OpenMenu(EGullMenu::Main);
			State().MenuChoice = 2;
			ListMenu();
		}
		break;

	case EGullMenu::Pause:
		if (Item == 2)
		{
			ToggleSound();
		}
		else if (Step == 0)
		{
			Item == 0 ? CloseMenu() : Item == 1 ? StartToss() : Item == 3 ? ShowMainMenu() : Quit();
		}
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------- before the match

FHouseRules ABoxCricketGameMode::MatchRules() const
{
	FHouseRules Rules = Chosen;
	if (CVarOvers.GetValueOnGameThread() > 0)
	{
		Rules.OversPerInnings = CVarOvers.GetValueOnGameThread();
	}
	Rules.MakePlayable();
	return Rules;
}

void ABoxCricketGameMode::ShowMainMenu()
{
	ClearField();
	EnterPhase(EMatchPhase::MainMenu);
	OpenMenu(EGullMenu::Main);
}

void ABoxCricketGameMode::StartToss()
{
	CloseMenu();
	ClearField();
	EnterPhase(EMatchPhase::Toss);
}

/** Puts everyone back and wipes the score, ready for a new match. */
void ABoxCricketGameMode::ClearField()
{
	ABoxCricketGameState& Game = State();
	Game.Rules = MatchRules();
	Game.bPlayerBatsFirst = true;
	Game.Eliminator = 0;
	Game.Match.Start(Game.Rules);
	StartInnings();
}

void ABoxCricketGameMode::CallToss(bool bHeads)
{
	State().bCoinWasHeads = Random.FRand() < 0.5f;
	Sounds->Coin();
	if (State().bCoinWasHeads == bHeads)
	{
		EnterPhase(EMatchPhase::ChooseInnings);
		return;
	}
	// The computer would rather chase.
	State().bPlayerBatsFirst = Random.FRand() < 0.65f;
	EnterPhase(EMatchPhase::TossLost);
}

void ABoxCricketGameMode::StartMatch(bool bPlayerBatsFirst)
{
	ABoxCricketGameState& Game = State();
	Game.Rules = MatchRules();
	Game.Match.Start(Game.Rules);
	Game.bPlayerBatsFirst = bPlayerBatsFirst;
	Game.Eliminator = 0;
	StartInnings();
	SetUpBall();
}

// ---------------------------------------------------------------- the match

bool ABoxCricketGameMode::IsPlayerBowling() const
{
	return State().IsPlaying() && !State().IsPlayerBatting();
}

void ABoxCricketGameMode::StartInnings()
{
	const bool bPlayerBatting = State().IsPlayerBatting();
	const FTeamKit BattingKit = bPlayerBatting ? FTeamKit::Player() : FTeamKit::Computer();
	const FTeamKit FieldingKit = bPlayerBatting ? FTeamKit::Computer() : FTeamKit::Player();
	bOverFinished = false;
	LastHolder = INDEX_NONE;
	Sim = FDeliverySim();
	State().ReleaseBar = -1.f;
	Arena->ResetStumps();
	Arena->HidePitchMarker();
	Bowler->Wear(FieldingKit);
	Bowler->StandAtMark();
	Partner->Wear(BattingKit);
	Partner->PlaceAt(PartnerHome());
	for (AFielderCharacter* Fielder : Fielders)
	{
		if (Fielder)
		{
			Fielder->Wear(FieldingKit);
		}
	}
	if (Batter)
	{
		Batter->Wear(BattingKit);
		Batter->ShowAim(bPlayerBatting);
		Batter->ResetStance();
		Batter->LookFromBowlersEnd(!bPlayerBatting);
	}
}

/** The computer batter makes up its mind about the ball in Plan. */
void ABoxCricketGameMode::FaceBall()
{
	const FInningsState& Innings = State().Innings();
	Computer.Face(ComputerBatting, Plan, FComputerBatter::PressureFor(Innings.RunsNeeded(), Innings.BallsLeft(State().Rules)), Random);
}

void ABoxCricketGameMode::BeginSim()
{
	// A batter left alone has nobody to run with.
	Sim.Begin(Plan, Batting, Random.RandRange(0, MAX_int32 - 1), &Fielding, State().Innings().IsLastBatterAlone() ? nullptr : &Running);
}

void ABoxCricketGameMode::SetUpBall()
{
	ABoxCricketGameState& Game = State();
	if (bOverFinished)
	{
		Game.Match.Current().StartNextOver(Game.Rules);
		bOverFinished = false;
	}
	Plan = FDeliveryPlanner::Plan(Bowling, Random);
	FaceBall();
	AutoBatError = Random.FRandRange(-0.1f, 0.1f);
	EventsShown = 0;
	LastHolder = INDEX_NONE;
	Game.bSwung = false;
	Game.BallSpeedKph = 0.f;
	Game.bCanRun = false;
	Game.RunsThisBall = 0;
	Game.bReleased = false;
	Game.ReleaseBar = -1.f;

	Arena->ResetStumps();
	Arena->ShowPitchMarker(Game.IsPlayerBatting() ? Plan.PitchPoint : FVector(Spot.X, Spot.Y, 0.0), Game.IsPlayerBatting() ? 1.f : 1.9f);
	Bowler->StandAtMark();
	Partner->PlaceAt(PartnerHome());
	if (Batter)
	{
		Batter->ResetStance();
	}
	EnterPhase(EMatchPhase::DeliverySetup);
}

void ABoxCricketGameMode::ReleaseBall()
{
	if (!State().IsPlayerBatting() && !State().bReleased)
	{
		// The bar ran out, so the ball slips out without any care.
		LetGo(-1.f);
	}
	BeginSim();
	State().BallSpeedKph = Plan.Release.Velocity.Size() * 0.036f;
	State().ReleaseBar = -1.f;
	const float Late = FMath::Max(0.f, PhaseTime - RunUpSeconds);
	EnterPhase(EMatchPhase::BallLive);
	// The frame rarely lands exactly on the release, so give the ball the time it missed.
	TickLiveBall(Late);
}

void ABoxCricketGameMode::TickBowlingAim(float DeltaSeconds)
{
	if (!Batter)
	{
		return;
	}
	// The camera looks back down the pitch, so up is towards the batter and right is the leg side.
	const FVector2D Push = Batter->ReadAim() * SpotSpeed * DeltaSeconds;
	Spot = FDeliveryPlanner::ClampSpot(Spot + FVector2D(-Push.Y, -Push.X * 0.6));
	Arena->ShowPitchMarker(FVector(Spot.X, Spot.Y, 0.0), 1.9f);
}

void ABoxCricketGameMode::LetGo(float Error)
{
	State().bReleased = true;
	State().ReleaseQuality = FDeliveryPlanner::JudgeRelease(Bowling, Error);
	Plan = FDeliveryPlanner::PlanChosen(Bowling, State().Style, Spot, Error, Random);
	FaceBall();
	Arena->HidePitchMarker();
	State().OnMatchChanged.Broadcast();
}

void ABoxCricketGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HitPause > 0.f)
	{
		// Counted in real time, since game time has all but stopped.
		HitPause -= FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
		if (HitPause <= 0.f)
		{
			UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		}
	}
	if (!Ball)
	{
		return;
	}
	PhaseTime += DeltaSeconds;
	TickAutoBat();

	const EMatchPhase Phase = State().Phase;
	switch (Phase)
	{
	case EMatchPhase::MainMenu:
	case EMatchPhase::Toss:
	case EMatchPhase::ChooseInnings:
	case EMatchPhase::Finished:
		Ball->StayInHandOf(Bowler->GetBody());
		break;

	case EMatchPhase::TossLost:
		Ball->StayInHandOf(Bowler->GetBody());
		if (PhaseTime >= 3.5f)
		{
			StartMatch(State().bPlayerBatsFirst);
		}
		break;

	case EMatchPhase::InningsBreak:
		Ball->StayInHandOf(Bowler->GetBody());
		if (PhaseTime >= BreakSeconds)
		{
			SetUpBall();
		}
		break;

	case EMatchPhase::DeliverySetup:
		Ball->StayInHandOf(Bowler->GetBody());
		if (!State().IsPlayerBatting())
		{
			// The player starts the run-up when they are ready.
			TickBowlingAim(DeltaSeconds);
		}
		else if (PhaseTime >= SetupSeconds)
		{
			Bowler->StartRunUp(RunUpSeconds);
			EnterPhase(EMatchPhase::RunUp);
		}
		break;

	case EMatchPhase::RunUp:
		Ball->StayInHandOf(Bowler->GetBody());
		if (!State().IsPlayerBatting() && !State().bReleased)
		{
			TickBowlingAim(DeltaSeconds);
			State().ReleaseBar = PhaseTime / (RunUpSeconds - ReleaseLead);
		}
		if (PhaseTime >= RunUpSeconds)
		{
			ReleaseBall();
		}
		break;

	case EMatchPhase::BallLive:
		TickLiveBall(DeltaSeconds);
		break;

	case EMatchPhase::BallDead:
		Sim.Advance(DeltaSeconds);
		if (PhaseTime >= DeadBallSeconds)
		{
			AfterDeadBall();
		}
		break;
	}
	ShowFielders();
	ShowRunners();
}

void ABoxCricketGameMode::TickLiveBall(float DeltaSeconds)
{
	if (!State().IsPlayerBatting())
	{
		if (Computer.WantsToSwing(Sim, Batting.SwingLead))
		{
			PlaySwing(Computer.GetAim(), Computer.IsLofted());
		}
		if (Computer.WantsToRun(Sim))
		{
			Sim.CallRun();
		}
	}

	Sim.Advance(DeltaSeconds);
	ShowNewEvents();
	if (State().bCanRun != Sim.CanRun() || State().RunsThisBall != Sim.GetRunsCompleted())
	{
		State().bCanRun = Sim.CanRun();
		State().RunsThisBall = Sim.GetRunsCompleted();
		State().OnMatchChanged.Broadcast();
	}
	if (Sim.IsDead())
	{
		ScoreBall();
		const ABoxCricketGameState& Game = State();
		const FDeliveryResult& Result = Game.LastResult;
		UE_LOG(LogGullCricket, Display, TEXT("%s: %s%s%s, ran %d, timing %s %+.0f ms. Score %d/%d after %s overs"),
			Game.IsPlayerBatting() ? TEXT("Player") : TEXT("Computer"), *Result.ToShortString(), Game.bDropped ? TEXT(" (dropped)") : TEXT(""), Game.bOverthrown ? TEXT(" (overthrow)") : TEXT(""), Sim.GetRunsCompleted(),
			*UEnum::GetDisplayValueAsText(Game.Timing).ToString(), Game.TimingError * 1000.f,
			Game.Innings().Runs, Game.Innings().Wickets, *Game.Innings().OversText(Game.Rules));
		if (Result.IsWicket() || Result.ScoringNet == ENetType::Straight)
		{
			Sounds->Cheer(Result.IsWicket() || Result.BatRuns == 6 ? 4.5f : 3.f, Result.IsWicket() || Result.BatRuns == 6 ? 0.7f : 0.45f);
		}
		EnterPhase(EMatchPhase::BallDead);
	}
}

void ABoxCricketGameMode::ScoreBall()
{
	ABoxCricketGameState& Game = State();
	Game.Timing = Sim.GetQuality();
	Game.bDropped = Sim.WasDropped();
	Game.bOverthrown = Sim.WasOverthrown();
	Game.LastResult = FBoxCricketRules::Resolve(Game.Rules, Sim.GetEvents(), Game.Innings().bFreeHit);
	bOverFinished = Game.Match.Current().ApplyDelivery(Game.Rules, Game.LastResult) && !Game.Innings().IsOver();
}

void ABoxCricketGameMode::AfterDeadBall()
{
	ABoxCricketGameState& Game = State();
	if (!Game.Innings().IsOver())
	{
		SetUpBall();
	}
	else if (!Game.Match.bSecondInnings)
	{
		Game.Match.StartSecondInnings(Game.Rules);
		StartInnings();
		EnterPhase(EMatchPhase::InningsBreak);
	}
	else if (Game.Match.Outcome() == EMatchOutcome::Tied)
	{
		StartEliminator();
	}
	else
	{
		FinishMatch();
	}
}

void ABoxCricketGameMode::StartEliminator()
{
	ABoxCricketGameState& Game = State();
	UE_LOG(LogGullCricket, Display, TEXT("Scores level, so there is an eliminator"));
	++Game.Eliminator;
	Game.Rules = Game.Eliminator == 1 ? Game.Rules.ForEliminator() : Game.Rules;
	// The side that batted second goes first.
	Game.bPlayerBatsFirst = !Game.bPlayerBatsFirst;
	Game.Match.Start(Game.Rules);
	StartInnings();
	EnterPhase(EMatchPhase::InningsBreak);
}

void ABoxCricketGameMode::FinishMatch()
{
	const ABoxCricketGameState& Game = State();
	UE_LOG(LogGullCricket, Display, TEXT("Match over: player %d/%d, computer %d/%d, %s"),
		Game.PlayerInnings().Runs, Game.PlayerInnings().Wickets, Game.ComputerInnings().Runs, Game.ComputerInnings().Wickets,
		*UEnum::GetDisplayValueAsText(Game.Match.Outcome()).ToString());
	Arena->ResetStumps();
	Arena->HidePitchMarker();
	Bowler->StandAtMark();
	Partner->PlaceAt(PartnerHome());
	if (Batter)
	{
		Batter->ResetStance();
	}
	Sim = FDeliverySim();
	const bool bPlayerWon = (Game.Match.Outcome() == EMatchOutcome::FirstSideWins) == Game.bPlayerBatsFirst;
	Sounds->Cheer(bPlayerWon ? 7.f : 3.f, bPlayerWon ? 0.8f : 0.35f);
	EnterPhase(EMatchPhase::Finished);
}

void ABoxCricketGameMode::SkipComputerInnings()
{
	ABoxCricketGameState& Game = State();
	// A ball that is already scored must not be scored again.
	if (Game.Phase == EMatchPhase::BallLive)
	{
		FComputerBatter::PlayOut(Sim, Computer, Batting.SwingLead);
		ScoreBall();
	}
	while (!Game.Innings().IsOver())
	{
		if (bOverFinished)
		{
			Game.Match.Current().StartNextOver(Game.Rules);
		}
		Plan = FDeliveryPlanner::Plan(Bowling, Random);
		FaceBall();
		BeginSim();
		FComputerBatter::PlayOut(Sim, Computer, Batting.SwingLead);
		ScoreBall();
	}
	UE_LOG(LogGullCricket, Display, TEXT("Skipped to the end of the computer's innings: %d/%d after %s overs"),
		Game.Innings().Runs, Game.Innings().Wickets, *Game.Innings().OversText(Game.Rules));
	AfterDeadBall();
}

// ---------------------------------------------------------------- what you see and hear

void ABoxCricketGameMode::ShowNewEvents()
{
	const TArray<FDeliveryEvent>& Events = Sim.GetEvents();
	for (; EventsShown < Events.Num(); ++EventsShown)
	{
		const FDeliveryEvent& Event = Events[EventsShown];
		switch (Event.Type)
		{
		case EDeliveryEventType::HitBat:
		{
			Sounds->Bat(Sim.GetQuality() != ETimingQuality::Edge);
			const FVector Going = Sim.GetBall().Velocity;
			const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Going.Y, Going.X));
			// The bat face shows where a well-timed ball went. An edge keeps the shot the player chose, and the ball flies off it.
			if (Batter && Sim.GetQuality() != ETimingQuality::Edge)
			{
				Batter->FollowBall(Angle);
			}
			// A ball struck in the middle stops time for a moment, as in fighting and sports games, so the contact is felt.
			if (Sim.GetQuality() == ETimingQuality::Perfect)
			{
				HitPause = 0.07f;
				UGameplayStatics::SetGlobalTimeDilation(this, 0.05f);
			}
			break;
		}
		case EDeliveryEventType::HitNet:
			Arena->FlashNet(Event.Net, Sim.GetBall().Position.Y);
			Sounds->Net();
			break;
		case EDeliveryEventType::StumpsBroken:
		case EDeliveryEventType::Stumped:
			Arena->BreakStumps();
			Sounds->Stumps();
			break;
		case EDeliveryEventType::RunOut:
			Arena->BreakStumps(!Event.bAtBattersEnd);
			Sounds->Stumps();
			break;
		case EDeliveryEventType::Bounced:
			Arena->HidePitchMarker();
			Sounds->Bounce(Sim.GetBall().Velocity.Size());
			break;
		case EDeliveryEventType::Caught:
		case EDeliveryEventType::Fielded:
			Sounds->Hands();
			break;
		default:
			break;
		}
	}
	if (LastHolder != INDEX_NONE && Sim.GetHolder() == INDEX_NONE)
	{
		Sounds->Throw();
	}
	LastHolder = Sim.GetHolder();
}

void ABoxCricketGameMode::ShowFielders()
{
	const bool bBallInPlay = State().Phase == EMatchPhase::BallLive || State().Phase == EMatchPhase::BallDead;
	const TArray<FFielder>& Team = Sim.GetTeam().GetFielders();
	const FVector Watching = bBallInPlay ? Sim.GetDisplayPosition() : FDeliveryPlanner::ReleasePoint();
	const int32 Holder = bBallInPlay ? Sim.GetHolder() : INDEX_NONE;
	const bool bAlert = State().Phase == EMatchPhase::RunUp || State().Phase == EMatchPhase::BallLive;
	Batter->SetTimeToBall(State().Phase == EMatchPhase::BallLive ? FMath::Max(0.f, Sim.TimeToBat()) : 10.f, Sim.GetPlaceAtBat().Y);

	for (int32 Index = 0; Index < Fielders.Num(); ++Index)
	{
		const bool bPlaying = bBallInPlay && Team.IsValidIndex(Index);
		if (AFielderCharacter* Fielder = Fielders[Index])
		{
			Fielder->GoTo(bPlaying ? Team[Index].Position : FFieldingTeam::HomeOf(static_cast<EFieldRole>(Index)), Watching);
			Fielder->SetAlert(bAlert);
			Fielder->SetHolding(Holder == Index);
		}
		else if (bPlaying && !Team[Index].Position.Equals(FFieldingTeam::HomeOf(EFieldRole::Bowler), 1.f))
		{
			Bowler->FieldAt(Team[Index].Position, Watching);
		}
	}

	if (bBallInPlay)
	{
		const AFielderCharacter* Hands = Fielders.IsValidIndex(Holder) ? Fielders[Holder].Get() : nullptr;
		if (Holder == INDEX_NONE)
		{
			Ball->MoveTo(Sim.GetDisplayPosition());
		}
		else
		{
			Ball->StayInHandOf(Hands ? Hands->GetBody() : Bowler->GetBody());
		}
	}
}

void ABoxCricketGameMode::ShowRunners()
{
	const FRunningPair& Pair = Sim.GetRunners();
	const bool bBallInPlay = (State().Phase == EMatchPhase::BallLive || State().Phase == EMatchPhase::BallDead) && Pair.IsActive();

	// The scoreboard has already moved on by the time the ball is dead, so ask the ball itself who was there.
	Partner->SetActorHiddenInGame(State().Phase == EMatchPhase::BallDead ? !Pair.IsActive() : State().Innings().IsLastBatterAlone());
	const float PartnerX = bBallInPlay ? Pair.GetRunner(1).X : FRunningPair::CreaseAt(EPitchEnd::Bowler);
	Partner->GoTo(FVector(PartnerX, PartnerY, 0.f), bBallInPlay ? Sim.GetDisplayPosition() : FVector::ZeroVector);

	if (Batter && bBallInPlay && (Pair.IsRunning() || Sim.GetRunsCompleted() > 0))
	{
		Batter->RunTo(Pair.GetRunner(0).X, Pair.IsRunning() && !Sim.IsDead());
	}
}

void ABoxCricketGameMode::PlaySwing(const FVector2D& Aim, bool bLofted)
{
	if (!Sim.Swing(Aim, bLofted))
	{
		return;
	}
	if (Batter)
	{
		Batter->PlaySwing(Aim, bLofted, Batting.SwingLead);
	}
	State().bSwung = true;
	State().TimingError = Sim.GetTimingError();
}

// ---------------------------------------------------------------- controls

void ABoxCricketGameMode::HandleCommand(EGullCommand Command)
{
	if (State().Menu != EGullMenu::None)
	{
		const int32 Count = FMath::Max(1, State().MenuItems.Num());
		switch (Command)
		{
		case EGullCommand::Up:
		case EGullCommand::Down:
			State().MenuChoice = (State().MenuChoice + (Command == EGullCommand::Up ? Count - 1 : 1)) % Count;
			State().OnMatchChanged.Broadcast();
			break;
		case EGullCommand::Left:
			ChooseMenuItem(-1);
			break;
		case EGullCommand::Right:
			ChooseMenuItem(1);
			break;
		case EGullCommand::Hit:
		case EGullCommand::Accept:
			ChooseMenuItem(0);
			break;
		case EGullCommand::Pause:
			// Escape goes back one step. On the main menu there is nowhere to go back to.
			if (State().Menu == EGullMenu::Pause)
			{
				CloseMenu();
			}
			else if (State().Menu == EGullMenu::HouseRules)
			{
				OpenMenu(EGullMenu::Main);
			}
			break;
		default:
			return;
		}
		Sounds->Click();
		return;
	}

	if (Command == EGullCommand::Pause)
	{
		OpenMenu(EGullMenu::Pause);
		return;
	}
	if (Command == EGullCommand::NewMatch)
	{
		StartToss();
		return;
	}

	switch (State().Phase)
	{
	case EMatchPhase::Toss:
		if (Command == EGullCommand::One || Command == EGullCommand::Two)
		{
			CallToss(Command == EGullCommand::One);
		}
		break;

	case EMatchPhase::ChooseInnings:
		if (Command == EGullCommand::One || Command == EGullCommand::Two)
		{
			StartMatch(Command == EGullCommand::One);
		}
		break;

	case EMatchPhase::TossLost:
		if (Command == EGullCommand::Accept)
		{
			StartMatch(State().bPlayerBatsFirst);
		}
		break;

	case EMatchPhase::InningsBreak:
		if (Command == EGullCommand::Accept)
		{
			SetUpBall();
		}
		break;

	case EMatchPhase::Finished:
		if (Command == EGullCommand::Accept)
		{
			ShowMainMenu();
		}
		break;

	default:
		HandlePlayCommand(Command);
		break;
	}
}

void ABoxCricketGameMode::HandlePlayCommand(EGullCommand Command)
{
	const EMatchPhase Phase = State().Phase;
	const bool bHit = Command == EGullCommand::Hit || Command == EGullCommand::HitLofted;

	if (State().IsPlayerBatting())
	{
		if (Phase != EMatchPhase::BallLive)
		{
			return;
		}
		if (Command == EGullCommand::SendBack)
		{
			Sim.SendBack();
		}
		else if (bHit && Sim.CanRun())
		{
			// The same button hits the ball, then calls the runs. A double tap on it is not a call.
			if (Sim.SecondsSinceHit() >= RunCallDelay)
			{
				Sim.CallRun();
			}
		}
		else if (bHit && Batter)
		{
			PlaySwing(Batter->ReadAim(), Command == EGullCommand::HitLofted);
		}
		return;
	}

	if (Command == EGullCommand::Accept)
	{
		SkipComputerInnings();
	}
	else if (Phase == EMatchPhase::DeliverySetup && Command >= EGullCommand::One && Command <= EGullCommand::Four)
	{
		State().Style = static_cast<EDeliveryStyle>(static_cast<int32>(Command) - static_cast<int32>(EGullCommand::One));
		Sounds->Click();
		State().OnMatchChanged.Broadcast();
	}
	else if (Phase == EMatchPhase::DeliverySetup && bHit && PhaseTime > 0.3f)
	{
		Bowler->StartRunUp(RunUpSeconds);
		EnterPhase(EMatchPhase::RunUp);
	}
	else if (Phase == EMatchPhase::RunUp && bHit && !State().bReleased && PhaseTime > 0.3f)
	{
		LetGo(PhaseTime - (RunUpSeconds - ReleaseLead));
	}
}

void ABoxCricketGameMode::TickAutoBat()
{
	const int32 Mode = CVarAutoBat.GetValueOnGameThread();
	if (Mode <= 0)
	{
		return;
	}
	const bool bBatting = State().IsPlayerBatting();
	switch (State().Phase)
	{
	case EMatchPhase::MainMenu:
		StartToss();
		break;
	case EMatchPhase::Toss:
	case EMatchPhase::ChooseInnings:
		if (PhaseTime > 1.f)
		{
			HandleCommand(Random.FRand() < 0.5f ? EGullCommand::One : EGullCommand::Two);
		}
		break;
	case EMatchPhase::DeliverySetup:
		if (!bBatting && PhaseTime > 0.8f)
		{
			Spot = FVector2D(Random.FRandRange(180.f, 520.f), Random.FRandRange(-20.f, 35.f));
			State().Style = static_cast<EDeliveryStyle>(Random.RandRange(0, 3));
			HandleCommand(EGullCommand::Hit);
		}
		break;
	case EMatchPhase::RunUp:
		if (!bBatting && PhaseTime >= RunUpSeconds - ReleaseLead + AutoBatError)
		{
			HandleCommand(EGullCommand::Hit);
		}
		break;
	case EMatchPhase::BallLive:
		if (bBatting && !Sim.HasSwung() && Sim.TimeToBat() <= Batting.SwingLead - AutoBatError)
		{
			PlaySwing(FVector2D(Random.FRandRange(-1.f, 1.f), 1.f), Random.FRand() < 0.4f);
		}
		else if (bBatting && Computer.WantsToRun(Sim))
		{
			Sim.CallRun();
		}
		break;
	case EMatchPhase::Finished:
		if (Mode > 1 && PhaseTime > 3.f)
		{
			StartToss();
		}
		break;
	default:
		break;
	}
}
