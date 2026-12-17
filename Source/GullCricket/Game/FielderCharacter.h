#pragma once

#include "CoreMinimal.h"
#include "Flight/Fielding.h"
#include "GameFramework/Actor.h"
#include "FielderCharacter.generated.h"

class UCricketerBody;
struct FTeamKit;

/** A fielder you can see. FFieldingTeam decides where they go. */
UCLASS()
class GULLCRICKET_API AFielderCharacter : public AActor
{
	GENERATED_BODY()

public:
	AFielderCharacter();

	virtual void Tick(float DeltaSeconds) override;

	/** Puts them in their place at once. The keeper crouches. */
	void TakeRole(EFieldRole InRole);

	void Wear(const FTeamKit& Kit);

	/** Moves them at once, without running. */
	void PlaceAt(const FVector& Spot);

	/** Runs to a spot on the turf while watching the ball. */
	void GoTo(const FVector& Spot, const FVector& BallPosition);

	/** Down and ready while the ball is on its way or in play. */
	void SetAlert(bool bOn) { bAlert = bOn; }

	/** Says whether they have the ball. Letting go of it plays a throw. */
	void SetHolding(bool bHas);

	FVector GetHandLocation() const;
	const UCricketerBody* GetBody() const { return Body; }
	bool IsCrouching() const;

private:
	UPROPERTY(VisibleAnywhere, Category = "Fielder")
	TObjectPtr<UCricketerBody> Body;

	EFieldRole Role = EFieldRole::Cover;
	FVector Target = FVector::ZeroVector;
	FVector Watching = FVector::ZeroVector;
	float Running = 0.f;
	float Alert = 0.f;
	float ThrowTime = -1.f;
	float PickUpTime = -1.f;
	bool bAlert = false;
	bool bHolding = false;
	bool bIsBatter = false;
};

/** The batter at the bowler's end, who moves like a fielder but has a bat, pads and helmet. */
UCLASS()
class GULLCRICKET_API APartnerCharacter : public AFielderCharacter
{
	GENERATED_BODY()
};
