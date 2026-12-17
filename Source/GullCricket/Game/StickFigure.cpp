#include "Game/StickFigure.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/BatterRig.h"
#include "Game/CricketerBody.h"
#include "Game/ShapeBuilder.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarStick(
	TEXT("gull.Stick"), 0,
	TEXT("1 draws the batter as a stickman made from the detailed rig."));

namespace
{
	const FLinearColor StickMiddle(0.9f, 0.9f, 0.86f);
	const FLinearColor StickLeft(0.03f, 0.32f, 0.95f);
	const FLinearColor StickRight(1.f, 0.27f, 0.02f);
	const FLinearColor StickJoint(0.02f, 0.02f, 0.03f);

	struct FLimb
	{
		const TCHAR* From;
		const TCHAR* To;
		float Width;
	};
	/** Down the middle. */
	const FLimb Trunk[] = {
		{ TEXT("pelvis"), TEXT("spine_02"), 6.f }, { TEXT("spine_02"), TEXT("spine_04"), 6.f }, { TEXT("spine_04"), TEXT("neck_01"), 6.f }, { TEXT("neck_01"), TEXT("head"), 4.5f },
	};
	/** One side. The side's letter goes on the end of each name. */
	const FLimb Side[] = {
		{ TEXT("spine_05"), TEXT("upperarm"), 4.5f }, { TEXT("upperarm"), TEXT("lowerarm"), 5.f }, { TEXT("lowerarm"), TEXT("hand"), 4.2f },
		{ TEXT("pelvis"), TEXT("thigh"), 5.f }, { TEXT("thigh"), TEXT("calf"), 6.f }, { TEXT("calf"), TEXT("foot"), 5.f },
		{ TEXT("foot"), TEXT("ball"), 4.f }, { TEXT("foot"), TEXT("heel"), 3.5f }, { TEXT("ball"), TEXT("middletoe_02"), 3.2f },
		{ TEXT("hand"), TEXT("index_01"), 1.6f }, { TEXT("index_01"), TEXT("index_02"), 1.5f }, { TEXT("index_02"), TEXT("index_tip"), 1.4f },
		{ TEXT("hand"), TEXT("middle_01"), 1.6f }, { TEXT("middle_01"), TEXT("middle_02"), 1.5f }, { TEXT("middle_02"), TEXT("middle_tip"), 1.4f },
		{ TEXT("hand"), TEXT("ring_01"), 1.6f }, { TEXT("ring_01"), TEXT("ring_02"), 1.5f }, { TEXT("ring_02"), TEXT("ring_tip"), 1.4f },
		{ TEXT("hand"), TEXT("pinky_01"), 1.6f }, { TEXT("pinky_01"), TEXT("pinky_02"), 1.5f }, { TEXT("pinky_02"), TEXT("pinky_tip"), 1.4f },
		{ TEXT("hand"), TEXT("thumb_02"), 1.7f }, { TEXT("thumb_02"), TEXT("thumb_tip"), 1.6f },
	};
}

UStickFigure::UStickFigure()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the body has been posed for this frame.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

bool UStickFigure::IsWanted()
{
	return CVarStick.GetValueOnGameThread() > 0;
}

void UStickFigure::BeginPlay()
{
	Super::BeginPlay();
	SetComponentTickEnabled(false);
}

void UStickFigure::Draw(UCricketerBody* InCricketer)
{
	Cricketer = InCricketer;
	if (IsWanted() && !Rig)
	{
		Build();
	}
	if (Rig && bShown != IsWanted())
	{
		ShowInstead(IsWanted());
	}
}

UStaticMeshComponent* UStickFigure::MakeShape(const TCHAR* Mesh, const FLinearColor& Color)
{
	UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(GetOwner());
	Shape->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shape->SetGenerateOverlapEvents(false);
	Shape->SetupAttachment(this);
	Shape->RegisterComponent();
	GullShapes::Paint(Shape, Color, 0.25f);
	Shapes.Add(Shape);
	return Shape;
}

void UStickFigure::Build()
{
	Rig = NewObject<UBatterRig>(GetOwner());
	Rig->SetupAttachment(this);
	Rig->RegisterComponent();
	Rig->SetVisibility(false);

	constexpr const TCHAR* Cylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	constexpr const TCHAR* Sphere = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	auto AddStick = [&](const FString& From, const FString& To, float Width, const FLinearColor& Color)
	{
		Sticks.Add({ FName(*From), FName(*To), Width, MakeShape(Cylinder, Color) });
		// A ball at the far end, a little wider than the stick.
		UStaticMeshComponent* Ball = MakeShape(Sphere, StickJoint);
		Ball->SetRelativeScale3D(FVector((Width > 3.f ? Width * 1.55f : Width * 1.25f) / 100.f));
		Joints.Add({ FName(*To), Ball });
	};
	for (const FLimb& Limb : Trunk)
	{
		AddStick(Limb.From, Limb.To, Limb.Width, StickMiddle);
	}
	for (const TCHAR* Letter : { TEXT("_l"), TEXT("_r") })
	{
		const FLinearColor& Color = Letter[1] == 'l' ? StickLeft : StickRight;
		for (const FLimb& Limb : Side)
		{
			const FString From(Limb.From);
			const bool bFromMiddle = From == TEXT("pelvis") || From.StartsWith(TEXT("spine"));
			AddStick(bFromMiddle ? From : From + Letter, FString(Limb.To) + Letter, Limb.Width, Color);
		}
	}
	UStaticMeshComponent* Hips = MakeShape(Sphere, StickJoint);
	Hips->SetRelativeScale3D(FVector(0.1f));
	Joints.Add({ TEXT("pelvis"), Hips });
	// The head is a ball, with a small one for the nose to show where it looks.
	UStaticMeshComponent* Head = MakeShape(Sphere, StickMiddle);
	Head->SetRelativeScale3D(FVector(0.19f, 0.19f, 0.23f));
	Joints.Add({ TEXT("nose_bridge"), Head });
	UStaticMeshComponent* Nose = MakeShape(Sphere, StickRight);
	Nose->SetRelativeScale3D(FVector(0.045f));
	Joints.Add({ TEXT("nose"), Nose });
}

void UStickFigure::ShowInstead(bool bStick)
{
	bShown = bStick;
	SetComponentTickEnabled(bStick);
	for (UStaticMeshComponent* Shape : Shapes)
	{
		Shape->SetVisibility(bStick);
	}
	Cricketer->ShowBody(!bStick);
}

void UStickFigure::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Cricketer || !Rig)
	{
		return;
	}
	Clock += DeltaTime;
	SetWorldTransform(Cricketer->GetComponentTransform());
	Rig->Follow(*Cricketer, Cricketer->GetHeld(), Clock);
	Rig->RefreshBoneTransforms();

	auto Place = [this](FName Bone) { return Rig->GetBoneLocationByName(Bone, EBoneSpaces::ComponentSpace); };
	for (const FStick& Stick : Sticks)
	{
		const FVector From = Place(Stick.From);
		const FVector To = Place(Stick.To);
		const FVector Line = To - From;
		// The cylinder is a metre tall and a metre wide, standing on its middle.
		Stick.Shape->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromZ(Line).ToQuat(), (From + To) * 0.5, FVector(Stick.Width / 100.0, Stick.Width / 100.0, FMath::Max(Line.Size(), 0.1) / 100.0)));
	}
	for (const FJoint& Joint : Joints)
	{
		FVector At = Place(Joint.Bone);
		FQuat Turn = FQuat::Identity;
		if (Joint.Bone == TEXT("nose_bridge"))
		{
			// The middle of the head is behind the nose and up from the neck.
			const FVector Top = Place(TEXT("helmet"));
			At = (Place(TEXT("head")) + Top) * 0.5 + (At - Top).GetSafeNormal() * 2.0;
			Turn = FRotationMatrix::MakeFromZ(Top - Place(TEXT("head"))).ToQuat();
		}
		Joint.Shape->SetRelativeLocationAndRotation(At, Turn);
	}
}
