#pragma once

#include "CoreMinimal.h"
#include "Flight/Batting.h"
#include "Flight/DeliveryPlanner.h"
#include "GameFramework/GameStateBase.h"
#include "Rules/MatchState.h"
#include "BoxCricketGameState.generated.h"

UENUM(BlueprintType)
enum class EMatchPhase : uint8
{
	MainMenu,
	/** The player calls heads or tails. */
	Toss,
	/** The player won the toss and picks who bats first. */
	ChooseInnings,
	/** The computer won the toss and has picked. */
	TossLost,
	DeliverySetup,
	RunUp,
	BallLive,
	BallDead,
	InningsBreak,
	Finished
};

UENUM(BlueprintType)
enum class EGullMenu : uint8
{
	None,
	Main,
	HouseRules,
	Pause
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

	/** The innings being played. During an eliminator, this is the eliminator. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	FMatchState Match;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	EMatchPhase Phase = EMatchPhase::MainMenu;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bPlayerBatsFirst = false;

	/** 0 in the match itself, then 1 for the first eliminator, and so on. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 Eliminator = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Toss")
	bool bCoinWasHeads = false;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	FDeliveryResult LastResult;

	/** True once the current ball has been played at. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bSwung = false;

	/** True when a fielder put down a catch on the last ball. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bDropped = false;

	/** True when a throw went past the stumps on the last ball. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bOverthrown = false;

	/** True once the batters can run on the current ball. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bCanRun = false;

	/** Runs completed so far on the current ball. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 RunsThisBall = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	ETimingQuality Timing = ETimingQuality::Miss;

	/** Seconds. Negative is early. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	float TimingError = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	float BallSpeedKph = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Bowling")
	EDeliveryStyle Style = EDeliveryStyle::Fast;

	UPROPERTY(BlueprintReadOnly, Category = "Bowling")
	EReleaseQuality ReleaseQuality = EReleaseQuality::Loose;

	/** True once the player has let go of this ball, well or badly. */
	UPROPERTY(BlueprintReadOnly, Category = "Bowling")
	bool bReleased = false;

	/** How full the release bar is. 1 is the right moment, and it runs a little past. Below 0 hides it. */
	UPROPERTY(BlueprintReadOnly, Category = "Bowling")
	float ReleaseBar = -1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Menu")
	EGullMenu Menu = EGullMenu::None;

	UPROPERTY(BlueprintReadOnly, Category = "Menu")
	TArray<FString> MenuItems;

	UPROPERTY(BlueprintReadOnly, Category = "Menu")
	int32 MenuChoice = 0;

	UPROPERTY(BlueprintAssignable, Category = "Match")
	FOnMatchChanged OnMatchChanged;

	const FInningsState& Innings() const { return Match.Current(); }
	bool IsPlayerBatting() const { return Match.bSecondInnings != bPlayerBatsFirst; }
	bool IsPlaying() const { return Phase >= EMatchPhase::DeliverySetup && Phase <= EMatchPhase::InningsBreak; }
	const FInningsState& PlayerInnings() const { return bPlayerBatsFirst ? Match.First : Match.Second; }
	const FInningsState& ComputerInnings() const { return bPlayerBatsFirst ? Match.Second : Match.First; }
};
