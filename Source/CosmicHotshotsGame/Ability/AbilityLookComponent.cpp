#include "Ability/AbilityLookComponent.h"

#include "Ability/VehicleAbilityComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Race/RaceGameState.h"
#include "Race/RaceTrackerComponent.h"
#include "Race/TrackSplineActor.h"
#include "Race/TrackSplineTable.h"
#include "UObject/ConstructorHelpers.h"
#include "Vehicle/RaceVehicle.h"

namespace
{
	// A clone is drawn a little smaller than the car it came out of.
	constexpr double CloneScale = 0.9;

	// Shock pulse: this many rings of this many blocks each; a ring runs out to the range in RingTravelTime
	// seconds, each ring RingDelay seconds after the one before it.
	constexpr int32 RingCount = 3;
	constexpr int32 RingBlocks = 24;
	constexpr float RingTravelTime = 0.45f;
	constexpr float RingDelay = 0.12f;
	// Thickness and height of a ring's blocks (cm), the share of the ring they cover, and the engine cube's edge.
	constexpr double RingThickness = 30.0;
	constexpr double RingHeight = 20.0;
	constexpr double RingCover = 0.7;
	constexpr double CubeEdge = 100.0;

	// Lightning: seconds a bolt stays on a struck car, its height and thickness (cm), how far it jumps
	// about from frame to frame (cm), and blocks per bolt (a zigzag).
	constexpr float BoltTime = 0.6f;
	constexpr double BoltHeight = 1500.0;
	constexpr double BoltThickness = 35.0;
	constexpr double BoltJitter = 90.0;
	constexpr int32 BoltBlocks = 3;
	constexpr int32 MaxRacers = 8;

	// Thread: seconds it is shown, blocks it is made of, its thickness (cm).
	constexpr float ThreadTime = 1.f;
	constexpr int32 ThreadBlocks = 32;
	constexpr double ThreadThickness = 18.0;

	// Glow: the shell's size against the car, and how long (s) it is shown and hidden in turn.
	constexpr double GlowScale = 1.15;
	constexpr double GlowBlinkPeriod = 0.16;

	// Glitch: seconds the afterimages flicker, images per place a car left and around the car itself, and how
	// far (cm) an image jumps about.
	constexpr float GlitchTime = 0.45f;
	constexpr int32 GlitchImagesPerPlace = 3;
	constexpr int32 GlitchImagesOnCar = 2;
	constexpr int32 GlitchMaxPlaces = 2;
	constexpr double GlitchJitter = 120.0;
}

UAbilityLookComponent::UAbilityLookComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		CubeMesh = Cube.Object;
	}
}

UStaticMeshComponent* UAbilityLookComponent::MakePiece(UStaticMesh* Mesh)
{
	const ARaceVehicle* Vehicle = Cast<ARaceVehicle>(GetOwner());
	const UStaticMeshComponent* CarMesh = Vehicle ? Vehicle->GetVisualMesh() : nullptr;
	if (!Vehicle || !Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(GetOwner());
	Piece->SetupAttachment(Vehicle->GetRootComponent());
	Piece->SetUsingAbsoluteLocation(true);
	Piece->SetUsingAbsoluteRotation(true);
	Piece->SetUsingAbsoluteScale(true);
	Piece->SetStaticMesh(Mesh);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetCastShadow(false);
	if (CarMesh && CarMesh->GetMaterial(0))
	{
		Piece->SetMaterial(0, CarMesh->GetMaterial(0));
	}
	Piece->SetVisibility(false);
	Piece->RegisterComponent();
	return Piece;
}

void UAbilityLookComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ARaceVehicle* Vehicle = Cast<ARaceVehicle>(GetOwner());
	const UVehicleAbilityComponent* Ability = Vehicle ? Vehicle->GetAbility() : nullptr;
	if (!Ability || !Vehicle->GetVisualMesh())
	{
		return;
	}
	const FAbilityLookState Look = Ability->GetLookState();
	if (Look.PulseCount != SeenPulses)
	{
		SeenPulses = Look.PulseCount;
		PulseAge = 0.f;
		PulseRange = Look.PulseRange;
	}
	if (Look.StrikeCount != SeenStrikes)
	{
		SeenStrikes = Look.StrikeCount;
		BoltAge = 0.f;
		BoltMask = Look.StruckMask;
	}
	if (Look.ThreadCount != SeenThreads)
	{
		SeenThreads = Look.ThreadCount;
		ThreadAge = 0.f;
		ThreadRacer = Look.ThreadRacer;
	}
	if (Look.GlitchCount != SeenGlitches)
	{
		SeenGlitches = Look.GlitchCount;
		GlitchAge = 0.f;
		GlitchPlaces = Look.GlitchPlaces;
	}
	UpdateClones(Look);
	UpdatePulse(DeltaTime);
	UpdateBolts(DeltaTime);
	UpdateThread(DeltaTime);
	UpdateGlow(Look.bGlow);
	UpdateGlitch(DeltaTime);
}

void UAbilityLookComponent::EnsurePieces(TArray<TObjectPtr<UStaticMeshComponent>>& Pieces, int32 Count, UStaticMesh* Mesh)
{
	while (Pieces.Num() < Count)
	{
		Pieces.Add(MakePiece(Mesh));
	}
}

namespace
{
	void ShowPiece(UStaticMeshComponent* Piece, bool bShown)
	{
		if (Piece && Piece->IsVisible() != bShown)
		{
			Piece->SetVisibility(bShown);
		}
	}

	ARaceVehicle* FindRacer(const UWorld* World, int32 RacerId)
	{
		const ARaceGameState* RaceState = World ? World->GetGameState<ARaceGameState>() : nullptr;
		const URaceTrackerComponent* Tracker = RaceState ? RaceState->GetTracker() : nullptr;
		return Tracker ? Tracker->GetRacerVehicle(RacerId) : nullptr;
	}
}

void UAbilityLookComponent::UpdateBolts(float DeltaTime)
{
	const bool bRunning = BoltAge >= 0.f && BoltAge <= BoltTime;
	if (bRunning)
	{
		EnsurePieces(BoltPieces, MaxRacers * BoltBlocks, CubeMesh);
	}
	for (int32 Index = 0; Index < BoltPieces.Num(); ++Index)
	{
		const int32 RacerId = Index / BoltBlocks;
		const ARaceVehicle* Struck = bRunning && (BoltMask & (1u << RacerId)) != 0 ? FindRacer(GetWorld(), RacerId) : nullptr;
		ShowPiece(BoltPieces[Index], Struck != nullptr);
		if (Struck && BoltPieces[Index])
		{
			// A zigzag from the sky down to the car, new in every frame.
			const double BlockHeight = BoltHeight / BoltBlocks;
			const FVector Jump(FMath::FRandRange(-BoltJitter, BoltJitter), FMath::FRandRange(-BoltJitter, BoltJitter), 0.0);
			BoltPieces[Index]->SetWorldLocationAndRotation(Struck->GetActorLocation() + Jump + FVector(0.0, 0.0, BlockHeight * (Index % BoltBlocks + 0.5)), FQuat::Identity);
			BoltPieces[Index]->SetWorldScale3D(FVector(BoltThickness, BoltThickness, BlockHeight) / CubeEdge);
		}
	}
	BoltAge = bRunning ? BoltAge + DeltaTime : -1.f;
}

void UAbilityLookComponent::UpdateThread(float DeltaTime)
{
	const bool bRunning = ThreadAge >= 0.f && ThreadAge <= ThreadTime;
	const ARaceVehicle* Tied = bRunning ? FindRacer(GetWorld(), ThreadRacer) : nullptr;
	if (Tied && !Track.IsValid())
	{
		Track = ATrackSplineActor::FindTable(GetWorld());
	}
	const bool bShown = Tied && Track.IsValid() && Track->IsValid();
	if (bShown)
	{
		EnsurePieces(ThreadPieces, ThreadBlocks, CubeMesh);
		// From her along the track to the tied car: the thread goes around the bends, not through the walls.
		const FVector Start = GetOwner()->GetActorLocation();
		const FTrackProjection From = Track->Project(Start);
		const FTrackProjection To = Track->Project(Tied->GetActorLocation());
		const float Along = Track->WrappedDelta(From.Distance, To.Distance);
		const double Height = Start.Z - Track->GetFrameAtDistance(From.Distance).Location.Z;
		FVector Last = Start;
		for (int32 Index = 0; Index < ThreadBlocks; ++Index)
		{
			const float Alpha = static_cast<float>(Index + 1) / ThreadBlocks;
			const FTrackFrame Frame = Track->GetFrameAtDistance(Track->WrapDistance(From.Distance + Along * Alpha));
			const FVector Next = Frame.Location + Frame.Right * FMath::Lerp(From.LateralOffset, To.LateralOffset, Alpha) + FVector(0.0, 0.0, Height);
			if (UStaticMeshComponent* Piece = ThreadPieces[Index])
			{
				Piece->SetWorldLocationAndRotation((Last + Next) * 0.5, (Next - Last).Rotation());
				Piece->SetWorldScale3D(FVector(FVector::Dist(Last, Next), ThreadThickness, ThreadThickness) / CubeEdge);
			}
			Last = Next;
		}
	}
	for (UStaticMeshComponent* Piece : ThreadPieces)
	{
		ShowPiece(Piece, bShown);
	}
	ThreadAge = bRunning ? ThreadAge + DeltaTime : -1.f;
}

void UAbilityLookComponent::UpdateGlow(bool bGlow)
{
	const UStaticMeshComponent* CarMesh = CastChecked<ARaceVehicle>(GetOwner())->GetVisualMesh();
	if (bGlow && !GlowPiece)
	{
		GlowPiece = MakePiece(CarMesh->GetStaticMesh());
	}
	if (!GlowPiece)
	{
		return;
	}
	const bool bShown = bGlow && FMath::Fmod(GetWorld()->GetTimeSeconds(), GlowBlinkPeriod) < GlowBlinkPeriod * 0.5;
	ShowPiece(GlowPiece, bShown);
	if (bShown)
	{
		GlowPiece->SetWorldLocationAndRotation(CarMesh->GetComponentLocation(), CarMesh->GetComponentQuat());
		GlowPiece->SetWorldScale3D(CarMesh->GetComponentScale() * GlowScale);
	}
}

void UAbilityLookComponent::UpdateGlitch(float DeltaTime)
{
	const UStaticMeshComponent* CarMesh = CastChecked<ARaceVehicle>(GetOwner())->GetVisualMesh();
	const bool bRunning = GlitchAge >= 0.f && GlitchAge <= GlitchTime;
	if (bRunning)
	{
		EnsurePieces(GlitchPieces, GlitchMaxPlaces * GlitchImagesPerPlace + GlitchImagesOnCar, CarMesh->GetStaticMesh());
	}
	for (int32 Index = 0; Index < GlitchPieces.Num(); ++Index)
	{
		// The first images stand where a car left; the last ones jump about the car itself.
		const int32 PlaceIndex = Index / GlitchImagesPerPlace;
		const bool bOnCar = Index >= GlitchMaxPlaces * GlitchImagesPerPlace;
		const bool bHasPlace = bOnCar || GlitchPlaces.IsValidIndex(PlaceIndex);
		const bool bShown = bRunning && bHasPlace && FMath::RandBool();
		ShowPiece(GlitchPieces[Index], bShown);
		if (bShown && GlitchPieces[Index])
		{
			// A place the car left is the car's own; its mesh sits in it as it does on the car.
			const FTransform Place = bOnCar ? CarMesh->GetComponentTransform()
				: CastChecked<ARaceVehicle>(GetOwner())->GetVisualBase() * GlitchPlaces[PlaceIndex];
			const FVector Jump = Place.GetRotation().GetRightVector() * FMath::FRandRange(-GlitchJitter, GlitchJitter)
				+ Place.GetRotation().GetForwardVector() * FMath::FRandRange(-GlitchJitter, GlitchJitter);
			GlitchPieces[Index]->SetWorldLocationAndRotation(Place.GetLocation() + Jump, Place.GetRotation());
			GlitchPieces[Index]->SetWorldScale3D(CarMesh->GetComponentScale());
		}
	}
	GlitchAge = bRunning ? GlitchAge + DeltaTime : -1.f;
}

void UAbilityLookComponent::UpdateClones(const FAbilityLookState& Look)
{
	const UStaticMeshComponent* CarMesh = CastChecked<ARaceVehicle>(GetOwner())->GetVisualMesh();
	while (ClonePieces.Num() < Look.Clones.Num())
	{
		ClonePieces.Add(MakePiece(CarMesh->GetStaticMesh()));
	}
	for (int32 Index = 0; Index < ClonePieces.Num(); ++Index)
	{
		UStaticMeshComponent* Piece = ClonePieces[Index];
		if (!Piece)
		{
			continue;
		}
		const bool bShown = Look.Clones.IsValidIndex(Index);
		if (Piece->IsVisible() != bShown)
		{
			Piece->SetVisibility(bShown);
		}
		if (bShown)
		{
			const FTransform Place = CastChecked<ARaceVehicle>(GetOwner())->GetVisualBase() * Look.Clones[Index];
			Piece->SetWorldLocationAndRotation(Place.GetLocation(), Place.GetRotation());
			Piece->SetWorldScale3D(CarMesh->GetComponentScale() * CloneScale);
		}
	}
}

void UAbilityLookComponent::UpdatePulse(float DeltaTime)
{
	const bool bRunning = PulseAge >= 0.f && PulseAge <= RingTravelTime + RingDelay * (RingCount - 1);
	if (bRunning && RingPieces.Num() == 0)
	{
		for (int32 Index = 0; Index < RingCount * RingBlocks; ++Index)
		{
			RingPieces.Add(MakePiece(CubeMesh));
		}
	}
	const FVector Centre = GetOwner()->GetActorLocation();
	for (int32 Index = 0; Index < RingPieces.Num(); ++Index)
	{
		UStaticMeshComponent* Piece = RingPieces[Index];
		if (!Piece)
		{
			continue;
		}
		// Each ring runs out from the car to the pulse's range and is gone when it gets there.
		const float RingAge = PulseAge - RingDelay * (Index / RingBlocks);
		const bool bShown = bRunning && RingAge > 0.f && RingAge <= RingTravelTime;
		if (Piece->IsVisible() != bShown)
		{
			Piece->SetVisibility(bShown);
		}
		if (bShown)
		{
			const double Radius = PulseRange * RingAge / RingTravelTime;
			const double Angle = UE_TWO_PI * (Index % RingBlocks) / RingBlocks;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
			Piece->SetWorldLocationAndRotation(Centre + Out * Radius, Out.Rotation());
			Piece->SetWorldScale3D(FVector(RingThickness, UE_TWO_PI * Radius / RingBlocks * RingCover, RingHeight) / CubeEdge);
		}
	}
	if (bRunning)
	{
		PulseAge += DeltaTime;
	}
	else
	{
		PulseAge = -1.f;
	}
}
