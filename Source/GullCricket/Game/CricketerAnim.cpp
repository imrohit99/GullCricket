#include "Game/CricketerAnim.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "TwoBoneIK.h"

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
	/** Component-space editing of one evaluated pose. */
	class FBody
	{
	public:
		explicit FBody(FPoseContext& InOutput) : Output(InOutput), Bones(InOutput.Pose.GetBoneContainer())
		{
			Space.InitPose(Output.Pose);
		}

		FCompactPoseBoneIndex Find(const TCHAR* Name) const
		{
			const int32 Index = Bones.GetReferenceSkeleton().FindBoneIndex(FName(Name));
			return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(FName(Name))));
		}

		FTransform Get(FCompactPoseBoneIndex Bone) { return Space.GetComponentSpaceTransform(Bone); }

		void Set(FCompactPoseBoneIndex Bone, const FTransform& Transform)
		{
			const FBoneTransform Change(Bone, Transform);
			Space.SafeSetCSBoneTransforms(MakeArrayView(&Change, 1));
		}

		/** Turns a bone, and everything below it, about its own joint. */
		void Turn(FCompactPoseBoneIndex Bone, const FQuat& Rotation)
		{
			if (Bone.IsValid())
			{
				FTransform Transform = Get(Bone);
				Transform.SetRotation((Rotation * Transform.GetRotation()).GetNormalized());
				Set(Bone, Transform);
			}
		}

		/** Bends a limb so its end reaches a point. */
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
			const FVector Goal = FMath::Lerp(C.GetLocation(), Target, Weight);
			const FVector Bend = (A.GetLocation() + Goal) * 0.5 + BendTowards;
			AnimationCore::SolveTwoBoneIK(A, B, C, Bend, Goal, false, 1.0, 1.0);
			Set(RootBone, A);
			Set(JointBone, B);
			Set(EndBone, C);
		}

		void Finish()
		{
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(Space, Output.Pose);
			Output.Pose.NormalizeRotations();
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
	const FVector Right(-1.0, 0.0, 0.0);
	const FVector Forward(0.0, 1.0, 0.0);

	// Sink the hips, keeping the feet where the animation put them.
	const FVector RightFoot = Body.Get(Body.Find(TEXT("foot_r"))).GetLocation() + Right * Pose.Stance;
	const FVector LeftFoot = Body.Get(Body.Find(TEXT("foot_l"))).GetLocation() - Right * Pose.Stance;
	const FCompactPoseBoneIndex Pelvis = Body.Find(TEXT("pelvis"));
	if (Pose.Crouch > 0.1f)
	{
		FTransform Hips = Body.Get(Pelvis);
		// The hips go back a little as they go down, which keeps the weight over the feet.
		Hips.AddToTranslation(FVector(0.0, -0.3 * Pose.Crouch, -Pose.Crouch));
		Body.Set(Pelvis, Hips);
	}
	if (Pose.Crouch > 0.1f || Pose.Stance > 0.1f)
	{
		Body.Reach(TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), RightFoot, Forward * 60.0 + Right * 12.0, 1.f);
		Body.Reach(TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), LeftFoot, Forward * 60.0 - Right * 12.0, 1.f);
	}

	// Bend the back in two places, so it curves.
	const FQuat Bend = FQuat(Right, FMath::DegreesToRadians(-Pose.Lean * 0.5)) * FQuat(Forward, FMath::DegreesToRadians(Pose.Tilt * 0.5)) * FQuat(FVector::UpVector, FMath::DegreesToRadians(-Pose.Twist * 0.5));
	Body.Turn(Body.Find(TEXT("spine_01")), Bend);
	Body.Turn(Body.Find(TEXT("spine_03")), Bend);
	Body.Turn(Body.Find(TEXT("head")), FQuat(FVector::UpVector, FMath::DegreesToRadians(-Pose.HeadTurn)) * FQuat(Right, FMath::DegreesToRadians(Pose.Lean * 0.7)));

	if (Pose.ArmStraight > 0.f)
	{
		const FVector Shoulder = Body.Get(Body.Find(TEXT("upperarm_r"))).GetLocation();
		const float Angle = FMath::DegreesToRadians(Pose.ArmAngle);
		const FVector Direction = Forward * FMath::Sin(Angle) - FVector::UpVector * FMath::Cos(Angle) + Right * 0.12;
		Body.Reach(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), Shoulder + Direction.GetSafeNormal() * 54.0, Right * 30.0, Pose.ArmStraight);
	}
	Body.Reach(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), Pose.RightHand, Right * 35.0 - FVector::UpVector * 35.0, Pose.RightReach);
	Body.Reach(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), Pose.LeftHand, -Right * 35.0 - FVector::UpVector * 35.0, Pose.LeftReach);
	Body.Finish();
	return true;
}
