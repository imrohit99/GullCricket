#pragma once

#include "CoreMinimal.h"
#include "Rules/DeliveryTypes.h"
#include "Rules/HouseRules.h"
#include "MatchState.generated.h"

USTRUCT(BlueprintType)
struct GULLCRICKET_API FBatterFigures
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Runs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Balls = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Fours = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Sixes = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	EDismissal HowOut = EDismissal::None;
};

USTRUCT(BlueprintType)
struct GULLCRICKET_API FBowlerFigures
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 LegalBalls = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Runs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Wickets = 0;
};

UENUM(BlueprintType)
enum class EInningsEnd : uint8
{
	InProgress,
	OversFinished,
	AllOut,
	TargetReached
};

/** One side's innings. Change it only through ApplyDelivery and StartNextOver. */
USTRUCT(BlueprintType)
struct GULLCRICKET_API FInningsState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Runs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Wickets = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Extras = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 LegalBalls = 0;

	/** Runs needed to win, or 0 when the side is setting a total. */
	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Target = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Striker = 0;

	/** INDEX_NONE when the last batter is alone. */
	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 NonStriker = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 NextBatter = 2;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 Bowler = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	bool bFreeHit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	EInningsEnd End = EInningsEnd::InProgress;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	TArray<FBatterFigures> Batters;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	TArray<FBowlerFigures> Bowlers;

	/** Every ball of the current over, including wides and no-balls. */
	UPROPERTY(BlueprintReadOnly, Category = "Score")
	TArray<FDeliveryResult> ThisOver;

	void Start(const FHouseRules& Rules, int32 InTarget = 0);

	/** Scores one ball. Returns true when it finished the over. */
	bool ApplyDelivery(const FHouseRules& Rules, const FDeliveryResult& Result);

	/** Changes ends and picks the next bowler who has overs left. */
	void StartNextOver(const FHouseRules& Rules);

	bool IsOver() const { return End != EInningsEnd::InProgress; }
	bool IsLastBatterAlone() const { return NonStriker == INDEX_NONE; }
	FString OversText(const FHouseRules& Rules) const;
	int32 BallsLeft(const FHouseRules& Rules) const { return Rules.OversPerInnings * Rules.BallsPerOver - LegalBalls; }
	/** Runs still needed to win, or 0 when the side is setting a total. */
	int32 RunsNeeded() const { return FMath::Max(0, Target - Runs); }
};

UENUM(BlueprintType)
enum class EMatchOutcome : uint8
{
	InProgress,
	FirstSideWins,
	SecondSideWins,
	Tied
};

/** Two innings and who won. */
USTRUCT(BlueprintType)
struct GULLCRICKET_API FMatchState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	FInningsState First;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	FInningsState Second;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	bool bSecondInnings = false;

	void Start(const FHouseRules& Rules);
	void StartSecondInnings(const FHouseRules& Rules);

	FInningsState& Current() { return bSecondInnings ? Second : First; }
	const FInningsState& Current() const { return bSecondInnings ? Second : First; }
	EMatchOutcome Outcome() const;
};
