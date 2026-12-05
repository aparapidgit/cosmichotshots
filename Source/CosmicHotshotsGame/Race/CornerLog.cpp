#include "Race/CornerLog.h"

namespace
{
	/** The track line turns at least this sharply (1/cm; a radius of 200 m) in a corner, and a corner lasts at least this long (s). */
	constexpr float CornerMinCurvature = 0.00005f;
	constexpr float CornerMinSeconds = 0.3f;
	/** The stick counts as held into or against the corner from this far off centre. */
	constexpr float SteerHeldThreshold = 0.2f;

	/** The smaller of two wall gaps, where negative means no wall. */
	float NearerWall(float A, float B)
	{
		return A < 0.f ? B : (B < 0.f ? A : FMath::Min(A, B));
	}
}

int32 FCornerRecord::GetMainBlock() const
{
	int32 Main = 0;
	for (int32 Index = 1; Index < MaxBlocks; ++Index)
	{
		if (BlockSeconds[Index] > BlockSeconds[Main])
		{
			Main = Index;
		}
	}
	return Main;
}

TOptional<FCornerRecord> FCornerLog::Step(const FCornerLogStep& In)
{
	TOptional<FCornerRecord> Finished;
	const float Side = In.Curvature > 0.f ? 1.f : -1.f;
	const bool bInCorner = FMath::Abs(In.Curvature) >= CornerMinCurvature;

	// Out of the corner, or into one that turns the other way.
	if (bActive && (!bInCorner || Side != Record.Side))
	{
		if (Record.Seconds >= CornerMinSeconds)
		{
			Finished = Record;
		}
		bActive = false;
	}
	const float WallGap = NearerWall(In.WallGapLeft, In.WallGapRight);
	if (bInCorner)
	{
		if (!bActive)
		{
			bActive = true;
			Record = FCornerRecord();
			Record.Side = Side;
			Record.StartTime = In.RaceTime;
			Record.StartDistance = In.TrackDistance;
			Record.Lap = In.Lap;
			Record.EntrySpeed = Record.MinSpeed = In.Speed;
			bWasDrifting = In.bDrifting;
		}
		Record.Seconds += In.DeltaTime;
		Record.MaxCurvature = FMath::Max(Record.MaxCurvature, FMath::Abs(In.Curvature));
		Record.MinSpeed = FMath::Min(Record.MinSpeed, In.Speed);
		Record.ExitSpeed = In.Speed;
		Record.BoostSeconds += In.bBoosting ? In.DeltaTime : 0.f;
		Record.BrakeSeconds += In.bBraking ? In.DeltaTime : 0.f;
		Record.MinWallGap = NearerWall(Record.MinWallGap, WallGap);
		Record.Touches += In.bTouch ? 1 : 0;
		Record.Overslides += In.bOverslide ? 1 : 0;
		if (In.bDrifting)
		{
			Record.Drifts += bWasDrifting ? 0 : 1;
			Record.DriftSeconds += In.DeltaTime;
			Record.StrongDriftSeconds += In.bStrongDrift ? In.DeltaTime : 0.f;
			Record.MinWallGapDrifting = NearerWall(Record.MinWallGapDrifting, WallGap);
			const float Into = In.Steer * In.DriftDirection;
			Record.SteerIntoSum += Into * In.DeltaTime;
			Record.SteerIntoSeconds += Into > SteerHeldThreshold ? In.DeltaTime : 0.f;
			Record.SteerAgainstSeconds += Into < -SteerHeldThreshold ? In.DeltaTime : 0.f;
		}
		else
		{
			if (bWasDrifting)
			{
				// The drift ended in this step: how near the wall was (a step ago, when the driver decided).
				Record.WallGapAtDriftEnd = LastWallGap;
			}
			if (In.Block >= 0 && In.Block < FCornerRecord::MaxBlocks)
			{
				Record.BlockSeconds[In.Block] += In.DeltaTime;
			}
		}
		// A boost started while drifting (or in the step the drift ended: the boost itself ends the drift).
		Record.BoostsFromDrift += In.bBoostStarted && (In.bDrifting || bWasDrifting) ? 1 : 0;
		if (In.TightRatio > Record.MaxTightRatio)
		{
			Record.MaxTightRatio = In.TightRatio;
			Record.SettledSlipAtMax = In.SettledSlip;
		}
		bWasDrifting = In.bDrifting;
	}
	LastWallGap = WallGap;
	return Finished;
}
