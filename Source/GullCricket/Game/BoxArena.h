#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Rules/DeliveryTypes.h"
#include "BoxArena.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** The netted box: turf, pitch, creases, nets, stumps and the pitch marker. Sizes come from BoxGeometry.h. */
UCLASS()
class GULLCRICKET_API ABoxArena : public AActor
{
	GENERATED_BODY()

public:
	ABoxArena();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Size 1 suits the view from behind the batter. */
	void ShowPitchMarker(const FVector& Point, float Size = 1.f);
	void HidePitchMarker();

	void BreakStumps(bool bBowlersEnd = false);
	void ResetStumps();

	/** Lights up a net for a moment after the ball hits it. */
	void FlashNet(ENetType Net, float SideY);

private:
	struct FNetPanel
	{
		ENetType Type = ENetType::None;
		float SideY = 0.f;
		float Flash = 0.f;
	};

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Turf;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Lines;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Posts;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Nets;

	/** The batter's three stumps and two bails, then the bowler's. */
	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Stumps;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Buildings;

	/** Shutters, benches, crates and lamps around the box. */
	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Props;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<UStaticMeshComponent> PitchMarker;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> NetMaterials;

	TArray<FNetPanel> Panels;
	TArray<FTransform> StumpHomes;
	float StumpFall = -1.f;
	bool bBowlersStumps = false;
	float MarkerPulse = 0.f;
	float MarkerSize = 1.f;
};
