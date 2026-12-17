#pragma once

#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CoreMinimal.h"
#include "CricketerAnim.generated.h"

class UAnimSequence;

/**
 * What a cricketer's body is doing now. Places are in the mesh's own space, where the body faces +Y, its right is -X, and Z is up.
 * The idle and jog animations were fitted to these bodies from Unreal's mannequin, and everything here is added on top.
 * Angles are in degrees and distances in cm. Two poses can be blended, so a movement is a list of poses.
 */
struct GULLCRICKET_API FCricketerPose
{
	/** 0 stands and 1 jogs. */
	float Run = 0.f;

	/** Moves the hips from where the animation has them. Z below 0 crouches. */
	FVector Hips = FVector::ZeroVector;
	/** Turns the hips to the left, which takes the whole body with them. */
	float HipTurn = 0.f;
	/** Degrees the hips tip forwards, taking the whole back with them. Lean then curves the back on top of that. */
	float HipLean = 0.f;

	/** How firmly the feet stay where they are put. 0 leaves them to the animation. */
	float Planted = 0.f;
	/** Moves each foot from its standing place. */
	FVector RightFoot = FVector::ZeroVector;
	FVector LeftFoot = FVector::ZeroVector;
	/** Lifts the heel, so the foot rests on its toes. */
	float RightHeel = 0.f;
	float LeftHeel = 0.f;
	/** Turns each knee and foot to the left, on top of half the turn of the hips. */
	float RightTurn = 0.f;
	float LeftTurn = 0.f;
	/** Spreads the knees. */
	float KneesOut = 10.f;

	/** The back: bending forwards, turning to the left, and leaning over to the left. */
	float Lean = 0.f;
	float Twist = 0.f;
	float Tilt = 0.f;

	/** What the eyes are on. */
	FVector LookAt = FVector::ZeroVector;
	float Look = 0.f;

	/** Where each hand goes, and how strongly. */
	FVector RightHand = FVector::ZeroVector;
	FVector LeftHand = FVector::ZeroVector;
	float RightReach = 0.f;
	float LeftReach = 0.f;
	/** Which way each elbow points. */
	FVector RightElbow = FVector(-30.f, -10.f, -30.f);
	FVector LeftElbow = FVector(30.f, -10.f, -30.f);

	/** 1 is a fist. */
	float RightCurl = 0.25f;
	float LeftCurl = 0.25f;

	/** Straight right arm, for bowling and throwing. 0 hangs down, 90 points forward, 180 is straight up and 270 points back. */
	float ArmAngle = 0.f;
	float ArmStraight = 0.f;

	/** When holding a bat: where each hand closes on the handle, and the direction from the handle to the blade. */
	FVector GripAxis = FVector(0.f, 0.f, -1.f);
	float RightGrip = 0.f;
	float LeftGrip = 0.f;

	static FCricketerPose Blend(const FCricketerPose& A, const FCricketerPose& B, float Alpha);
};

USTRUCT()
struct FCricketerAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FCricketerAnimProxy() = default;
	explicit FCricketerAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	FCricketerPose Pose;
	const UAnimSequence* Idle = nullptr;
	const UAnimSequence* Jog = nullptr;
	float Time = 0.f;
	float JogTime = 0.f;
	/** Which side of the bat handle each hand holds, in radians. */
	double RightRoll = 0.0;
	/** How far a grip may turn round the handle this frame, in radians. */
	double GripTurn = 0.2;
	/** Which way each elbow points while gripping, so it cannot flip over in one frame. */
	FVector RightElbowWay = FVector::ZeroVector;
	FVector LeftElbowWay = FVector::ZeroVector;
	double LeftRoll = 0.0;
};

/** Plays the idle and jog, then bends the body into cricket poses. */
UCLASS(Transient, NotBlueprintable)
class GULLCRICKET_API UCricketerAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	FCricketerPose Pose;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Jog;

	float StartTime = 0.f;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FCricketerAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete InProxy; }
};
