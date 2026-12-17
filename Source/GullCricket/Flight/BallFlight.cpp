#include "Flight/BallFlight.h"
#include "Flight/BoxGeometry.h"

namespace
{
	constexpr float Gravity = 981.f;
	/** Drag per centimetre travelled, for a tennis ball. */
	constexpr float Drag = 0.00013f;
	constexpr float TurfBounce = 0.56f;
	constexpr float TurfGrip = 0.84f;
	constexpr float NetBounce = 0.22f;
	constexpr float NetGrip = 0.55f;
	/** Slower than this, the ball rolls instead of bouncing. */
	constexpr float RollSpeed = 60.f;
	constexpr float RollingGripPerSecond = 0.55f;
}

void FBallFlight::Accelerate(FBallState& Ball)
{
	const float Speed = Ball.Velocity.Size();
	Ball.Velocity -= Ball.Velocity * (Drag * Speed * StepSeconds);
	Ball.Velocity.Z -= Gravity * StepSeconds;
}

void FBallFlight::Step(FBallState& Ball, TArray<FBallContact>& OutContacts, bool bStumpsStanding)
{
	using namespace GullBox;

	Accelerate(Ball);
	const FVector From = Ball.Position;
	FVector To = From + Ball.Velocity * StepSeconds;
	Ball.Time += StepSeconds;

	const float ImpactSpeed = Ball.Velocity.Size();
	auto AddContact = [&](EDeliveryEventType Type, ENetType Net, const FVector& Point)
	{
		FBallContact& Contact = OutContacts.AddDefaulted_GetRef();
		Contact.Type = Type;
		Contact.Net = Net;
		Contact.Position = Point;
		Contact.Time = Ball.Time;
		Contact.Speed = ImpactSpeed;
	};

	// Stumps. Test the exact point where the path crosses their line, so a fast ball cannot skip through.
	if (bStumpsStanding && (From.X > 0.f) != (To.X > 0.f))
	{
		const FVector Crossing = FMath::Lerp(From, To, From.X / (From.X - To.X));
		if (FMath::Abs(Crossing.Y) <= StumpHalfWidth + BallRadius && Crossing.Z <= StumpHeight + BallRadius)
		{
			AddContact(EDeliveryEventType::StumpsBroken, ENetType::None, Crossing);
			Ball.Velocity *= 0.35f;
			To = Crossing + Ball.Velocity * StepSeconds;
		}
	}

	// Nets. Each one is a flat wall, so clamp to it and send the ball back softly.
	auto BounceOffNet = [&](double& Coordinate, double& Speed, double& SlideA, double& SlideB, float Wall, float Direction, ENetType Net)
	{
		const float Limit = Wall - Direction * BallRadius;
		if ((Coordinate - Limit) * Direction > 0.f)
		{
			Coordinate = Limit;
			if (Speed * Direction > 0.f)
			{
				Speed *= -NetBounce;
				SlideA *= NetGrip;
				SlideB *= NetGrip;
				AddContact(EDeliveryEventType::HitNet, Net, To);
			}
		}
	};
	FVector& V = Ball.Velocity;
	BounceOffNet(To.X, V.X, V.Y, V.Z, StraightNetX, 1.f, ENetType::Straight);
	BounceOffNet(To.X, V.X, V.Y, V.Z, KeeperNetX, -1.f, ENetType::Keeper);
	BounceOffNet(To.Y, V.Y, V.X, V.Z, HalfWidth, 1.f, ENetType::Side);
	BounceOffNet(To.Y, V.Y, V.X, V.Z, -HalfWidth, -1.f, ENetType::Side);
	BounceOffNet(To.Z, V.Z, V.X, V.Y, Height, 1.f, ENetType::Roof);

	// Turf.
	if (To.Z < BallRadius)
	{
		To.Z = BallRadius;
		if (-V.Z > RollSpeed)
		{
			V.Z *= -TurfBounce;
			V.X *= TurfGrip;
			V.Y = V.Y * TurfGrip + Ball.SpinKick;
			Ball.SpinKick = 0.f;
			AddContact(EDeliveryEventType::Bounced, ENetType::None, To);
		}
		else
		{
			V.Z = 0.f;
			const float Keep = FMath::Pow(RollingGripPerSecond, StepSeconds);
			V.X *= Keep;
			V.Y *= Keep;
		}
	}

	Ball.Position = To;
}

bool FBallFlight::PredictAtX(FBallState Ball, float X, FBallState& OutAtX, float MaxSeconds)
{
	const bool bStartedBeyond = Ball.Position.X > X;
	const float EndTime = Ball.Time + MaxSeconds;
	TArray<FBallContact> Ignored;
	while (Ball.Time < EndTime)
	{
		Step(Ball, Ignored, false);
		if ((Ball.Position.X > X) != bStartedBeyond)
		{
			OutAtX = Ball;
			return true;
		}
	}
	return false;
}

bool FBallFlight::PredictFirstBounce(FBallState Ball, FVector& OutPoint, float MaxSeconds)
{
	const float EndTime = Ball.Time + MaxSeconds;
	TArray<FBallContact> Contacts;
	while (Ball.Time < EndTime)
	{
		Contacts.Reset();
		Step(Ball, Contacts, false);
		for (const FBallContact& Contact : Contacts)
		{
			if (Contact.Type == EDeliveryEventType::Bounced)
			{
				OutPoint = Contact.Position;
				return true;
			}
		}
	}
	return false;
}

FVector FBallFlight::AimAt(const FVector& Start, const FVector& Target, float Speed)
{
	// Steeper means shorter, so search the release angle until the bounce lands at the right distance.
	const FVector Flat = FVector(Target.X - Start.X, Target.Y - Start.Y, 0.f);
	const float Distance = Flat.Size();
	const FVector Heading = Flat.GetSafeNormal();

	float Low = -60.f;
	float High = 25.f;
	FVector Velocity = Heading * Speed;
	for (int32 Pass = 0; Pass < 24; ++Pass)
	{
		const float Degrees = (Low + High) * 0.5f;
		float Sine = 0.f;
		float Cosine = 1.f;
		FMath::SinCos(&Sine, &Cosine, FMath::DegreesToRadians(Degrees));
		Velocity = Heading * (Speed * Cosine) + FVector::UpVector * (Speed * Sine);

		FBallState Ball;
		Ball.Position = Start;
		Ball.Velocity = Velocity;
		FVector Landing;
		const bool bLands = PredictFirstBounce(Ball, Landing);
		const float Reached = bLands ? FVector::Dist2D(Start, Landing) : TNumericLimits<float>::Max();
		(Reached > Distance ? High : Low) = Degrees;
	}
	return Velocity;
}
