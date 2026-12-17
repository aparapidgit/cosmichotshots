#include "AI/RaceAIDriverSim.h"

#include "Math/RandomStream.h"
#include "Race/TrackSplineTable.h"

namespace
{
	/** The car drops onto the track and settles before the driver touches anything (s). */
	constexpr double DriverSettleTime = 1.0;

	// Track projection (same idea as the race tracker): search near the last position, whole lap when lost.
	constexpr float LineProjectionWindow = 3000.f;
	// How far before a fork a driver that has chosen its branch starts to plan along it (cm).
	constexpr float BranchPlanAhead = 40000.f;
	// The stretch over which a branch's road length per metre of track distance is measured (cm), and its lowest value.
	constexpr float BranchStretchSpan = 1000.f;
	constexpr float BranchStretchMin = 0.5f;
	constexpr float LineReacquireDistance = 2500.f;

	// Speed planning: look this far ahead for corners, in steps (cm).
	constexpr float BrakeLookaheadMargin = 2000.f;
	constexpr float BrakeLookaheadMax = 30000.f;
	constexpr float BrakeLookaheadStep = 500.f;
	/** Curvature below this is a straight (1 / cm). */
	constexpr float StraightCurvature = 0.00002f;
	/** A short cut's boost starts this far (cm) before the car's side reaches the road's edge. */
	constexpr float ShortcutBoostLead = 150.f;
	/** With this little left in the meter the driver turns back to the road (about half a second of boost to get there). */
	constexpr float ShortcutExitCharge = 0.15f;

	// Aim point (debug display, and which way to turn when backing off): this far ahead on the line (cm, plus speed x time).
	constexpr float AimLookaheadBase = 1200.f;
	constexpr float AimLookaheadTime = 0.45f;
	/** Travelling this far off the wanted direction (degrees): ease off instead of accelerating the wrong way. */
	constexpr float OffLineAngle = 35.f;
	constexpr float OffLineThrottle = 0.4f;

	// Steering. The driver turns as fast as the track turns a moment ahead (speed x time, averaged over
	// a stretch in cm so one kinked sample does not jerk the wheel), and adds a correction: the sideways
	// speed it wants is the distance to its line x gain (1/s), limited to an angle (degrees) off the track
	// direction; the turn rate added is the error in travel direction x gain (1/s).
	constexpr float SteerPreviewTime = 0.25f;
	constexpr float SteerCurvatureSpan = 800.f;
	constexpr float LineErrorGain = 1.2f;
	constexpr float LineMaxApproachAngle = 10.f;
	constexpr float CourseGain = 3.f;
	/** Below this speed (cm/s) the nose, not the direction of travel, says where the car is heading. */
	constexpr float MinCourseSpeed = 500.f;

	// Racing line: the driver positions itself for the average turn of the track from here to this far ahead
	// (cm, plus speed x time), sampled in steps (cm).
	constexpr float LineLookaheadBase = 1500.f;
	constexpr float LineLookaheadTime = 2.f;
	constexpr float LineLookaheadStep = 1000.f;
	// Wall hugging: only where the wall is smooth; a kink is given room.
	// A wall is smooth where the track's turn changes little from one sample (step, cm) to the next, from a
	// little behind the car to speed x time ahead. A jump (a kinked wall, or the start or end of a corner)
	// is given room. Walls of corners sharper than the absolute limit are not hugged at all.
	constexpr float WallHugMaxCurvatureStep = 0.000025f;
	constexpr float WallHugMaxCurvature = 0.00012f;
	constexpr float WallHugLookBehind = 1000.f;
	constexpr float WallHugLookAheadTime = 1.f;
	constexpr float WallHugSampleStep = 1000.f;
	/** The last stretch (cm) towards the wall is closed slowly (cm/s), so the car does not overshoot into it. */
	constexpr float WallHugApproachDistance = 300.f;
	constexpr float WallHugApproachSpeed = 120.f;
	/** Where the wall has a kink the driver stays this much (cm) further away from it than its hugging line. */
	constexpr float WallKinkRoom = 200.f;
	/** A line change slows down on arrival with this deceleration (cm/s^2), never below the minimum speed (cm/s). */
	constexpr float LineChangeDeceleration = 500.f;
	constexpr float LineChangeMinSpeed = 40.f;
	/** In a corner that needs braking the driver cuts to the inside once the track under it turns at least this share of the corner's sharpest turn. */
	constexpr float TightCornerInsideShare = 0.5f;
	/** On the way into such a corner the driver sits this share of the usable half width to the inside of the middle. */
	constexpr float TightCornerEntryShare = 0.2f;
	/** The driver changes sides once the track ahead calls for the other side with at least this share of a full commitment. */
	constexpr float LineSideKeepShare = 0.5f;
	/** Along the wall a steady error in the gap is trimmed out: cm of aim shift per second per cm of error, up to a limit (cm). */
	constexpr float WallHugTrimRate = 0.6f;
	constexpr float WallHugTrimMax = 120.f;

	// Throttle and brake: full brake when this much too fast, full throttle when this much too slow (cm/s).
	constexpr float BrakeBand = 400.f;
	constexpr float ThrottleBand = 150.f;
	/** Below this forward speed the brake is not used (it would turn into reverse). */
	constexpr float MinBrakingSpeed = 300.f;

	// Other cars: react to a slower car this far ahead (cm, plus speed x time) that is within the width (cm) of the line.
	constexpr float AvoidAheadBase = 1500.f;
	constexpr float AvoidAheadTime = 0.8f;
	constexpr float AvoidWidth = 330.f;
	/** Pass with the car centres this far apart sideways (cm). */
	constexpr float AvoidClearance = 420.f;
	/** A car must be at least this much slower (cm/s) before the driver bothers to go around it. */
	constexpr float AvoidMinClosingSpeed = 100.f;
	/** Closer than this (cm) behind a car it cannot get around yet: match its speed. */
	constexpr float TailgateDistance = 900.f;
	/**
	 * The slowest a driver goes behind a car in its way (cm/s): a car that stands on the track (a human who
	 * does not start) has speed 0, and a driver slowed to that could not steer around it; it stood behind it,
	 * backed off and tried again for up to 10 s.
	 */
	constexpr float TailgateMinSpeed = 1100.f;
	/** A car this close ahead (cm) in the same lane (AvoidWidth) is one the driver queues behind. */
	constexpr float QueueAheadDistance = 2000.f;
	/** A pass forced after queueing is kept up this long (s): out of the lane the car ahead no longer counts as a queue. */
	constexpr float ForcePassCommitTime = 3.f;
	/** A forced pass counts as getting somewhere once the gap to the car shrank by this much (cm); it is checked at OvertakeGiveUpTime. */
	constexpr float ForcePassMinGain = 200.f;
	/** An overtaking side is kept for this long (s) after the car to pass is no longer in the way, so the driver does not dither. */
	constexpr float PassCommitTime = 1.f;

	// Cars alongside: a car within this distance along the track (cm) and this far sideways (cm) is beside
	// this one; the driver keeps its centre at least the clearance (cm) away from it.
	constexpr float AlongsideLength = 550.f;
	constexpr float AlongsideWidth = 700.f;
	constexpr float AlongsideClearance = 300.f;
	/** Squeezed between a car and a wall, the driver keeps this gap (cm) to the wall and eases off by this much speed (cm/s) to drop back. */
	constexpr float AlongsideWallGap = 40.f;
	constexpr float AlongsideYieldSpeed = 250.f;
	// Malware race: a boost to catch a car or to get away from the carrier starts with this much in the meter.
	constexpr float MalwareBoostMinCharge = 0.08f;

	// Defending: a car behind within this distance (cm, plus its closing speed x time) that closes in by at
	// least this much (cm/s) is an attacker. The defending line is held this long (s) after the threat is gone.
	constexpr float DefendRangeBase = 1500.f;
	constexpr float DefendRangeTime = 1.5f;
	constexpr float DefendMinClosingSpeed = 150.f;
	constexpr float DefendHoldTime = 1.f;
	/** An attacker already this close sideways (cm) is covered; no move is needed. */
	constexpr float DefendCoveredWidth = 150.f;

	// Stuck: below this speed (cm/s) for the delay (s), reverse for the duration (s).
	constexpr float DriverStuckSpeed = 300.f;
	constexpr float DriverStuckDelay = 1.f;
	constexpr float DriverReverseDuration = 1.2f;

	// Item boxes: look this far ahead (cm, plus speed x time).
	// Track zones: noticed from this far (cm, plus speed x the driver's look-ahead time); driven around with
	// this much room (cm) between the car's side and the zone's edge.
	constexpr float ZoneNoticeBase = 1000.f;
	constexpr float ZoneAvoidMargin = 100.f;
	// Extra room (cm) a driver keeps to a vortex's eye beyond that margin, where the road is wide enough.
	constexpr float ZoneEyeExtraRoom = 200.f;
	/** A driver aims this far (cm) inside the edge of a hole in a wall, not at the edge itself. */
	constexpr float GateMargin = 40.f;
	/** Of the sideways distance the line could move before a zone starts, the driver counts on this share (the car lags its line). */
	constexpr float ZoneReachableShare = 0.7f;
	/** A way around a zone counts only when it leaves this much (cm) between the car's line and the usable edge of the track. */
	constexpr float ZonePassageWallRoom = 150.f;
	/** A zone that is boosted through: the boost starts this long (s) before its edge, with at least this much in the meter. */
	/** A puddle or rock keeps a driver with a car alongside on its side from this long (s) before it. */
	constexpr float ZoneCapLeadTime = 1.5f;
	/** Slowing down for something solid it cannot get round in time, a driver never goes below this (cm/s). */
	constexpr float SolidMinSpeed = 1100.f;
	constexpr float ZoneBoostLeadTime = 0.4f;
	constexpr float ZoneBoostMinCharge = 0.1f;
	/** A boost on a clear straight starts with at least this much in the meter above the reserve (so it is not cut at once). */
	constexpr float BoostStraightSurplus = 0.15f;
	/** A boost out of a corner starts within this long (s) after the drift ended. */
	constexpr float BoostExitWindow = 0.8f;
	/** A car behind is closing in when it is this much faster (cm/s). */
	constexpr float BoostDefendMinClosing = 100.f;

	constexpr float BoxSeekBase = 2000.f;
	constexpr float BoxSeekTime = 2.5f;
	/** A car ahead within this sideways distance (cm) of a box is expected to collect it. */
	constexpr float BoxClaimWidth = 350.f;

	// Drift.
	/** The corner the drift button reacts to lies speed x this time ahead (s). */
	constexpr float DriftLookaheadTime = 0.25f;
	/** A running drift is kept while the corner is at least this share of the starting sharpness. */
	constexpr float DriftKeepCurvatureShare = 0.75f;
	/** Degrees of slide past the driver's limit that push the steering fully against the drift. */
	constexpr float DriftSlipCorrectionBand = 5.f;
	/** This close (degrees) to the car's critical angle the drift button is let go. */
	constexpr float DriftCriticalMargin = 3.f;
	/** Share of the stick slide's outward push the driver counts on to drift gentler corners (brake trigger drift).
	 * 0: at 0.5 Hard crashed in the corners of Track_Corners (the push also throws the car at the outside wall). */
	constexpr float DriftSlideReliefShare = 0.f;

	// Mistakes: one roll per stretch of track of this length (cm), keyed by driver seed, lap and stretch.
	constexpr float MistakeStretchLength = 20000.f;
	constexpr int32 MistakeStretchesPerLapKey = 1000;
	constexpr int32 MistakeKinds = 3;
	/** No mistakes in the first seconds of the race (s of the car's own simulation time). */
	constexpr double MistakeFreeStartTime = 6.0;

	// Boost.
	/** The track this far ahead (speed x time, in steps of cm) must be gentle enough for the driver to boost. */
	constexpr float BoostLookaheadTime = 2.f;
	constexpr float BoostLookaheadStep = 1000.f;
	/** Boost only with this much speed (cm/s) in hand before the next hazard would need braking. */
	constexpr float BoostHazardMargin = 300.f;
	/** Travelling within this angle (degrees) of the wanted direction before boosting. */
	constexpr float BoostMaxAimAngle = 8.f;
	/** A running boost is kept until the meter is this low. */
	constexpr float BoostStopCharge = 0.02f;
}

float FRaceAIDriverParams::GetYawRateAtSpeed(float Speed) const
{
	if (SteeringBySpeed.Num() < 2 || TopSpeed <= UE_KINDA_SMALL_NUMBER)
	{
		return FullYawRate;
	}
	// The same lookup the car's own physics does (FHoverSimParams::GetSteeringMultiplier).
	const float Position = FMath::Clamp(FMath::Abs(Speed) / TopSpeed / SteeringSampleRange, 0.f, 1.f) * (SteeringBySpeed.Num() - 1);
	const int32 Index = FMath::Min(FMath::FloorToInt32(Position), SteeringBySpeed.Num() - 2);
	return FullYawRate * FMath::Lerp(SteeringBySpeed[Index], SteeringBySpeed[Index + 1], Position - Index);
}

namespace
{
	/**
	 * Fastest speed (cm/s) at which the car can still turn a corner of this curvature with the given share of
	 * its steering lock. The lock's turn rate depends on the speed itself, so it is found in a few rounds.
	 */
	float SteeringLimitedSpeed(const FRaceAIDriverParams& Params, float Curvature, float TopSpeed)
	{
		constexpr int32 Rounds = 4;
		float Speed = TopSpeed;
		for (int32 Round = 0; Round < Rounds; ++Round)
		{
			Speed = FMath::Min(Params.CornerSteeringShare * Params.GetYawRateAtSpeed(Speed) / Curvature, TopSpeed);
		}
		return Speed;
	}
}

FVehicleInputState FRaceAIDriverSim::Step(const FTrackSplineTable& Track, const FRaceAIDriverParams& Params,
	const FRaceAIDriverInput& Input, FRaceAIDriverState& State)
{
	FVehicleInputState Out;
	if (!Track.IsValid())
	{
		return Out;
	}

	const FTrackProjection Projection = State.TrackDistance < 0.f
		? Track.Project(Input.Location)
		: Track.ProjectNear(Input.Location, State.TrackDistance, LineProjectionWindow, LineReacquireDistance, State.Line);
	State.TrackDistance = Projection.Distance;
	State.LateralOffset = Projection.LateralOffset;
	State.Line = Projection.Line;

	// --- Branches. The driver plans along the line it is on; before a fork whose branch it has chosen it plans
	// along that branch (its corners, its width), until it is on it or has driven past the place to turn in.
	// On a track without branches every question below goes to the main line, as before.
	int32 DriveLine = State.Line;
	if (DriveLine == 0 && Params.BranchChoice > 0)
	{
		if (const FTrackBranchLine* Wanted = Track.GetBranch(Params.BranchChoice))
		{
			const float PastFork = Track.WrappedDelta(Wanted->MainStart, Projection.Distance);
			if (PastFork > -BranchPlanAhead && PastFork < Wanted->JunctionLength)
			{
				DriveLine = Params.BranchChoice;
			}
		}
	}
	State.DriveLine = DriveLine;
	const auto LineAt = [&Track, DriveLine](float AtDistance)
	{
		return DriveLine != 0 && Track.IsOnBranch(Track.WrapDistance(AtDistance), DriveLine) ? DriveLine : 0;
	};
	const auto CurvatureAt = [&Track, &LineAt](float AtDistance) { return Track.GetCurvatureAtDistance(AtDistance, LineAt(AtDistance)); };
	const auto FrameAt = [&Track, &LineAt](float AtDistance) { return Track.GetFrameAtDistance(AtDistance, LineAt(AtDistance)); };
	// Turning in at a fork the car still counts as on the main road (until it has left it through the opening):
	// its sideways offset is then taken from the branch it is driving for, as everything below is planned along it.
	float DriveLateral = Projection.LateralOffset;
	if (DriveLine != State.Line && LineAt(Projection.Distance) != 0)
	{
		const FTrackFrame BranchFrame = FrameAt(Projection.Distance);
		DriveLateral = static_cast<float>(FVector::DotProduct(Input.Location - BranchFrame.Location, BranchFrame.Right));
	}
	// A branch's length is laid onto the stretch of main road it replaces, so on a shorter branch a metre of
	// track distance is less than a metre of road: braking distances are counted in road metres.
	float RoadPerDistance = 1.f;
	if (LineAt(Projection.Distance) != 0 && LineAt(Projection.Distance + BranchStretchSpan) != 0)
	{
		RoadPerDistance = FMath::Clamp(static_cast<float>(FVector::Dist(FrameAt(Projection.Distance + BranchStretchSpan).Location,
			FrameAt(Projection.Distance).Location)) / BranchStretchSpan, BranchStretchMin, 1.f);
	}

	if (Input.ElapsedSimTime < DriverSettleTime)
	{
		State.Mode = ERaceAIDriverMode::Waiting;
		State.TargetLateral = Projection.LateralOffset;
		return Out;
	}

	const float Distance = State.TrackDistance;
	const float Speed = static_cast<float>(Input.Velocity.Size());
	const float ForwardSpeed = static_cast<float>(FVector::DotProduct(Input.Velocity, Input.Rotation.GetForwardVector()));

	// --- Mistakes: on entering a new stretch of track, roll once whether this driver slips up on it.
	// The roll depends only on the driver's seed, the lap and the stretch, never on time or frame rate.
	const int32 Stretch = Input.Lap * MistakeStretchesPerLapKey + FMath::FloorToInt32(Distance / MistakeStretchLength);
	if (Stretch != State.MistakeStretch)
	{
		State.MistakeStretch = Stretch;
		State.Mistake = ERaceAIMistake::None;
		FRandomStream Roll(static_cast<int32>(HashCombineFast(::GetTypeHash(Params.MistakeSeed), ::GetTypeHash(Stretch))));
		if (Input.ElapsedSimTime > MistakeFreeStartTime && Roll.FRand() < Params.MistakeChance)
		{
			State.Mistake = static_cast<ERaceAIMistake>(1 + Roll.RandRange(0, MistakeKinds - 1));
			State.MistakeLiftRemaining = State.Mistake == ERaceAIMistake::Lift ? Params.MistakeLiftTime : 0.f;
			++State.MistakeCount;
		}
	}
	State.MistakeLiftRemaining = FMath::Max(State.MistakeLiftRemaining - Input.DeltaTime, 0.f);

	// --- Speed. The cruise speed is what the driver aims for on a straight; a running boost raises it to
	// the boost's top speed (otherwise the driver would brake against its own boost). The hazard speed is
	// the fastest speed from which every corner ahead can still be reached by braking: only that, and a
	// car in the way, is worth braking for.
	const float CruiseSpeed = Params.TopSpeed * Params.TopSpeedFactor;
	const bool bBoostRunning = State.bBoostHeld && Input.bBoosting;
	// A free boost runs without the button: the driver uses its speed too instead of braking against it.
	const float TopTarget = bBoostRunning || Input.bJetBoosting ? FMath::Max(Params.BoostTopSpeed, CruiseSpeed) : CruiseSpeed;
	const float BrakeLookahead = FMath::Min(Speed * Speed / (2.f * Params.PlannedBraking) + BrakeLookaheadMargin, BrakeLookaheadMax);
	float HazardSpeed = TNumericLimits<float>::Max();
	const bool bDriftsCorners = Params.bUseDrift && Params.bDriftWithoutBraking && Speed >= Params.DriftMinSpeed;
	const bool bInDriftCorner = FMath::Abs(CurvatureAt(Distance)) >= Params.DriftMinCurvature;
	// The turn rate a corner must ask for before this driver starts a drift in it (see the drift decision below).
	const float DriftEntryYawRate = Params.DriftMinTurn * Params.DriftYawMultiplier * Params.GetYawRateAtSpeed(ForwardSpeed) * Params.DriftTightnessMargin;
	for (float Ahead = 0.f; Ahead <= BrakeLookahead; Ahead += BrakeLookaheadStep)
	{
		const float Curvature = FMath::Abs(CurvatureAt(Distance + Ahead));
		if (Curvature < StraightCurvature)
		{
			continue;
		}
		// Two limits on the corner's speed: the sideways acceleration the driver dares, and how tightly the
		// car can steer at speed (what makes a hairpin a braking corner).
		// A corner the driver drifts is not braked for: the drift carries the car round at speed (how a human
		// drives it). In the corner already and not drifting (it let go, or never got the drift started): brake.
		if (bDriftsCorners && (State.DriftHeld != 0.f || !bInDriftCorner) && Curvature >= Params.DriftMinCurvature && Speed * Curvature >= DriftEntryYawRate)
		{
			// (Unless it is tighter than a drift can turn at full speed: then down to the speed its radius allows.)
			if (Params.DriftBrakeRadius > 0.f && Curvature * Params.DriftBrakeRadius > 1.f)
			{
				const float DriftSpeed = CruiseSpeed / (Curvature * Params.DriftBrakeRadius);
				HazardSpeed = FMath::Min(HazardSpeed, FMath::Sqrt(DriftSpeed * DriftSpeed + 2.f * Params.PlannedBraking * Ahead * RoadPerDistance));
			}
			continue;
		}
		const float CornerSpeed = FMath::Min(FMath::Sqrt(Params.CornerAcceleration / Curvature), SteeringLimitedSpeed(Params, Curvature, TopTarget));
		HazardSpeed = FMath::Min(HazardSpeed, FMath::Sqrt(CornerSpeed * CornerSpeed + 2.f * Params.PlannedBraking * Ahead * RoadPerDistance));
	}

	// --- Line: towards the inside of the corner ahead (right-hand turn = positive curvature = right side).
	const float LineLookahead = LineLookaheadBase + Speed * LineLookaheadTime;
	float CurvatureSum = 0.f;
	float SharpestSigned = 0.f;
	int32 CurvatureSamples = 0;
	for (float Ahead = 0.f; Ahead <= LineLookahead; Ahead += LineLookaheadStep, ++CurvatureSamples)
	{
		const float Curvature = CurvatureAt(Distance + Ahead);
		CurvatureSum += Curvature;
		if (FMath::Abs(Curvature) > FMath::Abs(SharpestSigned))
		{
			SharpestSigned = Curvature;
		}
	}
	// A driver that hugs walls stays committed to the side of the last corner (also down the straight that
	// follows) until the track ahead clearly calls for the other side, or for more of this one.
	const float InsideNow = FMath::Clamp(CurvatureSum / (CurvatureSamples * Params.ApexFullCurvature), -1.f, 1.f);
	const bool bOtherSide = InsideNow * State.LineSide < 0.f && FMath::Abs(InsideNow) >= LineSideKeepShare;
	if (Params.WallHugClearance <= 0.f || bOtherSide || InsideNow * State.LineSide >= FMath::Square(State.LineSide))
	{
		State.LineSide = InsideNow;
	}
	const float InsideAmount = State.LineSide;
	float DesiredLateral = InsideAmount * Params.ApexOffset + Params.PersonalOffset;

	// Fully committed to the inside: a driver that dares goes right up to the wall, with more room where the wall has a kink.
	const float HugSide = InsideAmount > 0.f ? 1.f : -1.f;
	const float HugLateral = HugSide * FMath::Max(Params.TrackHalfWidth - Params.BodyHalfWidth - Params.WallHugClearance, 0.f);
	const bool bAtWall = Params.WallHugClearance > 0.f && FMath::Abs(InsideAmount) >= 1.f;
	bool bSmoothWall = true;
	if (bAtWall)
	{
		float PreviousCurvature = CurvatureAt(Distance - WallHugLookBehind);
		for (float Ahead = -WallHugLookBehind + WallHugSampleStep; Ahead <= Speed * WallHugLookAheadTime && bSmoothWall; Ahead += WallHugSampleStep)
		{
			const float Curvature = CurvatureAt(Distance + Ahead);
			bSmoothWall = FMath::Abs(Curvature - PreviousCurvature) <= WallHugMaxCurvatureStep && FMath::Abs(Curvature) <= WallHugMaxCurvature;
			PreviousCurvature = Curvature;
		}
	}
	bool bHug = bAtWall && bSmoothWall && State.Mistake != ERaceAIMistake::Wide;
	if (bAtWall)
	{
		DesiredLateral = bHug ? HugLateral : HugLateral - HugSide * WallKinkRoom;
	}
	// A corner too tight to steer round at cruise speed pushes the car wide whatever the driver does, so it
	// needs room on the OUTSIDE: the driver comes in a little inside of the middle and aims for the inside
	// once it is in the corner. (Coming in from the outside ends on the outside wall.)
	const float HereCurvature = CurvatureAt(Distance);
	const bool bTightAhead = FMath::Abs(SharpestSigned) > StraightCurvature
		&& SteeringLimitedSpeed(Params, FMath::Abs(SharpestSigned), CruiseSpeed) < CruiseSpeed;
	if (bTightAhead)
	{
		const float CornerSide = SharpestSigned > 0.f ? 1.f : -1.f;
		const bool bInCorner = HereCurvature * CornerSide >= FMath::Abs(SharpestSigned) * TightCornerInsideShare;
		const float InsideOffset = FMath::Min(Params.ApexOffset, Params.UsableHalfWidth);
		DesiredLateral = CornerSide * (bInCorner ? InsideOffset : Params.UsableHalfWidth * TightCornerEntryShare);
		State.LineSide = CornerSide;
		bHug = false;
	}
	if (State.Mistake == ERaceAIMistake::Wide)
	{
		// Mistake: misses the inside and runs wide.
		DesiredLateral -= HugSide * Params.MistakeWideOffset;
	}

	// --- Item boxes: with a row of boxes coming up, line up for the box nearest to this line.
	const float BoxRange = BoxSeekBase + Speed * BoxSeekTime;
	float BestBoxSideways = Params.ItemBoxMaxSidestep;
	float BoxLateral = DesiredLateral;
	for (const FRaceAIBoxSpot& Box : Input.Boxes)
	{
		const float Ahead = Track.WrappedDelta(Distance, Box.TrackDistance);
		const float Sideways = FMath::Abs(Box.LateralOffset - DesiredLateral);
		if (!Box.bActive || Ahead <= 0.f || Ahead >= BoxRange || Sideways >= BestBoxSideways)
		{
			continue;
		}

		// A car between here and the box that is lined up with it will take it first: pick another box of the row.
		bool bClaimed = false;
		for (const FRaceAIOtherCar& Other : Input.Others)
		{
			const float OtherAhead = Track.WrappedDelta(Distance, Other.TrackDistance);
			bClaimed |= OtherAhead > 0.f && OtherAhead < Ahead && FMath::Abs(Other.LateralOffset - Box.LateralOffset) < BoxClaimWidth;
		}
		if (!bClaimed)
		{
			BestBoxSideways = Sideways;
			BoxLateral = Box.LateralOffset;
			bHug = false;
		}
	}
	DesiredLateral = BoxLateral;

	// --- Track zones the driver has noticed (how far ahead it looks is its difficulty).
	State.bAvoidingZone = false;
	State.bSeekingZone = false;
	bool bBoostThroughZone = false;
	const float ZoneRange = ZoneNoticeBase + Speed * Params.ZoneLookAheadTime;
	// A zone counts from the moment its near edge is in range until its far edge is behind the car.
	const float SolidRange = FMath::Max(ZoneRange, ZoneNoticeBase + Speed * Params.SolidLookAheadTime);
	const auto IsZoneAhead = [&Track, Distance, ZoneRange, SolidRange](const FRaceAIZoneSpot& Zone, float& OutEntryAhead)
	{
		const float CentreAhead = Track.WrappedDelta(Distance, Zone.TrackDistance);
		OutEntryAhead = CentreAhead - Zone.HalfLength;
		return CentreAhead + Zone.HalfLength > 0.f && OutEntryAhead < (Zone.bSeenEarly ? SolidRange : ZoneRange);
	};
	// Harmful zones on the wanted line: go around on the side the car is on already, if that side has room
	// (else the other side). A zone that cannot be driven around is driven through. Called again after the
	// driver has reacted to other cars: a pass or a defence must not end in a zone either.
	// Where the line may not go because slow ground or a rock the driver goes around lies there: a car
	// alongside must not squeeze the driver into it (the driver drops back instead, as at a wall).
	float ZoneCapMin = -TNumericLimits<float>::Max();
	float ZoneCapMax = TNumericLimits<float>::Max();
	const auto AvoidZones = [&]()
	{
		ZoneCapMin = -TNumericLimits<float>::Max();
		ZoneCapMax = TNumericLimits<float>::Max();
		if (Params.ZoneLookAheadTime <= 0.f)
		{
			return;
		}
		// The nearest harmful thing ahead: its two edges and how far ahead it starts (whether or not the line
		// has to move for it: a line that is clear of it already must stay clear).
		float NearLeft = 0.f;
		float NearRight = 0.f;
		float NearEntry = TNumericLimits<float>::Max();
		for (const FRaceAIZoneSpot& Zone : Input.Zones)
		{
			float EntryAhead = 0.f;
			if (Zone.Kind == ERaceAIZoneKind::Avoid && IsZoneAhead(Zone, EntryAhead) && EntryAhead < NearEntry)
			{
				const float Reach = Zone.HalfWidth + (Zone.bCentreOnly ? 0.f : Params.BodyHalfWidth) + ZoneAvoidMargin;
				NearEntry = EntryAhead;
				NearLeft = Zone.LateralOffset - Reach;
				NearRight = Zone.LateralOffset + Reach;
			}
		}
		for (const FRaceAIZoneSpot& Zone : Input.Zones)
		{
			float EntryAhead = 0.f;
			const float Reach = Zone.HalfWidth + (Zone.bCentreOnly ? 0.f : Params.BodyHalfWidth) + ZoneAvoidMargin;
			if (Zone.Kind != ERaceAIZoneKind::Avoid || !IsZoneAhead(Zone, EntryAhead) || FMath::Abs(DesiredLateral - Zone.LateralOffset) >= Reach)
			{
				continue;
			}
			const float LeftOfZone = Zone.LateralOffset - Reach;
			const float RightOfZone = Zone.LateralOffset + Reach;
			// A side is open when the car is clear of the zone on that side already, or can get there before
			// the zone starts without moving further than this driver is willing to. What counts is where the
			// CAR is, not where its line wants to be: a line on the far side of the zone would lead across it.
			const float TimeToZone = FMath::Max(EntryAhead, 0.f) / FMath::Max(Speed, 1.f);
			const float ReachableMove = Params.LineChangeSpeed * TimeToZone * ZoneReachableShare;
			const float MoveLimit = Zone.bSeenEarly ? ReachableMove : FMath::Min(Params.ZoneMaxSidestep, ReachableMove);
			const float MoveLeft = FMath::Max(DriveLateral - LeftOfZone, 0.f);
			const float MoveRight = FMath::Max(RightOfZone - DriveLateral, 0.f);
			// Going around must not end at a wall: a passage counts only with room left between it and the wall.
			const float PassageLimit = FMath::Max(Params.UsableHalfWidth - ZonePassageWallRoom, 0.f);
			const bool bLeftFits = LeftOfZone >= -PassageLimit && MoveLeft <= MoveLimit + Zone.SpareRoom;
			const bool bRightFits = RightOfZone <= PassageLimit && MoveRight <= MoveLimit + Zone.SpareRoom;
			const float LineBefore = DesiredLateral;
			if (!bLeftFits && !bRightFits && Zone.bSolid)
			{
				// Something solid that the car does not get round in time: it still goes round, on the side that
				// has a passage and needs the smaller move, and slows down so far that the move fits.
				const bool bLeftPassage = LeftOfZone >= -PassageLimit;
				const bool bRightPassage = RightOfZone <= PassageLimit;
				const bool bSolidLeft = bLeftPassage && (!bRightPassage || MoveLeft <= MoveRight);
				if (bLeftPassage || bRightPassage)
				{
					const float Move = bSolidLeft ? MoveLeft : MoveRight;
					DesiredLateral = bSolidLeft ? FMath::Min(DesiredLateral, LeftOfZone) : FMath::Max(DesiredLateral, RightOfZone);
					const float MoveTime = Move / FMath::Max(Params.LineChangeSpeed * ZoneReachableShare, 1.f);
					if (EntryAhead > 0.f && MoveTime > UE_SMALL_NUMBER)
					{
						HazardSpeed = FMath::Min(HazardSpeed, FMath::Max(EntryAhead / MoveTime, SolidMinSpeed));
					}
					bHug = false;
					State.bAvoidingZone = true;
				}
				continue;
			}
			if (!bLeftFits && !bRightFits)
			{
				// No way around. A dust vortex is powered through with the boost, started a moment before it.
				bBoostThroughZone |= Zone.bBoostThrough && EntryAhead <= Speed * ZoneBoostLeadTime;
				// A zone that is weaker further from its centre (a pull): move away from the centre as far as
				// this driver can, towards the side with more track, and never along the wall it pulls towards.
				if (Zone.bWeakerFurtherOut)
				{
					// (A thing that catches a car by its centre only, a vortex's eye: away on the side the car is on
					// already, never across the eye, and as near the wall as this driver ever goes.)
					const float Away = Zone.bCentreOnly ? (DriveLateral >= Zone.LateralOffset ? 1.f : -1.f) : (Zone.LateralOffset >= 0.f ? -1.f : 1.f);
					const float AwayLimit = Zone.bCentreOnly ? Params.UsableHalfWidth : PassageLimit;
					DesiredLateral = FMath::Clamp(DriveLateral + Away * MoveLimit, -AwayLimit, AwayLimit);
					bHug = false;
					State.bAvoidingZone = true;
				}
				continue;
			}
			// The side that needs the smaller move; the line stays on that side of the zone until it is passed.
			const bool bGoLeft = bLeftFits && (!bRightFits || MoveLeft <= MoveRight);
			DesiredLateral = bGoLeft ? FMath::Min(DesiredLateral, LeftOfZone) : FMath::Max(DesiredLateral, RightOfZone);
			if (Zone.bCentreOnly && Zone.bWeakerFurtherOut)
			{
				// A vortex's eye pulls the car in and the car is never exactly on its line: more room than the
				// eye's edge, as far as the road gives it.
				const float Wide = FMath::Min(Reach + ZoneEyeExtraRoom, FMath::Max(Params.UsableHalfWidth, Reach));
				DesiredLateral = bGoLeft ? FMath::Min(DesiredLateral, Zone.LateralOffset - Wide) : FMath::Max(DesiredLateral, Zone.LateralOffset + Wide);
			}
			// A thing seen from far off must not take the line back into a nearer one (a puddle on the left
			// 100 m after one on the right): the nearer one is dealt with first, the far one after it.
			if (Zone.bSeenEarly && EntryAhead > NearEntry && DesiredLateral > NearLeft && DesiredLateral < NearRight)
			{
				DesiredLateral = LineBefore;
				continue;
			}
			if (Zone.bSeenEarly && EntryAhead < Speed * ZoneCapLeadTime)
			{
				// (The spare room is the driver's own: with a car alongside it may be used up.)
				if (bGoLeft)
				{
					ZoneCapMax = FMath::Min(ZoneCapMax, LeftOfZone + Zone.SpareRoom);
				}
				else
				{
					ZoneCapMin = FMath::Max(ZoneCapMin, RightOfZone - Zone.SpareRoom);
				}
			}
			// (A line that was clear of the zone already is left as it was, wall hugging included.)
			bHug = bHug && DesiredLateral == LineBefore;
			State.bAvoidingZone = true;
		}

		// A wall with holes ahead: the line goes through the hole that needs the smallest move from where the car is.
		for (const FRaceAIGate& Gate : Input.Gates)
		{
			const float Ahead = Track.WrappedDelta(Distance, Gate.TrackDistance);
			if (Ahead <= 0.f || Ahead >= ZoneRange)
			{
				continue;
			}
			float BestMove = TNumericLimits<float>::Max();
			float BestLateral = DesiredLateral;
			for (const FRaceAIGate::FHole& Hole : Gate.Holes)
			{
				const float Room = FMath::Max(Hole.HalfRoom - GateMargin, 0.f);
				const float Through = FMath::Clamp(DesiredLateral, Hole.Centre - Room, Hole.Centre + Room);
				const float Move = FMath::Abs(Through - DriveLateral);
				if (FMath::Abs(Through) <= Params.UsableHalfWidth && Move < BestMove)
				{
					BestMove = Move;
					BestLateral = Through;
				}
			}
			if (BestLateral != DesiredLateral)
			{
				DesiredLateral = BestLateral;
				bHug = false;
				State.bAvoidingZone = true;
			}
		}
	};
	if (Params.ZoneLookAheadTime > 0.f)
	{
		// Helpful zones: line up for the nearest one that is close enough to this line.
		float NearestSeek = ZoneRange;
		float SeekLateral = DesiredLateral;
		for (const FRaceAIZoneSpot& Zone : Input.Zones)
		{
			float EntryAhead = 0.f;
			if (Zone.Kind != ERaceAIZoneKind::Seek || !IsZoneAhead(Zone, EntryAhead) || EntryAhead >= NearestSeek)
			{
				continue;
			}
			// The point of the zone nearest to the line, a body's half width inside its edge.
			const float Inner = FMath::Max(Zone.HalfWidth - Params.BodyHalfWidth, 0.f);
			const float Nearest = FMath::Clamp(DesiredLateral, Zone.LateralOffset - Inner, Zone.LateralOffset + Inner);
			if (FMath::Abs(Nearest - DesiredLateral) <= Params.ZoneMaxSidestep && FMath::Abs(Nearest) <= Params.UsableHalfWidth)
			{
				NearestSeek = EntryAhead;
				SeekLateral = Nearest;
				State.bSeekingZone = true;
			}
		}
		if (State.bSeekingZone)
		{
			bHug = bHug && SeekLateral == DesiredLateral;
			DesiredLateral = SeekLateral;
		}
	}
	AvoidZones();

	State.Mode = Speed > HazardSpeed ? ERaceAIDriverMode::Braking : ERaceAIDriverMode::Driving;

	// --- Slipstream: on a gentle stretch, tuck in behind the nearest car ahead to ride its wake. Off in every
	// difficulty: tucking in (even with a pull-out-and-pass once the wake was built) made the drivers queue up and
	// overtake far less. Using a wake well needs a rework of overtaking and defending first.
	State.bSeekingSlipstream = false;
	if (Params.SlipstreamSeek > 0.f && Params.SlipstreamSeekRange > 0.f)
	{
		const bool bGentle = FMath::Abs(CurvatureAt(Distance)) <= Params.BoostMaxCurvature
			&& FMath::Abs(CurvatureAt(Distance + Params.SlipstreamSeekRange)) <= Params.BoostMaxCurvature;
		const FRaceAIOtherCar* Leader = nullptr;
		float LeaderAhead = Params.SlipstreamSeekRange;
		for (const FRaceAIOtherCar& Other : Input.Others)
		{
			const float Ahead = Track.WrappedDelta(Distance, Other.TrackDistance);
			if (Ahead > 0.f && Ahead < LeaderAhead)
			{
				Leader = &Other;
				LeaderAhead = Ahead;
			}
		}
		if (bGentle && Leader)
		{
			DesiredLateral = FMath::Lerp(DesiredLateral, Leader->LateralOffset, Params.SlipstreamSeek);
			bHug = false;
			State.bSeekingSlipstream = true;
		}
	}

	// --- Queue: right behind a car in the same lane. Stuck there long enough, the driver passes it even when
	// that car is not slower: out of its wake the car behind runs on its own pace (and its slipstream).
	// The pass needs something to pass with (boost in the meter, or the wake), and the driver stays in the
	// wake until it is close; a pass that gets nowhere is given up early.
	int32 QueuedBehind = INDEX_NONE;
	float QueuedGap = QueueAheadDistance;
	for (int32 Index = 0; Index < Input.Others.Num(); ++Index)
	{
		const FRaceAIOtherCar& Other = Input.Others[Index];
		const float Ahead = Track.WrappedDelta(Distance, Other.TrackDistance);
		if (Ahead > 0.f && Ahead < QueuedGap && FMath::Abs(Other.LateralOffset - DriveLateral) < AvoidWidth)
		{
			QueuedBehind = Index;
			QueuedGap = Ahead;
		}
	}
	const bool bQueued = QueuedBehind != INDEX_NONE;
	State.QueueTime = bQueued ? State.QueueTime + Input.DeltaTime : 0.f;
	const bool bCanPass = Input.BoostCharge >= Params.OvertakeMinCharge
		|| (Params.OvertakeMinSlipstream > 0.f && Input.SlipstreamLevel >= Params.OvertakeMinSlipstream);
	const bool bCloseEnough = Params.OvertakePullOutGap <= 0.f || QueuedGap <= Params.OvertakePullOutGap;
	// Where a boost could not run (braking for a corner, or a corner too tight to boost through coming up)
	// there is nothing to pass with either. Only asked for when the pass needs boost.
	const auto IsGentleAhead = [&CurvatureAt, &Params, Distance, Speed]()
	{
		const float BoostLookahead = Speed * BoostLookaheadTime;
		for (float Ahead = 0.f; Ahead <= BoostLookahead; Ahead += BoostLookaheadStep)
		{
			if (FMath::Abs(CurvatureAt(Distance + Ahead)) > Params.BoostMaxCurvature)
			{
				return false;
			}
		}
		return true;
	};
	const bool bBoostCanRun = Params.OvertakeMinCharge <= 0.f || (Speed + BoostHazardMargin <= HazardSpeed && IsGentleAhead());
	if (Params.OvertakePatience > 0.f && State.QueueTime >= Params.OvertakePatience && bCanPass && bCloseEnough && bBoostCanRun)
	{
		State.ForcePassRemaining = ForcePassCommitTime;
		State.QueueTime = 0.f;
		State.ForcePassTarget = QueuedBehind;
		State.ForcePassStartGap = QueuedGap;
		State.ForcePassTime = 0.f;
	}
	else if (State.ForcePassRemaining > 0.f)
	{
		State.ForcePassRemaining = FMath::Max(State.ForcePassRemaining - Input.DeltaTime, 0.f);
		const float PreviousTime = State.ForcePassTime;
		State.ForcePassTime += Input.DeltaTime;
		// Checked once, as the give-up time passes.
		if (Params.OvertakeGiveUpTime > 0.f && PreviousTime < Params.OvertakeGiveUpTime && State.ForcePassTime >= Params.OvertakeGiveUpTime
			&& Input.Others.IsValidIndex(State.ForcePassTarget)
			&& Track.WrappedDelta(Distance, Input.Others[State.ForcePassTarget].TrackDistance) > State.ForcePassStartGap - ForcePassMinGain)
		{
			State.ForcePassRemaining = 0.f;
		}
	}
	const bool bForcePass = State.ForcePassRemaining > 0.f;

	// --- Other cars: the nearest slower car ahead that sits on this line (any car ahead on it when forcing a pass).
	const float AvoidRange = AvoidAheadBase + Speed * AvoidAheadTime;
	// Malware race: carrying the Malware, the driver goes for the nearest car ahead (or alongside) that can take
	// it, and drives into it: that car is neither driven around nor kept clear of.
	// The nearest such car counts, ahead or behind: one behind is waited for by slowing down.
	const FRaceAIOtherCar* ChaseCar = nullptr;
	float ChaseAhead = 0.f;
	if (Input.bCarriesMalware && Params.MalwareChaseRange > 0.f)
	{
		const float BehindRange = FMath::Max(Params.MalwareBrakeRange, AlongsideLength);
		float Nearest = TNumericLimits<float>::Max();
		for (const FRaceAIOtherCar& Other : Input.Others)
		{
			const float Ahead = Track.WrappedDelta(Distance, Other.TrackDistance);
			if (Other.bCanTakeMalware && Ahead > -BehindRange && Ahead < Params.MalwareChaseRange && FMath::Abs(Ahead) < Nearest)
			{
				ChaseCar = &Other;
				ChaseAhead = Ahead;
				Nearest = FMath::Abs(Ahead);
			}
		}
		if (ChaseCar && ChaseAhead < -AlongsideLength && Params.MalwareBrakeRange > 0.f)
		{
			// It is behind: brake until it arrives.
			HazardSpeed = FMath::Min(HazardSpeed, FMath::Max(ChaseCar->Speed - Params.MalwareBrakeSpeedDrop, Params.MalwareBrakeMinSpeed));
		}
	}
	// A running ram ability (Rokka): the rival it names is driven into the same way. The free boost is
	// already running, so the driver does not press its own.
	bool bRamChase = false;
	if (!ChaseCar && Input.RamTargetRacerId != INDEX_NONE)
	{
		for (const FRaceAIOtherCar& Other : Input.Others)
		{
			if (Other.RacerId == Input.RamTargetRacerId)
			{
				ChaseCar = &Other;
				ChaseAhead = Track.WrappedDelta(Distance, Other.TrackDistance);
				bRamChase = true;
			}
		}
	}
	// Malware race: the carrier is close behind this car: get away from it.
	bool bFleeMalware = false;
	if (Params.MalwareFleeRange > 0.f)
	{
		for (const FRaceAIOtherCar& Other : Input.Others)
		{
			const float Ahead = Track.WrappedDelta(Distance, Other.TrackDistance);
			bFleeMalware = bFleeMalware || (Other.bMalware && Ahead < 0.f && -Ahead < Params.MalwareFleeRange);
		}
	}

	const FRaceAIOtherCar* Blocker = nullptr;
	float BlockerAhead = AvoidRange;
	for (const FRaceAIOtherCar& Other : Input.Others)
	{
		const float Ahead = Track.WrappedDelta(Distance, Other.TrackDistance);
		if (&Other == ChaseCar)
		{
			continue;
		}
		if (Ahead <= 0.f || Ahead >= BlockerAhead || (!bForcePass && Other.Speed > Speed - AvoidMinClosingSpeed))
		{
			continue;
		}
		if (FMath::Abs(Other.LateralOffset - DesiredLateral) < AvoidWidth || FMath::Abs(Other.LateralOffset - DriveLateral) < AvoidWidth)
		{
			Blocker = &Other;
			BlockerAhead = Ahead;
		}
	}
	if (Blocker)
	{
		// Pick a side once and stay with it: the inside of the corner ahead if this driver is aggressive
		// enough and there is room, otherwise the side with more room.
		const float RoomRight = Params.UsableHalfWidth - Blocker->LateralOffset;
		const float RoomLeft = Params.UsableHalfWidth + Blocker->LateralOffset;
		if (State.PassSide == 0.f)
		{
			const float InsideRoom = HugSide > 0.f ? RoomRight : RoomLeft;
			const bool bTakeInside = FMath::Abs(InsideAmount) >= Params.InsidePassShare && Params.InsidePassShare < 1.f && InsideRoom >= AvoidClearance;
			State.PassSide = bTakeInside ? HugSide : (RoomRight >= RoomLeft ? 1.f : -1.f);
		}
		if ((State.PassSide > 0.f ? RoomRight : RoomLeft) < AvoidClearance)
		{
			// No room on the chosen side after all (the car ahead moved over).
			State.PassSide = -State.PassSide;
		}
		State.PassHoldRemaining = PassCommitTime;
		DesiredLateral = Blocker->LateralOffset + State.PassSide * AvoidClearance;
		State.Mode = ERaceAIDriverMode::Avoiding;
		bHug = false;

		// Right behind it and not beside it yet: do not ram it.
		if (BlockerAhead < TailgateDistance && FMath::Abs(Blocker->LateralOffset - DriveLateral) < AvoidWidth)
		{
			HazardSpeed = FMath::Min(HazardSpeed, FMath::Max(Blocker->Speed, TailgateMinSpeed));
		}
	}
	if (!Blocker)
	{
		State.PassHoldRemaining = FMath::Max(State.PassHoldRemaining - Input.DeltaTime, 0.f);
		if (State.PassHoldRemaining <= 0.f)
		{
			State.PassSide = 0.f;
		}
	}

	// --- Defending: one move towards the side of a faster car closing in from behind, then hold that line.
	// The move is made once per attack; the driver never weaves.
	bool bThreat = false;
	if (Params.DefendShift > 0.f && !Blocker)
	{
		const FRaceAIOtherCar* Attacker = nullptr;
		float AttackerBehind = TNumericLimits<float>::Max();
		for (const FRaceAIOtherCar& Other : Input.Others)
		{
			// Only the inside is worth covering: an attacker on the outside has the longer way round anyway,
			// and a driver already on the inside line stays there.
			const float Behind = -Track.WrappedDelta(Distance, Other.TrackDistance);
			const float Closing = Other.Speed - Speed;
			const bool bOnInside = (Other.LateralOffset - DriveLateral) * HugSide > DefendCoveredWidth;
			if (bOnInside && Behind > AlongsideLength && Behind < AttackerBehind && Closing >= DefendMinClosingSpeed && Behind < DefendRangeBase + Closing * DefendRangeTime)
			{
				Attacker = &Other;
				AttackerBehind = Behind;
			}
		}
		if (Attacker)
		{
			bThreat = true;
			if (!State.bDefending)
			{
				State.bDefending = true;
				State.DefendLateral = DriveLateral + FMath::Clamp(Attacker->LateralOffset - DriveLateral, -Params.DefendShift, Params.DefendShift);
			}
		}
	}
	State.DefendHoldRemaining = bThreat ? DefendHoldTime : FMath::Max(State.DefendHoldRemaining - Input.DeltaTime, 0.f);
	if (State.DefendHoldRemaining <= 0.f || Blocker)
	{
		State.bDefending = false;
	}
	if (State.bDefending)
	{
		DesiredLateral = State.DefendLateral;
		State.Mode = ERaceAIDriverMode::Defending;
		bHug = false;
	}

	// The line may have moved for another car: it still must not run through a harmful zone.
	AvoidZones();

	if (ChaseCar)
	{
		// Onto the line of the car to pass the Malware to.
		DesiredLateral = FMath::Clamp(ChaseCar->LateralOffset, -Params.UsableHalfWidth, Params.UsableHalfWidth);
		bHug = false;
	}

	// --- A short cut over slow ground on the inside of this bend: taken with enough in the meter to boost
	// over it, kept until the meter is empty or the slow ground ends.
	const bool bShortcut = Params.ShortcutSide != 0.f && Params.bUseBoost && !ChaseCar && State.Mistake != ERaceAIMistake::NoBoost
		&& (State.bShortcut ? Input.BoostCharge > ShortcutExitCharge : Input.BoostCharge >= Params.ShortcutMinCharge);
	State.bShortcut = bShortcut;
	// The line's limit on each side: the wall, or the short cut's depth past the road's edge.
	const float ShortcutLimit = Params.TrackHalfWidth + Params.ShortcutDepth;
	const bool bShortcutLeft = bShortcut && Params.ShortcutSide < 0.f;
	const bool bShortcutRight = bShortcut && Params.ShortcutSide > 0.f;
	if (bShortcut)
	{
		DesiredLateral = Params.ShortcutSide * ShortcutLimit;
		bHug = false;
	}

	// --- Cars alongside: stay on this side of them (they do the same if they are computer drivers).
	// The car that carries the Malware is kept clear of from further away and by more.
	float LeftLimit = -TNumericLimits<float>::Max();
	float RightLimit = TNumericLimits<float>::Max();
	// One of them is level with this car or ahead of it (not behind).
	bool bAlongsideNotBehind = false;
	for (const FRaceAIOtherCar& Other : Input.Others)
	{
		if (&Other == ChaseCar)
		{
			continue;
		}
		const bool bKeepAway = Other.bMalware && Params.MalwareClearance > 0.f;
		const float Sideways = Other.LateralOffset - DriveLateral;
		const float AheadOfThis = Track.WrappedDelta(Distance, Other.TrackDistance);
		if (FMath::Abs(AheadOfThis) < (bKeepAway ? Params.MalwareAvoidLength : AlongsideLength)
			&& FMath::Abs(Sideways) < (bKeepAway ? Params.MalwareAvoidWidth : AlongsideWidth))
		{
			const float Clearance = bKeepAway ? Params.MalwareClearance : AlongsideClearance;
			bAlongsideNotBehind = bAlongsideNotBehind || AheadOfThis >= 0.f;
			if (Sideways >= 0.f)
			{
				RightLimit = FMath::Min(RightLimit, Other.LateralOffset - Clearance);
			}
			else
			{
				LeftLimit = FMath::Max(LeftLimit, Other.LateralOffset + Clearance);
			}
		}
	}
	const bool bCarAlongside = LeftLimit > -TNumericLimits<float>::Max() || RightLimit < TNumericLimits<float>::Max();
	// The walls are a limit too: with a car on one side and the wall on the other and no room for both,
	// the driver holds the wall side and drops back instead of being squeezed into either. Only the car that
	// is behind drops back: one squeezed by cars that are all behind it would brake into them, and two computer
	// drivers nose to tail at a wall then crawl along together (seen for 35 s on Track_Corners).
	const float WallLimit = FMath::Max(Params.TrackHalfWidth - Params.BodyHalfWidth - AlongsideWallGap, 0.f);
	if (bCarAlongside)
	{
		// An edge without a wall is no place to be squeezed to: there the limit is the driver's own open-edge
		// room, so a car alongside on a narrow bridge makes the driver drop back instead of moving to the edge.
		const float WallLimitLeft = Params.OpenEdgeInsetLeft > 0.f ? FMath::Min(WallLimit, FMath::Max(Params.UsableHalfWidth - Params.OpenEdgeInsetLeft, 0.f)) : WallLimit;
		const float WallLimitRight = Params.OpenEdgeInsetRight > 0.f ? FMath::Min(WallLimit, FMath::Max(Params.UsableHalfWidth - Params.OpenEdgeInsetRight, 0.f)) : WallLimit;
		const float MaxAllowed = FMath::Min(bShortcutRight ? ShortcutLimit : WallLimitRight, ZoneCapMax);
		const float MinAllowed = FMath::Max(bShortcutLeft ? -ShortcutLimit : -WallLimitLeft, ZoneCapMin);
		if (bAlongsideNotBehind && (LeftLimit > MaxAllowed || RightLimit < MinAllowed || LeftLimit > RightLimit))
		{
			HazardSpeed = FMath::Min(HazardSpeed, FMath::Max(Speed - AlongsideYieldSpeed, 0.f));
		}
		LeftLimit = FMath::Min(LeftLimit, MaxAllowed);
		RightLimit = FMath::Max(RightLimit, MinAllowed);
		// Between two cars: the middle of the gap.
		const float Limited = LeftLimit <= RightLimit ? FMath::Clamp(DesiredLateral, LeftLimit, RightLimit) : (LeftLimit + RightLimit) * 0.5f;
		bHug = bHug && Limited == DesiredLateral;
		DesiredLateral = Limited;
	}
	const float TargetSpeed = FMath::Min(TopTarget, HazardSpeed);
	if (!bHug && !(bAtWall && State.Mode != ERaceAIDriverMode::Avoiding))
	{
		// A car crossing the track quickly overshoots its line: more room to the wall it is moving towards.
		float LeftWallLimit = bShortcutLeft ? -ShortcutLimit : -Params.UsableHalfWidth;
		float RightWallLimit = bShortcutRight ? ShortcutLimit : Params.UsableHalfWidth;
		if (Params.WallApproachTime > 0.f)
		{
			const float SidewaysSpeed = static_cast<float>(FVector::DotProduct(Input.Velocity, FrameAt(Distance).Right));
			const float Reserve = FMath::Min(FMath::Abs(SidewaysSpeed) * Params.WallApproachTime, Params.UsableHalfWidth);
			(SidewaysSpeed > 0.f ? RightWallLimit : LeftWallLimit) -= FMath::Sign(SidewaysSpeed) * Reserve;
		}
		DesiredLateral = FMath::Clamp(DesiredLateral, LeftWallLimit, RightWallLimit);
	}
	// An edge without a wall is never hugged and never crossed by a line, whatever asked for it (a box, a way
	// round something, a pass): the usable width ends earlier on that side.
	if (Params.OpenEdgeInsetLeft > 0.f || Params.OpenEdgeInsetRight > 0.f)
	{
		const float OpenLeft = -FMath::Max(Params.UsableHalfWidth - Params.OpenEdgeInsetLeft, 0.f);
		const float OpenRight = FMath::Max(Params.UsableHalfWidth - Params.OpenEdgeInsetRight, 0.f);
		const float Kept = FMath::Clamp(DesiredLateral, OpenLeft, OpenRight);
		bHug = bHug && Kept == DesiredLateral;
		DesiredLateral = Kept;
	}
	State.bHuggingWall = bHug;
	const bool bFinalApproach = bHug && FMath::Abs(DesiredLateral - State.TargetLateral) < WallHugApproachDistance;
	const float PreviousTargetLateral = State.TargetLateral;
	// The line moves sideways at the driver's line-change speed and slows down as it arrives (a line that
	// stopped dead would leave the car, still moving sideways, to overshoot it by metres).
	const float LineRemaining = FMath::Abs(DesiredLateral - State.TargetLateral);
	const float ArrivalSpeed = FMath::Max(FMath::Sqrt(2.f * LineChangeDeceleration * LineRemaining), LineChangeMinSpeed);
	const float LineSpeed = FMath::Min(bFinalApproach ? FMath::Min(WallHugApproachSpeed, Params.LineChangeSpeed) : Params.LineChangeSpeed, ArrivalSpeed);
	State.TargetLateral = FMath::FInterpConstantTo(State.TargetLateral, DesiredLateral, Input.DeltaTime, LineSpeed);
	if (bCarAlongside && LeftLimit <= RightLimit)
	{
		// Never plan a line through the car alongside, not even on the way to the wanted one.
		State.TargetLateral = FMath::Clamp(State.TargetLateral, LeftLimit, RightLimit);
	}
	const float TargetLateralSpeed = Input.DeltaTime > UE_SMALL_NUMBER ? (State.TargetLateral - PreviousTargetLateral) / Input.DeltaTime : 0.f;

	// How far the car is from its line. Right along the wall the measured gap to it is what counts
	// (too wide = move towards the wall).
	float LineError = State.TargetLateral - DriveLateral;
	const float HugGap = HugSide > 0.f ? Input.WallClearanceRight : Input.WallClearanceLeft;
	if (bHug && HugGap >= 0.f && State.TargetLateral == DesiredLateral)
	{
		const float GapError = HugSide * (HugGap - Params.WallHugClearance);
		State.WallHugTrim = FMath::Clamp(State.WallHugTrim + GapError * WallHugTrimRate * Input.DeltaTime, -WallHugTrimMax, WallHugTrimMax);
		LineError = GapError + State.WallHugTrim;
	}
	else
	{
		State.WallHugTrim = 0.f;
	}
	State.LineError = LineError;
	State.TargetSpeed = TargetSpeed;

	// --- Aim point and the angle to it.
	const FTrackFrame AimFrame = FrameAt(Distance + AimLookaheadBase + Speed * AimLookaheadTime);
	State.AimPoint = AimFrame.Location + AimFrame.Right * State.TargetLateral;
	const FVector LocalAim = Input.Rotation.UnrotateVector(State.AimPoint - Input.Location);
	const float AngleToAim = FMath::RadiansToDegrees(FMath::Atan2(LocalAim.Y, LocalAim.X));

	// --- Stuck against a wall or a car: back off, turning the nose towards the aim point
	// (steering is inverted in reverse, like a car, so steer away from the aim).
	if (State.ReverseTimeRemaining > 0.f)
	{
		State.ReverseTimeRemaining -= Input.DeltaTime;
		State.Mode = ERaceAIDriverMode::Reversing;
		State.Steer = AngleToAim >= 0.f ? -1.f : 1.f;
		State.bBoostHeld = false;
		State.DriftHeld = 0.f;
		State.PassSide = 0.f;
		State.bDefending = false;
		Out.Brake = 1.f;
		Out.Steer = State.Steer;
		return Out;
	}
	State.StuckTime = Speed < DriverStuckSpeed ? State.StuckTime + Input.DeltaTime : 0.f;
	if (State.StuckTime > DriverStuckDelay)
	{
		State.StuckTime = 0.f;
		State.ReverseTimeRemaining = DriverReverseDuration;
	}

	// --- Where the car is going relative to the track, and where the driver wants it to go. A sliding
	// car's nose points into the corner while it travels wide of it, so the driver judges by the direction
	// of TRAVEL (course), not by where the nose points.
	const FTrackFrame HereFrame = FrameAt(Distance);
	const FVector Heading = Speed > MinCourseSpeed ? Input.Velocity.GetSafeNormal2D() : Input.Rotation.GetForwardVector().GetSafeNormal2D();
	const float CourseAngle = FMath::Atan2(static_cast<float>(FVector::DotProduct(Heading, HereFrame.Right)), static_cast<float>(FVector::DotProduct(Heading, HereFrame.Direction)));
	const float MaxApproachSpeed = FMath::Max(Speed, MinCourseSpeed) * FMath::Sin(FMath::DegreesToRadians(LineMaxApproachAngle));
	const float WantedLateralSpeed = FMath::Clamp(LineError * LineErrorGain, -MaxApproachSpeed, MaxApproachSpeed) + TargetLateralSpeed;
	const float WantedCourseAngle = FMath::Asin(FMath::Clamp(WantedLateralSpeed / FMath::Max(Speed, MinCourseSpeed), -0.5f, 0.5f));
	const float CourseError = WantedCourseAngle - CourseAngle;
	const float CourseErrorDegrees = FMath::RadiansToDegrees(CourseError);

	// The turn the track makes just ahead, on this car's own line (the inside line turns tighter).
	const float PreviewDistance = Distance + Speed * SteerPreviewTime;
	const float TrackCurvature = (CurvatureAt(PreviewDistance - SteerCurvatureSpan) + CurvatureAt(PreviewDistance)
		+ CurvatureAt(PreviewDistance + SteerCurvatureSpan)) / 3.f;
	const float LineCurvature = TrackCurvature / FMath::Max(1.f - TrackCurvature * DriveLateral, 0.5f);
	const float WantedYawRate = Speed * LineCurvature + CourseGain * CourseError;

	// --- Drift: hold the button of the corner's side through corners sharp enough for this driver.
	const FVector LocalVelocity = Input.Rotation.UnrotateVector(Input.Velocity);
	const float SlipAngle = Speed > MinBrakingSpeed ? FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity.Y, LocalVelocity.X)) : 0.f;
	if (Params.bUseDrift && Speed >= Params.DriftMinSpeed)
	{
		const float DriftCurvature = CurvatureAt(Distance + Speed * DriftLookaheadTime);
		const float DriftSide = DriftCurvature > 0.f ? 1.f : -1.f;
		const bool bTooMuchSlide = FMath::Abs(SlipAngle) > Params.DriftCriticalSlipAngle - DriftCriticalMargin;
		// The corner must last: a drift through a quick chicane only throws the car at the next wall.
		const float LaterCurvature = CurvatureAt(Distance + Speed * Params.DriftMinCornerTime);
		const bool bCornerLasts = LaterCurvature * DriftSide >= Params.DriftMinCurvature * DriftKeepCurvatureShare;
		// A drifting car turns by itself, at least at the drift's minimum rate: in a corner gentler than that
		// it would spiral into the inside wall. Drift only where the corner needs more turn than that. With the
		// stick slide (brake trigger drift) the stick held against the drift pushes the car outwards, which bends
		// its path less by (push / speed): that much gentler corners can be drifted too.
		// Only part of it: the driver keeps the rest as a margin, steering fully against a drift is no way to drive it.
		const float SlideYawRelief = DriftSlideReliefShare * Params.DriftStickSlide / FMath::Max(Speed, MinCourseSpeed);
		const float DriftMinYawRate = FMath::Max(Params.DriftMinTurn * Params.DriftYawMultiplier * Params.GetYawRateAtSpeed(ForwardSpeed) - SlideYawRelief, 0.f);
		const bool bTightEnough = Speed * FMath::Abs(DriftCurvature) >= DriftMinYawRate * Params.DriftTightnessMargin;
		// A drift settles at a slide angle of about (turn rate / drift grip). Where that is more than the driver
		// dares, the corner is too fast for a drift: the car would slide into the outside wall.
		const float SettledSlip = FMath::RadiansToDegrees(Speed * FMath::Abs(DriftCurvature) / FMath::Max(Params.DriftGrip, UE_KINDA_SMALL_NUMBER));
		const bool bSlowEnough = SettledSlip <= Params.DriftMaxSlipAngle;
		// With the stick slide, steering against a drift that slides too far also pushes the car towards the
		// outside wall: let go of the drift instead.
		// The start kick makes a drift overshoot its settled angle for a moment: up to one correction band past the
		// driver's limit it steers against the slide (below), only beyond that it lets go.
		const bool bSlideTooFarForSlide = Params.DriftStickSlide > 0.f && FMath::Abs(SlipAngle) > Params.DriftMaxSlipAngle + DriftSlipCorrectionBand;
		// Close to a wall the driver lets go of the drift and drives on normally (as a human does).
		const bool bWallClose = Params.DriftWallRelease > 0.f
			&& ((Input.WallClearanceLeft >= 0.f && Input.WallClearanceLeft < Params.DriftWallRelease)
				|| (Input.WallClearanceRight >= 0.f && Input.WallClearanceRight < Params.DriftWallRelease));
		// Room to the inside edge of the track, from where the car is on the track (the wall probes reach too short for this).
		const float InsideRoom = Params.TrackHalfWidth + (State.bShortcut && Params.ShortcutSide == DriftSide ? Params.ShortcutDepth : 0.f)
			- Params.BodyHalfWidth - DriftSide * DriveLateral;
		const bool bNoInsideRoom = Params.DriftInsideRoom > 0.f && InsideRoom < Params.DriftInsideRoom;
		const bool bInsideTooClose = Params.DriftInsideRoom > 0.f && InsideRoom < Params.DriftInsideRoom * 0.5f;
		// For the AI_CORNER log: the first condition that keeps the driver from starting a drift here.
		State.DriftTightRatio = Speed * FMath::Abs(DriftCurvature) / FMath::Max(DriftMinYawRate, UE_KINDA_SMALL_NUMBER);
		State.DriftSettledSlip = SettledSlip;
		State.DriftBlock = FMath::Abs(DriftCurvature) < Params.DriftMinCurvature ? ERaceAIDriftBlock::Gentle
			: !bCornerLasts ? ERaceAIDriftBlock::Short
			: !bTightEnough ? ERaceAIDriftBlock::NotTight
			: !bSlowEnough ? ERaceAIDriftBlock::TooFast
			: bTooMuchSlide ? ERaceAIDriftBlock::Sliding
			: bWallClose || bNoInsideRoom ? ERaceAIDriftBlock::Wall
			: ERaceAIDriftBlock::None;
		if (State.DriftHeld == 0.f)
		{
			if (FMath::Abs(DriftCurvature) >= Params.DriftMinCurvature && bCornerLasts && bTightEnough && bSlowEnough && !bTooMuchSlide && !bWallClose && !bNoInsideRoom)
			{
				State.DriftHeld = DriftSide;
			}
		}
		else if (DriftSide != State.DriftHeld || FMath::Abs(DriftCurvature) < Params.DriftMinCurvature * DriftKeepCurvatureShare || bTooMuchSlide
			|| bSlideTooFarForSlide || bWallClose || bInsideTooClose || Speed * FMath::Abs(DriftCurvature) < DriftMinYawRate * FMath::Min(Params.DriftTightnessMargin, 1.f))
		{
			State.DriftHeld = 0.f;
		}
	}
	else
	{
		State.DriftHeld = 0.f;
		State.DriftBlock = Params.bUseDrift ? ERaceAIDriftBlock::LowSpeed : ERaceAIDriftBlock::Off;
		State.DriftTightRatio = 0.f;
		State.DriftSettledSlip = 0.f;
	}
	Out.bDriftRight = State.DriftHeld > 0.f;
	Out.bDriftLeft = State.DriftHeld < 0.f;

	// --- Strong drift: in a corner that lasts long enough, a driver allowed to makes the drift strong (it turns
	// faster, slides harder and fills the meter faster). Decided once per drift, kept until the drift ends.
	if (State.DriftHeld == 0.f || !Params.bUseStrongDrift || Params.StrongDriftYawScale <= 1.f)
	{
		State.bStrongDrift = false;
	}
	else if (!State.bStrongDrift)
	{
		const float StrongLaterCurvature = CurvatureAt(Distance + Speed * Params.StrongDriftMinCornerTime);
		State.bStrongDrift = StrongLaterCurvature * State.DriftHeld >= Params.DriftMinCurvature * DriftKeepCurvatureShare;
	}
	Out.bDriftStrong = State.bStrongDrift;

	// --- Steering: the lock that gives the wanted turn rate with this car at this speed, moved at a limited rate.
	const float YawAuthority = FMath::Max(Params.GetYawRateAtSpeed(ForwardSpeed), UE_KINDA_SMALL_NUMBER);
	float WantedSteer = FMath::Clamp(WantedYawRate / YawAuthority, -1.f, 1.f);
	const bool bDrifting = State.DriftHeld != 0.f && Input.DriftDirection == State.DriftHeld;
	if (bDrifting)
	{
		// A drifting car turns the drift's way by itself; the steering only sets how tightly, between the
		// drift's minimum turn (steering fully against it) and its full turn (fully into it). A strong drift
		// turns faster.
		const float DriftYaw = Params.DriftYawMultiplier * (State.bStrongDrift ? Params.StrongDriftYawScale : 1.f);
		const float DriftTurn = FMath::Max(WantedYawRate * State.DriftHeld, 0.f) / (YawAuthority * FMath::Max(DriftYaw, UE_KINDA_SMALL_NUMBER));
		const float IntoDrift = (DriftTurn - Params.DriftMinTurn) / FMath::Max(1.f - Params.DriftMinTurn, UE_KINDA_SMALL_NUMBER);
		// Sliding more than the driver dares: steer against the drift to straighten up.
		const float SlideExcess = FMath::Max(FMath::Abs(SlipAngle) - Params.DriftMaxSlipAngle, 0.f) / DriftSlipCorrectionBand;
		WantedSteer = FMath::Clamp(State.DriftHeld * (2.f * FMath::Clamp(IntoDrift, 0.f, 1.f) - 1.f - SlideExcess), -1.f, 1.f);
	}
	State.Steer = FMath::FInterpConstantTo(State.Steer, WantedSteer, Input.DeltaTime, Params.SteeringSpeed);
	Out.Steer = State.Steer;

	// --- Throttle and brake. Brake only for a hazard; merely faster than the cruise speed (a boost just
	// ended) means lifting and letting drag do the rest. A target at or above the car's own top speed is
	// driven flat out: easing off near the top would only cost pace.
	const float TooFast = Speed - TargetSpeed;
	if (Speed > HazardSpeed)
	{
		Out.Brake = ForwardSpeed > MinBrakingSpeed ? FMath::Clamp((Speed - HazardSpeed) / BrakeBand, 0.f, 1.f) : 0.f;
	}
	else if (State.MistakeLiftRemaining > 0.f)
	{
		// Mistake: lifts off the throttle for a moment.
	}
	else if (TargetSpeed >= Params.TopSpeed || TooFast <= 0.f)
	{
		Out.Throttle = TargetSpeed >= Params.TopSpeed ? 1.f : FMath::Clamp(-TooFast / ThrottleBand, 0.f, 1.f);
		if (FMath::Abs(CourseErrorDegrees) > OffLineAngle)
		{
			Out.Throttle = FMath::Min(Out.Throttle, OffLineThrottle);
		}
	}

	// --- Boost: going the right way, nothing to brake for soon, and the track ahead gentle enough for this driver.
	bool bBoost = false;
	const bool bMistakeBlocksBoost = State.Mistake == ERaceAIMistake::NoBoost || State.MistakeLiftRemaining > 0.f;
	// A pass forced after queueing is driven with the boost: the nose points across the track while the car
	// pulls out, so the aim does not hold the boost back then, and what is in the meter is enough to start it.
	// Still behind that car in its lane, the boost waits: it would only run into the car's tail, be cut at once
	// and cost the meter its starting price each time.
	const bool bForcePassWithBoost = bForcePass && Params.OvertakeMinCharge > 0.f;
	bool bBehindPassTarget = false;
	if (bForcePassWithBoost && Input.Others.IsValidIndex(State.ForcePassTarget))
	{
		const FRaceAIOtherCar& PassTarget = Input.Others[State.ForcePassTarget];
		bBehindPassTarget = Track.WrappedDelta(Distance, PassTarget.TrackDistance) > 0.f && FMath::Abs(PassTarget.LateralOffset - DriveLateral) < AvoidWidth;
	}
	const bool bPassBoost = bForcePassWithBoost && !bBehindPassTarget;
	State.SinceDrift = Input.DriftDirection != 0.f ? 0.f : State.SinceDrift + Input.DeltaTime;
	ERaceAIBoostReason StartReason = ERaceAIBoostReason::None;
	if (Params.bUseBoost && !bMistakeBlocksBoost && !bBehindPassTarget && Speed + BoostHazardMargin <= HazardSpeed && (bPassBoost || FMath::Abs(CourseErrorDegrees) < BoostMaxAimAngle)
		&& IsGentleAhead())
	{
		if (State.bBoostHeld)
		{
			// A held button whose boost is not running (meter ran dry) is released: only a new press starts a boost.
			// A boost on a clear straight stops at the reserve; one started for a reason runs the meter down.
			const float StopCharge = State.BoostReason == ERaceAIBoostReason::Straight ? FMath::Max(Params.BoostReserve, BoostStopCharge) : BoostStopCharge;
			bBoost = Input.bBoosting && Input.BoostCharge > StopCharge;
		}
		else if (bPassBoost)
		{
			// A pass forced after queueing: what is in the meter is enough.
			StartReason = Input.BoostCharge >= BoostStopCharge ? ERaceAIBoostReason::Pass : ERaceAIBoostReason::None;
		}
		else if (ChaseCar && ChaseAhead > 0.f && !bRamChase)
		{
			// Malware race: catch the car to pass the Malware to, with whatever is in the meter.
			StartReason = Input.BoostCharge >= MalwareBoostMinCharge ? ERaceAIBoostReason::Pass : ERaceAIBoostReason::None;
		}
		else if (bFleeMalware)
		{
			// Malware race: away from the carrier behind.
			StartReason = Input.BoostCharge >= MalwareBoostMinCharge ? ERaceAIBoostReason::Defend : ERaceAIBoostReason::None;
		}
		else if (Speed + BoostHazardMargin + Params.BoostStartHeadroom <= HazardSpeed)
		{
			// The nearest car ahead that is not in this car's lane (one in the lane would only be run into), and
			// the nearest car behind that is closing in.
			bool bCarToPass = false;
			bool bCarToDefendFrom = false;
			for (const FRaceAIOtherCar& Other : Input.Others)
			{
				const float Ahead = Track.WrappedDelta(Distance, Other.TrackDistance);
				const bool bInLane = FMath::Abs(Other.LateralOffset - DriveLateral) < AvoidWidth;
				bCarToPass = bCarToPass || (Ahead > 0.f && Ahead < Params.BoostPassRange && !bInLane);
				bCarToDefendFrom = bCarToDefendFrom || (Ahead < 0.f && -Ahead < Params.BoostDefendRange && Other.Speed - Speed >= BoostDefendMinClosing);
			}
			// Passing a slower car it has pulled out for: the boost waits until it is out of that car's lane.
			const bool bPassingSlower = State.PassSide != 0.f && (!Blocker || FMath::Abs(Blocker->LateralOffset - DriveLateral) >= AvoidWidth);
			const bool bSlowOutOfDrift = Params.BoostExitSpeedShare > 0.f && State.SinceDrift > 0.f && State.SinceDrift <= BoostExitWindow
				&& Speed < CruiseSpeed * Params.BoostExitSpeedShare;
			// What the saved boost is for starts with less in the meter than a boost on a clear straight.
			const float ReasonCharge = FMath::Min(Params.BoostMinCharge, Params.OvertakeBoostCharge);
			if (Input.BoostCharge >= ReasonCharge && (bPassingSlower || bCarToPass))
			{
				StartReason = ERaceAIBoostReason::Pass;
			}
			else if (Input.BoostCharge >= ReasonCharge && bSlowOutOfDrift)
			{
				StartReason = ERaceAIBoostReason::Exit;
			}
			else if (Input.BoostCharge >= ReasonCharge && bCarToDefendFrom)
			{
				StartReason = ERaceAIBoostReason::Defend;
			}
			else if (Input.BoostCharge >= FMath::Max(Params.BoostMinCharge, Params.BoostReserve + BoostStraightSurplus) && State.PassSide == 0.f)
			{
				StartReason = ERaceAIBoostReason::Straight;
			}
		}
		bBoost = bBoost || StartReason != ERaceAIBoostReason::None;
	}
	// On a short cut the boost runs from the road's edge on, whatever the bend looks like: without it the slow ground costs more than the cut gains.
	if (State.bShortcut && Params.ShortcutSide * DriveLateral > Params.TrackHalfWidth - Params.BodyHalfWidth - ShortcutBoostLead)
	{
		if (!bBoost)
		{
			StartReason = ERaceAIBoostReason::Shortcut;
		}
		bBoost = true;
	}
	State.bBoostingThroughZone = bBoostThroughZone;
	// A dust vortex that cannot be avoided: boost through it, whatever the track ahead looks like.
	if (Params.bUseBoost && bBoostThroughZone && !bMistakeBlocksBoost)
	{
		const bool bZoneBoost = State.bBoostHeld ? Input.bBoosting && Input.BoostCharge > BoostStopCharge : Input.BoostCharge > ZoneBoostMinCharge;
		if (bZoneBoost && !bBoost)
		{
			StartReason = ERaceAIBoostReason::Zone;
		}
		bBoost = bBoost || bZoneBoost;
	}
	if (bBoost && !State.bBoostHeld)
	{
		State.BoostReason = StartReason;
	}
	State.bBoostHeld = bBoost;
	Out.bBoost = bBoost;

	return Out;
}
