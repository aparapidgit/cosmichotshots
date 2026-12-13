#include "Race/TrackSplineActor.h"

#include "Components/SplineComponent.h"
#include "EngineUtils.h"
#include "Race/TrackSplineTable.h"
#include "Race/TrackSurfaceDefinition.h"

ATrackSplineActor::ATrackSplineActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	Spline->SetClosedLoop(true);
	RootComponent = Spline;
}

ATrackSplineActor* ATrackSplineActor::Find(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ATrackSplineActor> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

TSharedPtr<const FTrackSplineTable> ATrackSplineActor::FindTable(const UWorld* World)
{
	ATrackSplineActor* Track = Find(World);
	return Track ? Track->GetTable() : nullptr;
}

TSharedPtr<const FTrackSplineTable> ATrackSplineActor::GetTable()
{
	if (Table.IsValid())
	{
		return Table;
	}

	TSharedRef<FTrackSplineTable> NewTable = MakeShared<FTrackSplineTable>();
	const float Length = Spline->GetSplineLength();
	const int32 Count = FMath::Max(FMath::CeilToInt32(Length / TableSampleSpacing), 3);

	TArray<FVector> Samples;
	Samples.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// Even spacing; the closing point (Length) is the first one again, so it is left out.
		Samples.Add(Spline->GetLocationAtDistanceAlongSpline(Length * Index / Count, ESplineCoordinateSpace::World));
	}
	NewTable->Build(MoveTemp(Samples));
	NewTable->SetHalfWidth(TrackHalfWidth);

	// Road shape: the half width and the open edges at each table point.
	if (Widths.Num() > 0 || OpenEdges.Num() > 0)
	{
		TArray<float> HalfWidths;
		TArray<bool> Open[2];
		HalfWidths.SetNum(Count);
		Open[0].SetNum(Count);
		Open[1].SetNum(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float SplineDistance = Length * Index / Count;
			HalfWidths[Index] = GetHalfWidthAtSplineDistance(SplineDistance);
			Open[0][Index] = IsEdgeOpenAtSplineDistance(SplineDistance, false);
			Open[1][Index] = IsEdgeOpenAtSplineDistance(SplineDistance, true);
		}
		NewTable->SetRoadShape(MoveTemp(HalfWidths), MoveTemp(Open[0]), MoveTemp(Open[1]));
	}

	// Slow ground on the road and solid things on it, in the table's own distances.
	if (Length > 0.f && (Patches.Num() > 0 || Obstacles.Num() > 0))
	{
		const float ToTable = NewTable->GetLapLength() / Length;
		TArray<FTrackPatch> TablePatches;
		for (const FTrackSurfacePatch& Span : Patches)
		{
			if (!Span.Surface)
			{
				continue;
			}
			FTrackPatch& Patch = TablePatches.AddDefaulted_GetRef();
			Patch.Start = Span.StartDistance * ToTable;
			Patch.End = Span.EndDistance * ToTable;
			Patch.LateralMin = FMath::Min(Span.LateralFrom, Span.LateralTo);
			Patch.LateralMax = FMath::Max(Span.LateralFrom, Span.LateralTo);
			Patch.Surface.Name = Span.Surface->GetFName();
			Patch.Surface.MaxSpeedMultiplier = Span.Surface->MaxSpeedMultiplier;
			Patch.Surface.AccelerationMultiplier = Span.Surface->AccelerationMultiplier;
			Patch.Surface.SinkDepth = Span.Surface->SinkDepth;
			Patch.Surface.BoostCancelShare = Span.Surface->BoostCancelShare;
		}
		NewTable->SetPatches(MoveTemp(TablePatches));

		TArray<FTrackObstacle> TableObstacles;
		for (const FTrackObstacleSpot& Spot : Obstacles)
		{
			FTrackObstacle& Obstacle = TableObstacles.AddDefaulted_GetRef();
			Obstacle.Distance = Spot.Distance * ToTable;
			Obstacle.Lateral = Spot.Lateral;
			Obstacle.Radius = Spot.Radius;
		}
		NewTable->SetObstacles(MoveTemp(TableObstacles));
	}

	// Chasms, in the table's own distances.
	if (Gaps.Num() > 0 && Length > 0.f)
	{
		const float ToTable = NewTable->GetLapLength() / Length;
		TArray<FTrackGap> TableGaps;
		for (const FTrackGapSpan& Span : Gaps)
		{
			FTrackGap& Gap = TableGaps.AddDefaulted_GetRef();
			Gap.Start = Span.StartDistance * ToTable;
			Gap.End = Span.EndDistance * ToTable;
			Gap.RunUp = Span.RunUpDistance;
		}
		NewTable->SetGaps(MoveTemp(TableGaps));
	}

	// Slow ground beside the road: baked per table point, with a plain copy of each surface's values.
	if (Strips.Num() > 0)
	{
		TArray<const UTrackSurfaceDefinition*> Definitions;
		TArray<FTrackSurfaceParams> Surfaces;
		TArray<FTrackStripPoint> Sides[2];
		for (int32 SideIndex = 0; SideIndex < 2; ++SideIndex)
		{
			Sides[SideIndex].SetNum(Count);
			for (int32 Index = 0; Index < Count; ++Index)
			{
				float Width = 0.f;
				const FTrackStripSpan* Span = FindStrip(Length * Index / Count, SideIndex == 1, Width);
				if (!Span)
				{
					continue;
				}
				int32 SurfaceIndex = Definitions.IndexOfByKey(Span->Surface.Get());
				if (SurfaceIndex == INDEX_NONE)
				{
					SurfaceIndex = Definitions.Add(Span->Surface.Get());
					FTrackSurfaceParams& Params = Surfaces.AddDefaulted_GetRef();
					Params.Name = Span->Surface->GetFName();
					Params.MaxSpeedMultiplier = Span->Surface->MaxSpeedMultiplier;
					Params.AccelerationMultiplier = Span->Surface->AccelerationMultiplier;
					Params.SinkDepth = Span->Surface->SinkDepth;
					Params.BoostCancelShare = Span->Surface->BoostCancelShare;
				}
				Sides[SideIndex][Index].Width = Width;
				Sides[SideIndex][Index].Surface = SurfaceIndex;
			}
		}
		NewTable->SetStrips(MoveTemp(Surfaces), MoveTemp(Sides[0]), MoveTemp(Sides[1]));
	}

	// Branches, in the table's own distances.
	if (Length > 0.f)
	{
		const float ToTable = NewTable->GetLapLength() / Length;
		for (const FTrackBranchSpan& Span : Branches)
		{
			TArray<float> HalfWidths;
			HalfWidths.Init(Span.HalfWidth, Span.Points.Num());
			NewTable->AddBranch(Span.StartDistance * ToTable, Span.EndDistance * ToTable, Span.Points, MoveTemp(HalfWidths), Span.JunctionLength);
		}
	}

	Table = NewTable;
	return Table;
}

float ATrackSplineActor::GetStripWidthAtSplineDistance(float SplineDistance, bool bRightSide) const
{
	float Width = 0.f;
	FindStrip(SplineDistance, bRightSide, Width);
	return Width;
}

const FTrackStripSpan* ATrackSplineActor::FindStrip(float SplineDistance, bool bRightSide, float& OutWidth) const
{
	OutWidth = 0.f;
	const FTrackStripSpan* Best = nullptr;
	const float Length = Spline->GetSplineLength();
	if (Length <= 0.f)
	{
		return nullptr;
	}
	const auto Wrap = [Length](float Distance)
	{
		const float Wrapped = FMath::Fmod(Distance, Length);
		return Wrapped < 0.f ? Wrapped + Length : Wrapped;
	};
	for (const FTrackStripSpan& Span : Strips)
	{
		if (Span.bRightSide != bRightSide || !Span.Surface || Span.Width <= 0.f)
		{
			continue;
		}
		const float SpanLength = Wrap(Span.EndDistance - Span.StartDistance);
		const float Along = Wrap(SplineDistance - Span.StartDistance);
		if (Along > SpanLength)
		{
			continue;
		}
		// Widens from nothing at the start and narrows to nothing at the end.
		const float Taper = FMath::Min(Span.TaperLength, SpanLength * 0.5f);
		const float Share = Taper > 0.f ? FMath::Min3(1.f, Along / Taper, (SpanLength - Along) / Taper) : 1.f;
		const float Width = Span.Width * Share;
		if (Width > OutWidth)
		{
			OutWidth = Width;
			Best = &Span;
		}
	}
	return Best;
}

namespace
{
	/** How far a distance lies into a span that runs from Start to End around a loop of Length; negative = outside it. */
	float AlongSpan(float Distance, float Start, float End, float Length, float& OutSpanLength)
	{
		const auto Wrap = [Length](float Value)
		{
			const float Wrapped = FMath::Fmod(Value, Length);
			return Wrapped < 0.f ? Wrapped + Length : Wrapped;
		};
		OutSpanLength = Wrap(End - Start);
		const float Along = Wrap(Distance - Start);
		return Along <= OutSpanLength ? Along : -1.f;
	}
}

float ATrackSplineActor::GetHalfWidthAtSplineDistance(float SplineDistance) const
{
	const float Length = Spline->GetSplineLength();
	if (Length <= 0.f)
	{
		return TrackHalfWidth;
	}
	for (const FTrackWidthSpan& Span : Widths)
	{
		float SpanLength = 0.f;
		const float Along = AlongSpan(SplineDistance, Span.StartDistance, Span.EndDistance, Length, SpanLength);
		if (Along < 0.f)
		{
			continue;
		}
		// From the track's width to the span's and back, over the taper at each end.
		const float Taper = FMath::Min(Span.TaperLength, SpanLength * 0.5f);
		const float Share = Taper > 0.f ? FMath::Min3(1.f, Along / Taper, (SpanLength - Along) / Taper) : 1.f;
		return FMath::Lerp(TrackHalfWidth, Span.HalfWidth, Share);
	}
	return TrackHalfWidth;
}

bool ATrackSplineActor::IsGapAtSplineDistance(float SplineDistance) const
{
	const float Length = Spline->GetSplineLength();
	for (const FTrackGapSpan& Span : Gaps)
	{
		float SpanLength = 0.f;
		if (Length > 0.f && AlongSpan(SplineDistance, Span.StartDistance, Span.EndDistance, Length, SpanLength) >= 0.f)
		{
			return true;
		}
	}
	return false;
}

bool ATrackSplineActor::IsEdgeOpenAtSplineDistance(float SplineDistance, bool bRightSide) const
{
	const float Length = Spline->GetSplineLength();
	if (Length <= 0.f)
	{
		return false;
	}
	for (const FTrackOpenEdgeSpan& Span : OpenEdges)
	{
		float SpanLength = 0.f;
		if (Span.bRightSide == bRightSide && AlongSpan(SplineDistance, Span.StartDistance, Span.EndDistance, Length, SpanLength) >= 0.f)
		{
			return true;
		}
	}
	return false;
}
