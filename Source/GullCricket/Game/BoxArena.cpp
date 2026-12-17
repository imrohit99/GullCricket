#include "Game/BoxArena.h"
#include "Components/StaticMeshComponent.h"
#include "Flight/BoxGeometry.h"
#include "Game/ShapeBuilder.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	using GullShapes::EShape;

	constexpr float NetOpacity = 0.32f;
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
			Stumps.Add(GullShapes::AddMesh(this, Root, Name, TEXT("/Game/Meshes/SM_Stump.SM_Stump"), FVector(X, (Index - 1) * 9.6f, 0.f)));
		}
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const FName Name(*FString::Printf(TEXT("%sBail%d"), Prefix, Index));
			Stumps.Add(GullShapes::AddMesh(this, Root, Name, TEXT("/Game/Meshes/SM_Bail.SM_Bail"), FVector(X, (Index - 0.5f) * 10.f, StumpHeight + 1.f), FRotator(0.f, 0.f, 90.f)));
		}
	}
	for (const UStaticMeshComponent* Part : Stumps)
	{
		StumpHomes.Add(Part->GetRelativeTransform());
	}

	// Buildings all the way round, because the camera looks both ways. Some have a shop shutter at street level.
	FRandomStream Random(11);
	constexpr int32 BuildingCount = 26;
	for (int32 Index = 0; Index < BuildingCount; ++Index)
	{
		const float Angle = Index * 360.f / BuildingCount;
		const float Distance = Random.FRandRange(3000.f, 3900.f);
		const FVector Size(Random.FRandRange(700.f, 1000.f), Random.FRandRange(780.f, 1150.f), 380.f + 320.f * Random.RandRange(1, 4));
		const FRotator Facing(0.f, Angle, 0.f);
		const FVector Place = FVector(MidX, 0.f, 0.f) + Facing.Vector() * Distance;
		const FName Name(*FString::Printf(TEXT("Building%d"), Index));
		Buildings.Add(GullShapes::Add(this, Root, Name, EShape::Cube, Size, Place + FVector(0.f, 0.f, Size.Z * 0.5f), Facing));

		if (Index % 2 == 0)
		{
			const bool bDoor = Index % 4 == 0;
			const TCHAR* Shutter = bDoor
				? TEXT("/Game/Props/rollershutter_door/rollershutter_door_1k/StaticMeshes/rollershutter_door.rollershutter_door")
				: TEXT("/Game/Props/rollershutter_window_01/rollershutter_window_01_1k/StaticMeshes/rollershutter_window_01.rollershutter_window_01");
			const FVector Front = Place + Facing.RotateVector(FVector(-Size.X * 0.5f - 6.f, bDoor ? 0.f : 140.f, bDoor ? 0.f : 40.f));
			Props.Add(GullShapes::AddMesh(this, Root, FName(*FString::Printf(TEXT("Shutter%d"), Index)), Shutter, Front, FRotator(0.f, Angle - 90.f, 0.f)));
		}
	}

	const TCHAR* Bench = TEXT("/Game/Props/painted_wooden_bench/painted_wooden_bench_1k/StaticMeshes/painted_wooden_bench.painted_wooden_bench");
	const TCHAR* Crate = TEXT("/Game/Props/wooden_crate_01/wooden_crate_01_1k/StaticMeshes/wooden_crate_01.wooden_crate_01");
	const TCHAR* Lamp = TEXT("/Game/Props/street_lamp_02/street_lamp_02_1k/StaticMeshes/street_lamp_02.street_lamp_02");
	for (const float Side : { -1.f, 1.f })
	{
		const TCHAR* End = Side > 0.f ? TEXT("Off") : TEXT("Leg");
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Props.Add(GullShapes::AddMesh(this, Root, FName(*FString::Printf(TEXT("Bench%s%d"), End, Index)), Bench, FVector(500.f + Index * 420.f, Side * (HalfWidth + 150.f), 0.f), FRotator(0.f, Side > 0.f ? 0.f : 180.f, 0.f)));
		}
		Props.Add(GullShapes::AddMesh(this, Root, FName(*FString::Printf(TEXT("CrateA%s"), End)), Crate, FVector(1700.f, Side * (HalfWidth + 120.f), 0.f), FRotator(0.f, 20.f * Side, 0.f)));
		Props.Add(GullShapes::AddMesh(this, Root, FName(*FString::Printf(TEXT("CrateB%s"), End)), Crate, FVector(1705.f, Side * (HalfWidth + 122.f), 34.f), FRotator(0.f, -15.f * Side, 0.f)));
		for (const float X : { 150.f, 1650.f })
		{
			Props.Add(GullShapes::AddMesh(this, Root, FName(*FString::Printf(TEXT("Lamp%s%d"), End, static_cast<int32>(X))), Lamp, FVector(X, Side * (HalfWidth + 10.f), 450.f), FRotator(0.f, Side > 0.f ? 180.f : 0.f, 0.f)));
		}
	}

	PitchMarker = GullShapes::Add(this, Root, TEXT("PitchMarker"), EShape::Cylinder, FVector(34.f, 34.f, 1.f), FVector(400.f, 0.f, 1.2f));
	PitchMarker->SetCastShadow(false);
	PitchMarker->SetVisibility(false);
}

void ABoxArena::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	GullShapes::PaintTextured(Turf[0], TEXT("Cobblestone"), FLinearColor(0.95f, 0.9f, 0.85f), 300.f);
	if (UMaterialInstanceDynamic* Grass = GullShapes::PaintTextured(Turf[1], TEXT("GrassCut"), FLinearColor(0.85f, 1.25f, 0.9f), 230.f))
	{
		Grass->SetScalarParameterValue(TEXT("StripeCm"), 150.f);
		Grass->SetScalarParameterValue(TEXT("RoughScale"), 1.2f);
	}
	// The scan is orange clay. The tint dries it out to the pale brown of a rolled pitch.
	GullShapes::PaintTextured(Turf[2], TEXT("PackedClay"), FLinearColor(1.1f, 1.35f, 1.9f), 260.f);
	for (UStaticMeshComponent* Line : Lines)
	{
		GullShapes::Paint(Line, FLinearColor(0.85f, 0.85f, 0.85f), 0.05f);
	}
	for (UStaticMeshComponent* Post : Posts)
	{
		GullShapes::PaintTextured(Post, TEXT("Concrete034"), FLinearColor(0.16f, 0.2f, 0.26f), 120.f);
	}
	for (UStaticMeshComponent* Part : Stumps)
	{
		GullShapes::PaintTextured(Part, TEXT("Wood095"), FLinearColor(1.2f, 1.f, 0.75f), 40.f);
	}
	// Gain evens out how bright the scans are, so the wall colours below look the same on each.
	const struct { const TCHAR* Set; float Gain; } Sets[] = {
		{ TEXT("PlasterDamaged"), 0.8f }, { TEXT("BrickWorn"), 1.4f }, { TEXT("PlasterCracked"), 1.7f }, { TEXT("BrickPainted"), 1.1f }, { TEXT("PlasterDamaged"), 0.8f } };
	const FLinearColor Walls[] = { FLinearColor(0.85f, 0.72f, 0.5f), FLinearColor(1.f, 0.85f, 0.75f), FLinearColor(0.42f, 0.62f, 0.72f), FLinearColor(0.9f, 0.85f, 0.8f), FLinearColor(0.85f, 0.48f, 0.36f), FLinearColor(0.85f, 0.82f, 0.72f), FLinearColor(0.55f, 0.66f, 0.46f) };
	for (int32 Index = 0; Index < Buildings.Num(); ++Index)
	{
		const auto& Wall = Sets[Index % UE_ARRAY_COUNT(Sets)];
		GullShapes::PaintBuilding(Buildings[Index], Wall.Set, Walls[Index % UE_ARRAY_COUNT(Walls)] * Wall.Gain, Index * 7.3f);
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
		const float Size = (0.34f + 0.05f * FMath::Sin(MarkerPulse)) * MarkerSize;
		PitchMarker->SetRelativeScale3D(FVector(Size, Size, 0.01f));
	}
}

void ABoxArena::ShowPitchMarker(const FVector& Point, float Size)
{
	MarkerSize = Size;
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
