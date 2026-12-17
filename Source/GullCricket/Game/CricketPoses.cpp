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

FBatting CricketPoses::BattingStance()
{
	// Side-on, feet just wider than the shoulders, knees soft, back bent from the hips, and the head level and turned to the bowler.
	// The hands are together by the back hip, with the bat lifted behind.
	FBatting Key;
	Key.Body = Planted();
	Key.Body.Hips = FVector(0.f, -9.f, -9.f);
	Key.Body.RightFoot = FVector(-13.f, 0.f, 0.f);
	Key.Body.LeftFoot = FVector(13.f, 0.f, 0.f);
	Key.Body.KneesOut = 6.f;
	Key.Body.HipTurn = 4.f;
	Key.Body.Lean = 25.f;
	Key.Body.Twist = 12.f;
	Key.Body.LookAt = FVector(1500.f, 60.f, 170.f);
	Key.Body.Look = 1.f;
	Key.Body.RightElbow = FVector(-34.f, -14.f, -6.f);
	Key.Body.LeftElbow = FVector(26.f, 12.f, -18.f);
	Key.Hands = FVector(-13.f, 33.f, 96.f);
	Key.Blade = FVector(-0.72f, 0.12f, 0.5f).GetSafeNormal();
	Key.Face = FVector(0.15f, 0.95f, 0.1f);
	return Key;
}

namespace
{
	/** The bat at its highest, with the front foot on its way. */
	FBatting TopOfBacklift()
	{
		FBatting Key = CricketPoses::BattingStance();
		Key.Body.Hips = FVector(5.f, -7.f, -10.f);
		Key.Body.HipTurn = -14.f;
		Key.Body.Twist = -16.f;
		Key.Body.LeftFoot = FVector(30.f, 2.f, 7.f);
		Key.Hands = FVector(-27.f, 26.f, 116.f);
		Key.Blade = FVector(-0.5f, 0.05f, 0.86f).GetSafeNormal();
		return Key;
	}

	/** Front foot planted towards the ball, weight over the bent front knee, back heel up, and the bat coming down straight. */
	FBatting Contact(float Angle, bool bLofted)
	{
		FBatting Key = CricketPoses::BattingStance();
		Key.Body.Hips = bLofted ? FVector(14.f, -5.f, -14.f) : FVector(25.f, -2.f, -20.f);
		Key.Body.HipTurn = 16.f;
		Key.Body.LeftFoot = FVector(bLofted ? 46.f : 58.f, 12.f, 0.f);
		Key.Body.RightFoot = FVector(-13.f, 0.f, 0.f);
		Key.Body.RightHeel = bLofted ? 12.f : 32.f;
		Key.Body.Lean = bLofted ? 16.f : 30.f;
		Key.Body.Tilt = bLofted ? 0.f : 10.f;
		Key.Body.Twist = 8.f - Angle * 0.12f;
		Key.Body.LookAt = FVector(60.f, 70.f, 20.f);
		Key.Body.Look = 0.85f;
		// The front elbow is high, which keeps the bat straight.
		Key.Body.LeftElbow = FVector(26.f, 26.f, 10.f);
		Key.Body.RightElbow = FVector(-18.f, -6.f, -34.f);
		Key.Hands = FVector(31.f, 47.f, bLofted ? 90.f : 84.f);
		Key.Blade = FVector(bLofted ? 0.12f : -0.08f, 0.16f, -1.f).GetSafeNormal();
		Key.Face = TurnAbout(FVector(1.f, 0.f, bLofted ? 0.25f : -0.08f), Angle * 0.5f);
		return Key;
	}

	/** Arms long, with the bat swinging up through the line of the shot. */
	FBatting Through(float Angle, bool bLofted)
	{
		FBatting Key = Contact(Angle, bLofted);
		const FVector Line = TurnAbout(FVector(1.f, 0.f, 0.f), Angle * 0.6f);
		Key.Body.HipTurn = 34.f - Angle * 0.2f;
		Key.Body.Twist = 22.f - Angle * 0.22f;
		Key.Body.RightHeel = bLofted ? 30.f : 45.f;
		Key.Body.LookAt = Line * 500.f + FVector(0.f, 0.f, 90.f);
		Key.Hands = FVector(22.f, 30.f, 0.f) + Line * 30.f + FVector(0.f, 0.f, bLofted ? 132.f : 118.f);
		Key.Blade = (Line * 0.9f + FVector(0.f, 0.f, bLofted ? 0.6f : 0.25f)).GetSafeNormal();
		Key.Face = (FVector(0.f, 0.f, 1.f) - Line * 0.3f).GetSafeNormal();
		return Key;
	}

	/** Hands high in front of the head, elbows up, and the bat over the front shoulder. */
	FBatting Finish(float Angle, bool bLofted)
	{
		FBatting Key = Through(Angle, bLofted);
		const FVector Line = TurnAbout(FVector(1.f, 0.f, 0.f), Angle * 0.6f);
		Key.Body.HipTurn = 46.f - Angle * 0.25f;
		Key.Body.Twist = 30.f - Angle * 0.25f;
		Key.Body.Lean = bLofted ? 4.f : 16.f;
		Key.Body.LookAt = Line * 900.f + FVector(0.f, 0.f, bLofted ? 320.f : 130.f);
		Key.Body.LeftElbow = FVector(34.f, 12.f, 16.f);
		Key.Body.RightElbow = FVector(-6.f, 34.f, -4.f);
		Key.Hands = FVector(bLofted ? 24.f : 30.f, 16.f, bLofted ? 162.f : 152.f) + Line * 8.f;
		Key.Blade = FVector(-0.45f, -0.72f, bLofted ? -0.2f : 0.32f).GetSafeNormal();
		Key.Face = FVector(0.5f, -0.5f, 0.7f).GetSafeNormal();
		return Key;
	}
}

FBatting CricketPoses::Shot(float Time, float Lead, float Angle, bool bLofted)
{
	const float Top = Lead * 0.45f;
	if (Time < Top)
	{
		return FBatting::Blend(BattingStance(), TopOfBacklift(), Ease(0.f, Top, Time));
	}
	if (Time < Lead)
	{
		// Faster as it comes down, like a real swing.
		const float Alpha = (Time - Top) / (Lead - Top);
		return FBatting::Blend(TopOfBacklift(), Contact(Angle, bLofted), Alpha * Alpha);
	}
	const float After = Time - Lead;
	if (After < 0.1f)
	{
		return FBatting::Blend(Contact(Angle, bLofted), Through(Angle, bLofted), After / 0.1f);
	}
	return FBatting::Blend(Through(Angle, bLofted), Finish(Angle, bLofted), Ease(0.1f, 0.34f, After));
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
