#include "Race/TrackRecovery.h"

#include "Race/TrackSplineTable.h"

namespace
{
	/** Lanes tried for the new spot, as shares of the half width, the middle first. */
	constexpr float RespawnLaneShares[] = { 0.f, -0.4f, 0.4f, -0.7f, 0.7f };
	/** Up below this (world Z component of the car's up axis) counts as upside down. */
	constexpr float UpsideDownUpZ = 0.3f;
}

TOptional<FVehicleRespawn> FTrackRecovery::Step(const FTrackSplineTable& Track, const FTrackRecoveryParams& Params, const FVector& Location,
	const FQuat& Rotation, float TrackDistance, float LateralOffset, float HalfWidth, TFunctionRef<bool(float, float)> IsSpotTaken,
	float DeltaTime, bool bRequested)
{
	if (!Track.IsValid() || TrackDistance < 0.f)
	{
		return {};
	}
	if (AnchorDistance < 0.f)
	{
		AnchorDistance = TrackDistance;
	}

	// Progress: the car has got this far past the last anchor along the track.
	if (Track.WrappedDelta(AnchorDistance, TrackDistance) >= Params.ProgressDistance)
	{
		AnchorDistance = TrackDistance;
		SinceProgress = 0.f;
	}
	else
	{
		SinceProgress += DeltaTime;
	}

	const FTrackFrame Here = Track.GetFrameAtDistance(TrackDistance);
	// Slow ground beside the road is part of the track: off it only past the wall on the car's side.
	const float EdgeHalfWidth = FMath::Max(HalfWidth, Track.GetEdgeHalfWidth(TrackDistance, LateralOffset));
	const bool bOffTrack = FMath::Abs(LateralOffset) > EdgeHalfWidth + Params.OffTrackMargin || Location.Z < Here.Location.Z - Params.FallDepth;
	OffTrackSeconds = bOffTrack ? OffTrackSeconds + DeltaTime : 0.f;
	const bool bUpsideDown = Rotation.GetUpVector().Z < UpsideDownUpZ;
	UpsideDownSeconds = bUpsideDown ? UpsideDownSeconds + DeltaTime : 0.f;

	EReason Reason = EReason::None;
	if (bRequested)
	{
		Reason = EReason::Requested;
	}
	else if (OffTrackSeconds >= Params.OffTrackTime)
	{
		Reason = EReason::OffTrack;
	}
	else if (UpsideDownSeconds >= Params.OffTrackTime)
	{
		Reason = EReason::UpsideDown;
	}
	else if (SinceProgress >= Params.NoProgressTime)
	{
		Reason = EReason::NoProgress;
	}
	if (Reason == EReason::None)
	{
		return {};
	}

	// A spot behind the last progress, in the first lane without another car near it. None free: wait.
	const float SpotDistance = Track.WrapDistance(AnchorDistance - Params.BackDistance);
	for (const float Share : RespawnLaneShares)
	{
		const float Lateral = Share * HalfWidth;
		if (IsSpotTaken(SpotDistance, Lateral))
		{
			continue;
		}

		const FTrackFrame Frame = Track.GetFrameAtDistance(SpotDistance);
		FVehicleRespawn Respawn;
		Respawn.Location = Frame.Location + Frame.Right * Lateral + FVector::UpVector * Params.Height;
		Respawn.Rotation = FRotationMatrix::MakeFromXZ(Frame.Direction, FVector::UpVector).ToQuat();
		Respawn.Velocity = Frame.Direction * Params.Speed;

		LastReason = Reason;
		LastRespawnDistance = SpotDistance;
		++RespawnCount;
		AnchorDistance = SpotDistance;
		SinceProgress = 0.f;
		OffTrackSeconds = 0.f;
		UpsideDownSeconds = 0.f;
		return Respawn;
	}
	return {};
}
