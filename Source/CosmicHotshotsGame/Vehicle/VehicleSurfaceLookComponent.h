// Vehicle surface look component: the PLACEHOLDER look of slow ground under the car, on the game thread.
//
// It only shows what the car's physics step reports (FHoverSimState: SurfaceName, SurfaceSinkLevel)
// and holds no gameplay:
//  - blocks in the colour of the ground thrown up behind the car (grass a little, mud and water more);
//  - flat dark marks left on the ground where the surface asks for them (tracks in the snow).
// How much and how high comes from the surface's definition (UTrackSurfaceDefinition "Look").
// On a track without slow ground it does not tick. Real effects (Niagara: splashes, waves, grass
// blown flat) replace this later; nothing else reads it.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VehicleSurfaceLookComponent.generated.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;
class UTrackSurfaceDefinition;

UCLASS(ClassGroup = (Vehicle))
class COSMICHOTSHOTSGAME_API UVehicleSurfaceLookComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UVehicleSurfaceLookComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** One block in the air, or one mark on the ground. */
	struct FPiece
	{
		FVector Location = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Age = 0.f;
		float Lifetime = 0.f;
		bool bActive = false;
	};

	/** A mesh of its own in the world (not moved with the car), hidden. */
	UStaticMeshComponent* MakePiece();

	/** The surface's material: the placeholder material in the surface's colour (darker for marks). Made on first use. */
	UMaterialInstanceDynamic* GetMaterial(const UTrackSurfaceDefinition& Surface, bool bMark);

	void ThrowBlock(const UTrackSurfaceDefinition& Surface, const FTransform& Car, const FVector& CarVelocity);
	void LeaveMark(const UTrackSurfaceDefinition& Surface, const FTransform& Car);
	void UpdatePieces(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CubeMesh;

	/** The track's surfaces by asset name (what the physics step reports). */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<const UTrackSurfaceDefinition>> Surfaces;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> BlockMaterials;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> MarkMaterials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> BlockMeshes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> MarkMeshes;

	TArray<FPiece> Blocks;
	TArray<FPiece> Marks;
	int32 NextBlock = 0;
	int32 NextMark = 0;

	/** Blocks owed (a fraction builds up between frames) and the distance driven since the last mark (cm). */
	float BlocksOwed = 0.f;
	float SinceMark = 0.f;
};
