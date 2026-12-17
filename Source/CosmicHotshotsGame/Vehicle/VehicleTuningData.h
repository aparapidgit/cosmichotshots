// Vehicle tuning: every number of the hover physics lives here, never in code.

#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "VehicleTuningData.generated.h"

class UMaterialInterface;

/**
 * Base tuning for a hovercar. Per-character differences are small modifiers
 * applied on top of this asset (see UCharacterDefinition, added later).
 * Units: centimetres, seconds, kilograms, degrees.
 */
UCLASS(BlueprintType)
class COSMICHOTSHOTSGAME_API UVehicleTuningData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UVehicleTuningData();

	// ---------------------------------------------------------------- Body

	/** Full size of the body (length, width, height). Collision is two lengthwise capsules filling this box. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "1.0"))
	FVector BodySize = FVector(400.0, 200.0, 100.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "1.0"))
	float MassKg = 1000.f;

	/** Engine angular damping of the rigid body (1/s). Calms leftover wobble. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "0.0"))
	float AngularDamping = 1.f;

	/** Friction of the body against walls and other cars. Keep near zero so it never snags on seams. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "0.0"))
	float BodyFriction = 0.f;

	/** Bounciness of the body. Arcade impulses are added by the impact system, so keep at zero. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BodyRestitution = 0.f;

	/**
	 * Material of the grey-box placeholder car, used while a character has no hovercar mesh.
	 * It must have a vector parameter named "Colour"; the vehicle sets it to the character colour.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TSoftObjectPtr<UMaterialInterface> PlaceholderMaterial;

	/** Colour of the placeholder car when the vehicle has no character. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	FLinearColor PlaceholderColour = FLinearColor(0.35f, 0.35f, 0.35f);

	/** How hard this car hits others. Scales the knock-back it GIVES in a collision. 1 = neutral. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "0.1"))
	float RamPower = 1.f;

	/** How well this car resists hits. Divides the knock-back it RECEIVES in a collision. 1 = neutral. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "0.1"))
	float Stability = 1.f;

	// -------------------------------------------------------------- Impact

	/** Arcade bounce between two cars: fraction of the closing speed that is thrown back, before RamPower and Stability. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float VehicleBounce = 0.6f;

	/** A hit never changes the car's speed by more than this (cm/s), so no hit launches a car off the track. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float MaxImpactSpeedChange = 1200.f;

	/** Hits weaker than this (cm/s of closing speed) are ignored: no bounce, no feedback. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float MinImpactSpeed = 80.f;

	/** After a hit with the same car or wall, further hits with it are ignored for this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float ImpactCooldown = 0.2f;

	/**
	 * A contact with another car is a SIDE contact when its direction is within this angle (degrees) of the
	 * car's sideways axis. Side-contact passives (Glick) only act on those.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "1.0", ClampMax = "89.0"))
	float SideContactMaxAngle = 45.f;

	/** Received speed change (cm/s) from which a hit causes a wobble (brief loss of grip and steering). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float WobbleThreshold = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float WobbleDuration = 0.4f;

	/** Received speed change (cm/s) from which a hit causes a spin-out. Always short and readable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float SpinOutThreshold = 750.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float SpinOutDuration = 0.8f;

	/** Turn rate added by a spin-out (degrees per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float SpinOutYawRate = 260.f;

	/** Grip multiplier while wobbling or spinning out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ControlLossGripMultiplier = 0.35f;

	/** Steering multiplier while wobbling or spinning out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ControlLossSteerMultiplier = 0.4f;

	/** Bounce off a wall: fraction of the speed into the wall that is thrown back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float WallBounce = 0.35f;

	/** Share of the speed ALONG the wall lost in a hard wall hit (0..1). Light scrapes lose proportionally less. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WallSpeedLoss = 0.35f;

	/** Speed into the wall (cm/s) that counts as a hard hit for WallSpeedLoss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "1.0"))
	float WallHardHitSpeed = 1500.f;

	/**
	 * Share of the full boost meter (0..1) lost in the weakest wall or object hit that counts
	 * (one just above MinImpactSpeed). Applied once per hit.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WallBoostLossMin = 0.10f;

	/** Share of the full boost meter lost in a hard wall or object hit (WallHardHitSpeed or more). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WallBoostLossMax = 0.20f;

	/**
	 * Head-on wall hit (developer decision, 2026-12-17): a car that drives into a wall, rock or wreck at this
	 * angle to its surface or steeper (degrees; 90 = straight in) stops on the spot. A shallower hit is a side hit.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float WallStopAngle = 45.f;

	/**
	 * Only a thing whose top stands at least this far (cm) above the car's centre stops the car: a wall, a rock,
	 * a wreck. A piece of road (a ramp's lip, the far edge of a chasm, a seam) never does (developer decision).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float WallStopMinHeight = 100.f;

	/**
	 * Side wall contact: while a moving car touches a wall with its nose pointing into it, the nose is turned
	 * away from the wall at this rate (degrees per second), so a car cannot stick to a wall and slide along it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float WallNoseTurnRate = 40.f;

	/** The nose is turned until it points this far (degrees) away from the wall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0", ClampMax = "45.0"))
	float WallNoseClearAngle = 3.f;

	/** The nose is turned only while the car moves at least this fast (cm/s): a car standing at a wall is left alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0"))
	float WallNoseTurnMinSpeed = 300.f;

	// --------------------------------------------------------------- Hover

	/** Clearance between the underside of the body and the ground when resting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hover", meta = (ClampMin = "1.0"))
	float RideHeight = 60.f;

	/** Hover points in body space (on the underside). Each one traces down and pushes up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hover")
	TArray<FVector> HoverPoints;

	/** Natural frequency of the hover spring in Hz. Higher = stiffer, follows the ground more tightly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hover", meta = (ClampMin = "0.1"))
	float HoverFrequency = 3.f;

	/** Damping ratio of the hover spring. 1 = no bounce, below 1 = some bounce. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hover", meta = (ClampMin = "0.0"))
	float HoverDampingRatio = 0.7f;

	/** Radius of the sphere swept by each hover point. Smooths small steps between track segments. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hover", meta = (ClampMin = "0.0"))
	float HoverTraceRadius = 15.f;

	/** How far below the spring's reach a point still counts as "over ground" (grounded test only, no force). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hover", meta = (ClampMin = "0.0"))
	float GroundedExtraReach = 60.f;

	/** Vehicle is grounded when at least this many hover points are over ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hover", meta = (ClampMin = "1"))
	int32 MinGroundedPoints = 2;

	// ------------------------------------------------------------- Gravity

	/** Downward acceleration while grounded (cm/s^2). Engine gravity is disabled for the vehicle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity", meta = (ClampMin = "0.0"))
	float GravityAcceleration = 1500.f;

	/** Gravity multiplier while airborne, so jumps feel snappy instead of floaty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity", meta = (ClampMin = "0.0"))
	float AirGravityMultiplier = 1.5f;

	// --------------------------------------------------------------- Drive

	/** Top speed on throttle alone, in km/h. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive", meta = (ClampMin = "1.0"))
	float MaxSpeedKmh = 170.f;

	/** Forward acceleration at standstill with full throttle (cm/s^2). Fades out towards top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive", meta = (ClampMin = "0.0"))
	float Acceleration = 2200.f;

	/**
	 * Forward acceleration by speed: X = forward speed / top speed (0..1), Y = share of Acceleration (0..1).
	 * The default pulls hard up to ~80% of top speed and then reaches the top slowly, so corner exits,
	 * drifts and boosts matter on straights. Empty curve = the AccelFalloffExponent shape.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive")
	FRuntimeFloatCurve AccelerationBySpeed;

	/** Shape of the acceleration fade: accel * (1 - (speed / max)^exponent). Used in reverse, and forward when AccelerationBySpeed is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive", meta = (ClampMin = "0.1"))
	float AccelFalloffExponent = 2.f;

	/** Deceleration with full brake while moving forward (cm/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive", meta = (ClampMin = "0.0"))
	float BrakeDeceleration = 4000.f;

	/** Top speed in reverse, in km/h. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive", meta = (ClampMin = "1.0"))
	float ReverseMaxSpeedKmh = 50.f;

	/** Acceleration in reverse at standstill (cm/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive", meta = (ClampMin = "0.0"))
	float ReverseAcceleration = 1500.f;

	/** Below this forward speed (km/h) the brake starts reversing instead of braking. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive", meta = (ClampMin = "0.0"))
	float BrakeToReverseSpeedKmh = 3.f;

	/** Speed lost per second with no throttle and no brake, as a fraction of current speed (1/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive", meta = (ClampMin = "0.0"))
	float CoastDrag = 0.35f;

	/** How fast speed above the top speed bleeds off (1/s). Matters after boosts and downhill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive", meta = (ClampMin = "0.0"))
	float OverspeedDrag = 1.5f;

	/** Throttle strength while airborne, as a fraction of ground thrust. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AirThrustMultiplier = 0.2f;

	// ------------------------------------------------------------ Steering

	/** Turn rate with full steering, in degrees per second, before the speed curve is applied. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0.0"))
	float MaxYawRate = 110.f;

	/**
	 * Turn rate multiplier by speed. X = speed / top speed (0..1+), Y = multiplier.
	 * Low at standstill (no spinning on the spot), full at low speed, reduced at top speed for stability.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering")
	FRuntimeFloatCurve SteeringBySpeed;

	/** How quickly the car reaches the requested turn rate (1/s). Higher = sharper, more direct steering. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0.0"))
	float YawResponse = 8.f;

	/** Car-like steering while reversing (steering right swings the nose left). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering")
	bool bInvertSteeringInReverse = true;

	/** Turn rate while airborne, as a fraction of ground steering. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AirSteeringMultiplier = 0.4f;

	// ---------------------------------------------------------------- Grip

	/** Sideways speed removed per second, as a fraction (1/s). Low = slidey hover feel, high = on rails. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0.0"))
	float LateralGrip = 6.f;

	// --------------------------------------------------------------- Drift

	/** Sideways grip while drifting (1/s). Lower than LateralGrip so the car slides. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftGrip = 2.f;

	/** Turn rate multiplier while drifting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftYawMultiplier = 1.3f;

	/**
	 * A drift always turns in the direction it was started. This is the steering amount (0..1)
	 * when the stick is pushed fully AGAINST the drift (widest line); fully into the drift gives 1.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DriftMinTurn = 0.35f;

	/** Minimum forward speed (km/h) to start a drift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftMinSpeedKmh = 60.f;

	/** A drift ends when forward speed falls below this (km/h). Lower than the start speed to avoid flicker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftEndSpeedKmh = 40.f;

	/** Boost charge gained per second of drifting at full slip (the boost meter goes from 0 to 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftChargeRate = 0.08f;

	/**
	 * A drift fills the meter by the car's speed (developer decision): DriftChargeLowSpeedScale times the
	 * rate at DriftChargeLowSpeedKmh and below, DriftChargeHighSpeedScale times at DriftChargeHighSpeedKmh
	 * and above, in a straight line between the two.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftChargeLowSpeedKmh = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftChargeHighSpeedKmh = 160.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftChargeLowSpeedScale = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftChargeHighSpeedScale = 1.25f;

	/**
	 * A drift to the OTHER side, started within DriftSwitchWindow seconds of the drift before it, fills the
	 * meter this many times faster for as long as it lasts (developer decision: the second turn of a drift).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "1.0"))
	float DriftSwitchChargeScale = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftSwitchWindow = 1.f;

	/** Slip angle (degrees) at which a drift charges at the full rate. Smaller slides charge proportionally less. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.1"))
	float DriftFullChargeSlipAngle = 12.f;

	/**
	 * Critical slip angle (degrees between where the nose points and where the car moves).
	 * A drift pushed past it turns into an uncontrolled slide: the drift ends and grip and
	 * steering are reduced until the car stabilises.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float DriftCriticalSlipAngle = 30.f;

	/** Seconds for grip and steering to come back gradually once the slide is below the critical angle again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0"))
	float DriftRecoveryTime = 0.8f;

	/** Grip multiplier (on normal grip) right after losing control. Low = the car keeps sliding on inertia. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OverslideGripMultiplier = 0.35f;

	/** Steering multiplier right after losing control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OverslideSteerMultiplier = 0.3f;

	// --------------------------------------------------- Brake trigger drift
	// The drift of a car driven with the brake trigger drift (human drivers; developer decision). It
	// replaces the Drift values above for that car. Computer drivers still use the values above.

	/** Sideways grip while drifting (1/s). With the turn rate below it sets the angle the drift holds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0"))
	float TriggerDriftGrip = 4.f;

	/** Turn rate multiplier while drifting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0"))
	float TriggerDriftYawMultiplier = 1.5f;

	/** Share of the full drift turn with the stick fully against the drift (0..1). Higher = the stick turns the nose less. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TriggerDriftMinTurn = 0.35f;

	/** Turn rate (degrees per second) added at once when a drift starts, so the nose snaps into the slide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0"))
	float DriftStartKick = 50.f;

	/** Sideways push (cm/s^2 at full stick) in a drift: the stick slides the whole car that way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0"))
	float DriftStickSlide = 2200.f;

	/** Share (0..1) of the speed a drift loses to its sideways forces given back along the direction of travel. 1 = no speed lost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DriftKeepSpeed = 1.f;

	/** A boost started in a drift ends it and turns this share (0..1) of the sideways slide into the nose's direction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DriftBoostExitAlign = 0.85f;

	/** Strong drift (a new press soon after letting go of a drift): its turn rate is the drift's times this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "1.0"))
	float StrongDriftYawScale = 1.4f;

	/** Strong drift: its sideways slide is the drift's times this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "1.0"))
	float StrongDriftSlideScale = 1.5f;

	/** Strong drift: it fills the boost meter this many times faster than a normal drift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brake Trigger Drift", meta = (ClampMin = "1.0"))
	float StrongDriftChargeScale = 1.5f;

	// ------------------------------------------------------- Tight overtake
	// A tight overtake (side by side, confirmed by the race) fills the boost meter by a medium amount:
	// more than a close pass, less than a shortcut (risky driving, see CLAUDE.md).

	/** Boost meter gained by a tight overtake (the meter goes from 0 to 1). Times the character's TightOvertakeBoostMultiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tight Overtake", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TightOvertakeBoost = 0.12f;

	/** An overtake counts as tight when the two cars were at most this far apart sideways (cm) as they drew level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tight Overtake", meta = (ClampMin = "0.0"))
	float TightOvertakeMaxLateral = 400.f;

	// ----------------------------------------------------------- Character Stats
	// One level of a character's driving stat (FCharacterStatLevels; level 3 = this base car) changes the
	// stat by this share. Mild on purpose. Tune these steps before touching a single character.

	/** Top speed per Speed level. The smallest step: top speed decides races the most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character Stats", meta = (ClampMin = "0.0", ClampMax = "0.2"))
	float StatSpeedStep = 0.006f;

	/** Acceleration per Acceleration level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character Stats", meta = (ClampMin = "0.0", ClampMax = "0.2"))
	float StatAccelerationStep = 0.06f;

	/** Turn rate per Handling level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character Stats", meta = (ClampMin = "0.0", ClampMax = "0.2"))
	float StatHandlingStep = 0.06f;

	/** Push given and push withstood (RamPower and Stability) per Ram level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character Stats", meta = (ClampMin = "0.0", ClampMax = "0.4"))
	float StatRamStep = 0.1f;

	// ----------------------------------------------------------- Slipstream
	// Driving close behind another car (in its wake) builds a bonus to top speed and acceleration, so the
	// car behind can pull alongside on a straight. Every driver gets it; characters can get more
	// (UCharacterDefinition::SlipstreamMultiplier).

	/** A car ahead along the track within this distance (cm) gives slipstream. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream", meta = (ClampMin = "0.0"))
	float SlipstreamMaxDistance = 2500.f;

	/** ... and at most this far to the side of this car's line (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream", meta = (ClampMin = "0.0"))
	float SlipstreamMaxLateral = 300.f;

	/** Both cars must be faster than this along the track (km/h). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream", meta = (ClampMin = "0.0"))
	float SlipstreamMinSpeedKmh = 100.f;

	/** Seconds in the wake to build the full bonus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream", meta = (ClampMin = "0.01"))
	float SlipstreamBuildTime = 1.f;

	/** Seconds for the full bonus to fade out after leaving the wake. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream", meta = (ClampMin = "0.01"))
	float SlipstreamFadeTime = 0.8f;

	/**
	 * A hit shown as a bounce (developer decision, 2026-12-17): the car is catapulted straight up, suddenly and
	 * fast, to HitBounceHeight (cm) within HitBounceRiseTime (s); it falls fast, over HitBounceFallTime; it hops
	 * once more, quickly and only to HitBounceSecondHeight, within HitBounceSecondTime, and then stands where it
	 * started until the time without control is over. All the times shrink together when that time is shorter
	 * than their sum. Display only.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit reactions", meta = (ClampMin = "0.0"))
	float HitBounceHeight = 320.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit reactions", meta = (ClampMin = "0.01"))
	float HitBounceRiseTime = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit reactions", meta = (ClampMin = "0.01"))
	float HitBounceFallTime = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit reactions", meta = (ClampMin = "0.0"))
	float HitBounceSecondHeight = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit reactions", meta = (ClampMin = "0.01"))
	float HitBounceSecondTime = 0.3f;

	/** A hit shown as a slide with a swinging nose: the nose goes this far to each side (degrees) at first, this many swings there and back, dying away. Display only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit reactions", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float HitSwingAngle = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit reactions", meta = (ClampMin = "0.5"))
	float HitSwingCount = 2.5f;

	/** Seconds for slow ground beside the road (grass, snow, mud, water) to take full hold of the car, and to let go of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain", meta = (ClampMin = "0.01"))
	float SurfaceBlendTime = 0.3f;

	/** Top speed bonus at full slipstream (0.04 = +4 %). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream", meta = (ClampMin = "0.0"))
	float SlipstreamMaxSpeedBonus = 0.04f;

	/** Acceleration bonus at full slipstream (0.10 = +10 %). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slipstream", meta = (ClampMin = "0.0"))
	float SlipstreamAccelerationBonus = 0.10f;

	// ---------------------------------------------------------- Close pass
	// Driving fast right next to a wall or obstacle (without touching it) fills the boost meter.
	// Closer = faster. Touching or hitting the wall stops it for a moment, so scraping pays nothing.

	/** Below this forward speed a close pass gives nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close Pass", meta = (ClampMin = "0.0"))
	float ClosePassMinSpeedKmh = 120.f;

	/** Gap (cm) between the side of the body and the wall at which charging starts (slowly). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close Pass", meta = (ClampMin = "1.0"))
	float ClosePassMaxDistance = 150.f;

	/** Gap (cm) at or below which charging runs at the full rate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close Pass", meta = (ClampMin = "0.0"))
	float ClosePassFullDistance = 40.f;

	/** Gap (cm) that counts as touching the wall: no charge, and the lockout below starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close Pass", meta = (ClampMin = "0.0"))
	float ClosePassContactDistance = 5.f;

	/** Boost meter gained per second at the full rate (the meter goes from 0 to 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close Pass", meta = (ClampMin = "0.0"))
	float ClosePassChargeRate = 0.10f;

	/** Seconds without close-pass charging after touching or hitting a wall or object. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close Pass", meta = (ClampMin = "0.0"))
	float ClosePassHitLockout = 0.75f;

	/** Radius (cm) of the sideways sweeps that measure the gap. Must stay below the body's height above the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close Pass", meta = (ClampMin = "1.0"))
	float ClosePassTraceRadius = 20.f;

	// --------------------------------------------------------------- Boost

	/**
	 * Number of equal segments the boost meter is divided into (the meter goes from 0 to 1).
	 * Pressing the active ability button spends one whole segment.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "1", ClampMax = "10"))
	int32 BoostSegments = 3;

	/** Meter drained per second while the boost button is held. 0.28 = a full meter lasts about 3.5 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "0.0"))
	float BoostDrainRate = 0.28f;

	/** Meter spent the moment a boost starts, so tapping the button cannot farm the starting kick. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BoostStartCost = 0.05f;

	/** A boost cannot start with less than this in the meter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BoostMinStartCharge = 0.08f;

	/** Instant forward speed added when a boost starts (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "0.0"))
	float BoostImpulse = 350.f;

	/** Top speed while boosting, in km/h. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "1.0"))
	float BoostMaxSpeedKmh = 225.f;

	/** Acceleration multiplier while boosting. The boost pushes at full throttle while its button is held, even with the throttle released. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boost", meta = (ClampMin = "0.0"))
	float BoostAccelMultiplier = 1.8f;

	// ----------------------------------------------------------- Start Boost

	/**
	 * Start boost: a throttle press that begins this many seconds or less before GO and is held until GO
	 * gives an instant kick at the start. Pressing earlier or later gives nothing. 0 = no start boost.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start Boost", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float StartBoostWindow = 0.3f;

	/** Instant forward speed a perfect start adds at GO (cm/s). Does not use the boost meter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start Boost", meta = (ClampMin = "0.0"))
	float StartBoostImpulse = 900.f;

	/** Throttle at or above this counts as pressed for the start boost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start Boost", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float StartBoostThrottleThreshold = 0.5f;

	// ----------------------------------------------------------------- Air

	/** How strongly the car levels itself (pitch and roll) while airborne (1/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (ClampMin = "0.0"))
	float AirLevelStrength = 30.f;

	/** Damping of pitch and roll rotation while airborne (1/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (ClampMin = "0.0"))
	float AirLevelDamping = 8.f;
};
