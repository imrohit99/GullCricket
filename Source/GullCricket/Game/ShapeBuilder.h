#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialInstanceDynamic;
class USceneComponent;
class UStaticMeshComponent;

/** Builds placeholder art from the engine's basic shapes. Final art will replace these in Blueprints. */
namespace GullShapes
{
	enum class EShape : uint8
	{
		Cube,
		Sphere,
		Cylinder
	};

	/** Adds a shape of the given size in cm. Call from an actor's constructor. It has no collision, because ball flight is worked out in code. */
	UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, FName Name, EShape Shape, const FVector& SizeCm, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator);

	/** Gives a shape the surface material in one colour. Glow above 0 makes it shine. */
	UMaterialInstanceDynamic* Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Glow = 0.f);

	/** Gives a shape the see-through net material. */
	UMaterialInstanceDynamic* PaintNet(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Opacity);
}
