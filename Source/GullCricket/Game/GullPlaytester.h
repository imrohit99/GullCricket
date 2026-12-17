#pragma once

#include "CoreMinimal.h"
#include "Game/BoxCricketGameState.h"
#include "GameFramework/Info.h"
#include "GullPlaytester.generated.h"

class ABoxCricketGameMode;

/**
 * Plays the real game by pressing its keys, and checks every frame for anything that should not happen.
 * Start the game with -GullPlaytest=<style> to use it. See docs/PLAYTEST.md for the styles.
 */
UCLASS(NotBlueprintable)
class GULLCRICKET_API AGullPlaytester : public AInfo
{
	GENERATED_BODY()

public:
	AGullPlaytester();

	/** Spawns one when the command line asks for it. */
	static void StartIfAsked(ABoxCricketGameMode& GameMode);

	virtual void Tick(float DeltaSeconds) override;

private:
	enum class EBat : uint8 { Timed, Never, Mash, Hold, DoubleTap };
	enum class ERun : uint8 { Sensible, Never, Greedy, Dither };
	enum class ESkip : uint8 { Watch, Immediately, AnyTime };

	struct FStyle
	{
		EBat Bat = EBat::Timed;
		ERun Run = ERun::Sensible;
		ESkip Skip = ESkip::Watch;
		/** 1 bats first, 2 bowls first and 0 picks at random. */
		int32 Choice = 0;
		/** Biggest timing error, in seconds. */
		float Error = 0.08f;
		float LoftChance = 0.35f;
		/** Presses this much sooner, to make up for the frames a press takes to arrive. */
		float Early = 0.f;
		/** Chance each second of pressing R, and of pressing any key at all. */
		float RestartsPerSecond = 0.f;
		float RandomKeysPerSecond = 0.f;
		float PausesPerSecond = 0.f;
		/** Biggest release error when bowling, in seconds. */
		float BowlingError = 0.12f;
		bool bFiddlesWithRules = false;
		/** Aims every ball along the ground through the covers, however the keys are pressed. */
		bool bCoverDrives = false;
	};

	bool SetStyle(const FString& Name);
	void Drive(float DeltaSeconds);
	void DriveBall();
	void DriveBowling();
	void DriveMenu();
	void Press(const FKey& Key);
	void Release(const FKey& Key);
	/** Presses now and lets go on the next frame. */
	void Tap(const FKey& Key);
	void ReleaseTaps();

	void Check(float DeltaSeconds);
	void CheckInnings(const FInningsState& Innings, const TCHAR* Name);
	void CheckBallScored(const FInningsState& Before, const FInningsState& After);
	void CheckScreen();
	void CheckPlaces();
	void CheckJoints();
	void CheckShot(float DeltaSeconds);
	void Expect(bool bOk, const FString& Problem);
	void NoteFinish();
	void Finish();

	UPROPERTY(Transient)
	TObjectPtr<ABoxCricketGameMode> Game;

	FStyle Style;
	FString StyleName;
	FRandomStream Random;
	TSet<FKey> Down;
	TArray<FKey> Taps;
	TArray<FKey> LastTaps;

	/** What the last frame looked like. */
	FMatchState LastMatch;
	EMatchPhase LastPhase = EMatchPhase::ChooseInnings;
	float PhaseSeconds = 0.f;
	int32 LastEliminator = 0;
	float Aim = 0.f;
	float Error = 0.f;
	float SecondTapAt = -1.f;
	bool bLofted = false;
	bool bPlannedBall = false;
	bool bRestarted = false;
	bool bSkipped = false;
	/** Enter was pressed, and takes a frame to arrive. */
	bool bExpectSkip = false;
	int32 SkipFrames = 0;

	/** Saves a picture of every frame, with the scoreboard, to make a video from. */
	bool bRecord = false;
	int32 MatchesWanted = 1;
	int32 Matches = 0;
	int32 Balls = 0;
	int64 Frames = 0;
	float Clock = 0.f;
	float ClockLimit = 0.f;
	TMap<FString, int32> Problems;
	TMap<FString, int32> Seen;

	/** How the batter's body looked on the last frame, in the body's own space. */
	TMap<FName, FVector> LastBones;
	FVector LastToe = FVector::ZeroVector;
	/** Where the feet were when this shot met the ball. */
	FVector FrontFootAtContact = FVector::ZeroVector;
	FVector BackFootAtContact = FVector::ZeroVector;
	/** Seconds since the key was pressed, or below 0 when there is no shot. */
	float ShotSeconds = -1.f;
	/** The same, kept while the checks are off, to tell a new shot from one that carried on. */
	float LastSwing = -1.f;
	float ClosestToBall = 1000.f;
	bool bShotJudged = false;
	/** The most and least of everything measured in a shot, with the ball it happened on. */
	TMap<FString, FString> ShotNotes;
	TMap<FString, float> ShotExtremes;

	/** The furthest each joint has gone, as who, joint and direction. */
	TMap<FString, float> JointExtremes;
};
