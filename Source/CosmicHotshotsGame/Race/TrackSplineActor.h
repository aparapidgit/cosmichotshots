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

	/** Strips of slow ground beside the road. Where a side has none, the wall stands at the road edge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Track")
	TArray<FTrackStripSpan> Strips;

private:
	/** The widest strip covering a spline distance on one side, or null. OutWidth = its width there. */
	const FTrackStripSpan* FindStrip(float SplineDistance, bool bRightSide, float& OutWidth) const;

	TSharedPtr<const FTrackSplineTable> Table;
};
