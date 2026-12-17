#include "Game/ShapeBuilder.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	UStaticMeshComponent* AddComponent(AActor* Owner, USceneComponent* Parent, FName Name, UStaticMesh* Shape, const FVector& Location, const FRotator& Rotation)
	{
		UStaticMeshComponent* Mesh = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Shape);
		Mesh->SetRelativeLocationAndRotation(Location, Rotation);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		return Mesh;
	}

	UMaterialInstanceDynamic* MakeInstance(UStaticMeshComponent* Mesh, const TCHAR* Name)
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name));
		return Material && Mesh ? Mesh->CreateDynamicMaterialInstance(0, Material) : nullptr;
	}

	UMaterialInstanceDynamic* MakeTextured(UStaticMeshComponent* Mesh, const TCHAR* Name, const TCHAR* TextureSet, const FLinearColor& Tint, float TileCm)
	{
		UMaterialInstanceDynamic* Instance = MakeInstance(Mesh, Name);
		if (!Instance)
		{
			return nullptr;
		}
		const TCHAR* const Slots[][2] = { { TEXT("ColorMap"), TEXT("D") }, { TEXT("NormalMap"), TEXT("N") }, { TEXT("RoughMap"), TEXT("R") } };
		for (const TCHAR* const (&Slot)[2] : Slots)
		{
			const FString Asset = FString::Printf(TEXT("T_%s_%s"), TextureSet, Slot[1]);
			if (UTexture* Texture = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Textures/%s.%s"), *Asset, *Asset)))
			{
				Instance->SetTextureParameterValue(Slot[0], Texture);
				// Some scans cover a wide strip, so they must not be squeezed into a square.
				Instance->SetScalarParameterValue(TEXT("Aspect"), Texture->GetSurfaceHeight() / FMath::Max(1.f, Texture->GetSurfaceWidth()));
			}
		}
		Instance->SetVectorParameterValue(TEXT("Tint"), Tint);
		Instance->SetScalarParameterValue(TEXT("TileCm"), TileCm);
		// The basic shapes are 100 cm across, so their scale gives their size. Modelled meshes are already full size.
		const FVector Size = Mesh->GetRelativeScale3D() * 100.0;
		Instance->SetVectorParameterValue(TEXT("SizeCm"), FLinearColor(Size.X, Size.Y, Size.Z));
		return Instance;
	}
}

UStaticMeshComponent* GullShapes::Add(AActor* Owner, USceneComponent* Parent, FName Name, EShape Shape, const FVector& SizeCm, const FVector& Location, const FRotator& Rotation)
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	UStaticMeshComponent* Mesh = AddComponent(Owner, Parent, Name, Shape == EShape::Cube ? Cube.Object : Shape == EShape::Sphere ? Sphere.Object : Cylinder.Object, Location, Rotation);
	Mesh->SetRelativeScale3D(SizeCm / 100.f);
	return Mesh;
}

UStaticMeshComponent* GullShapes::AddMesh(AActor* Owner, USceneComponent* Parent, FName Name, const TCHAR* MeshPath, const FVector& Location, const FRotator& Rotation)
{
	ConstructorHelpers::FObjectFinder<UStaticMesh> Found(MeshPath);
	return AddComponent(Owner, Parent, Name, Found.Object, Location, Rotation);
}

UMaterialInstanceDynamic* GullShapes::Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Glow)
{
	UMaterialInstanceDynamic* Instance = MakeInstance(Mesh, TEXT("M_Surface"));
	if (Instance)
	{
		Instance->SetVectorParameterValue(TEXT("Color"), Color);
		Instance->SetScalarParameterValue(TEXT("Glow"), Glow);
	}
	return Instance;
}

UMaterialInstanceDynamic* GullShapes::PaintTextured(UStaticMeshComponent* Mesh, const TCHAR* TextureSet, const FLinearColor& Tint, float TileCm)
{
	return MakeTextured(Mesh, TEXT("M_Textured"), TextureSet, Tint, TileCm);
}

UMaterialInstanceDynamic* GullShapes::PaintBuilding(UStaticMeshComponent* Mesh, const TCHAR* TextureSet, const FLinearColor& Tint, float Seed)
{
	UMaterialInstanceDynamic* Instance = MakeTextured(Mesh, TEXT("M_Building"), TextureSet, Tint, 300.f);
	if (Instance)
	{
		Instance->SetScalarParameterValue(TEXT("Seed"), Seed);
	}
	return Instance;
}

UMaterialInstanceDynamic* GullShapes::PaintNet(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Opacity)
{
	UMaterialInstanceDynamic* Instance = MakeInstance(Mesh, TEXT("M_Net"));
	if (Instance)
	{
		Instance->SetVectorParameterValue(TEXT("Color"), Color);
		Instance->SetScalarParameterValue(TEXT("Opacity"), Opacity);
	}
	Mesh->SetCastShadow(false);
	return Instance;
}
