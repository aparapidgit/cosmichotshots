#include "Vehicle/VehicleSurfaceLookComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Race/TrackSplineActor.h"
#include "Race/TrackSurfaceDefinition.h"
#include "UObject/ConstructorHelpers.h"
#include "Vehicle/HoverMovementComponent.h"
#include "Vehicle/HoverSim.h"
#include "Vehicle/RaceVehicle.h"

namespace
{
	const FName SurfaceColourParameter(TEXT("Colour"));

	// Blocks: how many one car can have in the air, seconds one lives, gravity on it (cm/s^2), the share of the
	// car's speed it keeps (so it falls behind the car, not with it), and the speed (cm/s) at which the
	// full spray rate is reached. Below MinSpraySpeed nothing is thrown up.
	constexpr int32 MaxBlocks = 28;
	constexpr float BlockLifetime = 0.7f;
	constexpr double BlockGravity = 980.0;
	constexpr double BlockCarSpeedShare = 0.35;
	constexpr float FullSpraySpeed = 3000.f;
	constexpr float MinSpraySpeed = 300.f;
	// A block leaves at 60 to 100 % of the surface's speeds, from the back half of the car.
	constexpr float BlockSpeedMinShare = 0.6f;
	// The surface counts as "under the car" for the look from this sink level on.
	constexpr float LookMinSinkLevel = 0.5f;

	// Marks: how many one car can leave, one every MarkSpacing cm, MarkLength long and as wide as the car's
	// share MarkWidthShare, MarkThickness thick, this far above the ground against z-fighting, and how
	// much darker than the ground.
	constexpr int32 MaxMarks = 48;
	constexpr float MarkSpacing = 300.f;
	constexpr double MarkLength = 290.0;
	constexpr double MarkWidthShare = 0.8;
	constexpr double MarkThickness = 2.0;
	constexpr double MarkLift = 3.0;
	constexpr float MarkDarken = 0.55f;
	// Blocks are a little darker than the ground they come from, so they show against it.
	constexpr float BlockDarken = 0.6f;

	constexpr double CubeEdge = 100.0;
}

UVehicleSurfaceLookComponent::UVehicleSurfaceLookComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		CubeMesh = Cube.Object;
	}
}

void UVehicleSurfaceLookComponent::BeginPlay()
{
	Super::BeginPlay();

	// The surfaces of this track. None: nothing to show, so no tick.
	if (const ATrackSplineActor* Track = ATrackSplineActor::Find(GetWorld()))
	{
		for (const FTrackStripSpan& Span : Track->GetStrips())
		{
			if (Span.Surface)
			{
				Surfaces.Add(Span.Surface->GetFName(), Span.Surface);
			}
		}
		for (const FTrackSurfacePatch& Patch : Track->GetPatches())
		{
			if (Patch.Surface)
			{
				Surfaces.Add(Patch.Surface->GetFName(), Patch.Surface);
			}
		}
	}
	SetComponentTickEnabled(Surfaces.Num() > 0);
}

UStaticMeshComponent* UVehicleSurfaceLookComponent::MakePiece()
{
	AActor* Owner = GetOwner();
	if (!Owner || !CubeMesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Owner);
	Piece->SetupAttachment(Owner->GetRootComponent());
	Piece->SetUsingAbsoluteLocation(true);
	Piece->SetUsingAbsoluteRotation(true);
	Piece->SetUsingAbsoluteScale(true);
	Piece->SetStaticMesh(CubeMesh);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetCastShadow(false);
	Piece->SetVisibility(false);
	Piece->RegisterComponent();
	return Piece;
}

UMaterialInstanceDynamic* UVehicleSurfaceLookComponent::GetMaterial(const UTrackSurfaceDefinition& Surface, bool bMark)
{
	TMap<FName, TObjectPtr<UMaterialInstanceDynamic>>& Materials = bMark ? MarkMaterials : BlockMaterials;
	if (const TObjectPtr<UMaterialInstanceDynamic>* Found = Materials.Find(Surface.GetFName()))
	{
		return *Found;
	}
	// The car's own placeholder material, in the surface's colour.
	const ARaceVehicle* Vehicle = Cast<ARaceVehicle>(GetOwner());
	const UStaticMeshComponent* CarMesh = Vehicle ? Vehicle->GetVisualMesh() : nullptr;
	UMaterialInterface* CarMaterial = CarMesh ? CarMesh->GetMaterial(0) : nullptr;
	UMaterialInstanceDynamic* Material = CarMaterial ? UMaterialInstanceDynamic::Create(CarMaterial->GetMaterial(), this) : nullptr;
	if (Material)
	{
		const FLinearColor Colour = Surface.Colour * (bMark ? MarkDarken : BlockDarken);
		Material->SetVectorParameterValue(SurfaceColourParameter, FLinearColor(Colour.R, Colour.G, Colour.B, 1.f));
	}
	Materials.Add(Surface.GetFName(), Material);
	return Material;
}

void UVehicleSurfaceLookComponent::ThrowBlock(const UTrackSurfaceDefinition& Surface, const FTransform& Car, const FVector& CarVelocity)
{
	if (Blocks.Num() < MaxBlocks)
	{
		Blocks.AddDefaulted();
		BlockMeshes.Add(MakePiece());
	}
	const int32 Index = NextBlock;
	NextBlock = (NextBlock + 1) % MaxBlocks;
	if (!Blocks.IsValidIndex(Index) || !BlockMeshes[Index])
	{
		return;
	}

	const ARaceVehicle* Vehicle = Cast<ARaceVehicle>(GetOwner());
	const FVector HalfSize = Vehicle && Vehicle->GetVisualMesh() ? Vehicle->GetVisualMesh()->Bounds.BoxExtent : FVector(200.0, 100.0, 50.0);
	const FVector Forward = Car.GetUnitAxis(EAxis::X);
	const FVector Right = Car.GetUnitAxis(EAxis::Y);
	const float Side = FMath::FRandRange(-1.f, 1.f);

	FPiece& Block = Blocks[Index];
	Block.bActive = true;
	Block.Age = 0.f;
	Block.Lifetime = BlockLifetime;
	Block.Location = Car.GetLocation() - Forward * FMath::FRandRange(0.f, 1.f) * HalfSize.X + Right * Side * HalfSize.Y - FVector::UpVector * HalfSize.Z;
	Block.Velocity = CarVelocity * BlockCarSpeedShare
		+ FVector::UpVector * Surface.SprayUpSpeed * FMath::FRandRange(BlockSpeedMinShare, 1.f)
		+ Right * FMath::Sign(Side) * Surface.SpraySideSpeed * FMath::FRandRange(BlockSpeedMinShare, 1.f);

	UStaticMeshComponent* Mesh = BlockMeshes[Index];
	Mesh->SetMaterial(0, GetMaterial(Surface, false));
	Mesh->SetWorldScale3D(FVector(Surface.SpraySize / CubeEdge));
	Mesh->SetWorldLocationAndRotation(Block.Location, Car.GetRotation());
	Mesh->SetVisibility(true);
}

void UVehicleSurfaceLookComponent::LeaveMark(const UTrackSurfaceDefinition& Surface, const FTransform& Car)
{
	if (Marks.Num() < MaxMarks)
	{
		Marks.AddDefaulted();
		MarkMeshes.Add(MakePiece());
	}
	const int32 Index = NextMark;
	NextMark = (NextMark + 1) % MaxMarks;
	if (!Marks.IsValidIndex(Index) || !MarkMeshes[Index])
	{
		return;
	}

	const ARaceVehicle* Vehicle = Cast<ARaceVehicle>(GetOwner());
	const UHoverMovementComponent* Hover = Vehicle ? Vehicle->GetHoverMovement() : nullptr;
	const FVector HalfSize = Vehicle && Vehicle->GetVisualMesh() ? Vehicle->GetVisualMesh()->Bounds.BoxExtent : FVector(200.0, 100.0, 50.0);
	// The ground is the car's ride height below its underside.
	const double Clearance = Hover ? FMath::Max(Hover->GetSimState().AverageHeight, 0.f) : 0.0;

	FPiece& Mark = Marks[Index];
	Mark.bActive = true;
	Mark.Age = 0.f;
	Mark.Lifetime = Surface.TrackMarkLifetime;
	Mark.Location = Car.GetLocation() - FVector::UpVector * (HalfSize.Z + Clearance - MarkLift);

	UStaticMeshComponent* Mesh = MarkMeshes[Index];
	Mesh->SetMaterial(0, GetMaterial(Surface, true));
	Mesh->SetWorldScale3D(FVector(MarkLength / CubeEdge, 2.0 * HalfSize.Y * MarkWidthShare / CubeEdge, MarkThickness / CubeEdge));
	Mesh->SetWorldLocationAndRotation(Mark.Location, FRotator(0.0, Car.Rotator().Yaw, 0.0));
	Mesh->SetVisibility(true);
}

void UVehicleSurfaceLookComponent::UpdatePieces(float DeltaTime)
{
	for (int32 Index = 0; Index < Blocks.Num(); ++Index)
	{
		FPiece& Block = Blocks[Index];
		if (!Block.bActive)
		{
			continue;
		}
		Block.Age += DeltaTime;
		Block.Velocity.Z -= BlockGravity * DeltaTime;
		Block.Location += Block.Velocity * DeltaTime;
		if (UStaticMeshComponent* Mesh = BlockMeshes[Index])
		{
			Block.bActive = Block.Age < Block.Lifetime;
			Mesh->SetVisibility(Block.bActive);
			Mesh->SetWorldLocation(Block.Location);
		}
	}
	for (int32 Index = 0; Index < Marks.Num(); ++Index)
	{
		FPiece& Mark = Marks[Index];
		if (!Mark.bActive)
		{
			continue;
		}
		Mark.Age += DeltaTime;
		if (Mark.Age >= Mark.Lifetime)
		{
			Mark.bActive = false;
			if (UStaticMeshComponent* Mesh = MarkMeshes[Index])
			{
				Mesh->SetVisibility(false);
			}
		}
	}
}

void UVehicleSurfaceLookComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdatePieces(DeltaTime);

	const ARaceVehicle* Vehicle = Cast<ARaceVehicle>(GetOwner());
	const UHoverMovementComponent* Hover = Vehicle ? Vehicle->GetHoverMovement() : nullptr;
	if (!Hover)
	{
		return;
	}
	const FHoverSimState& State = Hover->GetSimState();
	const TObjectPtr<const UTrackSurfaceDefinition>* Found = State.SurfaceSinkLevel >= LookMinSinkLevel ? Surfaces.Find(State.SurfaceName) : nullptr;
	const float Speed = FMath::Abs(State.ForwardSpeed);
	if (!Found || !*Found || Speed < MinSpraySpeed)
	{
		BlocksOwed = 0.f;
		SinceMark = MarkSpacing;
		return;
	}
	const UTrackSurfaceDefinition& Surface = **Found;
	const FTransform Car = Vehicle->GetActorTransform();

	// Faster = more thrown up.
	BlocksOwed += Surface.SprayRate * FMath::Min(Speed / FullSpraySpeed, 1.f) * DeltaTime;
	const FVector CarVelocity = Vehicle->GetVelocity();
	while (BlocksOwed >= 1.f)
	{
		BlocksOwed -= 1.f;
		ThrowBlock(Surface, Car, CarVelocity);
	}

	if (Surface.bLeavesTracks)
	{
		SinceMark += Speed * DeltaTime;
		if (SinceMark >= MarkSpacing)
		{
			SinceMark = 0.f;
			LeaveMark(Surface, Car);
		}
	}
}
