#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "BatterPawn.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UStaticMeshComponent;
struct FInputActionValue;

DECLARE_DELEGATE_TwoParams(FOnSwing, const FVector2D& /*Aim*/, bool /*bLofted*/);
DECLARE_DELEGATE_OneParam(FOnChoice, bool /*bBatFirst*/);
DECLARE_DELEGATE(FOnMatchCommand);

/** The player: the camera behind the stumps, a placeholder batter, and the controls. */
UCLASS()
class GULLCRICKET_API ABatterPawn : public APawn
{
	GENERATED_BODY()

public:
	ABatterPawn();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

	/** Plays the swing. The bat reaches the ball after LeadSeconds. */
	void PlaySwing(const FVector2D& Aim, bool bLofted, float LeadSeconds);
	void ResetStance();
	bool IsAtHome() const;

	/** Moves the batter along the pitch while they run. The camera stays where it is. */
	void RunTo(float X, bool bRunning);

	void SetShirt(const FLinearColor& Color);
	void ShowAim(bool bShow);

	FVector2D GetAim() const { return Aim; }

	FOnSwing OnSwing;
	FOnChoice OnChoice;
	FOnMatchCommand OnSkip;
	FOnMatchCommand OnRestart;
	FOnMatchCommand OnSendBack;

private:
	void CreateControls();
	void HandleAim(const FInputActionValue& Value);
	void HandleAimReleased();
	void HandlePlay();
	void HandlePlayLofted();
	void HandleLoftHeld(const FInputActionValue& Value);
	void HandleRestart();
	void HandleBatFirst();
	void HandleBowlFirst();
	void HandleSkip();
	void HandleSendBack();

	/** Reads the aim and loft keys now, so they count even when pressed in the same frame as the hit key. */
	void ReadHeldControls();

	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TArray<TObjectPtr<UStaticMeshComponent>> Body;

	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TObjectPtr<USceneComponent> Hands;

	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TObjectPtr<USceneComponent> BodyRoot;

	/** Points along the turf to show where the shot is aimed. */
	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TObjectPtr<USceneComponent> AimPivot;

	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TObjectPtr<UStaticMeshComponent> AimArrow;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> Controls;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PlayAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PlayLoftedAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LoftAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RestartAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BatFirstAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BowlFirstAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SkipAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SendBackAction;

	FVector2D Aim = FVector2D::ZeroVector;
	bool bLoftHeld = false;
	float SwingTime = -1.f;
	float SwingLead = 0.12f;
	float SwingYaw = 0.f;
	bool bSwingLofted = false;
};
