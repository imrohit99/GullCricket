#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialInstanceDynamic;
class USceneComponent;
class UStaticMeshComponent;

/** Builds and paints the scenery. Nothing here has collision, because ball flight is worked out in code. */
namespace GullShapes
{
	enum class EShape : uint8
	{
		Cube,
		Sphere,
		Cylinder
	};

	/** Adds a basic shape of the given size in cm. Call from an actor's constructor. */
	UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, FName Name, EShape Shape, const FVector& SizeCm, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator);

	/** Adds a modelled mesh at its own size. Call from an actor's constructor. */
	UStaticMeshComponent* AddMesh(AActor* Owner, USceneComponent* Parent, FName Name, const TCHAR* MeshPath, const FVector& Location = FVector::ZeroVector, const FRotator& Rotation = FRotator::ZeroRotator);

	/** One plain colour. Glow above 0 makes it shine. */
	UMaterialInstanceDynamic* Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Glow = 0.f);

	/** One of the sets in /Game/Textures, such as GrassCut. A cube is wrapped without stretching. */
	UMaterialInstanceDynamic* PaintTextured(UStaticMeshComponent* Mesh, const TCHAR* TextureSet, const FLinearColor& Tint, float TileCm);

	/** Walls with rows of windows. */
	UMaterialInstanceDynamic* PaintBuilding(UStaticMeshComponent* Mesh, const TCHAR* TextureSet, const FLinearColor& Tint, float Seed);

	/** See-through netting. */
	UMaterialInstanceDynamic* PaintNet(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Opacity);
}
