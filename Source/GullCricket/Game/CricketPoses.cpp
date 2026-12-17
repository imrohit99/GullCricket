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
	 * One moment of a cover drive, measured from a side-on slow replay. docs/POSES.md says how.
	 * The back foot stays 32 cm behind the middle of the stance, and everything is placed from there.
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
		float BackHeel;
		FVector Hands;
		FVector Blade;
		FVector Face;
		FVector FrontElbow;
		FVector BackElbow;
		FVector LookAt;
	};

	const FVector Bowler(1500.f, 60.f, 170.f);
	const FVector Pitch(170.f, 75.f, 10.f);
	const FVector AtBat(75.f, 85.f, 20.f);

	const FDriveKey Drive[] = {
		// Waiting, with the bat up behind.
		{ -0.68f, FVector(4.f, -11.f, -7.f), 6.f, 30.f, 12.f, 8.f, FVector(26.f, 0.f, 0.f), 0.f, FVector(4.f, 33.f, 97.f), FVector(-0.68f, 0.1f, 0.72f), FVector(0.2f, 0.95f, 0.1f), FVector(30.f, 10.f, -15.f), FVector(-40.f, -16.f, 18.f), Bowler },
		// The bat at its highest and the front foot starting to move.
		{ -0.38f, FVector(5.f, -11.f, -6.f), 2.f, 30.f, 0.f, 8.f, FVector(27.f, 0.f, 4.f), 0.f, FVector(-10.f, 29.f, 107.f), FVector(-0.1f, -0.15f, 1.f), FVector(0.1f, 1.f, 0.15f), FVector(26.f, 14.f, -12.f), FVector(-40.f, -16.f, 24.f), Bowler },
		{ -0.2f, FVector(9.f, -10.f, -9.f), 6.f, 32.f, 2.f, 8.f, FVector(37.f, 4.f, 3.f), 4.f, FVector(4.f, 32.f, 98.f), FVector(-0.35f, 0.f, 0.93f), FVector(0.5f, 0.8f, 0.2f), FVector(28.f, 14.f, -4.f), FVector(-34.f, -14.f, -6.f), Pitch },
		{ -0.12f, FVector(13.f, -9.f, -10.f), 14.f, 32.f, 10.f, 2.f, FVector(41.f, 8.f, 0.f), 10.f, FVector(28.f, 38.f, 93.f), FVector(-0.93f, 0.08f, 0.33f), FVector(0.3f, 0.45f, 0.85f), FVector(24.f, 22.f, 12.f), FVector(-26.f, -10.f, -20.f), AtBat },
		{ -0.04f, FVector(18.f, -7.f, -10.f), 20.f, 30.f, 22.f, -8.f, FVector(41.f, 9.f, 0.f), 20.f, FVector(42.f, 44.f, 98.f), FVector(-0.5f, 0.16f, -0.85f), FVector(0.85f, 0.1f, -0.5f), FVector(14.f, 18.f, 34.f), FVector(-16.f, 0.f, -32.f), AtBat },
		// Meeting the ball, with the front elbow high.
		{ 0.f, FVector(20.f, -6.f, -9.f), 24.f, 28.f, 28.f, -14.f, FVector(41.f, 9.f, 0.f), 26.f, FVector(50.f, 44.f, 103.f), FVector(-0.1f, 0.18f, -1.f), FVector(1.f, 0.35f, -0.05f), FVector(10.f, 16.f, 38.f), FVector(-12.f, 4.f, -34.f), AtBat },
		{ 0.08f, FVector(24.f, -5.f, -8.f), 32.f, 24.f, 36.f, -18.f, FVector(41.f, 9.f, 0.f), 30.f, FVector(58.f, 40.f, 125.f), FVector(0.5f, 0.35f, -0.8f), FVector(0.8f, 0.4f, 0.6f), FVector(4.f, 10.f, 42.f), FVector(6.f, 12.f, -38.f), AtBat },
		// Hands high in front of the eyes, and the face of the bat open to the sky.
		{ 0.16f, FVector(27.f, -4.f, -9.f), 38.f, 20.f, 42.f, -20.f, FVector(41.f, 9.f, 0.f), 32.f, FVector(56.f, 32.f, 150.f), FVector(0.78f, 0.35f, -0.5f), FVector(0.45f, 0.2f, 0.87f), FVector(-2.f, 6.f, 44.f), FVector(10.f, 14.f, -40.f), FVector(160.f, 120.f, 30.f) },
		{ 0.26f, FVector(28.f, -4.f, -10.f), 40.f, 18.f, 44.f, -20.f, FVector(41.f, 9.f, 0.f), 34.f, FVector(52.f, 28.f, 163.f), FVector(0.78f, 0.3f, -0.52f), FVector(0.5f, 0.2f, 0.84f), FVector(-4.f, 4.f, 44.f), FVector(10.f, 12.f, -40.f), FVector(400.f, 300.f, 40.f) },
		// Letting the bat fall while watching it go.
		{ 0.8f, FVector(25.f, -4.f, -9.f), 40.f, 14.f, 40.f, -14.f, FVector(41.f, 9.f, 0.f), 30.f, FVector(46.f, 30.f, 146.f), FVector(0.3f, 0.2f, -0.94f), FVector(0.9f, 0.3f, 0.3f), FVector(6.f, 6.f, 38.f), FVector(6.f, 10.f, -38.f), FVector(900.f, 600.f, 60.f) },
	};
	/** The aim of the drive that was measured, in degrees off straight. */
	constexpr float CoverAngle = 38.f;

	FBatting FromKey(const FDriveKey& From)
	{
		FBatting Key;
		Key.Body = Planted();
		Key.Body.Hips = From.Hips;
		Key.Body.HipTurn = From.HipTurn;
		Key.Body.Lean = From.Lean;
		Key.Body.Twist = From.Twist;
		Key.Body.Tilt = From.Tilt;
		Key.Body.RightFoot = FVector(-20.f, 0.f, 0.f);
		Key.Body.RightHeel = From.BackHeel;
		Key.Body.LeftFoot = From.FrontFoot;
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
		const FVector Middle(20.f, 10.f, 0.f);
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
		FBatting Key = DriveAt(0.16f);
		const FVector Line = TurnAbout(FVector(1.f, 0.f, 0.f), Angle * 0.6f);
		Key.Body.Hips = FVector(22.f, -5.f, -6.f);
		Key.Body.HipTurn = 46.f - Angle * 0.25f;
		Key.Body.Twist = 30.f - Angle * 0.25f;
		Key.Body.Lean = 4.f;
		Key.Body.Tilt = -6.f;
		Key.Body.LookAt = Line * 900.f + FVector(0.f, 0.f, 320.f);
		Key.Body.LeftElbow = FVector(34.f, 12.f, 16.f);
		Key.Body.RightElbow = FVector(-6.f, 34.f, -4.f);
		Key.Hands = FVector(32.f, 20.f, 160.f) + Line * 8.f;
		Key.Blade = FVector(-0.45f, -0.72f, -0.1f).GetSafeNormal();
		Key.Face = FVector(0.5f, -0.5f, 0.7f).GetSafeNormal();
		return Key;
	}
}

FBatting CricketPoses::BattingStance()
{
	return FromKey(Drive[0]);
}

FBatting CricketPoses::Backlift()
{
	return FromKey(Drive[1]);
}

FBatting CricketPoses::Shot(const FBatting& From, float Time, float Lead, float Angle, bool bLofted)
{
	if (Time < Lead)
	{
		const float Alpha = Time / Lead;
		return FBatting::Blend(From, DriveAt(FMath::Lerp(-0.24f, 0.f, Alpha)), Ease(0.f, 0.4f, Alpha));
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
