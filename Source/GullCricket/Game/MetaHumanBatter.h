#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "MetaHumanBatter.generated.h"

class UBatterRig;
class UCricketerBody;
class UPoseableMeshComponent;
class UStaticMeshComponent;
class USkeletalMesh;
struct FReferenceSkeleton;

/**
 * The batter drawn as a MetaHuman, in place of the Rocketbox body. Turn it on with gull.MetaHuman 1.
 * The detailed rig follows the cricketer, and the MetaHuman copies the rig's turn at every bone the two share,
 * then bends its arms so the hands hold the bat and its legs so the feet stand where the rig's do.
 * The meshes are set with gull.MetaHumanBody, gull.MetaHumanFace and gull.MetaHumanOutfit, and must use the MetaHuman body skeleton.
 * It wears the cricketer's helmet and pads, and the outfit in the player's kit colours.
 */
UCLASS()
class GULLCRICKET_API UMetaHumanBatter : public USceneComponent
{
	GENERATED_BODY()

public:
	UMetaHumanBatter();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Draws this cricketer as a MetaHuman while one is wanted, and puts them back when not. Call every frame. */
	void Draw(UCricketerBody* InCricketer);

	/** True when a MetaHuman was asked for. */
	static bool IsWanted();

private:
	/** One bone of the MetaHuman, and how it is driven. */
	struct FBone
	{
		int32 Parent = INDEX_NONE;
		/** The rig's bone of the same name, if it has one. */
		int32 Rig = INDEX_NONE;
		/** Where it sits on its parent as the MetaHuman stands. */
		FTransform Local;
		/** Its turn at rest, first swung so it points the way the rig's bone points at rest. */
		FQuat Base = FQuat::Identity;
		/** Undoes the rig bone's turn at rest. */
		FQuat RigRestUndo = FQuat::Identity;
		/** For each limb: 0 not on it, 1 upper bone, 2 lower bone, 3 hand or foot and what hangs from them. */
		uint8 Limb[4] = { 0, 0, 0, 0 };
	};
	/** An arm or a leg, bent to reach its end. */
	struct FLimb
	{
		int32 Upper = INDEX_NONE;
		int32 Lower = INDEX_NONE;
		int32 End = INDEX_NONE;
		/** The rig's hand or foot. */
		int32 RigEnd = INDEX_NONE;
		/** How much higher the MetaHuman's ankle stands than the rig's, in the rig's size. Zero for hands. */
		float Lift = 0.f;
	};

	bool Build();
	UPoseableMeshComponent* MakeMesh(USkeletalMesh* Mesh, const TCHAR* Name);
	/** Adds a mesh that copies the body's bones by name, such as the face or the outfit. */
	UPoseableMeshComponent* AddFollower(USkeletalMesh* Mesh, const TCHAR* Name, const FReferenceSkeleton& BodySkeleton, float Grow);
	/** Puts on the helmet and pads, sat on the body's bones as it stands. */
	void Dress(const FReferenceSkeleton& Skeleton);
	void Clear();
	void Pose();
	void ShowInstead(bool bMetaHuman);

	/** The full rig, which is worked out but not seen. */
	UPROPERTY(Transient)
	TObjectPtr<UBatterRig> Rig;

	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> Person;

	/** The face and outfit, which copy the body. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPoseableMeshComponent>> Followers;

	/** The helmet and pads. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Kit;

	UPROPERTY(Transient)
	TObjectPtr<UCricketerBody> Cricketer;

	TArray<FBone> Bones;
	FLimb Limbs[4];
	/** For each follower's bones, the body bone each copies, if any. */
	TArray<TArray<int32>> FollowFrom;
	/** How much bigger each follower is about each of its bones. Clothes are a little bigger, so skin does not poke through. */
	TArray<float> FollowerGrow;
	/** Kept between frames so posing allocates nothing. */
	TArray<FQuat> Turn;
	TArray<FVector> At;

	FString BodyPath;
	FString FacePath;
	FString OutfitPath;
	/** The MetaHuman is grown or shrunk by this to the rig's leg length. */
	float Scale = 1.f;
	int32 Pelvis = INDEX_NONE;
	int32 RigPelvis = INDEX_NONE;
	/** From the rig's pelvis to the MetaHuman's, at rest, in the rig's size. */
	FVector PelvisOffset = FVector::ZeroVector;

	float Clock = 0.f;
	bool bShown = false;
	bool bFailed = false;

	/** For gull.MetaHumanFps. */
	double LastTick = 0.0;
	double Measured = 0.0;
	double WorstFrame = 0.0;
	int32 MeasuredFrames = 0;
};
