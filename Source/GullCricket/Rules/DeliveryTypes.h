#pragma once

#include "CoreMinimal.h"
#include "DeliveryTypes.generated.h"

UENUM(BlueprintType)
enum class ENetType : uint8
{
	None,
	Side,
	Straight,
	Keeper,
	Roof
};

/** Facts the world reports while a ball is live. They carry no scoring. */
UENUM(BlueprintType)
enum class EDeliveryEventType : uint8
{
	NoBallCalled,
	WideCalled,
	HitBat,
	Bounced,
	HitNet,
	StumpsBroken,
	Caught,
	/** A fielder has the ball in hand, and it is not a catch. The batters can still run. */
	Fielded,
	RunCompleted,
	RunOut,
	Stumped
};

USTRUCT(BlueprintType)
struct GULLCRICKET_API FDeliveryEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	EDeliveryEventType Type = EDeliveryEventType::Bounced;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	ENetType Net = ENetType::None;

	/** Seconds since release. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	float Time = 0.f;

	/** For a run out: whether the batter who faced the ball is the one out. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bStrikerOut = true;

	/** For a run out: whether the stumps at the batter's end were broken, and not the bowler's. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bAtBattersEnd = true;

	FDeliveryEvent() = default;
	FDeliveryEvent(EDeliveryEventType InType, float InTime = 0.f, ENetType InNet = ENetType::None)
		: Type(InType), Net(InNet), Time(InTime)
	{
	}

	static FDeliveryEvent NetHit(ENetType InNet, float InTime = 0.f)
	{
		return FDeliveryEvent(EDeliveryEventType::HitNet, InTime, InNet);
	}
};

UENUM(BlueprintType)
enum class EExtraType : uint8
{
	None,
	Wide,
	NoBall
};

UENUM(BlueprintType)
enum class EDismissal : uint8
{
	None,
	Bowled,
	Caught,
	RunOut,
	HitRoof,
	Stumped
};

/** What one ball was worth. */
USTRUCT(BlueprintType)
struct GULLCRICKET_API FDeliveryResult
{
	GENERATED_BODY()

	/** Runs credited to the batter. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	int32 BatRuns = 0;

	/** Penalty runs for a wide or no-ball. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	int32 PenaltyRuns = 0;

	/** Completed runs that did not come off the bat. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	int32 ByeRuns = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	EExtraType Extra = EExtraType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	EDismissal Dismissal = EDismissal::None;

	/** The net that gave the score, if any. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	ENetType ScoringNet = ENetType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bHitBat = false;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bNextBallIsFreeHit = false;

	/** Who was run out, and where. Only used for a run out. */
	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bStrikerOut = true;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery")
	bool bAtBattersEnd = true;

	/** True when the ball uses up one of the over's legal balls. */
	bool IsLegal() const { return Extra == EExtraType::None; }
	bool IsWicket() const { return Dismissal != EDismissal::None; }
	int32 TotalRuns() const { return BatRuns + PenaltyRuns + ByeRuns; }

	/** Penalty runs never change the strike. */
	int32 RunsThatMoveStrike() const { return BatRuns + ByeRuns; }

	/** Short form for the over summary, such as "4", "W", "1wd" or "nb+6". */
	FString ToShortString() const;
};
