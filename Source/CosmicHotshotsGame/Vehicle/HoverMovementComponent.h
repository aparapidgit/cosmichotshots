// Hover movement: drives one rigid body with custom arcade hover physics.
//
// Physics runs in AsyncPhysicsTickComponent, which the engine calls once per
// FIXED physics step (Project Settings > Physics > Tick Physics Async), so the
// driving feel does not depend on the frame rate. The engine runs that callback
// on the game thread while the physics thread waits, so reading the input and
// the tuning asset there is safe; body state must go through the physics-thread
// handle.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Race/CornerLog.h"
#include "Race/TrackRecovery.h"
#include "Vehicle/HoverSim.h"
#include "Vehicle/StartBoost.h"
#include "Vehicle/VehicleImpactSim.h"
#include "Vehicle/VehicleInputState.h"
#include "Vehicle/VehicleStepInput.h"
#include "HoverMovementComponent.generated.h"

namespace Chaos
{
	class FSingleParticlePhysicsProxy;
}

class FTrackSplineTable;
class UPrimitiveComponent;
class UVehicleModifierComponent;
class UVehicleAbilityComponent;
class UVehiclePassiveComponent;
class UVehicleZoneComponent;
class UVehicleStatsComponent;
class UVehicleTuningData;

UCLASS(ClassGroup = (Vehicle), meta = (BlueprintSpawnableComponent))
class COSMICHOTSHOTSGAME_API UHoverMovementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHoverMovementComponent();

	/** The simulated rigid body this component drives (the vehicle root). */
	void SetUpdatedBody(UPrimitiveComponent* InBody);

	void SetTuning(const UVehicleTuningData* InTuning);

	/** Source of the stat multipliers applied on top of the base tuning. Optional. */
	void SetStats(const UVehicleStatsComponent* InStats);

	/**
	 * Brake trigger drift feel for this car (start kick, the stick slides the car, boost pulls it out of
	 * a drift, strong drift, the drift keeps its speed): the "Brake Trigger Drift" values of the tuning
	 * asset instead of the classic drift. Set by the player controller; computer drivers keep the classic drift.
	 */
	void SetTriggerDriftFeel(bool bEnabled) { bTriggerDriftFeel = bEnabled; }

	/** The drift values this car's physics uses right now (classic or brake trigger drift), before stat modifiers. */
	struct FDriftModel
	{
		float Grip = 2.f;
		float YawMultiplier = 1.f;
		float MinTurn = 0.f;
		/** Strong drift turn multiplier (1 = no strong drift). */
		float StrongYawScale = 1.f;
		/** Sideways push of the stick in a drift (cm/s^2 at full stick; 0 = none). */
		float StickSlide = 0.f;
	};
	FDriftModel GetDriftModel() const;

	/** The driver's character, for its race bonuses (tight overtake boost). Optional. */
	void SetCharacter(const class UCharacterDefinition* InCharacter) { Character = InCharacter; }

	/** The modifier stack to advance and the passive to run at the start of every physics step. Both optional. */
	void SetModifierComponents(UVehicleModifierComponent* InModifiers, UVehiclePassiveComponent* InPassive);

	/** The component that applies the track's zones to this car; it is stepped inside the physics step. */
	void SetZoneComponent(UVehicleZoneComponent* InZones) { Zones = InZones; }

	/** The component that runs the character's active ability; it is stepped inside the physics step. */
	void SetAbilityComponent(UVehicleAbilityComponent* InAbility) { Ability = InAbility; }

	/** Latest driver intent. Called on the game thread by the owning vehicle. */
	void SetInput(const FVehicleInputState& InInput);

	/**
	 * A driver that is asked for its input inside every physics step (the AI). While one is set, it
	 * replaces the input from SetInput. The source must clear itself before it goes away.
	 */
	void SetStepInputSource(IVehicleStepInputSource* InSource);

	/** Removes the step driver, if it is still the given one. */
	void ClearStepInputSource(const IVehicleStepInputSource* InSource);

	/**
	 * Moves the impacts the physics steps applied since the last call into OutImpacts.
	 * The impact component turns them into feedback (camera shake, rumble, VFX, audio).
	 */
	void TakePendingImpacts(TArray<FVehicleImpactInfo>& OutImpacts);

	/**
	 * Test helper (ch.Test.Bots): from now on this car ignores its driver and drives the test autopilot
	 * along a line LateralOffset cm beside the track centre, with full throttle scaled by ThrottleScale.
	 */
	void SetTestBot(float LateralOffset, float ThrottleScale);

	/**
	 * Use-item button presses counted so far, and the SimTime of the physics step that counted the latest.
	 * The item system uses a ready item when the count changes (see UItemSystemComponent).
	 */
	int32 GetUseItemPressCount() const { return UseItemPressCount; }
	float GetUseItemPressSimTime() const { return UseItemPressSimTime; }

	/**
	 * The boost meter after the PREVIOUS physics step, for code inside another component's physics step (items).
	 * The same answer whether this car has already run its part of the current step or not.
	 */
	float GetBoostChargeForStep(float SimTime) const { return NewestBoostChargeSimTime == SimTime ? OlderBoostCharge : NewestBoostCharge; }
	/** Whether a shield was running after the PREVIOUS physics step: the same pattern as GetBoostChargeForStep. */
	bool IsShieldedForStep(float SimTime) const { return NewestBoostChargeSimTime == SimTime ? bOlderShielded : bNewestShielded; }

	/** Size of one Energy Core segment, in the units of the boost meter. */
	float GetBoostSegmentSize() const;

	/** State of the last physics step (for debug display and, later, HUD/VFX). */
	const FHoverSimState& GetSimState() const { return SimState; }

	/** The input the last physics step really used (human, AI or scripted), for debug display. */
	const FVehicleInputState& GetLastStepInput() const { return LastStepInput; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void AsyncPhysicsTickComponent(float DeltaTime, float SimTime) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Data asset values with console overrides applied. */
	FHoverSimParams BuildSimParams() const;

	FVehicleImpactParams BuildImpactParams() const;

	/** Applies the hits the physics engine reported in the previous step. Called from the physics step. */
	void ApplyImpacts(Chaos::FRigidBodyHandle_Internal& Body, Chaos::FSingleParticlePhysicsProxy& Proxy);

	/** Advances the simulation clock and writes the periodic state line to the log. Called from the physics step. */
	void LogStep(float DeltaTime);

	/** Dev-only test helpers (test character, start boost, screenshot, auto quit). Called from the normal game tick. */
	void RunTestHelpers();
	void DrawDebug() const;

	/**
	 * Test helper (ch.Test.ScriptedInput 6): steers towards a point ahead on the track line at full
	 * throttle, so a headless test can drive whole laps. Called from the physics step.
	 * NOT the race AI: that gets its own controller in Phase 2.
	 */
	FVehicleInputState GetAutopilotInput(const Chaos::FRigidBodyHandle_Internal& Body, float LateralOffset, float ThrottleScale, float DeltaTime, float MaxSpeed);

	/** Autopilot: seconds spent (almost) standing still; long enough means stuck against something. */
	float AutopilotStuckTime = 0.f;
	/** Autopilot: seconds of reversing left to get free. */
	float AutopilotReverseTimeRemaining = 0.f;
	/** Test helper (scripted mode 8): simulation time the scripted drifts started; negative = not yet. */
	double DriftChainStartTime = -1.0;

	/** Test helper (ch.Test.Bots): this car is a test bot and drives the autopilot. */
	bool bTestBot = false;
	/** Test bot: its line beside the track centre line (cm, positive = right). */
	float TestBotLateralOffset = 0.f;
	/** Test bot: full throttle is scaled by this, so bots differ in pace. */
	float TestBotThrottleScale = 1.f;

	/** Test helper: the track line for the autopilot. Immutable, safe to read in the physics step. */
	TSharedPtr<const FTrackSplineTable> AutopilotTrack;
	/** Test helper: the autopilot's last distance along the track line, negative = not placed yet. */
	float AutopilotDistance = -1.f;
	/** The line of the track the autopilot's car is on (0 = the main one). */
	int32 AutopilotLine = 0;

	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> UpdatedBody;

	UPROPERTY(Transient)
	TObjectPtr<const UVehicleTuningData> Tuning;

	UPROPERTY(Transient)
	TObjectPtr<const UVehicleStatsComponent> Stats;

	UPROPERTY(Transient)
	TObjectPtr<UVehicleModifierComponent> Modifiers;

	UPROPERTY(Transient)
	TObjectPtr<UVehiclePassiveComponent> Passive;

	UPROPERTY(Transient)
	TObjectPtr<UVehicleZoneComponent> Zones;

	UPROPERTY(Transient)
	TObjectPtr<UVehicleAbilityComponent> Ability;

	/** Test helper (ch.Test.SpeedModifier): the test modifier has been added. */
	bool bTestModifierApplied = false;

	/** Impacts counted so far (walls and cars). Passives watch it to notice a hit. */
	int32 ImpactCounter = 0;

	FVehicleInputState Input;
	FVehicleInputState LastStepInput;

	/** Running totals for the DRIVE summary log line of a human's car (dev builds). */
	struct FDriveSummary
	{
		int32 Steps = 0;
		int32 DriftSteps = 0;
		int32 BoostSteps = 0;
		float Throttle = 0.f;
		float Brake = 0.f;
		float Steer = 0.f;
		float Speed = 0.f;
		float MaxSpeed = 0.f;
		float Time = 0.f;
	};
	FDriveSummary DriveSummary;

	/** Step driver (AI), not owned. Null = the input from SetInput is used. */
	IVehicleStepInputSource* StepInputSource = nullptr;
	bool bStepBoostWasHeld = false;
	bool bStepAbilityWasHeld = false;
	bool bStepUseItemWasHeld = false;

	/** The race tracker, for the start lock. Null in levels without a race. */
	TWeakObjectPtr<class URaceTrackerComponent> RaceTracker;
	bool bRaceTrackerSearched = false;

	/**
	 * Race rewards for this car from the previous physics step's race state (tight overtake boost,
	 * slipstream). Called from the physics step, so every frame rate gets the same rewards.
	 */
	void StepRaceRewards(float SimTime, float DeltaTime);

	/** Slipstream: builds while this car is in another car's wake and drives a top speed / acceleration bonus. */
	void StepSlipstream(const struct FRaceStepView& Race, float DeltaTime);

	/** Malware race: the carrier's speed bonus (URaceTuningData "Malware"), from the race view of the previous step. */
	void StepMalwareBonus(const struct FRaceStepView& Race);

	/**
	 * Slow ground beside the road: finds the surface under the car (from the race's view of the previous
	 * step) and sets the car's sinking and slowing. A running boost takes the slowing away.
	 */
	void StepSurface(const struct FRaceStepView& Race, float DeltaTime);
	/** The surface the car's surface levels belong to; points into RecoveryTrack. Owned by the physics step. */
	const struct FTrackSurfaceParams* CurrentSurface = nullptr;
	bool bOnSurface = false;
	float MalwareCarrierSpeedBonus = 0.f;
	float MalwareCarrierAccelerationBonus = 0.f;

	/** This car's driver id in the race tracker (found on the first race step). */
	int32 RaceRacerId = INDEX_NONE;

	/**
	 * A human driver's car is put back on the track: when the reset button was held long enough, or by itself
	 * when the car is off the track or upside down (the rule computer drivers have, FTrackRecovery; values in
	 * URaceTuningData "Player recovery"). Decided here, in the physics step, so it is the same at every frame
	 * rate. Not for a car a step driver (the AI) drives: that driver has its own recovery.
	 */
	void StepPlayerRecovery(Chaos::FRigidBodyHandle_Internal& Body, const FVehicleInputState& StepInput, float SimTime, float DeltaTime);

	/**
	 * Dev log: one PLAYER_CORNER line for every corner a human drives (how long, speeds, drift, the stick in
	 * the drift, wall gaps, touches), the same record computer drivers write as AI_CORNER, to compare them.
	 */
	void StepPlayerCornerLog(const FVehicleInputState& StepInput, float SimTime, float DeltaTime);

	FCornerLog PlayerCornerLog;
	float CornerLogLockout = 0.f;
	float CornerLogOverslide = 0.f;
	int32 CornerLogBoostCount = 0;

	/** Moves the car to a new place in this step. bGhost = put back on the track: it then passes through other cars for a moment. */
	void ApplyRespawn(Chaos::FRigidBodyHandle_Internal& Body, const FVehicleRespawn& Respawn, bool bGhost = true);

	/**
	 * Ghost after a put-back: for RespawnGhostTime the car passes through other cars (the contact subsystem
	 * switches those contacts off), and stays that way while it still overlaps one. Runs in the physics step.
	 */
	void StepGhost(UVehicleContactSubsystem& Contacts, const Chaos::FGeometryParticleHandle* Particle, float DeltaTime);

	float RespawnGhostTime = 2.f;

	FTrackRecovery PlayerRecovery;
	FTrackRecoveryParams PlayerRecoveryParams;
	/** The track line the car is put back on. Null in levels without a track. */
	TSharedPtr<const class FTrackSplineTable> RecoveryTrack;
	float PlayerResetHoldTime = 1.f;
	float PlayerResetCooldown = 3.f;
	/** Seconds the reset button has been held; a put-back needs a new press. */
	float ResetHeldSeconds = 0.f;
	bool bResetNeedsRelease = false;
	float ResetCooldownRemaining = 0.f;
	bool bTestStranded = false;

	UPROPERTY(Transient)
	TObjectPtr<const class UCharacterDefinition> Character;
	/** This physics step is before the start of the race: no input is used. */
	bool bRaceLocked = false;

	/** Start boost: throttle timing before GO, the kick on the first race step. */
	void StepStartBoost(Chaos::FRigidBodyHandle_Internal& Body, float SimTime);
	FStartBoostTiming StartBoost;

	/** Set when the human's use-item button goes down; cleared by the physics step that counts it. */
	bool bUseItemPressedLatch = false;
	/** This step's input came from a scripted test, so its use-item button is read like a step driver's. */
	bool bScriptedItemInput = false;
	/** Use-item presses so far and the SimTime of the physics step that counted the latest one. */
	int32 UseItemPressCount = 0;
	/** The boost meter after the two newest physics steps (see GetBoostChargeForStep). */
	float NewestBoostCharge = 0.f;
	float OlderBoostCharge = 0.f;
	bool bNewestShielded = false;
	bool bOlderShielded = false;
	float NewestBoostChargeSimTime = -1.f;
	float UseItemPressSimTime = 0.f;
	FHoverSimState SimState;

	/** See SetTriggerDriftFeel. */
	bool bTriggerDriftFeel = false;

	/** The tuning asset's acceleration curve as samples (baked in BuildSimParams when the asset changes). */
	mutable TStaticArray<float, FHoverSimParams::AccelerationSamples> BakedAccelerationBySpeed;
	mutable TWeakObjectPtr<const UVehicleTuningData> BakedAccelerationTuning;
	mutable bool bBakedAccelerationCurve = true;

	// Impacts (see VehicleContactSubsystem.h and VehicleImpactSim.h)
	FVehicleImpactState ImpactState;
	/** Impacts applied by physics steps, waiting for the impact component's game tick. */
	TArray<FVehicleImpactInfo> PendingImpacts;
	/** Reused every step so reading contacts does not allocate. */
	TArray<FVehicleRawContact> RawContacts;
	TArray<FVehicleContact> ResolvedContacts;
	/** This body's physics particle as registered with the contact subsystem. */
	const Chaos::FGeometryParticleHandle* RegisteredParticle = nullptr;
	TWeakObjectPtr<UVehicleContactSubsystem> ContactSubsystem;

	/**
	 * Set when the boost button goes down, cleared by the physics step that uses it.
	 * A frame can have zero physics steps (high frame rates), so a short press must be remembered.
	 */
	bool bBoostPressedLatch = false;

	/** Same for the active ability button: a press is remembered until a physics step uses it. */
	bool bAbilityPressedLatch = false;

	bool IsOwnerPlayerControlled() const;

	/** Test helper (ch.Test.PlayerCharacter): the test character has been applied. */
	bool bTestCharacterApplied = false;


	/** Test helper (ch.Test.ScreenshotTime): the one screenshot has been requested. */
	bool bTestScreenshotTaken = false;

	/** Scripted test input only: was the scripted boost button held on the previous step. */
	bool bScriptedBoostWasHeld = false;
	bool bScriptedAbilityWasHeld = false;

	/** Test helper (ch.Test.StartBoostCharge): the starting meter value has been applied. */
	bool bTestBoostChargeApplied = false;
	/** Test helper (ch.Test.StartGhostTime): the starting ghost time has been applied. */
	bool bTestGhostApplied = false;
	bool bTestShieldApplied = false;

	// Display only (game thread): the aim lines of a held item fired straight ahead, and its beam after use.
	bool bHeldAimItem = false;
	float ShownAimRange = 0.f;
	float ShownAimHalfWidth = 0.f;
	float AimFiredRemaining = 0.f;

	/** Simulation time since this component started ticking physics. */
	double ElapsedSimTime = 0.0;
	double NextLogTime = 0.0;
};
