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
		/** 1 for the right, and -1 for the left. */
		double Sign;

		/** Fingers count from the thumb, 0, to the little finger, 4. Joints count from the knuckle, 0. */
		FString Finger(int32 Index, int32 Joint) const
		{
			return FString::Printf(TEXT("Bip01-%s-Finger%d%s"), Sign > 0.0 ? TEXT("R") : TEXT("L"), Index, Joint == 0 ? TEXT("") : Joint == 1 ? TEXT("1") : TEXT("2"));
		}
	};
	const FSide RightSide = { TEXT("Bip01-R-Thigh"), TEXT("Bip01-R-Calf"), TEXT("Bip01-R-Foot"), TEXT("Bip01-R-UpperArm"), TEXT("Bip01-R-Forearm"), TEXT("Bip01-R-Hand"), 1.0 };
	const FSide LeftSide = { TEXT("Bip01-L-Thigh"), TEXT("Bip01-L-Calf"), TEXT("Bip01-L-Foot"), TEXT("Bip01-L-UpperArm"), TEXT("Bip01-L-Forearm"), TEXT("Bip01-L-Hand"), -1.0 };
	const TCHAR* const PelvisBone = TEXT("Bip01-Pelvis");
	const TCHAR* const NeckBone = TEXT("Bip01-Neck");
	const TCHAR* const HeadBone = TEXT("Bip01-Head");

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
			OutFingers = (Place(Side.Finger(2, 0)) - Place(Side.Hand)).GetSafeNormal();
			const FVector Knuckles = Place(Side.Finger(1, 0)) - Place(Side.Finger(4, 0));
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
			const float Joints[] = { 58.f, 72.f, 44.f };
			for (int32 Finger = 1; Finger <= 4; ++Finger)
			{
				for (int32 Joint = 0; Joint < 3; ++Joint)
				{
					Turn(Side.Finger(Finger, Joint), Degrees(Axis, Joints[Joint] * Amount));
				}
			}
			// The thumb comes across to meet the fingers.
			Turn(Side.Finger(0, 1), Degrees(Axis, 30.f * Amount));
			Turn(Side.Finger(0, 2), Degrees(Axis, 35.f * Amount));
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

		/** How a bone is turned when the body stands in its modelled pose. */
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

	// The animations were fitted to one person. Everyone else keeps the lengths of their own bones, and their own face.
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const int32 PelvisIndex = Bones.GetPoseBoneIndexForBoneName(PelvisBone);
	const FCompactPoseBoneIndex PelvisPose = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PelvisIndex));
	for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
	{
		if (Bone > PelvisPose)
		{
			Output.Pose[Bone].SetTranslation(Output.Pose.GetRefPose(Bone).GetTranslation());
		}
	}
	// The jog moves the root along, but the game decides where everyone is.
	Output.Pose[FCompactPoseBoneIndex(0)] = FTransform(FRotator(0.f, 90.f, 0.f));

	// The idle stands at ease with one foot back. Cricket poses start from standing square instead, and take only the arms from it.
	const float Square = FMath::Clamp(Pose.Planted, 0.f, 1.f) * (1.f - FMath::Clamp(Pose.Run, 0.f, 1.f));
	if (Square > 0.f)
	{
		const FReferenceSkeleton& Skeleton = Bones.GetReferenceSkeleton();
		for (const TCHAR* Name : { PelvisBone, TEXT("Bip01-Spine"), TEXT("Bip01-Spine1"), TEXT("Bip01-Spine2"), RightSide.Thigh, RightSide.Calf, RightSide.Foot, LeftSide.Thigh, LeftSide.Calf, LeftSide.Foot })
		{
			const FCompactPoseBoneIndex Bone = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Name)));
			FTransform Standing = Output.Pose.GetRefPose(Bone);
			if (Bone == PelvisPose)
			{
				Standing = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Skeleton.FindBoneIndex(Name)).GetRelativeTransform(Output.Pose[FCompactPoseBoneIndex(0)]);
			}
			Output.Pose[Bone].BlendWith(Standing, Square);
		}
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
	const FCompactPoseBoneIndex Pelvis = Body.Find(PelvisBone);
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
	const float Breath = FMath::Sin(Time * 1.7f) * 0.8f;
	const FQuat Facing = Degrees(Up, -Pose.HipTurn);
	const FVector Sideways = Facing.RotateVector(Right);
	const FVector Ahead = Facing.RotateVector(Front);
	const FQuat Bend = Degrees(Up, -Pose.Twist / 3.f) * Degrees(Ahead, Pose.Tilt / 3.f) * Degrees(Sideways, (Pose.Lean + Breath) / 3.f);
	for (const TCHAR* Bone : { TEXT("Bip01-Spine"), TEXT("Bip01-Spine1"), TEXT("Bip01-Spine2") })
	{
		Body.Turn(Bone, Bend);
	}

	// Eyes on the ball. The neck does part of the work, and neither turns further than a person can.
	if (Pose.Look > 0.f)
	{
		const FVector LocalFace = Body.ReferenceRotation(HeadBone).UnrotateVector(Front);
		for (const TPair<const TCHAR*, float>& Part : { TPair<const TCHAR*, float>(NeckBone, 0.5f), TPair<const TCHAR*, float>(HeadBone, 1.f) })
		{
			const FTransform Head = Body.Get(Body.Find(HeadBone));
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
		Body.Reach(RightSide.UpperArm, RightSide.LowerArm, RightSide.Hand, Shoulder + Direction.GetSafeNormal() * 54.5, Sideways * 30.0, Pose.ArmStraight);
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
