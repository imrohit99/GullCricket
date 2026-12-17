#pragma once

#include "CoreMinimal.h"
#include "Flight/Batting.h"
#include "GameFramework/GameStateBase.h"
#include "Rules/MatchState.h"
#include "BoxCricketGameState.generated.h"

UENUM(BlueprintType)
enum class EMatchPhase : uint8
{
	DeliverySetup,
	RunUp,
	BallLive,
	BallDead,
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
	EMatchPhase Phase = EMatchPhase::DeliverySetup;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	FDeliveryResult LastResult;

	/** True once the current ball has been played at. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bSwung = false;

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
};
