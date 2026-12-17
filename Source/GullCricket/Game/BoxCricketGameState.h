#pragma once

#include "CoreMinimal.h"
#include "Flight/Batting.h"
#include "GameFramework/GameStateBase.h"
#include "Rules/MatchState.h"
#include "BoxCricketGameState.generated.h"

UENUM(BlueprintType)
enum class EMatchPhase : uint8
{
	/** Waiting for the player to choose who bats first. */
	ChooseInnings,
	DeliverySetup,
	RunUp,
	BallLive,
	BallDead,
	InningsBreak,
	Finished
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMatchChanged);

/** Everything the screen needs to show. Only the game mode changes it. */
UCLASS()
class GULLCRICKET_API ABoxCricketGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	FHouseRules Rules;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	FMatchState Match;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	EMatchPhase Phase = EMatchPhase::ChooseInnings;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bPlayerBatsFirst = false;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	FDeliveryResult LastResult;

	/** True once the current ball has been played at. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bSwung = false;

	/** True when a fielder put down a catch on the last ball. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bDropped = false;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	ETimingQuality Timing = ETimingQuality::Miss;

	/** Seconds. Negative is early. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	float TimingError = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	float BallSpeedKph = 0.f;

	UPROPERTY(BlueprintAssignable, Category = "Match")
	FOnMatchChanged OnMatchChanged;

	const FInningsState& Innings() const { return Match.Current(); }
	bool IsPlayerBatting() const { return Match.bSecondInnings != bPlayerBatsFirst; }
	const FInningsState& PlayerInnings() const { return bPlayerBatsFirst ? Match.First : Match.Second; }
	const FInningsState& ComputerInnings() const { return bPlayerBatsFirst ? Match.Second : Match.First; }
};
