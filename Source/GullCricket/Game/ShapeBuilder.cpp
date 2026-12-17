#include "Game/ShapeBuilder.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UStaticMeshComponent* GullShapes::Add(AActor* Owner, USceneComponent* Parent, FName Name, EShape Shape, const FVector& SizeCm, const FVector& Location, const FRotator& Rotation)
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	UStaticMeshComponent* Mesh = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Mesh->SetupAttachment(Parent);
	Mesh->SetStaticMesh(Shape == EShape::Cube ? Cube.Object : Shape == EShape::Sphere ? Sphere.Object : Cylinder.Object);
	// The basic shapes are all 100 cm across.
	Mesh->SetRelativeScale3D(SizeCm / 100.f);
	Mesh->SetRelativeLocationAndRotation(Location, Rotation);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	return Mesh;
}

UMaterialInstanceDynamic* GullShapes::Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Glow)
{
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Surface.M_Surface"));
	UMaterialInstanceDynamic* Instance = Material ? Mesh->CreateDynamicMaterialInstance(0, Material) : nullptr;
	if (Instance)
	{
		Instance->SetVectorParameterValue(TEXT("Color"), Color);
		Instance->SetScalarParameterValue(TEXT("Glow"), Glow);
	}
	return Instance;
}

UMaterialInstanceDynamic* GullShapes::PaintNet(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Opacity)
{
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Net.M_Net"));
	UMaterialInstanceDynamic* Instance = Material ? Mesh->CreateDynamicMaterialInstance(0, Material) : nullptr;
	if (Instance)
	{
		Instance->SetVectorParameterValue(TEXT("Color"), Color);
		Instance->SetScalarParameterValue(TEXT("Opacity"), Opacity);
	}
	Mesh->SetCastShadow(false);
	return Instance;
}
