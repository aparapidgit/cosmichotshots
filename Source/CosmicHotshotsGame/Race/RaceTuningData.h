// Race rules tuning: laps, overtake detection, gaps and track projection.
// All values are placeholders to be tuned by playtesting. The project default asset is set in
// Project Settings > Cosmic Hotshots > Race; without one, the class defaults below are used.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RaceTuningData.generated.h"

UCLASS(BlueprintType)
class COSMICHOTSHOTSGAME_API URaceTuningData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Laps per race (later the race setup / track definition overrides this). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race", meta = (ClampMin = "1"))
	int32 NumLaps = 3;

	/** How far around its previous position a car is searched for on the track line (cm, each way). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track", meta = (ClampMin = "100.0"))
	float ProjectionWindow = 3000.f;

	/** When the nearby search finds the line farther than this (cm), the whole track is searched (teleports). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track", meta = (ClampMin = "100.0"))
	float ReacquireDistance = 2500.f;

	/** A checkpoint marker farther than this (cm, sideways) from the track line is reported as misplaced. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track", meta = (ClampMin = "0.0"))
	float CheckpointTolerance = 500.f;

	/** A new order between two cars must hold this long (s) before it counts as an overtake. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overtake", meta = (ClampMin = "0.0"))
	float OvertakeConfirmTime = 0.4f;

	/** One car counts as ahead of another only with at least this lead along the track (cm). Hysteresis against jitter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overtake", meta = (ClampMin = "0.0"))
	float OvertakeMargin = 200.f;

	/** After A overtakes B, another overtake of B by A counts again only after this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overtake", meta = (ClampMin = "0.0"))
	float OvertakePairCooldown = 3.f;

	/**
	 * An overtake is close when the sideways distance (cm) between the cars at the moment they were
	 * level is at most this. The speed difference does not matter (developer decision).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overtake", meta = (ClampMin = "0.0"))
	float CloseOvertakeLateral = 600.f;

	/** Time gaps: every car records when it passed each stretch of this length (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaps", meta = (ClampMin = "50.0"))
	float GapBucketSize = 1000.f;

	/** Time gaps where no passing time exists yet: distance divided by at least this speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaps", meta = (ClampMin = "1.0"))
	float MinGapSpeed = 1000.f;

	/**
	 * Seconds before a collected item box comes back. Short (developer decision): at 5 s the cars in front
	 * broke the boxes and the back of the field found them gone (winner 9 boxes a race, the last two about 2).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Items", meta = (ClampMin = "0.1"))
	float ItemBoxRespawnTime = 1.5f;

	/** Seconds the item roulette runs before the item can be used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Items", meta = (ClampMin = "0.0"))
	float ItemRollDuration = 1.5f;

	/** A car collects a box when its centre comes this close to the box (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Items", meta = (ClampMin = "10.0"))
	float ItemPickupRadius = 250.f;

	/** Seconds a computer driver needs to take a good moment for its ready item (its reaction time). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Items", meta = (ClampMin = "0.0"))
	float AIItemUseDelay = 1.f;

	/** Seconds (on top of the reaction time) a computer driver waits for a good moment before it uses the item anyway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Items", meta = (ClampMin = "0.0"))
	float AIItemUsePatience = 6.f;

	/** Seconds of countdown (3-2-1) before the cars may move. 0 = the race starts at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race", meta = (ClampMin = "0.0"))
	float CountdownSeconds = 3.f;

	/** Seconds after the first human finishes before the race ends for everybody still driving. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race", meta = (ClampMin = "0.0"))
	float FinishTimeout = 30.f;

	// Malware race (ERaceType::Malware): one car carries the Malware; it passes to the car it touches, and whoever
	// carries it over the finish line is classified last.

	/** Seconds after GO before the race hands out the Malware. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareGiveTime = 10.f;

	/**
	 * The Malware goes to a random car among the leading and middle places: places 1 to this share of the cars
	 * racing, rounded up (0.75 = places 1 to 6 of 8). The cars at the back never get it from the race.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MalwareMaxRankShare = 0.75f;

	/** Seconds after the Malware changed cars before it can change again, so two cars rubbing do not swap it back and forth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwarePassCooldown = 1.f;

	/**
	 * The car that carries the Malware gets this much more top speed and acceleration (0.1 = +10 %), so a
	 * carrier left behind can catch somebody to pass it on to (developer decision). Human and computer drivers alike.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareCarrierSpeedBonus = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Malware", meta = (ClampMin = "0.0"))
	float MalwareCarrierAccelerationBonus = 0.1f;

	// Player recovery: a human driver is put back on the track like a stuck computer driver (FTrackRecovery),
	// by holding the reset button or, off the track or upside down, by itself.

	/** Seconds the reset button has to be held before the car is put back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player recovery", meta = (ClampMin = "0.0"))
	float PlayerResetHoldTime = 1.f;

	/** Seconds after being put back before the button works again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player recovery", meta = (ClampMin = "0.0"))
	float PlayerResetCooldown = 3.f;

	/** Seconds off the track or upside down before a human's car is put back by itself. 0 = never by itself. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player recovery", meta = (ClampMin = "0.0"))
	float PlayerOffTrackTime = 3.f;

	/** The car comes back this far (cm) behind the last place where it was making progress, at this speed (km/h). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player recovery", meta = (ClampMin = "0.0"))
	float PlayerRecoveryBackDistance = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player recovery", meta = (ClampMin = "0.0"))
	float PlayerRecoverySpeedKmh = 40.f;

	/**
	 * A fall (off an open edge, off a platform, into a chasm; human and computer drivers alike): a car this
	 * far (cm) below the track for FallTime seconds is put back at once. Depth 0 = no fall rule.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fall", meta = (ClampMin = "0.0"))
	float FallDepth = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fall", meta = (ClampMin = "0.0"))
	float FallTime = 0.3f;

	/** A car that fell sideways comes back level with where it left the road, this far (cm) in from that edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fall", meta = (ClampMin = "0.0"))
	float FallEdgeInset = 300.f;

	/** A car below the road up to this far (cm) past a chasm's end counts as fallen into that chasm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fall", meta = (ClampMin = "0.0"))
	float FallGapReach = 10000.f;

	/**
	 * Seconds a car put back on the track (a human's or a computer driver's) passes through other cars, so
	 * nobody rams it while it is slow. It lasts longer while the car still overlaps another one. 0 = no ghost.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recovery", meta = (ClampMin = "0.0"))
	float RespawnGhostTime = 2.f;
};
