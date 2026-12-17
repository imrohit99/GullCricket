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
class APartnerCharacter;
class UGullSounds;
class UHouseRulesAsset;
class UScoreboardWidget;
enum class EGullCommand : uint8;

/** Runs the game: the menus, the toss, each ball, the score, the break and the result. */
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

	UPROPERTY(EditAnywhere, Category = "Pace")
	float RunUpSeconds = 1.6f;

	UPROPERTY(EditAnywhere, Category = "Pace")
	float DeadBallSeconds = 1.8f;

	/** How fast the aiming spot moves when bowling, in cm/s. */
	UPROPERTY(EditAnywhere, Category = "Pace")
	float SpotSpeed = 320.f;

private:
	/** The playtester watches everything and changes nothing. */
	friend class AGullPlaytester;

	void EnterPhase(EMatchPhase Phase);

	// Menus
	void OpenMenu(EGullMenu Menu);
	void CloseMenu();
	void ListMenu();
	void ChooseMenuItem(int32 Step);
	void LoadSettings();
	void SaveSettings() const;

	// Before the match
	void ShowMainMenu();
	void StartToss();
	void CallToss(bool bHeads);
	void StartMatch(bool bPlayerBatsFirst);
	FHouseRules MatchRules() const;

	// The match
	void StartInnings();
	void SetUpBall();
	void ReleaseBall();
	void TickLiveBall(float DeltaSeconds);
	void AfterDeadBall();
	void StartEliminator();
	void FinishMatch();

	/** Scores the ball in Sim. */
	void ScoreBall();

	/** Plays the rest of the computer's innings at once. */
	void SkipComputerInnings();

	void FaceBall();
	void BeginSim();

	// Bowling by the player
	bool IsPlayerBowling() const;
	void TickBowlingAim(float DeltaSeconds);
	void LetGo(float Error);

	void ShowNewEvents();
	void ShowFielders();
	void ShowRunners();
	void ClearField();

	void HandleCommand(EGullCommand Command);
	void HandlePlayCommand(EGullCommand Command);
	void PlaySwing(const FVector2D& Aim, bool bLofted);

	void TickAutoBat();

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
	TObjectPtr<APartnerCharacter> Partner;

	UPROPERTY(Transient)
	TObjectPtr<UScoreboardWidget> Scoreboard;

	UPROPERTY(Transient)
	TObjectPtr<UGullSounds> Sounds;

	/** The rules picked in the menu. */
	FHouseRules Chosen;

	FDeliverySim Sim;
	FDeliveryPlan Plan;
	FComputerBatter Computer;
	FRandomStream Random;
	/** Where the player is aiming their bowling. X is the length and Y is the line. */
	FVector2D Spot = FVector2D(380.0, 8.0);
	float PhaseTime = 0.f;
	int32 EventsShown = 0;
	/** Real seconds left of the pause that marks a ball struck right in the middle. */
	float HitPause = 0.f;
	int32 LastHolder = INDEX_NONE;
	/** The over is finished, but stays on the scoreboard until the next ball is set up. */
	bool bOverFinished = false;
	/** The playtester is playing, so do not quit or change the saved settings. */
	bool bTesting = false;
	/** Chosen once per ball by the gull.AutoBat testing command. */
	float AutoBatError = 0.f;
};
