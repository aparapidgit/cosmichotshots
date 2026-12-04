// Driving input config: which Enhanced Input assets drive a race vehicle.
// The player controller reads this asset, so input assets are never hard-coded.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DrivingInputConfig.generated.h"

class UInputAction;
class UInputMappingContext;

UCLASS(BlueprintType)
class COSMICHOTSHOTSGAME_API UDrivingInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Key and button bindings for driving. Added to the local player while they control a vehicle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	int32 MappingPriority = 0;

	/** Axis1D, 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> Throttle;

	/** Axis1D, 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> Brake;

	/** Axis1D, -1 (left) .. +1 (right) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> Steer;

	/** Hold to boost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> Boost;

	/** Press to use the character's active ability (spends one segment of the boost meter). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> Ability;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> UseItem;

	/** Controller rumble strength (0..1) for the strongest impact. Weaker hits rumble proportionally less. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumble", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ImpactRumbleMaxIntensity = 0.8f;

	/** How long an impact rumble lasts (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumble", meta = (ClampMin = "0.0"))
	float ImpactRumbleDuration = 0.25f;

	/** Hold to look behind the car. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> LookBack;

	/** Hold to be put back on the track (how long: URaceTuningData::PlayerResetHoldTime). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> Reset;

	// ------------------------------------------------- Brake trigger drift
	// The brake trigger (L2 / S) also drifts (see Player/TriggerDriftInput.h): with the throttle held a
	// press drifts to the stick's side; without throttle one press slows down, two quick presses brake.

	/** Seconds between the start of two brake presses (without throttle) that still count as a double press = full brake. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.05"))
	float DoubleTapTime = 0.3f;

	/** Share of the full brake (0..1) that one press without throttle gives (gentle slowing down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SlowBrakeShare = 0.35f;

	/** Throttle (0..1) held when the brake trigger is pressed that makes the press a drift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DriftThrottleThreshold = 0.5f;

	/** How far (0..1) the stick must point to one side to pick a drift's side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DriftSteerThreshold = 0.35f;

	/** Seconds after letting go of a drift in which a new press (with throttle) brings it back as a strong drift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0"))
	float StrongDriftWindow = 0.5f;
};
