#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "ScoreboardWidget.generated.h"

class ABoxCricketGameState;
class UTextBlock;

/** Score, this over, the last ball's result and the controls. */
UCLASS()
class GULLCRICKET_API UScoreboardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** What is on screen now, for the playtester. */
	FString GetScoreText() const;
	FString GetMessageText() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void Refresh();

	FText MessageFor(const ABoxCricketGameState& Game) const;
	FText DetailFor(const ABoxCricketGameState& Game) const;
	FText HelpFor(const ABoxCricketGameState& Game) const;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Side;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Chase;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Score;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Overs;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ThisOver;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BatterLine;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FreeHit;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Message;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Detail;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Help;
};
