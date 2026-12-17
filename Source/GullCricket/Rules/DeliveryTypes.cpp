#include "Rules/DeliveryTypes.h"

FString FDeliveryResult::ToShortString() const
{
	const int32 Runs = RunsThatMoveStrike();
	if (Extra == EExtraType::Wide)
	{
		return FString::Printf(TEXT("%dwd"), PenaltyRuns + ByeRuns);
	}

	FString Text = FString::FromInt(Runs);
	if (IsWicket())
	{
		Text = Runs > 0 ? FString::Printf(TEXT("W+%d"), Runs) : FString(TEXT("W"));
	}

	if (Extra == EExtraType::NoBall)
	{
		return Runs > 0 || IsWicket() ? TEXT("nb+") + Text : FString(TEXT("nb"));
	}
	return Text;
}
