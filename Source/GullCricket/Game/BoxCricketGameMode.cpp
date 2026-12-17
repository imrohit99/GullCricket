#include "Game/BoxCricketGameMode.h"
#include "Blueprint/UserWidget.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BatterPawn.h"
#include "Game/BowlerCharacter.h"
#include "Game/BoxArena.h"
#include "Game/CricketBall.h"
#include "Game/ScoreboardWidget.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Rules/BoxCricketRules.h"

DEFINE_LOG_CATEGORY_STATIC(LogGullCricket, Log, All);

static TAutoConsoleVariable<int32> CVarAutoBat(
	TEXT("gull.AutoBat"), 0,
	TEXT("For testing. 1 bats by itself, with timing that varies. 2 also starts a new over when one ends. 3 is the same as 2 but presses the real keys."));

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
	const TActorIterator<ABoxArena> Placed(World);
	Arena = Placed ? *Placed : World->SpawnActor<ABoxArena>();
	Ball = World->SpawnActor<ACricketBall>();
	Bowler = World->SpawnActor<ABowlerCharacter>();

	APlayerController* Player = World->GetFirstPlayerController();
	Batter = Player ? Cast<ABatterPawn>(Player->GetPawn()) : nullptr;
	if (Batter)
	{
		// The batter and camera are laid out from the stumps, wherever the player start was placed.
		Batter->SetActorTransform(FTransform::Identity);
		Player->SetControlRotation(FRotator::ZeroRotator);
		Batter->OnSwing.BindUObject(this, &ABoxCricketGameMode::HandleSwing);
		Batter->OnRestart.BindUObject(this, &ABoxCricketGameMode::HandleRestart);
	}

	if (Player && Player->IsLocalController())
	{
		Scoreboard = CreateWidget<UScoreboardWidget>(Player);
		Scoreboard->AddToViewport();
	}

	Random.GenerateNewSeed();
	StartMatch();
}

void ABoxCricketGameMode::StartMatch()
{
	ABoxCricketGameState& Game = State();
	const UHouseRulesAsset* Asset = HouseRules.LoadSynchronous();
	Game.Rules = Asset ? Asset->Rules : FHouseRules();
	if (OversOverride > 0)
	{
		Game.Rules.OversPerInnings = OversOverride;
	}
	Game.Match.Start(Game.Rules);
	SetUpBall();
}

void ABoxCricketGameMode::EnterPhase(EMatchPhase Phase)
{
	PhaseTime = 0.f;
	State().Phase = Phase;
	State().OnMatchChanged.Broadcast();
}

void ABoxCricketGameMode::SetUpBall()
{
	ReleaseTestKeys();
	Plan = FDeliveryPlanner::Plan(Bowling, Random);
	AutoBatError = Random.FRandRange(-0.1f, 0.1f);
	EventsShown = 0;
	State().bSwung = false;
	State().BallSpeedKph = 0.f;

	Arena->ResetStumps();
	Arena->ShowPitchMarker(Plan.PitchPoint);
	Bowler->StandAtMark();
	if (Batter)
	{
		Batter->ResetStance();
	}
	EnterPhase(EMatchPhase::DeliverySetup);
}

void ABoxCricketGameMode::ReleaseBall()
{
	Sim.Begin(Plan, Batting, Random.RandRange(0, MAX_int32 - 1));
	State().BallSpeedKph = Plan.Release.Velocity.Size() * 0.036f;
	EnterPhase(EMatchPhase::BallLive);
}

void ABoxCricketGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Ball)
	{
		return;
	}
	// After a hitch, slow down for a moment instead of skipping the ball past the bat.
	DeltaSeconds = FMath::Min(DeltaSeconds, 1.f / 20.f);
	PhaseTime += DeltaSeconds;

	switch (State().Phase)
	{
	case EMatchPhase::DeliverySetup:
		Ball->MoveTo(Bowler->GetHandLocation());
		if (PhaseTime >= SetupSeconds)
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
		Ball->MoveTo(Sim.GetDisplayPosition());
		if (PhaseTime >= DeadBallSeconds)
		{
			if (State().Innings().IsOver())
			{
				EnterPhase(EMatchPhase::Finished);
			}
			else
			{
				SetUpBall();
			}
		}
		break;

	case EMatchPhase::Finished:
		Arena->HidePitchMarker();
		if (CVarAutoBat.GetValueOnGameThread() > 1 && PhaseTime > 3.f)
		{
			StartMatch();
		}
		break;
	}
}

void ABoxCricketGameMode::TickLiveBall(float DeltaSeconds)
{
	if (CVarAutoBat.GetValueOnGameThread() > 0 && !Sim.HasSwung() && Sim.TimeToBat() <= Batting.SwingLead - AutoBatError)
	{
		if (CVarAutoBat.GetValueOnGameThread() == 3)
		{
			PressTestKeys();
		}
		else
		{
			HandleSwing(FVector2D(Random.FRandRange(-1.f, 1.f), 1.f), Random.FRand() < 0.5f);
		}
	}

	Sim.Advance(DeltaSeconds);
	Ball->MoveTo(Sim.GetDisplayPosition());
	ShowNewEvents();
	if (Sim.IsDead())
	{
		ScoreBall();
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
		else if (Event.Type == EDeliveryEventType::StumpsBroken)
		{
			Arena->BreakStumps();
		}
		else if (Event.Type == EDeliveryEventType::Bounced)
		{
			Arena->HidePitchMarker();
		}
	}
}

void ABoxCricketGameMode::ScoreBall()
{
	ABoxCricketGameState& Game = State();
	Game.Timing = Sim.GetQuality();
	Game.LastResult = FBoxCricketRules::Resolve(Game.Rules, Sim.GetEvents(), Game.Innings().bFreeHit);

	FInningsState& Innings = Game.Match.Current();
	if (Innings.ApplyDelivery(Game.Rules, Game.LastResult) && !Innings.IsOver())
	{
		Innings.StartNextOver(Game.Rules);
	}
	UE_LOG(LogGullCricket, Display, TEXT("Ball: %s, timing %s %+.0f ms. Score %d/%d after %s overs"),
		*Game.LastResult.ToShortString(), *UEnum::GetDisplayValueAsText(Game.Timing).ToString(), Game.TimingError * 1000.f,
		Innings.Runs, Innings.Wickets, *Innings.OversText(Game.Rules));
	EnterPhase(EMatchPhase::BallDead);
}

void ABoxCricketGameMode::HandleSwing(const FVector2D& Aim, bool bLofted)
{
	if (State().Phase != EMatchPhase::BallLive || !Sim.Swing(Aim, bLofted))
	{
		return;
	}
	if (Batter)
	{
		Batter->PlaySwing(Aim, bLofted, Batting.SwingLead);
	}
	State().bSwung = true;
	State().TimingError = Sim.GetTimingError();
	UE_LOG(LogGullCricket, Display, TEXT("Swing: aim %.1f, %.1f, %s"), Aim.X, Aim.Y, bLofted ? TEXT("lofted") : TEXT("along the ground"));
}

void ABoxCricketGameMode::HandleRestart()
{
	StartMatch();
}
