#include "Game/ScoreboardWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "Game/BoxCricketGameState.h"

#define LOCTEXT_NAMESPACE "Scoreboard"

namespace
{
	const FLinearColor Panel(0.01f, 0.015f, 0.03f, 0.78f);
	const FLinearColor Gold(1.f, 0.75f, 0.2f);
	const FLinearColor Soft(0.75f, 0.8f, 0.88f);

	UTextBlock* AddText(UWidgetTree* Tree, UPanelWidget* Parent, int32 Size, const FLinearColor& Color, ETextJustify::Type Justify = ETextJustify::Left)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetJustification(Justify);
		Text->SetShadowOffset(FVector2D(1.0, 1.0));
		Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		Parent->AddChild(Text);
		return Text;
	}

	void Place(UWidget* Widget, const FVector2D& Anchor, const FVector2D& Offset)
	{
		UCanvasPanelSlot* CanvasSlot = CastChecked<UCanvasPanelSlot>(Widget->Slot);
		CanvasSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		CanvasSlot->SetAlignment(Anchor);
		CanvasSlot->SetPosition(Offset);
		CanvasSlot->SetAutoSize(true);
	}
}

TSharedRef<SWidget> UScoreboardWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = Canvas;

		UBorder* ScorePanel = WidgetTree->ConstructWidget<UBorder>();
		ScorePanel->SetBrushColor(Panel);
		ScorePanel->SetPadding(FMargin(22.f, 14.f));
		Canvas->AddChild(ScorePanel);
		Place(ScorePanel, FVector2D(0.0, 0.0), FVector2D(28.0, 28.0));

		UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
		ScorePanel->AddChild(Rows);
		Side = AddText(WidgetTree, Rows, 13, Gold);
		Score = AddText(WidgetTree, Rows, 38, FLinearColor::White);
		Overs = AddText(WidgetTree, Rows, 16, Soft);
		Chase = AddText(WidgetTree, Rows, 16, Gold);
		ThisOver = AddText(WidgetTree, Rows, 18, FLinearColor::White);
		BatterLine = AddText(WidgetTree, Rows, 14, Soft);
		FreeHit = AddText(WidgetTree, Rows, 18, Gold);
		FreeHit->SetText(LOCTEXT("FreeHit", "FREE HIT"));

		UVerticalBox* Centre = WidgetTree->ConstructWidget<UVerticalBox>();
		Canvas->AddChild(Centre);
		Place(Centre, FVector2D(0.5, 0.0), FVector2D(0.0, 110.0));
		Message = AddText(WidgetTree, Centre, 52, FLinearColor::White, ETextJustify::Center);
		Detail = AddText(WidgetTree, Centre, 20, Soft, ETextJustify::Center);

		UBorder* HelpPanel = WidgetTree->ConstructWidget<UBorder>();
		HelpPanel->SetBrushColor(Panel);
		HelpPanel->SetPadding(FMargin(18.f, 8.f));
		Canvas->AddChild(HelpPanel);
		Place(HelpPanel, FVector2D(0.5, 1.0), FVector2D(0.0, -24.0));
		Help = AddText(WidgetTree, HelpPanel, 15, Soft, ETextJustify::Center);
	}
	return Super::RebuildWidget();
}

void UScoreboardWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (ABoxCricketGameState* Game = GetWorld()->GetGameState<ABoxCricketGameState>())
	{
		Game->OnMatchChanged.AddUniqueDynamic(this, &UScoreboardWidget::Refresh);
		Refresh();
	}
}

void UScoreboardWidget::NativeDestruct()
{
	if (ABoxCricketGameState* Game = GetWorld()->GetGameState<ABoxCricketGameState>())
	{
		Game->OnMatchChanged.RemoveDynamic(this, &UScoreboardWidget::Refresh);
	}
	Super::NativeDestruct();
}

FString UScoreboardWidget::GetScoreText() const
{
	return Score->GetText().ToString();
}

FString UScoreboardWidget::GetMessageText() const
{
	return Message->GetText().ToString() + TEXT(" ") + Detail->GetText().ToString();
}

void UScoreboardWidget::Refresh()
{
	const ABoxCricketGameState* Game = GetWorld()->GetGameState<ABoxCricketGameState>();
	if (!Game || Game->Innings().Batters.IsEmpty())
	{
		return;
	}
	const FInningsState& Innings = Game->Innings();

	Side->SetText(Game->Phase == EMatchPhase::ChooseInnings ? LOCTEXT("Title", "GULLCRICKET") : Game->IsPlayerBatting() ? LOCTEXT("YouBat", "YOU ARE BATTING") : LOCTEXT("ComputerBats", "COMPUTER BATTING"));
	Chase->SetText(FText::FromString(FString::Printf(TEXT("Need %d from %d"), Innings.RunsNeeded(), Innings.BallsLeft(Game->Rules))));
	Chase->SetVisibility(Innings.Target > 0 && !Innings.IsOver() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Score->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Innings.Runs, Innings.Wickets)));
	Overs->SetText(FText::FromString(FString::Printf(TEXT("Over %s of %d"), *Innings.OversText(Game->Rules), Game->Rules.OversPerInnings)));

	FString Balls;
	for (const FDeliveryResult& Result : Innings.ThisOver)
	{
		Balls += (Balls.IsEmpty() ? TEXT("") : TEXT("   ")) + Result.ToShortString();
	}
	ThisOver->SetText(FText::FromString(Balls.IsEmpty() ? TEXT("New over") : Balls));

	const FBatterFigures& Batter = Innings.Batters[Innings.Striker];
	BatterLine->SetText(FText::FromString(FString::Printf(TEXT("Batter %d: %d off %d"), Innings.Striker + 1, Batter.Runs, Batter.Balls)));
	FreeHit->SetVisibility(Innings.bFreeHit && !Innings.IsOver() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	Message->SetText(MessageFor(*Game));
	Detail->SetText(DetailFor(*Game));
	Help->SetText(HelpFor(*Game));
}

FText UScoreboardWidget::MessageFor(const ABoxCricketGameState& Game) const
{
	switch (Game.Phase)
	{
	case EMatchPhase::ChooseInnings:
		return LOCTEXT("Welcome", "GULLCRICKET");
	case EMatchPhase::InningsBreak:
		return LOCTEXT("Break", "INNINGS BREAK");
	case EMatchPhase::Finished:
		switch (Game.Match.Outcome())
		{
		case EMatchOutcome::Tied:
			return LOCTEXT("Tied", "MATCH TIED");
		case EMatchOutcome::FirstSideWins:
			return Game.bPlayerBatsFirst ? LOCTEXT("YouWin", "YOU WIN!") : LOCTEXT("ComputerWins", "COMPUTER WINS");
		default:
			return Game.bPlayerBatsFirst ? LOCTEXT("ComputerWins", "COMPUTER WINS") : LOCTEXT("YouWin", "YOU WIN!");
		}
	default:
		break;
	}
	if (Game.Phase != EMatchPhase::BallDead)
	{
		return FText::GetEmpty();
	}

	const FDeliveryResult& Result = Game.LastResult;
	switch (Result.Dismissal)
	{
	case EDismissal::Bowled:
		return LOCTEXT("Bowled", "BOWLED!");
	case EDismissal::Caught:
		return LOCTEXT("Caught", "CAUGHT!");
	case EDismissal::RunOut:
		return LOCTEXT("RunOut", "RUN OUT!");
	case EDismissal::Stumped:
		return LOCTEXT("Stumped", "STUMPED!");
	case EDismissal::HitRoof:
		return LOCTEXT("HitRoof", "OUT! HIT THE ROOF");
	default:
		break;
	}

	if (Result.Extra == EExtraType::Wide)
	{
		return LOCTEXT("Wide", "WIDE");
	}
	const FString Prefix = Result.Extra == EExtraType::NoBall ? TEXT("NO-BALL  ") : TEXT("");
	if (Result.ScoringNet == ENetType::Straight)
	{
		return FText::FromString(Prefix + (Result.BatRuns == Game.Rules.StraightNetFullRuns ? TEXT("SIX!") : TEXT("FOUR!")));
	}
	switch (Result.BatRuns)
	{
	case 0:
		if (Result.ByeRuns > 0)
		{
			return FText::FromString(Prefix + FString::Printf(TEXT("%d BYE%s"), Result.ByeRuns, Result.ByeRuns == 1 ? TEXT("") : TEXT("S")));
		}
		return FText::FromString(Prefix.IsEmpty() ? TEXT("NO RUN") : TEXT("NO-BALL"));
	default:
		return FText::FromString(Prefix + FString::Printf(TEXT("%d RUN%s"), Result.BatRuns, Result.BatRuns == 1 ? TEXT("") : TEXT("S")));
	}
}

FText UScoreboardWidget::DetailFor(const ABoxCricketGameState& Game) const
{
	if (Game.Phase == EMatchPhase::ChooseInnings)
	{
		return FText::FromString(FString::Printf(TEXT("%d overs each.  Press 1 to bat first, or 2 to bowl first and chase."), Game.Rules.OversPerInnings));
	}
	if (Game.Phase == EMatchPhase::InningsBreak)
	{
		const FInningsState& First = Game.Match.First;
		return FText::FromString(FString::Printf(TEXT("%s made %d for %d. %s %d to win from %d balls."),
			Game.bPlayerBatsFirst ? TEXT("You") : TEXT("The computer"), First.Runs, First.Wickets,
			Game.bPlayerBatsFirst ? TEXT("The computer needs") : TEXT("You need"), Game.Match.Second.Target, Game.Match.Second.BallsLeft(Game.Rules)));
	}
	if (Game.Phase == EMatchPhase::Finished)
	{
		const FInningsState& You = Game.PlayerInnings();
		const FInningsState& Computer = Game.ComputerInnings();
		const FInningsState& Second = Game.Match.Second;
		FString Margin;
		if (Game.Match.Outcome() == EMatchOutcome::SecondSideWins)
		{
			const int32 Left = Game.Rules.WicketsToEndInnings() - Second.Wickets;
			Margin = FString::Printf(TEXT("Won by %d wicket%s.  "), Left, Left == 1 ? TEXT("") : TEXT("s"));
		}
		else if (Game.Match.Outcome() == EMatchOutcome::FirstSideWins)
		{
			const int32 By = Game.Match.First.Runs - Second.Runs;
			Margin = FString::Printf(TEXT("Won by %d run%s.  "), By, By == 1 ? TEXT("") : TEXT("s"));
		}
		return FText::FromString(Margin + FString::Printf(TEXT("You %d/%d, computer %d/%d."), You.Runs, You.Wickets, Computer.Runs, Computer.Wickets));
	}
	if (Game.Phase == EMatchPhase::BallLive)
	{
		if (Game.RunsThisBall > 0)
		{
			return FText::FromString(FString::Printf(TEXT("%d run%s"), Game.RunsThisBall, Game.RunsThisBall == 1 ? TEXT("") : TEXT("s")));
		}
		return FText::FromString(FString::Printf(TEXT("%.0f km/h"), Game.BallSpeedKph));
	}
	if (Game.Phase != EMatchPhase::BallDead)
	{
		return FText::GetEmpty();
	}
	if (Game.bDropped)
	{
		return LOCTEXT("Dropped", "Dropped catch!");
	}
	if (Game.bOverthrown)
	{
		return LOCTEXT("Overthrow", "Overthrow!");
	}
	if (!Game.bSwung)
	{
		return LOCTEXT("NoShot", "No shot played");
	}
	if (!Game.IsPlayerBatting())
	{
		return FText::GetEmpty();
	}

	const int32 Milliseconds = FMath::RoundToInt(FMath::Abs(Game.TimingError) * 1000.f);
	const TCHAR* When = Game.TimingError < 0.f ? TEXT("early") : TEXT("late");
	switch (Game.Timing)
	{
	case ETimingQuality::Perfect:
		return LOCTEXT("Perfect", "Perfect timing");
	case ETimingQuality::Good:
		return FText::FromString(FString::Printf(TEXT("Good timing, %d ms %s"), Milliseconds, When));
	case ETimingQuality::Edge:
		return FText::FromString(FString::Printf(TEXT("Edged, %d ms %s"), Milliseconds, When));
	default:
		return FText::FromString(FString::Printf(TEXT("Missed, %d ms %s"), Milliseconds, When));
	}
}

FText UScoreboardWidget::HelpFor(const ABoxCricketGameState& Game) const
{
	switch (Game.Phase)
	{
	case EMatchPhase::ChooseInnings:
		return LOCTEXT("HelpChoose", "1: Bat first     2: Bowl first");
	case EMatchPhase::InningsBreak:
		return LOCTEXT("HelpBreak", "Enter: Start the next innings");
	case EMatchPhase::Finished:
		return LOCTEXT("HelpFinished", "R: New match");
	default:
		if (Game.IsPlayerBatting() && Game.bCanRun && Game.Phase == EMatchPhase::BallLive)
		{
			return LOCTEXT("HelpRun", "Space: Run, and again for another     Q: Send them back");
		}
		return Game.IsPlayerBatting()
			? LOCTEXT("HelpBat", "Aim: WASD or arrows     Hit: Space     Lofted hit: Shift + Space     New match: R")
			: LOCTEXT("HelpWatch", "Enter: Skip to the end of this innings     New match: R");
	}
}

#undef LOCTEXT_NAMESPACE
