#pragma once

#include "Components/PoseableMeshComponent.h"
#include "CoreMinimal.h"
#include "Game/CricketPoses.h"
#include "GameFramework/Actor.h"
#include "BatterRig.generated.h"

class UCameraComponent;
class UCricketerBody;

/**
 * The batter's detailed rig: every bone in Scripts/batter_rig_bones.py, with a shape on each so it can be seen by itself.
 * It copies the main joints from a cricketer, and works out the rest: twists, muscles, face, toes, bat and kit.
 * No body is fitted to it yet.
 */
UCLASS()
class GULLCRICKET_API UBatterRig : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	UBatterRig();

	virtual void BeginPlay() override;

	/** Poses every bone from this cricketer, who stands where the rig does. Call once their own bones are up to date. */
	void Follow(const UCricketerBody& Cricketer, const CricketPoses::FBatting& Batting, float Seconds);

	int32 BoneCount() const;

private:
	/** The bones as laid out, in the rig's own space. */
	TArray<FTransform> Standing;
};

/** Shows the rig by itself on a dark stage, plays a cover drive and records it. Start the game with -GullRig. */
UCLASS(NotPlaceable)
class GULLCRICKET_API ABatterRigStage : public AActor
{
	GENERATED_BODY()

public:
	ABatterRigStage();

	/** True if the command line asked for the stage, which then takes over the screen. */
	static bool StartIfAsked(UWorld& World);

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TObjectPtr<UBatterRig> Rig;

	/** Does the posing, and is never seen. */
	UPROPERTY()
	TObjectPtr<UCricketerBody> Body;

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	float Clock = 0.f;
	int32 Frames = 0;
};
