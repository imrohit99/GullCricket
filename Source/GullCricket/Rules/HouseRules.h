#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HouseRules.generated.h"

/** Every rule a box cricket venue might change. Defaults match docs/BASELINE.md. */
USTRUCT(BlueprintType)
struct GULLCRICKET_API FHouseRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Format", meta = (ClampMin = 2, ClampMax = 11))
	int32 PlayersPerSide = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Format", meta = (ClampMin = 1))
	int32 OversPerInnings = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Format", meta = (ClampMin = 1))
	int32 BallsPerOver = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Format", meta = (ClampMin = 1))
	int32 MaxOversPerBowler = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nets")
	int32 SideNetRuns = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nets")
	int32 KeeperNetRuns = 1;

	/** Net behind the bowler, after the ball has bounced or touched another net. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nets")
	int32 StraightNetBouncedRuns = 4;

	/** Net behind the bowler, on the full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nets")
	int32 StraightNetFullRuns = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extras")
	int32 WideRuns = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extras")
	int32 NoBallRuns = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Extras")
	bool bFreeHitAfterNoBall = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dismissals")
	bool bLastBatterStands = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dismissals")
	bool bRoofIsOut = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dismissals")
	bool bNetCatchIsOut = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dismissals")
	bool bOneBounceCatchIsOut = false;

	/** The rules for one over a side after a tie. Two wickets end it. */
	FHouseRules ForEliminator() const
	{
		FHouseRules Rules = *this;
		Rules.OversPerInnings = 1;
		Rules.PlayersPerSide = 3;
		Rules.bLastBatterStands = false;
		return Rules;
	}

	/** Corrects combinations that could not be played, such as more overs than the bowlers are allowed to bowl. */
	void MakePlayable()
	{
		PlayersPerSide = FMath::Clamp(PlayersPerSide, 2, 11);
		OversPerInnings = FMath::Max(OversPerInnings, 1);
		BallsPerOver = FMath::Max(BallsPerOver, 1);
		MaxOversPerBowler = FMath::Max(MaxOversPerBowler, FMath::DivideAndRoundUp(OversPerInnings, PlayersPerSide));
	}

	/** Wickets that end an innings. */
	int32 WicketsToEndInnings() const { return bLastBatterStands ? PlayersPerSide : PlayersPerSide - 1; }
};

/** A set of house rules that can be edited without touching code. */
UCLASS(BlueprintType)
class GULLCRICKET_API UHouseRulesAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules", meta = (ShowOnlyInnerProperties))
	FHouseRules Rules;
};
