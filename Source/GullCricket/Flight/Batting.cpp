#include "Flight/Batting.h"

ETimingQuality FBattingModel::Judge(const FBattingTuning& Tuning, float TimingError, const FVector& BallPosition)
{
	if (FMath::Abs(BallPosition.Y) > Tuning.ReachSide || BallPosition.Z > Tuning.ReachHeight)
	{
		return ETimingQuality::Miss;
	}

	const float Error = FMath::Abs(TimingError);
	if (Error <= Tuning.PerfectWindow)
	{
		return ETimingQuality::Perfect;
	}
	if (Error <= Tuning.GoodWindow)
	{
		return ETimingQuality::Good;
	}
	return Error <= Tuning.EdgeWindow ? ETimingQuality::Edge : ETimingQuality::Miss;
}

float FBattingModel::AimToAngle(const FVector2D& Aim)
{
	return Aim.IsNearlyZero(0.1) ? 0.f : FMath::RadiansToDegrees(FMath::Atan2(Aim.X, Aim.Y));
}

FVector FBattingModel::Strike(const FBattingTuning& Tuning, const FSwing& Swing, ETimingQuality Quality, FRandomStream& Random)
{
	float Yaw = AimToAngle(Swing.Aim);
	float Pitch = 0.f;
	float Speed = 0.f;

	if (Quality == ETimingQuality::Edge)
	{
		// A thin edge flies behind or square, on the side the swing was late or early for.
		const float Side = Swing.TimingError > 0.f ? 1.f : -1.f;
		Yaw = Side * Random.FRandRange(70.f, 165.f);
		Pitch = Random.FRandRange(-5.f, 35.f);
		Speed = Tuning.EdgeSpeed * Random.FRandRange(0.8f, 1.2f);
	}
	else
	{
		const bool bPerfect = Quality == ETimingQuality::Perfect;
		Speed = bPerfect ? Tuning.PerfectSpeed : Tuning.GoodSpeed;

		// Early swings drag the ball to the leg side, and late ones slice it to the off side.
		Yaw += Swing.TimingError / Tuning.GoodWindow * Tuning.MistimedTurn;

		const float Scatter = bPerfect ? 1.5f : 7.f;
		Pitch = Swing.bLofted
			? Tuning.LoftAngle + Random.FRandRange(-Scatter, Scatter)
			: Random.FRandRange(-4.f, 1.f);
	}

	return FRotator(Pitch, Yaw, 0.f).Vector() * Speed;
}
