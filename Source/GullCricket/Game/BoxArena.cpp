#include "Game/BoxArena.h"
#include "Components/StaticMeshComponent.h"
#include "Flight/BoxGeometry.h"
#include "Game/ShapeBuilder.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	using GullShapes::EShape;

	constexpr float NetOpacity = 0.45f;
	const FLinearColor SideNetColor(0.25f, 0.55f, 1.f);
	const FLinearColor StraightNetColor(1.f, 0.6f, 0.1f);
	const FLinearColor PlainNetColor(0.75f, 0.8f, 0.85f);

	/** Three stumps and two bails at each end. */
	constexpr int32 PartsPerEnd = 5;
}

ABoxArena::ABoxArena()
{
	using namespace GullBox;
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	const float Length = StraightNetX - KeeperNetX;
	const float MidX = (StraightNetX + KeeperNetX) * 0.5f;

	Turf.Add(GullShapes::Add(this, Root, TEXT("Street"), EShape::Cube, FVector(16000.f, 16000.f, 10.f), FVector(MidX, 0.f, -8.f)));
	Turf.Add(GullShapes::Add(this, Root, TEXT("Turf"), EShape::Cube, FVector(Length, HalfWidth * 2.f, 10.f), FVector(MidX, 0.f, -5.f)));
	Turf.Add(GullShapes::Add(this, Root, TEXT("Pitch"), EShape::Cube, FVector(PitchLength + 300.f, PitchHalfWidth * 2.f, 10.f), FVector(PitchLength * 0.5f, 0.f, -4.5f)));

	auto AddLine = [&](const TCHAR* Name, const FVector& Size, const FVector& Location)
	{
		Lines.Add(GullShapes::Add(this, Root, Name, EShape::Cube, Size, Location));
	};
	AddLine(TEXT("BatterCrease"), FVector(5.f, PitchHalfWidth * 2.f, 1.f), FVector(CreaseX, 0.f, 0.6f));
	AddLine(TEXT("BatterStumpLine"), FVector(5.f, PitchHalfWidth * 2.f, 1.f), FVector(0.f, 0.f, 0.6f));
	AddLine(TEXT("BowlerCrease"), FVector(5.f, PitchHalfWidth * 2.f, 1.f), FVector(PitchLength - CreaseX, 0.f, 0.6f));
	AddLine(TEXT("BowlerStumpLine"), FVector(5.f, PitchHalfWidth * 2.f, 1.f), FVector(PitchLength, 0.f, 0.6f));
	AddLine(TEXT("WideOff"), FVector(CreaseX, 4.f, 1.f), FVector(CreaseX * 0.5f, WideLineY, 0.6f));
	AddLine(TEXT("WideLeg"), FVector(CreaseX, 4.f, 1.f), FVector(CreaseX * 0.5f, -WideLineY, 0.6f));

	auto AddNet = [&](const TCHAR* Name, ENetType Type, const FVector& Size, const FVector& Location)
	{
		Nets.Add(GullShapes::Add(this, Root, Name, EShape::Cube, Size, Location));
		FNetPanel& Panel = Panels.AddDefaulted_GetRef();
		Panel.Type = Type;
		Panel.SideY = Location.Y;
	};
	const float MidZ = Height * 0.5f;
	AddNet(TEXT("NetOff"), ENetType::Side, FVector(Length, 2.f, Height), FVector(MidX, HalfWidth, MidZ));
	AddNet(TEXT("NetLeg"), ENetType::Side, FVector(Length, 2.f, Height), FVector(MidX, -HalfWidth, MidZ));
	AddNet(TEXT("NetStraight"), ENetType::Straight, FVector(2.f, HalfWidth * 2.f, Height), FVector(StraightNetX, 0.f, MidZ));
	AddNet(TEXT("NetKeeper"), ENetType::Keeper, FVector(2.f, HalfWidth * 2.f, Height), FVector(KeeperNetX, 0.f, MidZ));
	AddNet(TEXT("NetRoof"), ENetType::Roof, FVector(Length, HalfWidth * 2.f, 2.f), FVector(MidX, 0.f, Height));

	for (int32 Index = 0; Index < 5; ++Index)
	{
		const float X = KeeperNetX + Length * Index / 4.f;
		for (const float Side : { -1.f, 1.f })
		{
			const FName Name(*FString::Printf(TEXT("Post%d%s"), Index, Side > 0.f ? TEXT("Off") : TEXT("Leg")));
			Posts.Add(GullShapes::Add(this, Root, Name, EShape::Cylinder, FVector(10.f, 10.f, Height), FVector(X, Side * (HalfWidth + 8.f), MidZ)));
		}
		const FName BeamName(*FString::Printf(TEXT("Beam%d"), Index));
		Posts.Add(GullShapes::Add(this, Root, BeamName, EShape::Cube, FVector(8.f, HalfWidth * 2.f + 16.f, 8.f), FVector(X, 0.f, Height + 6.f)));
	}

	for (int32 End = 0; End < 2; ++End)
	{
		const float X = End == 0 ? 0.f : PitchLength;
		const TCHAR* Prefix = End == 0 ? TEXT("Batter") : TEXT("Bowler");
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FName Name(*FString::Printf(TEXT("%sStump%d"), Prefix, Index));
			Stumps.Add(GullShapes::Add(this, Root, Name, EShape::Cylinder, FVector(3.6f, 3.6f, StumpHeight), FVector(X, (Index - 1) * 9.6f, StumpHeight * 0.5f)));
		}
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const FName Name(*FString::Printf(TEXT("%sBail%d"), Prefix, Index));
			Stumps.Add(GullShapes::Add(this, Root, Name, EShape::Cube, FVector(2.f, 10.f, 2.f), FVector(X, (Index - 0.5f) * 10.f, StumpHeight + 1.f)));
		}
	}
	for (const UStaticMeshComponent* Part : Stumps)
	{
		StumpHomes.Add(Part->GetRelativeTransform());
	}

	// A few plain buildings, so the box sits in a street and not in empty space.
	FRandomStream Random(11);
	for (int32 Index = 0; Index < 18; ++Index)
	{
		const float Angle = -75.f + Index * 9.f;
		const float Distance = Random.FRandRange(3600.f, 5200.f);
		const float Tall = Random.FRandRange(700.f, 2000.f);
		const FVector Place = FVector(MidX, 0.f, 0.f) + FRotator(0.f, Angle, 0.f).Vector() * Distance;
		const FName Name(*FString::Printf(TEXT("Building%d"), Index));
		Buildings.Add(GullShapes::Add(this, Root, Name, EShape::Cube, FVector(Random.FRandRange(600.f, 1000.f), Random.FRandRange(600.f, 1000.f), Tall), Place + FVector(0.f, 0.f, Tall * 0.5f), FRotator(0.f, Angle, 0.f)));
	}

	PitchMarker = GullShapes::Add(this, Root, TEXT("PitchMarker"), EShape::Cylinder, FVector(34.f, 34.f, 1.f), FVector(400.f, 0.f, 1.2f));
	PitchMarker->SetCastShadow(false);
	PitchMarker->SetVisibility(false);
}

void ABoxArena::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	GullShapes::Paint(Turf[0], FLinearColor(0.05f, 0.052f, 0.06f));
	GullShapes::Paint(Turf[1], FLinearColor(0.035f, 0.16f, 0.05f));
	GullShapes::Paint(Turf[2], FLinearColor(0.30f, 0.21f, 0.11f));
	for (UStaticMeshComponent* Line : Lines)
	{
		GullShapes::Paint(Line, FLinearColor(0.85f, 0.85f, 0.85f), 0.1f);
	}
	for (UStaticMeshComponent* Post : Posts)
	{
		GullShapes::Paint(Post, FLinearColor(0.08f, 0.1f, 0.14f));
	}
	for (UStaticMeshComponent* Part : Stumps)
	{
		GullShapes::Paint(Part, FLinearColor(0.9f, 0.62f, 0.25f), 0.15f);
	}
	const FLinearColor Walls[] = { FLinearColor(0.35f, 0.2f, 0.16f), FLinearColor(0.28f, 0.28f, 0.33f), FLinearColor(0.4f, 0.33f, 0.22f), FLinearColor(0.2f, 0.28f, 0.3f) };
	for (int32 Index = 0; Index < Buildings.Num(); ++Index)
	{
		GullShapes::Paint(Buildings[Index], Walls[Index % UE_ARRAY_COUNT(Walls)]);
	}
	GullShapes::Paint(PitchMarker, FLinearColor(1.f, 0.05f, 0.03f), 0.35f);

	NetMaterials.Reset();
	for (int32 Index = 0; Index < Nets.Num(); ++Index)
	{
		const ENetType Type = Panels[Index].Type;
		const FLinearColor Color = Type == ENetType::Side ? SideNetColor : Type == ENetType::Straight ? StraightNetColor : PlainNetColor;
		NetMaterials.Add(GullShapes::PaintNet(Nets[Index], Color, NetOpacity));
	}
}

void ABoxArena::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	for (int32 Index = 0; Index < Panels.Num(); ++Index)
	{
		if (Panels[Index].Flash > 0.f && NetMaterials.IsValidIndex(Index) && NetMaterials[Index])
		{
			Panels[Index].Flash = FMath::Max(0.f, Panels[Index].Flash - DeltaSeconds * 1.6f);
			NetMaterials[Index]->SetScalarParameterValue(TEXT("Opacity"), NetOpacity + Panels[Index].Flash * (1.f - NetOpacity));
			NetMaterials[Index]->SetScalarParameterValue(TEXT("Fill"), Panels[Index].Flash * 0.25f);
		}
	}

	if (StumpFall >= 0.f && StumpFall < 1.f)
	{
		StumpFall = FMath::Min(1.f, StumpFall + DeltaSeconds * 2.5f);
		const float Drop = StumpFall * StumpFall;
		for (int32 Index = 0; Index < PartsPerEnd; ++Index)
		{
			const int32 Part = Index + (bBowlersStumps ? PartsPerEnd : 0);
			const FTransform& Home = StumpHomes[Part];
			const float Spread = (Index % 3 - 1) * 25.f;
			const bool bBail = Index >= 3;
			FVector Location = Home.GetLocation() + FVector(-70.f * StumpFall, Spread * StumpFall, 0.f);
			Location.Z = FMath::Lerp(Home.GetLocation().Z + (bBail ? 60.f * StumpFall * (1.f - StumpFall) * 4.f : 0.f), 3.0, Drop);
			Stumps[Part]->SetRelativeLocationAndRotation(Location, FRotator(85.f * Drop, Spread * Drop, bBail ? 220.f * StumpFall : 0.f));
		}
	}

	if (PitchMarker->IsVisible())
	{
		MarkerPulse += DeltaSeconds * 6.f;
		const float Size = 0.34f + 0.05f * FMath::Sin(MarkerPulse);
		PitchMarker->SetRelativeScale3D(FVector(Size, Size, 0.01f));
	}
}

void ABoxArena::ShowPitchMarker(const FVector& Point)
{
	PitchMarker->SetRelativeLocation(FVector(Point.X, Point.Y, 1.2f));
	PitchMarker->SetVisibility(true);
}

void ABoxArena::HidePitchMarker()
{
	PitchMarker->SetVisibility(false);
}

void ABoxArena::BreakStumps(bool bBowlersEnd)
{
	bBowlersStumps = bBowlersEnd;
	StumpFall = 0.f;
}

void ABoxArena::ResetStumps()
{
	StumpFall = -1.f;
	for (int32 Index = 0; Index < Stumps.Num(); ++Index)
	{
		Stumps[Index]->SetRelativeTransform(StumpHomes[Index]);
	}
}

void ABoxArena::FlashNet(ENetType Net, float SideY)
{
	for (FNetPanel& Panel : Panels)
	{
		if (Panel.Type == Net && (Net != ENetType::Side || Panel.SideY * SideY > 0.f))
		{
			Panel.Flash = 1.f;
		}
	}
}
