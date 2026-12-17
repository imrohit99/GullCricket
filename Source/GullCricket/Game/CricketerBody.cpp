#include "Game/CricketerBody.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Game/ShapeBuilder.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

FTeamKit FTeamKit::Player()
{
	return FTeamKit();
}

FTeamKit FTeamKit::Computer()
{
	FTeamKit Kit;
	Kit.Shirt = FLinearColor(0.62f, 0.02f, 0.03f);
	Kit.Trim = FLinearColor(0.9f, 0.9f, 0.9f);
	Kit.Trousers = FLinearColor(0.05f, 0.012f, 0.015f);
	return Kit;
}

UCricketerBody::UCricketerBody()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	bUseAttachParentBound = false;
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	// The mannequin faces +Y, and actors face +X.
	SetRelativeRotation(FRotator(0.f, -90.f, 0.f));

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> JogAnim(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"));
	Idle = IdleAnim.Object;
	Jog = JogAnim.Object;
}

void UCricketerBody::BuildParts(AActor* Owner, bool bInBatter, int32 InLook)
{
	bBatter = bInBatter;
	Look = InLook;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Quinn(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"));
	SetSkeletalMeshAsset(Look % 3 == 1 ? Quinn.Object : Manny.Object);
	SetAnimInstanceClass(UCricketerAnim::StaticClass());

	const FString Name = GetName();
	Hat = GullShapes::AddMesh(Owner, this, FName(*(Name + TEXT("Hat"))), bBatter ? TEXT("/Game/Meshes/SM_Helmet.SM_Helmet") : TEXT("/Game/Meshes/SM_Cap.SM_Cap"));
	if (bBatter)
	{
		Bat = Owner->CreateDefaultSubobject<USceneComponent>(FName(*(Name + TEXT("Bat"))));
		Bat->SetupAttachment(this);
		Bat->SetUsingAbsoluteLocation(true);
		Bat->SetUsingAbsoluteRotation(true);
		Blade = GullShapes::AddMesh(Owner, Bat, FName(*(Name + TEXT("Blade"))), TEXT("/Game/Meshes/SM_BatBlade.SM_BatBlade"));
		Grip = GullShapes::AddMesh(Owner, Bat, FName(*(Name + TEXT("Grip"))), TEXT("/Game/Meshes/SM_BatGrip.SM_BatGrip"));
	}
}

void UCricketerBody::BeginPlay()
{
	Super::BeginPlay();
	if (UCricketerAnim* Anim = Cast<UCricketerAnim>(GetAnimInstance()))
	{
		Anim->Idle = Idle;
		Anim->Jog = Jog;
		// Nobody breathes in step.
		Anim->StartTime = 0.1f + Look * 0.73f;
	}
	PlaceOnHead(Hat);
	if (bBatter)
	{
		GullShapes::PaintTextured(Blade, TEXT("Wood095"), FLinearColor(1.15f, 1.05f, 0.85f), 60.f);
		GullShapes::Paint(Grip, FLinearColor(0.02f, 0.02f, 0.025f));
	}
}

void UCricketerBody::PlaceOnHead(UStaticMeshComponent* Part)
{
	if (!Part || !GetSkeletalMeshAsset())
	{
		return;
	}
	const FReferenceSkeleton& Skeleton = GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 HeadBone = Skeleton.FindBoneIndex(TEXT("head"));
	if (HeadBone == INDEX_NONE)
	{
		return;
	}
	// Hats are modelled facing +X about the middle of the head. Work out where that is from the head bone.
	const FTransform Head = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, HeadBone);
	const FTransform Middle(FRotator(0.f, 90.f, 0.f), Head.GetLocation() + FVector(0.f, 2.5f, 8.5f));
	Part->AttachToComponent(this, FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
	Part->SetRelativeTransform(Middle.GetRelativeTransform(Head));
}

void UCricketerBody::Wear(const FTeamKit& Kit)
{
	const FLinearColor Skins[] = { FLinearColor(0.30f, 0.15f, 0.08f), FLinearColor(0.42f, 0.24f, 0.14f), FLinearColor(0.17f, 0.08f, 0.04f), FLinearColor(0.52f, 0.32f, 0.21f) };
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Player.M_Player"));
	if (!Material)
	{
		return;
	}
	UMaterialInstanceDynamic* Cloth = UMaterialInstanceDynamic::Create(Material, this);
	Cloth->SetVectorParameterValue(TEXT("Shirt"), Kit.Shirt);
	Cloth->SetVectorParameterValue(TEXT("Trim"), Kit.Trim);
	Cloth->SetVectorParameterValue(TEXT("Trousers"), Kit.Trousers);
	Cloth->SetVectorParameterValue(TEXT("Skin"), Skins[Look % UE_ARRAY_COUNT(Skins)]);
	Cloth->SetScalarParameterValue(TEXT("Pads"), bBatter ? 1.f : 0.f);
	Cloth->SetScalarParameterValue(TEXT("Gloves"), bBatter || Look == 0 ? 1.f : 0.f);
	for (int32 Slot = 0; Slot < GetNumMaterials(); ++Slot)
	{
		SetMaterial(Slot, Cloth);
	}
	GullShapes::PaintTextured(Hat, TEXT("Fabric081C"), Kit.Shirt * 0.8f, 30.f);
}

void UCricketerBody::ApplyPose()
{
	if (UCricketerAnim* Anim = Cast<UCricketerAnim>(GetAnimInstance()))
	{
		Anim->Pose = Wanted;
	}
}

void UCricketerBody::HoldBat(const FTransform& World, bool bBothHands)
{
	if (!Bat)
	{
		return;
	}
	Bat->SetWorldTransform(World);
	// The palms close round the handle, so each wrist stops a little short of it on the side the arm comes from.
	const FVector Chest = GetSocketLocation(TEXT("spine_05"));
	auto WristFor = [&](float Along)
	{
		const FVector Palm = World.TransformPosition(FVector(0.f, 0.f, Along));
		return ToBody(Palm + (Chest - Palm).GetSafeNormal() * 7.5f);
	};
	Wanted.RightHand = WristFor(-9.f);
	Wanted.LeftHand = WristFor(4.f);
	Wanted.RightReach = 1.f;
	Wanted.LeftReach = bBothHands ? 1.f : 0.f;
}

FVector UCricketerBody::RightHandLocation() const
{
	const FTransform Hand = GetSocketTransform(TEXT("hand_r"));
	const FVector Fingers = GetSocketLocation(TEXT("middle_01_r"));
	return Fingers + (Fingers - Hand.GetLocation()).GetSafeNormal() * 4.f;
}

float UCricketerBody::HeadHeight() const
{
	return GetSocketLocation(TEXT("head")).Z + 18.f;
}
