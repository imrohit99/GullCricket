#include "Rules/BoxCricketRules.h"

FDeliveryResult FBoxCricketRules::Resolve(const FHouseRules& Rules, TConstArrayView<FDeliveryEvent> Events, bool bFreeHit)
{
	FDeliveryResult Result;

	bool bNoBall = false;
	bool bWideCalled = false;
	bool bTouchedNet = false;
	bool bDead = false;
	bool bFielded = false;
	int32 BouncesOffBat = 0;
	int32 BestNetRuns = 0;
	int32 CompletedRuns = 0;
	ENetType BestNet = ENetType::None;
	EDismissal Dismissal = EDismissal::None;

	for (const FDeliveryEvent& Event : Events)
	{
		// Nothing after a dead ball counts.
		if (bDead)
		{
			break;
		}

		switch (Event.Type)
		{
		case EDeliveryEventType::NoBallCalled:
			bNoBall = true;
			break;

		case EDeliveryEventType::WideCalled:
			bWideCalled = true;
			break;

		case EDeliveryEventType::HitBat:
			Result.bHitBat = true;
			break;

		case EDeliveryEventType::Bounced:
			BouncesOffBat += Result.bHitBat ? 1 : 0;
			break;

		case EDeliveryEventType::HitNet:
			// A throw that goes astray does not score off the nets.
			if (Result.bHitBat && !bFielded)
			{
				int32 NetRuns = 0;
				switch (Event.Net)
				{
				case ENetType::Side:
					NetRuns = Rules.SideNetRuns;
					break;
				case ENetType::Keeper:
					NetRuns = Rules.KeeperNetRuns;
					break;
				case ENetType::Straight:
					NetRuns = (BouncesOffBat > 0 || bTouchedNet) ? Rules.StraightNetBouncedRuns : Rules.StraightNetFullRuns;
					break;
				case ENetType::Roof:
					if (Rules.bRoofIsOut)
					{
						Dismissal = EDismissal::HitRoof;
					}
					break;
				default:
					break;
				}

				// Only the best net score counts. Net scores are never added together.
				if (NetRuns > BestNetRuns)
				{
					BestNetRuns = NetRuns;
					BestNet = Event.Net;
				}
			}
			bTouchedNet = true;
			bDead = NetEndsBall(Event.Net);
			break;

		case EDeliveryEventType::StumpsBroken:
			// A ball that comes back off a net cannot bowl the batter.
			if (!bTouchedNet)
			{
				Dismissal = EDismissal::Bowled;
				bDead = true;
			}
			break;

		case EDeliveryEventType::Caught:
			if (Result.bHitBat)
			{
				const bool bNetAllowed = !bTouchedNet || Rules.bNetCatchIsOut;
				const bool bBounceAllowed = BouncesOffBat == 0 || (BouncesOffBat == 1 && Rules.bOneBounceCatchIsOut);
				if (bNetAllowed && bBounceAllowed)
				{
					Dismissal = EDismissal::Caught;
					bDead = true;
				}
			}
			bFielded = true;
			break;

		case EDeliveryEventType::Fielded:
			bFielded = true;
			break;

		case EDeliveryEventType::RunCompleted:
			++CompletedRuns;
			break;

		case EDeliveryEventType::RunOut:
			Dismissal = EDismissal::RunOut;
			Result.bStrikerOut = Event.bStrikerOut;
			Result.bAtBattersEnd = Event.bAtBattersEnd;
			bDead = true;
			break;

		case EDeliveryEventType::Stumped:
			Dismissal = EDismissal::Stumped;
			bDead = true;
			break;
		}
	}

	// 1. Wide or no-ball. A no-ball outranks a wide, and a ball that was hit is never wide.
	if (bNoBall)
	{
		Result.Extra = EExtraType::NoBall;
		Result.PenaltyRuns = Rules.NoBallRuns;
	}
	else if (bWideCalled && !Result.bHitBat)
	{
		Result.Extra = EExtraType::Wide;
		Result.PenaltyRuns = Rules.WideRuns;
	}

	// 2. Dismissal. Only a run out stands on a no-ball or free hit. A batter can also be stumped off a wide.
	const bool bWide = Result.Extra == EExtraType::Wide;
	const bool bProtected = bNoBall || bFreeHit || (bWide && Dismissal != EDismissal::Stumped);
	if (!bProtected || Dismissal == EDismissal::RunOut)
	{
		Result.Dismissal = Dismissal;
	}

	// 3 and 4. Net score, then completed runs. Any dismissal but a run out cancels both.
	if (Result.Dismissal == EDismissal::None || Result.Dismissal == EDismissal::RunOut)
	{
		if (Result.bHitBat)
		{
			// The net behind the bowler is a boundary, so runs taken on the way do not add to it.
			Result.BatRuns = BestNet == ENetType::Straight ? BestNetRuns : BestNetRuns + CompletedRuns;
			Result.ScoringNet = BestNet;
		}
		else
		{
			Result.ByeRuns = CompletedRuns;
		}
	}

	// A free hit carries over when it was not a legal ball.
	Result.bNextBallIsFreeHit = Rules.bFreeHitAfterNoBall && (bNoBall || (bFreeHit && !Result.IsLegal()));
	return Result;
}
