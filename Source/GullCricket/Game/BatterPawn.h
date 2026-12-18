#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "BatterPawn.generated.h"

class UCameraComponent;
class UCricketerBody;
class UStickFigure;
class UMetaHumanBatter;
class UInputAction;
class UInputMappingContext;
class UStaticMeshComponent;
struct FTeamKit;

/** Everything a player can press. What each one does depends on what is happening in the match. */
enum class EGullCommand : uint8
{
	Hit,
	HitLofted,
	SendBack,
	Accept,
	NewMatch,
	Pause,
	One,
	Two,
	Three,
	Four,
	Up,
	Down,
	Left,
	Right
};

DECLARE_DELEGATE_OneParam(FOnGullCommand, EGullCommand);

/** The player: the camera, the controls, and the batter on strike. */
UCLASS()
class GULLCRICKET_API ABatterPawn : public APawn
{
	GENERATED_BODY()

public:
	ABatterPawn();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

	/** Plays the swing. The bat reaches the ball after LeadSeconds. */
	void PlaySwing(const FVector2D& Aim, bool bLofted, float LeadSeconds);
	/** Once the ball is hit, the bat finishes towards where it went. Degrees off straight, positive to the off side. */
	void FollowBall(float Angle);
	/** Strides out and lifts the bat in time for the ball, towards its line. Give a long time when no ball is coming. */
	void SetTimeToBall(float Seconds, float Line);
	void ResetStance();

	/** Seconds since the shot began, or below 0 between shots. */
	float GetSwingSeconds() const { return SwingTime; }
	/** How long before the ball the shot began. */
	float GetSwingReadiness() const { return ReadyFor; }
	/** Seconds from the key to the bat reaching the ball, as it looks. */
	float GetSwingLead() const { return SwingLead; }
	/** Degrees off straight, positive to the off side. */
	float GetSwingAngle() const { return SwingYaw; }
	bool IsSwingLofted() const { return bSwingLofted; }
	bool IsAtHome() const;

	/** Moves the batter along the pitch while they run. The camera stays where it is. */
	void RunTo(float X, bool bRunning);

	void Wear(const FTeamKit& Kit);
	const UCricketerBody* GetBody() const { return Body; }
	void ShowAim(bool bShow);

	/** Behind the batter for batting, or behind the bowler for bowling. */
	void LookFromBowlersEnd(bool bBowlersEnd);

	/** What the aim keys point at now. X is right and Y is up. */
	FVector2D ReadAim() const;

	FOnGullCommand OnCommand;

private:
	void CreateControls();
	void HandleCommand(EGullCommand Command);

	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TObjectPtr<USceneComponent> BodyRoot;

	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TObjectPtr<UCricketerBody> Body;

	/** Drawn in place of the body while gull.Stick is on. */
	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TObjectPtr<UStickFigure> Stick;

	/** Drawn in place of the body while gull.MetaHuman is on. */
	UPROPERTY(VisibleAnywhere, Category = "Batter")
	TObjectPtr<UMetaHumanBatter> MetaHuman;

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
	TObjectPtr<UInputAction> LoftAction;

	/** One for each EGullCommand, in order. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> CommandActions;

	float SwingTime = -1.f;
	float SwingLead = 0.12f;
	float SwingYaw = 0.f;
	/** Where the ball went once it was hit, which SwingYaw turns towards. */
	float BallYaw = 0.f;
	float Running = 0.f;
	bool bSwingLofted = false;
	float TimeToBall = 10.f;
	/** What the body is ready for, which follows TimeToBall smoothly. */
	float ReadyFor = 1.f;
	/** How far to lean out to the line of this ball, in centimetres. */
	float Reach = 0.f;
	float ShotLoop = 0.f;
	bool bRunningNow = false;
	float LastX = 0.f;
	float RunFacing = 0.f;
};
