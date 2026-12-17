// Hover physics step. Plain data in, forces out: no UObject access.
//
// It runs once per fixed physics step and only touches the physics-thread body
// handle, so it can later move unchanged into a Chaos sim callback (needed for
// network prediction) without rewriting the physics.

#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "Vehicle/VehicleInputState.h"

namespace Chaos
{
	class FRigidBodyHandle_Internal;
}

/** Snapshot of the tunables used by one physics step (data asset values with console overrides applied). */
struct FHoverSimParams
{
	/** Number of samples the steering-by-speed curve is baked into. */
	static constexpr int32 SteeringSamples = 16;
	/** Speed ratio (speed / top speed) covered by the baked steering samples. */
	static constexpr float SteeringSampleRange = 1.5f;
	/** Samples of the acceleration-by-speed curve over speed ratio 0..1 (one per 1% of top speed). */
	static constexpr int32 AccelerationSamples = 101;

	// Hover
	TArray<FVector, TInlineAllocator<8>> HoverPoints;
	float RideHeight = 0.f;
	float HoverFrequency = 0.f;
	float HoverDampingRatio = 0.f;
	float TraceRadius = 0.f;
	float GroundedExtraReach = 0.f;
	int32 MinGroundedPoints = 1;

	// Gravity
	float GravityAcceleration = 0.f;
	float AirGravityMultiplier = 1.f;

	// Drive (speeds in cm/s, accelerations in cm/s^2)
	float MaxSpeed = 1.f;
	float Acceleration = 0.f;
	float AccelFalloffExponent = 1.f;
	float BrakeDeceleration = 0.f;
	float ReverseMaxSpeed = 1.f;
	float ReverseAcceleration = 0.f;
	float BrakeToReverseSpeed = 0.f;
	float CoastDrag = 0.f;
	float OverspeedDrag = 0.f;
	float AirThrustMultiplier = 0.f;

	// Steering (radians per second)
	float MaxYawRate = 0.f;
	TStaticArray<float, SteeringSamples> SteeringBySpeed;
	/** Share of Acceleration by forward speed / top speed (baked from the tuning asset's curve). */
	TStaticArray<float, AccelerationSamples> AccelerationBySpeed;
	float YawResponse = 0.f;
	bool bInvertSteeringInReverse = true;
	float AirSteeringMultiplier = 0.f;

	// Grip
	float LateralGrip = 0.f;

	// Drift (speeds in cm/s, angles in degrees)
	float DriftGrip = 0.f;
	float DriftYawMultiplier = 1.f;
	float DriftMinTurn = 0.f;
	float DriftMinSpeed = 0.f;
	float DriftEndSpeed = 0.f;
	float DriftChargeRate = 0.f;
	/** Charge by speed (cm/s): the low scale at the low speed and below, the high scale at the high speed and above. */
	float DriftChargeLowSpeed = 0.f;
	float DriftChargeHighSpeed = 0.f;
	float DriftChargeLowSpeedScale = 1.f;
	float DriftChargeHighSpeedScale = 1.f;
	/** A drift to the other side within the window (s) of the one before charges this many times faster. */
	float DriftSwitchChargeScale = 1.f;
	float DriftSwitchWindow = 0.f;
	float DriftFullChargeSlipAngle = 1.f;
	/** Slip angle past which a drift turns into an uncontrolled slide. */
	float DriftCriticalSlipAngle = 180.f;
	/** Seconds for grip and steering to come back once the slide is below the critical angle again. */
	float DriftRecoveryTime = 0.f;
	float OverslideGripMultiplier = 1.f;
	float OverslideSteerMultiplier = 1.f;
	/** Turn rate (rad/s) added at once when a drift starts, so the nose snaps into the slide. 0 = none. */
	float DriftStartYawKick = 0.f;
	/**
	 * Starting a boost while drifting ends the drift and turns this share (0..1) of the sideways
	 * slide into the nose's direction, speed kept. 0 = a boost does not touch the drift.
	 */
	float DriftBoostExitAlign = 0.f;
	/**
	 * Sideways push (cm/s^2 at full stick) while drifting: the stick's direction slides the car that way
	 * for the whole drift (its side is still picked once, at the start). 0 = the stick only widens or
	 * tightens the drift.
	 */
	float DriftStickSlide = 0.f;
	/**
	 * Strong drift (input bDriftStrong): the drift turn rate and the sideways slide are multiplied by
	 * these, and the start kick is given again when it begins. 1 = a strong drift is a normal drift.
	 */
	float DriftStrongYawScale = 1.f;
	float DriftStrongSlideScale = 1.f;
	/** A strong drift fills the boost meter this many times faster than a normal drift. */
	float DriftStrongChargeScale = 1.f;
	/**
	 * Share (0..1) of the speed a drift's sideways grip takes away that is given back along the direction
	 * of travel. 1 = a drift costs no speed against driving straight; 0 = the drift slows the car.
	 */
	float DriftKeepSpeed = 0.f;

	// Close pass (distances in cm, speed in cm/s)
	/** Half the body width: the sideways sweeps measure the gap from the body's side. */
	float BodyHalfWidth = 0.f;
	float ClosePassMinSpeed = 0.f;
	float ClosePassMaxDistance = 0.f;
	float ClosePassFullDistance = 0.f;
	float ClosePassContactDistance = 0.f;
	float ClosePassChargeRate = 0.f;
	float ClosePassHitLockout = 0.f;
	float ClosePassTraceRadius = 1.f;

	// Boost (the meter goes from 0 to MaxBoostCharge)
	/** Number of equal segments the meter is divided into. The active ability spends one whole segment. */
	int32 BoostSegments = 1;
	/** Meter drained per second while the boost button is held. */
	float BoostDrainRate = 0.f;
	/** Meter spent the moment a boost starts. */
	float BoostStartCost = 0.f;
	/** A boost cannot start below this charge. */
	float BoostMinStartCharge = 0.f;
	float BoostImpulse = 0.f;
	float BoostMaxSpeed = 1.f;
	float BoostAccelMultiplier = 1.f;
	/** Dev only: keeps the boost meter full. */
	bool bInfiniteBoost = false;

	/** Pull or push from a track zone for this step (cm/s^2, world space). Acts on the ground only. */
	FVector ExternalAcceleration = FVector::ZeroVector;

	// Air
	float AirLevelStrength = 0.f;
	float AirLevelDamping = 0.f;

	// Control loss after a strong hit (wobble, spin-out)
	float ControlLossGripMultiplier = 1.f;
	float ControlLossSteerMultiplier = 1.f;

	/** Steering multiplier for a speed ratio, linearly interpolated from the baked samples. */
	float GetSteeringMultiplier(float SpeedRatio) const;

	/** Share of the full forward acceleration at a speed ratio (0..1), linearly interpolated from the baked samples. */
	float GetAccelerationShare(float SpeedRatio) const;
};

/** What one hover point saw and did in the last step (debug and HUD). */
struct FHoverPointState
{
	FVector WorldPosition = FVector::ZeroVector;
	FVector TraceEnd = FVector::ZeroVector;
	bool bOverGround = false;
	/** Clearance below the point in cm (valid when bOverGround). */
	float Height = 0.f;
	/** Spring compression in cm (0 when the ground is out of the spring's reach). */
	float Compression = 0.f;
};

/**
 * Drift and boost state. Unlike the rest of FHoverSimState this is not just a report:
 * it carries over from one physics step to the next.
 */
struct FDriftBoostState
{
	static constexpr float MaxBoostCharge = 1.f;

	bool bDrifting = false;
	/** +1 = drifting to the right, -1 = to the left. Locked when the drift starts. */
	float DriftDirection = 0.f;
	/** Side of the last drift (0 = none yet), seconds since it ended, and whether the running drift switched sides from it. */
	float LastDriftDirection = 0.f;
	float SinceLastDrift = 0.f;
	bool bDriftSwitched = false;
	/**
	 * Seconds of reduced grip and steering left after a drift went past the critical slip angle.
	 * Held at the full recovery time while the slide is still past that angle. 0 = full control.
	 */
	float OverslideTimeRemaining = 0.f;
	/** After an overslide a new drift needs a fresh button press, not a button that was simply kept held. */
	bool bDriftNeedsNewPress = false;
	/**
	 * Boost meter, 0..MaxBoostCharge, shown in equal segments. Filled by drifting (and later by
	 * near misses and pickups). Holding boost drains it continuously; the active ability spends
	 * one whole segment.
	 */
	float BoostCharge = 0.f;
	/** True while the boost from the meter is running (button held and meter not empty). */
	bool bBoosting = false;
	/**
	 * Seconds of Jet Boost (item) left. It drives the car like the boost but is separate from the meter:
	 * nothing is drained, and the boost from the meter does not run meanwhile (a new press starts it afterwards).
	 */
	float JetBoostTimeRemaining = 0.f;
	/** A Jet Boost was just started: the next step gives its starting kick. */
	bool bJetBoostKickPending = false;
	/** Number of Jet Boosts started so far. Lets camera/VFX/audio notice a new one. */
	int32 JetBoostCount = 0;
	/** Number of boosts started so far. Lets camera/VFX/audio notice a new boost. */
	int32 BoostCount = 0;
	/** Number of times the active ability button spent a segment. An ability system reacts to this. */
	int32 AbilityUseCount = 0;
	/** Number of times a boost pulled the car out of a drift (DriftBoostExitAlign). Lets the camera react. */
	int32 DriftBoostExitCount = 0;
	/** The running drift is a strong drift (see FHoverSimParams::DriftStrongYawScale). */
	bool bDriftStrong = false;
	/** Number of tight overtakes that filled the meter. Lets the HUD and audio notice a new one. */
	int32 TightOvertakeCount = 0;
	/** Number of perfect starts (start boost). Lets the HUD notice one. */
	int32 StartBoostCount = 0;
	/** 0..1: how much slipstream this car has built up (behind another car). Drives the slipstream bonus. */
	float SlipstreamLevel = 0.f;
	/** In another car's wake in the last step. */
	bool bInSlipstream = false;
	/** Seconds left without close-pass charging after touching or hitting a wall or object. */
	float ClosePassLockoutRemaining = 0.f;
	/** True when the last step charged the meter from a close pass. */
	bool bClosePassCharging = false;

	bool IsJetBoosting() const { return JetBoostTimeRemaining > 0.f; }
	/** The car drives boosted, from the meter or from a Jet Boost. */
	bool IsBoosting() const { return bBoosting || IsJetBoosting(); }
	bool IsOversliding() const { return OverslideTimeRemaining > 0.f; }
};

/** One sideways sweep that measures the gap to a wall (debug and HUD). */
struct FWallProbeState
{
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	/** Gap between the side of the body and the wall in cm. Negative = no wall within reach. */
	float Clearance = -1.f;
};

/** Result of the last physics step. */
struct FHoverSimState
{
	static constexpr int32 NumWallProbes = 2;

	FDriftBoostState DriftBoost;

	/** Sideways sweeps: [0] = left, [1] = right. */
	FWallProbeState WallProbes[NumWallProbes];
	/** Smallest gap to a wall on either side in cm. Negative = no wall within reach. */
	float WallClearance = -1.f;

	/** Seconds of reduced grip and steering left after a strong hit. Carries over between steps like DriftBoost. */
	float ControlLossTimeRemaining = 0.f;

	/**
	 * Spin-out from an item hit: the car turns around its own axis on the track while control is lost, then
	 * straightens. The turn is display only (the body keeps its heading, so the car comes out pointing the
	 * way it went in); SpinYawTotal is the whole turn in degrees (positive = to the right) over SpinDuration.
	 */
	float SpinTimeRemaining = 0.f;
	float SpinDuration = 0.f;
	float SpinYawTotal = 0.f;
	/** How the loss of control is shown (EHitReaction as a number: spin, bounce, swing, stop). A bouncing car takes no other hit. */
	uint8 HitReaction = 0;
	/**
	 * The nose swings left and right while something has hold of the car (Timeless Speed): -1..1 of the
	 * tuning's swing angle, positive = to the right. Display only; the body keeps its heading.
	 */
	float NoseSwing = 0.f;
	/** Share of its thrust the car has while the spin lasts. */
	float SpinThrustShare = 1.f;
	/** Number of spin-outs so far. Lets HUD/VFX/audio notice a new one. */
	int32 SpinCount = 0;

	/**
	 * Seconds of Shield (item) left. A shielded car loses no control and no boost to a hit. Walls and cars
	 * do not end the shield (see FVehicleImpactSim); the first thing aimed at the car does (a meteor, a zone
	 * that unsettles it or takes its boost, a rival's item): it is absorbed whole and the shield is gone.
	 * Such things ask AbsorbHit() first.
	 */
	float ShieldTimeRemaining = 0.f;
	/** Number of shields started and of hits a shield absorbed. Let HUD/VFX/audio notice them. */
	int32 ShieldCount = 0;
	int32 ShieldAbsorbCount = 0;

	bool IsShielded() const { return ShieldTimeRemaining > 0.f; }

	/**
	 * Slow ground under the car (grass, snow, mud, water beside the road; UHoverMovementComponent::StepSurface).
	 * SurfaceName = the ground the two levels belong to, None on the road once both are back to 0.
	 * Sink level = how much of the surface's sinking is on, slow level = how much of its slowing (0..1; a
	 * running boost keeps the slow level down). Both move gradually so the edge of the road gives no jolt.
	 */
	FName SurfaceName;
	float SurfaceSinkLevel = 0.f;
	float SurfaceSlowLevel = 0.f;

	/** True when a running shield takes the hit instead of the car; the shield is gone afterwards. */
	bool AbsorbHit()
	{
		if (!IsShielded())
		{
			return false;
		}
		ShieldTimeRemaining = 0.f;
		++ShieldAbsorbCount;
		return true;
	}
	TArray<FHoverPointState, TInlineAllocator<8>> Points;
	int32 PointsOverGround = 0;
	bool bGrounded = false;
	/** Average clearance of the points that are over ground, in cm. Negative when none is. */
	float AverageHeight = -1.f;
	FVector Location = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	/** Speed along the car's nose (negative in reverse) and to its right, in cm/s. */
	float ForwardSpeed = 0.f;
	float LateralSpeed = 0.f;
	/** Turn rate around the car's up axis in degrees per second (positive = turning right). */
	float YawRate = 0.f;
	/** Angle between where the car points and where it moves, in degrees (positive = sliding to the right). */
	float SlipAngle = 0.f;
	float Yaw = 0.f;
	float DeltaTime = 0.f;
	/** Human driver's reset: 0..1, how far the held reset button has got; 1 = the car is put back. For the HUD. */
	float ResetHoldProgress = 0.f;
	/** Number of times a human driver's car was put back on the track. Lets the HUD notice a new one. */
	int32 PlayerRespawnCount = 0;
	/** Put back on the track a moment ago: the car passes through other cars (see UHoverMovementComponent::StepGhost). */
	bool bGhost = false;
	/** Seconds of that left; the car stays a ghost after it while it still overlaps another car. */
	float GhostTimeRemaining = 0.f;
	/** Computer driver: the racer the car's running ability wants driven into (Rokka's ram); INDEX_NONE = nobody. */
	int32 AbilityChaseRacerId = INDEX_NONE;
};

/**
 * Sweeps a sphere from Start to End against the track.
 * Returns true on a hit and writes how far the sphere centre travelled.
 */
using FHoverTraceFunction = TFunctionRef<bool(const FVector& Start, const FVector& End, float Radius, float& OutDistance)>;

struct FHoverSim
{
	/**
	 * Applies hover, gravity, thrust, steering, grip, drift, boost and air control to the body
	 * for one physics step.
	 * @param bBoostPressed    true on the step right after the boost button went down. Starts a boost
	 *                         even if the button was released again before this step ran.
	 * @param bAbilityPressed  true on the step right after the ability button went down (press, not hold).
	 */
	static void Step(
		Chaos::FRigidBodyHandle_Internal& Body,
		const FHoverSimParams& Params,
		const FVehicleInputState& Input,
		bool bBoostPressed,
		bool bAbilityPressed,
		FHoverTraceFunction Trace,
		float DeltaTime,
		FHoverSimState& OutState);
};
