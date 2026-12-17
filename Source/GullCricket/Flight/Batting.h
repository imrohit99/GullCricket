#pragma once

#include "CoreMinimal.h"
#include "Flight/BallFlight.h"
#include "Batting.generated.h"

UENUM(BlueprintType)
enum class ETimingQuality : uint8
{
	Miss,
	Edge,
	Good,
	Perfect
};

/** Batting numbers to tune by playing. Times are in seconds, speeds in cm/s and angles in degrees. */
USTRUCT(BlueprintType)
struct GULLCRICKET_API FBattingTuning
{
	GENERATED_BODY()

	/** How long the bat takes to come down after the button is pressed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing")
	float SwingLead = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing")
	float PerfectWindow = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing")
	float GoodWindow = 0.09f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing")
	float EdgeWindow = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reach")
	float ReachSide = 95.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reach")
	float ReachHeight = 190.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power")
	float PerfectSpeed = 2800.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power")
	float GoodSpeed = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power")
	float EdgeSpeed = 1100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power")
	float LoftAngle = 15.f;

	/** How far a swing at the edge of the good window pulls the ball off line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power")
	float MistimedTurn = 25.f;
};

struct GULLCRICKET_API FSwing
{
	/** X is right (off side) and Y is straight down the ground. */
	FVector2D Aim = FVector2D(0.f, 1.f);
	bool bLofted = false;
	/** Bat arrival minus ball arrival. Negative is early. */
	float TimingError = 0.f;
};

/** Decides how well the bat met the ball, and where the ball goes. */
class GULLCRICKET_API FBattingModel
{
public:
	static ETimingQuality Judge(const FBattingTuning& Tuning, float TimingError, const FVector& BallPosition);

	/** Degrees off straight. Positive is the off side. */
	static float AimToAngle(const FVector2D& Aim);

	/** Velocity off the bat. Call only when Judge did not return Miss. */
	static FVector Strike(const FBattingTuning& Tuning, const FSwing& Swing, ETimingQuality Quality, FRandomStream& Random);
};
