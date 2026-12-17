#pragma once

#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CoreMinimal.h"
#include "CricketerAnim.generated.h"

class UAnimSequence;

/**
 * What a cricketer's body is doing now. Places are in the mesh's own space, where the body faces +Y, its right is -X, and Z is up.
 * The idle and jog animations come from the mannequin, and everything here is added on top.
 */
struct GULLCRICKET_API FCricketerPose
{
	/** 0 stands and 1 jogs. */
	float Run = 0.f;
	/** How far the hips sink, in cm. The feet stay planted. */
	float Crouch = 0.f;
	/** Moves each foot outwards, in cm. */
	float Stance = 0.f;
	/** Bend of the back, in degrees: forwards, round to the left, and to the left side. */
	float Lean = 0.f;
	float Twist = 0.f;
	float Tilt = 0.f;
	/** Turns the head to the left, in degrees. */
	float HeadTurn = 0.f;

	FVector RightHand = FVector::ZeroVector;
	FVector LeftHand = FVector::ZeroVector;
	float RightReach = 0.f;
	float LeftReach = 0.f;

	/** Straight right arm, for bowling and throwing. 0 hangs down, 90 points forward, 180 is straight up. */
	float ArmAngle = 0.f;
	float ArmStraight = 0.f;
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
};

/** Plays the mannequin's idle and jog, then bends the body into cricket poses. */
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
