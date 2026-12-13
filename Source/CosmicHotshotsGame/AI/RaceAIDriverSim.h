// Race AI driver simulation: one computer driver's decisions for one fixed physics step.
//
// Plain C++ (like FHoverSim), called from the vehicle's physics step, so an AI race is
// identical at every frame rate. The driver:
//  - follows the track line with a sideways offset: towards the inside of corners, plus a
//    small personal offset so the field spreads out; a driver that dares runs right along
//    the inside wall, which charges the boost meter (close pass);
//  - reads the curvature of the track ahead, picks a speed for every corner (also from how tightly
//    the car can steer at that speed) and brakes early enough to reach it; a corner too tight
//    for its speed is entered from just inside the middle, leaving room to run wide;
//  - goes around a slower car ahead on a side it commits to (the inside of the next corner if it is
//    aggressive enough and there is room), boosts past it, or slows down when there is no room;
//  - knows about a car alongside and keeps to its own side of it;
//  - defends against a faster car behind with ONE move towards that car's side, never weaving;
//  - backs off when it is stuck against something;
//  - optionally drifts sharp corners and boosts where the track allows (difficulty);
//  - makes small seeded mistakes (lifts, runs wide, forgets to boost), as often as its difficulty says;
//  - knows the track zones ahead as far as its difficulty lets it look: drives around the harmful ones
//    when there is room, lines up for the helpful ones, and boosts through a dust vortex it cannot avoid.
// It only produces an FVehicleInputState: the same throttle, brake, steering and buttons a
// human has. It uses the same vehicle physics, character stats and passives as everybody.

#pragma once

#include "CoreMinimal.h"
#include "Vehicle/VehicleInputState.h"

class FTrackSplineTable;

/**
 * What makes one driver differ from the next. Drawn once from the driver's seed; the difficulty says
 * how far each value may move the driving (UAIDifficultyData, "Variety").
 */
struct FRaceAIPersonality
{
	/** -1..+1: where in the personal line spread the driver sits. */
	float LineBias = 0.f;
	/** -1..+1: timid .. brave in corners and on the brakes. */
	float Courage = 0.f;
	/** 0..1: how much of the top-speed spread the driver gives away on straights. */
	float Pace = 0.f;
	/** 0..1: compared with the difficulty's share of wall huggers. */
	float WallHugDraw = 0.f;
	/** 0..1: how much extra gap a wall hugger keeps. */
	float WallCaution = 0.f;
	/** -1..+1: burns the boost at once .. saves it up. */
	float BoostPatience = 0.f;
	/** 0..1: how hard the driver defends and how readily it dives for the inside when overtaking. */
	float Aggression = 0.f;
	/** Seed of this driver's mistakes. */
	int32 MistakeSeed = 0;
	/** 0..1: compared with the difficulty's start boost chance (below it = a perfect start). */
	float StartDraw = 1.f;
};

/** Difficulty and car values the driver works with (built every step; see UAIDifficultyData). */
struct FRaceAIDriverParams
{
	/** The car's top speed (cm/s) and usable half width of the track for its centre (cm). */
	float TopSpeed = 4700.f;
	float UsableHalfWidth = 1250.f;
	/** An edge without a wall on that side: the usable width ends this much (cm) earlier there. 0 = a wall. */
	float OpenEdgeInsetLeft = 0.f;
	float OpenEdgeInsetRight = 0.f;
	/**
	 * A short cut over slow ground beside the road, on the inside of the bend the driver is in: its side
	 * (-1 left, +1 right, 0 = none here) and how far past the road's edge the driver may put its line (cm).
	 * The driver takes it only with ShortcutMinCharge in the meter and boosts all the way over the slow
	 * ground (a boost takes the slowing away); out of boost it comes back to the road.
	 */
	float ShortcutSide = 0.f;
	float ShortcutDepth = 0.f;
	float ShortcutMinCharge = 1.f;
	/**
	 * Steering: the car's full-lock turn rate (radians per second) before its steering-by-speed curve, and
	 * that curve sampled evenly over speed / top speed = 0 .. SteeringSampleRange (empty = no curve).
	 */
	float FullYawRate = 1.f;
	TConstArrayView<float> SteeringBySpeed;
	float SteeringSampleRange = 1.5f;
	/** Share of the full lock the driver plans its corner speeds with. */
	float CornerSteeringShare = 0.75f;

	/** Full-lock turn rate (radians per second) at a speed (cm/s). */
	float GetYawRateAtSpeed(float Speed) const;
	/** In a drift: share of the full turn the car makes with the steering fully against it, and the drift's turn multiplier. */
	float DriftMinTurn = 0.35f;
	float DriftYawMultiplier = 1.3f;
	/** Sideways grip of the car while it drifts (1/s). */
	float DriftGrip = 2.f;
	/** The car's strong drift turn multiplier (1 = it has none) and its stick slide in a drift (cm/s^2 at full stick). */
	float StrongDriftYawScale = 1.f;
	float DriftStickSlide = 0.f;
	/** Strong drift: does this driver use it, and how long (seconds of travel) a corner must last for it. */
	bool bUseStrongDrift = false;
	float StrongDriftMinCornerTime = 2.f;
	/** Slipstream: 0..1, how far the driver moves onto the line of a car ahead on a gentle stretch (0 = never), and how far ahead (cm) it looks. */
	float SlipstreamSeek = 0.f;
	float SlipstreamSeekRange = 0.f;
	/** The driver leaves its line by at most this much (cm) to collect an item box. */
	float ItemBoxMaxSidestep = 1100.f;
	/** Track zones: how far ahead the driver notices one (seconds of travel; 0 = not at all) and how far it leaves its line for one (cm). */
	float ZoneLookAheadTime = 0.f;
	float ZoneMaxSidestep = 0.f;
	/** Solid things on the road (a rock) are noticed at least this far ahead (seconds of travel), whatever the difficulty. */
	float SolidLookAheadTime = 0.f;
	/** Malware race (see UAIDifficultyData "Malware"); 0 = the driver does not react to the Malware. */
	float MalwareChaseRange = 0.f;
	float MalwareClearance = 0.f;
	float MalwareAvoidLength = 0.f;
	float MalwareAvoidWidth = 0.f;
	float MalwareBrakeRange = 0.f;
	float MalwareBrakeSpeedDrop = 0.f;
	float MalwareBrakeMinSpeed = 0.f;
	float MalwareFleeRange = 0.f;
	/** Centre line to wall (cm) and half the width of the car's body (cm). */
	float TrackHalfWidth = 1500.f;
	float BodyHalfWidth = 100.f;
	/** Gap to the inside wall the driver aims for in corners (cm); 0 = does not hug walls. */
	float WallHugClearance = 0.f;
	/** The car's top speed while its boost runs (cm/s). */
	float BoostTopSpeed = 6250.f;

	float TopSpeedFactor = 0.95f;
	float CornerAcceleration = 1800.f;
	float PlannedBraking = 2000.f;
	float ApexOffset = 700.f;
	float ApexFullCurvature = 0.00012f;
	/** This driver's own line offset (cm, signed). */
	float PersonalOffset = 0.f;
	float LineChangeSpeed = 600.f;
	float SteeringSpeed = 6.f;
	bool bUseDrift = false;
	float DriftMinCurvature = 0.00012f;
	float DriftMinSpeed = 2200.f;
	float DriftMinCornerTime = 1.2f;
	float DriftMaxSlipAngle = 22.f;
	/** A drift starts only where the corner needs this much more turn than a drift's minimum turn rate. */
	float DriftTightnessMargin = 1.4f;
	/** The car's own limit (degrees): a drift past it becomes an uncontrolled slide. */
	float DriftCriticalSlipAngle = 30.f;
	/**
	 * Drives a corner it can drift the way a human does: it does not brake for it, the drift carries the car
	 * round at speed. Once it is in such a corner without a drift (it let go, or could not start one) it
	 * brakes for it like for any other corner.
	 */
	bool bDriftWithoutBraking = false;
	/** Lets go of a drift when a wall is closer than this to the car's side (cm), and starts none that close. 0 = does not look at the walls. */
	float DriftWallRelease = 0.f;
	/**
	 * Starts a drift only with this much room (cm) between the car's side and the INSIDE edge of the track:
	 * a drift's start turns the nose into the corner, and a car already cutting to the inside clips the inside
	 * wall with it. With less than half of it left, a running drift is let go. 0 = does not look.
	 */
	float DriftInsideRoom = 0.f;
	/**
	 * A corner tighter than this radius (cm) is braked for even when it is drifted: a drift turns the car at a
	 * given rate, so the speed it can hold falls with the radius (cruise speed at this radius, half of it at
	 * half the radius). 0 = a drifted corner is never braked for.
	 */
	float DriftBrakeRadius = 0.f;
	/**
	 * Extra room (as seconds of the car's own sideways speed) kept to the wall the car is moving towards:
	 * a car crossing the track quickly overshoots its line, and a line that ends at the wall margin puts it
	 * into the wall. 0 = the wall margin alone.
	 */
	float WallApproachTime = 0.f;
	bool bUseBoost = true;
	float BoostMinCharge = 0.3f;
	float BoostMaxCurvature = 0.00002f;
	/** Defending: how far (cm) the driver moves once towards the side of a faster car closing in from behind. 0 = never. */
	float DefendShift = 0.f;
	/** Overtaking: 0..1, how readily the driver takes the inside instead of the side with more room; meter needed to boost past. */
	float InsidePassShare = 0.5f;
	float OvertakeBoostCharge = 0.2f;
	/**
	 * Boost by judgement (how a human spends it: to get out of a corner or past somebody, not always).
	 * Reserve: a boost on a clear straight only spends what the meter holds above this; the rest is kept for
	 * the cases below, which start with OvertakeBoostCharge in the meter. 0 = no reserve.
	 */
	float BoostReserve = 0.f;
	/** A boost starts only with this much speed (cm/s) to gain before anything has to be braked for: one that is cut at once only costs its starting price. */
	float BoostStartHeadroom = 0.f;
	/** Boosts to get past a car this close ahead (cm along the track) that is not in its lane. 0 = only while passing a slower car. */
	float BoostPassRange = 0.f;
	/** Boosts out of a corner when a drift left it below this share of its cruise speed. 0 = never. */
	float BoostExitSpeedShare = 0.f;
	/** Boosts when a car this close behind (cm along the track) is closing in. 0 = never. */
	float BoostDefendRange = 0.f;
	/** Seconds stuck in a queue behind a car before passing it even at the same speed. 0 = never. */
	float OvertakePatience = 0.f;
	/**
	 * That pass needs something to pass with: this much in the boost meter (0 = nothing needed), or, when
	 * OvertakeMinSlipstream is above 0, that much slipstream built up behind the car.
	 */
	float OvertakeMinCharge = 0.f;
	float OvertakeMinSlipstream = 0.f;
	/** The driver pulls out for that pass only once it is this close (cm) behind the car: until then it stays in the wake. 0 = from anywhere in the queue. */
	float OvertakePullOutGap = 0.f;
	/** That pass is given up after this long (s) when the driver has not come closer to the car. 0 = never (it lasts its whole commit time). */
	float OvertakeGiveUpTime = 0.f;
	/** Small seeded mistakes: chance per stretch of track, and their size. */
	float MistakeChance = 0.f;
	float MistakeLiftTime = 0.f;
	float MistakeWideOffset = 0.f;
	int32 MistakeSeed = 0;
	/** The branch (line number) this driver takes at the next fork; 0 = it stays on the main road. */
	int32 BranchChoice = 0;
};

/** Another car, as the race tracker saw it after the previous step. */
struct FRaceAIOtherCar
{
	/** The car's racer id in the race. */
	int32 RacerId = INDEX_NONE;
	float TrackDistance = 0.f;
	float LateralOffset = 0.f;
	/** The line it is on (0 = the main road, 1.. = a branch): its sideways offset is from that line. */
	int32 Line = 0;
	/** Speed along the track (cm/s). */
	float Speed = 0.f;
	/** Malware race: this car carries the Malware. */
	bool bMalware = false;
	/** Malware race: the Malware can be passed on to this car (it is still racing). */
	bool bCanTakeMalware = false;
};

/** Where an item box sits on the track. */
struct FRaceAIBoxSpot
{
	float TrackDistance = 0.f;
	float LateralOffset = 0.f;
	/** Can be collected right now. */
	bool bActive = false;
};

/** What a track zone means to the driver right now (the controller decides it from the zone's type and the car's state). */
enum class ERaceAIZoneKind : uint8
{
	/** Costs something (boost, speed, control): driven around when there is room. */
	Avoid,
	/** Gives something (boost, speed): lined up for when it is near the driver's line. */
	Seek
};

/** A track zone as the driver sees it. */
struct FRaceAIZoneSpot
{
	float TrackDistance = 0.f;
	float LateralOffset = 0.f;
	/** Half the zone's reach along and across the track (cm). */
	float HalfLength = 0.f;
	float HalfWidth = 0.f;
	ERaceAIZoneKind Kind = ERaceAIZoneKind::Avoid;
	/** The boost powers through this zone: a driver that cannot go around it boosts through. */
	bool bBoostThrough = false;
	/** The zone is weaker further from its centre (a pull): a driver that cannot go around it still moves away. */
	bool bWeakerFurtherOut = false;
	/** The spot acts on the car's centre, not on its whole body (a mine): the body's width is not added to its reach. */
	bool bCentreOnly = false;
	/**
	 * Something solid (a rock): it is never driven through. The driver goes around it however far that is
	 * from its line, and slows down when it would not get round in time.
	 */
	bool bSolid = false;
	/**
	 * Seen from far off and planned for (a rock, a puddle on the road): noticed SolidLookAheadTime ahead
	 * whatever the difficulty, and gone around however far that is from the driver's line.
	 */
	bool bSeenEarly = false;
	/**
	 * Of HalfWidth, this much (cm) is spare room around the thing itself: a car that is inside the spare room
	 * but clear of the thing still counts as past it on that side (it lags its line; it must not turn back in).
	 */
	float SpareRoom = 0.f;
};

/**
 * A wall across the whole track with holes (a Wallmesh), as the driver sees it: where each hole will be
 * when the car gets there.
 */
struct FRaceAIGate
{
	struct FHole
	{
		/** Centre of the hole sideways from the track line (cm), and how far from it the car's centre may be (cm). */
		float Centre = 0.f;
		float HalfRoom = 0.f;
	};
	float TrackDistance = 0.f;
	TArray<FHole, TInlineAllocator<4>> Holes;
};

/** What the driver sees in one step. */
struct FRaceAIDriverInput
{
	FVector Location = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	FVector Velocity = FVector::ZeroVector;
	float DeltaTime = 0.f;
	/** Seconds the car has been simulating (the driver waits for it to settle first). */
	double ElapsedSimTime = 0.0;
	/** Boost meter 0..1. */
	float BoostCharge = 0.f;
	/** Malware race: this driver's car carries the Malware. */
	bool bCarriesMalware = false;
	/** The car's running ability wants this racer driven into (Rokka's ram); INDEX_NONE = nobody. */
	int32 RamTargetRacerId = INDEX_NONE;
	/** The boost was running after the car's previous step. */
	bool bBoosting = false;
	/** A free boost (Jet Boost item, an ability's boost) was running after the car's previous step: it needs no button. */
	bool bJetBoosting = false;
	/** Slipstream built up behind another car, 0..1, after the car's previous step. */
	float SlipstreamLevel = 0.f;
	/** Drift state after the car's previous step: +1 drifting right, -1 left, 0 not drifting. */
	float DriftDirection = 0.f;
	/** Gap between the car's side and the wall to its left and right (cm) after the previous step; negative = no wall in reach. */
	float WallClearanceLeft = -1.f;
	float WallClearanceRight = -1.f;
	/** Laps this car has completed (mistakes are seeded per lap). */
	int32 Lap = 0;
	TConstArrayView<FRaceAIOtherCar> Others;
	/** Item boxes on the track; the driver lines up for the nearest one of a row ahead. */
	TConstArrayView<FRaceAIBoxSpot> Boxes;
	/** Track zones that matter to this driver now. */
	TConstArrayView<FRaceAIZoneSpot> Zones;
	/** Walls with holes ahead (items left by other cars); the driver aims for the hole it can reach. */
	TConstArrayView<FRaceAIGate> Gates;
};

/** A small slip-up that lasts for one stretch of track. */
enum class ERaceAIMistake : uint8
{
	None,
	/** Off the throttle for a moment. */
	Lift,
	/** Runs wide of its line. */
	Wide,
	/** Forgets to boost. */
	NoBoost
};

enum class ERaceAIDriverMode : uint8
{
	Waiting,
	Driving,
	Braking,
	Avoiding,
	Defending,
	Reversing
};

/** What the driver started a boost for (the AI_BOOST log names it). */
enum class ERaceAIBoostReason : uint8
{
	None,
	/** Nothing in the way and the track ahead gentle: spends what the meter holds above the reserve. */
	Straight,
	/** Getting past a car (an ordinary pass or one forced after queueing). */
	Pass,
	/** Out of a corner: the drift left the car slow or wide. */
	Exit,
	/** A car close behind. */
	Defend,
	/** Through a zone that slows a car without boost (dust vortex). */
	Zone,
	/** Over the slow ground of a short cut. */
	Shortcut,
	Count
};

/** Why the driver is not drifting right now (the first condition that fails), for the AI_CORNER log. */
enum class ERaceAIDriftBlock : uint8
{
	/** Drifting, or free to start. */
	None,
	/** This driver does not drift at all. */
	Off,
	/** Slower than the drift's minimum speed. */
	LowSpeed,
	/** The corner is gentler than the driver's minimum. */
	Gentle,
	/** The corner does not last long enough. */
	Short,
	/** Not tight enough: the drift would turn the car more than the corner asks for (the tightness margin). */
	NotTight,
	/** Too fast: the drift would settle at a bigger slide than the driver dares. */
	TooFast,
	/** Already sliding close to the loss of control. */
	Sliding,
	/** A wall is too close to the car's side. */
	Wall,
	Count
};

/** Carries over between steps; also what the debug display shows. */
struct FRaceAIDriverState
{
	/** Distance along the track line (cm); negative = not placed yet. */
	float TrackDistance = -1.f;
	float LateralOffset = 0.f;
	/** The line the car is on (0 = the main road, 1.. = a branch), and the line it is driving for at the fork ahead. */
	int32 Line = 0;
	int32 DriveLine = 0;
	/** Sideways offset the driver is steering towards (cm), moved smoothly. */
	float TargetLateral = 0.f;
	/** Which side of the track the driver is on for the corners: -1 = fully left, +1 = fully right. */
	float LineSide = 0.f;
	/** How far the car is from its line (cm, positive = the line is to its right); along a wall, the error in the gap to it. */
	float LineError = 0.f;
	/** Aim shift (cm) that removes a steady error in the gap to the wall being hugged. */
	float WallHugTrim = 0.f;
	/** Driving along the inside wall right now. */
	bool bHuggingWall = false;
	float TargetSpeed = 0.f;
	float Steer = 0.f;
	float StuckTime = 0.f;
	float ReverseTimeRemaining = 0.f;
	bool bBoostHeld = false;
	/** Track zones, for the debug display and the lap statistics: steering around one / lining up for one / boosting through one. */
	bool bAvoidingZone = false;
	bool bSeekingZone = false;
	bool bBoostingThroughZone = false;
	/** The driver is taking a short cut over slow ground (its line is past the road's edge). */
	bool bShortcut = false;
	/** Overtaking: the side the driver committed to (+1 right, -1 left, 0 none) and how long (s) the commitment still holds without a car to pass. */
	float PassSide = 0.f;
	float PassHoldRemaining = 0.f;
	/** Seconds right behind a car in the same lane (a queue); the pass is forced once it reaches OvertakePatience. */
	float QueueTime = 0.f;
	/** Seconds left of a pass the driver forced after queueing (the car ahead counts as one to pass, slower or not). */
	float ForcePassRemaining = 0.f;
	/** That pass: the car to pass (index in the other cars), how far ahead it was at the start (cm) and how long the pass has run (s). */
	int32 ForcePassTarget = INDEX_NONE;
	float ForcePassStartGap = 0.f;
	float ForcePassTime = 0.f;
	/** Defending: holding DefendLateral against a car behind; false again once that car is alongside or gone. */
	bool bDefending = false;
	float DefendLateral = 0.f;
	float DefendHoldRemaining = 0.f;
	/** Mistake of the current stretch of track, the stretch it was decided for, and how many there were so far. */
	ERaceAIMistake Mistake = ERaceAIMistake::None;
	int32 MistakeStretch = INDEX_NONE;
	float MistakeLiftRemaining = 0.f;
	int32 MistakeCount = 0;
	/** Drift button the driver holds: +1 right, -1 left, 0 none. */
	float DriftHeld = 0.f;
	/** The held drift is a strong drift. */
	bool bStrongDrift = false;
	/**
	 * For the AI_CORNER log: what keeps the driver from drifting in this step, how tight the corner is against
	 * what a drift needs (1 = just tight enough without any margin; the driver wants DriftTightnessMargin),
	 * and the slide angle (degrees) a drift would settle at here.
	 */
	ERaceAIDriftBlock DriftBlock = ERaceAIDriftBlock::Off;
	float DriftTightRatio = 0.f;
	float DriftSettledSlip = 0.f;
	/** Seconds since the car last drifted (a boost out of a corner follows a drift closely). */
	float SinceDrift = 0.f;
	/** What the boost that is held now (or was held last) was started for. */
	ERaceAIBoostReason BoostReason = ERaceAIBoostReason::None;
	/** Tucked in behind a car ahead for its slipstream. */
	bool bSeekingSlipstream = false;
	ERaceAIDriverMode Mode = ERaceAIDriverMode::Waiting;
	FVector AimPoint = FVector::ZeroVector;
};

struct COSMICHOTSHOTSGAME_API FRaceAIDriverSim
{
	static FVehicleInputState Step(const FTrackSplineTable& Track, const FRaceAIDriverParams& Params,
		const FRaceAIDriverInput& Input, FRaceAIDriverState& State);
};
