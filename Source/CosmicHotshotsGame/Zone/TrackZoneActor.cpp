#include "Zone/TrackZoneActor.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Race/RaceDebug.h"
#include "Race/RaceGameState.h"
#include "UObject/ConstructorHelpers.h"
#include "Vehicle/VehicleTuningData.h"
#include "Zone/TrackZoneDefinition.h"
#include "Zone/TrackZoneTable.h"

namespace
{
	// Engine basic shapes are 100 cm across.
	constexpr float ZoneShapeSize = 100.f;
	/** Vector parameter of the project's placeholder material (UVehicleTuningData::PlaceholderMaterial), the one the cars use. */
	const FName ZoneColourParameter(TEXT("Colour"));

	/** A dynamic instance of the placeholder material on a mesh, set to a colour. Null when the project has no placeholder material. */
	UMaterialInstanceDynamic* MakeZoneMaterial(UStaticMeshComponent* Mesh, UObject* Outer, const FLinearColor& Colour)
	{
		const UVehicleTuningData* Tuning = GetDefault<UCosmicHotshotsSettings>()->DefaultVehicleTuning.LoadSynchronous();
		UMaterialInterface* Placeholder = Tuning ? Tuning->PlaceholderMaterial.LoadSynchronous() : nullptr;
		UMaterialInstanceDynamic* Material = Placeholder ? UMaterialInstanceDynamic::Create(Placeholder, Outer) : nullptr;
		if (Material)
		{
			Material->SetVectorParameterValue(ZoneColourParameter, Colour);
			Mesh->SetMaterial(0, Material);
		}
		return Material;
	}

	// Placeholder look (cm): thickness of the floor plate, how high it and the label sit above the road.
	constexpr float ZonePlateThickness = 4.f;
	constexpr float ZonePlateHeight = 6.f;
	constexpr float ZoneLabelHeight = 350.f;
	constexpr float ZoneLabelSize = 120.f;
	constexpr float ZoneMarkerHeight = 12.f;
	/** The meteor marker starts at this share of the impact radius and grows to all of it. */
	constexpr float ZoneMarkerStartShare = 0.2f;
	const FLinearColor ZoneMarkerColour(1.f, 0.1f, 0.02f, 1.f);

	// Dust Vortex (placeholder): bars standing on a ring around the eye, leaning into the turn, the whole ring turning.
	constexpr int32 VortexBarCount = 6;
	constexpr float VortexBarHeight = 700.f;
	constexpr float VortexBarThickness = 45.f;
	constexpr float VortexBarLean = 25.f;
	constexpr float VortexTurnRate = 150.f;
	const FLinearColor VortexBarColour(1.f, 0.45f, 0.05f, 1.f);

	// Magnetonium (placeholder): a disc as wide as its reach, a tall block where the magnet stands, and rows of
	// arrowheads on the road that point at the magnet and slide across the track towards it. The arrowheads grow
	// towards the magnet, as the pull gets stronger.
	constexpr float MagnetRockHeight = 900.f;
	constexpr float MagnetRockThickness = 220.f;
	constexpr int32 MagnetRowsPerSide = 4;
	constexpr int32 MagnetArrowsPerRow = 3;
	/** Bars in one arrowhead. */
	constexpr int32 MagnetArrowBars = 2;
	constexpr float MagnetStripSpeed = 700.f;
	/** Length and width of one bar of an arrowhead at the edge of the reach and at the magnet. */
	constexpr float MagnetArrowLengthFar = 120.f;
	constexpr float MagnetArrowLengthNear = 420.f;
	constexpr float MagnetArrowWidthFar = 25.f;
	constexpr float MagnetArrowWidthNear = 90.f;
	/** Degrees between a bar of an arrowhead and the line to the magnet. */
	constexpr float MagnetArrowAngle = 40.f;
	/** The arrowheads of a row are spread over this share of the reach along the track at the row's place. */
	constexpr float MagnetStripLengthShare = 0.6f;
	/** The disc is this much darker than the zone's colour, so the strips stand out on it. */
	constexpr float MagnetPlateBrightness = 0.06f;
	/** Zones that overlap (two magnets side by side) lie at slightly different heights, so they do not flicker. */
	constexpr int32 ZoneLayerCount = 4;
	constexpr float ZoneLayerStep = 1.5f;
	constexpr float MagnetStripHeight = ZonePlateHeight + ZoneLayerCount * ZoneLayerStep + ZonePlateThickness;

	// Debug drawing (ch.Debug.Zones).
	constexpr float ZoneDebugHeight = 150.f;
	constexpr float ZoneDebugThickness = 6.f;
	constexpr int32 ZoneDebugCircleSegments = 32;
}

ATrackZone::ATrackZone()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	// Zones never block or overlap anything: cars are tested against them by position in the physics step.
	Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
	Plate->SetupAttachment(RootComponent);
	Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Plate->SetMobility(EComponentMobility::Movable);
	Plate->SetCastShadow(false);

	VortexPivot = CreateDefaultSubobject<USceneComponent>(TEXT("VortexPivot"));
	VortexPivot->SetupAttachment(RootComponent);

	MagnetRock = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MagnetRock"));
	MagnetRock->SetupAttachment(RootComponent);
	MagnetRock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MagnetRock->SetMobility(EComponentMobility::Movable);
	MagnetRock->SetCastShadow(false);
	MagnetRock->SetVisibility(false);

	MeteorMarker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeteorMarker"));
	MeteorMarker->SetupAttachment(RootComponent);
	MeteorMarker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeteorMarker->SetMobility(EComponentMobility::Movable);
	MeteorMarker->SetCastShadow(false);
	MeteorMarker->SetVisibility(false);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(ZoneLabelSize);
	// Faces the cars coming towards the zone.
	Label->SetRelativeLocationAndRotation(FVector(0.0, 0.0, ZoneLabelHeight), FRotator(0.0, 180.0, 0.0));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		CubeShape = CubeMesh.Object;
		Plate->SetStaticMesh(CubeMesh.Object);
		MagnetRock->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		CylinderShape = CylinderMesh.Object;
		MeteorMarker->SetStaticMesh(CylinderMesh.Object);
	}
}

void ATrackZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	UpdateLook();
}

void ATrackZone::SetDefinition(const UTrackZoneDefinition* InDefinition)
{
	Definition = InDefinition;
	UpdateLook();
}

void ATrackZone::SetTrackPlacement(int32 InSeed, float InHalfWidth, const FVector& InTrackDirection)
{
	Seed = InSeed;
	PlacedHalfWidth = InHalfWidth;
	TrackDirection = InTrackDirection.GetSafeNormal2D();
	bPlaced = true;
	UpdateLook();
}

void ATrackZone::UpdateLook()
{
	if (!Definition)
	{
		return;
	}

	// Round zones show their whole reach; box zones their length and width.
	const bool bRound = Definition->Type == ETrackZoneType::Magnetonium || Definition->Type == ETrackZoneType::DustVortex;
	const float HalfWidth = bPlaced ? PlacedHalfWidth : FMath::Max(Definition->HalfWidth, Definition->HalfLength);
	const FVector HalfSize = bRound ? FVector(Definition->Radius, Definition->Radius, 0.f) : FVector(Definition->HalfLength, HalfWidth, 0.f);
	const bool bMagnet = Definition->Type == ETrackZoneType::Magnetonium;
	const float Layer = (((Seed % ZoneLayerCount) + ZoneLayerCount) % ZoneLayerCount) * ZoneLayerStep;
	if (UStaticMesh* PlateShape = bMagnet ? CylinderShape : CubeShape)
	{
		Plate->SetStaticMesh(PlateShape);
	}
	Plate->SetRelativeLocation(FVector(0.0, 0.0, ZonePlateHeight + (bMagnet ? Layer : 0.f)));
	Plate->SetRelativeScale3D(FVector(2.f * HalfSize.X / ZoneShapeSize, 2.f * HalfSize.Y / ZoneShapeSize, ZonePlateThickness / ZoneShapeSize));

	const FLinearColor PlateColour = bMagnet ? Definition->Colour * MagnetPlateBrightness : Definition->Colour;
	if (!PlateMaterial)
	{
		PlateMaterial = MakeZoneMaterial(Plate, this, PlateColour);
	}
	else
	{
		PlateMaterial->SetVectorParameterValue(ZoneColourParameter, PlateColour);
		Plate->SetMaterial(0, PlateMaterial);
	}
	Label->SetText(Definition->DisplayName);
	Label->SetRelativeLocation(FVector(0.0, 0.0, bMagnet ? MagnetRockHeight + ZoneLabelSize : ZoneLabelHeight));

	// Magnetonium: the block where the magnet stands and the strips sliding towards it.
	MagnetRock->SetVisibility(bMagnet);
	if (bMagnet)
	{
		MagnetRock->SetRelativeLocation(FVector(0.0, 0.0, MagnetRockHeight * 0.5));
		MagnetRock->SetRelativeScale3D(FVector(MagnetRockThickness, MagnetRockThickness, MagnetRockHeight) / ZoneShapeSize);
		if (!MagnetMaterial)
		{
			MagnetMaterial = MakeZoneMaterial(MagnetRock, this, Definition->Colour);
		}
		else
		{
			MagnetMaterial->SetVectorParameterValue(ZoneColourParameter, Definition->Colour);
		}
		if (MagnetStrips.IsEmpty() && CubeShape)
		{
			for (int32 Index = 0; Index < 2 * MagnetRowsPerSide * MagnetArrowsPerRow * MagnetArrowBars; ++Index)
			{
				UStaticMeshComponent* Strip = NewObject<UStaticMeshComponent>(this);
				Strip->SetMobility(EComponentMobility::Movable);
				Strip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Strip->SetCastShadow(false);
				Strip->SetStaticMesh(CubeShape);
				Strip->SetupAttachment(RootComponent);
				Strip->RegisterComponent();
				if (MagnetMaterial)
				{
					Strip->SetMaterial(0, MagnetMaterial);
				}
				MagnetStrips.Add(Strip);
			}
		}
	}
	for (UStaticMeshComponent* Strip : MagnetStrips)
	{
		Strip->SetVisibility(bMagnet);
	}
	if (bMagnet)
	{
		PlaceMagnetStrips(0.f);
	}
	Label->SetTextRenderColor(Definition->Colour.ToFColor(true));

	// Dust Vortex: the turning bars, standing on the edge of the eye (the part that spins a car).
	const bool bVortex = Definition->Type == ETrackZoneType::DustVortex;
	if (bVortex && VortexBars.IsEmpty() && Plate->GetStaticMesh())
	{
		for (int32 Index = 0; Index < VortexBarCount; ++Index)
		{
			UStaticMeshComponent* Bar = NewObject<UStaticMeshComponent>(this);
			Bar->SetMobility(EComponentMobility::Movable);
			Bar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Bar->SetCastShadow(false);
			Bar->SetStaticMesh(CubeShape);
			Bar->SetupAttachment(VortexPivot);
			Bar->RegisterComponent();
			if (!VortexMaterial)
			{
				VortexMaterial = MakeZoneMaterial(Bar, this, VortexBarColour);
			}
			else
			{
				Bar->SetMaterial(0, VortexMaterial);
			}
			VortexBars.Add(Bar);
		}
	}
	for (int32 Index = 0; Index < VortexBars.Num(); ++Index)
	{
		const float Angle = 360.f * Index / VortexBars.Num();
		const FRotator Around(0.f, Angle, 0.f);
		VortexBars[Index]->SetVisibility(bVortex);
		VortexBars[Index]->SetRelativeLocation(Around.RotateVector(FVector(Definition->CoreRadius, 0.0, VortexBarHeight * 0.5)));
		VortexBars[Index]->SetRelativeRotation(FRotator(0.f, Angle, VortexBarLean));
		VortexBars[Index]->SetRelativeScale3D(FVector(VortexBarThickness, VortexBarThickness, VortexBarHeight) / ZoneShapeSize);
	}
}

void ATrackZone::PlaceMagnetStrips(float Time)
{
	if (!Definition || Definition->Radius <= UE_SMALL_NUMBER)
	{
		return;
	}

	const float Radius = Definition->Radius;
	const float Layer = (((Seed % ZoneLayerCount) + ZoneLayerCount) % ZoneLayerCount) * ZoneLayerStep;
	const float Spacing = Radius / MagnetRowsPerSide;
	const int32 BarsPerRow = MagnetArrowsPerRow * MagnetArrowBars;
	const float ArmSin = FMath::Sin(FMath::DegreesToRadians(MagnetArrowAngle));
	const float ArmCos = FMath::Cos(FMath::DegreesToRadians(MagnetArrowAngle));
	for (int32 Index = 0; Index < MagnetStrips.Num(); ++Index)
	{
		// Half of the rows on each side of the magnet (across the track), each sliding from the edge to the magnet.
		const int32 Row = Index / BarsPerRow;
		const int32 Arrow = (Index % BarsPerRow) / MagnetArrowBars;
		const float Arm = Index % MagnetArrowBars == 0 ? 1.f : -1.f;
		const float Side = Row < MagnetRowsPerSide ? 1.f : -1.f;
		const float Travelled = FMath::Fmod((Row % MagnetRowsPerSide) * Spacing + Time * MagnetStripSpeed, Radius);
		const float FromMagnet = Radius - Travelled;
		const float Nearness = Travelled / Radius;
		const float RowLength = 2.f * FMath::Sqrt(FMath::Max(0.f, Radius * Radius - FromMagnet * FromMagnet)) * MagnetStripLengthShare;
		const float Along = MagnetArrowsPerRow > 1 ? RowLength * (float(Arrow) / (MagnetArrowsPerRow - 1) - 0.5f) : 0.f;
		const float Length = FMath::Lerp(MagnetArrowLengthFar, MagnetArrowLengthNear, Nearness);
		const float Width = FMath::Lerp(MagnetArrowWidthFar, MagnetArrowWidthNear, Nearness);
		// The two bars meet at the tip, which is the end nearest the magnet; each runs back and out from there.
		const FVector Tip(Along, Side * FromMagnet, MagnetStripHeight + Layer);
		const FVector Back(Arm * ArmSin, Side * ArmCos, 0.0);
		MagnetStrips[Index]->SetRelativeLocation(Tip + Back * (Length * 0.5f));
		MagnetStrips[Index]->SetRelativeRotation(Back.Rotation());
		MagnetStrips[Index]->SetRelativeScale3D(FVector(Length, Width, ZonePlateThickness) / ZoneShapeSize);
	}
}

void ATrackZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UWorld* World = GetWorld();
	if (!Definition || !World)
	{
		return;
	}

	if (Definition->Type == ETrackZoneType::DustVortex)
	{
		VortexPivot->AddLocalRotation(FRotator(0.f, VortexTurnRate * DeltaSeconds, 0.f));
	}
	else if (Definition->Type == ETrackZoneType::Magnetonium)
	{
		PlaceMagnetStrips(World->GetTimeSeconds());
	}

	// Meteor Cluster: show where the next meteor lands, growing until it does. The spot comes from the
	// same function the cars use to decide who is hit.
	const ARaceGameState* RaceState = World->GetGameState<ARaceGameState>();
	const bool bMeteors = Definition->Type == ETrackZoneType::MeteorCluster && bPlaced && RaceState;
	bool bShowMarker = false;
	if (bMeteors)
	{
		const float RaceTime = RaceState->GetRaceTime();
		const int32 NextImpact = FMath::FloorToInt32(RaceTime / Definition->MeteorPeriod) + 1;
		const float TimeToImpact = NextImpact * Definition->MeteorPeriod - RaceTime;
		if (TimeToImpact <= Definition->MeteorWarning)
		{
			FTrackZoneEntry Entry;
			Entry.Definition = Definition;
			Entry.HalfWidth = PlacedHalfWidth;
			Entry.Seed = Seed;
			float Along = 0.f;
			float Sideways = 0.f;
			FTrackZoneTable::GetMeteorSpot(Entry, NextImpact, Along, Sideways);

			const FVector Right(-TrackDirection.Y, TrackDirection.X, 0.0);
			const float Growth = Definition->MeteorWarning > UE_SMALL_NUMBER ? 1.f - TimeToImpact / Definition->MeteorWarning : 1.f;
			const float Radius = Definition->MeteorRadius * FMath::Lerp(ZoneMarkerStartShare, 1.f, Growth);
			MeteorMarker->SetWorldLocation(GetActorLocation() + TrackDirection * Along + Right * Sideways + FVector(0.0, 0.0, ZoneMarkerHeight));
			MeteorMarker->SetWorldScale3D(FVector(2.f * Radius / ZoneShapeSize, 2.f * Radius / ZoneShapeSize, ZonePlateThickness / ZoneShapeSize));
			if (!MarkerMaterial)
			{
				MarkerMaterial = MakeZoneMaterial(MeteorMarker, this, ZoneMarkerColour);
			}
			bShowMarker = true;
		}
	}
	MeteorMarker->SetVisibility(bShowMarker);

#if !UE_BUILD_SHIPPING
	if (CosmicHotshots::RaceCVars::DebugZones.GetValueOnGameThread() != 0)
	{
		const FColor Colour = Definition->Colour.ToFColor(true);
		const FVector Centre = GetActorLocation() + FVector(0.0, 0.0, ZoneDebugHeight);
		const bool bRound = Definition->Type == ETrackZoneType::Magnetonium || Definition->Type == ETrackZoneType::DustVortex;
		if (bRound)
		{
			DrawDebugCircle(World, Centre, Definition->Radius, ZoneDebugCircleSegments, Colour, false, -1.f, 0, ZoneDebugThickness, FVector::ForwardVector, FVector::RightVector, false);
		}
		else
		{
			const float HalfWidth = bPlaced ? PlacedHalfWidth : Definition->HalfWidth;
			DrawDebugBox(World, Centre, FVector(Definition->HalfLength, HalfWidth, ZoneDebugHeight), GetActorQuat(), Colour, false, -1.f, 0, ZoneDebugThickness);
		}
		DrawDebugString(World, Centre, FString::Printf(TEXT("%s (%s)"), *Definition->DisplayName.ToString(), *GetName()), nullptr, Colour, 0.f);
	}
#endif
}
