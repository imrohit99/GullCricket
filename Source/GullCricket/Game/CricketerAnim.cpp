#include "Game/CricketerAnim.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "TwoBoneIK.h"

FCricketerPose FCricketerPose::Blend(const FCricketerPose& A, const FCricketerPose& B, float Alpha)
{
	const float T = FMath::Clamp(Alpha, 0.f, 1.f);
	FCricketerPose Out;
	Out.Run = FMath::Lerp(A.Run, B.Run, T);
	Out.Hips = FMath::Lerp(A.Hips, B.Hips, T);
	Out.HipTurn = FMath::Lerp(A.HipTurn, B.HipTurn, T);
	Out.Planted = FMath::Lerp(A.Planted, B.Planted, T);
	Out.RightFoot = FMath::Lerp(A.RightFoot, B.RightFoot, T);
	Out.LeftFoot = FMath::Lerp(A.LeftFoot, B.LeftFoot, T);
	Out.RightHeel = FMath::Lerp(A.RightHeel, B.RightHeel, T);
	Out.LeftHeel = FMath::Lerp(A.LeftHeel, B.LeftHeel, T);
	Out.KneesOut = FMath::Lerp(A.KneesOut, B.KneesOut, T);
	Out.Lean = FMath::Lerp(A.Lean, B.Lean, T);
	Out.Twist = FMath::Lerp(A.Twist, B.Twist, T);
	Out.Tilt = FMath::Lerp(A.Tilt, B.Tilt, T);
	Out.LookAt = FMath::Lerp(A.LookAt, B.LookAt, T);
	Out.Look = FMath::Lerp(A.Look, B.Look, T);
	Out.RightHand = FMath::Lerp(A.RightHand, B.RightHand, T);
	Out.LeftHand = FMath::Lerp(A.LeftHand, B.LeftHand, T);
	Out.RightReach = FMath::Lerp(A.RightReach, B.RightReach, T);
	Out.LeftReach = FMath::Lerp(A.LeftReach, B.LeftReach, T);
	Out.RightElbow = FMath::Lerp(A.RightElbow, B.RightElbow, T);
	Out.LeftElbow = FMath::Lerp(A.LeftElbow, B.LeftElbow, T);
	Out.RightCurl = FMath::Lerp(A.RightCurl, B.RightCurl, T);
	Out.LeftCurl = FMath::Lerp(A.LeftCurl, B.LeftCurl, T);
	Out.ArmAngle = FMath::Lerp(A.ArmAngle, B.ArmAngle, T);
	Out.ArmStraight = FMath::Lerp(A.ArmStraight, B.ArmStraight, T);
	Out.GripAxis = FMath::Lerp(A.GripAxis, B.GripAxis, T).GetSafeNormal();
	Out.RightGrip = FMath::Lerp(A.RightGrip, B.RightGrip, T);
	Out.LeftGrip = FMath::Lerp(A.LeftGrip, B.LeftGrip, T);
	return Out;
}

void FCricketerAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const UCricketerAnim* Anim = CastChecked<UCricketerAnim>(InAnimInstance);
	Pose = Anim->Pose;
	Idle = Anim->Idle;
	Jog = Anim->Jog;
	Time = Time == 0.f ? Anim->StartTime : Time + DeltaSeconds;
	JogTime = Pose.Run > 0.f ? JogTime + DeltaSeconds * 1.25f : 0.f;
}

namespace
{
	const FVector Right(-1.0, 0.0, 0.0);
	const FVector Front(0.0, 1.0, 0.0);
	const FVector Up(0.0, 0.0, 1.0);

	FQuat Degrees(const FVector& Axis, float Angle)
	{
		return FQuat(Axis, FMath::DegreesToRadians(Angle));
	}

	/** The names of one side of the body. */
	struct FSide
	{
		const TCHAR* Thigh;
		const TCHAR* Calf;
		const TCHAR* Foot;
		const TCHAR* UpperArm;
		const TCHAR* LowerArm;
		const TCHAR* Hand;
		const TCHAR* Suffix;
		/** 1 for the right, and -1 for the left. */
		double Sign;
	};
	const FSide RightSide = { TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), TEXT("_r"), 1.0 };
	const FSide LeftSide = { TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("_l"), -1.0 };

	/** Editing of one evaluated pose, in the mesh's own space. */
	class FBody
	{
	public:
		explicit FBody(FPoseContext& InOutput) : Output(InOutput), Bones(InOutput.Pose.GetBoneContainer())
		{
			Space.InitPose(Output.Pose);
		}

		FCompactPoseBoneIndex Find(const FString& Name) const
		{
			const int32 Index = Bones.GetPoseBoneIndexForBoneName(FName(*Name));
			return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
		}

		FTransform Get(FCompactPoseBoneIndex Bone) { return Space.GetComponentSpaceTransform(Bone); }
		FVector Place(const FString& Name)
		{
			const FCompactPoseBoneIndex Bone = Find(Name);
			return Bone.IsValid() ? Get(Bone).GetLocation() : FVector::ZeroVector;
		}

		void Set(FCompactPoseBoneIndex Bone, const FTransform& Transform)
		{
			const FBoneTransform Change(Bone, Transform);
			Space.SafeSetCSBoneTransforms(MakeArrayView(&Change, 1));
		}

		/** Turns a bone, and everything below it, about its own joint. */
		void Turn(const FString& Name, const FQuat& Rotation)
		{
			const FCompactPoseBoneIndex Bone = Find(Name);
			if (Bone.IsValid())
			{
				FTransform Transform = Get(Bone);
				Transform.SetRotation((Rotation * Transform.GetRotation()).GetNormalized());
				Set(Bone, Transform);
			}
		}

		/** Bends a limb so its end reaches a point. The end keeps its own rotation. */
		void Reach(const TCHAR* Root, const TCHAR* Joint, const TCHAR* End, const FVector& Target, const FVector& BendTowards, float Weight)
		{
			const FCompactPoseBoneIndex RootBone = Find(Root);
			const FCompactPoseBoneIndex JointBone = Find(Joint);
			const FCompactPoseBoneIndex EndBone = Find(End);
			if (Weight <= 0.f || !RootBone.IsValid() || !JointBone.IsValid() || !EndBone.IsValid())
			{
				return;
			}
			FTransform A = Get(RootBone);
			FTransform B = Get(JointBone);
			FTransform C = Get(EndBone);
			const FVector Goal = FMath::Lerp(C.GetLocation(), Target, FMath::Min(Weight, 1.f));
			const FVector Bend = (A.GetLocation() + Goal) * 0.5 + BendTowards;
			AnimationCore::SolveTwoBoneIK(A, B, C, Bend, Goal, false, 1.0, 1.0);
			Set(RootBone, A);
			Set(JointBone, B);
			Set(EndBone, C);
		}

		/** Which way the hand points: along the fingers, from the little finger to the index, and out of the palm. */
		void HandAxes(const FSide& Side, FVector& OutFingers, FVector& OutAcross, FVector& OutPalm)
		{
			const FString Suffix(Side.Suffix);
			OutFingers = (Place(TEXT("middle_01") + Suffix) - Place(Side.Hand)).GetSafeNormal();
			const FVector Knuckles = Place(TEXT("index_01") + Suffix) - Place(TEXT("pinky_01") + Suffix);
			OutAcross = (Knuckles - OutFingers * (Knuckles | OutFingers)).GetSafeNormal();
			OutPalm = (OutFingers ^ OutAcross) * Side.Sign;
		}

		/** Closes the fingers. 1 is a fist. */
		void Curl(const FSide& Side, float Amount)
		{
			FVector Fingers;
			FVector Across;
			FVector Palm;
			HandAxes(Side, Fingers, Across, Palm);
			const FVector Axis = (Fingers ^ Palm).GetSafeNormal();
			const FString Suffix(Side.Suffix);
			const float Joints[] = { 58.f, 72.f, 44.f };
			for (const TCHAR* Finger : { TEXT("index_0"), TEXT("middle_0"), TEXT("ring_0"), TEXT("pinky_0") })
			{
				for (int32 Joint = 0; Joint < 3; ++Joint)
				{
					Turn(FString::Printf(TEXT("%s%d%s"), Finger, Joint + 1, *Suffix), Degrees(Axis, Joints[Joint] * Amount));
				}
			}
			// The thumb comes across to meet the fingers.
			Turn(TEXT("thumb_02") + Suffix, Degrees(Axis, 30.f * Amount));
			Turn(TEXT("thumb_03") + Suffix, Degrees(Axis, 35.f * Amount));
		}

		/** Closes a hand round a handle at this point. The index finger is on the side nearer the blade, as on any bat or hammer. */
		void Grip(const FSide& Side, const FVector& Point, const FVector& TowardsBlade, const FVector& Elbow, float Weight)
		{
			if (Weight <= 0.f)
			{
				return;
			}
			// The fingers wrap round from the side the arm comes from.
			const FVector Shoulder = Place(Side.UpperArm);
			FVector WantFingers = Point - Shoulder;
			WantFingers = (WantFingers - TowardsBlade * (WantFingers | TowardsBlade)).GetSafeNormal();
			const FVector WantPalm = (WantFingers ^ TowardsBlade) * Side.Sign;
			Reach(Side.UpperArm, Side.LowerArm, Side.Hand, Point - WantFingers * 7.5 - WantPalm * 2.6, Elbow, Weight);

			FVector Fingers;
			FVector Across;
			FVector Palm;
			HandAxes(Side, Fingers, Across, Palm);
			const FQuat Now = FRotationMatrix::MakeFromXY(Fingers, Across).ToQuat();
			const FQuat Wanted = FRotationMatrix::MakeFromXY(WantFingers, TowardsBlade).ToQuat();
			Turn(Side.Hand, FQuat::Slerp(FQuat::Identity, Wanted * Now.Inverse(), FMath::Min(Weight, 1.f)));
		}

		void Finish()
		{
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(Space, Output.Pose);
			Output.Pose.NormalizeRotations();
		}

		/** How a bone is turned when the mannequin stands in its modelled pose. */
		FQuat ReferenceRotation(const TCHAR* Name) const
		{
			const FReferenceSkeleton& Skeleton = Bones.GetReferenceSkeleton();
			const int32 Index = Skeleton.FindBoneIndex(FName(Name));
			return Index == INDEX_NONE ? FQuat::Identity : FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Index).GetRotation();
		}

	private:
		FPoseContext& Output;
		const FBoneContainer& Bones;
		FCSPose<FCompactPose> Space;
	};
}

bool FCricketerAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Idle || !Jog)
	{
		Output.ResetToRefPose();
		return true;
	}

	auto Sample = [](const UAnimSequence& Sequence, float At, FPoseContext& Into)
	{
		FAnimationPoseData Data(Into);
		Sequence.GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(FMath::Fmod(At, Sequence.GetPlayLength())), false));
	};
	Sample(*Idle, Time, Output);
	if (Pose.Run > 0.01f)
	{
		FPoseContext Running(Output);
		Sample(*Jog, JogTime, Running);
		FPoseContext Standing(Output);
		Standing = Output;
		FAnimationPoseData Result(Output);
		const FAnimationPoseData RunData(Running);
		const FAnimationPoseData StandData(Standing);
		FAnimationRuntime::BlendTwoPosesTogether(RunData, StandData, FMath::Min(Pose.Run, 1.f), Result);
	}

	FBody Body(Output);

	// Feet first, while they are still where the animation put them.
	struct FFootPlan
	{
		const FSide& Side;
		FTransform Planned;
	};
	FFootPlan Feet[] = { { RightSide, Body.Get(Body.Find(RightSide.Foot)) }, { LeftSide, Body.Get(Body.Find(LeftSide.Foot)) } };
	for (FFootPlan& Foot : Feet)
	{
		const bool bRight = Foot.Side.Sign > 0.0;
		const float Heel = bRight ? Pose.RightHeel : Pose.LeftHeel;
		// Standing up on the toes lifts the ankle and tips the foot forwards.
		Foot.Planned.AddToTranslation((bRight ? Pose.RightFoot : Pose.LeftFoot) + Up * (FMath::Sin(FMath::DegreesToRadians(Heel)) * 15.0));
		Foot.Planned.SetRotation(Degrees(Right, Heel) * Foot.Planned.GetRotation());
	}

	// Hips, then the legs to match.
	const FCompactPoseBoneIndex Pelvis = Body.Find(TEXT("pelvis"));
	FTransform Hips = Body.Get(Pelvis);
	Hips.AddToTranslation(Pose.Hips);
	Hips.SetRotation(Degrees(Up, -Pose.HipTurn) * Hips.GetRotation());
	Body.Set(Pelvis, Hips);
	if (Pose.Planted > 0.f)
	{
		for (const FFootPlan& Foot : Feet)
		{
			const FVector Knee = Front * 60.0 + Right * (Foot.Side.Sign * Pose.KneesOut);
			Body.Reach(Foot.Side.Thigh, Foot.Side.Calf, Foot.Side.Foot, Foot.Planned.GetLocation(), Knee, Pose.Planted);
			const FCompactPoseBoneIndex Ankle = Body.Find(Foot.Side.Foot);
			FTransform Flat = Body.Get(Ankle);
			Flat.SetRotation(FQuat::Slerp(Flat.GetRotation(), Foot.Planned.GetRotation(), FMath::Min(Pose.Planted, 1.f)));
			Body.Set(Ankle, Flat);
		}
	}

	// The back bends a little at each of three places, so it curves. It bends about the hips' own axes.
	const FQuat Facing = Degrees(Up, -Pose.HipTurn);
	const FVector Sideways = Facing.RotateVector(Right);
	const FVector Ahead = Facing.RotateVector(Front);
	const FQuat Bend = Degrees(Up, -Pose.Twist / 3.f) * Degrees(Ahead, Pose.Tilt / 3.f) * Degrees(Sideways, Pose.Lean / 3.f);
	for (const TCHAR* Bone : { TEXT("spine_01"), TEXT("spine_03"), TEXT("spine_05") })
	{
		Body.Turn(Bone, Bend);
	}

	// Eyes on the ball. The neck does part of the work, and neither turns further than a person can.
	if (Pose.Look > 0.f)
	{
		const FVector LocalFace = Body.ReferenceRotation(TEXT("head")).UnrotateVector(Front);
		for (const TPair<const TCHAR*, float>& Part : { TPair<const TCHAR*, float>(TEXT("neck_01"), 0.5f), TPair<const TCHAR*, float>(TEXT("head"), 1.f) })
		{
			const FTransform Head = Body.Get(Body.Find(TEXT("head")));
			const FVector Face = Head.GetRotation().RotateVector(LocalFace);
			const FVector Wanted = (Pose.LookAt - Head.GetLocation()).GetSafeNormal();
			FVector Axis;
			float Angle = 0.f;
			FQuat::FindBetweenNormals(Face, Wanted).ToAxisAndAngle(Axis, Angle);
			Body.Turn(Part.Key, FQuat(Axis, FMath::Min(Angle * Part.Value, 1.15f) * Pose.Look));
		}
	}

	if (Pose.ArmStraight > 0.f)
	{
		const FVector Shoulder = Body.Place(RightSide.UpperArm);
		const float Angle = FMath::DegreesToRadians(Pose.ArmAngle);
		const FVector Direction = Ahead * FMath::Sin(Angle) - Up * FMath::Cos(Angle) + Sideways * 0.1;
		Body.Reach(RightSide.UpperArm, RightSide.LowerArm, RightSide.Hand, Shoulder + Direction.GetSafeNormal() * 56.0, Sideways * 30.0, Pose.ArmStraight);
	}
	Body.Reach(RightSide.UpperArm, RightSide.LowerArm, RightSide.Hand, Pose.RightHand, Pose.RightElbow, Pose.RightReach);
	Body.Reach(LeftSide.UpperArm, LeftSide.LowerArm, LeftSide.Hand, Pose.LeftHand, Pose.LeftElbow, Pose.LeftReach);
	Body.Grip(RightSide, Pose.RightHand, Pose.GripAxis, Pose.RightElbow, Pose.RightGrip);
	Body.Grip(LeftSide, Pose.LeftHand, Pose.GripAxis, Pose.LeftElbow, Pose.LeftGrip);
	Body.Curl(RightSide, FMath::Max(Pose.RightCurl, Pose.RightGrip * 0.95f));
	Body.Curl(LeftSide, FMath::Max(Pose.LeftCurl, Pose.LeftGrip * 0.95f));
	Body.Finish();
	return true;
}
