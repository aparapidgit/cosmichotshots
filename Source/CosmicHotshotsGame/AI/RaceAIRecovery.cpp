#include "AI/RaceAIRecovery.h"

#include "AI/RaceAIDriverSim.h"
#include "Race/TrackSplineTable.h"

namespace
{
	/** Lanes tried for the new spot, as shares of the half width, the middle first. */
	constexpr float RespawnLaneShares[] = { 0.f, -0.4f, 0.4f, -0.7f, 0.7f };
	/** Up below this (world Z component of the car's up axis) counts as upside down. */
	constexpr float UpsideDownUpZ = 0.3f;
}

TOptional<FVehicleRespawn> FRaceAIRecovery::Step(const FTrackSplineTable& Track, const FRaceAIRecoveryParams& Params, const FVector& Location,
	const FQuat& Rotation, float TrackDistance, float LateralOffset, float HalfWidth, const TArray<FRaceAIOtherCar>& Others, float DeltaTime)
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
	const bool bOffTrack = FMath::Abs(LateralOffset) > HalfWidth + Params.OffTrackMargin || Location.Z < Here.Location.Z - Params.FallDepth;
	OffTrackSeconds = bOffTrack ? OffTrackSeconds + DeltaTime : 0.f;
	const bool bUpsideDown = Rotation.GetUpVector().Z < UpsideDownUpZ;
	UpsideDownSeconds = bUpsideDown ? UpsideDownSeconds + DeltaTime : 0.f;

	EReason Reason = EReason::None;
	if (OffTrackSeconds >= Params.OffTrackTime)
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
		bool bFree = true;
		for (const FRaceAIOtherCar& Other : Others)
		{
			if (FMath::Abs(Track.WrappedDelta(SpotDistance, Other.TrackDistance)) < Params.ClearAlong
				&& FMath::Abs(Other.LateralOffset - Lateral) < Params.ClearSide)
			{
				bFree = false;
				break;
			}
		}
		if (!bFree)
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
