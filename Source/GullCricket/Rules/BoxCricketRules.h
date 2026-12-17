#pragma once

#include "CoreMinimal.h"
#include "Rules/DeliveryTypes.h"
#include "Rules/HouseRules.h"

/** Turns what happened on a ball into a result. Uses no world, actors or graphics. */
class GULLCRICKET_API FBoxCricketRules
{
public:
	static FDeliveryResult Resolve(const FHouseRules& Rules, TConstArrayView<FDeliveryEvent> Events, bool bFreeHit);

	/** True when touching this net ends the ball. */
	static bool NetEndsBall(ENetType Net) { return Net == ENetType::Straight || Net == ENetType::Roof; }
};
