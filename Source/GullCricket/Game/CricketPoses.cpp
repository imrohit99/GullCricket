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
	 * One moment of a cover drive, fitted to slow-motion video from the side and from the front. docs/POSES.md says how.
	 */
	struct FDriveKey
	{
		/** Seconds from meeting the ball. */
		float At;
		FVector Hips;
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
		// Waiting: feet apart, knees soft, and the bat held up behind.
		{ -0.883f, FVector(-31.f, -20.f, -10.f), 5.f, 36.f, -8.f, 6.f, FVector(-16.f, 5.f, 0.f), 0.f, 0.f, FVector(-53.f, 0.f, 0.f), 0.f, 0.f, FVector(-38.f, 47.f, 107.f), FVector(-0.87f, 0.22f, 0.45f), FVector(0.20f, 0.95f, 0.20f), FVector(33.f, 7.f, -22.f), FVector(-35.f, 6.f, 19.f), AtBowler },
		{ -0.749f, FVector(-27.f, -19.f, -11.f), 4.f, 38.f, -10.f, 9.f, FVector(-8.f, 5.f, 2.f), 0.f, 0.f, FVector(-53.f, 0.f, 0.f), 0.f, 0.f, FVector(-38.f, 47.f, 108.f), FVector(-0.87f, 0.18f, 0.46f), FVector(0.20f, 0.95f, 0.20f), FVector(31.f, 10.f, -23.f), FVector(-34.f, 4.f, 21.f), AtBowler },
		// The front foot goes, as the bat starts up.
		{ -0.616f, FVector(-21.f, -17.f, -14.f), 2.f, 40.f, -11.f, 12.f, FVector(8.f, 5.f, 5.f), -8.f, 7.f, FVector(-53.f, 0.f, 0.f), 2.f, 0.f, FVector(-38.f, 46.f, 109.f), FVector(-0.82f, 0.10f, 0.57f), FVector(0.20f, 0.95f, 0.20f), FVector(23.f, 10.f, -31.f), FVector(-27.f, -1.f, 29.f), AtBowler },
		{ -0.483f, FVector(-15.f, -14.f, -16.f), 2.f, 41.f, -14.f, 13.f, FVector(26.f, 9.f, 8.f), -22.f, 23.f, FVector(-54.f, 0.f, 0.f), 5.f, 0.f, FVector(-36.f, 47.f, 111.f), FVector(-0.71f, 0.00f, 0.70f), FVector(0.20f, 0.95f, 0.20f), FVector(15.f, 5.f, -37.f), FVector(-19.f, -6.f, 35.f), AtPitch },
		// The bat at its highest, with the back elbow up.
		{ -0.349f, FVector(-7.f, -12.f, -16.f), 12.f, 49.f, -24.f, 9.f, FVector(33.f, 9.f, 5.f), -20.f, 39.f, FVector(-55.f, 0.f, 0.f), 8.f, 0.f, FVector(-34.f, 29.f, 100.f), FVector(-0.51f, -0.05f, 0.86f), FVector(0.20f, 0.95f, 0.20f), FVector(7.f, -7.f, -39.f), FVector(-8.f, 19.f, 34.f), AtPitch },
		// The long stride lands. The head is over the front knee and the back is low.
		{ -0.216f, FVector(7.f, -17.f, -22.f), 22.f, 50.f, -39.f, -2.f, FVector(39.f, 9.f, 0.f), 0.f, 46.f, FVector(-48.f, 0.f, 0.f), 12.f, 0.f, FVector(-21.f, 48.f, 96.f), FVector(-0.34f, -0.05f, 0.94f), FVector(0.25f, 0.95f, 0.20f), FVector(1.f, -12.f, -38.f), FVector(-17.f, -0.f, 36.f), AtPitch },
		{ -0.136f, FVector(12.f, -16.f, -21.f), 27.f, 56.f, -38.f, -7.f, FVector(39.f, 9.f, 0.f), 0.f, 46.f, FVector(-42.f, 0.f, 0.f), 16.f, 6.f, FVector(-14.f, 30.f, 77.f), FVector(-0.44f, 0.00f, 0.90f), FVector(0.30f, 0.90f, 0.20f), FVector(12.f, -17.f, -34.f), FVector(-12.f, 28.f, 26.f), AtBat },
		{ -0.083f, FVector(16.f, -16.f, -19.f), 34.f, 54.f, -36.f, -20.f, FVector(39.f, 9.f, 0.f), 0.f, 46.f, FVector(-36.f, 0.f, 0.f), 20.f, 15.f, FVector(-1.f, 30.f, 68.f), FVector(-0.56f, 0.05f, 0.83f), FVector(0.40f, 0.85f, 0.30f), FVector(29.f, 1.f, -27.f), FVector(-14.f, 32.f, 19.f), AtBat },
		// Hands lead the bat down.
		{ -0.043f, FVector(20.f, -19.f, -22.f), 37.f, 50.f, -38.f, -27.f, FVector(40.f, 9.f, 0.f), 0.f, 46.f, FVector(-32.f, 0.f, 0.f), 24.f, 23.f, FVector(10.f, 56.f, 78.f), FVector(-0.69f, 0.10f, 0.72f), FVector(0.50f, 0.75f, 0.50f), FVector(32.f, 1.f, -24.f), FVector(-39.f, 9.f, 1.f), AtBat },
		// Meeting the ball under the eyes, with the front elbow high and the back foot dragging up.
		{ -0.003f, FVector(26.f, -10.f, -12.f), 50.f, 39.f, -6.f, -55.f, FVector(40.f, 9.f, 0.f), 0.f, 46.f, FVector(-6.f, 0.f, 0.f), 34.f, 30.f, FVector(49.f, 45.f, 83.f), FVector(-0.43f, 0.05f, -0.90f), FVector(0.80f, 0.60f, -0.20f), FVector(35.f, -20.f, -2.f), FVector(-4.f, -25.f, -31.f), AtBat },
		{ 0.024f, FVector(31.f, -12.f, -17.f), 56.f, 27.f, 7.f, -55.f, FVector(40.f, 9.f, 0.f), 0.f, 46.f, FVector(7.f, 0.f, 0.f), 42.f, 33.f, FVector(68.f, 50.f, 104.f), FVector(0.29f, -0.02f, -0.96f), FVector(0.90f, 0.40f, 0.25f), FVector(36.f, -17.f, 5.f), FVector(16.f, -24.f, -28.f), AtBat },
		{ 0.051f, FVector(33.f, -13.f, -15.f), 52.f, 22.f, 20.f, -59.f, FVector(40.f, 9.f, 0.f), 0.f, 46.f, FVector(12.f, 0.f, 0.f), 50.f, 34.f, FVector(72.f, 49.f, 117.f), FVector(0.56f, -0.06f, -0.83f), FVector(0.80f, 0.30f, 0.60f), FVector(31.f, -20.f, 16.f), FVector(23.f, -24.f, -22.f), AtBat },
		{ 0.104f, FVector(35.f, -12.f, -14.f), 54.f, 18.f, 28.f, -61.f, FVector(40.f, 9.f, 0.f), 0.f, 46.f, FVector(13.f, 0.f, 0.f), 54.f, 34.f, FVector(74.f, 47.f, 125.f), FVector(0.67f, -0.08f, -0.73f), FVector(0.70f, 0.25f, 0.70f), FVector(29.f, -23.f, 15.f), FVector(25.f, -23.f, -21.f), AtBat },
		// A checked finish: hands high, and the face of the bat shown to the bowler.
		{ 0.184f, FVector(37.f, -12.f, -12.f), 52.f, 21.f, 33.f, -59.f, FVector(40.f, 9.f, 0.f), 0.f, 46.f, FVector(15.f, 0.f, 0.f), 58.f, 34.f, FVector(74.f, 45.f, 134.f), FVector(0.74f, -0.10f, -0.67f), FVector(0.65f, 0.20f, 0.75f), FVector(20.f, -18.f, 29.f), FVector(25.f, -21.f, -22.f), AtBat },
		{ 0.264f, FVector(39.f, -12.f, -10.f), 50.f, 22.f, 38.f, -54.f, FVector(40.f, 9.f, 0.f), 0.f, 46.f, FVector(17.f, 0.f, 0.f), 64.f, 34.f, FVector(74.f, 43.f, 141.f), FVector(0.72f, -0.10f, -0.68f), FVector(0.65f, 0.20f, 0.75f), FVector(12.f, -16.f, 35.f), FVector(27.f, -20.f, -22.f), FVector(170.f, 130.f, 20.f) },
		{ 0.371f, FVector(42.f, -13.f, -10.f), 49.f, 19.f, 41.f, -48.f, FVector(40.f, 9.f, 0.f), 0.f, 46.f, FVector(21.f, 0.f, 0.f), 70.f, 34.f, FVector(74.f, 40.f, 151.f), FVector(0.68f, -0.10f, -0.72f), FVector(0.65f, 0.20f, 0.70f), FVector(10.f, -20.f, 33.f), FVector(30.f, -14.f, -22.f), FVector(900.f, 700.f, 60.f) },
		// Holding it, with the back foot up on its toe.
		{ 0.504f, FVector(45.f, -14.f, -8.f), 46.f, 16.f, 40.f, -43.f, FVector(40.f, 9.f, 0.f), 0.f, 46.f, FVector(24.f, 0.f, 0.f), 72.f, 34.f, FVector(75.f, 35.f, 156.f), FVector(0.60f, -0.08f, -0.80f), FVector(0.70f, 0.20f, 0.60f), FVector(-34.f, 21.f, 0.f), FVector(30.f, -13.f, -23.f), FVector(900.f, 700.f, 60.f) },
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

	FBatting DriveAt(float At)
	{
		int32 Next = 1;
		while (Next < UE_ARRAY_COUNT(Drive) - 1 && Drive[Next].At < At)
		{
			++Next;
		}
		const FDriveKey& A = Drive[Next - 1];
		const FDriveKey& B = Drive[Next];
		return FBatting::Blend(FromKey(A), FromKey(B), (At - A.At) / (B.At - A.At));
	}

	/** Turns the swing after contact towards where the shot is aimed. */
	void Aim(FBatting& Key, float Degrees)
	{
		const FVector Middle(38.f, -5.f, 0.f);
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
		Key.Body.Hips = FVector(38.f, -8.f, -8.f);
		Key.Body.HipTurn = 46.f - Angle * 0.25f;
		Key.Body.Twist = 30.f - Angle * 0.25f;
		Key.Body.Lean = 4.f;
		Key.Body.Tilt = -6.f;
		Key.Body.LookAt = Line * 900.f + FVector(0.f, 0.f, 320.f);
		Key.Body.LeftElbow = FVector(34.f, 12.f, 16.f);
		Key.Body.RightElbow = FVector(-6.f, 34.f, -4.f);
		Key.Hands = FVector(48.f, 20.f, 158.f) + Line * 8.f;
		Key.Blade = FVector(-0.45f, -0.72f, -0.1f).GetSafeNormal();
		Key.Face = FVector(0.5f, -0.5f, 0.7f).GetSafeNormal();
		return Key;
	}
}

FBatting CricketPoses::BattingStance()
{
	return FromKey(Drive[0]);
}

FBatting CricketPoses::GettingReady(float TimeToBall)
{
	return DriveAt(FMath::Clamp(-TimeToBall, Drive[0].At, SwingStart));
}

FBatting CricketPoses::Shot(const FBatting& From, float Time, float Lead, float Angle, bool bLofted)
{
	if (Time < Lead)
	{
		const float Alpha = Time / Lead;
		return FBatting::Blend(From, DriveAt(FMath::Lerp(SwingStart, 0.f, Alpha)), Ease(0.f, 0.4f, Alpha));
	}
	const float After = Time - Lead;
	FBatting Key = DriveAt(After);
	Aim(Key, (Angle - CoverAngle) * 0.6f * Ease(0.f, 0.1f, After));
	return bLofted ? FBatting::Blend(Key, LoftedFinish(Angle), Ease(0.06f, 0.3f, After)) : Key;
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
