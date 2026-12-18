#include "Game/CricketPoses.h"

namespace
{
	using FBatting = CricketPoses::FBatting;

	/** Smooth start and end between two keys. */
	float Ease(float From, float To, float At)
	{
		return FMath::SmoothStep(From, To, At);
	}

	FVector TurnAbout(const FVector& Point, float Degrees)
	{
		return Point.RotateAngleAxis(Degrees, FVector::UpVector);
	}

	/** Weight on both feet, with the legs held where they are put. */
	FCricketerPose Planted()
	{
		FCricketerPose Pose;
		Pose.Planted = 1.f;
		return Pose;
	}
}

FBatting FBatting::Blend(const FBatting& A, const FBatting& B, float Alpha)
{
	const float T = FMath::Clamp(Alpha, 0.f, 1.f);
	FBatting Out;
	Out.Body = FCricketerPose::Blend(A.Body, B.Body, T);
	Out.Hands = FMath::Lerp(A.Hands, B.Hands, T);
	Out.Blade = FMath::Lerp(A.Blade, B.Blade, T).GetSafeNormal();
	Out.Face = FMath::Lerp(A.Face, B.Face, T).GetSafeNormal();
	return Out;
}

FTransform FBatting::BatTransform() const
{
	// The bat is modelled hanging down, with its face along +X.
	return FTransform(FRotationMatrix::MakeFromZX(-Blade, Face).ToQuat(), Hands);
}

namespace
{
	/**
	 * One moment of a cover drive, fitted to eight drives filmed from four directions. docs/POSES.md says how.
	 */
	struct FDriveKey
	{
		/** Seconds from meeting the ball. */
		float At;
		FVector Hips;
		/** The hips tip forwards, and Lean bends the back on top of that. */
		float HipLean;
		float HipTurn;
		float Lean;
		float Twist;
		float Tilt;
		FVector FrontFoot;
		/** Above 0 lifts the heel, and below 0 lifts the toe. */
		float FrontHeel;
		/** How far the front knee turns towards the bowler. */
		float FrontTurn;
		FVector BackFoot;
		float BackHeel;
		float BackTurn;
		FVector Hands;
		FVector Blade;
		FVector Face;
		FVector FrontElbow;
		FVector BackElbow;
		FVector LookAt;
	};

	const FVector AtBowler(1500.f, 60.f, 170.f);
	const FVector AtPitch(170.f, 75.f, 10.f);
	const FVector AtBat(75.f, 85.f, 20.f);

	const FDriveKey Drive[] = {
		// Waiting: knees soft, hips back, hands by the back pocket, and the bat held up behind.
		{ -0.883f, FVector(-40.f, -19.f, -7.f), 20.f, 8.f, 12.f, 29.f, 1.f, FVector(-13.f, -15.f, 0.f), 0.f, 10.f, FVector(-62.f, 0.f, 0.f), 0.f, 0.f, FVector(-33.f, 10.f, 87.f), FVector(-0.72f, 0.41f, 0.56f), FVector(0.55f, 0.75f, -0.30f), FVector(17.f, -20.f, -30.f), FVector(-12.f, 37.f, 8.f), FVector(1500.f, 60.f, 260.f) },
		// The front toe comes up, as the bat rises.
		{ -0.550f, FVector(-33.f, -17.f, -8.f), 22.f, 8.f, 14.f, 35.f, -1.f, FVector(-4.f, -9.f, 3.f), -6.f, 14.f, FVector(-62.f, 6.f, 0.f), 0.f, 0.f, FVector(-24.f, 19.f, 88.f), FVector(-0.76f, 0.41f, 0.51f), FVector(0.40f, 0.88f, -0.20f), FVector(15.f, -17.f, -33.f), FVector(-18.f, 33.f, 13.f), FVector(1500.f, 60.f, 260.f) },
		// The stride, with the bat at its highest and the toe still up.
		{ -0.360f, FVector(-34.f, -17.f, -11.f), 25.f, 2.f, 14.f, 50.f, -1.f, FVector(0.f, -7.f, 8.f), -18.f, 24.f, FVector(-62.f, 6.f, 0.f), 2.f, 0.f, FVector(-26.f, 20.f, 91.f), FVector(-0.92f, 0.35f, 0.15f), FVector(0.30f, 0.90f, 0.30f), FVector(10.f, -20.f, -33.f), FVector(-31.f, -23.f, 11.f), AtPitch },
		{ -0.190f, FVector(-24.f, -10.f, -12.f), 24.f, 2.f, 18.f, 54.f, -11.f, FVector(12.f, 2.f, 3.f), -16.f, 36.f, FVector(-62.f, 6.f, 0.f), 6.f, 0.f, FVector(-5.f, 25.f, 90.f), FVector(-0.92f, 0.39f, 0.10f), FVector(0.10f, 0.50f, -0.85f), FVector(30.f, -15.f, -22.f), FVector(8.f, -26.f, -14.f), AtPitch },
		// The front foot is flat, and the hands lead the bat down.
		{ -0.070f, FVector(-20.f, -10.f, -11.f), 24.f, 2.f, 20.f, 62.f, -43.f, FVector(12.f, 2.f, 0.f), 0.f, 40.f, FVector(-62.f, 6.f, 0.f), 14.f, 10.f, FVector(32.f, 30.f, 88.f), FVector(-0.25f, 0.12f, -0.96f), FVector(0.20f, 0.85f, -0.30f), FVector(38.f, -4.f, 12.f), FVector(-6.f, -28.f, -18.f), AtBat },
		// Meeting the ball under the eyes, over the front knee.
		{ 0.000f, FVector(-15.f, -11.f, -11.f), 23.f, 2.f, 19.f, 90.f, -67.f, FVector(12.f, 2.f, 0.f), 0.f, 40.f, FVector(-62.f, 6.f, 0.f), 24.f, 10.f, FVector(48.f, 32.f, 91.f), FVector(-0.33f, 0.11f, -0.94f), FVector(0.79f, 0.60f, -0.20f), FVector(14.f, 20.f, 31.f), FVector(-6.f, -21.f, -34.f), AtBat },
		{ 0.060f, FVector(-10.f, -13.f, -23.f), 26.f, 2.f, 14.f, 87.f, -71.f, FVector(12.f, 2.f, 0.f), 0.f, 40.f, FVector(-52.f, 6.f, 0.f), 80.f, 10.f, FVector(42.f, 33.f, 94.f), FVector(0.25f, 0.06f, -0.97f), FVector(0.93f, 0.36f, 0.10f), FVector(20.f, 9.f, 34.f), FVector(5.f, -38.f, -11.f), FVector(260.f, 140.f, 25.f) },
		// The front elbow leads the hands up to the face, with the bat hanging down.
		{ 0.150f, FVector(-4.f, -12.f, -28.f), 24.f, 2.f, 10.f, 102.f, -85.f, FVector(12.f, 2.f, 0.f), 0.f, 40.f, FVector(-45.f, 6.f, 0.f), 80.f, 10.f, FVector(46.f, 33.f, 97.f), FVector(0.31f, -0.02f, -0.95f), FVector(0.94f, 0.20f, 0.30f), FVector(13.f, 2.f, 38.f), FVector(15.f, -26.f, -27.f), FVector(260.f, 140.f, 25.f) },
		// A checked finish, held, with both feet still where they landed.
		{ 0.350f, FVector(-1.f, -10.f, -28.f), 26.f, 2.f, 10.f, 75.f, -58.f, FVector(12.f, 2.f, 0.f), 0.f, 40.f, FVector(-40.f, 6.f, 0.f), 80.f, 10.f, FVector(38.f, 39.f, 105.f), FVector(0.38f, -0.08f, -0.92f), FVector(0.92f, 0.15f, 0.40f), FVector(-18.f, 16.f, 32.f), FVector(13.f, -26.f, -27.f), FVector(520.f, 280.f, 40.f) },
		{ 0.650f, FVector(1.f, -10.f, -26.f), 23.f, 2.f, 10.f, 77.f, -58.f, FVector(12.f, 2.f, 0.f), 0.f, 40.f, FVector(-40.f, 6.f, 0.f), 80.f, 10.f, FVector(38.f, 39.f, 111.f), FVector(0.34f, -0.04f, -0.94f), FVector(0.92f, 0.15f, 0.40f), FVector(-18.f, 16.f, 32.f), FVector(13.f, -26.f, -27.f), FVector(520.f, 280.f, 40.f) },
		// Then up out of it: the bat drops down across the front pad, the back foot comes through, and the batter stands and watches.
		{ 0.950f, FVector(6.f, -7.f, -9.f), 18.f, 52.f, 14.f, 0.f, -10.f, FVector(12.f, 2.f, 0.f), 0.f, 40.f, FVector(-48.f, 6.f, 3.f), 40.f, 20.f, FVector(44.f, 28.f, 123.f), FVector(0.15f, 0.50f, -0.85f), FVector(0.95f, -0.10f, 0.15f), FVector(14.f, 2.f, 30.f), FVector(10.f, -26.f, -28.f), FVector(900.f, 700.f, 60.f) },
		{ 1.250f, FVector(13.f, -3.f, -6.f), 11.f, 46.f, 10.f, -2.f, -4.f, FVector(12.f, 2.f, 0.f), 0.f, 38.f, FVector(-32.f, 6.f, 5.f), 30.f, 26.f, FVector(32.f, 23.f, 113.f), FVector(0.15f, 0.90f, -0.40f), FVector(0.95f, -0.10f, 0.15f), FVector(34.f, -16.f, -8.f), FVector(-6.f, -26.f, -26.f), FVector(900.f, 700.f, 60.f) },
		{ 1.600f, FVector(17.f, -2.f, -5.f), 8.f, 40.f, 8.f, -2.f, 0.f, FVector(12.f, 2.f, 0.f), 0.f, 36.f, FVector(-18.f, 6.f, 1.f), 12.f, 18.f, FVector(20.f, 22.f, 101.f), FVector(0.20f, 0.85f, -0.50f), FVector(0.95f, -0.15f, 0.10f), FVector(34.f, -14.f, -14.f), FVector(-18.f, -24.f, -24.f), FVector(900.f, 700.f, 60.f) },
		{ 2.100f, FVector(19.f, -1.f, -4.f), 7.f, 36.f, 8.f, 0.f, 0.f, FVector(12.f, 2.f, 0.f), 0.f, 34.f, FVector(-14.f, 6.f, 0.f), 0.f, 14.f, FVector(16.f, 21.f, 94.f), FVector(0.25f, 0.60f, -0.76f), FVector(0.95f, -0.15f, 0.20f), FVector(34.f, -14.f, -16.f), FVector(-22.f, -22.f, -24.f), FVector(900.f, 700.f, 60.f) },
	};
	/** The aim of the drive that was measured, in degrees off straight. */
	constexpr float CoverAngle = 38.f;
	/** The stride has landed and the bat is up by now. The rest waits for the player. */
	constexpr float SwingStart = -0.15f;

	FBatting FromKey(const FDriveKey& From)
	{
		FBatting Key;
		Key.Body = Planted();
		Key.Body.Hips = From.Hips;
		Key.Body.HipLean = From.HipLean;
		Key.Body.HipTurn = From.HipTurn;
		Key.Body.Lean = From.Lean;
		Key.Body.Twist = From.Twist;
		Key.Body.Tilt = From.Tilt;
		Key.Body.RightFoot = From.BackFoot;
		Key.Body.RightHeel = From.BackHeel;
		Key.Body.LeftFoot = From.FrontFoot;
		Key.Body.LeftHeel = From.FrontHeel;
		Key.Body.LeftTurn = From.FrontTurn;
		Key.Body.RightTurn = From.BackTurn;
		Key.Body.KneesOut = 8.f;
		Key.Body.LookAt = From.LookAt;
		Key.Body.Look = 1.f;
		Key.Body.LeftElbow = From.FrontElbow;
		Key.Body.RightElbow = From.BackElbow;
		Key.Hands = From.Hands;
		Key.Blade = From.Blade.GetSafeNormal();
		Key.Face = From.Face.GetSafeNormal();
		return Key;
	}

	/**
	 * Passes smoothly through B and C on the way from A to D, without stopping at each key or going past it.
	 * The gaps are the seconds between neighbours.
	 */
	double Through(double A, double B, double C, double D, float GapBefore, float Gap, float GapAfter, float Alpha)
	{
		const double Slope = (C - B) / Gap;
		auto Meet = [](double One, double Other) { return One * Other > 0.0 ? 2.0 * One * Other / (One + Other) : 0.0; };
		const double Start = GapBefore > 0.f ? Meet((B - A) / GapBefore, Slope) : 0.0;
		const double End = GapAfter > 0.f ? Meet(Slope, (D - C) / GapAfter) : 0.0;
		return FMath::CubicInterp(B, Start * Gap, C, End * Gap, static_cast<double>(Alpha));
	}

	FVector Through(const FVector& A, const FVector& B, const FVector& C, const FVector& D, float GapBefore, float Gap, float GapAfter, float Alpha)
	{
		return FVector(
			Through(A.X, B.X, C.X, D.X, GapBefore, Gap, GapAfter, Alpha),
			Through(A.Y, B.Y, C.Y, D.Y, GapBefore, Gap, GapAfter, Alpha),
			Through(A.Z, B.Z, C.Z, D.Z, GapBefore, Gap, GapAfter, Alpha));
	}

	/** Steps, leans and stretches towards the line of the ball, each doing part of it. The hands come back in afterwards. */
	FBatting Stretch(FBatting Key, float At, float Reach)
	{
		const float Out = Reach * Ease(-0.5f, -0.12f, At);
		Key.Body.LeftFoot.Y += Out * 0.55f;
		Key.Body.Hips.Y += Out * 0.45f;
		Key.Body.RightFoot.Y += Out * 0.16f;
		// Past an easy reach, the bat slants out as well.
		constexpr float Easy = 36.f;
		constexpr float MiddleOfBlade = 50.f;
		const float Hands = Out > Easy ? Easy + (Out - Easy) * 0.7f : Out;
		const float Slant = (Out - Hands) / MiddleOfBlade * Ease(-0.12f, -0.03f, At) * (1.f - Ease(0.08f, 0.3f, At));
		// Afterwards the hands come back in front of the body, wherever it has stepped to.
		Key.Hands.Y += FMath::Lerp(Hands, Out * 0.45f, Ease(0.6f, 1.6f, At));
		Key.Blade = (Key.Blade * FMath::Sqrt(1.f - Slant * Slant) + FVector(0.f, Slant, 0.f)).GetSafeNormal();
		return Key;
	}

	FBatting DriveAt(float At)
	{
		int32 Next = 1;
		while (Next < UE_ARRAY_COUNT(Drive) - 1 && Drive[Next].At < At)
		{
			++Next;
		}
		const FDriveKey& A = Drive[Next - 1];
		const FDriveKey& B = Drive[Next];
		const FDriveKey& Before = Drive[FMath::Max(Next - 2, 0)];
		const FDriveKey& After = Drive[FMath::Min<int32>(Next + 1, UE_ARRAY_COUNT(Drive) - 1)];
		const float Alpha = FMath::Clamp((At - A.At) / (B.At - A.At), 0.f, 1.f);

		FDriveKey Now = B;
		auto Curve = [&](auto FDriveKey::* Part) { Now.*Part = Through(Before.*Part, A.*Part, B.*Part, After.*Part, A.At - Before.At, B.At - A.At, After.At - B.At, Alpha); };
		Curve(&FDriveKey::Hips);
		Curve(&FDriveKey::HipLean);
		Curve(&FDriveKey::HipTurn);
		Curve(&FDriveKey::Lean);
		Curve(&FDriveKey::Twist);
		Curve(&FDriveKey::Tilt);
		Curve(&FDriveKey::FrontFoot);
		Curve(&FDriveKey::FrontHeel);
		Curve(&FDriveKey::FrontTurn);
		Curve(&FDriveKey::BackFoot);
		Curve(&FDriveKey::BackHeel);
		Curve(&FDriveKey::BackTurn);
		Curve(&FDriveKey::Hands);
		Curve(&FDriveKey::Blade);
		Curve(&FDriveKey::Face);
		Curve(&FDriveKey::FrontElbow);
		Curve(&FDriveKey::BackElbow);
		Curve(&FDriveKey::LookAt);
		return FromKey(Now);
	}

	/** Turns the swing after contact towards where the shot is aimed. */
	void Aim(FBatting& Key, float Degrees)
	{
		const FVector Middle(12.f, -5.f, 0.f);
		Key.Hands = Middle + TurnAbout(Key.Hands - Middle, Degrees);
		Key.Blade = TurnAbout(Key.Blade, Degrees);
		Key.Face = TurnAbout(Key.Face, Degrees);
		Key.Body.LookAt = TurnAbout(Key.Body.LookAt, Degrees);
		Key.Body.HipTurn -= Degrees * 0.35f;
		Key.Body.Twist -= Degrees * 0.35f;
	}

	/** Going over the top: the same drive, but standing taller and swinging right through, over the front shoulder. */
	FBatting LoftedFinish(float Angle)
	{
		FBatting Key = DriveAt(0.25f);
		const FVector Line = TurnAbout(FVector(1.f, 0.f, 0.f), Angle * 0.6f);
		Key.Body.Hips = FVector(4.f, -8.f, -8.f);
		Key.Body.HipLean = 6.f;
		Key.Body.HipTurn = 46.f - Angle * 0.25f;
		Key.Body.Twist = 30.f - Angle * 0.25f;
		Key.Body.Lean = 4.f;
		Key.Body.Tilt = -6.f;
		Key.Body.LookAt = Line * 900.f + FVector(0.f, 0.f, 320.f);
		Key.Body.LeftElbow = FVector(34.f, 12.f, 16.f);
		Key.Body.RightElbow = FVector(-6.f, 34.f, -4.f);
		Key.Hands = FVector(16.f, 20.f, 158.f) + Line * 8.f;
		Key.Blade = FVector(-0.45f, -0.72f, -0.1f).GetSafeNormal();
		Key.Face = FVector(0.5f, -0.5f, 0.7f).GetSafeNormal();
		return Key;
	}
}

FBatting CricketPoses::BattingStance()
{
	return FromKey(Drive[0]);
}

float CricketPoses::ReachFor(float BallFromFeet)
{
	// The bat in the drive below comes down this far from the feet.
	constexpr float BatLine = 37.f;
	return FMath::Clamp(BallFromFeet - BatLine, -10.f, 125.f);
}

FBatting CricketPoses::GettingReady(float TimeToBall, float Reach)
{
	const float At = FMath::Clamp(-TimeToBall, Drive[0].At, SwingStart);
	return Stretch(DriveAt(At), At, Reach);
}

FBatting CricketPoses::Shot(const FBatting& From, float Time, float Lead, float Angle, bool bLofted, float Reach, float FromTimeToBall)
{
	if (Time < Lead)
	{
		const float Alpha = Time / Lead;
		// Pressed early, the rest of the stride and backlift is hurried through on the way to the ball.
		const float At = FMath::Lerp(FMath::Clamp(-FromTimeToBall, Drive[0].At, SwingStart), 0.f, Alpha);
		return FBatting::Blend(From, Stretch(DriveAt(At), At, Reach), Ease(0.f, 0.4f, Alpha));
	}
	const float After = Time - Lead;
	FBatting Key = DriveAt(After);
	Aim(Key, (Angle - CoverAngle) * 0.6f * Ease(0.f, 0.1f, After));
	if (bLofted)
	{
		Key = FBatting::Blend(Key, LoftedFinish(Angle), Ease(0.06f, 0.3f, After));
	}
	return Stretch(Key, After, Reach);
}

FBatting CricketPoses::WaitingWithBat()
{
	// Standing easily with the toe of the bat on the ground.
	FBatting Key;
	Key.Body = Planted();
	Key.Body.Hips = FVector(-3.f, 0.f, -3.f);
	Key.Body.RightFoot = FVector(-5.f, -5.f, 0.f);
	Key.Body.LeftFoot = FVector(6.f, 10.f, 0.f);
	Key.Body.Lean = 10.f;
	Key.Body.RightElbow = FVector(-26.f, -26.f, -10.f);
	Key.Hands = FVector(-26.f, 26.f, 82.f);
	Key.Blade = FVector(-0.1f, 0.2f, -1.f).GetSafeNormal();
	Key.Face = FVector(0.f, 1.f, 0.2f);
	return Key;
}

FCricketerPose CricketPoses::HoldingBallAtMark()
{
	FCricketerPose Pose = Planted();
	Pose.Hips = FVector(0.f, 0.f, -2.f);
	Pose.LeftFoot = FVector(4.f, 12.f, 0.f);
	Pose.Lean = 8.f;
	// Turning the ball over in front of the chest.
	Pose.RightHand = FVector(-7.f, 31.f, 114.f);
	Pose.LeftHand = FVector(9.f, 33.f, 110.f);
	Pose.RightReach = Pose.LeftReach = 1.f;
	Pose.RightCurl = 0.55f;
	Pose.LeftCurl = 0.4f;
	return Pose;
}

FCricketerPose CricketPoses::BowlingAction(float FromRelease)
{
	// Gather: in the air, body turned side-on and leaning back, ball by the chin, front arm high and front knee up.
	FCricketerPose Gather = Planted();
	Gather.Hips = FVector(-2.f, -6.f, 5.f);
	Gather.HipTurn = -52.f;
	Gather.Lean = -12.f;
	Gather.Tilt = -10.f;
	Gather.RightFoot = FVector(0.f, -8.f, 4.f);
	Gather.RightHeel = 25.f;
	Gather.LeftFoot = FVector(-6.f, 26.f, 48.f);
	Gather.LookAt = FVector(0.f, 1500.f, 120.f);
	Gather.Look = 1.f;
	Gather.RightHand = FVector(-14.f, 20.f, 152.f);
	Gather.LeftHand = FVector(0.f, 34.f, 196.f);
	Gather.RightReach = Gather.LeftReach = 1.f;
	Gather.RightElbow = FVector(-30.f, -20.f, -20.f);
	Gather.LeftElbow = FVector(16.f, 30.f, 0.f);
	Gather.RightCurl = 0.55f;
	Gather.ArmAngle = 360.f;

	// Delivery stride: a long step, the front arm reaching at the batter, and the bowling arm down and behind.
	FCricketerPose Stride = Gather;
	Stride.Hips = FVector(0.f, 12.f, -10.f);
	Stride.HipTurn = -40.f;
	Stride.Lean = -6.f;
	Stride.Tilt = -4.f;
	Stride.RightFoot = FVector(0.f, -34.f, 0.f);
	Stride.RightHeel = 20.f;
	Stride.LeftFoot = FVector(-6.f, 62.f, 6.f);
	Stride.RightReach = 0.f;
	Stride.ArmStraight = 1.f;
	Stride.ArmAngle = 300.f;
	Stride.LeftHand = FVector(8.f, 52.f, 168.f);

	// Release: tall over a braced front leg, the arm brushing the ear, and the front arm pulled in to the ribs.
	FCricketerPose Release = Stride;
	Release.Hips = FVector(2.f, 30.f, -5.f);
	Release.HipTurn = 6.f;
	Release.Lean = 14.f;
	Release.Tilt = 20.f;
	Release.Twist = 8.f;
	Release.RightFoot = FVector(0.f, -26.f, 8.f);
	Release.RightHeel = 55.f;
	Release.LeftFoot = FVector(-5.f, 56.f, 0.f);
	Release.ArmAngle = 180.f;
	Release.LeftHand = FVector(20.f, 34.f, 112.f);
	Release.LeftElbow = FVector(30.f, -24.f, 0.f);
	Release.RightCurl = 0.2f;

	// Follow-through: the back folds over the front leg, the arm finishes past the far hip, and the back leg swings round.
	FCricketerPose Follow = Release;
	Follow.Hips = FVector(2.f, 34.f, -14.f);
	Follow.HipTurn = 34.f;
	Follow.Lean = 56.f;
	Follow.Tilt = 12.f;
	Follow.Twist = 22.f;
	Follow.RightFoot = FVector(2.f, 22.f, 34.f);
	Follow.RightHeel = 60.f;
	Follow.ArmStraight = 0.f;
	Follow.ArmAngle = 60.f;
	Follow.RightHand = FVector(26.f, 60.f, 62.f);
	Follow.RightReach = 1.f;
	Follow.RightElbow = FVector(-20.f, 10.f, -20.f);
	Follow.LeftHand = FVector(38.f, -18.f, 112.f);
	Follow.LeftElbow = FVector(20.f, -30.f, 10.f);

	// Up again and watching.
	FCricketerPose Recover = FielderReady();
	Recover.Run = 0.f;

	if (FromRelease < -0.28f)
	{
		return FCricketerPose::Blend(Gather, Stride, Ease(-0.46f, -0.28f, FromRelease));
	}
	if (FromRelease < -0.13f)
	{
		FCricketerPose Coming = FCricketerPose::Blend(Stride, Release, 0.35f);
		Coming.ArmAngle = 265.f;
		return FCricketerPose::Blend(Stride, Coming, (FromRelease + 0.28f) / 0.15f);
	}
	if (FromRelease < 0.f)
	{
		FCricketerPose Coming = FCricketerPose::Blend(Stride, Release, 0.35f);
		Coming.ArmAngle = 265.f;
		return FCricketerPose::Blend(Coming, Release, (FromRelease + 0.13f) / 0.13f);
	}
	if (FromRelease < 0.24f)
	{
		return FCricketerPose::Blend(Release, Follow, Ease(0.f, 0.24f, FromRelease));
	}
	return FCricketerPose::Blend(Follow, Recover, Ease(0.4f, BowlingEnd, FromRelease));
}

FCricketerPose CricketPoses::KeeperCrouch()
{
	// Right down on the haunches, knees apart, gloves together near the turf between them, and the head up.
	FCricketerPose Pose = Planted();
	Pose.Hips = FVector(0.f, -15.f, -53.f);
	Pose.RightFoot = FVector(-6.f, 0.f, 0.f);
	Pose.LeftFoot = FVector(6.f, 0.f, 0.f);
	Pose.RightHeel = Pose.LeftHeel = 22.f;
	Pose.KneesOut = 46.f;
	Pose.Lean = 34.f;
	Pose.RightHand = FVector(-7.f, 40.f, 27.f);
	Pose.LeftHand = FVector(7.f, 40.f, 27.f);
	Pose.RightReach = Pose.LeftReach = 1.f;
	Pose.RightElbow = FVector(-12.f, 0.f, 10.f);
	Pose.LeftElbow = FVector(12.f, 0.f, 10.f);
	return Pose;
}

FCricketerPose CricketPoses::FielderReady()
{
	// Feet wide, knees and hips bent, back flat and leaning well forward, and open hands low in front.
	FCricketerPose Pose = Planted();
	Pose.Hips = FVector(0.f, -18.f, -19.f);
	Pose.RightFoot = FVector(-19.f, 0.f, 0.f);
	Pose.LeftFoot = FVector(19.f, 0.f, 0.f);
	Pose.RightHeel = Pose.LeftHeel = 6.f;
	Pose.KneesOut = 18.f;
	Pose.Lean = 46.f;
	Pose.RightHand = FVector(-15.f, 42.f, 64.f);
	Pose.LeftHand = FVector(15.f, 42.f, 64.f);
	Pose.RightReach = Pose.LeftReach = 1.f;
	Pose.RightElbow = FVector(-30.f, -16.f, 0.f);
	Pose.LeftElbow = FVector(30.f, -16.f, 0.f);
	Pose.RightCurl = Pose.LeftCurl = 0.12f;
	return Pose;
}

FCricketerPose CricketPoses::HoldingBall()
{
	FCricketerPose Pose = Planted();
	Pose.Hips = FVector(0.f, -2.f, -4.f);
	Pose.RightFoot = FVector(-6.f, -6.f, 0.f);
	Pose.LeftFoot = FVector(6.f, 10.f, 0.f);
	Pose.Lean = 8.f;
	Pose.RightHand = FVector(-17.f, 27.f, 122.f);
	Pose.RightReach = 1.f;
	Pose.RightElbow = FVector(-26.f, -12.f, -26.f);
	Pose.RightCurl = 0.55f;
	return Pose;
}

FCricketerPose CricketPoses::PickingUp()
{
	// One knee nearly down beside the ball, with both hands at the turf.
	FCricketerPose Pose = Planted();
	Pose.Hips = FVector(0.f, -8.f, -43.f);
	Pose.RightFoot = FVector(-10.f, -30.f, 0.f);
	Pose.RightHeel = 48.f;
	Pose.LeftFoot = FVector(10.f, 22.f, 0.f);
	Pose.KneesOut = 22.f;
	Pose.Lean = 58.f;
	Pose.RightHand = FVector(-8.f, 46.f, 14.f);
	Pose.LeftHand = FVector(8.f, 46.f, 14.f);
	Pose.RightReach = Pose.LeftReach = 1.f;
	Pose.RightCurl = 0.45f;
	return Pose;
}

FCricketerPose CricketPoses::Throwing(float Alpha)
{
	// Side-on, with the ball back behind the ear and the front arm pointing at the target.
	FCricketerPose Back = Planted();
	Back.Hips = FVector(0.f, -10.f, -9.f);
	Back.HipTurn = -58.f;
	Back.Lean = -8.f;
	Back.RightFoot = FVector(-4.f, -24.f, 0.f);
	Back.LeftFoot = FVector(0.f, 36.f, 0.f);
	Back.RightHand = FVector(-30.f, -26.f, 158.f);
	Back.RightReach = 1.f;
	Back.RightElbow = FVector(-34.f, -20.f, 6.f);
	Back.LeftHand = FVector(8.f, 54.f, 146.f);
	Back.LeftReach = 1.f;
	Back.RightCurl = 0.55f;

	FCricketerPose Go = Back;
	Go.Hips = FVector(0.f, 14.f, -10.f);
	Go.HipTurn = 4.f;
	Go.Lean = 16.f;
	Go.Tilt = 12.f;
	Go.Twist = 12.f;
	Go.RightHeel = 45.f;
	Go.RightHand = FVector(-22.f, 44.f, 172.f);
	Go.LeftHand = FVector(26.f, 12.f, 112.f);
	Go.RightCurl = 0.15f;

	FCricketerPose Across = Go;
	Across.Hips = FVector(0.f, 22.f, -15.f);
	Across.HipTurn = 28.f;
	Across.Lean = 42.f;
	Across.RightHand = FVector(16.f, 56.f, 78.f);
	Across.LeftHand = FVector(34.f, -10.f, 104.f);

	if (Alpha < 0.25f)
	{
		return FCricketerPose::Blend(Back, Go, Alpha / 0.25f);
	}
	return FCricketerPose::Blend(Go, Across, Ease(0.25f, 0.7f, Alpha));
}
