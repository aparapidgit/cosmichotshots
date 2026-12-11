// Race AI controller: the computer driver of one ARaceVehicle.
//
// It registers itself as the vehicle's step input source, so its decisions are made inside
// the fixed physics step (FRaceAIDriverSim) and an AI race is the same at every frame rate.
// The vehicle only sees an input source; it does not know a computer is driving. The AI uses
// the same physics, character stats and passives as a human.
//
// Also here: mild rubber banding. A computer driver far behind the best human gets a small
// max-speed bonus, one far ahead a small penalty, through the shared modifier stack. It can
// be switched off with ch.AI.RubberBanding 0 and does nothing in a race without humans.

#pragma once

#include "AI/AIDriverStyle.h"
#include "CoreMinimal.h"
#include "AI/RaceAIDriverSim.h"
#include "Race/CornerLog.h"
#include "Race/TrackRecovery.h"
#include "GameFramework/Controller.h"
#include "Vehicle/VehicleStepInput.h"
#include "RaceAIController.generated.h"

class ARaceVehicle;
class FTrackSplineTable;
class UAIDifficultyData;
class URaceTrackerComponent;

UCLASS()
class COSMICHOTSHOTSGAME_API ARaceAIController : public AController, public IVehicleStepInputSource
{
	GENERATED_BODY()

public:
	ARaceAIController();

	/**
	 * Difficulty of this driver and a seed for its personality (line, courage, wall hugging, boost use,
	 * mistakes). The same seed always gives the same driver. Call before or after possessing the vehicle.
	 */
	void Configure(const UAIDifficultyData* InDifficulty, int32 InSeed);

	/**
	 * For the Debug switch ch.AI.RandomStyles: the roster's driving styles are shuffled by the race's seed and
	 * every driver is given the style of one of them (each style once while there are enough; it can be the driver's own). The
	 * drivers use it only while the switch is on. Call after the drivers have their cars.
	 */
	static void AssignShuffledStyles(const TArray<ARaceAIController*>& Drivers, int32 RaceSeed);

	const UAIDifficultyData* GetDifficulty() const;

	/**
	 * Stand by on a human's car without possessing it: the human keeps driving, and this driver takes the
	 * car over the moment it has finished the race, so it does not sit on the track in everybody's way.
	 */
	void DriveAfterFinish(ARaceVehicle* Vehicle);

	// IVehicleStepInputSource
	virtual bool WantsControl(const FVehicleStepInputContext& Context) override;
	virtual FVehicleInputState GetStepInput(const FVehicleStepInputContext& Context) override;
	virtual TOptional<bool> GetStartThrottle(float TimeToStart, float StartBoostWindow) override;
	virtual TOptional<FVehicleRespawn> TakeRespawn() override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void PostInitializeComponents() override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Starts driving a vehicle: at once (possessed car), or only once it has finished the race (a human's car). */
	void TakeVehicle(ARaceVehicle* Vehicle, bool bInOnlyAfterFinish);
	void ReleaseVehicle();

	/** Race state after the previous physics step; also finds this driver's id. Null when there is no race. */
	const struct FRaceStepView* FindRaceView(float SimTime);

	FRaceAIDriverParams BuildParams(const FVehicleStepInputContext& Context) const;

	/** Adds, updates or removes this driver's rubber-band modifier. Called from the physics step. */
	void UpdateRubberBand(const FVehicleStepInputContext& Context);

	/** Counts what the car did in its previous step and writes one AI_LAP log line per finished lap. */
	void UpdateLapStats(const FVehicleStepInputContext& Context);

	/**
	 * Follows the car through each corner and writes one AI_CORNER log line when it is out of it: whether the
	 * driver drifted, what kept it from drifting, speeds, the smallest wall gap, touches and overslides.
	 */
	void UpdateCornerLog(const FVehicleStepInputContext& Context, const struct FRaceStepView& Race, bool bTouch, bool bOverslide, bool bBoostStarted);

	/** Follows every boost of the driver and writes one AI_BOOST log line when it ends: what it was for and what it gave. */
	void UpdateBoostLog(const FVehicleStepInputContext& Context, const struct FRaceStepView& Race, bool bBoostStarted);

	/** Follows a pass forced after queueing and writes one FORCE_PASS log line when it is over. */
	void UpdateForcePassLog(const FVehicleStepInputContext& Context, const struct FRaceStepView& Race);

	void DrawDebug() const;

	UPROPERTY(Transient)
	TObjectPtr<const UAIDifficultyData> Difficulty;

	/** What makes this driver differ from the others; drawn from its seed. */
	FRaceAIPersonality Personality;

	/** The character's driving style at this difficulty's strength (console overrides applied), for this step. */
	FAIDriverStyle GetStyle() const;
	/** The style of the driven car's character, as its asset has it. */
	FAIDriverStyle CharacterStyle;
	/** The style this driver has while ch.AI.RandomStyles is on (another character's, by the race's seed). */
	FAIDriverStyle ShuffledStyle;
	FString ShuffledStyleName;
	bool bShortcutLogged = false;
	mutable bool bStyleLogged = false;

	TSharedPtr<const FTrackSplineTable> Track;
	TWeakObjectPtr<URaceTrackerComponent> Tracker;
	TWeakObjectPtr<class UItemSystemComponent> ItemSystem;
	int32 RacerId = INDEX_NONE;

	TWeakObjectPtr<ARaceVehicle> DrivenVehicle;
	/** Standing by on a human's car until it has finished. */
	bool bOnlyAfterFinish = false;
	bool bTookOver = false;

	/** Owned by the physics step. */
	FRaceAIDriverState DriverState;
	/** Puts the car back on the track when it is stuck; the new place waits here until the vehicle takes it. */
	FTrackRecovery Recovery;
	/** The race's rule for a fall (URaceTuningData "Fall"), read when the driver takes its car. */
	float FallDepth = 0.f;
	float FallTime = 0.f;
	float FallEdgeInset = 0.f;
	float FallGapReach = 0.f;
	TOptional<FVehicleRespawn> PendingRespawn;
	/** Test helper ch.Test.StrandAIAt already threw this driver off the track. */
	bool bStranded = false;
	TArray<FRaceAIOtherCar> OtherCars;
	/** Item boxes along the track, found once when the driver takes the car. */
	TArray<FRaceAIBoxSpot> BoxSpots;

	/** Fills ZoneSpots: every zone of the race that matters to this driver now, as something to avoid or to seek. */
	void UpdateZoneSpots(float BoostCharge);

	/** The race's zones (fetched from the car in the first step; the race sets them up after the drivers). */
	TSharedPtr<const struct FTrackZoneTable> ZoneTable;
	/** Per zone of the table: how much its arrows point along the driving direction (-1..1). Used by Arrows Pads. */
	TArray<float> ZoneArrowAlong;
	TArray<FRaceAIZoneSpot> ZoneSpots;

	/** Adds what items left on the track to what the driver sees: mines as spots to drive around (ZoneSpots), Wallmesh walls as GateSpots. */
	void UpdateTrapSpots(float SimTime, float Speed);
	TArray<FRaceAIGate> GateSpots;
	/** The car's steering-by-speed curve, sampled once (the physics step must not touch the asset's curve). */
	TArray<float> SteeringBySpeedSamples;

	/** Rubber-band max-speed multiplier applied in the last step (1 = none); for the debug display. */
	float RubberBandMultiplier = 1.f;

	/** What the car did during the current lap (dev log, for tuning the drivers). Owned by the physics step. */
	struct FLapStats
	{
		float BoostSeconds = 0.f;
		float DriftSeconds = 0.f;
		float ClosePassSeconds = 0.f;
		int32 Boosts = 0;
		/** Touches of a wall or an object (each starts the close-pass lockout). */
		int32 Touches = 0;
		int32 Mistakes = 0;
		/** Drifts that went past the critical slide angle (loss of control). */
		int32 Overslides = 0;
		/** Times the car was put back on the track (stuck). */
		int32 Respawns = 0;
		/** Seconds right behind another car in the same lane (a queue). */
		float QueueSeconds = 0.f;
		/** Largest distance (cm) between the car and the line it was steering for. */
		float MaxLineError = 0.f;
		float LineErrorSum = 0.f;
		float Seconds = 0.f;
	};
	FLapStats LapStats;
	/**
	 * A pass forced after queueing (OvertakePatience), followed from its start until some time after the
	 * driver gave it up; written as one FORCE_PASS log line (dev log, for tuning). Owned by the physics step.
	 */
	struct FForcePassLog
	{
		bool bActive = false;
		/** Racer id of the car that was queued behind. */
		int32 TargetId = INDEX_NONE;
		float StartTime = 0.f;
		float StartDistance = 0.f;
		/** Distance to the car ahead along the track (cm): at the start, the smallest, and when the driver gave the pass up. */
		float StartGap = 0.f;
		float MinGap = 0.f;
		float CommitEndGap = 0.f;
		/** Largest sideways distance (cm) to the car ahead. */
		float MaxSide = 0.f;
		float StartCharge = 0.f;
		/** Slipstream level at the start and the lowest while the pass was forced. */
		float StartSlipstream = 0.f;
		float MinSlipstream = 0.f;
		float BoostSeconds = 0.f;
		/** Sums over the forced part, for the average speeds (cm/s x s). */
		float SpeedSum = 0.f;
		float TargetSpeedSum = 0.f;
		float ForcedSeconds = 0.f;
		float Seconds = 0.f;
		/** Times the pass was forced again while the driver was still queued behind the same car. */
		int32 Retriggers = 0;
	};
	FForcePassLog ForcePassLog;
	/** One boost, from the press to its end (dev log, for tuning what the boost is spent on). Owned by the physics step. */
	struct FBoostLog
	{
		bool bActive = false;
		ERaceAIBoostReason Reason = ERaceAIBoostReason::None;
		float StartTime = 0.f;
		float StartDistance = 0.f;
		float Seconds = 0.f;
		float StartSpeed = 0.f;
		float MaxSpeed = 0.f;
		float StartCharge = 0.f;
		bool bFromDrift = false;
		/** The nearest car ahead along the track when the boost started: its racer id and how far ahead (cm). INDEX_NONE = none near. */
		int32 AheadId = INDEX_NONE;
		float StartGap = 0.f;
	};
	FBoostLog BoostLog;
	/** The car was drifting after its previous step (a boost started in a drift ends it at once). */
	bool bStatsWasDrifting = false;

	/** The corners as the car drives them (dev log, for tuning the drift). Owned by the physics step. */
	FCornerLog CornerLog;
	/** What the driver asked of the car in its last step (the corner log reads the stick and the brake). */
	FVehicleInputState LastStepOutput;
	/** The sim's ForcePassRemaining at the last check; negative = not checked yet. */
	float StatsForcePassRemaining = -1.f;
	int32 StatsLap = INDEX_NONE;
	int32 StatsBoostCount = 0;
	float StatsLockout = 0.f;
	float StatsOverslide = 0.f;
	int32 StatsMistakeCount = 0;
	FString VehicleName;
	/** Next time (vehicle sim time) an AI_STEP line is written (ch.Debug.AILog). */
	double NextStepLogTime = 0.0;
};
