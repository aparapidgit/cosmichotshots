// Track spline: the centre line of a race track, placed once per track map.
//
// Spline point 0 lies on the start/finish line and the points follow the driving
// direction around a closed loop. All race progress (ranking, gaps, laps) is measured
// along this line, never in straight lines. The physics step reads the line through
// an immutable FTrackSplineTable, built here on the game thread on first use.
// On the test track this actor is placed by Scripts/place_track_spline.py.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrackSplineActor.generated.h"

class FTrackSplineTable;
class USplineComponent;
class UTrackSurfaceDefinition;

/**
 * A strip of slow ground beside the road, from one distance along the spline to another. Its width
 * grows from nothing over TaperLength at each end, so the wall at its outer edge has no step.
 */
/**
 * A stretch where the road is narrower or wider than the track's half width (a bridge, a narrowing, an
 * open area). The width changes over TaperLength at each end.
 */
USTRUCT(BlueprintType)
struct FTrackWidthSpan
{
	GENERATED_BODY()

	/** Where the stretch begins and ends: distances along the spline (cm). End before Start = it runs across the start line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Width")
	float StartDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Width")
	float EndDistance = 0.f;

	/** Half of the road's width on this stretch (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Width", meta = (ClampMin = "100.0"))
	float HalfWidth = 1200.f;

	/** Length (cm) over which the width changes at the start and changes back at the end. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Width", meta = (ClampMin = "0.0"))
	float TaperLength = 3000.f;
};

/** A stretch where one edge of the track has no wall: the car can drive off it (a cliff, a platform). */
USTRUCT(BlueprintType)
struct FTrackOpenEdgeSpan
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Edge")
	float StartDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Edge")
	float EndDistance = 0.f;

	/** Right (true) or left of the driving direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Edge")
	bool bRightSide = true;
};

/** A chasm: a stretch with no road. A car that falls into it is put back RunUpDistance before it. */
USTRUCT(BlueprintType)
struct FTrackGapSpan
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gap")
	float StartDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gap")
	float EndDistance = 0.f;

	/** How far before the chasm (cm) a fallen car is put back, so it can take a run-up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gap", meta = (ClampMin = "0.0"))
	float RunUpDistance = 15000.f;
};

/** A patch of slow ground ON the road: a puddle to go around, or a crossing from edge to edge. */
USTRUCT(BlueprintType)
struct FTrackSurfacePatch
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Patch")
	float StartDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Patch")
	float EndDistance = 0.f;

	/** Sideways from the track line (cm, right = positive): the patch lies from LateralFrom to LateralTo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Patch")
	float LateralFrom = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Patch")
	float LateralTo = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Patch")
	TObjectPtr<UTrackSurfaceDefinition> Surface;
};

/** Something solid standing on the road (a huge rock). The builder script puts a body with collision there. */
USTRUCT(BlueprintType)
struct FTrackObstacleSpot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Obstacle")
	float Distance = 0.f;

	/** Sideways from the track line (cm, right = positive). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Obstacle")
	float Lateral = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Obstacle", meta = (ClampMin = "0.0"))
	float Radius = 500.f;
};

/**
 * A branch: a second road that leaves the main road at one place and comes back to it further on (a short
 * cut through the middle, a tunnel). It has a line of its own; see FTrackBranchLine.
 */
USTRUCT(BlueprintType)
struct FTrackBranchSpan
{
	GENERATED_BODY()

	/** Where it leaves and rejoins the main road (cm along the spline). It never crosses the start line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch")
	float StartDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch")
	float EndDistance = 0.f;

	/** The branch's centre line in the world, from the place where it leaves to the place where it rejoins, a point every 2 m or so. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch")
	TArray<FVector> Points;

	/** Half of the branch road's width (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch", meta = (ClampMin = "100.0"))
	float HalfWidth = 600.f;

	/** How far from each of its ends (cm) the branch runs beside the main road: there a car may change between the two. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch", meta = (ClampMin = "0.0"))
	float JunctionLength = 4000.f;
};

USTRUCT(BlueprintType)
struct FTrackStripSpan
{
	GENERATED_BODY()

	/** Where the strip begins and ends: distances along the spline (cm). End before Start = it runs across the start line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Strip")
	float StartDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Strip")
	float EndDistance = 0.f;

	/** Right (true) or left of the driving direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Strip")
	bool bRightSide = true;

	/** Full width of the strip (cm), from the road edge outwards. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Strip", meta = (ClampMin = "0.0"))
	float Width = 1000.f;

	/** Length (cm) over which the strip widens at its start and narrows at its end. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Strip", meta = (ClampMin = "0.0"))
	float TaperLength = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Strip")
	TObjectPtr<UTrackSurfaceDefinition> Surface;
};

UCLASS()
class COSMICHOTSHOTSGAME_API ATrackSplineActor : public AActor
{
	GENERATED_BODY()

public:
	ATrackSplineActor();

	/** First track spline in the world, or null. Game thread only. */
	static ATrackSplineActor* Find(const UWorld* World);

	/** Table of the first track spline in the world (built on first call), or null. Game thread only. */
	static TSharedPtr<const FTrackSplineTable> FindTable(const UWorld* World);

	/** Immutable sampled copy of the spline; built on the first call. Game thread only. Safe to read from any thread afterwards. */
	TSharedPtr<const FTrackSplineTable> GetTable();

	USplineComponent* GetSpline() const { return Spline; }

	const TArray<FTrackStripSpan>& GetStrips() const { return Strips; }
	const TArray<FTrackSurfacePatch>& GetPatches() const { return Patches; }

	/** Half of the road's width (cm) at a distance along the spline. The track builder script asks this. */
	UFUNCTION(BlueprintCallable, Category = "Track")
	float GetHalfWidthAtSplineDistance(float SplineDistance) const;

	/** True where a chasm is (no road), at a distance along the spline. */
	UFUNCTION(BlueprintCallable, Category = "Track")
	bool IsGapAtSplineDistance(float SplineDistance) const;

	/** True where the edge on that side has no wall, at a distance along the spline. */
	UFUNCTION(BlueprintCallable, Category = "Track")
	bool IsEdgeOpenAtSplineDistance(float SplineDistance, bool bRightSide) const;

	/**
	 * Width (cm) of the slow ground beside the road at a distance along the spline; 0 = none. The track
	 * builder script asks this to put the ground and the walls where the race will find them.
	 */
	UFUNCTION(BlueprintCallable, Category = "Track")
	float GetStripWidthAtSplineDistance(float SplineDistance, bool bRightSide) const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Track")
	TObjectPtr<USplineComponent> Spline;

	/** Spacing of the samples in the table (cm). Smaller = more precise projection, more memory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track", meta = (ClampMin = "10.0"))
	float TableSampleSpacing = 200.f;

	/** Half of the drivable width (cm): centre line to the wall. The AI keeps its racing line inside it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track", meta = (ClampMin = "100.0"))
	float TrackHalfWidth = 1500.f;

	/** Stretches where the road is narrower or wider than TrackHalfWidth. The first one covering a place counts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	TArray<FTrackWidthSpan> Widths;

	/** Stretches where an edge has no wall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	TArray<FTrackOpenEdgeSpan> OpenEdges;

	/** Slow ground on the road itself: puddles and crossings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	TArray<FTrackSurfacePatch> Patches;

	/** Solid things standing on the road. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	TArray<FTrackObstacleSpot> Obstacles;

	/** Chasms: stretches with no road. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	TArray<FTrackGapSpan> Gaps;

	/** Roads that leave the main road and come back to it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	TArray<FTrackBranchSpan> Branches;

	/** Strips of slow ground beside the road. Where a side has none, the wall stands at the road edge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	TArray<FTrackStripSpan> Strips;

private:
	/** The widest strip covering a spline distance on one side, or null. OutWidth = its width there. */
	const FTrackStripSpan* FindStrip(float SplineDistance, bool bRightSide, float& OutWidth) const;

	TSharedPtr<const FTrackSplineTable> Table;
};
