#include "Game/CricketerBody.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Game/ShapeBuilder.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** The people who can play, and what their clothes are like. Scripts/create_players.py imports them. */
	struct FPerson
	{
		const TCHAR* Name;
		/** How bright their own shirt and trousers are, which the kit colours are worked out from. */
		float ShirtLight;
		float TrouserLight;
		/** The height of the bottom of the shirt, in cm. */
		float Hem;
		/** Wears a cap of their own. */
		bool bOwnCap;
	};
	const FPerson People[] = {
		{ TEXT("Male_Adult_10"), 0.054f, 0.022f, 89.f, false },
		{ TEXT("Male_Adult_17"), 0.265f, 0.038f, 88.f, true },
		{ TEXT("Male_Adult_12"), 0.045f, 0.194f, 90.f, false },
		{ TEXT("Male_Adult_11"), 0.020f, 0.140f, 88.f, false },
		{ TEXT("Male_Adult_16"), 0.088f, 0.149f, 87.f, false },
		{ TEXT("Male_Adult_08"), 0.362f, 0.021f, 86.f, false },
		{ TEXT("Female_Adult_17"), 0.263f, 0.311f, 84.f, false },
	};

	const FPerson& PersonFor(int32 Look)
	{
		return People[Look % UE_ARRAY_COUNT(People)];
	}
}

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
	// The body faces +Y, and actors face +X.
	SetRelativeRotation(FRotator(0.f, -90.f, 0.f));

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/Characters/Rocketbox/A_Idle.A_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> JogAnim(TEXT("/Game/Characters/Rocketbox/A_Jog.A_Jog"));
	Idle = IdleAnim.Object;
	Jog = JogAnim.Object;
}

void UCricketerBody::BuildParts(AActor* Owner, bool bInBatter, int32 InLook)
{
	bBatter = bInBatter;
	Look = InLook;

	const FString Person = FString::Printf(TEXT("SKM_%s"), PersonFor(Look).Name);
	ConstructorHelpers::FObjectFinder<USkeletalMesh> Found(*FString::Printf(TEXT("/Game/Characters/Rocketbox/%s.%s"), *Person, *Person));
	SetSkeletalMeshAsset(Found.Object);
	SetAnimInstanceClass(UCricketerAnim::StaticClass());

	const FString Name = GetName();
	Hat = GullShapes::AddMesh(Owner, this, FName(*(Name + TEXT("Hat"))), bBatter ? TEXT("/Game/Meshes/SM_Helmet.SM_Helmet") : TEXT("/Game/Meshes/SM_Cap.SM_Cap"));
	if (bBatter)
	{
		for (const TCHAR* Side : { TEXT("R"), TEXT("L") })
		{
			Pads.Add(GullShapes::AddMesh(Owner, this, FName(*(Name + TEXT("Pad") + Side)), TEXT("/Game/Meshes/SM_Pad.SM_Pad")));
		}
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
	// Pose the body after its owner has moved the bat, or the hands trail a frame behind it.
	AddTickPrerequisiteActor(GetOwner());
	if (UCricketerAnim* Anim = Cast<UCricketerAnim>(GetAnimInstance()))
	{
		Anim->Idle = Idle;
		Anim->Jog = Jog;
		// Nobody breathes in step.
		Anim->StartTime = 0.1f + Look * 0.73f;
	}
	// Hats and pads are modelled facing +X. A hat is centred on the head, and a pad on the knee.
	PlaceOn(Hat, TEXT("Bip01-Head"), FVector(0.f, 2.2f, 11.f), bBatter ? 1.f : 1.04f);
	Hat->SetVisibility(bBatter || !PersonFor(Look).bOwnCap);
	if (bBatter)
	{
		PlaceOn(Pads[0], TEXT("Bip01-R-Calf"), FVector(0.f, 0.5f, 0.f), 1.f);
		PlaceOn(Pads[1], TEXT("Bip01-L-Calf"), FVector(0.f, 0.5f, 0.f), 1.f);
		for (UStaticMeshComponent* Pad : Pads)
		{
			GullShapes::PaintTextured(Pad, TEXT("Fabric081C"), FLinearColor(1.25f, 1.22f, 1.12f), 22.f);
		}
		GullShapes::PaintTextured(Blade, TEXT("Wood095"), FLinearColor(1.15f, 1.05f, 0.85f), 60.f);
		GullShapes::Paint(Grip, FLinearColor(0.02f, 0.02f, 0.025f));
	}
}

void UCricketerBody::PlaceOn(UStaticMeshComponent* Part, FName Bone, const FVector& Offset, float Scale)
{
	if (!Part || !GetSkeletalMeshAsset())
	{
		return;
	}
	const FReferenceSkeleton& Skeleton = GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Index = Skeleton.FindBoneIndex(Bone);
	if (Index == INDEX_NONE)
	{
		return;
	}
	const FTransform Joint = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Index);
	const FTransform Place(FRotator(0.f, 90.f, 0.f), Joint.GetLocation() + Offset, FVector(Scale));
	Part->AttachToComponent(this, FAttachmentTransformRules::KeepRelativeTransform, Bone);
	Part->SetRelativeTransform(Place.GetRelativeTransform(Joint));
}

void UCricketerBody::Wear(const FTeamKit& Kit)
{
	const FPerson& Person = PersonFor(Look);
	auto Dress = [&](int32 Slot, const TCHAR* Material, const TCHAR* Part) -> UMaterialInstanceDynamic*
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Material, Material));
		if (!Base || Slot >= GetNumMaterials())
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, this);
		for (const TCHAR* Kind : { TEXT("D"), TEXT("N") })
		{
			const FString Name = FString::Printf(TEXT("T_%s_%s_%s"), Person.Name, Part, Kind);
			if (UTexture* Texture = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Characters/Rocketbox/Textures/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Instance->SetTextureParameterValue(FName(FString::Printf(TEXT("Map%s"), Kind)), Texture);
			}
		}
		SetMaterial(Slot, Instance);
		return Instance;
	};
	if (UMaterialInstanceDynamic* Cloth = Dress(0, TEXT("M_Player"), TEXT("body")))
	{
		Cloth->SetVectorParameterValue(TEXT("Shirt"), Kit.Shirt);
		Cloth->SetVectorParameterValue(TEXT("Trim"), Kit.Trim);
		Cloth->SetVectorParameterValue(TEXT("Trousers"), Kit.Trousers);
		Cloth->SetScalarParameterValue(TEXT("ShirtLight"), Person.ShirtLight);
		Cloth->SetScalarParameterValue(TEXT("TrouserLight"), Person.TrouserLight);
		Cloth->SetScalarParameterValue(TEXT("Hem"), Person.Hem);
		Cloth->SetScalarParameterValue(TEXT("Gloves"), bBatter || Look == 0 ? 1.f : 0.f);
	}
	Dress(1, TEXT("M_Head"), TEXT("head"));
	// Loose hair would stick out through a helmet.
	if (UMaterialInstanceDynamic* Hair = Dress(2, TEXT("M_Hair"), TEXT("opacity")))
	{
		Hair->SetScalarParameterValue(TEXT("Shown"), bBatter ? 0.f : 1.f);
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

void UCricketerBody::HoldBat(const CricketPoses::FBatting& Batting, float Running, bool bBothHands)
{
	if (!Bat)
	{
		return;
	}
	Wanted = Batting.Body;
	// The top hand is the left for a right-hander. The right hand is nearer the blade.
	Wanted.GripAxis = Batting.Blade;
	Wanted.RightHand = Batting.Hands + Batting.Blade * 6.5f;
	Wanted.LeftHand = Batting.Hands - Batting.Blade * 5.f;
	Wanted.RightGrip = 1.f;
	Wanted.LeftGrip = bBothHands ? 1.f : 0.f;
	FTransform InBody = Batting.BatTransform();

	if (Running > 0.01f)
	{
		// The arms swing with the jog, and the bat goes where the right hand takes it.
		FCricketerPose Jogging;
		Jogging.Run = 1.f;
		Jogging.Lean = 10.f;
		Jogging.RightCurl = 0.95f;
		Wanted = FCricketerPose::Blend(Wanted, Jogging, Running);
		const FVector Hand = ToBody(RightHandLocation());
		const FVector Hang = FVector(-0.12f, 0.75f, -0.62f).GetSafeNormal();
		const FTransform Carried(FRotationMatrix::MakeFromZX(-Hang, FVector(0.f, 0.6f, 0.8f)).ToQuat(), Hand - Hang * 5.f);
		InBody.Blend(InBody, Carried, Running);
	}
	Held = Batting;
	Held.Hands = InBody.GetLocation();
	Held.Blade = -InBody.GetRotation().GetAxisZ();
	Held.Face = InBody.GetRotation().GetAxisX();
	Bat->SetWorldTransform(InBody * GetComponentTransform());
	ApplyPose();
}

void UCricketerBody::ShowBody(bool bShow)
{
	SetVisibility(bShow);
	Hat->SetVisibility(bShow && (bBatter || !PersonFor(Look).bOwnCap));
	for (UStaticMeshComponent* Pad : Pads)
	{
		Pad->SetVisibility(bShow);
	}
}

FVector UCricketerBody::RightHandLocation() const
{
	const FTransform Hand = GetSocketTransform(TEXT("Bip01-R-Hand"));
	const FVector Fingers = GetSocketLocation(TEXT("Bip01-R-Finger2"));
	return Fingers + (Fingers - Hand.GetLocation()).GetSafeNormal() * 4.f;
}

float UCricketerBody::HeadHeight() const
{
	return GetSocketLocation(TEXT("Bip01-Head")).Z + 18.f;
}

TArray<FJointReading> UCricketerBody::ReadJoints() const
{
	TArray<FJointReading> Readings;
	if (!GetSkeletalMeshAsset())
	{
		return Readings;
	}
	const FReferenceSkeleton& Skeleton = GetSkeletalMeshAsset()->GetRefSkeleton();
	// Every limb bone runs along its own X, and elbows and knees are hinges about Z.
	auto Read = [&](const FString& Upper, const FString& Lower, bool bHinge)
	{
		const int32 UpperIndex = Skeleton.FindBoneIndex(FName(*Upper));
		const int32 LowerIndex = Skeleton.FindBoneIndex(FName(*Lower));
		if (UpperIndex == INDEX_NONE || LowerIndex == INDEX_NONE)
		{
			return;
		}
		const FQuat Now = GetBoneQuaternion(FName(*Upper)).Inverse() * GetBoneQuaternion(FName(*Lower));
		const FQuat Standing = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, UpperIndex).GetRotation().Inverse()
			* FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, LowerIndex).GetRotation();
		FJointReading& Reading = Readings.AddDefaulted_GetRef();
		Reading.Joint = FName(*Lower);
		const FQuat Change = bHinge ? Now : Standing.Inverse() * Now;
		const FVector Along = Change.RotateVector(FVector::ForwardVector);
		FQuat Swing;
		FQuat Twist;
		Change.ToSwingTwist(FVector::ForwardVector, Swing, Twist);
		Reading.Twist = FMath::RadiansToDegrees(FMath::UnwindRadians(2.0 * FMath::Atan2(Twist.X, Twist.W)));
		if (bHinge)
		{
			Reading.Bend = FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X));
			Reading.Sideways = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Along.Z, -1.0, 1.0)));
		}
		else
		{
			Reading.Bend = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Along.X, -1.0, 1.0)));
		}
	};
	for (const TCHAR* Side : { TEXT("R"), TEXT("L") })
	{
		const FString Prefix = FString::Printf(TEXT("Bip01-%s-"), Side);
		Read(Prefix + TEXT("UpperArm"), Prefix + TEXT("Forearm"), true);
		Read(Prefix + TEXT("Forearm"), Prefix + TEXT("Hand"), false);
		Read(Prefix + TEXT("Thigh"), Prefix + TEXT("Calf"), true);
		Read(Prefix + TEXT("Calf"), Prefix + TEXT("Foot"), false);
	}
	Read(TEXT("Bip01-Spine2"), TEXT("Bip01-Head"), false);
	return Readings;
}
