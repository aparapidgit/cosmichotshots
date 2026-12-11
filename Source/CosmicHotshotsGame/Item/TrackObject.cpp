#include "Item/TrackObject.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Item/ItemSystemComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Vehicle/VehicleTuningData.h"

namespace
{
	// Engine basic shapes are 100 cm across.
	constexpr float ShapeSize = 100.f;
	/** Vector parameter of the project's placeholder material (UVehicleTuningData::PlaceholderMaterial). */
	const FName ColourParameter(TEXT("Colour"));

	// Placeholder look. The mine: red, round, shallow (developer decision).
	const FLinearColor MineColour(0.9f, 0.05f, 0.05f);
	/** A piece of Veyro's trail: a bright flat disc as wide as its trigger. */
	const FLinearColor TrailColour(0.3f, 1.f, 0.9f);
	constexpr float TrailHeight = 8.f;
	constexpr float MineDiameter = 160.f;
	constexpr float MineHeight = 25.f;

	// The Wallmesh: thin bars one above the other, so the track behind it stays visible (a real see-through
	// hologram needs a translucent material: final art).
	const FLinearColor WallColour(0.1f, 0.8f, 1.f);
	constexpr int32 WallBarsPerStretch = 3;
	constexpr float WallBarThickness = 8.f;
	constexpr float WallBarSpacing = 70.f;
	constexpr float WallBottom = 40.f;

	// The projectile: a short red bolt above the road.
	const FLinearColor ProjectileColour(1.f, 0.1f, 0.05f);
	const FVector ProjectileSize(180.0, 45.0, 45.0);
	constexpr double ProjectileHeight = 90.0;
	/** A sweep (Dark Stratus): a dark violet block, bigger and higher than a bolt (placeholder for a ball). */
	const FLinearColor SweepColour(0.12f, 0.02f, 0.3f);
	const FVector SweepSize(160.0, 160.0, 160.0);
	constexpr double SweepHeight = 150.0;
}

float FWallHole::GetCentre(double Time, float TrackHalfWidth) const
{
	const float Swing = Period > UE_SMALL_NUMBER ? Amplitude * FMath::Sin(static_cast<float>(FMath::Fmod(Time / Period, 1.0)) * UE_TWO_PI + Phase) : 0.f;
	const float Limit = FMath::Max(TrackHalfWidth - HalfWidth, 0.f);
	return FMath::Clamp(BaseLateral + Swing, -Limit, Limit);
}

bool FTrackObject::FitsThroughHole(float BodyLateral, double Time, float BodyHalfWidth) const
{
	for (const FWallHole& Hole : Holes)
	{
		if (FMath::Abs(BodyLateral - LateralCentre - Hole.GetCentre(Time, TrackHalfWidth)) + BodyHalfWidth <= Hole.HalfWidth)
		{
			return true;
		}
	}
	return false;
}

ATrackObjectActor::ATrackObjectActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	CubeMesh = Cube.Succeeded() ? Cube.Object : nullptr;
	CylinderMesh = Cylinder.Succeeded() ? Cylinder.Object : nullptr;
}

void ATrackObjectActor::Init(const FTrackObject& InObject, const UItemSystemComponent* InItems)
{
	Object = InObject;
	Items = InItems;

	const bool bTrail = Object.Type == ETrackObjectType::Trail;
	// A mine and a trail piece are one round part.
	const bool bMine = Object.Type == ETrackObjectType::Mine || bTrail;
	// A wall with N holes has at most N + 1 stretches of wall.
	const int32 NumParts = bMine ? 1 : (Object.Holes.Num() + 1) * WallBarsPerStretch;
	const UVehicleTuningData* Tuning = GetDefault<UCosmicHotshotsSettings>()->DefaultVehicleTuning.LoadSynchronous();
	UMaterialInterface* Placeholder = Tuning ? Tuning->PlaceholderMaterial.LoadSynchronous() : nullptr;
	if (Placeholder)
	{
		Material = UMaterialInstanceDynamic::Create(Placeholder, this);
		Material->SetVectorParameterValue(ColourParameter, bTrail ? TrailColour : bMine ? MineColour : WallColour);
	}

	for (int32 Index = 0; Index < NumParts; ++Index)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetMobility(EComponentMobility::Movable);
		// The object acts from positions in the physics step; its look never blocks or overlaps anything.
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->SetStaticMesh(bMine ? CylinderMesh : CubeMesh);
		if (Material)
		{
			Part->SetMaterial(0, Material);
		}
		Part->SetupAttachment(RootComponent);
		Part->RegisterComponent();
		Parts.Add(Part);
	}

	if (bMine)
	{
		const float Diameter = bTrail ? 2.f * Object.TriggerRadius : MineDiameter;
		const float Height = bTrail ? TrailHeight : MineHeight;
		Parts[0]->SetRelativeLocation(FVector(0.0, 0.0, Height * 0.5));
		Parts[0]->SetRelativeScale3D(FVector(Diameter, Diameter, Height) / ShapeSize);
		SetActorTickEnabled(false);
	}
	else
	{
		UpdateWall();
	}
}

void ATrackObjectActor::InitProjectile(bool bSweep)
{
	const UVehicleTuningData* Tuning = GetDefault<UCosmicHotshotsSettings>()->DefaultVehicleTuning.LoadSynchronous();
	UMaterialInterface* Placeholder = Tuning ? Tuning->PlaceholderMaterial.LoadSynchronous() : nullptr;
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(false);
	Part->SetStaticMesh(CubeMesh);
	if (Placeholder)
	{
		Material = UMaterialInstanceDynamic::Create(Placeholder, this);
		Material->SetVectorParameterValue(ColourParameter, bSweep ? SweepColour : ProjectileColour);
		Part->SetMaterial(0, Material);
	}
	Part->SetupAttachment(RootComponent);
	Part->RegisterComponent();
	Part->SetRelativeLocation(FVector(0.0, 0.0, bSweep ? SweepHeight : ProjectileHeight));
	Part->SetRelativeScale3D((bSweep ? SweepSize : ProjectileSize) / ShapeSize);
	Parts.Add(Part);
	SetActorTickEnabled(false);
}

void ATrackObjectActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateWall();
}

void ATrackObjectActor::UpdateWall()
{
	if (Object.Type != ETrackObjectType::Wallmesh || !Items)
	{
		return;
	}

	// The holes right now, from left to right; the wall is what lies between them. A hole is drawn as wide
	// as the room a car's centre has in it plus the car itself, which is its real width.
	const double Time = Items->GetObjectTime();
	TArray<FVector2f, TInlineAllocator<4>> Gaps;
	for (const FWallHole& Hole : Object.Holes)
	{
		const float Centre = Hole.GetCentre(Time, Object.TrackHalfWidth);
		Gaps.Add(FVector2f(Centre - Hole.HalfWidth, Centre + Hole.HalfWidth));
	}
	Gaps.Sort([](const FVector2f& A, const FVector2f& B) { return A.X < B.X; });

	int32 Stretch = 0;
	float From = -Object.TrackHalfWidth;
	const float WallCentre = Object.LateralCentre;
	const auto ShowStretch = [this, &Stretch, WallCentre](float Left, float Right)
	{
		for (int32 Bar = 0; Bar < WallBarsPerStretch; ++Bar)
		{
			UStaticMeshComponent* Part = Parts[Stretch * WallBarsPerStretch + Bar];
			const bool bShown = Right - Left > WallBarThickness;
			Part->SetVisibility(bShown);
			if (bShown)
			{
				Part->SetRelativeLocation(FVector(0.0, (Left + Right) * 0.5 + WallCentre, WallBottom + Bar * WallBarSpacing));
				Part->SetRelativeScale3D(FVector(WallBarThickness, Right - Left, WallBarThickness) / ShapeSize);
			}
		}
		++Stretch;
	};
	for (const FVector2f& Gap : Gaps)
	{
		ShowStretch(From, FMath::Max(Gap.X, From));
		From = FMath::Max(Gap.Y, From);
	}
	ShowStretch(From, FMath::Max(Object.TrackHalfWidth, From));
}
