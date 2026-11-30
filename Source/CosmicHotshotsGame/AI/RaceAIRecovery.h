// Recovery of a stuck computer driver: puts the car back on the track when it can no longer go on.
//
// Stuck = no progress along the track for a while (backing off from a wall did not free it), or off the
// track (fallen below it, far past its edge) or upside down for a moment. The car comes back on the track
// a little BEHIND the last place where it was still making progress (never further on, so it gains nothing),
// in a lane without another car, aligned with the track and rolling slowly. Plain data, stepped in the
// car's fixed physics step, so the result is the same at every frame rate.

#pragma once

#include "CoreMinimal.h"
#include "Vehicle/VehicleStepInput.h"

class FTrackSplineTable;
struct FRaceAIOtherCar;

/** Tunables (from UAIDifficultyData "Recovery"). */
struct FRaceAIRecoveryParams
{
	/** Progress along the track (cm) that counts as still going on, and the time (s) without it that means stuck. */
	float ProgressDistance = 1000.f;
	float NoProgressTime = 6.f;
	/** Seconds off the track or upside down before the car is put back. */
	float OffTrackTime = 2.f;
	/** Past the track edge (cm beyond the half width) or below the track (cm) counts as off it. */
	float OffTrackMargin = 600.f;
	float FallDepth = 1000.f;
	/** Comes back this far (cm) behind the last place with progress, this high (cm) above the track, at this speed (cm/s). */
	float BackDistance = 500.f;
	float Height = 150.f;
	float Speed = 1100.f;
	/** No other car within this distance along the track (cm) and sideways (cm) of the spot. */
	float ClearAlong = 1500.f;
	float ClearSide = 350.f;
};

struct FRaceAIRecovery
{
	enum class EReason : uint8 { None, NoProgress, OffTrack, UpsideDown };

	/**
	 * One physics step. TrackDistance / LateralOffset = where the car is on the track this step.
	 * Returns where to put the car when it is stuck and a free spot exists (else waits for one).
	 */
	TOptional<FVehicleRespawn> Step(const FTrackSplineTable& Track, const FRaceAIRecoveryParams& Params, const FVector& Location,
		const FQuat& Rotation, float TrackDistance, float LateralOffset, float HalfWidth, const TArray<FRaceAIOtherCar>& Others, float DeltaTime);

	/** Why the last respawn happened and where (along the track) the car came back. */
	EReason LastReason = EReason::None;
	float LastRespawnDistance = 0.f;
	int32 RespawnCount = 0;

private:
	/** Last place with progress (cm along the track); negative = not placed yet. */
	float AnchorDistance = -1.f;
	float SinceProgress = 0.f;
	float OffTrackSeconds = 0.f;
	float UpsideDownSeconds = 0.f;
};
