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
	Out.HipLean = FMath::Lerp(A.HipLean, B.HipLean, T);
	Out.Planted = FMath::Lerp(A.Planted, B.Planted, T);
	Out.RightFoot = FMath::Lerp(A.RightFoot, B.RightFoot, T);
	Out.LeftFoot = FMath::Lerp(A.LeftFoot, B.LeftFoot, T);
	Out.RightHeel = FMath::Lerp(A.RightHeel, B.RightHeel, T);
	Out.LeftHeel = FMath::Lerp(A.LeftHeel, B.LeftHeel, T);
	Out.RightTurn = FMath::Lerp(A.RightTurn, B.RightTurn, T);
	Out.LeftTurn = FMath::Lerp(A.LeftTurn, B.LeftTurn, T);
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
	// About two turns a second, and never stuck at a standstill.
	GripTurn = FMath::Max(12.0 * DeltaSeconds, 0.02);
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
		const TCHAR* Clavicle;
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
	const FSide RightSide = { TEXT("Bip01-R-Clavicle"), TEXT("Bip01-R-Thigh"), TEXT("Bip01-R-Calf"), TEXT("Bip01-R-Foot"), TEXT("Bip01-R-UpperArm"), TEXT("Bip01-R-Forearm"), TEXT("Bip01-R-Hand"), 1.0 };
	const FSide LeftSide = { TEXT("Bip01-L-Clavicle"), TEXT("Bip01-L-Thigh"), TEXT("Bip01-L-Calf"), TEXT("Bip01-L-Foot"), TEXT("Bip01-L-UpperArm"), TEXT("Bip01-L-Forearm"), TEXT("Bip01-L-Hand"), -1.0 };
	/** As far as joints go, in radians. Elbows and knees are kept to one direction by KeepHinge. */
	constexpr double MostFold = 2.6;
	constexpr double MostWristBend = 1.1;
	constexpr double MostWristTurn = 0.6;
	constexpr double MostAnkleTurn = 0.45;
	constexpr double MostAnkleBend = 0.95;
	constexpr double MostLookTurn = 1.5;

	const TCHAR* const PelvisBone = TEXT("Bip01-Pelvis");
	const TCHAR* const NeckBone = TEXT("Bip01-Neck");
	const TCHAR* const HeadBone = TEXT("Bip01-Head");
	const TCHAR* const ChestBone = TEXT("Bip01-Spine2");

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

		/** Bends a limb so its end reaches a point. The end keeps its place on the limb, as a relaxed hand or foot does. */
		/**
		 * Memory, when given, keeps which way the joint pointed last frame, and lets it turn at most MostTurn radians from there.
		 * Without it, a joint can flip to the other side in one frame when its hint lines up with the limb.
		 */
		void Reach(const TCHAR* Root, const TCHAR* Joint, const TCHAR* End, const FVector& Target, const FVector& InBendTowards, float Weight, FVector* Memory = nullptr, double MostTurn = 0.0)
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
			const FQuat Relaxed = B.GetRotation().Inverse() * C.GetRotation();
			FVector Goal = FMath::Lerp(C.GetLocation(), Target, FMath::Min(Weight, 1.f));
			// An elbow or knee folds to about 150 degrees and no further, so nothing comes closer than that allows.
			const double UpperLength = FVector::Dist(A.GetLocation(), B.GetLocation());
			const double LowerLength = FVector::Dist(B.GetLocation(), C.GetLocation());
			const double Closest = FMath::Sqrt(FMath::Square(UpperLength) + FMath::Square(LowerLength) - 2.0 * UpperLength * LowerLength * FMath::Cos(PI - MostFold));
			const FVector Out = Goal - A.GetLocation();
			Goal = A.GetLocation() + Out.GetSafeNormal() * FMath::Max(Out.Size(), Closest);
			FVector BendTowards = InBendTowards;
			if (Memory)
			{
				const FVector Line = (Goal - A.GetLocation()).GetSafeNormal();
				const FVector Wanted = (BendTowards - Line * (BendTowards | Line)).GetSafeNormal();
				const FVector Before = (*Memory - Line * (*Memory | Line)).GetSafeNormal();
				FVector Now = Wanted;
				if (!Wanted.IsNearlyZero() && !Before.IsNearlyZero())
				{
					const double Angle = FMath::Acos(FMath::Clamp(Before | Wanted, -1.0, 1.0));
					if (Angle > MostTurn)
					{
						const FVector Axis = (Before ^ Wanted).GetSafeNormal();
						Now = Axis.IsNearlyZero() ? Before : Before.RotateAngleAxisRad(MostTurn, Axis);
					}
				}
				else if (Wanted.IsNearlyZero())
				{
					Now = Before;
				}
				*Memory = Now;
				BendTowards = Now * BendTowards.Size();
			}
			const FVector Bend = (A.GetLocation() + Goal) * 0.5 + BendTowards;
			AnimationCore::SolveTwoBoneIK(A, B, C, Bend, Goal, false, 1.0, 1.0);
			KeepHinge(A, B, C);
			C.SetRotation((B.GetRotation() * Relaxed).GetNormalized());
			Set(RootBone, A);
			Set(JointBone, B);
			Set(EndBone, C);
		}

		/**
		 * Elbows and knees only bend about their own Z, with the bones along X. The solver above puts the joints in the right places
		 * but ignores that, so roll the upper bone until its hinge faces the bend, as a real shoulder or hip does.
		 */
		static void KeepHinge(FTransform& Upper, FTransform& Lower, const FTransform& End)
		{
			const FVector UpperLine = (Lower.GetLocation() - Upper.GetLocation()).GetSafeNormal();
			const FVector LowerLine = (End.GetLocation() - Lower.GetLocation()).GetSafeNormal();
			const FVector Bend = UpperLine ^ LowerLine;
			// A straight limb has no bend to face.
			const double Sharp = FMath::SmoothStep(0.05, 0.25, Bend.Size());
			if (Sharp > 0.0)
			{
				const FVector Hinge = Upper.GetRotation().GetAxisZ();
				const FVector Wanted = Bend.GetSafeNormal();
				const double Roll = FMath::Atan2((Hinge ^ Wanted) | UpperLine, Hinge | Wanted);
				Upper.SetRotation((FQuat(UpperLine, Roll * Sharp) * Upper.GetRotation()).GetNormalized());
			}
			Lower.SetRotation((FQuat::FindBetweenNormals(Upper.GetRotation().GetAxisX(), LowerLine) * Upper.GetRotation()).GetNormalized());
		}

		/** Lets the shoulder blade follow the hand, which is how an arm reaches high or far. */
		void Shrug(const FSide& Side, const FVector& Target, float Weight)
		{
			const FVector Root = Place(Side.Clavicle);
			const FVector Now = (Place(Side.UpperArm) - Root).GetSafeNormal();
			const FVector Towards = (Target - Root).GetSafeNormal();
			FVector Axis;
			float Angle = 0.f;
			FQuat::FindBetweenNormals(Now, Towards).ToAxisAndAngle(Axis, Angle);
			// Shoulders lift and come forwards much further than they drop.
			const float Share = FMath::Lerp(0.1f, 0.24f, FMath::SmoothStep(-0.15f, 0.15f, static_cast<float>(Towards.Z - Now.Z)));
			Turn(Side.Clavicle, FQuat(Axis, FMath::Min(Angle * Share, FMath::DegreesToRadians(22.f)) * FMath::Clamp(Weight, 0.f, 1.f)));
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

		/** How far a hand is bent and turned from lying straight along its forearm, in radians. */
		void WristStrain(const FSide& Side, const FQuat& Forearm, const FQuat& Hand, double& OutBend, double& OutTurn) const
		{
			const FQuat Standing = ReferenceRotation(Side.LowerArm).Inverse() * ReferenceRotation(Side.Hand);
			const FQuat Change = Forearm.Inverse() * Hand * Standing.Inverse();
			FQuat Swing;
			FQuat Twist;
			Change.ToSwingTwist(FVector::ForwardVector, Swing, Twist);
			OutBend = FMath::Acos(FMath::Clamp(Change.RotateVector(FVector::ForwardVector).X, -1.0, 1.0));
			OutTurn = FMath::UnwindRadians(2.0 * FMath::Atan2(Twist.X, Twist.W));
		}

		/**
		 * Closes a hand round a handle at this point. The index finger is on the side nearer the blade, as on any bat or hammer.
		 * A hand can hold a handle from any side, so this picks the side that is easiest on the wrist. Roll remembers it between frames.
		 */
		void Grip(const FSide& Side, const FVector& Point, const FVector& TowardsBlade, const FVector& Elbow, float Weight, double& Roll, double MostChange, FVector& ElbowWay)
		{
			if (Weight <= 0.f)
			{
				return;
			}
			const FTransform A = Get(Find(Side.UpperArm));
			const FTransform B = Get(Find(Side.LowerArm));
			const FTransform C = Get(Find(Side.Hand));
			FVector Fingers;
			FVector Across;
			FVector Palm;
			HandAxes(Side, Fingers, Across, Palm);
			const FQuat HandShape = FRotationMatrix::MakeFromXY(Fingers, Across).ToQuat().Inverse() * C.GetRotation();

			// Start from fingers pointing away from the shoulder.
			FVector Away = Point - A.GetLocation();
			Away = (Away - TowardsBlade * (Away | TowardsBlade)).GetSafeNormal();
			auto Place = [&](double Angle, FVector& OutWrist)
			{
				const FVector Along = FQuat(TowardsBlade, Angle).RotateVector(Away);
				OutWrist = Point - Along * 7.5 - (Along ^ TowardsBlade) * Side.Sign * 2.6;
				return FRotationMatrix::MakeFromXY(Along, TowardsBlade).ToQuat() * HandShape;
			};
			auto Strain = [&](double Angle)
			{
				FVector Wrist;
				const FQuat Hand = Place(Angle, Wrist);
				FTransform Upper = A;
				FTransform Lower = B;
				FTransform End = C;
				AnimationCore::SolveTwoBoneIK(Upper, Lower, End, (A.GetLocation() + Wrist) * 0.5 + Elbow, Wrist, false, 1.0, 1.0);
				KeepHinge(Upper, Lower, End);
				double Bend = 0.0;
				double Turn = 0.0;
				WristStrain(Side, Lower.GetRotation(), Hand, Bend, Turn);
				const double Missed = FVector::Dist(End.GetLocation(), Wrist);
				return FMath::Square(Bend / 0.9) + FMath::Square(Turn / 1.5) + Missed * 0.1 + FMath::Square(FMath::UnwindRadians(Angle - Roll) / 0.6);
			};
			double Best = Roll;
			double Least = Strain(Best);
			for (double Step = 0.5; Step > 0.02; Step *= 0.5)
			{
				for (const double Try : { Best - Step, Best + Step })
				{
					const double Cost = Strain(Try);
					if (Cost < Least)
					{
						Least = Cost;
						Best = Try;
					}
				}
			}
			// A hand cannot spin round the handle in an instant, so it turns towards the best grip over a few frames.
			Roll = FMath::UnwindRadians(Roll + FMath::Clamp(FMath::UnwindRadians(Best - Roll), -MostChange, MostChange));

			FVector Wrist;
			const FQuat Hand = Place(Roll, Wrist);
			Reach(Side.UpperArm, Side.LowerArm, Side.Hand, Wrist, Elbow, Weight, &ElbowWay, MostChange);
			FTransform Held = Get(Find(Side.Hand));
			Held.SetRotation(FQuat::Slerp(Held.GetRotation(), Hand, FMath::Min(Weight, 1.f)));
			Set(Find(Side.Hand), Held);
		}

		/** Turning the palm happens along the whole forearm, and a wrist only bends so far. */
		void EaseWrist(const FSide& Side)
		{
			const FCompactPoseBoneIndex Arm = Find(Side.LowerArm);
			const FCompactPoseBoneIndex Wrist = Find(Side.Hand);
			FTransform Hand = Get(Wrist);
			FTransform Forearm = Get(Arm);
			double Bend = 0.0;
			double Turn = 0.0;
			WristStrain(Side, Forearm.GetRotation(), Hand.GetRotation(), Bend, Turn);
			Forearm.SetRotation((Forearm.GetRotation() * FQuat(FVector::ForwardVector, FMath::Clamp(Turn * 0.65, -1.4, 1.4))).GetNormalized());
			WristStrain(Side, Forearm.GetRotation(), Hand.GetRotation(), Bend, Turn);
			const double Allowed = FMath::Min(Bend > 0.0 ? MostWristBend / Bend : 1.0, FMath::Abs(Turn) > 0.0 ? MostWristTurn / FMath::Abs(Turn) : 1.0);
			if (Allowed < 1.0)
			{
				const FQuat Straight = Forearm.GetRotation() * ReferenceRotation(Side.LowerArm).Inverse() * ReferenceRotation(Side.Hand);
				Hand.SetRotation(FQuat::Slerp(Straight, Hand.GetRotation(), Allowed));
			}
			Set(Arm, Forearm);
			Set(Wrist, Hand);
		}

		/** Turns a planted foot out just enough to spare the ankle. */
		void EaseAnkle(const FSide& Side)
		{
			const FCompactPoseBoneIndex Ankle = Find(Side.Foot);
			const FQuat Shin = Get(Find(Side.Calf)).GetRotation();
			FTransform Foot = Get(Ankle);
			const FQuat Standing = ReferenceRotation(Side.Calf).Inverse() * ReferenceRotation(Side.Foot);
			FQuat Swing;
			FQuat Twist;
			(Shin.Inverse() * Foot.GetRotation() * Standing.Inverse()).ToSwingTwist(FVector::ForwardVector, Swing, Twist);
			const double Turned = FMath::UnwindRadians(2.0 * FMath::Atan2(Twist.X, Twist.W));
			const double Excess = Turned - FMath::Clamp(Turned, -MostAnkleTurn, MostAnkleTurn);
			// The shin points down, so turning about it is turning the other way about up.
			const double Sense = Shin.GetAxisX().Z < 0.0 ? 1.0 : -1.0;
			Foot.SetRotation((FQuat(Up, Excess * Sense) * Foot.GetRotation()).GetNormalized());
			// Turning about up is not quite turning about a slanted shin, so check again, and let the sole lift if the ankle bends too far.
			const FQuat Straight = Shin * Standing;
			(Shin.Inverse() * Foot.GetRotation() * Standing.Inverse()).ToSwingTwist(FVector::ForwardVector, Swing, Twist);
			const double Twisted = FMath::Abs(FMath::UnwindRadians(2.0 * FMath::Atan2(Twist.X, Twist.W)));
			const double Bent = Swing.GetAngle() > PI ? 2.0 * PI - Swing.GetAngle() : Swing.GetAngle();
			const double Allowed = FMath::Min(Bent > MostAnkleBend ? MostAnkleBend / Bent : 1.0, Twisted > MostAnkleTurn * 1.3 ? MostAnkleTurn * 1.3 / Twisted : 1.0);
			if (Allowed < 1.0)
			{
				Foot.SetRotation(FQuat::Slerp(Straight, Foot.GetRotation(), Allowed).GetNormalized());
			}
			Set(Ankle, Foot);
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
		// Standing up on the toes lifts the ankle and tips the foot forwards. Rocking back on the heel hardly moves it.
		Foot.Planned.AddToTranslation((bRight ? Pose.RightFoot : Pose.LeftFoot) + Up * (FMath::Sin(FMath::DegreesToRadians(Heel)) * (Heel > 0.f ? 15.0 : 3.0)));
		const FQuat Toes = Degrees(Up, -0.7f * (bRight ? Pose.RightTurn : Pose.LeftTurn));
		Foot.Planned.SetRotation(Toes * Degrees(Right, Heel) * Foot.Planned.GetRotation());
	}

	// Hips, then the legs to match.
	const FCompactPoseBoneIndex Pelvis = Body.Find(PelvisBone);
	FTransform Hips = Body.Get(Pelvis);
	Hips.AddToTranslation(Pose.Hips);
	Hips.SetRotation(Degrees(Up, -Pose.HipTurn) * Degrees(Right, Pose.HipLean) * Hips.GetRotation());
	Body.Set(Pelvis, Hips);
	if (Pose.Planted > 0.f)
	{
		// Sink until both feet can be reached without locking a knee. Otherwise a planted foot would be dragged along the ground.
		double Sink = 0.0;
		for (const FFootPlan& Foot : Feet)
		{
			const FVector Root = Body.Place(Foot.Side.Thigh);
			const FVector Knee = Body.Place(Foot.Side.Calf);
			const double Longest = (FVector::Dist(Root, Knee) + FVector::Dist(Knee, Body.Place(Foot.Side.Foot))) * 0.985;
			const FVector Gap = Foot.Planned.GetLocation() - Root;
			const double Drop = FMath::Sqrt(FMath::Max(0.0, FMath::Square(Longest) - Gap.SizeSquared2D()));
			Sink = FMath::Max(Sink, -Gap.Z - Drop);
		}
		Hips.AddToTranslation(-Up * (FMath::Min(Sink, 30.0) * FMath::Min(Pose.Planted, 1.f) * (1.f - FMath::Clamp(Pose.Run, 0.f, 1.f))));
		Body.Set(Pelvis, Hips);
		for (const FFootPlan& Foot : Feet)
		{
			// Knees point between the feet and the hips.
			const FVector Knee = Degrees(Up, -Pose.HipTurn * 0.5f - (Foot.Side.Sign > 0.0 ? Pose.RightTurn : Pose.LeftTurn)).RotateVector(Front * 60.0 + Right * (Foot.Side.Sign * Pose.KneesOut));
			Body.Reach(Foot.Side.Thigh, Foot.Side.Calf, Foot.Side.Foot, Foot.Planned.GetLocation(), Knee, Pose.Planted);
			const FCompactPoseBoneIndex Ankle = Body.Find(Foot.Side.Foot);
			FTransform Flat = Body.Get(Ankle);
			Flat.SetRotation(FQuat::Slerp(Flat.GetRotation(), Foot.Planned.GetRotation(), FMath::Min(Pose.Planted, 1.f)));
			Body.Set(Ankle, Flat);
			Body.EaseAnkle(Foot.Side);
		}
	}

	// The back bends a little at each of three places, so it curves. It bends about the hips' own axes.
	const float Breath = FMath::Sin(Time * 1.7f) * 0.8f;
	const FQuat Facing = Degrees(Up, -Pose.HipTurn);
	const FVector Sideways = Facing.RotateVector(Right);
	const FVector Ahead = Facing.RotateVector(Front);
	const FQuat Bend = Degrees(Up, -Pose.Twist / 3.f) * Degrees(Ahead, Pose.Tilt / 3.f) * Degrees(Sideways, (Pose.Lean + Breath) / 3.f);
	// The thighs hang from the spine in this skeleton, so put the legs back afterwards or the feet would slide.
	TArray<TPair<FCompactPoseBoneIndex, FTransform>, TInlineAllocator<6>> Legs;
	for (const FSide* Side : { &RightSide, &LeftSide })
	{
		for (const TCHAR* Bone : { Side->Thigh, Side->Calf, Side->Foot })
		{
			const FCompactPoseBoneIndex Index = Body.Find(Bone);
			Legs.Emplace(Index, Body.Get(Index));
		}
	}
	for (const TCHAR* Bone : { TEXT("Bip01-Spine"), TEXT("Bip01-Spine1"), TEXT("Bip01-Spine2") })
	{
		Body.Turn(Bone, Bend);
	}
	for (const TPair<FCompactPoseBoneIndex, FTransform>& Leg : Legs)
	{
		Body.Set(Leg.Key, Leg.Value);
	}

	// Eyes on the ball. The neck does part of the work, and neither turns further than a person can.
	if (Pose.Look > 0.f)
	{
		const FVector LocalFace = Body.ReferenceRotation(HeadBone).UnrotateVector(Front);
		const FCompactPoseBoneIndex HeadIndex = Body.Find(HeadBone);
		const FVector ChestFront = Body.Get(Body.Find(ChestBone)).GetRotation().RotateVector(Body.ReferenceRotation(ChestBone).UnrotateVector(Front));
		const FVector Target = (Pose.LookAt - Body.Get(HeadIndex).GetLocation()).GetSafeNormal();
		FVector TurnAxis;
		float TurnAngle = 0.f;
		FQuat::FindBetweenNormals(ChestFront, Target).ToAxisAndAngle(TurnAxis, TurnAngle);
		const FVector Wanted = FQuat(TurnAxis, FMath::Min<double>(TurnAngle, MostLookTurn)).RotateVector(ChestFront);
		for (const TPair<const TCHAR*, float>& Part : { TPair<const TCHAR*, float>(NeckBone, 0.45f), TPair<const TCHAR*, float>(HeadBone, 1.f) })
		{
			const FVector Face = Body.Get(HeadIndex).GetRotation().RotateVector(LocalFace);
			FVector Axis;
			float Angle = 0.f;
			FQuat::FindBetweenNormals(Face, Wanted).ToAxisAndAngle(Axis, Angle);
			Body.Turn(Part.Key, FQuat(Axis, Angle * Part.Value * Pose.Look));
		}
	}

	if (Pose.ArmStraight > 0.f)
	{
		const FVector Shoulder = Body.Place(RightSide.UpperArm);
		const float Angle = FMath::DegreesToRadians(Pose.ArmAngle);
		const FVector Direction = Ahead * FMath::Sin(Angle) - Up * FMath::Cos(Angle) + Sideways * 0.1;
		Body.Reach(RightSide.UpperArm, RightSide.LowerArm, RightSide.Hand, Shoulder + Direction.GetSafeNormal() * 54.5, Sideways * 30.0, Pose.ArmStraight);
	}
	Body.Shrug(RightSide, Pose.RightHand, FMath::Max(Pose.RightReach, Pose.RightGrip));
	Body.Shrug(LeftSide, Pose.LeftHand, FMath::Max(Pose.LeftReach, Pose.LeftGrip));
	Body.Reach(RightSide.UpperArm, RightSide.LowerArm, RightSide.Hand, Pose.RightHand, Pose.RightElbow, Pose.RightReach);
	Body.Reach(LeftSide.UpperArm, LeftSide.LowerArm, LeftSide.Hand, Pose.LeftHand, Pose.LeftElbow, Pose.LeftReach);
	Body.Grip(RightSide, Pose.RightHand, Pose.GripAxis, Pose.RightElbow, Pose.RightGrip, RightRoll, GripTurn, RightElbowWay);
	Body.Grip(LeftSide, Pose.LeftHand, Pose.GripAxis, Pose.LeftElbow, Pose.LeftGrip, LeftRoll, GripTurn, LeftElbowWay);
	Body.EaseWrist(RightSide);
	Body.EaseWrist(LeftSide);
	Body.Curl(RightSide, FMath::Max(Pose.RightCurl, Pose.RightGrip * 0.95f));
	Body.Curl(LeftSide, FMath::Max(Pose.LeftCurl, Pose.LeftGrip * 0.95f));
	Body.Finish();
	return true;
}
