#pragma once

#include "CoreMinimal.h"
#include "Flight/ComputerBatter.h"
#include "Flight/DeliverySim.h"
#include "Game/BoxCricketGameState.h"
#include "GameFramework/GameModeBase.h"
#include "BoxCricketGameMode.generated.h"

class ABatterPawn;
class ABowlerCharacter;
class ABoxArena;
class ACricketBall;
class AFielderCharacter;
class UHouseRulesAsset;
class UScoreboardWidget;

/** Runs the match: who bats, each ball, the score, the break and the result. */
UCLASS()
class GULLCRICKET_API ABoxCricketGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABoxCricketGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	/** Uses the default rules when this is empty or missing. */
	UPROPERTY(EditAnywhere, Category = "Match")
	TSoftObjectPtr<UHouseRulesAsset> HouseRules;

	UPROPERTY(EditAnywhere, Category = "Tuning")
	FBattingTuning Batting;

	UPROPERTY(EditAnywhere, Category = "Tuning")
	FBowlingTuning Bowling;

	UPROPERTY(EditAnywhere, Category = "Tuning")
	FFieldingTuning Fielding;

	UPROPERTY(EditAnywhere, Category = "Tuning")
	FComputerBattingTuning ComputerBatting;

	UPROPERTY(EditAnywhere, Category = "Tuning")
	FRunningTuning Running;

	UPROPERTY(EditAnywhere, Category = "Pace")
	float SetupSeconds = 1.2f;

	/** The computer's innings moves along faster, because the player is only watching. */
	UPROPERTY(EditAnywhere, Category = "Pace")
	float WatchingSetupSeconds = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Pace")
	float RunUpSeconds = 1.6f;

	UPROPERTY(EditAnywhere, Category = "Pace")
	float DeadBallSeconds = 1.8f;

private:
	/** The playtester watches everything and changes nothing. */
	friend class AGullPlaytester;

	void EnterPhase(EMatchPhase Phase);
	void LoadRules();
	void OfferChoice();
	void StartMatch(bool bPlayerBatsFirst);
	void StartInnings();
	void SetUpBall();
	void ReleaseBall();
	void TickLiveBall(float DeltaSeconds);
	void AfterDeadBall();

	/** Scores the ball in Sim. */
	void ScoreBall();

	/** Plays the rest of the computer's innings at once. */
	void SkipComputerInnings();

	void PlanBall();
	void BeginSim();
	void ShowNewEvents();
	void ShowFielders();
	void ShowRunners();

	void HandleSwing(const FVector2D& Aim, bool bLofted);
	void PlaySwing(const FVector2D& Aim, bool bLofted);
	void HandleChoice(bool bBatFirst);
	void HandleSkip();
	void HandleSendBack();

	void TickAutoBat();
	/** Presses the key on one frame and lets go on the next. */
	void TapTestKey(const FKey& Key);
	void PressTestKeys();
	void ReleaseTestKeys();

	ABoxCricketGameState& State() const;

	UPROPERTY(Transient)
	TObjectPtr<ABoxArena> Arena;

	UPROPERTY(Transient)
	TObjectPtr<ACricketBall> Ball;

	UPROPERTY(Transient)
	TObjectPtr<ABowlerCharacter> Bowler;

	/** In the same order as FFieldingTeam. The bowler's place is empty, because they have their own actor. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AFielderCharacter>> Fielders;

	UPROPERTY(Transient)
	TObjectPtr<ABatterPawn> Batter;

	/** The batter at the bowler's end. */
	UPROPERTY(Transient)
	TObjectPtr<AFielderCharacter> Partner;

	UPROPERTY(Transient)
	TObjectPtr<UScoreboardWidget> Scoreboard;

	FDeliverySim Sim;
	FDeliveryPlan Plan;
	FComputerBatter Computer;
	FRandomStream Random;
	float PhaseTime = 0.f;
	int32 EventsShown = 0;
	/** The over is finished, but stays on the scoreboard until the next ball is set up. */
	bool bOverFinished = false;
	/** Chosen once per ball by the gull.AutoBat testing command. */
	float AutoBatError = 0.f;
	bool bTestKeysDown = false;
	bool bTapDown = false;
};
