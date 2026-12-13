#include "Race/TrackRecovery.h"

#include "Race/TrackSplineTable.h"

namespace
{
	/** Lanes tried for the new spot, as shares of the half width, the middle first. */
	constexpr float RespawnLaneShares[] = { 0.f, -0.4f, 0.4f, -0.7f, 0.7f };
	/** Up below this (world Z component of the car's up axis) counts as upside down. */
	constexpr float UpsideDownUpZ = 0.3f;
}

const TCHAR* FTrackRecovery::GetReasonName(EReason Reason)
{
	static const TCHAR* Names[] = { TEXT("none"), TEXT("noProgress"), TEXT("offTrack"), TEXT("upsideDown"), TEXT("button"), TEXT("fallSide"), TEXT("fallChasm") };
	return Names[static_cast<int32>(Reason)];
}

TOptional<FVehicleRespawn> FTrackRecovery::StepFall(const FTrackSplineTable& Track, const FTrackRecoveryParams& Params, const FVector& Location,
	float TrackDistance, float LateralOffset, int32 Line, TFunctionRef<bool(float, float)> IsSpotTaken, float DeltaTime)
{
	if (Params.QuickFallDepth <= 0.f)
	{
		return {};
	}
	// Chasms are on the main line only.
	const bool bOnBranch = Track.IsOnBranch(TrackDistance, Line);
	const FTrackFrame Here = Track.GetFrameAtDistance(TrackDistance, Line);
	const bool bBelow = Location.Z < Here.Location.Z - Params.QuickFallDepth;
	const bool bWithinEdges = FMath::Abs(LateralOffset) <= Track.GetEdgeHalfWidth(TrackDistance, LateralOffset, Line);
	if (!bBelow)
	{
		FallSeconds = 0.f;
		// Over the road (not over a chasm, not past an edge): remember the place for a sideways fall.
		if (bWithinEdges && Location.Z >= Here.Location.Z && (bOnBranch || !Track.FindGap(TrackDistance, 0.f, 0.f)))
		{
			LastRoadDistance = TrackDistance;
			LastRoadLateral = LateralOffset;
			LastRoadLine = Line;
		}
		return {};
	}
	FallSeconds += DeltaTime;
	if (FallSeconds < Params.QuickFallTime)
	{
		return {};
	}

	// Below the road between its edges = fell into a chasm. Past an edge = fell sideways: level with where
	// it left the road, unless that place is a chasm's run-up (then it needs the whole run-up).
	EReason Reason = EReason::FallSide;
	float SpotDistance = LastRoadDistance >= 0.f ? LastRoadDistance : TrackDistance;
	int32 SpotLine = LastRoadDistance >= 0.f ? LastRoadLine : Line;
	const FTrackGap* Gap = bWithinEdges && !bOnBranch ? Track.FindGap(TrackDistance, 0.f, Params.FallGapReach) : nullptr;
	if (!Gap && !Track.IsOnBranch(SpotDistance, SpotLine))
	{
		Gap = Track.FindGap(SpotDistance, 0.f, 0.f, true);
	}
	float Preferred = 0.f;
	if (Gap)
	{
		Reason = EReason::FallChasm;
		SpotDistance = Track.WrapDistance(Gap->Start - Gap->RunUp);
		SpotLine = 0;
	}
	else
	{
		const float Side = LateralOffset >= 0.f ? 1.f : -1.f;
		Preferred = Side * FMath::Max(Track.GetHalfWidthAt(SpotDistance, SpotLine) - Params.FallEdgeInset, 0.f);
	}

	// The preferred lane, else another free one; with none free the preferred one anyway (the car is a
	// ghost after a put-back, and a falling car cannot wait).
	const float SpotHalfWidth = Track.GetHalfWidthAt(SpotDistance, SpotLine);
	float Lateral = Preferred;
	if (IsSpotTaken(SpotDistance, Lateral))
	{
		for (const float Share : RespawnLaneShares)
		{
			if (!IsSpotTaken(SpotDistance, Share * SpotHalfWidth))
			{
				Lateral = Share * SpotHalfWidth;
				break;
			}
		}
	}

	const FTrackFrame Frame = Track.GetFrameAtDistance(SpotDistance, SpotLine);
	FVehicleRespawn Respawn;
	Respawn.Location = Frame.Location + Frame.Right * Lateral + FVector::UpVector * Params.Height;
	Respawn.Rotation = FRotationMatrix::MakeFromXZ(Frame.Direction, FVector::UpVector).ToQuat();
	Respawn.Velocity = Frame.Direction * Params.Speed;

	LastReason = Reason;
	LastRespawnDistance = SpotDistance;
	++RespawnCount;
	AnchorDistance = SpotDistance;
	AnchorLine = SpotLine;
	LastRoadLine = SpotLine;
	SinceProgress = 0.f;
	OffTrackSeconds = 0.f;
	UpsideDownSeconds = 0.f;
	FallSeconds = 0.f;
	LastRoadDistance = SpotDistance;
	LastRoadLateral = Lateral;
	return Respawn;
}

TOptional<FVehicleRespawn> FTrackRecovery::Step(const FTrackSplineTable& Track, const FTrackRecoveryParams& Params, const FVector& Location,
	const FQuat& Rotation, float TrackDistance, float LateralOffset, float HalfWidth, TFunctionRef<bool(float, float)> IsSpotTaken,
	float DeltaTime, bool bRequested, int32 Line)
{
	if (!Track.IsValid() || TrackDistance < 0.f)
	{
		return {};
	}
	if (AnchorDistance < 0.f)
	{
		AnchorDistance = TrackDistance;
		AnchorLine = Line;
	}

	// Progress: the car has got this far past the last anchor along the track.
	if (Track.WrappedDelta(AnchorDistance, TrackDistance) >= Params.ProgressDistance)
	{
		AnchorDistance = TrackDistance;
		AnchorLine = Line;
		SinceProgress = 0.f;
	}
	else
	{
		SinceProgress += DeltaTime;
	}

	// A fall is put right at once, before the slower off-track rule.
	if (TOptional<FVehicleRespawn> Fall = StepFall(Track, Params, Location, TrackDistance, LateralOffset, Line, IsSpotTaken, DeltaTime))
	{
		return Fall;
	}

	const FTrackFrame Here = Track.GetFrameAtDistance(TrackDistance, Line);
	// Slow ground beside the road is part of the track: off it only past the wall on the car's side.
	const float EdgeHalfWidth = FMath::Max(HalfWidth, Track.GetEdgeHalfWidth(TrackDistance, LateralOffset, Line));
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
	// The lanes of the road where the car comes back (HalfWidth is the road where the car is now).
	const float SpotHalfWidth = Track.HasRoadShape() || Track.HasBranches() ? Track.GetHalfWidthAt(SpotDistance, AnchorLine) : HalfWidth;
	for (const float Share : RespawnLaneShares)
	{
		const float Lateral = Share * SpotHalfWidth;
		if (IsSpotTaken(SpotDistance, Lateral))
		{
			continue;
		}

		const FTrackFrame Frame = Track.GetFrameAtDistance(SpotDistance, AnchorLine);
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
