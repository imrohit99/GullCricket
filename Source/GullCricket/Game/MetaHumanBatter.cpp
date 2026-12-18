#include "Game/MetaHumanBatter.h"
#include "AnimationRuntime.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Game/BatterRig.h"
#include "Game/CricketerBody.h"
#include "Game/ShapeBuilder.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

static TAutoConsoleVariable<int32> CVarMetaHuman(
	TEXT("gull.MetaHuman"), 0,
	TEXT("1 draws the batter as a MetaHuman that copies the detailed rig."));

static TAutoConsoleVariable<FString> CVarMetaHumanBody(
	TEXT("gull.MetaHumanBody"), TEXT("/Game/Characters/MetaHumans/Batter/MH_Batter/Body/SKM_MH_Batter_BodyMesh.SKM_MH_Batter_BodyMesh"),
	TEXT("The MetaHuman body mesh for the batter. It must use the MetaHuman body skeleton."));

static TAutoConsoleVariable<FString> CVarMetaHumanFace(
	TEXT("gull.MetaHumanFace"), TEXT("/Game/Characters/MetaHumans/Batter/MH_Batter/Face/SKM_MH_Batter_FaceMesh.SKM_MH_Batter_FaceMesh"),
	TEXT("The MetaHuman face mesh, which follows the body's neck and head. Empty leaves the face off."));

static TAutoConsoleVariable<FString> CVarMetaHumanOutfit(
	TEXT("gull.MetaHumanOutfit"), TEXT("/Game/Characters/MetaHumans/Batter/MH_Batter/Clothing/MH_Batter_Outfits.MH_Batter_Outfits"),
	TEXT("The MetaHuman's clothes, a mesh on the MetaHuman body skeleton, coloured in the player's kit. Empty leaves them off."));

static TAutoConsoleVariable<int32> CVarMetaHumanLOD(
	TEXT("gull.MetaHumanLOD"), 0,
	TEXT("The level of detail the MetaHuman is drawn at. 0 is the finest. -1 lets Unreal choose by distance."));

static TAutoConsoleVariable<int32> CVarMetaHumanFps(
	TEXT("gull.MetaHumanFps"), 0,
	TEXT("1 writes the frame rate to the log every two seconds while the MetaHuman is shown."));

namespace
{
	/** The next bone along a chain, which says which way a bone points. Empty for bones at the end of one. */
	FString NextAlong(const FString& Name)
	{
		FString Base = Name;
		FString Side;
		if (Name.EndsWith(TEXT("_l")) || Name.EndsWith(TEXT("_r")))
		{
			Base = Name.LeftChop(2);
			Side = Name.Right(2);
		}
		static const TMap<FString, FString> Chain = {
			{ TEXT("spine_01"), TEXT("spine_02") }, { TEXT("spine_02"), TEXT("spine_03") }, { TEXT("spine_03"), TEXT("spine_04") },
			{ TEXT("spine_04"), TEXT("spine_05") }, { TEXT("spine_05"), TEXT("neck_01") }, { TEXT("neck_01"), TEXT("neck_02") },
			{ TEXT("neck_02"), TEXT("head") }, { TEXT("clavicle"), TEXT("upperarm") }, { TEXT("upperarm"), TEXT("lowerarm") },
			{ TEXT("lowerarm"), TEXT("hand") }, { TEXT("hand"), TEXT("middle_01") }, { TEXT("thigh"), TEXT("calf") },
			{ TEXT("calf"), TEXT("foot") }, { TEXT("foot"), TEXT("ball") },
		};
		if (const FString* Next = Chain.Find(Base))
		{
			return *Next + Side;
		}
		for (const TCHAR* Finger : { TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
		{
			const FString Start = FString(Finger) + TEXT("_");
			if (!Base.StartsWith(Start))
			{
				continue;
			}
			const FString Part = Base.Mid(Start.Len());
			if (Part == TEXT("metacarpal"))
			{
				return Start + TEXT("01") + Side;
			}
			if (Part == TEXT("01") || Part == TEXT("02"))
			{
				return Start + (Part == TEXT("01") ? TEXT("02") : TEXT("03")) + Side;
			}
		}
		return FString();
	}

	/** Where the helmet and pads sit on the head and knees, as the body stands, and how big they are. */
	const FVector HelmetOffset(0.0, 1.5, 8.0);
	constexpr float HelmetSize = 1.1f;
	const FVector PadOffset(0.0, 0.5, 5.0);
	constexpr float PadSize = 1.f;
	/** Clothes are grown this much about each bone, so skin does not show through where the body bends. */
	constexpr float ClothesGrow = 1.1f;

	/** Bends a two-bone limb from A through B to C so that C reaches the target, keeping the bend on the side it is. */
	void Reach(const FVector& A, const FVector& B, const FVector& C, const FVector& Target, FQuat& UpperTurn, FQuat& LowerTurn)
	{
		const double Upper = FVector::Dist(A, B);
		const double Lower = FVector::Dist(B, C);
		FVector Toward = Target - A;
		const double Far = FMath::Clamp(Toward.Size(), FMath::Abs(Upper - Lower) + 0.1, Upper + Lower - 0.05);
		Toward = Toward.GetSafeNormal();
		FVector Bend = (B - A) - Toward * ((B - A) | Toward);
		if (!Bend.Normalize())
		{
			Bend = (C - A).GetSafeNormal() ^ Toward;
			Bend.Normalize();
		}
		const double Along = (Upper * Upper + Far * Far - Lower * Lower) / (2.0 * Far);
		const double Out = FMath::Sqrt(FMath::Max(0.0, Upper * Upper - Along * Along));
		const FVector Elbow = A + Toward * Along + Bend * Out;
		const FVector End = A + Toward * Far;
		UpperTurn = FQuat::FindBetweenVectors(B - A, Elbow - A);
		LowerTurn = FQuat::FindBetweenVectors(UpperTurn.RotateVector(C - B), End - Elbow);
	}
}

UMetaHumanBatter::UMetaHumanBatter()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the body has been posed for this frame.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

bool UMetaHumanBatter::IsWanted()
{
	return CVarMetaHuman.GetValueOnGameThread() > 0;
}

void UMetaHumanBatter::BeginPlay()
{
	Super::BeginPlay();
	SetComponentTickEnabled(false);
}

void UMetaHumanBatter::Draw(UCricketerBody* InCricketer)
{
	Cricketer = InCricketer;
	const bool bWanted = IsWanted();
	if (bWanted && (BodyPath != CVarMetaHumanBody.GetValueOnGameThread() || FacePath != CVarMetaHumanFace.GetValueOnGameThread()
		|| OutfitPath != CVarMetaHumanOutfit.GetValueOnGameThread()))
	{
		// A new mesh was asked for, or none is loaded yet.
		if (bShown)
		{
			ShowInstead(false);
		}
		Clear();
		bFailed = !Build();
	}
	const bool bShow = bWanted && !bFailed && Person;
	if (bShown != bShow)
	{
		ShowInstead(bShow);
	}
	else if (bShown && Cricketer && Cricketer->IsVisible())
	{
		// Something else, such as the stickman going off, brought the body back.
		Cricketer->ShowBody(false);
	}
}

void UMetaHumanBatter::Clear()
{
	if (Person)
	{
		Person->DestroyComponent();
	}
	for (UPoseableMeshComponent* Follower : Followers)
	{
		Follower->DestroyComponent();
	}
	for (UStaticMeshComponent* Part : Kit)
	{
		Part->DestroyComponent();
	}
	Person = nullptr;
	Followers.Reset();
	Kit.Reset();
	Bones.Reset();
	FollowFrom.Reset();
	FollowerGrow.Reset();
}

UPoseableMeshComponent* UMetaHumanBatter::MakeMesh(USkeletalMesh* Mesh, const TCHAR* Name)
{
	UPoseableMeshComponent* Made = NewObject<UPoseableMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), UPoseableMeshComponent::StaticClass(), Name));
	Made->SetSkinnedAssetAndUpdate(Mesh);
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetGenerateOverlapEvents(false);
	Made->SetupAttachment(this);
	Made->SetRelativeScale3D(FVector(Scale));
	Made->SetVisibility(false);
	Made->RegisterComponent();
	const int32 Detail = CVarMetaHumanLOD.GetValueOnGameThread();
	Made->SetForcedLOD(Detail < 0 ? 0 : FMath::Min(Detail, Made->GetNumLODs() - 1) + 1);
	return Made;
}

bool UMetaHumanBatter::Build()
{
	BodyPath = CVarMetaHumanBody.GetValueOnGameThread();
	FacePath = CVarMetaHumanFace.GetValueOnGameThread();
	OutfitPath = CVarMetaHumanOutfit.GetValueOnGameThread();
	USkeletalMesh* BodyMesh = LoadObject<USkeletalMesh>(nullptr, *BodyPath);
	if (!BodyMesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("GULL MetaHuman: no body mesh at %s. Is the MetaHumanCharacter plugin on?"), *BodyPath);
		return false;
	}
	if (!Rig)
	{
		Rig = NewObject<UBatterRig>(GetOwner());
		Rig->SetupAttachment(this);
		Rig->RegisterComponent();
		Rig->SetVisibility(false);
	}
	const FReferenceSkeleton& RigSkeleton = Rig->GetSkinnedAsset()->GetRefSkeleton();
	const FReferenceSkeleton& Skeleton = BodyMesh->GetRefSkeleton();
	auto RestOf = [](const FReferenceSkeleton& Of, int32 Index) { return FAnimationRuntime::GetComponentSpaceTransformRefPose(Of, Index); };

	// Grow or shrink the MetaHuman to the rig's leg length, so its hands reach the bat and its feet the ground.
	auto Leg = [&](const FReferenceSkeleton& Of)
	{
		const int32 Thigh = Of.FindBoneIndex(TEXT("thigh_l"));
		const int32 Calf = Of.FindBoneIndex(TEXT("calf_l"));
		const int32 Foot = Of.FindBoneIndex(TEXT("foot_l"));
		if (Thigh == INDEX_NONE || Calf == INDEX_NONE || Foot == INDEX_NONE)
		{
			return 0.0;
		}
		return FVector::Dist(RestOf(Of, Thigh).GetLocation(), RestOf(Of, Calf).GetLocation()) + FVector::Dist(RestOf(Of, Calf).GetLocation(), RestOf(Of, Foot).GetLocation());
	};
	const double MetaHumanLeg = Leg(Skeleton);
	if (MetaHumanLeg < 1.0)
	{
		UE_LOG(LogTemp, Warning, TEXT("GULL MetaHuman: %s has no legs with MetaHuman bone names."), *BodyPath);
		return false;
	}
	Scale = FMath::Clamp(static_cast<float>(Leg(RigSkeleton) / MetaHumanLeg), 0.8f, 1.25f);

	const int32 Count = Skeleton.GetNum();
	Bones.SetNum(Count);
	Turn.SetNum(Count);
	At.SetNum(Count);
	TArray<FQuat> Swing;
	Swing.Init(FQuat::Identity, Count);
	int32 Shared = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FBone& Bone = Bones[Index];
		const FName Name = Skeleton.GetBoneName(Index);
		Bone.Parent = Skeleton.GetParentIndex(Index);
		Bone.Local = Skeleton.GetRefBonePose()[Index];
		Bone.Rig = RigSkeleton.FindBoneIndex(Name);
		if (Bone.Rig == INDEX_NONE)
		{
			continue;
		}
		++Shared;
		// Swing the MetaHuman's bone at rest to point the way the rig's does, so their rest poses (A and T) need not match.
		const FString Next = NextAlong(Name.ToString());
		const int32 Child = Next.IsEmpty() ? INDEX_NONE : Skeleton.FindBoneIndex(FName(*Next));
		const int32 RigChild = Next.IsEmpty() ? INDEX_NONE : RigSkeleton.FindBoneIndex(FName(*Next));
		if (Child != INDEX_NONE && RigChild != INDEX_NONE)
		{
			const FVector Own = RestOf(Skeleton, Child).GetLocation() - RestOf(Skeleton, Index).GetLocation();
			const FVector Theirs = RestOf(RigSkeleton, RigChild).GetLocation() - RestOf(RigSkeleton, Bone.Rig).GetLocation();
			if (Own.Size() > 0.3 && Theirs.Size() > 0.3)
			{
				Swing[Index] = FQuat::FindBetweenNormals(Own.GetSafeNormal(), Theirs.GetSafeNormal());
			}
		}
		else if (Bone.Parent != INDEX_NONE && Bones[Bone.Parent].Rig != INDEX_NONE)
		{
			Swing[Index] = Swing[Bone.Parent];
		}
		Bone.Base = Swing[Index] * RestOf(Skeleton, Index).GetRotation();
		Bone.RigRestUndo = RestOf(RigSkeleton, Bone.Rig).GetRotation().Inverse();
	}

	Pelvis = Skeleton.FindBoneIndex(TEXT("pelvis"));
	RigPelvis = RigSkeleton.FindBoneIndex(TEXT("pelvis"));
	if (Pelvis == INDEX_NONE || RigPelvis == INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("GULL MetaHuman: %s has no pelvis."), *BodyPath);
		return false;
	}
	PelvisOffset = RestOf(Skeleton, Pelvis).GetLocation() * Scale - RestOf(RigSkeleton, RigPelvis).GetLocation();

	const TCHAR* Ends[4][3] = {
		{ TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l") }, { TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r") },
		{ TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l") }, { TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r") },
	};
	for (int32 Which = 0; Which < 4; ++Which)
	{
		FLimb& Limb = Limbs[Which];
		Limb.Upper = Skeleton.FindBoneIndex(Ends[Which][0]);
		Limb.Lower = Skeleton.FindBoneIndex(Ends[Which][1]);
		Limb.End = Skeleton.FindBoneIndex(Ends[Which][2]);
		Limb.RigEnd = RigSkeleton.FindBoneIndex(Ends[Which][2]);
		Limb.Lift = 0.f;
		if (Which >= 2 && Limb.End != INDEX_NONE && Limb.RigEnd != INDEX_NONE)
		{
			Limb.Lift = RestOf(Skeleton, Limb.End).GetLocation().Z * Scale - RestOf(RigSkeleton, Limb.RigEnd).GetLocation().Z;
		}
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FBone& Bone = Bones[Index];
			Bone.Limb[Which] = Index == Limb.Upper ? 1 : Index == Limb.Lower ? 2 : Index == Limb.End ? 3 : Bone.Parent == INDEX_NONE ? 0 : Bones[Bone.Parent].Limb[Which];
		}
	}

	Person = MakeMesh(BodyMesh, TEXT("MetaHumanBody"));

	FString Note;
	for (const FString* Path : { &FacePath, &OutfitPath })
	{
		if (Path->IsEmpty())
		{
			continue;
		}
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, **Path);
		if (!Mesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("GULL MetaHuman: no mesh at %s, so it is left off."), **Path);
			continue;
		}
		UPoseableMeshComponent* Follower = AddFollower(Mesh, Path == &FacePath ? TEXT("MetaHumanFace") : TEXT("MetaHumanOutfit"), Skeleton, Path == &FacePath ? 1.f : ClothesGrow);
		Note += FString::Printf(TEXT("; %s %d bones, %d LODs"), *Mesh->GetName(), Mesh->GetRefSkeleton().GetNum(), Follower->GetNumLODs());
		if (Path == &OutfitPath)
		{
			// Shirt and trousers in the player's colours, if the clothes take a colour.
			const FTeamKit Colours = FTeamKit::Player();
			for (int32 Slot = 0; Slot < Follower->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Material = Follower->GetMaterial(Slot);
				if (!Material)
				{
					continue;
				}
				const bool bShorts = Material->GetName().Contains(TEXT("Short"));
				// The MetaHuman garment material colours its cloth with two of these.
				FLinearColor Was;
				if (!Material->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("diffuse_color_1")), Was))
				{
					UE_LOG(LogTemp, Warning, TEXT("GULL MetaHuman: %s takes no diffuse_color_1, so it keeps its own colour."), *Material->GetName());
					continue;
				}
				UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Material, this);
				for (const TCHAR* Colour : { TEXT("diffuse_color_1"), TEXT("diffuse_color_2") })
				{
					Paint->SetVectorParameterValue(Colour, bShorts ? Colours.Trousers : Colours.Shirt);
				}
				Follower->SetMaterial(Slot, Paint);
			}
		}
	}
	Dress(Skeleton);
	UE_LOG(LogTemp, Display, TEXT("GULL MetaHuman: %s, %d bones, %d shared with the rig, %d LODs, grown %.3f%s"),
		*BodyPath, Count, Shared, Person->GetNumLODs(), Scale, *Note);
	return true;
}

UPoseableMeshComponent* UMetaHumanBatter::AddFollower(USkeletalMesh* Mesh, const TCHAR* Name, const FReferenceSkeleton& BodySkeleton, float Grow)
{
	UPoseableMeshComponent* Follower = MakeMesh(Mesh, Name);
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	TArray<int32>& From = FollowFrom.AddDefaulted_GetRef();
	From.SetNum(Skeleton.GetNum());
	for (int32 Index = 0; Index < From.Num(); ++Index)
	{
		From[Index] = BodySkeleton.FindBoneIndex(Skeleton.GetBoneName(Index));
	}
	Followers.Add(Follower);
	FollowerGrow.Add(Grow);
	return Follower;
}

void UMetaHumanBatter::Dress(const FReferenceSkeleton& Skeleton)
{
	const FTeamKit Colours = FTeamKit::Player();
	auto PutOn = [&](const TCHAR* MeshPath, FName Bone, const FVector& Offset, float Size) -> UStaticMeshComponent*
	{
		const int32 Index = Skeleton.FindBoneIndex(Bone);
		if (Index == INDEX_NONE)
		{
			return nullptr;
		}
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
		Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MeshPath));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetVisibility(false);
		// Modelled facing +X, while the body faces +Y. Placed as the body stands, then carried by the bone.
		const FTransform Joint = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Index);
		const FTransform Place(FRotator(0.f, 90.f, 0.f), Joint.GetLocation() + Offset, FVector(Size));
		Part->SetupAttachment(Person, Bone);
		Part->SetRelativeTransform(Place.GetRelativeTransform(Joint));
		Part->RegisterComponent();
		Kit.Add(Part);
		return Part;
	};
	if (UStaticMeshComponent* Helmet = PutOn(TEXT("/Game/Meshes/SM_Helmet.SM_Helmet"), TEXT("head"), HelmetOffset, HelmetSize))
	{
		GullShapes::PaintTextured(Helmet, TEXT("Fabric081C"), Colours.Shirt * 0.8f, 30.f);
	}
	for (const TCHAR* Calf : { TEXT("calf_l"), TEXT("calf_r") })
	{
		if (UStaticMeshComponent* Pad = PutOn(TEXT("/Game/Meshes/SM_Pad.SM_Pad"), Calf, PadOffset, PadSize))
		{
			GullShapes::PaintTextured(Pad, TEXT("Fabric081C"), FLinearColor(1.25f, 1.22f, 1.12f), 22.f);
		}
	}
	// The MetaHuman outfit has no shoes, so give him white cricket shoes, shaped from where his ankle and the ball of his foot are.
	for (const TCHAR* Side : { TEXT("_l"), TEXT("_r") })
	{
		const FName FootBone(*(FString(TEXT("foot")) + Side));
		const FName BallBone(*(FString(TEXT("ball")) + Side));
		const int32 FootIndex = Skeleton.FindBoneIndex(FootBone);
		const int32 BallIndex = Skeleton.FindBoneIndex(BallBone);
		if (FootIndex == INDEX_NONE || BallIndex == INDEX_NONE)
		{
			continue;
		}
		const FTransform Ankle = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, FootIndex);
		const FTransform Ball = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, BallIndex);
		FVector Along = Ball.GetLocation() - Ankle.GetLocation();
		Along.Z = 0.0;
		const double Length = Along.Size();
		Along = Along.GetSafeNormal();
		const FQuat Facing = FRotationMatrix::MakeFromXZ(Along, FVector::UpVector).ToQuat();
		const double Sole = 0.5;
		struct FShoePart
		{
			const TCHAR* Shape;
			int32 Index;
			FName Bone;
			FVector Centre;
			FVector Size;
		};
		const FShoePart Parts[] = {
			// From the heel to the ball of the foot, up to the ankle.
			{ TEXT("/Engine/BasicShapes/Cube.Cube"), FootIndex, FootBone, FVector(Ankle.GetLocation().X, Ankle.GetLocation().Y, 0.0) + Along * (Length * 0.42) + FVector(0.0, 0.0, (Ankle.GetLocation().Z + Sole) * 0.5), FVector(Length + 9.0, 10.0, Ankle.GetLocation().Z + 1.0 - Sole) },
			// The toe, rounded.
			{ TEXT("/Engine/BasicShapes/Sphere.Sphere"), BallIndex, BallBone, FVector(Ball.GetLocation().X, Ball.GetLocation().Y, 0.0) + Along * 4.0 + FVector(0.0, 0.0, 3.5), FVector(14.0, 10.0, 7.0) },
		};
		for (const FShoePart& Part : Parts)
		{
			const FTransform Joint = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Part.Index);
			UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(GetOwner());
			Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Part.Shape));
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetGenerateOverlapEvents(false);
			Piece->SetVisibility(false);
			const FTransform Place(Facing, Part.Centre, Part.Size / 100.0);
			Piece->SetupAttachment(Person, Part.Bone);
			Piece->SetRelativeTransform(Place.GetRelativeTransform(Joint));
			Piece->RegisterComponent();
			GullShapes::Paint(Piece, FLinearColor(0.85f, 0.85f, 0.82f));
			Kit.Add(Piece);
		}
	}
}

void UMetaHumanBatter::ShowInstead(bool bMetaHuman)
{
	bShown = bMetaHuman;
	SetComponentTickEnabled(bMetaHuman);
	if (Person)
	{
		Person->SetVisibility(bMetaHuman);
	}
	for (UPoseableMeshComponent* Follower : Followers)
	{
		Follower->SetVisibility(bMetaHuman);
	}
	for (UStaticMeshComponent* Part : Kit)
	{
		Part->SetVisibility(bMetaHuman);
	}
	if (Cricketer)
	{
		Cricketer->ShowBody(!bMetaHuman);
	}
	LastTick = 0.0;
}

void UMetaHumanBatter::Pose()
{
	const TArray<FTransform>& Now = Rig->GetComponentSpaceTransforms();
	if (Now.Num() == 0 || Person->BoneSpaceTransforms.Num() != Bones.Num())
	{
		return;
	}
	const float Shrink = 1.f / Scale;
	auto RigTurn = [&](int32 Index, int32 RigIndex) { return Now[RigIndex].GetRotation() * Bones[Index].RigRestUndo; };

	// Each shared bone turns from rest as the rig's does. The rest keep their place on their parent.
	for (int32 Index = 0; Index < Bones.Num(); ++Index)
	{
		const FBone& Bone = Bones[Index];
		const FQuat ParentTurn = Bone.Parent == INDEX_NONE ? FQuat::Identity : Turn[Bone.Parent];
		const FVector ParentAt = Bone.Parent == INDEX_NONE ? FVector::ZeroVector : At[Bone.Parent];
		Turn[Index] = Bone.Rig != INDEX_NONE ? (RigTurn(Index, Bone.Rig) * Bone.Base).GetNormalized() : ParentTurn * Bone.Local.GetRotation();
		At[Index] = ParentAt + ParentTurn.RotateVector(Bone.Local.GetTranslation());
		if (Index == Pelvis)
		{
			At[Index] = (Now[RigPelvis].GetLocation() + RigTurn(Index, RigPelvis).RotateVector(PelvisOffset)) * Shrink;
		}
	}

	// Bend each arm so the hand is where the rig's hand holds the bat, and each leg so the foot is where the rig's stands.
	for (int32 Which = 0; Which < 4; ++Which)
	{
		const FLimb& Limb = Limbs[Which];
		if (Limb.Upper == INDEX_NONE || Limb.Lower == INDEX_NONE || Limb.End == INDEX_NONE || Limb.RigEnd == INDEX_NONE)
		{
			continue;
		}
		const FVector Target = (Now[Limb.RigEnd].GetLocation() + RigTurn(Limb.End, Limb.RigEnd).RotateVector(FVector(0.0, 0.0, Limb.Lift))) * Shrink;
		FQuat UpperTurn;
		FQuat LowerTurn;
		Reach(At[Limb.Upper], At[Limb.Lower], At[Limb.End], Target, UpperTurn, LowerTurn);
		const FQuat BothTurns = LowerTurn * UpperTurn;
		for (int32 Index = Limb.Upper; Index < Bones.Num(); ++Index)
		{
			// The hand or foot keeps its own turn, so it lies on the bat or the ground as the rig's does.
			const uint8 On = Bones[Index].Limb[Which];
			if (On == 1)
			{
				Turn[Index] = UpperTurn * Turn[Index];
			}
			else if (On == 2)
			{
				Turn[Index] = BothTurns * Turn[Index];
			}
		}
	}

	TArray<FTransform>& Out = Person->BoneSpaceTransforms;
	for (int32 Index = 0; Index < Bones.Num(); ++Index)
	{
		const FBone& Bone = Bones[Index];
		if (Bone.Parent == INDEX_NONE)
		{
			Out[Index] = FTransform(Turn[Index], Bone.Local.GetTranslation(), Bone.Local.GetScale3D());
			continue;
		}
		const FQuat ParentTurn = Turn[Bone.Parent];
		const FVector Place = Index == Pelvis ? ParentTurn.UnrotateVector(At[Index] - At[Bone.Parent]) : Bone.Local.GetTranslation();
		Out[Index] = FTransform((ParentTurn.Inverse() * Turn[Index]).GetNormalized(), Place, Bone.Local.GetScale3D());
	}
	Person->MarkRefreshTransformDirty();
	Person->RefreshBoneTransforms();

	for (int32 Which = 0; Which < Followers.Num(); ++Which)
	{
		UPoseableMeshComponent* Follower = Followers[Which];
		const TArray<int32>& From = FollowFrom[Which];
		if (Follower->BoneSpaceTransforms.Num() != From.Num())
		{
			continue;
		}
		const float Grow = FollowerGrow[Which];
		const FReferenceSkeleton& Skeleton = Follower->GetSkinnedAsset()->GetRefSkeleton();
		for (int32 Index = 0; Index < From.Num(); ++Index)
		{
			if (From[Index] == INDEX_NONE)
			{
				continue;
			}
			FTransform& Bone = Follower->BoneSpaceTransforms[Index];
			Bone = Out[From[Index]];
			const int32 Parent = Skeleton.GetParentIndex(Index);
			if (Grow != 1.f && Parent != INDEX_NONE)
			{
				// Every bone below the root is grown about itself, and its children are put back where they were.
				if (Skeleton.GetParentIndex(Parent) == INDEX_NONE)
				{
					Bone.SetScale3D(Bone.GetScale3D() * Grow);
				}
				else
				{
					Bone.SetTranslation(Bone.GetTranslation() / Grow);
				}
			}
		}
		Follower->MarkRefreshTransformDirty();
		Follower->RefreshBoneTransforms();
	}
}

void UMetaHumanBatter::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Cricketer || !Rig || !Person)
	{
		return;
	}
	Clock += DeltaTime;
	SetWorldTransform(Cricketer->GetComponentTransform());
	Rig->Follow(*Cricketer, Cricketer->GetHeld(), Clock);
	Rig->RefreshBoneTransforms();
	Pose();

	if (CVarMetaHumanFps.GetValueOnGameThread() > 0)
	{
		// Wall time between frames, so it holds whatever the game, render and graphics threads cost.
		const double Time = FPlatformTime::Seconds();
		if (LastTick > 0.0)
		{
			const double Frame = Time - LastTick;
			Measured += Frame;
			WorstFrame = FMath::Max(WorstFrame, Frame);
			if (++MeasuredFrames > 0 && Measured >= 2.0)
			{
				UE_LOG(LogTemp, Display, TEXT("GULL MetaHuman fps %.1f, average frame %.2f ms, worst %.2f ms"),
					MeasuredFrames / Measured, Measured * 1000.0 / MeasuredFrames, WorstFrame * 1000.0);
				Measured = 0.0;
				WorstFrame = 0.0;
				MeasuredFrames = 0;
			}
		}
		LastTick = Time;
	}
}
