#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "Game/CricketPoses.h"
#include "Game/CricketerAnim.h"
#include "CricketerBody.generated.h"

class UStaticMeshComponent;

USTRUCT(BlueprintType)
struct GULLCRICKET_API FTeamKit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	FLinearColor Shirt = FLinearColor(0.02f, 0.13f, 0.6f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	FLinearColor Trim = FLinearColor(1.f, 0.6f, 0.03f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	FLinearColor Trousers = FLinearColor(0.015f, 0.04f, 0.18f);

	static FTeamKit Player();
	static FTeamKit Computer();
};

/** How far a joint is from where it sits when the body stands straight, in degrees. */
struct GULLCRICKET_API FJointReading
{
	FName Joint;
	/** How far it bends, the way that joint is meant to. Below 0 is backwards. */
	float Bend = 0.f;
	/** How far it bends in a direction that joint cannot. */
	float Sideways = 0.f;
	/** How far it turns about its own length. */
	float Twist = 0.f;
};

/** One of the Rocketbox people dressed as a cricketer, with a cap or helmet and, for batters, a bat. */
UCLASS()
class GULLCRICKET_API UCricketerBody : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UCricketerBody();

	/** Call from the owner's constructor. Batters get a helmet, pads, gloves and a bat. */
	void BuildParts(AActor* Owner, bool bInBatter, int32 InLook);

	virtual void BeginPlay() override;

	void Wear(const FTeamKit& Kit);

	/** Sets the pose for this frame. */
	FCricketerPose& Pose() { return Wanted; }
	void ApplyPose();

	/**
	 * Takes a pose with the bat in it. Running from 0 to 1 blends into a jog with the bat carried in the right hand.
	 * Sets the pose and applies it.
	 */
	void HoldBat(const CricketPoses::FBatting& Batting, float Running, bool bBothHands = false);

	/** How the bat is held now, wherever the hands have taken it. */
	const CricketPoses::FBatting& GetHeld() const { return Held; }

	/** Hides or shows the person and what they wear, but never the bat. */
	void ShowBody(bool bShow);

	FVector ToBody(const FVector& World) const { return GetComponentTransform().InverseTransformPosition(World); }
	FVector RightHandLocation() const;
	float HeadHeight() const;

	/** Every elbow, wrist, knee and ankle, and the neck, as they are on screen now. */
	TArray<FJointReading> ReadJoints() const;

private:
	/** Fixes a part to a bone, offset from the joint as the body stands unposed. */
	void PlaceOn(UStaticMeshComponent* Part, FName Bone, const FVector& Offset, float Scale);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hat;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pads;

	UPROPERTY()
	TObjectPtr<USceneComponent> Bat;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Blade;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Grip;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Jog;

	FCricketerPose Wanted;
	CricketPoses::FBatting Held;
	bool bBatter = false;
	/** Picks the person, so players do not all look the same. */
	int32 Look = 0;
};
