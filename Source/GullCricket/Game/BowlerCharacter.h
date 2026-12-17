#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BowlerCharacter.generated.h"

class UCricketerBody;
struct FTeamKit;

/** The bowler's run-up and action. The game mode decides the ball. */
UCLASS()
class GULLCRICKET_API ABowlerCharacter : public AActor
{
	GENERATED_BODY()

public:
	ABowlerCharacter();

	virtual void Tick(float DeltaSeconds) override;

	void StandAtMark();
	void Wear(const FTeamKit& Kit);

	/** Runs in and releases the ball after this many seconds. */
	void StartRunUp(float Seconds);

	/** Stops the follow-through and chases the ball. */
	void FieldAt(const FVector& Spot, const FVector& BallPosition);

	/** Where the ball is while the bowler holds it. */
	FVector GetHandLocation() const;
	const UCricketerBody* GetBody() const { return Body; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Bowler")
	TObjectPtr<UCricketerBody> Body;

	float RunUpSeconds = 1.f;
	float Elapsed = -1.f;
	float Running = 0.f;
	FVector Watching = FVector::ZeroVector;
	bool bFielding = false;
	bool bMoving = false;
};
