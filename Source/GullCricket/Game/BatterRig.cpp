#include "Game/BatterRig.h"
#include "AnimationRuntime.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Game/CricketerBody.h"
#include "Game/ShapeBuilder.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UObject/ConstructorHelpers.h"
#include "UnrealClient.h"

namespace
{
	/** What moves a bone of the rig. */
	enum class ERigRule : uint8
	{
		/** Stays where it is. */
		Root,
		/** Fixed to one joint. */
		Follow,
		/** Part way between two joints. */
		Between,
		/** Takes a share of the turn along a limb, so skin does not wring like a cloth. */
		Twist,
		/** Swells as a joint bends. */
		Muscle,
		Breath,
		Jaw,
		Eye,
		Lid,
		/** Stays flat on the ground when the heel lifts. */
		Toe,
		Bat,
		Look,
	};

	struct FRigBone
	{
		const TCHAR* Name;
		ERigRule Rule;
		const TCHAR* First;
		const TCHAR* Second;
		float Amount;
	};
	const FRigBone RigBones[] = {
#include "Game/BatterRigBones.inl"
	};

	/** Where the bat is laid out in the rig. */
	const FVector BatPlace(45.0, 40.0, 90.0);
	const FVector RigUp(0.0, 0.0, 1.0);
	const FVector RigLeft(1.0, 0.0, 0.0);

	/** Turns something about a point. */
	FTransform TurnedAbout(const FTransform& Thing, const FVector& Point, const FQuat& Turn)
	{
		return FTransform(Turn * Thing.GetRotation(), Point + Turn.RotateVector(Thing.GetLocation() - Point), Thing.GetScale3D());
	}

	/** How far A must turn about this axis to match B. */
	double TurnBetween(const FQuat& A, const FQuat& B, const FVector& Axis)
	{
		FQuat Swing;
		FQuat Twist;
		(B * A.Inverse()).ToSwingTwist(Axis, Swing, Twist);
		return FMath::UnwindRadians(2.0 * FMath::Atan2(FVector(Twist.X, Twist.Y, Twist.Z) | Axis, Twist.W));
	}
}

UBatterRig::UBatterRig()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Found(TEXT("/Game/Characters/BatterRig/SKM_BatterRig.SKM_BatterRig"));
	SetSkinnedAssetAndUpdate(Found.Object);
}

int32 UBatterRig::BoneCount() const
{
	return UE_ARRAY_COUNT(RigBones);
}

void UBatterRig::BeginPlay()
{
	Super::BeginPlay();
	const TMap<FName, FLinearColor> Colors = {
		{ TEXT("Rig_body"), FLinearColor(0.85f, 0.85f, 0.8f) }, { TEXT("Rig_twist"), FLinearColor(0.02f, 0.45f, 0.85f) }, { TEXT("Rig_muscle"), FLinearColor(0.8f, 0.05f, 0.03f) },
		{ TEXT("Rig_hand"), FLinearColor(0.95f, 0.5f, 0.04f) }, { TEXT("Rig_face"), FLinearColor(0.9f, 0.12f, 0.45f) }, { TEXT("Rig_bat"), FLinearColor(0.6f, 0.3f, 0.09f) },
		{ TEXT("Rig_kit"), FLinearColor(0.06f, 0.6f, 0.12f) }, { TEXT("Rig_ik"), FLinearColor(0.32f, 0.12f, 1.f) } };
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Rig.M_Rig")))
	{
		for (const FName Slot : GetMaterialSlotNames())
		{
			UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Material, this);
			const FLinearColor* Color = Colors.Find(Slot);
			Instance->SetVectorParameterValue(TEXT("Color"), Color ? *Color : FLinearColor::White);
			SetMaterial(GetMaterialIndex(Slot), Instance);
		}
	}
	if (const USkinnedAsset* Asset = GetSkinnedAsset())
	{
		const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
		Standing.SetNum(Skeleton.GetNum());
		for (int32 Index = 0; Index < Standing.Num(); ++Index)
		{
			Standing[Index] = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Index);
		}
	}
}

void UBatterRig::Follow(const UCricketerBody& Cricketer, const CricketPoses::FBatting& Batting, float Seconds)
{
	const USkinnedAsset* Asset = GetSkinnedAsset();
	const USkeletalMesh* Source = Cricketer.GetSkeletalMeshAsset();
	if (!Asset || !Source || Standing.IsEmpty() || BoneSpaceTransforms.Num() != Standing.Num())
	{
		return;
	}
	const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
	const FReferenceSkeleton& SourceSkeleton = Source->GetRefSkeleton();

	/** One of the cricketer's joints, as it stands and as it is now. */
	struct FDriver
	{
		FTransform Was;
		FTransform Now;
		FTransform Carry(const FTransform& Thing) const { return Thing * Was.Inverse() * Now; }
	};
	TMap<FName, FDriver> Drivers;
	auto Driver = [&](const TCHAR* Name) -> const FDriver&
	{
		FDriver* Known = Drivers.Find(Name);
		if (!Known)
		{
			const int32 Index = SourceSkeleton.FindBoneIndex(Name);
			Known = &Drivers.Add(Name);
			if (ensure(Index != INDEX_NONE))
			{
				Known->Was = FAnimationRuntime::GetComponentSpaceTransformRefPose(SourceSkeleton, Index);
				Known->Now = Cricketer.GetBoneTransform(FName(Name), RTS_Component);
				Known->Now.SetScale3D(FVector::OneVector);
			}
		}
		return *Known;
	};
	auto Place = [&](const TCHAR* Bone) { return Standing[Skeleton.FindBoneIndex(Bone)].GetLocation(); };

	const FDriver Head = Driver(TEXT("Bip01-Head"));
	const FVector HeadFront = (Head.Now.GetRotation() * Head.Was.GetRotation().Inverse()).RotateVector(FVector(0.0, 1.0, 0.0));
	const FVector HeadLeft = (Head.Now.GetRotation() * Head.Was.GetRotation().Inverse()).RotateVector(RigLeft);
	// A blink every few seconds, and a set jaw that opens a little with each breath.
	const float Blink = FMath::Max(0.f, 1.f - FMath::Abs(FMath::Fmod(Seconds + 0.6f, 2.3f) - 0.15f) / 0.12f);
	const float Breath = FMath::Sin(Seconds * 2.4f);
	const FTransform Bat = FTransform(-BatPlace) * Batting.BatTransform();

	TArray<FTransform> Now = Standing;
	for (const FRigBone& Bone : RigBones)
	{
		const int32 Index = Skeleton.FindBoneIndex(Bone.Name);
		if (Index == INDEX_NONE)
		{
			continue;
		}
		const FTransform& Rest = Standing[Index];
		FTransform& Out = Now[Index];
		switch (Bone.Rule)
		{
		case ERigRule::Root:
			break;
		case ERigRule::Follow:
			Out = Driver(Bone.First).Carry(Rest);
			break;
		case ERigRule::Between:
			Out.Blend(Driver(Bone.First).Carry(Rest), Driver(Bone.Second).Carry(Rest), Bone.Amount);
			break;
		case ERigRule::Twist:
		{
			const FDriver First = Driver(Bone.First);
			const FDriver Second = Driver(Bone.Second);
			const FString Child(Bone.Second);
			if (Child.EndsWith(TEXT("Hand")) || Child.EndsWith(TEXT("Foot")))
			{
				// On the limb above a wrist or ankle: take on a share of its turn.
				const FVector Axis = First.Now.GetRotation().GetAxisX();
				const FQuat Still = First.Now.GetRotation() * First.Was.GetRotation().Inverse() * Second.Was.GetRotation();
				Out = TurnedAbout(First.Carry(Rest), First.Now.GetLocation(), FQuat(Axis, TurnBetween(Still, Second.Now.GetRotation(), Axis) * Bone.Amount));
			}
			else
			{
				// On the limb below a shoulder or hip: give back a share of its own turn.
				const FQuat Still = First.Now.GetRotation() * First.Was.GetRotation().Inverse() * Second.Was.GetRotation();
				const FVector Axis = Second.Now.GetRotation().GetAxisX();
				const FQuat Swung = FQuat::FindBetweenNormals(Still.GetAxisX(), Axis) * Still;
				Out = TurnedAbout(Second.Carry(Rest), Second.Now.GetLocation(), FQuat(Axis, -TurnBetween(Swung, Second.Now.GetRotation(), Axis) * (1.f - Bone.Amount)));
			}
			break;
		}
		case ERigRule::Muscle:
		{
			const FDriver Limb = Driver(Bone.First);
			const FDriver Joint = Driver(Bone.Second);
			const FQuat Still = Limb.Now.GetRotation() * Limb.Was.GetRotation().Inverse() * Joint.Was.GetRotation();
			const float Bent = FMath::Clamp(Still.AngularDistance(Joint.Now.GetRotation()) / 2.3f, 0.f, 1.f);
			Out = Limb.Carry(Rest);
			Out.SetScale3D(FVector(1.f - 0.2f * Bent, 1.f + Bone.Amount * 2.f * Bent, 1.f + Bone.Amount * 2.f * Bent));
			break;
		}
		case ERigRule::Breath:
			Out = Driver(Bone.First).Carry(Rest);
			Out.AddToTranslation(Out.GetRotation().GetAxisX() * Breath * Bone.Amount);
			break;
		case ERigRule::Jaw:
			Out = TurnedAbout(Head.Carry(Rest), Head.Carry(FTransform(Place(TEXT("jaw")))).GetLocation(), FQuat(HeadLeft, FMath::DegreesToRadians((5.f + 3.f * Breath) * Bone.Amount)));
			break;
		case ERigRule::Eye:
		case ERigRule::Lid:
		{
			const TCHAR* Eye = FString(Bone.Name).EndsWith(TEXT("_l")) ? TEXT("eye_l") : TEXT("eye_r");
			const FVector Socket = Head.Carry(FTransform(Place(Eye))).GetLocation();
			const FQuat ToBall = FQuat::FindBetweenNormals(HeadFront, (Batting.Body.LookAt - Socket).GetSafeNormal());
			const float Share = FMath::Min(1.f, 0.5f / FMath::Max(0.01f, static_cast<float>(ToBall.GetAngle())));
			const FQuat Turn = Bone.Rule == ERigRule::Eye ? FQuat::Slerp(FQuat::Identity, ToBall, Share) : FQuat(HeadLeft, FMath::DegreesToRadians(-32.f * Blink * Bone.Amount));
			Out = TurnedAbout(Head.Carry(Rest), Socket, Turn);
			break;
		}
		case ERigRule::Toe:
		{
			const FDriver Foot = Driver(Bone.First);
			const FVector BallRest = Place(FString(Bone.Name).EndsWith(TEXT("_l")) ? TEXT("ball_l") : TEXT("ball_r"));
			const FVector Ball = Foot.Carry(FTransform(BallRest)).GetLocation();
			const FQuat Turned = Foot.Now.GetRotation() * Foot.Was.GetRotation().Inverse();
			FQuat Swing;
			FQuat Flat;
			Turned.ToSwingTwist(RigUp, Swing, Flat);
			// Toes bend back only while the ball of the foot is still on the ground.
			const FQuat Toes = FQuat::Slerp(Turned, Flat, FMath::GetMappedRangeValueClamped(FVector2D(16.0, 8.0), FVector2D(0.0, 1.0), Ball.Z));
			Out = FTransform(Toes * Rest.GetRotation(), Ball + Toes.RotateVector(Rest.GetLocation() - BallRest));
			break;
		}
		case ERigRule::Bat:
			Out = Rest * Bat;
			break;
		case ERigRule::Look:
		{
			const FVector Eyes = Head.Carry(FTransform(FVector(0.0, 9.4, 168.6))).GetLocation();
			Out.SetLocation(Eyes + (Batting.Body.LookAt - Eyes).GetSafeNormal() * 60.0);
			break;
		}
		}
	}
	for (int32 Index = 0; Index < Now.Num(); ++Index)
	{
		const int32 Parent = Skeleton.GetParentIndex(Index);
		BoneSpaceTransforms[Index] = Parent == INDEX_NONE ? Now[Index] : Now[Index].GetRelativeTransform(Now[Parent]);
	}
	MarkRefreshTransformDirty();
}

namespace
{
	constexpr float ClipSeconds = 10.f;
	constexpr float DriveFrom = 5.4f;
}

ABatterRigStage::ABatterRigStage()
{
	PrimaryActorTick.bCanEverTick = true;
	// After every body has been posed.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Rig = CreateDefaultSubobject<UBatterRig>(TEXT("Rig"));
	Rig->SetupAttachment(Root);
	Body = CreateDefaultSubobject<UCricketerBody>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->BuildParts(this, true, 3);
	Body->SetRelativeRotation(FRotator::ZeroRotator);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->PostProcessSettings.bOverride_AutoExposureMethod = true;
	Camera->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	Camera->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Camera->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
	Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	Camera->PostProcessSettings.MotionBlurAmount = 0.f;

	// A dark room with lines a metre apart on the floor.
	GullShapes::Add(this, Root, TEXT("Floor"), GullShapes::EShape::Cube, FVector(3000.f, 3000.f, 4.f), FVector(0.f, 0.f, -2.5f));
	GullShapes::Add(this, Root, TEXT("Ceiling"), GullShapes::EShape::Cube, FVector(3000.f, 3000.f, 4.f), FVector(0.f, 0.f, 1500.f));
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const FRotator Facing(0.f, Side * 90.f, 0.f);
		GullShapes::Add(this, Root, FName(*FString::Printf(TEXT("Wall%d"), Side)), GullShapes::EShape::Cube, FVector(4.f, 3000.f, 1600.f), Facing.RotateVector(FVector(1500.f, 0.f, 750.f)), Facing);
	}
	for (int32 Line = -6; Line <= 6; ++Line)
	{
		GullShapes::Add(this, Root, FName(*FString::Printf(TEXT("LineX%d"), Line + 6)), GullShapes::EShape::Cube, FVector(1200.f, 0.6f, 0.4f), FVector(0.f, Line * 100.f, 0.f));
		GullShapes::Add(this, Root, FName(*FString::Printf(TEXT("LineY%d"), Line + 6)), GullShapes::EShape::Cube, FVector(0.6f, 1200.f, 0.4f), FVector(Line * 100.f, 0.f, 0.f));
	}
}

bool ABatterRigStage::StartIfAsked(UWorld& World)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("GullRig")))
	{
		return false;
	}
	ABatterRigStage* Stage = World.SpawnActor<ABatterRigStage>(FVector(0.f, 0.f, 30000.f), FRotator::ZeroRotator);
	TInlineComponentArray<UStaticMeshComponent*> Shapes(Stage);
	for (UStaticMeshComponent* Shape : Shapes)
	{
		if (Shape->GetName().StartsWith(TEXT("Body")))
		{
			Shape->SetVisibility(false);
			continue;
		}
		Shape->SetCastShadow(false);
		UMaterialInstanceDynamic* Paint = Shape->CreateDynamicMaterialInstance(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Rig.M_Rig")));
		Paint->SetVectorParameterValue(TEXT("Color"), Shape->GetName().StartsWith(TEXT("Line")) ? FLinearColor(0.05f, 0.07f, 0.1f) : FLinearColor(0.008f, 0.01f, 0.016f));
	}
	Stage->Body->SetVisibility(false);
	UE_LOG(LogTemp, Display, TEXT("GULL rig stage with %d bones"), Stage->Rig->BoneCount());
	return true;
}

void ABatterRigStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		if (Player->GetViewTarget() != this)
		{
			Player->SetViewTarget(this);
		}
	}

	// Stand and breathe for the close looks, then play the drive at a third of its speed.
	CricketPoses::FBatting Batting = CricketPoses::BattingStance();
	if (Clock > DriveFrom)
	{
		constexpr float Lead = 0.12f;
		const float Play = -0.95f + (Clock - DriveFrom) * 0.35f;
		const CricketPoses::FBatting Ready = CricketPoses::GettingReady(FMath::Max(Lead, -Play));
		Batting = Play < -Lead ? Ready : CricketPoses::Shot(Ready, Play + Lead, Lead, 38.f, false);
	}
	Rig->Follow(*Body, Batting, Clock);
	// The body takes this pose up next frame, so the bat is put where the hands will be.
	Body->HoldBat(Batting, 0.f, true);

	/** Where the camera is at a moment: how far round, how far off, how high, and what it looks at. */
	struct FView
	{
		float At;
		float Around;
		float Away;
		float High;
		/** A bone, and how far from it. */
		const TCHAR* Bone;
		FVector Beside;
		float Wide;
	};
	const FView Views[] = {
		{ 0.f, 25.f, 400.f, 120.f, TEXT("root"), FVector(-28.f, 12.f, 84.f), 50.f },
		{ 2.5f, 270.f, 400.f, 120.f, TEXT("root"), FVector(-28.f, 12.f, 84.f), 50.f },
		{ 3.1f, 385.f, 85.f, 124.f, TEXT("bat"), FVector(0.f, -4.f, 0.f), 44.f },
		{ 3.9f, 420.f, 80.f, 118.f, TEXT("bat"), FVector(0.f, -4.f, 0.f), 44.f },
		{ 4.5f, 400.f, 48.f, 146.f, TEXT("face_root"), FVector(-2.f, 0.f, 0.f), 46.f },
		{ 5.3f, 370.f, 46.f, 146.f, TEXT("face_root"), FVector(-2.f, 0.f, 0.f), 46.f },
		{ 5.9f, 450.f, 430.f, 115.f, TEXT("root"), FVector(6.f, 10.f, 84.f), 54.f },
		{ 8.3f, 445.f, 430.f, 110.f, TEXT("root"), FVector(16.f, 10.f, 84.f), 54.f },
		{ 10.f, 385.f, 410.f, 120.f, TEXT("root"), FVector(22.f, 12.f, 86.f), 54.f },
	};
	int32 Next = 1;
	while (Next < UE_ARRAY_COUNT(Views) - 1 && Views[Next].At < Clock)
	{
		++Next;
	}
	const FView& A = Views[Next - 1];
	const FView& B = Views[Next];
	const float T = FMath::SmoothStep(0.f, 1.f, FMath::Clamp((Clock - A.At) / (B.At - A.At), 0.f, 1.f));
	auto Spot = [this](const FView& View) { return Rig->GetBoneLocationByName(View.Bone, EBoneSpaces::ComponentSpace) + View.Beside; };
	const FVector On = FMath::Lerp(Spot(A), Spot(B), T);
	const FVector Offset = FRotator(0.f, FMath::Lerp(A.Around, B.Around, T), 0.f).Vector() * FMath::Lerp(A.Away, B.Away, T);
	const FVector From(On.X + Offset.X, On.Y + Offset.Y, FMath::Lerp(A.High, B.High, T));
	Camera->SetRelativeLocationAndRotation(From, (On - From).Rotation());
	Camera->SetFieldOfView(FMath::Lerp(A.Wide, B.Wide, T));

	// The first few frames are for textures and shaders to arrive.
	if (++Frames > 20)
	{
		Clock += DeltaSeconds;
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Rig/frames/frame%06d.png"), Frames - 20), false, false);
		if (Clock >= ClipSeconds)
		{
			FPlatformMisc::RequestExit(false);
			SetActorTickEnabled(false);
		}
	}
}
