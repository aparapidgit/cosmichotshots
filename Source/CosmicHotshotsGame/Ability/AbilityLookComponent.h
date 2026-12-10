// Ability look component: the PLACEHOLDER looks of active abilities, on the game thread.
//
// It only shows what the vehicle's ability component reports after its physics step
// (UVehicleAbilityComponent::GetLookState) and holds no gameplay:
//  - Freya's ghost clones: copies of her car's mesh at the places the clones have on the track;
//  - Glick's shock pulse: three rings of small blocks that run out from him to the pulse's range;
//  - Killjoke's lightning: a flickering bolt from the sky on every car he struck;
//  - Sulgwen's thread: a line of blocks along the track from her to the leader she pulls;
//  - Rokka's ram boost: a blinking shell around her car;
//  - Spark's teleport and Wilqis's swap: flickering afterimages where a car left and around the car.
// Every piece has the colour of the car that used the ability.
// Real effects (Niagara) replace this later; nothing else reads it.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AbilityLookComponent.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

UCLASS(ClassGroup = (Vehicle))
class COSMICHOTSHOTSGAME_API UAbilityLookComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAbilityLookComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** A mesh of its own in the world (not moved with the car), hidden, with the car's material. */
	UStaticMeshComponent* MakePiece(UStaticMesh* Mesh);

	void UpdateClones(const struct FAbilityLookState& Look);
	void UpdatePulse(float DeltaTime);
	void UpdateBolts(float DeltaTime);
	void UpdateThread(float DeltaTime);
	void UpdateGlow(bool bGlow);
	void UpdateGlitch(float DeltaTime);

	/** Makes Pieces at least Count long (pieces of Mesh). */
	void EnsurePieces(TArray<TObjectPtr<UStaticMeshComponent>>& Pieces, int32 Count, UStaticMesh* Mesh);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ClonePieces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> RingPieces;

	/** Pulses already shown, seconds the running pulse has run (negative = none) and its range (cm). */
	int32 SeenPulses = 0;
	float PulseAge = -1.f;
	float PulseRange = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> BoltPieces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ThreadPieces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> GlitchPieces;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> GlowPiece;

	/** Strikes, threads and jumps already shown; seconds each running look has run (negative = none). */
	int32 SeenStrikes = 0;
	int32 SeenThreads = 0;
	int32 SeenGlitches = 0;
	float BoltAge = -1.f;
	float ThreadAge = -1.f;
	float GlitchAge = -1.f;
	/** Racers the running bolts strike (one bit each), the racer the running thread ties to, the places cars left. */
	uint32 BoltMask = 0;
	int32 ThreadRacer = INDEX_NONE;
	TArray<FTransform, TInlineAllocator<2>> GlitchPlaces;

	TSharedPtr<const class FTrackSplineTable> Track;
};
