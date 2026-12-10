// Track surface definition: one kind of SLOW ground beside the road (grass, snow, mud, water).
//
// A hovercar rides on the air it pushes down. Firm ground holds that air; loose or liquid ground
// soaks it up, so the car sinks a little and is slowed. The road itself is the fast ground and
// needs no definition. A track's strips of slow ground (FTrackStripSpan on ATrackSplineActor) point
// at one of these; the car reads a plain copy (FTrackSurfaceParams) in its physics step.
// All values are placeholders to be tuned by playtesting. Assets: /Game/Data/Surfaces/DA_Surface_<Name>,
// written by Scripts/create_surface_assets.py.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TrackSurfaceDefinition.generated.h"

UCLASS(BlueprintType)
class COSMICHOTSHOTSGAME_API UTrackSurfaceDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Surface")
	FText DisplayName;

	/** Placeholder colour of the ground and of what the car throws up from it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Surface")
	FLinearColor Colour = FLinearColor::Green;

	/** Top speed of a car on this ground, as a share of its own (0.75 = three quarters). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driving", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MaxSpeedMultiplier = 0.75f;

	/** Acceleration of a car on this ground, as a share of its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driving", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float AccelerationMultiplier = 0.85f;

	/** How far the car sinks towards the ground (cm below its normal ride height). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driving", meta = (ClampMin = "0.0"))
	float SinkDepth = 10.f;

	/** Share of the slowing a running boost takes away: 1 = a boosting car is not slowed at all, 0 = the boost does not help. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driving", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BoostCancelShare = 1.f;

	// Placeholder look: blocks in the surface's colour thrown up behind the car.

	/** Blocks thrown up per second at the car's top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look", meta = (ClampMin = "0.0"))
	float SprayRate = 20.f;

	/** Speed the blocks leave at: upwards and to the sides (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look", meta = (ClampMin = "0.0"))
	float SprayUpSpeed = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look", meta = (ClampMin = "0.0"))
	float SpraySideSpeed = 200.f;

	/** Edge length of one block (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look", meta = (ClampMin = "1.0"))
	float SpraySize = 20.f;

	/** The car leaves flat marks on the ground that stay for TrackMarkLifetime seconds (snow). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look")
	bool bLeavesTracks = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look", meta = (ClampMin = "0.1", EditCondition = "bLeavesTracks"))
	float TrackMarkLifetime = 4.f;
};
