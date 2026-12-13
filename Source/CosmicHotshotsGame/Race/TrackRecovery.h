// Recovery of a stuck car: puts it back on the track when it can no longer go on. The same rule for
// computer drivers (ARaceAIController) and human drivers (UHoverMovementComponent), who may also ask for it.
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

/** Tunables (computer drivers: UAIDifficultyData "Recovery"; human drivers: URaceTuningData "Player recovery"). */
struct FTrackRecoveryParams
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
	// A fall (off an open edge, off a platform, into a chasm): put back quickly, with no wait for a free lane.
	/** This far (cm) below the track for this long (s) is a fall. Depth 0 = no fall rule. */
	float QuickFallDepth = 0.f;
	float QuickFallTime = 0.3f;
	/** A car that fell sideways comes back level with where it left the road, this far (cm) in from that edge. */
	float FallEdgeInset = 300.f;
	/** A car below the road up to this far (cm) past a chasm's end fell into that chasm. */
	float FallGapReach = 10000.f;

	/** No other car within this distance along the track (cm) and sideways (cm) of the spot. */
	float ClearAlong = 1500.f;
	float ClearSide = 350.f;
};

struct FTrackRecovery
{
	enum class EReason : uint8 { None, NoProgress, OffTrack, UpsideDown, Requested, FallSide, FallChasm };

	/** Names of the reasons for the log, in the enum's order. */
	static const TCHAR* GetReasonName(EReason Reason);

	/**
	 * One physics step. TrackDistance / LateralOffset = where the car is on the track this step.
	 * IsSpotTaken(distance along the track, sideways offset) says whether another car is too near that spot.
	 * bRequested = the driver asks to be put back now. Returns where to put the car when it is stuck (or
	 * asked) and a free spot exists (else waits for one). Line = the line of the track the car is on (0 = the
	 * main one); it comes back on the line it was on.
	 */
	TOptional<FVehicleRespawn> Step(const FTrackSplineTable& Track, const FTrackRecoveryParams& Params, const FVector& Location,
		const FQuat& Rotation, float TrackDistance, float LateralOffset, float HalfWidth, TFunctionRef<bool(float, float)> IsSpotTaken,
		float DeltaTime, bool bRequested = false, int32 Line = 0);

	/** Seconds the car has been off the track or upside down (the longer of the two); 0 when it is neither. */
	float GetOffTrackSeconds() const { return FMath::Max(OffTrackSeconds, UpsideDownSeconds); }

	/** Why the last respawn happened and where (along the track) the car came back. */
	EReason LastReason = EReason::None;
	float LastRespawnDistance = 0.f;
	int32 RespawnCount = 0;

private:
	/** Last place with progress (cm along the track); negative = not placed yet. */
	float AnchorDistance = -1.f;
	int32 AnchorLine = 0;
	float SinceProgress = 0.f;
	float OffTrackSeconds = 0.f;
	float UpsideDownSeconds = 0.f;
	/** Seconds below the track, and the last place where the car was over the road (negative = none yet). */
	float FallSeconds = 0.f;
	float LastRoadDistance = -1.f;
	float LastRoadLateral = 0.f;
	int32 LastRoadLine = 0;

	/** Where a fallen car comes back: before the chasm with a run-up, or level with where it left the road. */
	TOptional<FVehicleRespawn> StepFall(const FTrackSplineTable& Track, const FTrackRecoveryParams& Params, const FVector& Location,
		float TrackDistance, float LateralOffset, int32 Line, TFunctionRef<bool(float, float)> IsSpotTaken, float DeltaTime);
};
