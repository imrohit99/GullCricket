#include "Game/ScoreboardWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "Game/BoxCricketGameState.h"

namespace
{
	const FLinearColor Panel(0.01f, 0.015f, 0.03f, 0.8f);
	const FLinearColor Gold(1.f, 0.72f, 0.16f);
	const FLinearColor Soft(0.75f, 0.8f, 0.88f);
	constexpr int32 MostMenuLines = 6;

	UTextBlock* AddText(UWidgetTree* Tree, UPanelWidget* Parent, int32 Size, const FLinearColor& Color, ETextJustify::Type Justify = ETextJustify::Left)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Font.OutlineSettings.OutlineSize = Size >= 20 ? 2 : 1;
		Font.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.75f);
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetJustification(Justify);
		Text->SetShadowOffset(FVector2D(1.0, 1.0));
		Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Parent->AddChild(Text);
		return Text;
	}

	UBorder* AddPanel(UWidgetTree* Tree, UCanvasPanel* Canvas, const FMargin& Padding)
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>();
		Border->SetBrushColor(Panel);
		Border->SetPadding(Padding);
		Canvas->AddChild(Border);
		return Border;
	}

	void Place(UWidget* Widget, const FVector2D& Anchor, const FVector2D& Offset)
	{
		UCanvasPanelSlot* CanvasSlot = CastChecked<UCanvasPanelSlot>(Widget->Slot);
		CanvasSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		CanvasSlot->SetAlignment(Anchor);
		CanvasSlot->SetPosition(Offset);
		CanvasSlot->SetAutoSize(true);
	}

	void Show(UWidget* Widget, bool bShow)
	{
		Widget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	void Say(UTextBlock* Text, const FString& Words)
	{
		Text->SetText(FText::FromString(Words));
	}

	/** "1 run" or "2 runs". */
	FString Count(int32 Number, const TCHAR* Thing)
	{
		return FString::Printf(TEXT("%d %s%s"), Number, Thing, Number == 1 ? TEXT("") : TEXT("s"));
	}

	const TCHAR* StyleName(EDeliveryStyle Style)
	{
		switch (Style)
		{
		case EDeliveryStyle::Fast:
			return TEXT("Fast");
		case EDeliveryStyle::Medium:
			return TEXT("Medium");
		case EDeliveryStyle::OffSpin:
			return TEXT("Off spin");
		default:
			return TEXT("Leg spin");
		}
	}

	const TCHAR* ReleaseName(EReleaseQuality Quality)
	{
		switch (Quality)
		{
		case EReleaseQuality::Perfect:
			return TEXT("Perfect release");
		case EReleaseQuality::Good:
			return TEXT("Good release");
		case EReleaseQuality::Overstepped:
			return TEXT("Too late, and over the line");
		default:
			return TEXT("Loose release");
		}
	}
}

TSharedRef<SWidget> UScoreboardWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = Canvas;

		ScorePanel = AddPanel(WidgetTree, Canvas, FMargin(22.f, 14.f));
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
		Say(FreeHit, TEXT("FREE HIT"));

		UVerticalBox* Centre = WidgetTree->ConstructWidget<UVerticalBox>();
		Canvas->AddChild(Centre);
		Place(Centre, FVector2D(0.5, 0.0), FVector2D(0.0, 100.0));
		Message = AddText(WidgetTree, Centre, 50, FLinearColor::White, ETextJustify::Center);
		Detail = AddText(WidgetTree, Centre, 20, FLinearColor(0.95f, 0.95f, 0.95f), ETextJustify::Center);

		BarPanel = AddPanel(WidgetTree, Canvas, FMargin(6.f));
		Place(BarPanel, FVector2D(0.5, 1.0), FVector2D(0.0, -96.0));
		USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>();
		BarSize->SetWidthOverride(460.f);
		BarSize->SetHeightOverride(22.f);
		BarPanel->AddChild(BarSize);
		Bar = WidgetTree->ConstructWidget<UProgressBar>();
		BarSize->AddChild(Bar);

		UBorder* HelpPanel = AddPanel(WidgetTree, Canvas, FMargin(18.f, 8.f));
		Place(HelpPanel, FVector2D(0.5, 1.0), FVector2D(0.0, -24.0));
		Help = AddText(WidgetTree, HelpPanel, 15, Soft, ETextJustify::Center);

		MenuPanel = AddPanel(WidgetTree, Canvas, FMargin(70.f, 36.f));
		Place(MenuPanel, FVector2D(0.5, 0.5), FVector2D(0.0, 0.0));
		UVerticalBox* MenuRows = WidgetTree->ConstructWidget<UVerticalBox>();
		MenuPanel->AddChild(MenuRows);
		MenuTitle = AddText(WidgetTree, MenuRows, 46, Gold, ETextJustify::Center);
		AddText(WidgetTree, MenuRows, 10, Soft);
		for (int32 Index = 0; Index < MostMenuLines; ++Index)
		{
			MenuLines.Add(AddText(WidgetTree, MenuRows, 24, Soft, ETextJustify::Center));
		}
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

void UScoreboardWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const ABoxCricketGameState* Game = GetWorld()->GetGameState<ABoxCricketGameState>();
	const float Fill = Game && Game->Menu == EGullMenu::None ? Game->ReleaseBar : -1.f;
	Show(BarPanel, Fill >= 0.f);
	if (Fill >= 0.f)
	{
		// Green close to full, and red once it is too late.
		Bar->SetPercent(FMath::Min(Fill, 1.f));
		Bar->SetFillColorAndOpacity(Fill > 1.04f ? FLinearColor(0.9f, 0.05f, 0.03f) : Fill > 0.92f ? FLinearColor(0.1f, 0.85f, 0.15f) : Gold);
	}
}

FString UScoreboardWidget::GetScoreText() const
{
	return Score->GetText().ToString();
}

FString UScoreboardWidget::GetMessageText() const
{
	return Message->GetText().ToString() + TEXT(" ") + Detail->GetText().ToString();
}

void UScoreboardWidget::ShowMenu(const ABoxCricketGameState& Game)
{
	Show(MenuPanel, Game.Menu != EGullMenu::None);
	Say(MenuTitle, Game.Menu == EGullMenu::Pause ? TEXT("PAUSED") : Game.Menu == EGullMenu::HouseRules ? TEXT("HOUSE RULES") : TEXT("GULLCRICKET"));
	for (int32 Index = 0; Index < MenuLines.Num(); ++Index)
	{
		const bool bUsed = Game.MenuItems.IsValidIndex(Index);
		Show(MenuLines[Index], bUsed);
		if (bUsed)
		{
			const bool bChosen = Index == Game.MenuChoice;
			Say(MenuLines[Index], bChosen ? TEXT(">  ") + Game.MenuItems[Index] + TEXT("  <") : Game.MenuItems[Index]);
			MenuLines[Index]->SetColorAndOpacity(FSlateColor(bChosen ? FLinearColor::White : Soft * 0.7f));
		}
	}
}

void UScoreboardWidget::Refresh()
{
	const ABoxCricketGameState* Game = GetWorld()->GetGameState<ABoxCricketGameState>();
	if (!Game || Game->Innings().Batters.IsEmpty())
	{
		return;
	}
	const FInningsState& Innings = Game->Innings();
	ShowMenu(*Game);
	Show(ScorePanel, Game->IsPlaying() || Game->Phase == EMatchPhase::Finished);

	const FString Who = Game->IsPlayerBatting() ? TEXT("YOU ARE BATTING") : TEXT("YOU ARE BOWLING");
	Say(Side, Game->Eliminator > 0 ? TEXT("ELIMINATOR  -  ") + Who : Who);
	Say(Score, FString::Printf(TEXT("%d / %d"), Innings.Runs, Innings.Wickets));
	Say(Overs, FString::Printf(TEXT("Over %s of %d"), *Innings.OversText(Game->Rules), Game->Rules.OversPerInnings));
	Say(Chase, FString::Printf(TEXT("%s %d from %d"), Game->IsPlayerBatting() ? TEXT("Need") : TEXT("They need"), Innings.RunsNeeded(), Innings.BallsLeft(Game->Rules)));
	Show(Chase, Innings.Target > 0 && !Innings.IsOver());

	FString Balls;
	for (const FDeliveryResult& Result : Innings.ThisOver)
	{
		Balls += (Balls.IsEmpty() ? TEXT("") : TEXT("   ")) + Result.ToShortString();
	}
	Say(ThisOver, Balls.IsEmpty() ? FString(TEXT("New over")) : Balls);

	const FBatterFigures& Batter = Innings.Batters[Innings.Striker];
	Say(BatterLine, FString::Printf(TEXT("Batter %d: %d off %d"), Innings.Striker + 1, Batter.Runs, Batter.Balls));
	Show(FreeHit, Innings.bFreeHit && !Innings.IsOver());

	const bool bClear = Game->Menu == EGullMenu::None;
	Say(Message, bClear ? MessageFor(*Game) : FString());
	Say(Detail, bClear ? DetailFor(*Game) : FString());
	Say(Help, HelpFor(*Game));
}

FString UScoreboardWidget::MessageFor(const ABoxCricketGameState& Game) const
{
	switch (Game.Phase)
	{
	case EMatchPhase::Toss:
		return TEXT("THE TOSS");
	case EMatchPhase::ChooseInnings:
		return TEXT("YOU WON THE TOSS");
	case EMatchPhase::TossLost:
		return TEXT("YOU LOST THE TOSS");
	case EMatchPhase::InningsBreak:
		return Game.Eliminator > 0 && !Game.Match.bSecondInnings ? TEXT("SCORES LEVEL!") : TEXT("INNINGS BREAK");
	case EMatchPhase::Finished:
		return (Game.Match.Outcome() == EMatchOutcome::FirstSideWins) == Game.bPlayerBatsFirst ? TEXT("YOU WIN!") : TEXT("COMPUTER WINS");
	case EMatchPhase::BallDead:
		break;
	default:
		return FString();
	}

	const FDeliveryResult& Result = Game.LastResult;
	switch (Result.Dismissal)
	{
	case EDismissal::Bowled:
		return TEXT("BOWLED!");
	case EDismissal::Caught:
		return TEXT("CAUGHT!");
	case EDismissal::RunOut:
		return TEXT("RUN OUT!");
	case EDismissal::Stumped:
		return TEXT("STUMPED!");
	case EDismissal::HitRoof:
		return TEXT("OUT! HIT THE ROOF");
	default:
		break;
	}
	if (Result.Extra == EExtraType::Wide)
	{
		return TEXT("WIDE");
	}
	const FString Prefix = Result.Extra == EExtraType::NoBall ? TEXT("NO-BALL  ") : TEXT("");
	if (Result.ScoringNet == ENetType::Straight)
	{
		return Prefix + (Result.BatRuns == Game.Rules.StraightNetFullRuns ? TEXT("SIX!") : TEXT("FOUR!"));
	}
	if (Result.BatRuns > 0)
	{
		return Prefix + Count(Result.BatRuns, TEXT("RUN")).ToUpper();
	}
	if (Result.ByeRuns > 0)
	{
		return Prefix + Count(Result.ByeRuns, TEXT("BYE")).ToUpper();
	}
	return Prefix.IsEmpty() ? TEXT("NO RUN") : TEXT("NO-BALL");
}

FString UScoreboardWidget::DetailFor(const ABoxCricketGameState& Game) const
{
	const FMatchState& Match = Game.Match;
	switch (Game.Phase)
	{
	case EMatchPhase::Toss:
		return TEXT("Press 1 for heads, or 2 for tails.");
	case EMatchPhase::ChooseInnings:
		return FString::Printf(TEXT("It was %s.  Press 1 to bat first, or 2 to bowl first and chase."), Game.bCoinWasHeads ? TEXT("heads") : TEXT("tails"));
	case EMatchPhase::TossLost:
		return FString::Printf(TEXT("It was %s.  The computer will %s first."), Game.bCoinWasHeads ? TEXT("heads") : TEXT("tails"), Game.bPlayerBatsFirst ? TEXT("bowl") : TEXT("bat"));
	case EMatchPhase::InningsBreak:
		if (!Match.bSecondInnings)
		{
			return FString::Printf(TEXT("One over each to decide it, with two wickets.  %s first."), Game.bPlayerBatsFirst ? TEXT("You bat") : TEXT("You bowl"));
		}
		return FString::Printf(TEXT("%s made %d for %d.  %s %d to win from %s."),
			Game.bPlayerBatsFirst ? TEXT("You") : TEXT("The computer"), Match.First.Runs, Match.First.Wickets,
			Game.bPlayerBatsFirst ? TEXT("The computer needs") : TEXT("You need"), Match.Second.Target, *Count(Match.Second.BallsLeft(Game.Rules), TEXT("ball")));
	case EMatchPhase::Finished:
	{
		const FString Margin = Match.Outcome() == EMatchOutcome::SecondSideWins
			? Count(Game.Rules.WicketsToEndInnings() - Match.Second.Wickets, TEXT("wicket"))
			: Count(Match.First.Runs - Match.Second.Runs, TEXT("run"));
		return FString::Printf(TEXT("Won %sby %s.  You %d/%d, computer %d/%d."), Game.Eliminator > 0 ? TEXT("the eliminator ") : TEXT(""), *Margin,
			Game.PlayerInnings().Runs, Game.PlayerInnings().Wickets, Game.ComputerInnings().Runs, Game.ComputerInnings().Wickets);
	}
	case EMatchPhase::DeliverySetup:
		return Game.IsPlayerBatting() ? FString() : FString::Printf(TEXT("%s.  Move the red spot to choose where it lands."), StyleName(Game.Style));
	case EMatchPhase::RunUp:
		return Game.IsPlayerBatting() ? FString() : Game.bReleased ? FString(ReleaseName(Game.ReleaseQuality)) : FString(TEXT("Press Space when the bar is full"));
	case EMatchPhase::BallLive:
		return Game.RunsThisBall > 0 ? Count(Game.RunsThisBall, TEXT("run")) : FString::Printf(TEXT("%.0f km/h"), Game.BallSpeedKph);
	case EMatchPhase::BallDead:
		break;
	default:
		return FString();
	}

	if (Game.bDropped)
	{
		return TEXT("Dropped catch!");
	}
	if (Game.bOverthrown)
	{
		return TEXT("Overthrow!");
	}
	if (!Game.IsPlayerBatting())
	{
		return Game.bSwung ? FString(ReleaseName(Game.ReleaseQuality)) : FString(TEXT("The batter left it"));
	}
	if (!Game.bSwung)
	{
		return TEXT("No shot played");
	}
	const FString When = FString::Printf(TEXT("%d ms %s"), FMath::RoundToInt(FMath::Abs(Game.TimingError) * 1000.f), Game.TimingError < 0.f ? TEXT("early") : TEXT("late"));
	switch (Game.Timing)
	{
	case ETimingQuality::Perfect:
		return TEXT("Perfect timing");
	case ETimingQuality::Good:
		return TEXT("Good timing, ") + When;
	case ETimingQuality::Edge:
		return TEXT("Edged, ") + When;
	default:
		return TEXT("Missed, ") + When;
	}
}

FString UScoreboardWidget::HelpFor(const ABoxCricketGameState& Game) const
{
	if (Game.Menu != EGullMenu::None)
	{
		return Game.Menu == EGullMenu::Main ? TEXT("Up and down: Move     Left and right: Change     Enter: Choose") : TEXT("Up and down: Move     Enter: Choose     Esc: Back");
	}
	switch (Game.Phase)
	{
	case EMatchPhase::Toss:
		return TEXT("1: Heads     2: Tails     Esc: Menu");
	case EMatchPhase::ChooseInnings:
		return TEXT("1: Bat first     2: Bowl first     Esc: Menu");
	case EMatchPhase::TossLost:
	case EMatchPhase::InningsBreak:
		return TEXT("Enter: Continue     Esc: Menu");
	case EMatchPhase::Finished:
		return TEXT("R: New match     Enter: Main menu");
	default:
		break;
	}
	if (Game.IsPlayerBatting())
	{
		return Game.bCanRun && Game.Phase == EMatchPhase::BallLive
			? TEXT("Space: Run, and again for another     Q: Send them back     Esc: Menu")
			: TEXT("Aim: WASD or arrows     Hit: Space     Lofted hit: Shift + Space     Esc: Menu");
	}
	return Game.Phase == EMatchPhase::DeliverySetup
		? TEXT("1: Fast   2: Medium   3: Off spin   4: Leg spin     Aim: WASD or arrows     Run in: Space     Enter: Skip innings")
		: TEXT("Space: Let go of the ball     Enter: Skip innings     Esc: Menu");
}
