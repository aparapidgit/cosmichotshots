#include "Race/TrackSplineTable.h"

#include "Algo/BinarySearch.h"

namespace
{
	FVector HorizontalRight(const FVector& Direction)
	{
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal2D();
		return Right.IsNearlyZero() ? FVector::RightVector : Right;
	}

	/** Heading change is measured between points this far before and after (cm). */
	constexpr float CurvatureSmoothingDistance = 1000.f;
	// A crossing: two places of the line this near each other seen from above (cm), this far apart along the
	// track (cm) and at least this far apart in height (cm).
	constexpr float CrossingFlatDistance = 2000.f;
	constexpr float CrossingMinAlong = 10000.f;
	constexpr float CrossingMinHeight = 300.f;
	/** On a track with a crossing, a height difference counts this many times when a car's place is looked for. */
	constexpr float CrossingHeightWeight = 3.f;
}

void FTrackSplineTable::Build(TArray<FVector> InPoints)
{
	Points = MoveTemp(InPoints);
	Distances.Reset(Points.Num() + 1);
	Directions.Reset(Points.Num());
	LapLength = 0.f;

	if (Points.Num() < MinPoints)
	{
		return;
	}

	float Accumulated = 0.f;
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		const FVector& From = Points[Index];
		const FVector& To = Points[(Index + 1) % Points.Num()];
		Distances.Add(Accumulated);
		Directions.Add((To - From).GetSafeNormal());
		Accumulated += FVector::Dist(From, To);
	}
	Distances.Add(Accumulated);
	LapLength = Accumulated;

	// Curvature: change of heading over a short stretch around each point, so sample noise does not show.
	const int32 Num = Points.Num();
	Curvatures.SetNumUninitialized(Num);
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const int32 Span = FMath::Clamp(FMath::RoundToInt32(CurvatureSmoothingDistance * Num / FMath::Max(LapLength, 1.f)), 1, Num / 2 - 1);
		const FVector& Before = Directions[(Index - Span + Num) % Num];
		const FVector& After = Directions[(Index + Span) % Num];
		const float HeadingChange = FMath::FindDeltaAngleRadians(FMath::Atan2(Before.Y, Before.X), FMath::Atan2(After.Y, After.X));
		const float Stretch = 2.f * Span * LapLength / Num;
		Curvatures[Index] = Stretch > 0.f ? HeadingChange / Stretch : 0.f;
	}

	// Does the track cross over itself?
	bHasCrossing = false;
	for (int32 A = 0; A < Num && !bHasCrossing; ++A)
	{
		for (int32 Other = A + 1; Other < Num; ++Other)
		{
			const float Along = Distances[Other] - Distances[A];
			if (FMath::Min(Along, LapLength - Along) >= CrossingMinAlong
				&& FMath::Abs(Points[A].Z - Points[Other].Z) >= CrossingMinHeight
				&& FVector::DistSquared2D(Points[A], Points[Other]) <= FMath::Square(CrossingFlatDistance))
			{
				bHasCrossing = true;
				break;
			}
		}
	}
}

void FTrackSplineTable::SetStrips(TArray<FTrackSurfaceParams> InSurfaces, TArray<FTrackStripPoint> InLeft, TArray<FTrackStripPoint> InRight)
{
	if (InSurfaces.Num() == 0 || InLeft.Num() != Points.Num() || InRight.Num() != Points.Num())
	{
		Surfaces.Reset();
		Strips[0].Reset();
		Strips[1].Reset();
		return;
	}
	Surfaces = MoveTemp(InSurfaces);
	Strips[0] = MoveTemp(InLeft);
	Strips[1] = MoveTemp(InRight);
}

float FTrackSplineTable::GetStripWidth(float Distance, bool bRightSide) const
{
	if (!HasStrips() || !IsValid())
	{
		return 0.f;
	}
	const TArray<FTrackStripPoint>& Side = Strips[bRightSide ? 1 : 0];
	const float Wrapped = WrapDistance(Distance);
	const int32 Segment = SegmentAtDistance(Wrapped);
	const float SegmentLength = Distances[Segment + 1] - Distances[Segment];
	const float Alpha = SegmentLength > 0.f ? (Wrapped - Distances[Segment]) / SegmentLength : 0.f;
	return FMath::Lerp(Side[Segment].Width, Side[(Segment + 1) % Side.Num()].Width, Alpha);
}

float FTrackSplineTable::GetEdgeHalfWidth(float Distance, float LateralOffset) const
{
	return GetHalfWidthAt(Distance) + GetStripWidth(Distance, LateralOffset > 0.f);
}

void FTrackSplineTable::SetRoadShape(TArray<float> InHalfWidths, TArray<bool> InOpenLeft, TArray<bool> InOpenRight)
{
	// One entry per table point, or the data is not used: say so loudly, a track without it drives as one width.
	ensureMsgf(InHalfWidths.Num() == Points.Num() && InOpenLeft.Num() == Points.Num() && InOpenRight.Num() == Points.Num(),
		TEXT("Road shape must have one entry per track table point"));
	RoadHalfWidths = InHalfWidths.Num() == Points.Num() ? MoveTemp(InHalfWidths) : TArray<float>();
	OpenEdges[0] = InOpenLeft.Num() == Points.Num() ? MoveTemp(InOpenLeft) : TArray<bool>();
	OpenEdges[1] = InOpenRight.Num() == Points.Num() ? MoveTemp(InOpenRight) : TArray<bool>();
}

float FTrackSplineTable::GetHalfWidthAt(float Distance) const
{
	// No width data: the one half width, exactly as before.
	if (RoadHalfWidths.Num() == 0 || !IsValid())
	{
		return HalfWidth;
	}
	const float Wrapped = WrapDistance(Distance);
	const int32 Segment = SegmentAtDistance(Wrapped);
	const float SegmentLength = Distances[Segment + 1] - Distances[Segment];
	const float Alpha = SegmentLength > 0.f ? (Wrapped - Distances[Segment]) / SegmentLength : 0.f;
	return FMath::Lerp(RoadHalfWidths[Segment], RoadHalfWidths[(Segment + 1) % RoadHalfWidths.Num()], Alpha);
}

float FTrackSplineTable::GetNarrowestHalfWidth(float Distance, float Length) const
{
	if (RoadHalfWidths.Num() == 0 || !IsValid())
	{
		return HalfWidth;
	}
	float Narrowest = GetHalfWidthAt(Distance);
	const int32 Num = RoadHalfWidths.Num();
	const int32 First = SegmentAtDistance(Distance);
	const int32 Count = FMath::Clamp(FMath::CeilToInt32(FMath::Max(Length, 0.f) * Num / LapLength), 0, Num);
	for (int32 Step = 1; Step <= Count; ++Step)
	{
		Narrowest = FMath::Min(Narrowest, RoadHalfWidths[(First + Step) % Num]);
	}
	return Narrowest;
}

const FTrackGap* FTrackSplineTable::FindGap(float Distance, float Before, float After, bool bRunUp) const
{
	if (!IsValid())
	{
		return nullptr;
	}
	for (const FTrackGap& Gap : Gaps)
	{
		const float From = Gap.Start - (bRunUp ? Gap.RunUp : Before);
		const float Span = WrapDistance(Gap.End - Gap.Start) + (bRunUp ? Gap.RunUp : Before) + After;
		if (WrapDistance(Distance - From) <= Span)
		{
			return &Gap;
		}
	}
	return nullptr;
}

bool FTrackSplineTable::IsEdgeOpenWithin(float Distance, float Length, bool bRightSide) const
{
	const TArray<bool>& Side = OpenEdges[bRightSide ? 1 : 0];
	if (Side.Num() == 0 || !IsValid())
	{
		return false;
	}
	const int32 Num = Side.Num();
	const int32 First = SegmentAtDistance(Distance);
	const int32 Count = FMath::Clamp(FMath::CeilToInt32(FMath::Max(Length, 0.f) * Num / LapLength), 0, Num);
	for (int32 Step = 0; Step <= Count; ++Step)
	{
		if (Side[(First + Step) % Num])
		{
			return true;
		}
	}
	return false;
}
bool FTrackSplineTable::IsEdgeOpen(float Distance, bool bRightSide) const
{
	const TArray<bool>& Side = OpenEdges[bRightSide ? 1 : 0];
	return Side.Num() > 0 && IsValid() && Side[SegmentAtDistance(Distance)];
}

const FTrackSurfaceParams* FTrackSplineTable::GetSurfaceAt(float Distance, float LateralOffset) const
{
	if (!HasSlowGround() || !IsValid())
	{
		return nullptr;
	}
	const float RoadHalfWidth = GetHalfWidthAt(Distance);
	if (FMath::Abs(LateralOffset) <= RoadHalfWidth)
	{
		// On the road: a patch of slow ground, or the road itself.
		for (const FTrackPatch& Patch : Patches)
		{
			if (LateralOffset >= Patch.LateralMin && LateralOffset <= Patch.LateralMax
				&& WrapDistance(Distance - Patch.Start) <= WrapDistance(Patch.End - Patch.Start))
			{
				return &Patch.Surface;
			}
		}
		return nullptr;
	}
	if (!HasStrips())
	{
		return nullptr;
	}
	const bool bRightSide = LateralOffset > 0.f;
	if (FMath::Abs(LateralOffset) > RoadHalfWidth + GetStripWidth(Distance, bRightSide))
	{
		return nullptr;
	}
	// The surface of the nearer of the two points around the spot that has one (a strip's ends taper to nothing).
	const TArray<FTrackStripPoint>& Side = Strips[bRightSide ? 1 : 0];
	const float Wrapped = WrapDistance(Distance);
	const int32 Segment = SegmentAtDistance(Wrapped);
	const int32 Next = (Segment + 1) % Side.Num();
	const float SegmentLength = Distances[Segment + 1] - Distances[Segment];
	const bool bNearNext = SegmentLength > 0.f && (Wrapped - Distances[Segment]) > SegmentLength * 0.5f;
	int32 Surface = Side[bNearNext ? Next : Segment].Surface;
	if (Surface == INDEX_NONE)
	{
		Surface = Side[bNearNext ? Segment : Next].Surface;
	}
	return Surfaces.IsValidIndex(Surface) ? &Surfaces[Surface] : nullptr;
}

float FTrackSplineTable::GetCurvatureAtDistance(float Distance) const
{
	return IsValid() ? Curvatures[SegmentAtDistance(Distance)] : 0.f;
}

float FTrackSplineTable::WrapDistance(float Distance) const
{
	if (LapLength <= 0.f)
	{
		return 0.f;
	}
	const float Wrapped = FMath::Fmod(Distance, LapLength);
	return Wrapped < 0.f ? Wrapped + LapLength : Wrapped;
}

float FTrackSplineTable::WrappedDelta(float From, float To) const
{
	float Delta = WrapDistance(To - From);
	if (Delta > LapLength * 0.5f)
	{
		Delta -= LapLength;
	}
	return Delta;
}

int32 FTrackSplineTable::SegmentAtDistance(float Distance) const
{
	const float Wrapped = WrapDistance(Distance);
	// Last entry whose start distance is <= Wrapped.
	const int32 Upper = Algo::UpperBound(Distances, Wrapped);
	return FMath::Clamp(Upper - 1, 0, Points.Num() - 1);
}

FTrackFrame FTrackSplineTable::GetFrameAtDistance(float Distance) const
{
	FTrackFrame Frame;
	if (!IsValid())
	{
		return Frame;
	}

	const float Wrapped = WrapDistance(Distance);
	const int32 Segment = SegmentAtDistance(Wrapped);
	const float SegmentLength = Distances[Segment + 1] - Distances[Segment];
	const float Alpha = SegmentLength > 0.f ? (Wrapped - Distances[Segment]) / SegmentLength : 0.f;

	Frame.Location = FMath::Lerp(Points[Segment], Points[(Segment + 1) % Points.Num()], Alpha);
	Frame.Direction = Directions[Segment];
	Frame.Right = HorizontalRight(Frame.Direction);
	return Frame;
}

FTrackProjection FTrackSplineTable::ProjectOnSegment(int32 Index, const FVector& Location) const
{
	const FVector& From = Points[Index];
	const FVector& To = Points[(Index + 1) % Points.Num()];
	const FVector Closest = FMath::ClosestPointOnSegment(Location, From, To);
	const float SegmentLength = Distances[Index + 1] - Distances[Index];

	FTrackProjection Result;
	Result.bValid = true;
	Result.Direction = Directions[Index];
	Result.Distance = WrapDistance(Distances[Index] + FMath::Min(FVector::Dist(From, Closest), SegmentLength));
	Result.DistanceToLine = FVector::Dist(Location, Closest);
	Result.SelectionDistance = bHasCrossing
		? FMath::Sqrt(FVector::DistSquared2D(Location, Closest) + FMath::Square(CrossingHeightWeight * (Location.Z - Closest.Z)))
		: Result.DistanceToLine;
	Result.LateralOffset = FVector::DotProduct(Location - Closest, HorizontalRight(Result.Direction));
	return Result;
}

FTrackProjection FTrackSplineTable::Project(const FVector& Location) const
{
	FTrackProjection Best;
	if (!IsValid())
	{
		return Best;
	}

	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		const FTrackProjection Candidate = ProjectOnSegment(Index, Location);
		if (!Best.bValid || Candidate.SelectionDistance < Best.SelectionDistance)
		{
			Best = Candidate;
		}
	}
	return Best;
}

FTrackProjection FTrackSplineTable::ProjectNear(const FVector& Location, float HintDistance, float Window, float ReacquireDistance) const
{
	if (!IsValid())
	{
		return FTrackProjection();
	}

	const int32 First = SegmentAtDistance(HintDistance - Window);
	const int32 Last = SegmentAtDistance(HintDistance + Window);
	// Number of segments from First to Last going forward around the loop.
	const int32 Count = FMath::Min(((Last - First + Points.Num()) % Points.Num()) + 1, Points.Num());

	FTrackProjection Best;
	for (int32 Step = 0; Step < Count; ++Step)
	{
		// Around the place the car was at, the plain distance decides: the hint already tells the levels of a
		// crossing apart. The height rule is for a search of the whole track (Project).
		const FTrackProjection Candidate = ProjectOnSegment((First + Step) % Points.Num(), Location);
		if (!Best.bValid || Candidate.DistanceToLine < Best.DistanceToLine)
		{
			Best = Candidate;
		}
	}

	if (!Best.bValid || Best.DistanceToLine > ReacquireDistance)
	{
		const FTrackProjection Full = Project(Location);
		if (Full.bValid && (!Best.bValid || Full.SelectionDistance < Best.SelectionDistance))
		{
			return Full;
		}
	}
	return Best;
}
