// Track spline table: an immutable, evenly sampled copy of the track centre line.
//
// The race tracker and test helpers run inside the fixed physics step, where calling
// a live USplineComponent is not safe. This table is built once on the game thread
// (ATrackSplineActor) and then only read, from any thread. Distances are measured
// along the line from the start/finish line (distance 0) in cm and wrap at LapLength.

#pragma once

#include "CoreMinimal.h"

/** Where a world location sits relative to the track line. */
struct FTrackProjection
{
	/** Distance along the line from the start/finish line, 0..LapLength. */
	float Distance = 0.f;
	/** Sideways offset from the line in cm, positive = to the right of the driving direction. */
	float LateralOffset = 0.f;
	/** 3D distance from the location to the closest point of the line. */
	float DistanceToLine = 0.f;
	/**
	 * What the nearest piece of the line is chosen by: DistanceToLine, except on a track that crosses over
	 * itself, where a difference in height counts several times (a car under a bridge belongs to the road
	 * it is on, not to the bridge's line that may be nearer).
	 */
	float SelectionDistance = 0.f;
	/** Driving direction of the track at that point (unit vector). */
	FVector Direction = FVector::ForwardVector;
	bool bValid = false;
};

/** What a slow surface does to a car on it: a plain copy of UTrackSurfaceDefinition for the physics step. */
struct FTrackSurfaceParams
{
	FName Name;
	float MaxSpeedMultiplier = 1.f;
	float AccelerationMultiplier = 1.f;
	/** How far the car sinks towards the ground (cm). */
	float SinkDepth = 0.f;
	/** Share of the slowing a running boost takes away (1 = all of it). */
	float BoostCancelShare = 1.f;
};

/** The strip of slow ground beside the road at one table point, on one side. */
struct FTrackStripPoint
{
	/** Width of the strip in cm, from the road edge outwards. 0 = the wall stands at the road edge. */
	float Width = 0.f;
	/** Index into the table's surfaces; INDEX_NONE = no strip here. */
	int32 Surface = INDEX_NONE;
};

/** A chasm: a stretch where the track has no road at all. A car that falls into it is put back RunUp before it. */
struct FTrackGap
{
	/** Where the hole begins and ends (cm along the track line). End before Start = across the start line. */
	float Start = 0.f;
	float End = 0.f;
	/** How far before the hole (cm) a fallen car is put back, so it can take a run-up. */
	float RunUp = 0.f;
};

/** A patch of slow ground ON the road (a puddle, a water crossing): a stretch along the track, between two offsets. */
struct FTrackPatch
{
	/** Along the track line (cm). End before Start = across the start line. */
	float Start = 0.f;
	float End = 0.f;
	/** Sideways from the track line (cm, right = positive): from Min to Max. */
	float LateralMin = 0.f;
	float LateralMax = 0.f;
	FTrackSurfaceParams Surface;
};

/** Something solid standing on the road (a huge rock): a round spot the cars drive around. */
struct FTrackObstacle
{
	float Distance = 0.f;
	float Lateral = 0.f;
	float Radius = 0.f;
};

/** Track line point at a distance. */
struct FTrackFrame
{
	FVector Location = FVector::ZeroVector;
	/** Driving direction (unit vector). */
	FVector Direction = FVector::ForwardVector;
	/** Horizontal unit vector to the right of the driving direction. */
	FVector Right = FVector::RightVector;
};

class COSMICHOTSHOTSGAME_API FTrackSplineTable
{
public:
	/**
	 * Builds the table from points of a closed loop, in driving order, the first point on the
	 * start/finish line. The last point must NOT repeat the first one.
	 */
	void Build(TArray<FVector> InPoints);

	bool IsValid() const { return Points.Num() >= MinPoints && LapLength > 0.f; }
	float GetLapLength() const { return LapLength; }

	/** Distance wrapped into 0..LapLength. */
	float WrapDistance(float Distance) const;

	/** Difference To - From wrapped into -LapLength/2..+LapLength/2 (shortest way around the loop). */
	float WrappedDelta(float From, float To) const;

	FTrackFrame GetFrameAtDistance(float Distance) const;

	/**
	 * How sharply the track turns at a distance, in radians per cm, smoothed over a short stretch.
	 * Positive = right-hand turn, negative = left-hand turn, 0 = straight. Corner radius = 1 / |curvature|.
	 */
	float GetCurvatureAtDistance(float Distance) const;

	/**
	 * Half of the road's width in cm (centre line to the road edge) where the track says nothing else: the
	 * width of the whole track when it has no width data. Ask GetHalfWidthAt for a place on the track.
	 */
	float GetHalfWidth() const { return HalfWidth; }
	void SetHalfWidth(float InHalfWidth) { HalfWidth = InHalfWidth; }

	// Road shape along the track: the road can be narrower or wider in places (a bridge, an open area), and
	// an edge can be OPEN (no wall: a cliff, a platform) on either side. A track without this data has
	// the one half width everywhere and a wall on both sides.

	/** One half width per table point, and per side whether the edge is open there. Empty arrays = none of it. */
	void SetRoadShape(TArray<float> InHalfWidths, TArray<bool> InOpenLeft, TArray<bool> InOpenRight);

	/** True when the track crosses over itself (a bridge over another part of the road). */
	bool HasCrossing() const { return bHasCrossing; }

	bool HasRoadShape() const { return RoadHalfWidths.Num() > 0; }

	/** Half of the road's width (cm) at a distance. */
	float GetHalfWidthAt(float Distance) const;

	/** The smallest half width (cm) from a distance on over Length cm (a driver looking ahead for a narrowing). */
	float GetNarrowestHalfWidth(float Distance, float Length) const;

	/** True where the edge on that side has no wall (the car can drive off it). */
	bool IsEdgeOpen(float Distance, bool bRightSide) const;
	/** True when the edge on that side has no wall anywhere from Distance to Length (cm) further on. */
	bool IsEdgeOpenWithin(float Distance, float Length, bool bRightSide) const;

	/** The chasms of the track. */
	void SetGaps(TArray<FTrackGap> InGaps) { Gaps = MoveTemp(InGaps); }
	const TArray<FTrackGap>& GetGaps() const { return Gaps; }

	/**
	 * The chasm a distance belongs to: from Before cm ahead of its start (bRunUp: from its run-up on) to
	 * After cm past its end. nullptr = none.
	 */
	const FTrackGap* FindGap(float Distance, float Before, float After, bool bRunUp = false) const;

	// Slow ground beside the road. The half width above is the ROAD (the fast ground); where a track has
	// a strip, the wall stands at the strip's outer edge instead of the road's. A track without strips
	// answers all of these as if the wall stood at the road edge.

	/** One entry per table point (as given to Build) and side. Surfaces are what the entries' indices point at. */
	void SetStrips(TArray<FTrackSurfaceParams> InSurfaces, TArray<FTrackStripPoint> InLeft, TArray<FTrackStripPoint> InRight);

	bool HasStrips() const { return Surfaces.Num() > 0; }

	/** Slow ground on the road itself. */
	void SetPatches(TArray<FTrackPatch> InPatches) { Patches = MoveTemp(InPatches); }
	/** True when the track has slow ground anywhere, beside the road or on it. */
	bool HasSlowGround() const { return HasStrips() || Patches.Num() > 0; }
	const TArray<FTrackPatch>& GetPatches() const { return Patches; }

	/** Solid things standing on the road. */
	void SetObstacles(TArray<FTrackObstacle> InObstacles) { Obstacles = MoveTemp(InObstacles); }
	const TArray<FTrackObstacle>& GetObstacles() const { return Obstacles; }

	/** Width of the strip (cm) at a distance, on the right (true) or the left of the driving direction. */
	float GetStripWidth(float Distance, bool bRightSide) const;

	/** Centre line to the wall (cm) on the side LateralOffset points to: the road half width plus the strip there. */
	float GetEdgeHalfWidth(float Distance, float LateralOffset) const;

	/** The slow surface under a spot of the track, or null on the road (and on a track without strips). */
	const FTrackSurfaceParams* GetSurfaceAt(float Distance, float LateralOffset) const;

	/** Searches the whole loop. */
	FTrackProjection Project(const FVector& Location) const;

	/**
	 * Searches only HintDistance +- Window. Close parts of the track (S-kink next to the chicane)
	 * can never be mistaken for each other this way. When the result lies farther than
	 * ReacquireDistance from the line (teleport, lost track), the whole loop is searched instead.
	 */
	FTrackProjection ProjectNear(const FVector& Location, float HintDistance, float Window, float ReacquireDistance) const;

private:
	static constexpr int32 MinPoints = 3;

	/** Closest point on segment Index (Points[Index] -> Points[Index + 1], wrapping). */
	FTrackProjection ProjectOnSegment(int32 Index, const FVector& Location) const;
	int32 SegmentAtDistance(float Distance) const;

	TArray<FVector> Points;
	/** Distance of each point from the start; one extra entry = LapLength (closing segment). */
	TArray<float> Distances;
	/** Unit direction of each segment. */
	TArray<FVector> Directions;
	/** Signed curvature at each point (radians per cm, positive = right turn). */
	TArray<float> Curvatures;
	/** The track crosses over itself somewhere (found in Build). */
	bool bHasCrossing = false;
	float LapLength = 0.f;
	float HalfWidth = 1500.f;

	TArray<FTrackSurfaceParams> Surfaces;
	/** [0] = left of the driving direction, [1] = right. Empty, or one entry per point. */
	TArray<FTrackStripPoint> Strips[2];

	/** Empty, or the road's half width at each point. */
	TArray<float> RoadHalfWidths;
	/** [0] = left, [1] = right. Empty, or per point whether the edge is open. */
	TArray<bool> OpenEdges[2];
	TArray<FTrackGap> Gaps;
	TArray<FTrackPatch> Patches;
	TArray<FTrackObstacle> Obstacles;
};
