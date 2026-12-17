#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "StickFigure.generated.h"

class UBatterRig;
class UCricketerBody;
class UStaticMeshComponent;

/**
 * The batter's rig drawn as a stickman: a stick for each bone and a ball for each joint, in place of the body.
 * Left limbs are blue, right limbs are orange, and the trunk is white. Turn it on with gull.Stick 1.
 */
UCLASS()
class GULLCRICKET_API UStickFigure : public USceneComponent
{
	GENERATED_BODY()

public:
	UStickFigure();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Draws this cricketer while stickmen are wanted, and puts them back when they are not. Call every frame. */
	void Draw(UCricketerBody* InCricketer);

	/** True when stickmen were asked for. */
	static bool IsWanted();

private:
	struct FStick
	{
		FName From;
		FName To;
		float Width = 4.f;
		TObjectPtr<UStaticMeshComponent> Shape;
	};
	struct FJoint
	{
		FName Bone;
		TObjectPtr<UStaticMeshComponent> Shape;
	};

	void Build();
	UStaticMeshComponent* MakeShape(const TCHAR* Mesh, const FLinearColor& Color);
	void ShowInstead(bool bStick);

	/** The full rig, which is worked out but not seen. */
	UPROPERTY(Transient)
	TObjectPtr<UBatterRig> Rig;

	UPROPERTY(Transient)
	TObjectPtr<UCricketerBody> Cricketer;

	/** Keeps the shapes below from being garbage collected. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Shapes;

	TArray<FStick> Sticks;
	TArray<FJoint> Joints;
	float Clock = 0.f;
	bool bShown = false;
};
