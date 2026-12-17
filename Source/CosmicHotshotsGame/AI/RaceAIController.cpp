#include "AI/RaceAIController.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Race/RaceTuningData.h"

#include "Character/CharacterDefinition.h"
#include "AI/AIDifficultyData.h"
#include "Ability/VehicleAbilityComponent.h"
#include "CosmicHotshotsGame.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Item/ItemBox.h"
#include "Item/ItemSystemComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "Race/RaceGameState.h"
#include "Race/RaceTrackerComponent.h"
#include "Race/TrackSplineActor.h"
#include "Race/TrackSplineTable.h"
#include "Vehicle/HoverMovementComponent.h"
#include "Vehicle/HoverSim.h"
#include "Vehicle/RaceVehicle.h"
#include "Vehicle/VehicleDebug.h"
#include "Vehicle/VehicleModifierStack.h"
#include "Vehicle/VehicleStatsComponent.h"
#include "Vehicle/VehicleTuningData.h"
#include "Zone/TrackZoneDefinition.h"
#include "Zone/TrackZoneTable.h"
#include "Zone/VehicleZoneComponent.h"

namespace
{
	/** A computer driver that gets the start right presses the throttle this far into the start boost window (share of it before GO). */
	constexpr float AIStartPressShare = 0.5f;

	/** Test helper ch.Test.StrandAIAt: how far past the track edge (cm) the driver is thrown. */
	constexpr float StrandSideDistance = 3000.f;
	/** A driver takes the road as wide as its narrowest place within this many seconds ahead. */
	constexpr float WidthLookAheadTime = 1.5f;
	// Branches: how far before a fork (cm) the driver settles on that fork's branch, and the key that makes
	// every lap its own draw.
	constexpr float BranchChoiceAhead = 40000.f;
	constexpr int32 BranchDrawLapKey = 16;
	/** Something solid on the road (a rock) is seen this far ahead (seconds of travel) by every driver: nobody overlooks a rock. */
	constexpr float SolidLookAheadTime = 3.f;
	/** Slow ground on the road is driven around with this much (cm) more room than a zone: a car lags its line by a metre or two, and its middle in a puddle already slows it. */
	constexpr float PatchAvoidMargin = 200.f;

	/** Lap statistics: a car this close ahead (cm along the track) and in the same lane (cm sideways) means driving in a queue behind it. */
	constexpr float StatsQueueAheadDistance = 2000.f;
	constexpr float QueueLaneWidth = 330.f;

	/** AI_BOOST log: a car this close ahead (cm along the track) when a boost starts is the one the boost may be meant for. */
	constexpr float BoostLogAheadRange = 4000.f;

	/** FORCE_PASS log: a forced pass is followed this long (s); it counts as passed once the other car is this far behind (cm). */
	constexpr float ForcePassFollowTime = 8.f;
	constexpr float ForcePassDoneBehind = 500.f;
	/** FORCE_PASS log, a pass not made: closer than this (cm along the track) is alongside; a gap changed by less than this (cm) is the same. */
	constexpr float ForcePassAlongsideGap = 500.f;
	constexpr float ForcePassGapChange = 200.f;

	/** The difficulty's OvertakePatience is scaled from this (most careful driver) to this (most aggressive). */
	// Driving styles: how far a trait at 1 moves a value (first values, to tune by measuring).
	/** Safe: more room to the wall (cm). */
	constexpr float StyleSafeWallRoom = 150.f;
	/** Safe: this share of the driver's own line offset is taken away (nearer the middle). */
	constexpr float StyleSafeLineShare = 0.7f;
	/** Fighter: seconds behind a car before it forces a pass, for a slight and for a full fighter. */
	constexpr float StyleFighterPatienceWeak = 4.f;
	constexpr float StyleFighterPatienceFull = 1.5f;
	/** Fighter: share of the meter kept for passing. */
	constexpr float StyleFighterBoostStore = 0.3f;
	/** Fighter: boosts past a car this far ahead beside its lane, and away from one this close behind (cm). */
	constexpr float StyleFighterPassRange = 2500.f;
	constexpr float StyleFighterDefendRange = 1500.f;
	/** Drifter: the smallest curvature it drifts is lower by this share; the shortest corner by this share. */
	constexpr float StyleDrifterCurvatureShare = 0.3f;
	constexpr float StyleDrifterCornerTimeShare = 0.4f;
	/** Drifter: the tightness margin of a full drifter (lower = more corners drifted; never above the difficulty's). */
	constexpr float StyleDrifterTightness = 0.85f;
	/** Drifter: boosts out of a drift that ends below this share of the speed it went in with. */
	constexpr float StyleDrifterExitSpeedShare = 0.93f;
	/** Box hunter: leaves its line by up to this much for a box (cm; never less than the difficulty's), and keeps a held item this share of the patience shorter. */
	constexpr float StyleBoxHunterSidestep = 1100.f;
	constexpr float StyleBoxHunterPatienceShare = 0.8f;
	/** Booster: starts a boost on a straight only with this much more in the meter, so its boosts are fewer and longer. */
	constexpr float StyleBoosterMinCharge = 0.25f;
	/**
	 * Short cuts over slow ground (the "boost and short cuts" trait): only characters with at least this much of
	 * the trait take them; the meter they need (a slight .. a full trait after the difficulty's strength); the
	 * bend must be at least this tight (1/cm) towards the slow ground, which must be this wide (cm) for the next
	 * ShortcutLookAheadTime; the line goes at most ShortcutMaxDepth past the road's edge and keeps
	 * ShortcutWallRoom to the strip's wall. A short cut within ShortcutSaveTime ahead keeps that meter back
	 * from boosts on a straight.
	 */
	constexpr float StyleShortcutMinBooster = 0.65f;
	constexpr float ShortcutMinChargeWeak = 0.75f;
	constexpr float ShortcutMinChargeFull = 0.6f;
	constexpr float ShortcutMinCurvature = 0.00005f;
	constexpr float ShortcutMinDepth = 300.f;
	constexpr float ShortcutMaxDepth = 900.f;
	constexpr float ShortcutWallRoom = 200.f;
	constexpr float ShortcutLookAheadTime = 1.f;
	constexpr float ShortcutSaveTime = 6.f;
	constexpr float ShortcutSampleStep = 1000.f;
	constexpr float OvertakePatienceCareful = 1.5f;
	constexpr float OvertakePatienceAggressive = 0.5f;

	TAutoConsoleVariable<float> CVarStrandAt(
		TEXT("ch.Test.StrandAIAt"), 0.f,
		TEXT("Test helper: at this simulation time (s) the computer driver with racer id 1 is thrown far off the track once (it must be put back). 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarRubberBanding(
		TEXT("ch.AI.RubberBanding"), 1,
		TEXT("0 = switch off AI rubber banding (the catch-up bonus and the slow-down for computer drivers)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarMalwareAwareness(
		TEXT("ch.AI.MalwareAwareness"), 1,
		TEXT("0 = computer drivers do not react to the Malware (the carrier does not go for other cars, the others do not keep away from it), for comparing."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarRamChase(
		TEXT("ch.AI.RamChase"), 1,
		TEXT("0 = a computer driver whose ram ability runs (Rokka) does not go for a rival, it drives its race (for comparing)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarObstacleAwareness(
		TEXT("ch.AI.ObstacleAwareness"), 1,
		TEXT("0 = computer drivers do not see the solid things standing on the road (a huge rock), for comparing."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarPatchAwareness(
		TEXT("ch.AI.PatchAwareness"), 1,
		TEXT("0 = computer drivers do not see slow ground lying on the road (a puddle, a water crossing), for comparing."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarVortexEyeAwareness(
		TEXT("ch.AI.VortexEyeAwareness"), 1,
		TEXT("0 = computer drivers treat a dust vortex as before its eye stopped a car (the whole vortex as one thing to avoid), for comparing."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarStyles(
		TEXT("ch.AI.Styles"), 1,
		TEXT("0 = computer drivers drive without their character's driving style (every trait 0), for comparing."), ECVF_Cheat);
	TAutoConsoleVariable<int32> CVarShortcuts(
		TEXT("ch.AI.Shortcuts"), 1,
		TEXT("0 = no computer driver takes a short cut over slow ground beside the road."), ECVF_Cheat);
	TAutoConsoleVariable<float> CVarShortcutMinCharge(
		TEXT("ch.AI.ShortcutMinCharge"), -1.f,
		TEXT("Override: boost meter a computer driver needs to take a short cut over slow ground. Negative = by its style."), ECVF_Cheat);
	TAutoConsoleVariable<int32> CVarRandomStyles(
		TEXT("ch.AI.RandomStyles"), 0,
		TEXT("1 = every computer driver drives with the driving style of a roster character drawn by the race's seed, now and then its own (to see whether a style wins whoever drives it)."), ECVF_Cheat);
	TAutoConsoleVariable<float> CVarStyleStrength(
		TEXT("ch.AI.StyleStrength"), -1.f,
		TEXT("Override how strongly the driving styles show (0..1). Negative = the difficulty's own value."), ECVF_Cheat);
	TAutoConsoleVariable<float> CVarStyleDrifter(
		TEXT("ch.AI.Style.Drifter"), -1.f, TEXT("Test helper: every computer driver's Drifter trait (0..1). Negative = the character's."), ECVF_Cheat);
	TAutoConsoleVariable<float> CVarStyleBoxHunter(
		TEXT("ch.AI.Style.BoxHunter"), -1.f, TEXT("Test helper: every computer driver's BoxHunter trait (0..1). Negative = the character's."), ECVF_Cheat);
	TAutoConsoleVariable<float> CVarStyleSafe(
		TEXT("ch.AI.Style.Safe"), -1.f, TEXT("Test helper: every computer driver's Safe trait (0..1). Negative = the character's."), ECVF_Cheat);
	TAutoConsoleVariable<float> CVarStyleBooster(
		TEXT("ch.AI.Style.Booster"), -1.f, TEXT("Test helper: every computer driver's Booster trait (0..1). Negative = the character's."), ECVF_Cheat);
	TAutoConsoleVariable<float> CVarStyleFighter(
		TEXT("ch.AI.Style.Fighter"), -1.f, TEXT("Test helper: every computer driver's Fighter trait (0..1). Negative = the character's."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarBranchChance(
		TEXT("ch.AI.BranchChance"), -1.f,
		TEXT("Share of the forks at which a computer driver takes the branch (0..1). Negative = the difficulty's value."));

	TAutoConsoleVariable<float> CVarOpenEdgeMargin(
		TEXT("ch.AI.OpenEdgeMargin"), -1.f,
		TEXT("Override every computer driver's OpenEdgeMargin (cm kept from an edge without a wall; 0 = as from a wall). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarTrapAwareness(
		TEXT("ch.AI.TrapAwareness"), 1,
		TEXT("0 = computer drivers do not see mines and Wallmesh walls on the track (for comparing). Drivers that do not know zones (ch.AI.ZoneAwareness 0) do not see them either."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarZoneAwareness(
		TEXT("ch.AI.ZoneAwareness"), 1,
		TEXT("0 = computer drivers drive as if track zones did not exist (to compare; the zones still affect them)."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarSlipstreamSeek(
		TEXT("ch.AI.SlipstreamSeek"), -1.f,
		TEXT("Override every computer driver's SlipstreamSeek (0..1, 0 = never tucks in behind a car). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarClassicDrift(
		TEXT("ch.AI.ClassicDrift"), 0,
		TEXT("Test helper: 1 = computer drivers keep the classic drift instead of the brake trigger drift feel of human drivers (to compare). Read when a driver takes a car."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarTestSeed(
		TEXT("ch.AI.TestSeed"), 0,
		TEXT("Test helper: mixed into every computer driver's seed, so the same grid gets other drivers (personality, mistakes, start boost). 0 = the drivers' own seeds. Read when a driver is set up."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarOvertakePatience(
		TEXT("ch.AI.OvertakePatience"), -1.f,
		TEXT("Override every computer driver's OvertakePatience (s stuck behind a car before passing it at the same speed; 0 = never). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarBoostReserve(
		TEXT("ch.AI.BoostReserve"), -1.f,
		TEXT("Override every computer driver's BoostReserve (meter kept back from boosts on a clear straight; 0 = none). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarBoostStartHeadroom(
		TEXT("ch.AI.BoostStartHeadroom"), -1.f,
		TEXT("Override every computer driver's BoostStartHeadroomKmh (km/h to gain before braking that a boost needs to start). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarBoostPassRange(
		TEXT("ch.AI.BoostPassRange"), -1.f,
		TEXT("Override every computer driver's BoostPassRange (cm to a car ahead, out of its lane, that it boosts past; 0 = off). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarBoostExitSpeedShare(
		TEXT("ch.AI.BoostExitSpeedShare"), -1.f,
		TEXT("Override every computer driver's BoostExitSpeedShare (boosts out of a corner below this share of its cruise speed; 0 = off). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarBoostDefendRange(
		TEXT("ch.AI.BoostDefendRange"), -1.f,
		TEXT("Override every computer driver's BoostDefendRange (cm to a car behind that is closing in, at which it boosts; 0 = off). Negative = the difficulty's own value."), ECVF_Cheat);

	/** Share of BoostChargeSpread by which a driver's boost reserve differs, and the most a reserve may be. */
	constexpr float BoostReserveSpreadShare = 0.5f;
	constexpr float MaxBoostReserve = 0.9f;

	TAutoConsoleVariable<float> CVarOvertakeMinCharge(
		TEXT("ch.AI.OvertakeMinCharge"), -1.f,
		TEXT("Override every computer driver's OvertakeMinCharge (boost meter needed to start a pass after queueing; 0 = none). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarOvertakeMinSlipstream(
		TEXT("ch.AI.OvertakeMinSlipstream"), -1.f,
		TEXT("Override every computer driver's OvertakeMinSlipstream (slipstream 0..1 that also starts a pass after queueing; 0 = the wake does not count). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarOvertakePullOutGap(
		TEXT("ch.AI.OvertakePullOutGap"), -1.f,
		TEXT("Override every computer driver's OvertakePullOutGap (cm behind the car at which a pass after queueing may start; 0 = anywhere). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarOvertakeGiveUpTime(
		TEXT("ch.AI.OvertakeGiveUpTime"), -1.f,
		TEXT("Override every computer driver's OvertakeGiveUpTime (s after which a pass that came no closer is given up; 0 = never). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarDriftTightness(
		TEXT("ch.AI.DriftTightness"), -1.f,
		TEXT("Override every computer driver's DriftTightnessMargin (0.5 or more; below 1 the driver also drifts corners gentler than a drift's own turn). Below 0.5 = the difficulty's own value."), ECVF_Cheat);

	/** ch.AI.DriftTightness overrides from this value up. */
	constexpr float MinDriftTightnessOverride = 0.5f;

	TAutoConsoleVariable<int32> CVarDriftNoBrake(
		TEXT("ch.AI.DriftNoBrake"), -1,
		TEXT("Override every computer driver's bDriftWithoutBraking (1 = no braking for a corner it drifts, 0 = brakes as for any corner). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarDriftBrakeRadius(
		TEXT("ch.AI.DriftBrakeRadius"), -1.f,
		TEXT("Override every computer driver's DriftBrakeRadius (cm: a drifted corner tighter than this is braked for; 0 = never). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarDriftInsideRoom(
		TEXT("ch.AI.DriftInsideRoom"), -1.f,
		TEXT("Override every computer driver's DriftInsideRoom (cm of room to the inside edge of the track a drift needs to start; 0 = does not look). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarWallApproachTime(
		TEXT("ch.AI.WallApproachTime"), -1.f,
		TEXT("Override every computer driver's WallApproachTime (s of its own sideways speed kept as extra room to the wall it moves towards; 0 = none). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarDriftWallRelease(
		TEXT("ch.AI.DriftWallRelease"), -1.f,
		TEXT("Override every computer driver's DriftWallRelease (cm to a wall at which it lets go of a drift; 0 = does not look). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarStrongDrift(
		TEXT("ch.AI.StrongDrift"), -1,
		TEXT("Override every computer driver's bUseStrongDrift (0 / 1). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarDriftMaxSlip(
		TEXT("ch.AI.DriftMaxSlip"), -1.f,
		TEXT("Override every computer driver's DriftMaxSlipAngle (degrees). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarDriftMinCornerTime(
		TEXT("ch.AI.DriftMinCornerTime"), -1.f,
		TEXT("Override every computer driver's DriftMinCornerTime (s a corner must last to be drifted). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarDriftMinCurvature(
		TEXT("ch.AI.DriftMinCurvature"), -1.f,
		TEXT("Test helper: >= 0 makes every computer driver drift corners at least this curved (1/cm), whatever its difficulty. Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarTopSpeedFactor(
		TEXT("ch.AI.TopSpeedFactor"), -1.f,
		TEXT("Override every computer driver's TopSpeedFactor (share of the car's top speed it drives at). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarMistakeChance(
		TEXT("ch.AI.MistakeChance"), -1.f,
		TEXT("Override every computer driver's MistakeChance (chance of a slip per corner; 0 = none). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarWallHugClearance(
		TEXT("ch.AI.WallHugClearance"), -1.f,
		TEXT("Override every computer driver's WallHugClearance (cm from the wall it runs along for boost; 0 = does not). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarWallHugShare(
		TEXT("ch.AI.WallHugShare"), -1.f,
		TEXT("Override every computer driver's WallHugShare (share of the drivers that run along the wall for boost). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarCornerAcceleration(
		TEXT("ch.AI.CornerAcceleration"), -1.f,
		TEXT("Override every computer driver's CornerAcceleration (cm/s2 of sideways acceleration it allows itself in a corner). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarCornerSteeringShare(
		TEXT("ch.AI.CornerSteeringShare"), -1.f,
		TEXT("Override every computer driver's CornerSteeringShare (share of the car's turn rate it plans a corner with). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarPlannedBraking(
		TEXT("ch.AI.PlannedBraking"), -1.f,
		TEXT("Override every computer driver's PlannedBraking (cm/s2 it counts on when braking for a corner). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarApexOffset(
		TEXT("ch.AI.ApexOffset"), -1.f,
		TEXT("Override every computer driver's ApexOffset (cm towards the inside of a corner). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarApexFullCurvature(
		TEXT("ch.AI.ApexFullCurvature"), -1.f,
		TEXT("Override every computer driver's ApexFullCurvature (1/cm, curvature from which the whole apex offset is used). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarBoostMaxCurvature(
		TEXT("ch.AI.BoostMaxCurvature"), -1.f,
		TEXT("Override every computer driver's BoostMaxCurvature (1/cm, the tightest bend it boosts in). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarBoostMinCharge(
		TEXT("ch.AI.BoostMinCharge"), -1.f,
		TEXT("Override every computer driver's BoostMinCharge (meter it waits for before a boost). Negative = the difficulty's own value."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarDebugAI(
		TEXT("ch.Debug.AI"), 0,
		TEXT("1 = draw every computer driver's aim point, target speed, state and rubber-band factor."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarAILog(
		TEXT("ch.Debug.AILog"), 0.f,
		TEXT("Seconds between AI_STEP log lines of every computer driver (line, aim, wall gap, buttons). 0 = off."), ECVF_Cheat);

	const FName RubberBandSource(TEXT("AI.RubberBand"));

	constexpr float AIKmhToCmPerSecond = 100000.f / 3600.f;
	constexpr float AICmPerSecondToKmh = 1.f / AIKmhToCmPerSecond;

	// The steering-by-speed curve is sampled at this many points over speed / top speed = 0 .. this range.
	constexpr int32 AISteeringSamples = 16;
	constexpr float AISteeringSampleRange = 1.5f;

	// Limits for values bent by a driver's personality.
	constexpr float MinTopSpeedFactor = 0.3f;
	constexpr float MinBoostStartCharge = 0.1f;
	constexpr float MinCornerSteeringShare = 0.2f;

	// Track zones, as a driver judges them.
	/** An Energy Dock is worth lining up for while the meter is below this. */
	constexpr float ZoneDockMaxCharge = 0.9f;
	/** Arrows Pad: its arrows count as pushing along (or against) the track from this share of their push. */
	constexpr float ZoneArrowMinAlong = 0.5f;
	/** Magnetonium: the driver goes around this share of its reach (the pull is weak further out). */
	constexpr float ZoneMagnetAvoidShare = 0.5f;

	// Debug drawing only.
	constexpr float AIDebugPointSize = 14.f;
	constexpr float AIDebugTextHeight = 220.f;
}

ARaceAIController::ARaceAIController()
{
	PrimaryActorTick.bCanEverTick = true;

}

void ARaceAIController::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Computer drivers get a player state too, so standings and results treat every driver alike.
	if (IsValid(this) && GetWorld() && GetWorld()->IsGameWorld())
	{
		InitPlayerState();
	}
}

void ARaceAIController::Configure(const UAIDifficultyData* InDifficulty, int32 InSeed)
{
	Difficulty = InDifficulty;

	// The same seed always gives the same driver: nothing random happens while driving (mistakes are
	// rolled from MistakeSeed, the lap and the place on the track). The order of the draws is fixed.
	// The seed is scrambled first: neighbouring seeds (grid slots 1, 2, 3 ...) would otherwise give neighbouring drivers.
	// ch.AI.TestSeed gives the same grid other drivers, so a measurement can be repeated over several races.
	const int32 TestSeed = CVarTestSeed.GetValueOnGameThread();
	const uint32 DriverSeed = TestSeed != 0 ? HashCombineFast(static_cast<uint32>(InSeed), static_cast<uint32>(TestSeed)) : static_cast<uint32>(InSeed);
	FRandomStream Stream(static_cast<int32>(MurmurFinalize32(DriverSeed)));
	Personality.LineBias = Stream.FRandRange(-1.f, 1.f);
	Personality.Courage = Stream.FRandRange(-1.f, 1.f);
	Personality.Pace = Stream.FRand();
	Personality.WallHugDraw = Stream.FRand();
	Personality.WallCaution = Stream.FRand();
	Personality.BoostPatience = Stream.FRandRange(-1.f, 1.f);
	Personality.MistakeSeed = static_cast<int32>(Stream.GetUnsignedInt());
	Personality.Aggression = Stream.FRand();
	Personality.StartDraw = Stream.FRand();
}

TOptional<FVehicleRespawn> ARaceAIController::TakeRespawn()
{
	TOptional<FVehicleRespawn> Out = PendingRespawn;
	PendingRespawn.Reset();
	return Out;
}

TOptional<bool> ARaceAIController::GetStartThrottle(float TimeToStart, float StartBoostWindow)
{
	// Standing by on a human's car: the human drives the start.
	if (bOnlyAfterFinish && !bTookOver)
	{
		return {};
	}
	// A driver who gets the start right presses halfway into the window; the others press only at GO.
	const bool bPerfect = Personality.StartDraw < GetDifficulty()->StartBoostChance;
	return bPerfect && TimeToStart >= 0.f && TimeToStart <= StartBoostWindow * AIStartPressShare;
}

const UAIDifficultyData* ARaceAIController::GetDifficulty() const
{
	return Difficulty ? Difficulty.Get() : GetDefault<UAIDifficultyData>();
}

void ARaceAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	TakeVehicle(Cast<ARaceVehicle>(InPawn), /*bInOnlyAfterFinish=*/false);
}

void ARaceAIController::DriveAfterFinish(ARaceVehicle* Vehicle)
{
	TakeVehicle(Vehicle, /*bInOnlyAfterFinish=*/true);
}

void ARaceAIController::TakeVehicle(ARaceVehicle* Vehicle, bool bInOnlyAfterFinish)
{
	DrivenVehicle = Vehicle;
	ZoneTable.Reset();
	// How long this driver waits for a good moment to use the car's ability (not the stand-by driver of a human's car).
	if (Vehicle && !bInOnlyAfterFinish && Vehicle->GetAbility())
	{
		Vehicle->GetAbility()->SetAIPatience(GetDifficulty()->AbilityPatience);
	}
	bOnlyAfterFinish = bInOnlyAfterFinish;
	bTookOver = false;
	RacerId = INDEX_NONE;
	VehicleName = GetNameSafe(Vehicle);
	LapStats = FLapStats();
	StatsLap = INDEX_NONE;
	ForcePassLog = FForcePassLog();
	CornerLog = FCornerLog();
	BoostLog = FBoostLog();
	StatsForcePassRemaining = -1.f;

	const UCharacterDefinition* StyleCharacter = Vehicle ? Vehicle->GetCharacter() : nullptr;
	CharacterStyle = StyleCharacter && StyleCharacter->AIStyle ? StyleCharacter->AIStyle->Style : FAIDriverStyle();
	bStyleLogged = bInOnlyAfterFinish;

	// Who drives this car (not for the stand-by driver of a human's car: it may never drive).
	if (Vehicle && !bInOnlyAfterFinish)
	{
		UE_LOG(LogCosmicRace, Log, TEXT("AI_DRIVER %s character=%s line=%.2f courage=%.2f pace=%.2f wallHug=%.2f wallCaution=%.2f boostPatience=%.2f aggression=%.2f"),
			*VehicleName, *GetNameSafe(Vehicle->GetCharacter()), Personality.LineBias, Personality.Courage, Personality.Pace, Personality.WallHugDraw, Personality.WallCaution,
			Personality.BoostPatience, Personality.Aggression);
	}

	Track = ATrackSplineActor::FindTable(GetWorld());
	// The rule for a fall is the race's, the same as for a human's car.
	const URaceTuningData* RaceTuning = GetDefault<UCosmicHotshotsSettings>()->RaceTuning.LoadSynchronous();
	if (!RaceTuning)
	{
		RaceTuning = GetDefault<URaceTuningData>();
	}
	FallDepth = RaceTuning->FallDepth;
	FallTime = RaceTuning->FallTime;
	FallEdgeInset = RaceTuning->FallEdgeInset;
	FallGapReach = RaceTuning->FallGapReach;

	// Where the item boxes are along the track. They exist by now: boxes are placed before the drivers.
	BoxSpots.Reset();
	if (Track.IsValid())
	{
		TArray<const AItemBox*> BoxActors;
		for (TActorIterator<AItemBox> It(GetWorld()); It; ++It)
		{
			BoxActors.Add(*It);
		}
		BoxActors.Sort([](const AItemBox& A, const AItemBox& B) { return A.GetName() < B.GetName(); });
		for (const AItemBox* Box : BoxActors)
		{
			const FTrackProjection Projection = Track->Project(Box->GetActorLocation());
			FRaceAIBoxSpot& Spot = BoxSpots.AddDefaulted_GetRef();
			Spot.TrackDistance = Projection.Distance;
			Spot.LateralOffset = Projection.LateralOffset;
		}
	}
	SteeringBySpeedSamples.Reset();
	if (Vehicle)
	{
		if (const UVehicleTuningData* Tuning = Vehicle->GetStats()->GetTuning())
		{
			const FRichCurve* SteeringCurve = Tuning->SteeringBySpeed.GetRichCurveConst();
			for (int32 Index = 0; Index < AISteeringSamples; ++Index)
			{
				SteeringBySpeedSamples.Add(SteeringCurve->Eval(AISteeringSampleRange * Index / (AISteeringSamples - 1), 1.f));
			}
		}
		Vehicle->GetHoverMovement()->SetStepInputSource(this);
		// The same drift as human drivers (brake trigger drift feel): computer drivers use the same physics.
		Vehicle->GetHoverMovement()->SetTriggerDriftFeel(CVarClassicDrift.GetValueOnGameThread() == 0);
	}
}

void ARaceAIController::ReleaseVehicle()
{
	if (const ARaceVehicle* Vehicle = DrivenVehicle.Get())
	{
		Vehicle->GetHoverMovement()->ClearStepInputSource(this);
	}
	DrivenVehicle = nullptr;
	RacerId = INDEX_NONE;
}

bool ARaceAIController::WantsControl(const FVehicleStepInputContext& Context)
{
	if (!bOnlyAfterFinish || bTookOver)
	{
		return true;
	}

	// Standing by on a human's car: take over once that car has finished the race (state after the previous step).
	const FRaceStepView* Race = FindRaceView(Context.SimTime);
	bTookOver = Race && Race->Racers.IsValidIndex(RacerId) && Race->Racers[RacerId].bFinished;
	return bTookOver;
}

const FRaceStepView* ARaceAIController::FindRaceView(float SimTime)
{
	if (!Tracker.IsValid())
	{
		const ARaceGameState* RaceState = GetWorld() ? GetWorld()->GetGameState<ARaceGameState>() : nullptr;
		Tracker = RaceState ? RaceState->GetTracker() : nullptr;
	}
	const URaceTrackerComponent* RaceTracker = Tracker.Get();
	if (!RaceTracker)
	{
		return nullptr;
	}
	if (RacerId == INDEX_NONE)
	{
		RacerId = RaceTracker->FindRacerId(DrivenVehicle.Get());
	}
	return &RaceTracker->GetViewForStep(SimTime);
}

void ARaceAIController::OnUnPossess()
{
	ReleaseVehicle();

	Super::OnUnPossess();
}

void ARaceAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseVehicle();

	Super::EndPlay(EndPlayReason);
}

FRaceAIDriverParams ARaceAIController::BuildParams(const FVehicleStepInputContext& Context) const
{
	const UAIDifficultyData* Data = GetDifficulty();
	const ARaceVehicle* Vehicle = DrivenVehicle.Get();

	// The character's driving style (the test overrides are set after the race has begun, so it is worked
	// out per step and logged once). Every trait at 0 leaves each value below exactly as it was.
	const FAIDriverStyle Style = GetStyle();

	FRaceAIDriverParams Params;
	if (Vehicle)
	{
		// Final top speed: character, passives and rubber banding included, so the driver uses what the car can do.
		Params.TopSpeed = Vehicle->GetStats()->GetMaxSpeedKmh() * AIKmhToCmPerSecond;
		if (const UVehicleTuningData* Tuning = Vehicle->GetStats()->GetTuning())
		{
			Params.DriftMinSpeed = Tuning->DriftMinSpeedKmh * AIKmhToCmPerSecond;
			Params.BoostTopSpeed = Tuning->BoostMaxSpeedKmh * AIKmhToCmPerSecond;
			Params.DriftCriticalSlipAngle = Tuning->DriftCriticalSlipAngle;
			Params.BodyHalfWidth = static_cast<float>(Vehicle->GetHullSize().Y) * 0.5f;
			// The drift values the car's physics really uses (dev overrides included), so the driver plans with them.
			const UHoverMovementComponent::FDriftModel Drift = Vehicle->GetHoverMovement()->GetDriftModel();
			Params.DriftMinTurn = Drift.MinTurn;
			Params.DriftYawMultiplier = Drift.YawMultiplier;
			Params.DriftGrip = Drift.Grip * Vehicle->GetStats()->GetModifiers().Grip;
			Params.StrongDriftYawScale = Drift.StrongYawScale;
			Params.DriftStickSlide = Drift.StickSlide;

			// Steering: the sim looks up the full-lock turn rate at any speed, like the car's own physics.
			Params.FullYawRate = FMath::DegreesToRadians(Tuning->MaxYawRate) * Vehicle->GetStats()->GetModifiers().Steering;
			Params.SteeringBySpeed = SteeringBySpeedSamples;
			Params.SteeringSampleRange = AISteeringSampleRange;
		}
	}
	if (Track.IsValid())
	{
		// The road from here to where the car is in WidthLookAheadTime seconds: a narrowing ahead already counts.
		const float RoadHalfWidth = DriverState.TrackDistance >= 0.f
			? Track->GetNarrowestHalfWidth(DriverState.TrackDistance, static_cast<float>(Context.Velocity.Size()) * WidthLookAheadTime, DriverState.DriveLine)
			: Track->GetHalfWidth();
		Params.TrackHalfWidth = RoadHalfWidth;
		// (A safe driver keeps more room to the wall.)
		Params.UsableHalfWidth = FMath::Max(RoadHalfWidth - Data->WallMargin - Style.Safe * StyleSafeWallRoom, 0.f);
		// An edge without a wall anywhere on that stretch: more room is kept on that side.
		const float OpenMargin = CVarOpenEdgeMargin.GetValueOnAnyThread() >= 0.f ? CVarOpenEdgeMargin.GetValueOnAnyThread() : Data->OpenEdgeMargin;
		const float OpenInset = FMath::Max(OpenMargin - Data->WallMargin, 0.f);
		const float OpenLookAhead = static_cast<float>(Context.Velocity.Size()) * WidthLookAheadTime;
		// (A driver turning into a branch goes THROUGH the opening in the main road's wall, which counts as an open edge.)
		const bool bKnowsPlace = DriverState.TrackDistance >= 0.f && OpenInset > 0.f && DriverState.DriveLine == 0;
		Params.OpenEdgeInsetLeft = bKnowsPlace && Track->IsEdgeOpenWithin(DriverState.TrackDistance, OpenLookAhead, false) ? OpenInset : 0.f;
		Params.OpenEdgeInsetRight = bKnowsPlace && Track->IsEdgeOpenWithin(DriverState.TrackDistance, OpenLookAhead, true) ? OpenInset : 0.f;
	}

	if (!bStyleLogged)
	{
		bStyleLogged = true;
		UE_LOG(LogCosmicRace, Log, TEXT("AI_STYLE %s drifter=%.2f boxHunter=%.2f safe=%.2f booster=%.2f fighter=%.2f styleOf=%s"),
			*VehicleName, Style.Drifter, Style.BoxHunter, Style.Safe, Style.Booster, Style.Fighter,
			CVarRandomStyles.GetValueOnAnyThread() != 0 ? *ShuffledStyleName : TEXT("own"));
	}

	// Difficulty, bent by this driver's personality.
	const auto OverrideOr = [](const TAutoConsoleVariable<float>& Override, float Value)
	{
		return Override.GetValueOnAnyThread() >= 0.f ? Override.GetValueOnAnyThread() : Value;
	};
	const float Courage = 1.f + Personality.Courage * Data->CornerCourageSpread;
	Params.TopSpeedFactor = FMath::Max(OverrideOr(CVarTopSpeedFactor, Data->TopSpeedFactor) - Personality.Pace * Data->TopSpeedSpread, MinTopSpeedFactor);
	Params.CornerAcceleration = OverrideOr(CVarCornerAcceleration, Data->CornerAcceleration) * Courage;
	Params.CornerSteeringShare = FMath::Clamp(OverrideOr(CVarCornerSteeringShare, Data->CornerSteeringShare) * Courage, MinCornerSteeringShare, 1.f);
	Params.PlannedBraking = OverrideOr(CVarPlannedBraking, Data->PlannedBraking) * Courage;
	Params.ApexOffset = OverrideOr(CVarApexOffset, Data->ApexOffset);
	Params.ApexFullCurvature = OverrideOr(CVarApexFullCurvature, Data->ApexFullCurvature);
	// (A safe driver's own line is nearer the middle.)
	Params.PersonalOffset = Personality.LineBias * Data->PersonalLineSpread * (1.f - Style.Safe * StyleSafeLineShare);
	Params.LineChangeSpeed = Data->LineChangeSpeed;
	Params.SteeringSpeed = Data->SteeringSpeed;
	Params.bUseDrift = Data->bUseDrift;
	// (A drifter drifts gentler corners too.)
	Params.DriftMinCurvature = Data->DriftMinCurvature * (1.f - Style.Drifter * StyleDrifterCurvatureShare);
#if !UE_BUILD_SHIPPING
	// Test helper: drift corners gentler than the difficulty allows (the test track has no tight ones).
	if (CVarDriftMinCurvature.GetValueOnAnyThread() >= 0.f)
	{
		Params.bUseDrift = true;
		Params.DriftMinCurvature = CVarDriftMinCurvature.GetValueOnAnyThread();
	}
#endif
	// (A drifter enters a drift with less in hand: more corners count as ones it can drift.)
	const float BaseTightness = CVarDriftTightness.GetValueOnAnyThread() >= MinDriftTightnessOverride ? CVarDriftTightness.GetValueOnAnyThread() : Data->DriftTightnessMargin;
	Params.DriftTightnessMargin = FMath::Lerp(BaseTightness, FMath::Min(BaseTightness, StyleDrifterTightness), Style.Drifter);
	Params.bDriftWithoutBraking = CVarDriftNoBrake.GetValueOnAnyThread() >= 0 ? CVarDriftNoBrake.GetValueOnAnyThread() != 0 : Data->bDriftWithoutBraking;
	Params.WallApproachTime = CVarWallApproachTime.GetValueOnAnyThread() >= 0.f ? CVarWallApproachTime.GetValueOnAnyThread() : Data->WallApproachTime;
	Params.DriftInsideRoom = CVarDriftInsideRoom.GetValueOnAnyThread() >= 0.f ? CVarDriftInsideRoom.GetValueOnAnyThread() : Data->DriftInsideRoom;
	Params.DriftBrakeRadius = CVarDriftBrakeRadius.GetValueOnAnyThread() >= 0.f ? CVarDriftBrakeRadius.GetValueOnAnyThread() : Data->DriftBrakeRadius;
	Params.DriftWallRelease = CVarDriftWallRelease.GetValueOnAnyThread() >= 0.f ? CVarDriftWallRelease.GetValueOnAnyThread() : Data->DriftWallRelease;
	Params.bUseStrongDrift = CVarStrongDrift.GetValueOnAnyThread() >= 0 ? CVarStrongDrift.GetValueOnAnyThread() != 0 : Data->bUseStrongDrift;
	Params.StrongDriftMinCornerTime = Data->StrongDriftMinCornerTime;
	Params.SlipstreamSeek = CVarSlipstreamSeek.GetValueOnAnyThread() >= 0.f ? FMath::Min(CVarSlipstreamSeek.GetValueOnAnyThread(), 1.f) : Data->SlipstreamSeek;
	Params.SlipstreamSeekRange = Data->SlipstreamSeekRange;
	Params.DriftMaxSlipAngle = CVarDriftMaxSlip.GetValueOnAnyThread() >= 0.f ? CVarDriftMaxSlip.GetValueOnAnyThread() : Data->DriftMaxSlipAngle;
	// (A drifter drifts shorter corners too.)
	Params.DriftMinCornerTime = (CVarDriftMinCornerTime.GetValueOnAnyThread() >= 0.f ? CVarDriftMinCornerTime.GetValueOnAnyThread() : Data->DriftMinCornerTime) * (1.f - Style.Drifter * StyleDrifterCornerTimeShare);
	Params.BoostMaxCurvature = OverrideOr(CVarBoostMaxCurvature, Data->BoostMaxCurvature);
	const float HugClearance = OverrideOr(CVarWallHugClearance, Data->WallHugClearance);
	// (A safe driver hugs no wall.)
	const bool bHugsWalls = HugClearance > 0.f && Personality.WallHugDraw < OverrideOr(CVarWallHugShare, Data->WallHugShare) * (1.f - Style.Safe);
	Params.WallHugClearance = bHugsWalls ? HugClearance + Personality.WallCaution * Data->WallHugClearanceSpread : 0.f;
	// A fighter defends its line and takes the inside as the most aggressive driver does; a safe one does neither.
	const float Aggression = FMath::Lerp(FMath::Lerp(Personality.Aggression, 1.f, Style.Fighter), 0.f, Style.Safe);
	Params.DefendShift = Data->DefendMaxShift * Aggression;
	Params.InsidePassShare = 1.f - Aggression;
	Params.OvertakeBoostCharge = Data->OvertakeBoostCharge;
	// A fighter forces a pass after queueing behind a car, the sooner the more of a fighter it is (the
	// difficulties themselves have no forced pass: OvertakePatience 0).
	const float BasePatience = CVarOvertakePatience.GetValueOnAnyThread() >= 0.f ? CVarOvertakePatience.GetValueOnAnyThread() : Data->OvertakePatience;
	const float StylePatience = Style.Fighter > 0.f && BasePatience <= 0.f ? FMath::Lerp(StyleFighterPatienceWeak, StyleFighterPatienceFull, Style.Fighter) : BasePatience;
	Params.OvertakePatience = StylePatience
		* FMath::Lerp(OvertakePatienceCareful, OvertakePatienceAggressive, Aggression);
	// The reserve differs a little from driver to driver, like the meter they start a boost with.
	// (A fighter keeps a store for passing: a boost on a clear straight only spends what is above it.)
	const float Reserve = FMath::Max(OverrideOr(CVarBoostReserve, Data->BoostReserve), Style.Fighter * StyleFighterBoostStore);
	// --- Short cuts over slow ground beside the road (the booster's second half).
	float ShortcutReserve = 0.f;
	const float OwnBooster = CVarStyleBooster.GetValueOnAnyThread() >= 0.f ? CVarStyleBooster.GetValueOnAnyThread()
		: (CVarRandomStyles.GetValueOnAnyThread() != 0 ? ShuffledStyle : CharacterStyle).Booster;
	if (Track && Track->HasStrips() && DriverState.TrackDistance >= 0.f && Style.Booster > 0.f && OwnBooster >= StyleShortcutMinBooster
		&& CVarShortcuts.GetValueOnAnyThread() != 0)
	{
		const float Here = DriverState.TrackDistance;
		const float ShortcutSpeed = static_cast<float>(Context.Velocity.Size());
		const float MinCharge = OverrideOr(CVarShortcutMinCharge, FMath::Lerp(ShortcutMinChargeWeak, ShortcutMinChargeFull, Style.Booster));
		// Slow ground on the inside of the bend at Distance: how far past the road's edge a line can go there (0 = no short cut).
		const auto DepthAt = [this, &Params](float Distance, float& OutSide)
		{
			const float Curvature = Track->GetCurvatureAtDistance(Distance);
			OutSide = Curvature >= 0.f ? 1.f : -1.f;
			if (FMath::Abs(Curvature) < ShortcutMinCurvature)
			{
				return 0.f;
			}
			return FMath::Min(Track->GetStripWidth(Distance, OutSide > 0.f) - Params.BodyHalfWidth - ShortcutWallRoom, ShortcutMaxDepth);
		};
		// Here: the narrowest of the next second, so the line is back on the road before the slow ground ends.
		float Side = 0.f;
		float Depth = DepthAt(Here, Side);
		const float LookAhead = ShortcutSpeed * ShortcutLookAheadTime;
		for (float Ahead = ShortcutSampleStep; Ahead <= LookAhead && Depth >= ShortcutMinDepth; Ahead += ShortcutSampleStep)
		{
			float SideAhead = 0.f;
			const float DepthAhead = DepthAt(Here + Ahead, SideAhead);
			Depth = SideAhead == Side ? FMath::Min(Depth, DepthAhead) : 0.f;
		}
		if (Depth >= ShortcutMinDepth)
		{
			Params.ShortcutSide = Side;
			Params.ShortcutDepth = Depth;
			Params.ShortcutMinCharge = MinCharge;
		}
		// Coming up: keep the meter it needs.
		for (float Ahead = 0.f; Ahead <= ShortcutSpeed * ShortcutSaveTime && ShortcutReserve <= 0.f; Ahead += ShortcutSampleStep)
		{
			float SideAhead = 0.f;
			if (DepthAt(Here + Ahead, SideAhead) >= ShortcutMinDepth)
			{
				ShortcutReserve = MinCharge;
			}
		}
	}
	if (ShortcutReserve > 0.f)
	{
		Params.BoostReserve = FMath::Min(FMath::Max(Reserve, ShortcutReserve), MaxBoostReserve);
	}
	else
	{
		Params.BoostReserve = Reserve > 0.f ? FMath::Clamp(Reserve + Personality.BoostPatience * Data->BoostChargeSpread * BoostReserveSpreadShare, 0.f, MaxBoostReserve) : 0.f;
	}
	Params.BoostStartHeadroom = OverrideOr(CVarBoostStartHeadroom, Data->BoostStartHeadroomKmh) * AIKmhToCmPerSecond;
	// (A fighter boosts past a car beside its lane and boosts away from one closing in.)
	Params.BoostPassRange = FMath::Max(OverrideOr(CVarBoostPassRange, Data->BoostPassRange), Style.Fighter * StyleFighterPassRange);
	// (A drifter boosts out of a drift that left it slow.)
	Params.BoostExitSpeedShare = FMath::Max(OverrideOr(CVarBoostExitSpeedShare, Data->BoostExitSpeedShare), Style.Drifter * StyleDrifterExitSpeedShare);
	Params.BoostDefendRange = FMath::Max(OverrideOr(CVarBoostDefendRange, Data->BoostDefendRange), Style.Fighter * StyleFighterDefendRange);
	Params.OvertakeMinCharge = OverrideOr(CVarOvertakeMinCharge, Data->OvertakeMinCharge);
	Params.OvertakeMinSlipstream = OverrideOr(CVarOvertakeMinSlipstream, Data->OvertakeMinSlipstream);
	Params.OvertakePullOutGap = OverrideOr(CVarOvertakePullOutGap, Data->OvertakePullOutGap);
	Params.OvertakeGiveUpTime = OverrideOr(CVarOvertakeGiveUpTime, Data->OvertakeGiveUpTime);
	Params.MistakeChance = OverrideOr(CVarMistakeChance, Data->MistakeChance);
	Params.MistakeLiftTime = Data->MistakeLiftTime;
	Params.MistakeWideOffset = Data->MistakeWideOffset;
	Params.MistakeSeed = Personality.MistakeSeed;
	// (A box hunter leaves its line further for a box.)
	Params.ItemBoxMaxSidestep = FMath::Lerp(Data->ItemBoxMaxSidestep, FMath::Max(Data->ItemBoxMaxSidestep, StyleBoxHunterSidestep), Style.BoxHunter);
	Params.ZoneLookAheadTime = CVarZoneAwareness.GetValueOnAnyThread() != 0 ? Data->ZoneLookAheadTime : 0.f;
	Params.SolidLookAheadTime = SolidLookAheadTime;
	Params.ZoneMaxSidestep = Data->ZoneMaxSidestep;
	const bool bMalwareAware = CVarMalwareAwareness.GetValueOnAnyThread() != 0;
	Params.MalwareChaseRange = bMalwareAware ? Data->MalwareChaseRange : 0.f;
	Params.MalwareClearance = bMalwareAware ? Data->MalwareClearance : 0.f;
	Params.MalwareAvoidLength = Data->MalwareAvoidLength;
	Params.MalwareAvoidWidth = Data->MalwareAvoidWidth;
	Params.MalwareBrakeRange = bMalwareAware ? Data->MalwareBrakeRange : 0.f;
	Params.MalwareBrakeSpeedDrop = Data->MalwareBrakeSpeedDrop;
	Params.MalwareBrakeMinSpeed = Data->MalwareBrakeMinSpeed;
	Params.MalwareFleeRange = bMalwareAware ? Data->MalwareFleeRange : 0.f;
	Params.bUseBoost = Data->bUseBoost;
	// (A booster waits for more in the meter, so its boosts on a straight are longer.)
	Params.BoostMinCharge = FMath::Clamp(OverrideOr(CVarBoostMinCharge, Data->BoostMinCharge) + Personality.BoostPatience * Data->BoostChargeSpread + Style.Booster * StyleBoosterMinCharge, MinBoostStartCharge, 1.f);
	return Params;
}

void ARaceAIController::AssignShuffledStyles(const TArray<ARaceAIController*>& Drivers, int32 RaceSeed)
{
	// The styles of the roster's characters, in roster order.
	TArray<const UCharacterDefinition*> Styled;
	for (const TSoftObjectPtr<UCharacterDefinition>& Entry : GetDefault<UCosmicHotshotsSettings>()->Characters)
	{
		const UCharacterDefinition* Character = Entry.LoadSynchronous();
		if (Character && Character->AIStyle)
		{
			Styled.Add(Character);
		}
	}
	if (Styled.IsEmpty())
	{
		return;
	}
	// Shuffled by the race's seed (and the test seed, so a measurement over seeds gets other hand-outs).
	FRandomStream Stream(static_cast<int32>(MurmurFinalize32(HashCombineFast(static_cast<uint32>(RaceSeed), static_cast<uint32>(CVarTestSeed.GetValueOnGameThread())))));
	for (int32 Index = Styled.Num() - 1; Index > 0; --Index)
	{
		Styled.Swap(Index, Stream.RandRange(0, Index));
	}
	for (int32 Index = 0; Index < Drivers.Num(); ++Index)
	{
		if (ARaceAIController* Driver = Drivers[Index])
		{
			const UCharacterDefinition* Source = Styled[Index % Styled.Num()];
			Driver->ShuffledStyle = Source->AIStyle->Style;
			Driver->ShuffledStyleName = GetNameSafe(Source);
		}
	}
}

FAIDriverStyle ARaceAIController::GetStyle() const
{
	if (CVarStyles.GetValueOnAnyThread() == 0)
	{
		return FAIDriverStyle();
	}
	const auto TraitOr = [](const TAutoConsoleVariable<float>& Override, float Value)
	{
		return Override.GetValueOnAnyThread() >= 0.f ? Override.GetValueOnAnyThread() : Value;
	};
	FAIDriverStyle Style;
	const FAIDriverStyle& Base = CVarRandomStyles.GetValueOnAnyThread() != 0 ? ShuffledStyle : CharacterStyle;
	Style.Drifter = TraitOr(CVarStyleDrifter, Base.Drifter);
	Style.BoxHunter = TraitOr(CVarStyleBoxHunter, Base.BoxHunter);
	Style.Safe = TraitOr(CVarStyleSafe, Base.Safe);
	Style.Booster = TraitOr(CVarStyleBooster, Base.Booster);
	Style.Fighter = TraitOr(CVarStyleFighter, Base.Fighter);
	return Style.Scaled(TraitOr(CVarStyleStrength, GetDifficulty()->StyleStrength));
}

void ARaceAIController::UpdateTrapSpots(float SimTime, float Speed)
{
	GateSpots.Reset();
	// Solid things on the road (a huge rock): round spots to drive around, as a mine is, with the car's whole body.
	if (CVarObstacleAwareness.GetValueOnAnyThread() != 0)
	{
		for (const FTrackObstacle& Obstacle : Track->GetObstacles())
		{
			FRaceAIZoneSpot& Spot = ZoneSpots.AddDefaulted_GetRef();
			Spot.TrackDistance = Obstacle.Distance;
			Spot.LateralOffset = Obstacle.Lateral;
			Spot.HalfLength = Obstacle.Radius;
			Spot.HalfWidth = Obstacle.Radius;
			Spot.Kind = ERaceAIZoneKind::Avoid;
			Spot.bSolid = true;
			Spot.bSeenEarly = true;
		}
	}
	// Slow ground lying on the road (a puddle): driven around when there is room, as a zone that costs speed.
	// One that cannot be driven around (a water crossing from wall to wall) is boosted through: a boosting car
	// is not slowed by it.
	if (CVarPatchAwareness.GetValueOnAnyThread() != 0)
	{
		for (const FTrackPatch& Patch : Track->GetPatches())
		{
			FRaceAIZoneSpot& Spot = ZoneSpots.AddDefaulted_GetRef();
			const float Length = Track->WrappedDelta(Patch.Start, Patch.End);
			Spot.TrackDistance = Track->WrapDistance(Patch.Start + Length * 0.5f);
			Spot.LateralOffset = (Patch.LateralMin + Patch.LateralMax) * 0.5f;
			Spot.HalfLength = Length * 0.5f;
			Spot.HalfWidth = (Patch.LateralMax - Patch.LateralMin) * 0.5f + PatchAvoidMargin;
			Spot.SpareRoom = PatchAvoidMargin;
			Spot.Kind = ERaceAIZoneKind::Avoid;
			Spot.bBoostThrough = Patch.Surface.BoostCancelShare > 0.f;
			Spot.bSeenEarly = true;
		}
	}
	const UItemSystemComponent* Items = ItemSystem.Get();
	if (!Items || CVarTrapAwareness.GetValueOnAnyThread() == 0)
	{
		return;
	}
	double ObjectTime = 0.0;
	for (const FTrackObject& Object : Items->GetObjectsForStep(SimTime, ObjectTime))
	{
		if (Object.Type == ETrackObjectType::Trail && Object.bSpareOwner && Object.OwnerRacerId == RacerId)
		{
			// The driver's own trail does nothing to it.
			continue;
		}
		if (Object.Type == ETrackObjectType::Mine || Object.Type == ETrackObjectType::Trail)
		{
			// A mine (or a piece of a trail) goes off when the car's centre is within its radius: a round spot to drive around.
			FRaceAIZoneSpot& Spot = ZoneSpots.AddDefaulted_GetRef();
			Spot.TrackDistance = Object.TrackDistance;
			Spot.LateralOffset = Object.Lateral;
			Spot.HalfLength = Object.TriggerRadius;
			Spot.HalfWidth = Object.TriggerRadius;
			Spot.Kind = ERaceAIZoneKind::Avoid;
			Spot.bCentreOnly = true;
			continue;
		}

		// A wall: the holes where they will be when the car gets there at the speed it has now.
		const float Ahead = Track->WrappedDelta(DriverState.TrackDistance, Object.TrackDistance);
		if (Ahead <= 0.f)
		{
			continue;
		}
		const double ArrivalTime = ObjectTime + Ahead / FMath::Max(Speed, 1.f);
		FRaceAIGate& Gate = GateSpots.AddDefaulted_GetRef();
		Gate.TrackDistance = Object.TrackDistance;
		for (const FWallHole& Hole : Object.Holes)
		{
			FRaceAIGate::FHole& Seen = Gate.Holes.AddDefaulted_GetRef();
			Seen.Centre = Object.LateralCentre + Hole.GetCentre(ArrivalTime, Object.TrackHalfWidth);
			Seen.HalfRoom = FMath::Max(Hole.HalfWidth - Object.CarHalfWidth, 0.f);
		}
	}
}

void ARaceAIController::UpdateZoneSpots(float BoostCharge)
{
	ZoneSpots.Reset();
	const ARaceVehicle* Vehicle = DrivenVehicle.Get();
	if (!ZoneTable.IsValid() && Vehicle && Vehicle->GetZones())
	{
		ZoneTable = Vehicle->GetZones()->GetZoneTable();
		ZoneArrowAlong.Reset();
		if (ZoneTable.IsValid())
		{
			for (const FTrackZoneEntry& Zone : ZoneTable->Zones)
			{
				ZoneArrowAlong.Add(static_cast<float>(FVector::DotProduct(Zone.ArrowDirection, Track->GetFrameAtDistance(Zone.TrackDistance).Direction)));
			}
		}
	}
	if (!ZoneTable.IsValid())
	{
		return;
	}

	for (int32 Index = 0; Index < ZoneTable->Zones.Num(); ++Index)
	{
		const FTrackZoneEntry& Zone = ZoneTable->Zones[Index];
		const UTrackZoneDefinition* Def = Zone.Definition;
		if (!Def)
		{
			continue;
		}
		FRaceAIZoneSpot Spot;
		Spot.TrackDistance = Zone.TrackDistance;
		Spot.LateralOffset = Zone.Lateral;
		Spot.HalfLength = Def->HalfLength;
		Spot.HalfWidth = Zone.HalfWidth;

		// What the zone means to THIS driver right now.
		bool bMatters = true;
		switch (Def->Type)
		{
		case ETrackZoneType::TurboHub:
		case ETrackZoneType::WarpGate:
			Spot.Kind = ERaceAIZoneKind::Seek;
			break;
		case ETrackZoneType::EnergyDock:
			// Worth a detour only with room in the meter.
			Spot.Kind = ERaceAIZoneKind::Seek;
			bMatters = BoostCharge < ZoneDockMaxCharge;
			break;
		case ETrackZoneType::ArrowsPad:
			// Arrows that push forward help, arrows that push back hurt, arrows across the track are left alone.
			Spot.Kind = ZoneArrowAlong[Index] > 0.f ? ERaceAIZoneKind::Seek : ERaceAIZoneKind::Avoid;
			bMatters = FMath::Abs(ZoneArrowAlong[Index]) >= ZoneArrowMinAlong;
			break;
		case ETrackZoneType::DustVortex:
			Spot.Kind = ERaceAIZoneKind::Avoid;
			Spot.HalfLength = Def->Radius;
			Spot.HalfWidth = Def->Radius;
			Spot.bBoostThrough = true;
			Spot.bWeakerFurtherOut = true;
			if (Def->bCoreStops && CVarVortexEyeAwareness.GetValueOnAnyThread() != 0)
			{
				// The eye stops a car for seconds: it is what the driver goes around, seen from as far off as a
				// rock; the dust around it only slows. The eye catches a car by its centre, not by its width.
				Spot.HalfWidth = Def->CoreRadius;
				Spot.bCentreOnly = true;
				Spot.bSeenEarly = true;
			}
			break;
		case ETrackZoneType::Magnetonium:
			// The pull fades to nothing at the edge of its reach: the inner part is what is worth going around.
			Spot.Kind = ERaceAIZoneKind::Avoid;
			Spot.HalfLength = Def->Radius;
			Spot.HalfWidth = Def->Radius * ZoneMagnetAvoidShare;
			Spot.bWeakerFurtherOut = true;
			break;
		default:
			// Gravity Abyss, Meteor Cluster, Spectral Tower (its wave only helps the others).
			Spot.Kind = ERaceAIZoneKind::Avoid;
			break;
		}
		if (bMatters)
		{
			ZoneSpots.Add(Spot);
		}
	}
}

FVehicleInputState ARaceAIController::GetStepInput(const FVehicleStepInputContext& Context)
{
	if (!Track.IsValid())
	{
		return FVehicleInputState();
	}

	// The other cars, as the race tracker saw them after the previous step (the same for every car,
	// whichever one happens to step first).
	OtherCars.Reset();
	if (!Tracker.IsValid())
	{
		const ARaceGameState* RaceState = GetWorld() ? GetWorld()->GetGameState<ARaceGameState>() : nullptr;
		Tracker = RaceState ? RaceState->GetTracker() : nullptr;
	}
	if (const URaceTrackerComponent* RaceTracker = Tracker.Get())
	{
		if (RacerId == INDEX_NONE)
		{
			RacerId = RaceTracker->FindRacerId(DrivenVehicle.Get());
		}
		const FRaceStepView& Race = RaceTracker->GetViewForStep(Context.SimTime);
		for (int32 Id = 0; Id < Race.Racers.Num(); ++Id)
		{
			const FRaceStepRacer& Racer = Race.Racers[Id];
			// A car on another line (a branch against the main road) is on another road: it is not in the way.
			if (Id == RacerId || !Racer.bInRace || Racer.Line != DriverState.Line)
			{
				continue;
			}
			FRaceAIOtherCar& Other = OtherCars.AddDefaulted_GetRef();
			Other.RacerId = Id;
			Other.Line = Racer.Line;
			Other.TrackDistance = Racer.TrackDistance;
			Other.LateralOffset = Racer.LateralOffset;
			Other.Speed = Racer.ProgressSpeed;
			Other.bMalware = Racer.bMalware;
			Other.bCanTakeMalware = !Racer.bFinished;
		}
	}

	UpdateRubberBand(Context);
	UpdateLapStats(Context);

	FRaceAIDriverInput Input;
	Input.Location = Context.Location;
	Input.Rotation = Context.Rotation;
	Input.Velocity = Context.Velocity;
	Input.DeltaTime = Context.DeltaTime;
	Input.ElapsedSimTime = Context.ElapsedSimTime;
	Input.BoostCharge = Context.State ? Context.State->DriftBoost.BoostCharge : 0.f;
	Input.bBoosting = Context.State && Context.State->DriftBoost.bBoosting;
	Input.bJetBoosting = Context.State && Context.State->DriftBoost.IsJetBoosting();
	Input.SlipstreamLevel = Context.State ? Context.State->DriftBoost.SlipstreamLevel : 0.f;
	Input.DriftDirection = Context.State && Context.State->DriftBoost.bDrifting ? Context.State->DriftBoost.DriftDirection : 0.f;
	if (Context.State)
	{
		Input.WallClearanceLeft = Context.State->WallProbes[0].Clearance;
		Input.WallClearanceRight = Context.State->WallProbes[1].Clearance;
	}
	Input.RamTargetRacerId = Context.State && CVarRamChase.GetValueOnAnyThread() != 0 ? Context.State->AbilityChaseRacerId : INDEX_NONE;
	Input.Others = OtherCars;
	if (const URaceTrackerComponent* RaceTracker = Tracker.Get())
	{
		const FRaceStepView& Race = RaceTracker->GetViewForStep(Context.SimTime);
		Input.Lap = Race.Racers.IsValidIndex(RacerId) ? Race.Racers[RacerId].LapsCompleted : 0;
		Input.bCarriesMalware = Race.Racers.IsValidIndex(RacerId) && Race.Racers[RacerId].bMalware;
	}
	// Only boxes that can be collected are worth lining up for (state after the previous step).
	if (!ItemSystem.IsValid())
	{
		const ARaceGameState* RaceState = GetWorld() ? GetWorld()->GetGameState<ARaceGameState>() : nullptr;
		ItemSystem = RaceState ? RaceState->GetItemSystem() : nullptr;
	}
	if (UItemSystemComponent* Items = ItemSystem.Get())
	{
		// (A box hunter uses a held item sooner, good moment or not.)
		const float BoxHunter = GetStyle().BoxHunter;
		if (BoxHunter > 0.f)
		{
			Items->SetAIPatienceScale(RacerId, 1.f - BoxHunter * StyleBoxHunterPatienceShare);
		}
		const TArray<bool>& BoxesActive = Items->GetBoxesActiveForStep(Context.SimTime);
		for (int32 BoxIndex = 0; BoxIndex < BoxSpots.Num(); ++BoxIndex)
		{
			BoxSpots[BoxIndex].bActive = BoxesActive.IsValidIndex(BoxIndex) && BoxesActive[BoxIndex];
		}
	}
	Input.Boxes = BoxSpots;

	UpdateZoneSpots(Input.BoostCharge);
	UpdateTrapSpots(Context.SimTime, static_cast<float>(Context.Velocity.Size()));
	Input.Zones = ZoneSpots;
	Input.Gates = GateSpots;

	FRaceAIDriverParams StepParams = BuildParams(Context);
	if (Track->HasBranches())
	{
		// Which branch this driver takes at the fork ahead: drawn once per driver, lap and branch.
		const float Chance = CVarBranchChance.GetValueOnAnyThread() >= 0.f ? CVarBranchChance.GetValueOnAnyThread() : GetDifficulty()->BranchChance;
		for (int32 Line = 1; Line <= Track->GetNumBranches(); ++Line)
		{
			FRandomStream Draw(static_cast<int32>(HashCombineFast(::GetTypeHash(Personality.MistakeSeed), ::GetTypeHash(Input.Lap * BranchDrawLapKey + Line))));
			if (Draw.FRand() < Chance)
			{
				// (The driver sim plans along it only near that fork, so naming several is fine: the first ahead counts.)
				const FTrackBranchLine* Branch = Track->GetBranch(Line);
				const float PastFork = DriverState.TrackDistance >= 0.f ? Track->WrappedDelta(Branch->MainStart, DriverState.TrackDistance) : 0.f;
				if (StepParams.BranchChoice == 0 || (PastFork > -BranchChoiceAhead && PastFork < Branch->MainEnd - Branch->MainStart))
				{
					StepParams.BranchChoice = Line;
				}
			}
		}
		// On a branch, or turning into one: what lies on the stretch of main road beside it is not on this
		// driver's road (boxes, zones, mines, rocks, puddles; a branch has none of its own).
		const int32 OnLine = DriverState.DriveLine;
		if (const FTrackBranchLine* Branch = Track->GetBranch(OnLine))
		{
			const float Span = Branch->MainEnd - Branch->MainStart;
			const auto IsBeside = [this, Branch, Span](float SpotDistance)
			{
				const float Along = Track->WrappedDelta(Branch->MainStart, SpotDistance);
				return Along >= 0.f && Along <= Span;
			};
			for (FRaceAIBoxSpot& Box : BoxSpots)
			{
				Box.bActive = Box.bActive && !IsBeside(Box.TrackDistance);
			}
			ZoneSpots.RemoveAll([&IsBeside](const FRaceAIZoneSpot& Spot) { return IsBeside(Spot.TrackDistance); });
			Input.Zones = ZoneSpots;
		}
	}
	const FVehicleInputState Out = FRaceAIDriverSim::Step(*Track, StepParams, Input, DriverState);

	// Stuck and backing off did not help (or off the track): put the car back on the track.
	const UAIDifficultyData* Data = GetDifficulty();
	FTrackRecoveryParams RecoveryParams;
	RecoveryParams.NoProgressTime = Data->RecoveryNoProgressTime > 0.f ? Data->RecoveryNoProgressTime : TNumericLimits<float>::Max();
	RecoveryParams.ProgressDistance = Data->RecoveryProgressDistance;
	RecoveryParams.OffTrackTime = Data->RecoveryOffTrackTime;
	RecoveryParams.BackDistance = Data->RecoveryBackDistance;
	RecoveryParams.Speed = Data->RecoverySpeedKmh * AIKmhToCmPerSecond;
	RecoveryParams.QuickFallDepth = FallDepth;
	RecoveryParams.QuickFallTime = FallTime;
	RecoveryParams.FallEdgeInset = FallEdgeInset;
	RecoveryParams.FallGapReach = FallGapReach;
	PendingRespawn = Recovery.Step(*Track, RecoveryParams, Context.Location, Context.Rotation, DriverState.TrackDistance, DriverState.LateralOffset,
		Track->GetHalfWidthAt(DriverState.TrackDistance, DriverState.Line),
		[this, &RecoveryParams](float SpotDistance, float Lateral)
		{
			for (const FRaceAIOtherCar& Other : OtherCars)
			{
				if (FMath::Abs(Track->WrappedDelta(SpotDistance, Other.TrackDistance)) < RecoveryParams.ClearAlong
					&& FMath::Abs(Other.LateralOffset - Lateral) < RecoveryParams.ClearSide)
				{
					return true;
				}
			}
			return false;
		},
		Context.DeltaTime, false, DriverState.Line);
#if !UE_BUILD_SHIPPING
	// Test helper: throw the driver with racer id 1 far off the track once, to check that it is put back.
	const float StrandAt = CVarStrandAt.GetValueOnAnyThread();
	if (!PendingRespawn.IsSet() && StrandAt > 0.f && !bStranded && RacerId == 1 && Context.ElapsedSimTime >= StrandAt)
	{
		bStranded = true;
		const FTrackFrame Frame = Track->GetFrameAtDistance(DriverState.TrackDistance);
		FVehicleRespawn Strand;
		Strand.Location = Context.Location + Frame.Right * (Track->GetHalfWidthAt(DriverState.TrackDistance) + StrandSideDistance);
		Strand.Rotation = Context.Rotation;
		TOptional<FVehicleRespawn> StrandMove(Strand);
		PendingRespawn = StrandMove;
		UE_LOG(LogCosmicRace, Log, TEXT("AI_STRAND %s t=%.3f dist=%.0f"), *VehicleName, Context.ElapsedSimTime, DriverState.TrackDistance);
		return Out;
	}
#endif
	if (PendingRespawn.IsSet())
	{
		UE_LOG(LogCosmicRace, Log, TEXT("AI_RESPAWN %s t=%.3f reason=%s from=%.0f to=%.0f lateral=%.0f"),
			*VehicleName, Context.ElapsedSimTime, FTrackRecovery::GetReasonName(Recovery.LastReason), DriverState.TrackDistance,
			Recovery.LastRespawnDistance, Track->Project(PendingRespawn->Location).LateralOffset);
		DriverState.TrackDistance = Recovery.LastRespawnDistance;
		DriverState.StuckTime = 0.f;
		DriverState.ReverseTimeRemaining = 0.f;
		++LapStats.Respawns;
	}

#if !UE_BUILD_SHIPPING
	const float LogInterval = CVarAILog.GetValueOnAnyThread();
	if (LogInterval > 0.f && Context.ElapsedSimTime >= NextStepLogTime)
	{
		NextStepLogTime = Context.ElapsedSimTime + LogInterval;
		UE_LOG(LogCosmicRace, Log, TEXT("AI_STEP %s t=%.3f dist=%.0f lateral=%.0f target=%.0f lineError=%.0f hug=%d kmh=%.1f targetKmh=%.1f steer=%.2f yawRate=%.1f slip=%.1f throttle=%.2f brake=%.2f drift=%d boost=%d charge=%.3f wallL=%.0f wallR=%.0f mode=%d zone=%s"),
			*VehicleName, Context.ElapsedSimTime, DriverState.TrackDistance, DriverState.LateralOffset, DriverState.TargetLateral, DriverState.LineError,
			DriverState.bHuggingWall ? 1 : 0, Context.Velocity.Size() * AICmPerSecondToKmh, DriverState.TargetSpeed * AICmPerSecondToKmh,
			Out.Steer, Context.State ? Context.State->YawRate : 0.f, Context.State ? Context.State->SlipAngle : 0.f, Out.Throttle, Out.Brake, Out.bDriftRight ? 1 : (Out.bDriftLeft ? -1 : 0), Out.bBoost ? 1 : 0, Input.BoostCharge,
			Input.WallClearanceLeft, Input.WallClearanceRight, static_cast<int32>(DriverState.Mode),
			DriverState.bBoostingThroughZone ? TEXT("boost") : DriverState.bAvoidingZone ? TEXT("avoid") : DriverState.bSeekingZone ? TEXT("seek") : TEXT("-"));
	}
#endif
	LastStepOutput = Out;
	return Out;
}

void ARaceAIController::UpdateRubberBand(const FVehicleStepInputContext& Context)
{
	const UAIDifficultyData* Data = GetDifficulty();
	const URaceTrackerComponent* RaceTracker = Tracker.Get();
	RubberBandMultiplier = 1.f;
	if (!Context.Modifiers)
	{
		return;
	}

	// The best human still racing; rubber banding follows the gap to that car.
	bool bHumanFound = false;
	double BestHumanProgress = 0.0;
	double OwnProgress = 0.0;
	bool bOwnRacing = false;
	if (RaceTracker && CVarRubberBanding.GetValueOnAnyThread() != 0)
	{
		const FRaceStepView& Race = RaceTracker->GetViewForStep(Context.SimTime);
		for (int32 Id = 0; Id < Race.Racers.Num(); ++Id)
		{
			const FRaceStepRacer& Racer = Race.Racers[Id];
			if (Id == RacerId)
			{
				OwnProgress = Racer.Progress;
				bOwnRacing = Racer.bInRace && Racer.bStarted && !Racer.bFinished;
			}
			else if (Racer.bHuman && Racer.bInRace && !Racer.bFinished && (!bHumanFound || Racer.Progress > BestHumanProgress))
			{
				bHumanFound = true;
				BestHumanProgress = Racer.Progress;
			}
		}
	}

	if (!bHumanFound || !bOwnRacing)
	{
		if (Context.Modifiers->HasSource(RubberBandSource))
		{
			Context.Modifiers->Remove(RubberBandSource);
		}
		return;
	}

	// Positive gap = the human is ahead of this driver.
	const float Gap = static_cast<float>(BestHumanProgress - OwnProgress);
	const float Amount = FMath::Clamp(Gap / Data->RubberBandFullGap, -1.f, 1.f);
	RubberBandMultiplier = 1.f + (Amount >= 0.f ? Amount * Data->RubberBandCatchUp : Amount * Data->RubberBandSlowDown);

	// The gap changes smoothly, so the value needs no fade of its own.
	FVehicleModifierSpec Spec;
	Spec.SourceId = RubberBandSource;
	Spec.Stat = EVehicleStat::MaxSpeed;
	Spec.Value = RubberBandMultiplier;
	Context.Modifiers->AddOrRefresh(Spec);
}

void ARaceAIController::UpdateLapStats(const FVehicleStepInputContext& Context)
{
#if !UE_BUILD_SHIPPING
	const URaceTrackerComponent* RaceTracker = Tracker.Get();
	if (!RaceTracker || !Context.State)
	{
		return;
	}
	const FRaceStepView& Race = RaceTracker->GetViewForStep(Context.SimTime);
	if (!Race.Racers.IsValidIndex(RacerId) || !Race.Racers[RacerId].bStarted)
	{
		return;
	}

	// A lap was completed in the previous step: report what the car did in it.
	const int32 Lap = Race.Racers[RacerId].LapsCompleted;
	if (StatsLap != INDEX_NONE && Lap != StatsLap)
	{
		UE_LOG(LogCosmicRace, Log, TEXT("AI_LAP %s t=%.4f lap=%d boost=%.2fs boosts=%d drift=%.2fs closePass=%.2fs touches=%d mistakes=%d overslides=%d respawns=%d queue=%.2fs lineError=%.0f max=%.0f"),
			*VehicleName, Race.RaceTime, Lap, LapStats.BoostSeconds, LapStats.Boosts, LapStats.DriftSeconds, LapStats.ClosePassSeconds, LapStats.Touches, LapStats.Mistakes,
			LapStats.Overslides, LapStats.Respawns, LapStats.QueueSeconds, LapStats.LineErrorSum / FMath::Max(LapStats.Seconds, UE_SMALL_NUMBER), LapStats.MaxLineError);
		LapStats = FLapStats();
	}

	const FDriftBoostState& DriftBoost = Context.State->DriftBoost;
	if (StatsLap == INDEX_NONE)
	{
		StatsBoostCount = DriftBoost.BoostCount;
		StatsLockout = DriftBoost.ClosePassLockoutRemaining;
		StatsOverslide = DriftBoost.OverslideTimeRemaining;
	}
	StatsLap = Lap;

	LapStats.BoostSeconds += DriftBoost.bBoosting ? Context.DeltaTime : 0.f;
	LapStats.DriftSeconds += DriftBoost.bDrifting ? Context.DeltaTime : 0.f;
	LapStats.ClosePassSeconds += DriftBoost.bClosePassCharging ? Context.DeltaTime : 0.f;
	const bool bBoostStarted = DriftBoost.BoostCount != StatsBoostCount;
	LapStats.Boosts += DriftBoost.BoostCount - StatsBoostCount;
	StatsBoostCount = DriftBoost.BoostCount;
	// The lockout only counts down; a jump up is a new touch or hit.
	const bool bTouch = DriftBoost.ClosePassLockoutRemaining > StatsLockout;
	LapStats.Touches += bTouch ? 1 : 0;
	LapStats.Mistakes += DriverState.MistakeCount - StatsMistakeCount;
	StatsMistakeCount = DriverState.MistakeCount;
	const bool bOverslide = DriftBoost.OverslideTimeRemaining > StatsOverslide;
	LapStats.Overslides += bOverslide ? 1 : 0;
	StatsOverslide = DriftBoost.OverslideTimeRemaining;
	const float LineError = FMath::Abs(DriverState.LateralOffset - DriverState.TargetLateral);
	LapStats.MaxLineError = FMath::Max(LapStats.MaxLineError, LineError);
	LapStats.LineErrorSum += LineError * Context.DeltaTime;
	LapStats.Seconds += Context.DeltaTime;
	// Queue: right behind another car in the same lane (where the drivers were after the previous step).
	if (Track.IsValid() && DriverState.TrackDistance >= 0.f)
	{
		for (const FRaceAIOtherCar& Other : OtherCars)
		{
			const float Ahead = Track->WrappedDelta(DriverState.TrackDistance, Other.TrackDistance);
			if (Ahead > 0.f && Ahead < StatsQueueAheadDistance && FMath::Abs(Other.LateralOffset - DriverState.LateralOffset) < QueueLaneWidth)
			{
				LapStats.QueueSeconds += Context.DeltaTime;
				break;
			}
		}
	}
	StatsLockout = DriftBoost.ClosePassLockoutRemaining;
	UpdateForcePassLog(Context, Race);
	UpdateCornerLog(Context, Race, bTouch, bOverslide, bBoostStarted);
	UpdateBoostLog(Context, Race, bBoostStarted);
	if (DriverState.bShortcut != bShortcutLogged)
	{
		bShortcutLogged = DriverState.bShortcut;
		UE_LOG(LogCosmicRace, Log, TEXT("AI_SHORTCUT %s %s t=%.3f dist=%.0f lateral=%.0f kmh=%.1f charge=%.2f"), *VehicleName,
			bShortcutLogged ? TEXT("in") : TEXT("out"), Context.SimTime, DriverState.TrackDistance, DriverState.LateralOffset,
			Context.Velocity.Size() * 0.036, Context.State->DriftBoost.BoostCharge);
	}
#endif
}

void ARaceAIController::UpdateBoostLog(const FVehicleStepInputContext& Context, const FRaceStepView& Race, bool bBoostStarted)
{
#if !UE_BUILD_SHIPPING
	if (!Track.IsValid() || !Context.State || DriverState.TrackDistance < 0.f)
	{
		return;
	}
	const FDriftBoostState& DriftBoost = Context.State->DriftBoost;
	const float Speed = Context.Velocity.Size();
	FBoostLog& Boost = BoostLog;
	const auto WriteLine = [this, &Boost, &Race, &DriftBoost, Speed]()
	{
		static const TCHAR* ReasonNames[] = { TEXT("none"), TEXT("straight"), TEXT("pass"), TEXT("exit"), TEXT("defend"), TEXT("zone"), TEXT("shortcut") };
		static_assert(UE_ARRAY_COUNT(ReasonNames) == static_cast<int32>(ERaceAIBoostReason::Count), "One name per ERaceAIBoostReason");
		// The car that was ahead at the start: how far ahead it is now (negative = passed).
		float EndGap = 0.f;
		if (Race.Racers.IsValidIndex(Boost.AheadId))
		{
			EndGap = Track->WrappedDelta(DriverState.TrackDistance, Race.Racers[Boost.AheadId].TrackDistance);
		}
		UE_LOG(LogCosmicRace, Log, TEXT("AI_BOOST %s t=%.3f dist=%.0f reason=%s time=%.2fs startKmh=%.1f maxKmh=%.1f endKmh=%.1f charge=%.3f used=%.3f fromDrift=%d ahead=%d gap=%.0f endGap=%.0f"),
			*VehicleName, Boost.StartTime, Boost.StartDistance, ReasonNames[static_cast<int32>(Boost.Reason)], Boost.Seconds,
			Boost.StartSpeed * AICmPerSecondToKmh, Boost.MaxSpeed * AICmPerSecondToKmh, Speed * AICmPerSecondToKmh,
			Boost.StartCharge, Boost.StartCharge - DriftBoost.BoostCharge, Boost.bFromDrift ? 1 : 0, Boost.AheadId, Boost.StartGap, EndGap);
		Boost = FBoostLog();
	};

	if (Boost.bActive && (bBoostStarted || !DriftBoost.bBoosting))
	{
		WriteLine();
	}
	if (bBoostStarted && DriftBoost.bBoosting)
	{
		Boost.bActive = true;
		Boost.Reason = DriverState.BoostReason;
		Boost.StartTime = Race.RaceTime;
		Boost.StartDistance = DriverState.TrackDistance;
		Boost.StartSpeed = Boost.MaxSpeed = Speed;
		// The meter before the boost took its starting cost is not known here: what it holds in its first step.
		Boost.StartCharge = DriftBoost.BoostCharge;
		Boost.bFromDrift = bStatsWasDrifting || DriftBoost.bDrifting;
		float BestAhead = BoostLogAheadRange;
		for (int32 Id = 0; Id < Race.Racers.Num(); ++Id)
		{
			const FRaceStepRacer& Racer = Race.Racers[Id];
			if (Id == RacerId || !Racer.bInRace)
			{
				continue;
			}
			const float Ahead = Track->WrappedDelta(DriverState.TrackDistance, Racer.TrackDistance);
			if (Ahead > 0.f && Ahead < BestAhead)
			{
				BestAhead = Ahead;
				Boost.AheadId = Id;
				Boost.StartGap = Ahead;
			}
		}
	}
	if (Boost.bActive)
	{
		Boost.Seconds += Context.DeltaTime;
		Boost.MaxSpeed = FMath::Max(Boost.MaxSpeed, Speed);
	}
	bStatsWasDrifting = DriftBoost.bDrifting;
#endif
}

void ARaceAIController::UpdateCornerLog(const FVehicleStepInputContext& Context, const FRaceStepView& Race, bool bTouch, bool bOverslide, bool bBoostStarted)
{
#if !UE_BUILD_SHIPPING
	if (!Track.IsValid() || !Context.State || DriverState.TrackDistance < 0.f)
	{
		return;
	}
	const FDriftBoostState& DriftBoost = Context.State->DriftBoost;
	FCornerLogStep Step;
	Step.RaceTime = Race.RaceTime;
	Step.Lap = Race.Racers.IsValidIndex(RacerId) ? Race.Racers[RacerId].LapsCompleted + 1 : 0;
	Step.TrackDistance = DriverState.TrackDistance;
	Step.Curvature = Track->GetCurvatureAtDistance(DriverState.TrackDistance);
	Step.Speed = Context.Velocity.Size();
	Step.DeltaTime = Context.DeltaTime;
	Step.bDrifting = DriftBoost.bDrifting;
	Step.bStrongDrift = DriverState.bStrongDrift;
	Step.bBoosting = DriftBoost.bBoosting;
	Step.bBraking = LastStepOutput.Brake > 0.f;
	Step.Steer = LastStepOutput.Steer;
	Step.DriftDirection = DriftBoost.DriftDirection;
	Step.WallGapLeft = Context.State->WallProbes[0].Clearance;
	Step.WallGapRight = Context.State->WallProbes[1].Clearance;
	Step.bTouch = bTouch;
	Step.bOverslide = bOverslide;
	Step.bBoostStarted = bBoostStarted;
	Step.Block = static_cast<int32>(DriverState.DriftBlock);
	Step.TightRatio = DriverState.DriftTightRatio;
	Step.SettledSlip = DriverState.DriftSettledSlip;
	const TOptional<FCornerRecord> Corner = CornerLog.Step(Step);
	if (!Corner.IsSet())
	{
		return;
	}

	static const TCHAR* BlockNames[] = { TEXT("free"), TEXT("off"), TEXT("lowSpeed"), TEXT("gentle"), TEXT("short"), TEXT("notTight"), TEXT("tooFast"), TEXT("sliding"), TEXT("wall") };
	static_assert(UE_ARRAY_COUNT(BlockNames) == static_cast<int32>(ERaceAIDriftBlock::Count), "One name per ERaceAIDriftBlock");
	static_assert(static_cast<int32>(ERaceAIDriftBlock::Count) <= FCornerRecord::MaxBlocks, "FCornerRecord keeps a time per ERaceAIDriftBlock");
	const auto BlockTime = [&Corner](ERaceAIDriftBlock Block) { return Corner->BlockSeconds[static_cast<int32>(Block)]; };
	UE_LOG(LogCosmicRace, Log, TEXT("AI_CORNER %s t=%.3f lap=%d dist=%.0f side=%s time=%.2fs radius=%.0f entryKmh=%.1f minKmh=%.1f exitKmh=%.1f drift=%.2fs strong=%.2fs boost=%.2fs brake=%.2fs drifts=%d boostsFromDrift=%d steerInto=%.2fs steerAgainst=%.2fs block=%s gentle=%.2fs short=%.2fs notTight=%.2fs tooFast=%.2fs sliding=%.2fs lowSpeed=%.2fs wall=%.2fs tightRatio=%.2f settledSlip=%.1f wallGap=%.0f wallGapDrifting=%.0f wallGapAtDriftEnd=%.0f touches=%d overslides=%d"),
		*VehicleName, Corner->StartTime, Corner->Lap, Corner->StartDistance, Corner->Side > 0.f ? TEXT("R") : TEXT("L"), Corner->Seconds,
		1.f / FMath::Max(Corner->MaxCurvature, UE_SMALL_NUMBER), Corner->EntrySpeed * AICmPerSecondToKmh, Corner->MinSpeed * AICmPerSecondToKmh,
		Corner->ExitSpeed * AICmPerSecondToKmh, Corner->DriftSeconds, Corner->StrongDriftSeconds, Corner->BoostSeconds, Corner->BrakeSeconds,
		Corner->Drifts, Corner->BoostsFromDrift, Corner->SteerIntoSeconds, Corner->SteerAgainstSeconds,
		Corner->DriftSeconds > 0.f ? TEXT("drifted") : BlockNames[Corner->GetMainBlock()],
		BlockTime(ERaceAIDriftBlock::Gentle), BlockTime(ERaceAIDriftBlock::Short), BlockTime(ERaceAIDriftBlock::NotTight),
		BlockTime(ERaceAIDriftBlock::TooFast), BlockTime(ERaceAIDriftBlock::Sliding), BlockTime(ERaceAIDriftBlock::LowSpeed), BlockTime(ERaceAIDriftBlock::Wall),
		Corner->MaxTightRatio, Corner->SettledSlipAtMax, Corner->MinWallGap, Corner->MinWallGapDrifting, Corner->WallGapAtDriftEnd,
		Corner->Touches, Corner->Overslides);
#endif
}

void ARaceAIController::UpdateForcePassLog(const FVehicleStepInputContext& Context, const FRaceStepView& Race)
{
#if !UE_BUILD_SHIPPING
	if (!Track.IsValid() || !Context.State || DriverState.TrackDistance < 0.f)
	{
		return;
	}
	const FDriftBoostState& DriftBoost = Context.State->DriftBoost;
	FForcePassLog& Pass = ForcePassLog;
	const auto WriteLine = [this, &Pass](const TCHAR* Result)
	{
		const float Forced = FMath::Max(Pass.ForcedSeconds, UE_SMALL_NUMBER);
		UE_LOG(LogCosmicRace, Log, TEXT("FORCE_PASS %s t=%.4f dist=%.0f target=%d result=%s gap=%.0f minGap=%.0f commitEndGap=%.0f maxSide=%.0f kmh=%.1f targetKmh=%.1f boost=%.2fs charge=%.3f slipstream=%.2f minSlipstream=%.2f retriggers=%d followed=%.2fs"),
			*VehicleName, Pass.StartTime, Pass.StartDistance, Pass.TargetId, Result, Pass.StartGap, Pass.MinGap, Pass.CommitEndGap, Pass.MaxSide,
			Pass.SpeedSum / Forced * AICmPerSecondToKmh, Pass.TargetSpeedSum / Forced * AICmPerSecondToKmh, Pass.BoostSeconds, Pass.StartCharge,
			Pass.StartSlipstream, Pass.MinSlipstream, Pass.Retriggers, Pass.Seconds);
		Pass = FForcePassLog();
	};

	// The commit time only counts down; a jump up is a new forced pass (the sim ran after the last check).
	// (Negative = nothing seen yet: a pass forced before the first check is not followed, its start is not known.)
	const bool bNewPass = StatsForcePassRemaining >= 0.f && DriverState.ForcePassRemaining > StatsForcePassRemaining;
	StatsForcePassRemaining = DriverState.ForcePassRemaining;
	if (bNewPass)
	{
		// The car it was queued behind: the nearest one ahead in its lane.
		int32 NewTargetId = INDEX_NONE;
		float BestAhead = StatsQueueAheadDistance;
		for (int32 Id = 0; Id < Race.Racers.Num(); ++Id)
		{
			const FRaceStepRacer& Racer = Race.Racers[Id];
			if (Id == RacerId || !Racer.bInRace)
			{
				continue;
			}
			const float Ahead = Track->WrappedDelta(DriverState.TrackDistance, Racer.TrackDistance);
			if (Ahead > 0.f && Ahead < BestAhead && FMath::Abs(Racer.LateralOffset - DriverState.LateralOffset) < QueueLaneWidth)
			{
				BestAhead = Ahead;
				NewTargetId = Id;
			}
		}
		if (Pass.bActive && NewTargetId == Pass.TargetId)
		{
			// Still queued behind the same car: the same pass, forced again.
			++Pass.Retriggers;
		}
		else if (Pass.bActive)
		{
			WriteLine(TEXT("otherTarget"));
		}
		if (!Pass.bActive && NewTargetId != INDEX_NONE)
		{
			Pass.bActive = true;
			Pass.TargetId = NewTargetId;
			Pass.StartTime = Race.RaceTime;
			Pass.StartDistance = DriverState.TrackDistance;
			Pass.StartGap = Pass.MinGap = Pass.CommitEndGap = BestAhead;
			Pass.StartCharge = DriftBoost.BoostCharge;
			Pass.StartSlipstream = Pass.MinSlipstream = DriftBoost.SlipstreamLevel;
		}
	}
	if (!Pass.bActive)
	{
		return;
	}
	if (!Race.Racers.IsValidIndex(Pass.TargetId) || !Race.Racers[Pass.TargetId].bInRace)
	{
		WriteLine(TEXT("targetGone"));
		return;
	}

	const FRaceStepRacer& Target = Race.Racers[Pass.TargetId];
	const float Gap = Track->WrappedDelta(DriverState.TrackDistance, Target.TrackDistance);
	Pass.Seconds += Context.DeltaTime;
	Pass.MinGap = FMath::Min(Pass.MinGap, Gap);
	Pass.MaxSide = FMath::Max(Pass.MaxSide, FMath::Abs(Target.LateralOffset - DriverState.LateralOffset));
	Pass.BoostSeconds += DriftBoost.bBoosting ? Context.DeltaTime : 0.f;
	if (DriverState.ForcePassRemaining > 0.f)
	{
		Pass.ForcedSeconds += Context.DeltaTime;
		Pass.SpeedSum += Race.Racers[RacerId].ProgressSpeed * Context.DeltaTime;
		Pass.TargetSpeedSum += Target.ProgressSpeed * Context.DeltaTime;
		Pass.MinSlipstream = FMath::Min(Pass.MinSlipstream, DriftBoost.SlipstreamLevel);
		Pass.CommitEndGap = Gap;
	}
	if (Gap < -ForcePassDoneBehind)
	{
		WriteLine(TEXT("passed"));
	}
	else if (Pass.Seconds >= ForcePassFollowTime)
	{
		WriteLine(Gap < ForcePassAlongsideGap ? TEXT("alongside") : Gap < Pass.StartGap - ForcePassGapChange ? TEXT("closer") : Gap > Pass.StartGap + ForcePassGapChange ? TEXT("fellBack") : TEXT("same"));
	}
#endif
}

void ARaceAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if !UE_BUILD_SHIPPING
	if (CVarDebugAI.GetValueOnGameThread() != 0)
	{
		DrawDebug();
	}
#endif
}

void ARaceAIController::DrawDebug() const
{
	const ARaceVehicle* Vehicle = DrivenVehicle.Get();
	if (!Vehicle || (bOnlyAfterFinish && !bTookOver))
	{
		return;
	}

	const TCHAR* ModeText = TEXT("waiting");
	FColor Colour = FColor::White;
	switch (DriverState.Mode)
	{
	case ERaceAIDriverMode::Driving: ModeText = TEXT("driving"); Colour = FColor::Green; break;
	case ERaceAIDriverMode::Braking: ModeText = TEXT("braking"); Colour = FColor::Red; break;
	case ERaceAIDriverMode::Avoiding: ModeText = TEXT("overtaking"); Colour = FColor::Yellow; break;
	case ERaceAIDriverMode::Defending: ModeText = TEXT("defending"); Colour = FColor::Cyan; break;
	case ERaceAIDriverMode::Reversing: ModeText = TEXT("reversing"); Colour = FColor::Magenta; break;
	default: break;
	}

	const UWorld* World = GetWorld();
	DrawDebugLine(World, Vehicle->GetActorLocation(), DriverState.AimPoint, Colour, false, -1.f, 0, 4.f);
	DrawDebugPoint(World, DriverState.AimPoint, AIDebugPointSize, Colour, false, -1.f);
	DrawDebugString(World, Vehicle->GetActorLocation() + FVector::UpVector * AIDebugTextHeight,
		FString::Printf(TEXT("%s%s%s  target %.0f km/h  rubber x%.3f\ncourage %+.1f  pace -%.1f  %s  boost %+.1f  aggression %.1f"), ModeText,
			DriverState.bHuggingWall ? TEXT(" WALL") : TEXT(""),
			DriverState.Mistake != ERaceAIMistake::None ? TEXT(" MISTAKE") : TEXT(""),
			DriverState.TargetSpeed * AICmPerSecondToKmh, RubberBandMultiplier,
			Personality.Courage, Personality.Pace,
			GetDifficulty()->WallHugClearance > 0.f && Personality.WallHugDraw < GetDifficulty()->WallHugShare ? TEXT("wall hugger") : TEXT("open line"),
			Personality.BoostPatience, Personality.Aggression),
		nullptr, Colour, 0.f);
}
