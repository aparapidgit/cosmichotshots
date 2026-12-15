#include "Vehicle/RaceVehicle.h"

#include "CosmicHotshotsGame.h"
#include "Camera/RaceCameraComponent.h"
#include "Character/CharacterBody.h"
#include "Character/CharacterDefinition.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "UObject/ConstructorHelpers.h"
#include "Passive/PassiveBase.h"
#include "Passive/VehiclePassiveComponent.h"
#include "Ability/AbilityLookComponent.h"
#include "Vehicle/VehicleSurfaceLookComponent.h"
#include "Ability/VehicleAbilityComponent.h"
#include "Zone/VehicleZoneComponent.h"
#include "Vehicle/HoverMovementComponent.h"
#include "Vehicle/VehicleModifierComponent.h"
#include "Vehicle/VehicleHullComponent.h"
#include "Vehicle/VehicleImpactComponent.h"
#include "Vehicle/VehicleStatsComponent.h"
#include "Vehicle/VehicleTuningData.h"

namespace
{
	const FName VehicleCollisionProfile(TEXT("Vehicle"));

	// Engine cube is 100 cm per side.
	constexpr double GreyBoxMeshSize = 100.0;

	// Placeholder look of the Shield item: plates on a circle around the car, turning.
	constexpr int32 ShieldPlateCount = 3;
	constexpr double ShieldPlateRadius = 260.0;
	constexpr double ShieldTurnRate = 180.0; // degrees per second
	const FVector ShieldPlateScale(0.1, 1.2, 1.0);

	// Placeholder aim lines: thin strips ahead of the car; the fired beam is the middle strip, thicker.
	constexpr int32 AimLineCount = 3;
	constexpr double AimLineWidth = 6.0;
	constexpr double AimBeamWidth = 40.0;
	constexpr double AimLineHeight = 4.0;

	// Placeholder chase marker: a red X standing behind the car, its bars this long (cm) when the projectile is
	// far and when it is at the car, this thick, this far behind the body's centre and above it.
	constexpr double ChaseBarLengthFar = 260.0;
	constexpr double ChaseBarLengthNear = 80.0;
	constexpr double ChaseBarThickness = 18.0;
	constexpr double ChaseBehind = 260.0;
	constexpr double ChaseHeight = 60.0;

	// Placeholder Malware marker: a triangle with sides this long (cm) standing across the car, this far above
	// the body's centre, its bars this thick, turning this fast (degrees per second) so it reads from every side.
	constexpr double MalwareSide = 190.0;
	constexpr double MalwareHeight = 190.0;
	constexpr double MalwareBarThickness = 16.0;
	constexpr double MalwareTurnRate = 120.0;
	// The exclamation mark inside: the stroke's length and the height of its centre, the dot's size and height.
	constexpr double MalwareStrokeLength = 62.0;
	constexpr double MalwareStrokeHeight = 78.0;
	constexpr double MalwareDotSize = 20.0;
	constexpr double MalwareDotHeight = 28.0;
	const FLinearColor MalwareColour(1.f, 0.75f, 0.f);
	const FLinearColor ChaseColour(1.f, 0.02f, 0.02f);

	// Vector parameter the placeholder material must expose (see UVehicleTuningData::PlaceholderMaterial).
	const FName GreyBoxColourParameter(TEXT("Colour"));
}

ARaceVehicle::ARaceVehicle()
{
	PrimaryActorTick.bCanEverTick = false;

	Body = CreateDefaultSubobject<UVehicleHullComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetCollisionProfileName(VehicleCollisionProfile);
	Body->SetSimulatePhysics(true);
	Body->SetEnableGravity(false); // gravity is applied by the hover simulation
	// No hit events: impacts are read from the physics step itself (UVehicleContactSubsystem).
	Body->SetNotifyRigidBodyCollision(false);

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(Body);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		GreyBoxMesh = CubeMesh.Object;
		VisualMesh->SetStaticMesh(GreyBoxMesh);
	}

	ShieldPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ShieldPivot"));
	ShieldPivot->SetupAttachment(Body);
	ShieldPivot->SetVisibility(false, true);
	for (int32 Index = 0; Index < ShieldPlateCount; ++Index)
	{
		UStaticMeshComponent* Plate = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("ShieldPlate%d"), Index));
		Plate->SetupAttachment(ShieldPivot);
		Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plate->SetCastShadow(false);
		const FRotator Around(0.0, 360.0 * Index / ShieldPlateCount, 0.0);
		Plate->SetRelativeLocationAndRotation(Around.RotateVector(FVector(ShieldPlateRadius, 0.0, 0.0)), Around);
		Plate->SetRelativeScale3D(ShieldPlateScale);
		Plate->SetVisibility(false);
		if (CubeMesh.Succeeded())
		{
			Plate->SetStaticMesh(CubeMesh.Object);
		}
	}

	ChasePivot = CreateDefaultSubobject<USceneComponent>(TEXT("ChasePivot"));
	ChasePivot->SetupAttachment(Body);
	ChasePivot->SetRelativeLocation(FVector(-ChaseBehind, 0.0, ChaseHeight));
	ChasePivot->SetVisibility(false, true);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UStaticMeshComponent* Bar = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("ChaseBar%d"), Index));
		Bar->SetupAttachment(ChasePivot);
		Bar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bar->SetCastShadow(false);
		// Crossed in the plane across the car: each bar lies along Y and is rolled 45 degrees one way or the other.
		Bar->SetRelativeRotation(FRotator(0.0, 0.0, Index == 0 ? 45.0 : -45.0));
		Bar->SetVisibility(false);
		if (CubeMesh.Succeeded())
		{
			Bar->SetStaticMesh(CubeMesh.Object);
		}
	}

	MalwarePivot = CreateDefaultSubobject<USceneComponent>(TEXT("MalwarePivot"));
	MalwarePivot->SetupAttachment(Body);
	MalwarePivot->SetRelativeLocation(FVector(0.0, 0.0, MalwareHeight));
	MalwarePivot->SetVisibility(false, true);
	{
		// Each part: its centre and the direction it lies along in the plane across the car (Y to the right, Z up), its length.
		const double TriangleHeight = MalwareSide * 0.5 * FMath::Sqrt(3.0);
		struct FMalwarePart { FVector Centre; FVector Along; double Length; };
		const FMalwarePart Parts[] = {
			{ FVector(0.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0), MalwareSide },
			{ FVector(0.0, -MalwareSide * 0.25, TriangleHeight * 0.5), FVector(0.0, MalwareSide * 0.5, TriangleHeight).GetSafeNormal(), MalwareSide },
			{ FVector(0.0, MalwareSide * 0.25, TriangleHeight * 0.5), FVector(0.0, -MalwareSide * 0.5, TriangleHeight).GetSafeNormal(), MalwareSide },
			{ FVector(0.0, 0.0, MalwareStrokeHeight), FVector(0.0, 0.0, 1.0), MalwareStrokeLength },
			{ FVector(0.0, 0.0, MalwareDotHeight), FVector(0.0, 0.0, 1.0), MalwareDotSize },
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Parts); ++Index)
		{
			UStaticMeshComponent* Bar = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("MalwareBar%d"), Index));
			Bar->SetupAttachment(MalwarePivot);
			Bar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Bar->SetCastShadow(false);
			Bar->SetRelativeLocation(Parts[Index].Centre);
			// The bar's long side is its Y axis.
			Bar->SetRelativeRotation(FRotationMatrix::MakeFromXY(FVector::ForwardVector, Parts[Index].Along).Rotator());
			const double Thickness = Index == UE_ARRAY_COUNT(Parts) - 1 ? MalwareDotSize : MalwareBarThickness;
			Bar->SetRelativeScale3D(FVector(MalwareBarThickness, Parts[Index].Length, Thickness) / GreyBoxMeshSize);
			Bar->SetVisibility(false);
			if (CubeMesh.Succeeded())
			{
				Bar->SetStaticMesh(CubeMesh.Object);
			}
		}
	}

	for (int32 Index = 0; Index < AimLineCount; ++Index)
	{
		UStaticMeshComponent* Line = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("AimLine%d"), Index));
		Line->SetupAttachment(Body);
		Line->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Line->SetCastShadow(false);
		Line->SetVisibility(false);
		if (CubeMesh.Succeeded())
		{
			Line->SetStaticMesh(CubeMesh.Object);
		}
		AimLines.Add(Line);
	}

	Stats = CreateDefaultSubobject<UVehicleStatsComponent>(TEXT("Stats"));
	Modifiers = CreateDefaultSubobject<UVehicleModifierComponent>(TEXT("Modifiers"));
	Passive = CreateDefaultSubobject<UVehiclePassiveComponent>(TEXT("Passive"));
	Zones = CreateDefaultSubobject<UVehicleZoneComponent>(TEXT("Zones"));
	Ability = CreateDefaultSubobject<UVehicleAbilityComponent>(TEXT("Ability"));
	AbilityLook = CreateDefaultSubobject<UAbilityLookComponent>(TEXT("AbilityLook"));
	SurfaceLook = CreateDefaultSubobject<UVehicleSurfaceLookComponent>(TEXT("SurfaceLook"));

	HoverMovement = CreateDefaultSubobject<UHoverMovementComponent>(TEXT("HoverMovement"));

	Impact = CreateDefaultSubobject<UVehicleImpactComponent>(TEXT("Impact"));

	RaceCamera = CreateDefaultSubobject<URaceCameraComponent>(TEXT("RaceCamera"));
	RaceCamera->SetupAttachment(Body);
}

float ARaceVehicle::GetBodyMass() const
{
	return Body->GetMass();
}

void ARaceVehicle::HandleImpact(const FVehicleImpactInfo& ImpactInfo)
{
	RaceCamera->AddImpactShake(ImpactInfo.Strength);
}

const UCharacterDefinition* ARaceVehicle::GetCharacter() const
{
	if (Character)
	{
		return Character;
	}
	return GetDefault<UCosmicHotshotsSettings>()->DefaultCharacter.LoadSynchronous();
}

const UVehicleTuningData* ARaceVehicle::GetActiveTuning() const
{
	if (Tuning)
	{
		return Tuning;
	}

	const UCharacterDefinition* ActiveCharacter = GetCharacter();
	if (ActiveCharacter && ActiveCharacter->BaseTuning)
	{
		return ActiveCharacter->BaseTuning;
	}
	if (const UVehicleTuningData* ProjectDefault = GetDefault<UCosmicHotshotsSettings>()->DefaultVehicleTuning.LoadSynchronous())
	{
		return ProjectDefault;
	}
	return GetDefault<UVehicleTuningData>();
}

void ARaceVehicle::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	HoverMovement->SetUpdatedBody(Body);
	Impact->OnImpact.AddUniqueDynamic(this, &ARaceVehicle::HandleImpact);

	ApplyCharacter();
}

void ARaceVehicle::SetCharacter(const UCharacterDefinition* InCharacter)
{
	Character = InCharacter;
	ApplyCharacter();
}

void ARaceVehicle::ApplyCharacter()
{
	const UCharacterDefinition* ActiveCharacter = GetCharacter();
	const UVehicleTuningData* ActiveTuning = GetActiveTuning();

	Stats->SetBase(ActiveTuning, ActiveCharacter ? ActiveCharacter->GetStatModifiers(ActiveTuning) : FVehicleStatModifiers());
	Stats->SetModifierSource(Modifiers);
	Passive->SetModifiers(Modifiers);

	ApplyBodyShape(*ActiveTuning);
	ApplyBodyPhysics(*ActiveTuning);
	ApplyAppearance(ActiveCharacter);

	HoverMovement->SetTuning(ActiveTuning);
	HoverMovement->SetStats(Stats);
	HoverMovement->SetModifierComponents(Modifiers, Passive);
	HoverMovement->SetZoneComponent(Zones);
	HoverMovement->SetAbilityComponent(Ability);
	HoverMovement->SetCharacter(ActiveCharacter);
	Ability->SetDefinition(ActiveCharacter ? ActiveCharacter->ActiveAbility.Get() : nullptr);
	Passive->SetDefinition(ActiveCharacter ? ActiveCharacter->PassiveDefinition.Get() : nullptr);
	Impact->Initialize(HoverMovement);
}

void ARaceVehicle::ApplyBodyShape(const UVehicleTuningData& ActiveTuning)
{
	Body->SetHullSize(ActiveTuning.BodySize);
}

void ARaceVehicle::ApplyBodyPhysics(const UVehicleTuningData& ActiveTuning)
{
	if (!BodySurfaceMaterial)
	{
		BodySurfaceMaterial = NewObject<UPhysicalMaterial>(this, TEXT("BodySurfaceMaterial"));
	}
	BodySurfaceMaterial->Friction = ActiveTuning.BodyFriction;
	BodySurfaceMaterial->StaticFriction = ActiveTuning.BodyFriction;
	BodySurfaceMaterial->Restitution = ActiveTuning.BodyRestitution;
	BodySurfaceMaterial->FrictionCombineMode = EFrictionCombineMode::Min;
	BodySurfaceMaterial->bOverrideFrictionCombineMode = true;
	BodySurfaceMaterial->RestitutionCombineMode = EFrictionCombineMode::Min;
	BodySurfaceMaterial->bOverrideRestitutionCombineMode = true;
	Body->SetPhysMaterialOverride(BodySurfaceMaterial);

	Body->SetAngularDamping(ActiveTuning.AngularDamping);
	Body->SetLinearDamping(0.f);
	Body->SetMassOverrideInKg(NAME_None, Stats->GetMassKg(), true);
}

void ARaceVehicle::ApplyDriverBody(const UCharacterDefinition* ActiveCharacter)
{
	if (DriverBody)
	{
		DriverBody->DestroyComponent();
		DriverBody = nullptr;
	}
	const UWorld* World = GetWorld();
	if (!ActiveCharacter || !World || !World->IsGameWorld())
	{
		return;
	}
	// On the car's visible mesh, so the body turns, hops and blinks with it. The seat is measured from the middle
	// of the placeholder box's top face; a real hovercar mesh has its seat measured from its own origin.
	const bool bGreyBox = VisualMesh->GetStaticMesh() == GreyBoxMesh;
	const FVector SeatCentre(0.0, 0.0, bGreyBox ? Stats->GetTuning()->BodySize.Z * 0.5 : 0.0);
	DriverBody = CosmicHotshots::CharacterBody::CreateSeated(*this, *VisualMesh, ActiveCharacter->Body, SeatCentre);
	if (DriverBody)
	{
		UE_LOG(LogCosmicVehicle, Log, TEXT("DRIVER_BODY %s: the model of %s is seated"), *GetName(), *ActiveCharacter->GetName());
	}
}

void ARaceVehicle::ApplyAppearance(const UCharacterDefinition* ActiveCharacter)
{
	UStaticMesh* CharacterMesh = ActiveCharacter ? ActiveCharacter->HovercarMesh.LoadSynchronous() : nullptr;

	if (CharacterMesh)
	{
		// A real hovercar mesh is authored at its final size.
		VisualMesh->SetStaticMesh(CharacterMesh);
		VisualMesh->SetRelativeScale3D(FVector::OneVector);
		ApplyDriverBody(ActiveCharacter);
		return;
	}

	// Grey-box placeholder: a box of the body's size, tinted with the character colour.
	VisualMesh->SetStaticMesh(GreyBoxMesh);
	VisualMesh->SetRelativeScale3D(Stats->GetTuning()->BodySize / GreyBoxMeshSize);
	ApplyDriverBody(ActiveCharacter);

	const UVehicleTuningData* ActiveTuning = Stats->GetTuning();
	UMaterialInterface* PlaceholderMaterial = ActiveTuning->PlaceholderMaterial.LoadSynchronous();
	if (!PlaceholderMaterial)
	{
		return;
	}

	if (!GreyBoxMaterial || GreyBoxMaterial->Parent != PlaceholderMaterial)
	{
		GreyBoxMaterial = UMaterialInstanceDynamic::Create(PlaceholderMaterial, this);
	}
	VisualMesh->SetMaterial(0, GreyBoxMaterial);
	GreyBoxMaterial->SetVectorParameterValue(GreyBoxColourParameter, ActiveCharacter ? ActiveCharacter->Colour : ActiveTuning->PlaceholderColour);
}

void ARaceVehicle::SetInput(const FVehicleInputState& InInput)
{
	HoverMovement->SetInput(InInput);
}

void ARaceVehicle::SetShieldShown(bool bShown)
{
	if (!ShieldPivot)
	{
		return;
	}
	if (ShieldPivot->IsVisible() != bShown)
	{
		ShieldPivot->SetVisibility(bShown, true);
	}
	if (bShown && GetWorld())
	{
		ShieldPivot->SetRelativeRotation(FRotator(0.0, FMath::Fmod(GetWorld()->GetTimeSeconds() * ShieldTurnRate, 360.0), 0.0));
	}
}

void ARaceVehicle::SetChaseMarker(bool bShown, float GapShare)
{
	if (!ChasePivot)
	{
		return;
	}
	if (ChasePivot->IsVisible() != bShown)
	{
		ChasePivot->SetVisibility(bShown, true);
	}
	if (!bShown)
	{
		return;
	}
	if (!ChaseMaterial && GreyBoxMaterial)
	{
		ChaseMaterial = UMaterialInstanceDynamic::Create(GreyBoxMaterial->Parent, this);
		ChaseMaterial->SetVectorParameterValue(GreyBoxColourParameter, ChaseColour);
	}
	const double Length = FMath::Lerp(ChaseBarLengthNear, ChaseBarLengthFar, static_cast<double>(FMath::Clamp(GapShare, 0.f, 1.f)));
	for (USceneComponent* Child : ChasePivot->GetAttachChildren())
	{
		if (UStaticMeshComponent* Bar = Cast<UStaticMeshComponent>(Child))
		{
			Bar->SetRelativeScale3D(FVector(ChaseBarThickness, Length, ChaseBarThickness) / GreyBoxMeshSize);
			if (ChaseMaterial && Bar->GetMaterial(0) != ChaseMaterial)
			{
				Bar->SetMaterial(0, ChaseMaterial);
			}
		}
	}
}

void ARaceVehicle::SetMalwareMarker(bool bShown)
{
	if (!MalwarePivot)
	{
		return;
	}
	if (MalwarePivot->IsVisible() != bShown)
	{
		MalwarePivot->SetVisibility(bShown, true);
	}
	if (!bShown)
	{
		return;
	}
	if (!MalwareMaterial && GreyBoxMaterial)
	{
		MalwareMaterial = UMaterialInstanceDynamic::Create(GreyBoxMaterial->Parent, this);
		MalwareMaterial->SetVectorParameterValue(GreyBoxColourParameter, MalwareColour);
		for (USceneComponent* Child : MalwarePivot->GetAttachChildren())
		{
			if (UStaticMeshComponent* Bar = Cast<UStaticMeshComponent>(Child))
			{
				Bar->SetMaterial(0, MalwareMaterial);
			}
		}
	}
	MalwarePivot->SetRelativeRotation(FRotator(0.0, FMath::Fmod(GetWorld()->GetTimeSeconds() * MalwareTurnRate, 360.0), 0.0));
}

void ARaceVehicle::SetVisualYaw(float YawDegrees)
{
	if (VisualMesh && !FMath::IsNearlyEqual(VisualMesh->GetRelativeRotation().Yaw, YawDegrees, 0.01))
	{
		VisualMesh->SetRelativeRotation(FRotator(0.0, YawDegrees, 0.0));
	}
}

void ARaceVehicle::SetVisualRotation(const FRotator& Rotation)
{
	if (VisualMesh && !VisualMesh->GetRelativeRotation().Equals(Rotation, 0.01))
	{
		VisualMesh->SetRelativeRotation(Rotation);
	}
}

void ARaceVehicle::SetVisualLift(float Height)
{
	if (VisualMesh && !FMath::IsNearlyEqual(VisualMesh->GetRelativeLocation().Z, Height, 0.01))
	{
		const FVector Location = VisualMesh->GetRelativeLocation();
		VisualMesh->SetRelativeLocation(FVector(Location.X, Location.Y, Height));
	}
}

void ARaceVehicle::SetAimLines(bool bAim, bool bFired, float Range, float HalfWidth)
{
	for (int32 Index = 0; Index < AimLines.Num(); ++Index)
	{
		UStaticMeshComponent* Line = AimLines[Index];
		if (!Line)
		{
			continue;
		}
		// The fired beam is the middle line alone, seen by everybody; the aim lines are for the car's own player.
		const bool bBeam = bFired && Index == 0;
		const bool bShown = bBeam || (bAim && !bFired);
		if (Line->IsVisible() != bShown)
		{
			Line->SetVisibility(bShown);
		}
		if (!bShown)
		{
			continue;
		}
		Line->SetOnlyOwnerSee(!bBeam);
		const double Side = Index == 0 ? 0.0 : (Index == 1 ? -HalfWidth : HalfWidth);
		Line->SetRelativeLocation(FVector(Range * 0.5, Side, 0.0));
		Line->SetRelativeScale3D(FVector(Range, bBeam ? AimBeamWidth : AimLineWidth, AimLineHeight) / GreyBoxMeshSize);
	}
}

void ARaceVehicle::SetVisualShown(bool bShown)
{
	if (VisualMesh && VisualMesh->IsVisible() != bShown)
	{
		// The driver's body is attached to the mesh and blinks with it.
		VisualMesh->SetVisibility(bShown, true);
	}
}
