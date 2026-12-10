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
