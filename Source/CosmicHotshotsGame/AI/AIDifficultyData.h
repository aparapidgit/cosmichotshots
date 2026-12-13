// AI difficulty: one parameter set for computer drivers (Easy, Normal, Hard ...).
// The "Variety" values are ranges: every driver draws its own personality inside them from its
// seed (FRaceAIPersonality), so the drivers of one race differ in line, courage, wall hugging,
// boost use and how often they slip up.
// All values are placeholders to be tuned by playtesting. The project lists its difficulty
// assets in Project Settings > Cosmic Hotshots > AI; without assets, these class defaults are used.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AIDifficultyData.generated.h"

UCLASS(BlueprintType)
class COSMICHOTSHOTSGAME_API UAIDifficultyData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	FText DisplayName;

	// Pace

	/** Share of the car's top speed the driver aims for on straights (1 = flat out). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0.3", ClampMax = "1.0"))
	float TopSpeedFactor = 0.95f;

	/** Sideways acceleration (cm/s^2) the driver dares in corners: corner speed = sqrt(this x corner radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "100.0"))
	float CornerAcceleration = 1800.f;

	/**
	 * Share of the car's full steering lock the driver plans its corner speeds with. A corner too tight to
	 * be turned at speed with that much lock (a hairpin) is braked for. Lower = slower through tight corners.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0.2", ClampMax = "1.0"))
	float CornerSteeringShare = 0.75f;

	/** Deceleration (cm/s^2) the driver plans its braking with. Lower = brakes earlier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "100.0"))
	float PlannedBraking = 2000.f;

	// Line

	/** How far (cm) from the centre line the driver moves towards the inside of a corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.0"))
	float ApexOffset = 700.f;

	/** Curvature (1 / corner radius in cm, averaged over the track just ahead) at which the full apex offset is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.00001"))
	float ApexFullCurvature = 0.00012f;

	/** Each driver keeps its own line this far (cm) to one side at most, so they do not all drive nose to tail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.0"))
	float PersonalLineSpread = 250.f;

	/** How fast (cm/s) the driver moves its line sideways. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "10.0"))
	float LineChangeSpeed = 600.f;

	/** The centre of the car stays at least this far (cm) from the walls, except when the driver hugs a wall on purpose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "100.0"))
	float WallMargin = 250.f;

	/**
	 * The same for an edge WITHOUT a wall (a cliff, a bridge a car can fall off): the centre of the car stays at
	 * least this far (cm) from it, hugging included. On a narrow bridge that leaves room for one car only, so
	 * nobody passes there. Never less than WallMargin.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "100.0"))
	float OpenEdgeMargin = 400.f;

	/**
	 * Gap (cm) between the side of the car and the inside wall the driver aims for through corners, to charge the
	 * boost meter with a close pass. 0 = never hugs the wall. Smaller = more charge and more risk of touching.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.0"))
	float WallHugClearance = 0.f;

	/** The driver leaves its line by at most this much (cm) to collect an item box. 0 = only boxes that lie on its line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.0"))
	float ItemBoxMaxSidestep = 1100.f;

	/**
	 * Track zones: how early the driver notices one, in seconds of travel at its speed. 0 = it does not know
	 * zones exist. A late notice leaves no time to go around a zone.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.0"))
	float ZoneLookAheadTime = 1.2f;

	/**
	 * Active ability: seconds the driver waits for a good moment (the ability says when a segment buys
	 * something) before it fires anyway. Short = close to pressing the button whenever it lights up.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "0.0"))
	float AbilityPatience = 15.f;

	/**
	 * Malware race: a driver that carries the Malware goes for the nearest car at most this far ahead (cm) and
	 * drives into it instead of around it. 0 = it drives its race and passes the Malware on only by chance.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareChaseRange = 3000.f;

	/**
	 * Malware race: the other drivers keep this far (cm) to the side of the car that carries the Malware while it
	 * is within MalwareAvoidLength (cm) ahead of or behind them and within MalwareAvoidWidth (cm) sideways; with no
	 * room for that they drop back. 0 = they treat it like any other car.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareClearance = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareAvoidLength = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareAvoidWidth = 900.f;

	/**
	 * Malware race: a driver that carries the Malware and has a car at most this far behind it (cm), nearer than
	 * any car ahead, slows down to MalwareBrakeSpeedDrop (cm/s) below that car's speed so it runs into it.
	 * 0 = it never waits for a car behind. The carrier also boosts to catch the car it goes for.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareBrakeRange = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareBrakeSpeedDrop = 500.f;

	/** Malware race: waiting for a car behind, the carrier never slows below this speed (cm/s), so it does not stop on the track. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareBrakeMinSpeed = 2000.f;

	/** Malware race: a driver with the carrier at most this far behind it (cm) boosts away from it. 0 = it does not. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareFleeRange = 2500.f;

	/** Track zones: the driver leaves its line by at most this much (cm) to go around a harmful zone or to reach a helpful one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.0"))
	float ZoneMaxSidestep = 900.f;

	/** How fast the steering moves, in full locks per second. Lower = smoother and slower to react. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.5"))
	float SteeringSpeed = 6.f;

	// Drift and boost

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost")
	bool bUseDrift = false;

	/** Corners at least this sharp (curvature, 1 / radius in cm) are drifted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseDrift", ClampMin = "0.00001"))
	float DriftMinCurvature = 0.00012f;

	/** Only corners that last at least this long (s at the current speed) are drifted: no drifting through a quick chicane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseDrift", ClampMin = "0.0"))
	float DriftMinCornerTime = 1.2f;

	/** Slide angle (degrees) the driver tries to stay under in a drift. Past the car's critical angle it would lose control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseDrift", ClampMin = "5.0", ClampMax = "90.0"))
	float DriftMaxSlipAngle = 22.f;

	/**
	 * A drift starts only where the corner needs this much more turn than the drift's own minimum turn
	 * (a drifting car always turns at least that fast; in a gentler corner it would spiral into the
	 * inside wall). Lower = drifts more corners, with less margin.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseDrift", ClampMin = "0.5"))
	float DriftTightnessMargin = 1.4f;

	/**
	 * Drives a corner it can drift the way a human does: without braking for it, the drift carries the car
	 * round at speed. In such a corner without a drift (it let go, or could not start one) it brakes as usual.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseDrift"))
	bool bDriftWithoutBraking = false;

	/** Lets go of a drift when a wall is closer than this to the car's side (cm), and starts none that close. 0 = does not look at the walls. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseDrift", ClampMin = "0.0"))
	float DriftWallRelease = 0.f;

	/**
	 * Starts a drift only with this much room (cm) between the car's side and the INSIDE edge of the track
	 * (a drift's start turns the nose into the corner; a car already cutting to the inside clips the inside
	 * wall with it), and lets go of one with less than half of it left. 0 = does not look.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseDrift", ClampMin = "0.0"))
	float DriftInsideRoom = 0.f;

	/**
	 * A drifted corner tighter than this radius (cm) is braked for all the same, down to the share of the cruise
	 * speed that its radius is of this one (a hairpin of 19 to 30 m cannot be drifted at full speed).
	 * 0 = a drifted corner is never braked for. Override ch.AI.DriftBrakeRadius.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseDrift", ClampMin = "0.0"))
	float DriftBrakeRadius = 0.f;

	/**
	 * Extra room to the wall the car is moving towards, as seconds of its own sideways speed (at 11 m/s
	 * sideways, 0.2 s keeps 2.2 m more than WallMargin). A car crossing the track quickly overshoots its line
	 * by about that much. 0 = WallMargin alone.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WallApproachTime = 0.f;

	/** Uses the strong drift (turns faster, slides harder, fills the meter faster) in long corners. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseDrift"))
	bool bUseStrongDrift = false;

	/** A drift turns strong only where the corner lasts at least this long (seconds of travel). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseStrongDrift", ClampMin = "0.0"))
	float StrongDriftMinCornerTime = 2.f;

	/**
	 * Slipstream: 0..1, how far the driver moves onto the line of a car ahead on a gentle stretch to use its
	 * wake (0 = never looks for it; the slipstream still works when a driver happens to be behind a car).
	 * 0 in every difficulty for now: tested at 0.5 / 0.9, it made the computer drivers queue up behind each
	 * other and overtake far less, because they have no plan yet to pull out of a wake and pass.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SlipstreamSeek = 0.f;

	/**
	 * Items: in a race of this difficulty the boxes give the comeback items (UItemDefinition::bComebackItem:
	 * Dark Stratus, Timeless Speed) this many times as often as the loot table says. Below 1 the cars at the
	 * front are caught less often from behind (developer decision for Hard). It is the RACE's difficulty:
	 * the same for the human and the computer drivers in it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Items", meta = (ClampMin = "0.0"))
	float ComebackItemWeightScale = 1.f;

	/**
	 * How strongly a character's driving style (UAIDriverStyleData) shows at this difficulty: every trait is
	 * multiplied by it. The style is the same in every difficulty, only weaker or stronger (developer decision).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StyleStrength = 1.f;

	/** How far ahead (cm) the driver looks for a car to tuck in behind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream", meta = (ClampMin = "0.0"))
	float SlipstreamSeekRange = 4000.f;

	/** Share of races in which this driver times its throttle at the start well enough for the start boost (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StartBoostChance = 0.5f;

	/**
	 * Share of the forks at which this driver takes the branch (a short cut with a line of its own) instead of
	 * the main road (0..1). Drawn per driver, lap and branch from the driver's seed. Override ch.AI.BranchChance.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BranchChance = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost")
	bool bUseBoost = true;

	/** Boost meter (0..1) needed before the driver starts a boost on a straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseBoost", ClampMin = "0.0", ClampMax = "1.0"))
	float BoostMinCharge = 0.3f;

	/** The driver boosts only where the track ahead turns no sharper than this (curvature, 1 / radius in cm). Low = straights only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift and boost", meta = (EditCondition = "bUseBoost", ClampMin = "0.0"))
	float BoostMaxCurvature = 0.00002f;

	// Variety (ranges the drivers' personalities are drawn from)

	/** Each driver cruises up to this much below TopSpeedFactor (0.02 = up to 2 % slower on straights). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variety", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float TopSpeedSpread = 0.f;

	/** Each driver's corner speed and braking differ by up to this share either way (0.15 = +-15 % sideways acceleration and braking). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variety", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float CornerCourageSpread = 0.1f;

	/** Share of the drivers that hug the inside wall at all (when WallHugClearance > 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variety", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WallHugShare = 1.f;

	/** A cautious driver keeps up to this much (cm) more gap to the wall than WallHugClearance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variety", meta = (ClampMin = "0.0"))
	float WallHugClearanceSpread = 40.f;

	/** Each driver's BoostMinCharge differs by up to this much either way: some burn the boost at once, others save it up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variety", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float BoostChargeSpread = 0.15f;

	// Racing other cars (the same towards humans and computer drivers)

	/**
	 * Defending: with a faster car closing in from behind, the driver moves once towards that car's side of the
	 * track, by at most this much (cm), and then holds that line. 0 = never defends. Each driver's own
	 * aggression scales it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (ClampMin = "0.0"))
	float DefendMaxShift = 150.f;

	/** While overtaking, the driver starts a boost with this much in the meter already (if lower than BoostMinCharge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (EditCondition = "bUseBoost", ClampMin = "0.0", ClampMax = "1.0"))
	float OvertakeBoostCharge = 0.2f;

	// Boost by judgement (how a human spends it: out of a corner or past somebody, not always).

	/**
	 * A boost on a clear straight only spends what the meter holds above this; the rest is kept for a pass,
	 * a corner exit or a car closing in from behind (those start with OvertakeBoostCharge in the meter).
	 * Each driver's reserve differs a little (BoostChargeSpread). 0 = no reserve.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (EditCondition = "bUseBoost", ClampMin = "0.0", ClampMax = "0.9"))
	float BoostReserve = 0.f;

	/** A boost starts only with this much speed (km/h) to gain before anything has to be braked for: one that is cut at once only costs its starting price. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (EditCondition = "bUseBoost", ClampMin = "0.0"))
	float BoostStartHeadroomKmh = 0.f;

	/** Boosts to get past a car this close ahead (cm along the track) that is not in its lane. 0 = only while passing a slower car. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (EditCondition = "bUseBoost", ClampMin = "0.0"))
	float BoostPassRange = 0.f;

	/** Boosts out of a corner when a drift left the car below this share of its cruise speed. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (EditCondition = "bUseBoost", ClampMin = "0.0", ClampMax = "1.0"))
	float BoostExitSpeedShare = 0.f;

	/** Boosts when a car this close behind (cm along the track) is closing in. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (EditCondition = "bUseBoost", ClampMin = "0.0"))
	float BoostDefendRange = 0.f;

	/**
	 * Seconds stuck right behind a car in the same lane before the driver goes for the pass even though that
	 * car is not slower (pulling out of its wake, on its own pace). Scaled by the driver's aggression
	 * (x1.5 for the most careful, x0.5 for the most aggressive). 0 = only ever passes slower cars.
	 * Off (0) in every difficulty for now. On its own (no conditions below) 7 % of these passes got past at
	 * 2 s; with the conditions below 10 of 23 did (7 stayed ahead), far too few to change a race either way.
	 * ch.AI.OvertakePatience tries a value; each pass writes a FORCE_PASS log line.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (ClampMin = "0.0"))
	float OvertakePatience = 0.f;

	/**
	 * That pass (OvertakePatience) starts only with this much in the boost meter and where a boost can run
	 * (not braking for a corner, no corner too tight for a boost just ahead). The driver boosts once it is
	 * out of the car's lane, with whatever the meter holds. 0 = nothing needed, and no such boost.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OvertakeMinCharge = 0.2f;

	/** Above 0: that pass also starts with this much slipstream (0..1) built up behind the car, whatever the meter holds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OvertakeMinSlipstream = 0.f;

	/** The driver pulls out for that pass only once it is this close (cm) behind the car; until then it stays in the wake. 0 = from anywhere in the queue. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (ClampMin = "0.0"))
	float OvertakePullOutGap = 900.f;

	/** That pass is given up after this long (s) when the driver has not come closer to the car. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Racing", meta = (ClampMin = "0.0"))
	float OvertakeGiveUpTime = 1.5f;

	// Recovery: a stuck driver is put back on the track (behind where it got stuck, so it gains nothing)

	/** Seconds without RecoveryProgressDistance of progress along the track that count as stuck. 0 = never put back for that. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recovery", meta = (ClampMin = "0.0"))
	float RecoveryNoProgressTime = 6.f;

	/** Progress along the track (cm) that counts as still going on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recovery", meta = (ClampMin = "100.0"))
	float RecoveryProgressDistance = 1000.f;

	/** Seconds off the track (past its edge or fallen below it) or upside down before the car is put back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recovery", meta = (ClampMin = "0.1"))
	float RecoveryOffTrackTime = 2.f;

	/** The car comes back this far (cm) behind the last place where it was making progress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recovery", meta = (ClampMin = "0.0"))
	float RecoveryBackDistance = 500.f;

	/** Speed the car comes back with, in km/h. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recovery", meta = (ClampMin = "0.0"))
	float RecoverySpeedKmh = 40.f;

	// Mistakes (small, seeded per driver, lap and stretch of track: the same race always has the same ones)

	/** Chance of a small mistake on each stretch of track (about 200 m). 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mistakes", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MistakeChance = 0.06f;

	/** Mistake "lift": seconds off the throttle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mistakes", meta = (ClampMin = "0.0"))
	float MistakeLiftTime = 0.6f;

	/** Mistake "wide": how far (cm) the driver runs wide of its line for that stretch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mistakes", meta = (ClampMin = "0.0"))
	float MistakeWideOffset = 350.f;

	// Rubber banding (kept mild: passives already help trailing cars)

	/** Max speed bonus (0.04 = +4 %) for a computer driver far BEHIND the best human. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rubber banding", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float RubberBandCatchUp = 0.04f;

	/** Max speed loss (0.04 = -4 %) for a computer driver far AHEAD of the best human. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rubber banding", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float RubberBandSlowDown = 0.04f;

	/** Gap to the best human along the track (cm) at which the full effect applies; it grows linearly up to there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rubber banding", meta = (ClampMin = "100.0"))
	float RubberBandFullGap = 30000.f;
};
