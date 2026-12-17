#include "Game/BoxCricketGameMode.h"
#include "Blueprint/UserWidget.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BatterPawn.h"
#include "Game/BowlerCharacter.h"
#include "Game/BoxArena.h"
#include "Game/CricketBall.h"
#include "Game/FielderCharacter.h"
#include "Game/GullPlaytester.h"
#include "Game/ScoreboardWidget.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Rules/BoxCricketRules.h"

DEFINE_LOG_CATEGORY_STATIC(LogGullCricket, Log, All);

static TAutoConsoleVariable<int32> CVarAutoBat(
	TEXT("gull.AutoBat"), 0,
	TEXT("For testing. 1 bats for the player, with timing that varies. 2 also starts new matches. 3 is the same as 2 but presses the real keys."));

static TAutoConsoleVariable<int32> CVarOvers(
	TEXT("gull.Overs"), 0,
	TEXT("Overs an innings in the next match. 0 uses the house rules."));

namespace
{
	const FLinearColor PlayerShirt(0.04f, 0.2f, 0.75f);
	const FLinearColor ComputerShirt(0.75f, 0.06f, 0.05f);
	constexpr float BreakSeconds = 8.f;
	constexpr float RunCallDelay = 0.2f;
	/** The partner runs on the off side of the pitch, clear of the bowler and the other batter. */
	constexpr float PartnerY = 125.f;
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

	UWorld* World = GetWorld();
	// After a hitch, slow everything down together, so the ball does not skip past the bat or leave the bowler behind.
	World->GetWorldSettings()->MaxUndilatedFrameTime = 1.f / 20.f;
	const TActorIterator<ABoxArena> Placed(World);
	Arena = Placed ? *Placed : World->SpawnActor<ABoxArena>();
	Ball = World->SpawnActor<ACricketBall>();
	Bowler = World->SpawnActor<ABowlerCharacter>();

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

	Partner = World->SpawnActor<AFielderCharacter>();
	Partner->GiveBat();
	Partner->PlaceAt(FVector(FRunningPair::CreaseAt(EPitchEnd::Bowler), PartnerY, 0.f));

	APlayerController* Player = World->GetFirstPlayerController();
	Batter = Player ? Cast<ABatterPawn>(Player->GetPawn()) : nullptr;
	if (Batter)
	{
		// The batter and camera are laid out from the stumps, wherever the player start was placed.
		Batter->SetActorTransform(FTransform::Identity);
		Player->SetControlRotation(FRotator::ZeroRotator);
		Batter->OnSwing.BindUObject(this, &ABoxCricketGameMode::HandleSwing);
		Batter->OnChoice.BindUObject(this, &ABoxCricketGameMode::HandleChoice);
		Batter->OnSkip.BindUObject(this, &ABoxCricketGameMode::HandleSkip);
		Batter->OnSendBack.BindUObject(this, &ABoxCricketGameMode::HandleSendBack);
		Batter->OnRestart.BindUObject(this, &ABoxCricketGameMode::OfferChoice);
	}

	if (Player && Player->IsLocalController())
	{
		Scoreboard = CreateWidget<UScoreboardWidget>(Player);
		Scoreboard->AddToViewport();
	}

	Random.GenerateNewSeed();
	AGullPlaytester::StartIfAsked(*this);
	OfferChoice();
}

void ABoxCricketGameMode::EnterPhase(EMatchPhase Phase)
{
	PhaseTime = 0.f;
	State().Phase = Phase;
	State().OnMatchChanged.Broadcast();
}

void ABoxCricketGameMode::LoadRules()
{
	ABoxCricketGameState& Game = State();
	const UHouseRulesAsset* Asset = HouseRules.LoadSynchronous();
	Game.Rules = Asset ? Asset->Rules : FHouseRules();
	if (CVarOvers.GetValueOnGameThread() > 0)
	{
		Game.Rules.OversPerInnings = CVarOvers.GetValueOnGameThread();
	}
	Game.Rules.MakePlayable();
}

void ABoxCricketGameMode::OfferChoice()
{
	ReleaseTestKeys();
	LoadRules();
	ABoxCricketGameState& Game = State();
	Game.bPlayerBatsFirst = true;
	Game.Match.Start(Game.Rules);
	StartInnings();
	EnterPhase(EMatchPhase::ChooseInnings);
}

void ABoxCricketGameMode::StartMatch(bool bPlayerBatsFirst)
{
	LoadRules();
	State().Match.Start(State().Rules);
	State().bPlayerBatsFirst = bPlayerBatsFirst;
	StartInnings();
	SetUpBall();
}

void ABoxCricketGameMode::StartInnings()
{
	const bool bPlayerBatting = State().IsPlayerBatting();
	const FLinearColor& BattingShirt = bPlayerBatting ? PlayerShirt : ComputerShirt;
	const FLinearColor& FieldingShirt = bPlayerBatting ? ComputerShirt : PlayerShirt;
	bOverFinished = false;
	Sim = FDeliverySim();
	Arena->ResetStumps();
	Arena->HidePitchMarker();
	Bowler->SetShirt(FieldingShirt);
	Partner->SetShirt(BattingShirt);
	Bowler->StandAtMark();
	for (AFielderCharacter* Fielder : Fielders)
	{
		if (Fielder)
		{
			Fielder->SetShirt(FieldingShirt);
		}
	}
	if (Batter)
	{
		Batter->SetShirt(BattingShirt);
		Batter->ShowAim(bPlayerBatting);
		Batter->ResetStance();
	}
}

void ABoxCricketGameMode::PlanBall()
{
	if (bOverFinished)
	{
		State().Match.Current().StartNextOver(State().Rules);
		bOverFinished = false;
	}
	const FInningsState& Innings = State().Innings();
	Plan = FDeliveryPlanner::Plan(Bowling, Random);
	Computer.Face(ComputerBatting, Plan, FComputerBatter::PressureFor(Innings.RunsNeeded(), Innings.BallsLeft(State().Rules)), Random);
}

void ABoxCricketGameMode::BeginSim()
{
	// A batter left alone has nobody to run with.
	Sim.Begin(Plan, Batting, Random.RandRange(0, MAX_int32 - 1), &Fielding, State().Innings().IsLastBatterAlone() ? nullptr : &Running);
}

void ABoxCricketGameMode::SetUpBall()
{
	ReleaseTestKeys();
	PlanBall();
	AutoBatError = Random.FRandRange(-0.1f, 0.1f);
	EventsShown = 0;
	State().bSwung = false;
	State().BallSpeedKph = 0.f;
	State().bCanRun = false;
	State().RunsThisBall = 0;

	Arena->ResetStumps();
	Arena->ShowPitchMarker(Plan.PitchPoint);
	Bowler->StandAtMark();
	Partner->PlaceAt(FVector(FRunningPair::CreaseAt(EPitchEnd::Bowler), PartnerY, 0.f));
	if (Batter)
	{
		Batter->ResetStance();
	}
	EnterPhase(EMatchPhase::DeliverySetup);
}

void ABoxCricketGameMode::ReleaseBall()
{
	BeginSim();
	State().BallSpeedKph = Plan.Release.Velocity.Size() * 0.036f;
	const float Late = FMath::Max(0.f, PhaseTime - RunUpSeconds);
	EnterPhase(EMatchPhase::BallLive);
	// The frame rarely lands exactly on the release, so give the ball the time it missed.
	TickLiveBall(Late);
}

void ABoxCricketGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Ball)
	{
		return;
	}
	PhaseTime += DeltaSeconds;
	TickAutoBat();

	const EMatchPhase Phase = State().Phase;
	switch (Phase)
	{
	case EMatchPhase::ChooseInnings:
	case EMatchPhase::InningsBreak:
	case EMatchPhase::Finished:
		Ball->MoveTo(Bowler->GetHandLocation());
		if (Phase == EMatchPhase::InningsBreak && PhaseTime >= BreakSeconds)
		{
			SetUpBall();
		}
		break;

	case EMatchPhase::DeliverySetup:
		Ball->MoveTo(Bowler->GetHandLocation());
		if (PhaseTime >= (State().IsPlayerBatting() ? SetupSeconds : WatchingSetupSeconds))
		{
			Bowler->StartRunUp(RunUpSeconds);
			EnterPhase(EMatchPhase::RunUp);
		}
		break;

	case EMatchPhase::RunUp:
		Ball->MoveTo(Bowler->GetHandLocation());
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
	if (!State().IsPlayerBatting() && Computer.WantsToSwing(Sim, Batting.SwingLead))
	{
		PlaySwing(Computer.GetAim(), Computer.IsLofted());
	}
	if (!State().IsPlayerBatting() && Computer.WantsToRun(Sim))
	{
		Sim.CallRun();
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
		const FInningsState& Innings = State().Innings();
		UE_LOG(LogGullCricket, Display, TEXT("%s: %s%s%s, ran %d, timing %s %+.0f ms. Score %d/%d after %s overs"),
			State().IsPlayerBatting() ? TEXT("Player") : TEXT("Computer"), *State().LastResult.ToShortString(), State().bDropped ? TEXT(" (dropped)") : TEXT(""), State().bOverthrown ? TEXT(" (overthrow)") : TEXT(""), Sim.GetRunsCompleted(),
			*UEnum::GetDisplayValueAsText(State().Timing).ToString(), State().TimingError * 1000.f,
			Innings.Runs, Innings.Wickets, *Innings.OversText(State().Rules));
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
		return;
	}
	if (!Game.Match.bSecondInnings)
	{
		Game.Match.StartSecondInnings(Game.Rules);
		StartInnings();
		EnterPhase(EMatchPhase::InningsBreak);
		return;
	}
	UE_LOG(LogGullCricket, Display, TEXT("Match over: player %d/%d, computer %d/%d, %s"),
		Game.PlayerInnings().Runs, Game.PlayerInnings().Wickets, Game.ComputerInnings().Runs, Game.ComputerInnings().Wickets,
		*UEnum::GetDisplayValueAsText(Game.Match.Outcome()).ToString());
	Arena->ResetStumps();
	Arena->HidePitchMarker();
	Bowler->StandAtMark();
	Sim = FDeliverySim();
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
		PlanBall();
		BeginSim();
		FComputerBatter::PlayOut(Sim, Computer, Batting.SwingLead);
		ScoreBall();
	}
	UE_LOG(LogGullCricket, Display, TEXT("Skipped to the end of the computer's innings: %d/%d after %s overs"),
		Game.Innings().Runs, Game.Innings().Wickets, *Game.Innings().OversText(Game.Rules));
	AfterDeadBall();
}

void ABoxCricketGameMode::ShowNewEvents()
{
	const TArray<FDeliveryEvent>& Events = Sim.GetEvents();
	for (; EventsShown < Events.Num(); ++EventsShown)
	{
		const FDeliveryEvent& Event = Events[EventsShown];
		if (Event.Type == EDeliveryEventType::HitNet)
		{
			Arena->FlashNet(Event.Net, Sim.GetBall().Position.Y);
		}
		else if (Event.Type == EDeliveryEventType::StumpsBroken || Event.Type == EDeliveryEventType::Stumped)
		{
			Arena->BreakStumps();
		}
		else if (Event.Type == EDeliveryEventType::RunOut)
		{
			Arena->BreakStumps(!Event.bAtBattersEnd);
		}
		else if (Event.Type == EDeliveryEventType::Bounced)
		{
			Arena->HidePitchMarker();
		}
	}
}

void ABoxCricketGameMode::ShowFielders()
{
	const bool bBallInPlay = State().Phase == EMatchPhase::BallLive || State().Phase == EMatchPhase::BallDead;
	const TArray<FFielder>& Team = Sim.GetTeam().GetFielders();
	const FVector Watching = bBallInPlay ? Sim.GetDisplayPosition() : FDeliveryPlanner::ReleasePoint();

	for (int32 Index = 0; Index < Fielders.Num(); ++Index)
	{
		const bool bPlaying = bBallInPlay && Team.IsValidIndex(Index);
		if (AFielderCharacter* Fielder = Fielders[Index])
		{
			Fielder->GoTo(bPlaying ? Team[Index].Position : FFieldingTeam::HomeOf(static_cast<EFieldRole>(Index)), Watching);
		}
		else if (bPlaying && !Team[Index].Position.Equals(FFieldingTeam::HomeOf(EFieldRole::Bowler), 1.f))
		{
			Bowler->FieldAt(Team[Index].Position);
		}
	}

	if (bBallInPlay)
	{
		const int32 Holder = Sim.GetHolder();
		const AFielderCharacter* Hands = Fielders.IsValidIndex(Holder) ? Fielders[Holder].Get() : nullptr;
		const FVector BowlerHands = Bowler->GetActorLocation() + FVector(-40.f, 0.f, 110.f);
		Ball->MoveTo(Holder == INDEX_NONE ? Sim.GetDisplayPosition() : Hands ? Hands->GetHandLocation() : BowlerHands);
	}
}

void ABoxCricketGameMode::ShowRunners()
{
	const FInningsState& Innings = State().Innings();
	const FRunningPair& Pair = Sim.GetRunners();
	const bool bBallInPlay = (State().Phase == EMatchPhase::BallLive || State().Phase == EMatchPhase::BallDead) && Pair.IsActive();

	// The scoreboard has already moved on by the time the ball is dead, so ask the ball itself who was there.
	Partner->SetActorHiddenInGame(State().Phase == EMatchPhase::BallDead ? !Pair.IsActive() : Innings.IsLastBatterAlone());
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

void ABoxCricketGameMode::HandleSwing(const FVector2D& Aim, bool bLofted)
{
	if (State().Phase != EMatchPhase::BallLive || !State().IsPlayerBatting())
	{
		return;
	}
	// The same button hits the ball, then calls the runs.
	if (Sim.CanRun())
	{
		// A double tap on the hit button is not a call for a run.
		if (Sim.SecondsSinceHit() < RunCallDelay)
		{
			return;
		}
		Sim.CallRun();
		UE_LOG(LogGullCricket, Display, TEXT("Run called"));
	}
	else
	{
		PlaySwing(Aim, bLofted);
	}
}

void ABoxCricketGameMode::HandleChoice(bool bBatFirst)
{
	if (State().Phase == EMatchPhase::ChooseInnings)
	{
		StartMatch(bBatFirst);
	}
}

void ABoxCricketGameMode::HandleSendBack()
{
	if (State().Phase == EMatchPhase::BallLive && State().IsPlayerBatting())
	{
		Sim.SendBack();
	}
}

void ABoxCricketGameMode::HandleSkip()
{
	const EMatchPhase Phase = State().Phase;
	if (Phase == EMatchPhase::InningsBreak)
	{
		SetUpBall();
	}
	else if (!State().IsPlayerBatting() && Phase != EMatchPhase::ChooseInnings && Phase != EMatchPhase::Finished)
	{
		SkipComputerInnings();
	}
}

void ABoxCricketGameMode::TickAutoBat()
{
	const int32 Mode = CVarAutoBat.GetValueOnGameThread();
	if (Mode <= 0)
	{
		return;
	}
	switch (State().Phase)
	{
	case EMatchPhase::ChooseInnings:
		if (PhaseTime > 1.f)
		{
			if (Mode == 3)
			{
				TapTestKey(EKeys::Two);
			}
			else
			{
				HandleChoice(Random.FRand() < 0.5f);
			}
		}
		break;

	case EMatchPhase::BallDead:
		// Watch one over of the computer's innings, then skip the rest.
		if (Mode == 3 && !State().IsPlayerBatting() && State().Innings().LegalBalls >= State().Rules.BallsPerOver)
		{
			TapTestKey(EKeys::Enter);
		}
		break;

	case EMatchPhase::InningsBreak:
		if (Mode == 3 && PhaseTime > 2.f)
		{
			TapTestKey(EKeys::Enter);
		}
		break;

	case EMatchPhase::BallLive:
		if (State().IsPlayerBatting() && !Sim.HasSwung() && Sim.TimeToBat() <= Batting.SwingLead - AutoBatError)
		{
			if (Mode == 3)
			{
				PressTestKeys();
			}
			else
			{
				HandleSwing(FVector2D(Random.FRandRange(-1.f, 1.f), 1.f), Random.FRand() < 0.4f);
			}
		}
		else if (State().IsPlayerBatting() && Computer.WantsToRun(Sim))
		{
			if (Mode == 3)
			{
				ReleaseTestKeys();
				TapTestKey(EKeys::SpaceBar);
			}
			else
			{
				HandleSwing(FVector2D::ZeroVector, false);
			}
		}
		break;

	case EMatchPhase::Finished:
		if (Mode > 1 && PhaseTime > 3.f)
		{
			OfferChoice();
		}
		break;

	default:
		break;
	}
}

void ABoxCricketGameMode::TapTestKey(const FKey& Key)
{
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		bTapDown = !bTapDown;
		Player->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bTapDown ? IE_Pressed : IE_Released, bTapDown ? 1.f : 0.f));
	}
}

void ABoxCricketGameMode::PressTestKeys()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || bTestKeysDown)
	{
		return;
	}
	bTestKeysDown = true;
	for (const FKey& Key : { EKeys::D, EKeys::LeftShift, EKeys::SpaceBar })
	{
		Player->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
	}
}

void ABoxCricketGameMode::ReleaseTestKeys()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !bTestKeysDown)
	{
		return;
	}
	bTestKeysDown = false;
	for (const FKey& Key : { EKeys::D, EKeys::LeftShift, EKeys::SpaceBar })
	{
		Player->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
	}
}
