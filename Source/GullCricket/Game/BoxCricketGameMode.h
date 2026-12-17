#pragma once

#include "CoreMinimal.h"
#include "Flight/DeliverySim.h"
#include "Game/BoxCricketGameState.h"
#include "GameFramework/GameModeBase.h"
#include "BoxCricketGameMode.generated.h"

class ABatterPawn;
class ABowlerCharacter;
class ABoxArena;
class ACricketBall;
class UHouseRulesAsset;
class UScoreboardWidget;

/** Runs the match: sets up each ball, moves it, and scores it. */
UCLASS()
class GULLCRICKET_API ABoxCricketGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABoxCricketGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void StartMatch();

protected:
	/** Uses the default rules when this is empty or missing. */
	UPROPERTY(EditAnywhere, Category = "Match")
	TSoftObjectPtr<UHouseRulesAsset> HouseRules;

	/** Milestone 1 is a single over. 0 uses the number in the house rules. */
	UPROPERTY(EditAnywhere, Category = "Match", meta = (ClampMin = 0))
	int32 OversOverride = 1;

	UPROPERTY(EditAnywhere, Category = "Tuning")
	FBattingTuning Batting;

	UPROPERTY(EditAnywhere, Category = "Tuning")
	FBowlingTuning Bowling;

	UPROPERTY(EditAnywhere, Category = "Pace")
	float SetupSeconds = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Pace")
	float RunUpSeconds = 1.6f;

	UPROPERTY(EditAnywhere, Category = "Pace")
	float DeadBallSeconds = 1.8f;

private:
	void EnterPhase(EMatchPhase Phase);
	void SetUpBall();
	void ReleaseBall();
	void TickLiveBall(float DeltaSeconds);
	void ScoreBall();
	void HandleSwing(const FVector2D& Aim, bool bLofted);
	void HandleRestart();
	void ShowNewEvents();
	void PressTestKeys();
	void ReleaseTestKeys();

	ABoxCricketGameState& State() const;

	UPROPERTY(Transient)
	TObjectPtr<ABoxArena> Arena;

	UPROPERTY(Transient)
	TObjectPtr<ACricketBall> Ball;

	UPROPERTY(Transient)
	TObjectPtr<ABowlerCharacter> Bowler;

	UPROPERTY(Transient)
	TObjectPtr<ABatterPawn> Batter;

	UPROPERTY(Transient)
	TObjectPtr<UScoreboardWidget> Scoreboard;

	FDeliverySim Sim;
	FDeliveryPlan Plan;
	FRandomStream Random;
	float PhaseTime = 0.f;
	int32 EventsShown = 0;
	/** Chosen once per ball by the gull.AutoBat testing command. */
	float AutoBatError = 0.f;
	bool bTestKeysDown = false;
};
