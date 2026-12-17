#pragma once

#include "CoreMinimal.h"

/**
 * Where everything is, in centimetres.
 * The batter's stumps are at the origin. +X runs down the pitch to the bowler, and +Y is the off side for a right-hander.
 */
namespace GullBox
{
	constexpr float HalfWidth = 750.f;
	constexpr float Height = 600.f;
	constexpr float PitchLength = 1800.f;
	constexpr float KeeperNetX = -600.f;
	constexpr float StraightNetX = 2400.f;
	constexpr float PitchHalfWidth = 150.f;

	constexpr float StumpHeight = 71.1f;
	constexpr float StumpHalfWidth = 11.4f;
	constexpr float CreaseX = 122.f;

	constexpr float BallRadius = 3.3f;

	/** Where the bat meets the ball. */
	constexpr float ContactX = 100.f;

	constexpr float WideLineY = 80.f;
	constexpr float WideHeight = 200.f;
}
