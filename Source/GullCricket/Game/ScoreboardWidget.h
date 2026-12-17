#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "ScoreboardWidget.generated.h"

class ABoxCricketGameState;
class UBorder;
class UProgressBar;
class UTextBlock;

/** Everything drawn over the game: the score, messages, menus, the release bar and the controls. */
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
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION()
	void Refresh();

	void ShowMenu(const ABoxCricketGameState& Game);
	FString MessageFor(const ABoxCricketGameState& Game) const;
	FString DetailFor(const ABoxCricketGameState& Game) const;
	FString HelpFor(const ABoxCricketGameState& Game) const;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ScorePanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Side;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Score;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Overs;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Chase;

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

	UPROPERTY(Transient)
	TObjectPtr<UBorder> BarPanel;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> Bar;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> MenuPanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MenuTitle;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> MenuLines;
};
