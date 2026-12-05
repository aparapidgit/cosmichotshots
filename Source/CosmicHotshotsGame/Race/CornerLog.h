// Corner log: follows one car through each corner of the track and hands back what it did there.
//
// A dev tool for tuning how corners are driven (drift above all). The same record is kept for a computer
// driver (ARaceAIController, log line AI_CORNER) and for a human's car (UHoverMovementComponent, log line
// PLAYER_CORNER), so the two can be compared corner by corner. Plain data, stepped in the car's physics step.

#pragma once

#include "CoreMinimal.h"

/** What the car did in one physics step. */
struct FCornerLogStep
{
	float RaceTime = 0.f;
	/** Lap the car is on (1 = first). */
	int32 Lap = 0;
	/** Where the car is along the track line (cm) and how sharply the line turns there (1/cm, positive = right). */
	float TrackDistance = 0.f;
	float Curvature = 0.f;
	float Speed = 0.f;
	float DeltaTime = 0.f;
	bool bDrifting = false;
	bool bStrongDrift = false;
	bool bBoosting = false;
	bool bBraking = false;
	/** Steering input, -1..1. */
	float Steer = 0.f;
	/** +1 drifting right, -1 left (only read while bDrifting). */
	float DriftDirection = 0.f;
	/** Gap to the wall on the left and right (cm); negative = no wall within reach. */
	float WallGapLeft = -1.f;
	float WallGapRight = -1.f;
	/** A wall or object was touched, the car slid past the loss of control, a boost was started: in this step. */
	bool bTouch = false;
	bool bOverslide = false;
	bool bBoostStarted = false;
	/** Why the driver is not drifting (an index the caller gives a meaning to); INDEX_NONE = not known. */
	int32 Block = INDEX_NONE;
	/** How tight the corner is against what a drift needs, and the slide a drift would settle at (computer drivers). */
	float TightRatio = 0.f;
	float SettledSlip = 0.f;
};

/** One corner as the car drove it. */
struct FCornerRecord
{
	static constexpr int32 MaxBlocks = 12;

	/** +1 right-hand corner, -1 left-hand. */
	float Side = 0.f;
	float StartTime = 0.f;
	float StartDistance = 0.f;
	int32 Lap = 0;
	float Seconds = 0.f;
	/** Sharpest curvature of the track line in the corner (1/cm). */
	float MaxCurvature = 0.f;
	/** Speed (cm/s) going in, the lowest, and in the last step. */
	float EntrySpeed = 0.f;
	float MinSpeed = 0.f;
	float ExitSpeed = 0.f;
	float DriftSeconds = 0.f;
	float StrongDriftSeconds = 0.f;
	float BoostSeconds = 0.f;
	float BrakeSeconds = 0.f;
	/** Drifts started in the corner, and boosts started while drifting (a boost that pulls the car out of a drift). */
	int32 Drifts = 0;
	int32 BoostsFromDrift = 0;
	/** While drifting: seconds with the stick into the corner, against it, and its average position towards the corner (-1..1). */
	float SteerIntoSeconds = 0.f;
	float SteerAgainstSeconds = 0.f;
	float SteerIntoSum = 0.f;
	/** Seconds not drifting, by the caller's FCornerLogStep::Block. */
	float BlockSeconds[MaxBlocks] = {};
	float MaxTightRatio = 0.f;
	float SettledSlipAtMax = 0.f;
	/** Smallest gap to a wall (cm), in the whole corner and while drifting; negative = no wall came within reach. */
	float MinWallGap = -1.f;
	float MinWallGapDrifting = -1.f;
	/** Gap to the nearer wall (cm) in the step a drift ended; negative = no drift ended, or no wall within reach. */
	float WallGapAtDriftEnd = -1.f;
	int32 Touches = 0;
	int32 Overslides = 0;

	/** The Block the driver spent the longest in without drifting. */
	int32 GetMainBlock() const;
};

struct FCornerLog
{
	/** One physics step. Returns the corner the car just left, once, when it lasted long enough to count. */
	TOptional<FCornerRecord> Step(const FCornerLogStep& In);

private:
	bool bActive = false;
	bool bWasDrifting = false;
	float LastWallGap = -1.f;
	FCornerRecord Record;
};
