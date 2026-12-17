#include "Vehicle/HoverMovementComponent.h"

#include "CosmicHotshotsGame.h"
#include "Chaos/Framework/PhysicsProxyBase.h"
#include "Chaos/ParticleHandle.h"
#include "Character/CharacterDefinition.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Item/ItemDefinition.h"
#include "Item/ItemSystemComponent.h"
#include "GameFramework/Pawn.h"
#include "Vehicle/RaceVehicle.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Race/RaceGameState.h"
#include "Race/RaceTrackerComponent.h"
#include "Race/RaceDebug.h"
#include "Race/RaceTuningData.h"
#include "Race/TrackSplineActor.h"
#include "Race/TrackSplineTable.h"
#include "UnrealClient.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "Passive/VehiclePassiveComponent.h"
#include "Vehicle/VehicleDebug.h"
#include "Vehicle/VehicleModifierComponent.h"
#include "Vehicle/VehicleStatsComponent.h"
#include "Vehicle/VehicleTuningData.h"
#include "Ability/VehicleAbilityComponent.h"
#include "Zone/VehicleZoneComponent.h"

namespace
{
	const FName HoverTraceTag(TEXT("HoverTrace"));

	constexpr float KmhToCmPerSecond = 100000.f / 3600.f;
	constexpr float CmPerSecondToKmh = 1.f / KmhToCmPerSecond;

	/** A ghost car blinks with this period (s): shown for the first half, hidden for the second. */
	constexpr double GhostBlinkPeriod = 0.2;

	/** Seconds the beam of an item fired straight ahead stays visible. Display only. */
	constexpr float AimFiredShowTime = 0.25f;

	/** Test helper ch.Test.StrandPlayerAt: how far past the track edge (cm) the player's car is thrown. */
	constexpr float PlayerStrandSideDistance = 3000.f;

	// Debug display only.
	constexpr float DebugPointSize = 8.f;

	// How long the placeholder "ability used" message stays on screen.
	constexpr float AbilityMessageSeconds = 2.f;

#if !UE_BUILD_SHIPPING
	// Test helper (ch.Test.SpeedModifier): when the test modifier starts, how long it holds and fades.
	const FName TestModifierSource(TEXT("Test.SpeedModifier"));
	constexpr double TestModifierStartTime = 2.0;
	constexpr float TestModifierDuration = 2.f;
	constexpr float TestModifierFade = 1.f;

	// Test helper: scripted mode 6 drives around the track line (GetAutopilotInput).
	constexpr int32 AutopilotMode = 6;
	constexpr double AutopilotSettleEnd = 1.0;
	/** Cm ahead of the car's track position the autopilot aims at, plus speed x time. */
	constexpr float AutopilotLookAheadBase = 1500.f;
	constexpr float AutopilotLookAheadTime = 0.6f;
	/** Angle to the aim point (degrees) that gives full steering lock. */
	constexpr float AutopilotFullSteerAngle = 20.f;
	/** Above this angle to the aim point the autopilot eases off the throttle. */
	constexpr float AutopilotSlowAngle = 25.f;
	constexpr float AutopilotSlowThrottle = 0.4f;
	constexpr float AutopilotProjectionWindow = 3000.f;
	constexpr float AutopilotReacquireDistance = 2500.f;
	/** Below this speed (cm/s) for longer than the delay (s), the autopilot reverses for the duration (s). */
	constexpr float AutopilotStuckSpeed = 300.f;
	constexpr float AutopilotStuckDelay = 1.f;
	constexpr float AutopilotReverseDuration = 1.2f;

	// Test helper: scripted mode 8 (drift chain). Distances along the track line in cm, times in seconds.
	/** Seconds between DRIVE summary lines of a human's car. */
	constexpr float DriveSummaryInterval = 10.f;

	constexpr int32 DriftChainMode = 8;

	// Test helper: scripted mode 9 (autopilot that presses the use-item button every so many seconds).
	constexpr int32 ItemUseMode = 9;
	constexpr double ItemUseInterval = 8.0;
	constexpr double ItemUsePressLength = 0.1;
	/** Speed cap (cm/s) until the drifts are done, and seconds it stays on after them. */
	constexpr float DriftChainMaxSpeed = 2300.f;
	/** Line beside the track centre (cm, negative = left = outside of the sweeper) while drifting: a drift tightens the turn, so it needs room on the inside. */
	constexpr float DriftChainLateralOffset = -1000.f;
	constexpr double DriftChainSlowAfter = 2.0;
	constexpr float DriftChainStartDistance = 33000.f;
	constexpr float DriftChainStartWindow = 5000.f;
	constexpr double DriftChainHold = 1.4;
	constexpr double DriftChainPause = 1.0;

	/**
	 * Fixed input sequence for the headless frame-rate test (ch.Test.ScriptedInput 1).
	 * Driven by simulation time, so every frame rate gets exactly the same input.
	 */
	FVehicleInputState GetScriptedDriftBoostInput(double SimTime);

	/** ch.Test.AutopilotLateral: the autopilot keeps its line this far (cm) from the wall. */
	constexpr float AutopilotWallRoom = 250.f;

	FVehicleInputState GetScriptedTestInput(int32 Mode, double SimTime)
	{
		constexpr int32 DriftBoostMode = 2;
		constexpr int32 WallHitMode = 3;
		constexpr int32 ClosePassMode = 4;
		constexpr int32 OvertakeMode = 5;
		constexpr int32 SideContactMode = 7;
		if (Mode == SideContactMode)
		{
			// Mode 7: pull away and lean left into a dummy car standing right beside (side contact).
			constexpr double SideSettleEnd = 1.0;
			constexpr double SideSteerEnd = 1.8;
			constexpr double SideThrottleEnd = 5.0;
			constexpr float SideSteer = -0.25f;

			FVehicleInputState SideScripted;
			if (SimTime >= SideSettleEnd && SimTime < SideThrottleEnd)
			{
				SideScripted.Throttle = 1.f;
				SideScripted.Steer = SimTime < SideSteerEnd ? SideSteer : 0.f;
			}
			return SideScripted;
		}
		if (Mode == OvertakeMode)
		{
			// Mode 5: settle, then full throttle straight ahead (past a dummy car placed ahead and to the side).
			constexpr double OvertakeSettleEnd = 1.0;
			constexpr double OvertakeThrottleEnd = 7.0;

			FVehicleInputState OvertakeScripted;
			OvertakeScripted.Throttle = (SimTime >= OvertakeSettleEnd && SimTime < OvertakeThrottleEnd) ? 1.f : 0.f;
			return OvertakeScripted;
		}
		if (Mode == DriftBoostMode)
		{
			return GetScriptedDriftBoostInput(SimTime);
		}
		constexpr int32 DriftBoostExitMode = 10;
		if (Mode == DriftBoostExitMode)
		{
			// Mode 10: accelerate, drift left with the stick into the drift, then boost while still
			// drifting (the brake trigger drift feel pulls the car out of the drift; see SetTriggerDriftFeel).
			constexpr double ExitSettleEnd = 1.0;
			constexpr double ExitDriftStart = 4.0;
			constexpr double ExitBoostStart = 4.4;
			constexpr double ExitDriftEnd = 5.2;
			constexpr double ExitThrottleEnd = 6.5;
			constexpr float ExitDriftSteer = -1.f;

			FVehicleInputState ExitScripted;
			ExitScripted.Throttle = (SimTime >= ExitSettleEnd && SimTime < ExitThrottleEnd) ? 1.f : 0.f;
			ExitScripted.bDriftLeft = SimTime >= ExitDriftStart && SimTime < ExitDriftEnd;
			ExitScripted.Steer = ExitScripted.bDriftLeft ? ExitDriftSteer : 0.f;
			ExitScripted.bBoost = SimTime >= ExitBoostStart && SimTime < ExitThrottleEnd;
			return ExitScripted;
		}
		constexpr int32 DriftStrongMode = 12;
		if (Mode == DriftStrongMode)
		{
			// Mode 12: drift left with the stick fully into the drift, let go (the car drives normally again),
			// then the strong drift that a quick new press of L2 brings back. Compare with "ch.Input.TriggerDrift.StrongYaw 1".
			constexpr double StrongSettleEnd = 1.0;
			constexpr double StrongFirstStart = 4.0;
			constexpr double StrongFirstEnd = 4.4;
			constexpr double StrongSecondStart = 4.6;
			constexpr double StrongSecondEnd = 5.0;
			constexpr double StrongThrottleEnd = 6.0;
			constexpr float StrongDriftSteer = -1.f;

			FVehicleInputState StrongScripted;
			StrongScripted.Throttle = (SimTime >= StrongSettleEnd && SimTime < StrongThrottleEnd) ? 1.f : 0.f;
			const bool bFirstDrift = SimTime >= StrongFirstStart && SimTime < StrongFirstEnd;
			StrongScripted.bDriftStrong = SimTime >= StrongSecondStart && SimTime < StrongSecondEnd;
			StrongScripted.bDriftLeft = bFirstDrift || StrongScripted.bDriftStrong;
			StrongScripted.Steer = StrongScripted.bDriftLeft ? StrongDriftSteer : 0.f;
			return StrongScripted;
		}
		constexpr int32 DriftSlideMode = 11;
		if (Mode == DriftSlideMode)
		{
			// Mode 11: drift left (the stick picks the side and slides the car left), stick centred, then the
			// stick to the right while still drifting: the brake trigger drift feel slides the car to the right.
			constexpr double SlideSettleEnd = 1.0;
			constexpr double SlideDriftStart = 4.0;
			constexpr double SlideCentreStart = 4.15;
			constexpr double SlidePushStart = 4.3;
			constexpr double SlideDriftEnd = 4.9;
			constexpr double SlideThrottleEnd = 6.0;
			constexpr float SlidePickSteer = -0.6f;
			constexpr float SlidePushSteer = 1.f;

			FVehicleInputState SlideScripted;
			SlideScripted.Throttle = (SimTime >= SlideSettleEnd && SimTime < SlideThrottleEnd) ? 1.f : 0.f;
			SlideScripted.bDriftLeft = SimTime >= SlideDriftStart && SimTime < SlideDriftEnd;
			if (SimTime >= SlideDriftStart && SimTime < SlideCentreStart)
			{
				SlideScripted.Steer = SlidePickSteer;
			}
			else if (SimTime >= SlidePushStart && SimTime < SlideDriftEnd)
			{
				SlideScripted.Steer = SlidePushSteer;
			}
			return SlideScripted;
		}
		if (Mode == WallHitMode)
		{
			// Mode 3: accelerate, steer right briefly, then hold the wheel straight into the right-hand wall.
			constexpr double WallSettleEnd = 1.0;
			constexpr double WallTurnStart = 3.0;
			constexpr double WallTurnEnd = 3.5;
			constexpr double WallThrottleEnd = 5.5;
			constexpr float WallTurnSteer = 0.5f;

			FVehicleInputState WallScripted;
			if (SimTime >= WallSettleEnd && SimTime < WallThrottleEnd)
			{
				WallScripted.Throttle = 1.f;
				WallScripted.Steer = (SimTime >= WallTurnStart && SimTime < WallTurnEnd) ? WallTurnSteer : 0.f;
			}
			return WallScripted;
		}
		constexpr int32 WallLeanMode = 13;
		constexpr int32 WallHeadOnMode = 14;
		if (Mode == WallLeanMode)
		{
			// Mode 13: accelerate, turn right into the right-hand wall and keep the stick pushed into the wall
			// (a driver trying to stick to the wall and slide along it).
			constexpr double LeanSettleEnd = 1.0;
			constexpr double LeanTurnStart = 3.0;
			constexpr double LeanThrottleEnd = 9.0;
			constexpr float LeanSteer = 0.3f;

			FVehicleInputState LeanScripted;
			if (SimTime >= LeanSettleEnd && SimTime < LeanThrottleEnd)
			{
				LeanScripted.Throttle = 1.f;
				LeanScripted.Steer = SimTime >= LeanTurnStart ? LeanSteer : 0.f;
			}
			return LeanScripted;
		}
		if (Mode == WallHeadOnMode)
		{
			// Mode 14: accelerate, turn hard right until the car points at the right-hand wall, then straight
			// into it with the throttle held (a head-on wall hit, and the seconds after it).
			constexpr double HeadOnSettleEnd = 1.0;
			constexpr double HeadOnTurnStart = 1.4;
			constexpr double HeadOnTurnEnd = 2.6;
			constexpr double HeadOnThrottleEnd = 6.0;

			FVehicleInputState HeadOnScripted;
			if (SimTime >= HeadOnSettleEnd && SimTime < HeadOnThrottleEnd)
			{
				HeadOnScripted.Throttle = 1.f;
				HeadOnScripted.Steer = (SimTime >= HeadOnTurnStart && SimTime < HeadOnTurnEnd) ? 1.f : 0.f;
			}
			return HeadOnScripted;
		}
		if (Mode == ClosePassMode)
		{
			// Mode 4: accelerate, turn a little to the right, then hold the wheel straight so the car
			// closes in on the right-hand wall slowly (close-pass charging rises) until it touches it.
			constexpr double PassSettleEnd = 1.0;
			constexpr double PassTurnStart = 3.0;
			constexpr double PassTurnEnd = 3.3;
			constexpr double PassThrottleEnd = 8.0;
			constexpr float PassTurnSteer = 0.15f;

			FVehicleInputState PassScripted;
			if (SimTime >= PassSettleEnd && SimTime < PassThrottleEnd)
			{
				PassScripted.Throttle = 1.f;
				PassScripted.Steer = (SimTime >= PassTurnStart && SimTime < PassTurnEnd) ? PassTurnSteer : 0.f;
			}
			return PassScripted;
		}

		constexpr double SettleEnd = 1.0;
		constexpr double StraightEnd = 4.0;
		constexpr double TurnRightEnd = 4.5;
		constexpr double TurnLeftEnd = 5.0;
		constexpr double ThrottleEnd = 5.5;
		constexpr float TurnSteer = 0.5f;

		// Settle, accelerate straight, steer right then back left (stays clear of the walls), then coast.
		FVehicleInputState Scripted;
		if (SimTime >= SettleEnd && SimTime < ThrottleEnd)
		{
			Scripted.Throttle = 1.f;
			if (SimTime >= StraightEnd && SimTime < TurnRightEnd)
			{
				Scripted.Steer = TurnSteer;
			}
			else if (SimTime >= TurnRightEnd && SimTime < TurnLeftEnd)
			{
				Scripted.Steer = -TurnSteer;
			}
		}
		return Scripted;
	}

	/**
	 * Mode 2 (ch.Test.ScriptedInput 2): accelerate, drift left on a wide line, straighten up,
	 * boost, then release the throttle while the boost is still running.
	 */
	FVehicleInputState GetScriptedDriftBoostInput(double SimTime)
	{
		constexpr double SettleEnd = 1.0;
		constexpr double DriftStart = 4.0;
		constexpr double DriftWidenStart = 4.1;
		constexpr double DriftEnd = 4.6;
		constexpr double StraightenEnd = 5.1;
		constexpr double BoostPressStart = 5.3;
		constexpr double BoostPressEnd = 6.5;
		constexpr double AbilityPressStart = 3.0;
		constexpr double AbilityPressEnd = 3.1;
		constexpr double ThrottleEnd = 6.0;
		constexpr double OtherButtonStart = 4.3;
		// The stick points AGAINST the drift from the start: the button alone must pick the direction.
		constexpr float DriftStartSteer = 0.3f;
		constexpr float DriftWidenSteer = 1.f;
		constexpr float StraightenSteer = 0.6f;

		FVehicleInputState Scripted;
		Scripted.Throttle = (SimTime >= SettleEnd && SimTime < ThrottleEnd) ? 1.f : 0.f;
		Scripted.bDriftLeft = SimTime >= DriftStart && SimTime < DriftEnd;
		// Pressing the other drift button during a drift must not change or end it.
		Scripted.bDriftRight = SimTime >= OtherButtonStart && SimTime < DriftEnd;
		// Boost is held: it runs until the button is released or the meter is empty.
		Scripted.bBoost = SimTime >= BoostPressStart && SimTime < BoostPressEnd;
		// One press of the ability button spends one whole segment (if a full one is available).
		Scripted.bUseAbility = SimTime >= AbilityPressStart && SimTime < AbilityPressEnd;

		if (SimTime >= DriftStart && SimTime < DriftWidenStart)
		{
			Scripted.Steer = DriftStartSteer;
		}
		else if (SimTime >= DriftWidenStart && SimTime < DriftEnd)
		{
			Scripted.Steer = DriftWidenSteer;
		}
		else if (SimTime >= DriftEnd && SimTime < StraightenEnd)
		{
			Scripted.Steer = StraightenSteer;
		}
		return Scripted;
	}
#endif
}

UHoverMovementComponent::UHoverMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	// The engine asserts that every component registered for the async physics tick is active.
	bAutoActivate = true;
}

void UHoverMovementComponent::BeginPlay()
{
	Super::BeginPlay();

#if !UE_BUILD_SHIPPING
	// Test helper: the autopilot (scripted mode 6) reads the track line inside the physics step.
	AutopilotTrack = ATrackSplineActor::FindTable(GetWorld());
#endif

	// Player recovery: the track line and the race's values, fetched here on the game thread.
	RecoveryTrack = ATrackSplineActor::FindTable(GetWorld());
	const URaceTuningData* RaceTuning = GetDefault<UCosmicHotshotsSettings>()->RaceTuning.LoadSynchronous();
	if (!RaceTuning)
	{
		RaceTuning = GetDefault<URaceTuningData>();
	}
	PlayerResetHoldTime = RaceTuning->PlayerResetHoldTime;
	PlayerResetCooldown = RaceTuning->PlayerResetCooldown;
	// A human standing still is not stuck (it may be waiting on purpose): only the button puts it back then.
	PlayerRecoveryParams.NoProgressTime = TNumericLimits<float>::Max();
	PlayerRecoveryParams.OffTrackTime = RaceTuning->PlayerOffTrackTime > 0.f ? RaceTuning->PlayerOffTrackTime : TNumericLimits<float>::Max();
	PlayerRecoveryParams.BackDistance = RaceTuning->PlayerRecoveryBackDistance;
	PlayerRecoveryParams.Speed = RaceTuning->PlayerRecoverySpeedKmh * KmhToCmPerSecond;
	PlayerRecoveryParams.QuickFallDepth = RaceTuning->FallDepth;
	PlayerRecoveryParams.QuickFallTime = RaceTuning->FallTime;
	PlayerRecoveryParams.FallEdgeInset = RaceTuning->FallEdgeInset;
	PlayerRecoveryParams.FallGapReach = RaceTuning->FallGapReach;
	RespawnGhostTime = RaceTuning->RespawnGhostTime;
	MalwareCarrierSpeedBonus = RaceTuning->MalwareCarrierSpeedBonus;
	MalwareCarrierAccelerationBonus = RaceTuning->MalwareCarrierAccelerationBonus;

	// Enabled here, not in the constructor, so the physics step never sees a component that is not active yet.
	SetAsyncPhysicsTickEnabled(true);
}

void UHoverMovementComponent::SetUpdatedBody(UPrimitiveComponent* InBody)
{
	UpdatedBody = InBody;
}

void UHoverMovementComponent::SetTuning(const UVehicleTuningData* InTuning)
{
	Tuning = InTuning;
}

void UHoverMovementComponent::SetStats(const UVehicleStatsComponent* InStats)
{
	Stats = InStats;
}

void UHoverMovementComponent::SetModifierComponents(UVehicleModifierComponent* InModifiers, UVehiclePassiveComponent* InPassive)
{
	Modifiers = InModifiers;
	Passive = InPassive;
}

void UHoverMovementComponent::SetStepInputSource(IVehicleStepInputSource* InSource)
{
	StepInputSource = InSource;
	bStepBoostWasHeld = false;
	bStepAbilityWasHeld = false;
}

void UHoverMovementComponent::ClearStepInputSource(const IVehicleStepInputSource* InSource)
{
	if (StepInputSource == InSource)
	{
		StepInputSource = nullptr;
	}
}

void UHoverMovementComponent::SetInput(const FVehicleInputState& InInput)
{
	if (InInput.bBoost && !Input.bBoost)
	{
		bBoostPressedLatch = true;
	}
	if (InInput.bUseAbility && !Input.bUseAbility)
	{
		bAbilityPressedLatch = true;
	}
	if (InInput.bUseItem && !Input.bUseItem)
	{
		bUseItemPressedLatch = true;
	}
	Input = InInput;
}

void UHoverMovementComponent::TakePendingImpacts(TArray<FVehicleImpactInfo>& OutImpacts)
{
	OutImpacts = MoveTemp(PendingImpacts);
	PendingImpacts.Reset();
}

void UHoverMovementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UVehicleContactSubsystem* Contacts = ContactSubsystem.Get(); Contacts && RegisteredParticle)
	{
		Contacts->UnregisterVehicle(RegisteredParticle);
	}
	RegisteredParticle = nullptr;

	Super::EndPlay(EndPlayReason);
}

void UHoverMovementComponent::StepStartBoost(Chaos::FRigidBodyHandle_Internal& Body, float SimTime)
{
	URaceTrackerComponent* Tracker = RaceTracker.Get();
	if (!Tracker || !Tuning)
	{
		return;
	}
	StartBoost.Window = CosmicHotshots::VehicleCVars::Resolve(CosmicHotshots::VehicleCVars::StartBoostWindow, Tuning->StartBoostWindow);
	StartBoost.ThrottleThreshold = Tuning->StartBoostThrottleThreshold;

	if (bRaceLocked)
	{
		// The car may not move yet, but the driver's throttle is read: a human's raw input, a step driver's
		// (the AI) start decision, or a scripted test's press at a set time before GO.
		const float TimeToStart = Tracker->GetTimeToStartAt(SimTime);
		float Throttle = Input.Throttle;
		const TOptional<bool> DriverThrottle = StepInputSource ? StepInputSource->GetStartThrottle(TimeToStart, StartBoost.Window) : TOptional<bool>();
		if (DriverThrottle.IsSet())
		{
			Throttle = DriverThrottle.GetValue() ? 1.f : 0.f;
		}
#if !UE_BUILD_SHIPPING
		else if (CosmicHotshots::VehicleCVars::ScriptedInput.GetValueOnAnyThread() != 0)
		{
			const float PressBefore = CosmicHotshots::VehicleCVars::StartThrottleBefore.GetValueOnAnyThread();
			Throttle = (bTestBot || !IsOwnerPlayerControlled() || PressBefore < 0.f || TimeToStart < 0.f || TimeToStart > PressBefore) ? 0.f : 1.f;
		}
#endif
		StartBoost.StepLocked(Throttle, TimeToStart);
		return;
	}

	const EStartBoostResult Result = StartBoost.TakeStart();
	if (Result == EStartBoostResult::None)
	{
		return;
	}
	const float Impulse = Result == EStartBoostResult::Perfect ? CosmicHotshots::VehicleCVars::Resolve(CosmicHotshots::VehicleCVars::StartBoostImpulse, Tuning->StartBoostImpulse) : 0.f;
	if (Impulse > 0.f && StartBoost.Window > 0.f)
	{
		const FVector Forward = FQuat(Body.R()).GetForwardVector();
		Body.SetV(Body.V() + Forward * Impulse);
		++SimState.DriftBoost.StartBoostCount;
	}
	static const TCHAR* ResultNames[] = { TEXT("none"), TEXT("perfect"), TEXT("early"), TEXT("late") };
	UE_LOG(LogCosmicVehicle, Log, TEXT("START_BOOST %s result=%s pressBefore=%.3f kick=%.0f"),
		*GetNameSafe(GetOwner()), ResultNames[static_cast<int32>(Result)], StartBoost.GetPressLead(), Impulse);
}

void UHoverMovementComponent::StepGhost(UVehicleContactSubsystem& Contacts, const Chaos::FGeometryParticleHandle* Particle, float DeltaTime)
{
	const bool bWasGhost = SimState.bGhost;
	SimState.GhostTimeRemaining = FMath::Max(SimState.GhostTimeRemaining - DeltaTime, 0.f);
	// Still inside another car when the time is up: stay a ghost until clear, or the solver would throw the two apart.
	const bool bTouching = Contacts.TakeGhostTouching(Particle);
	SimState.bGhost = SimState.GhostTimeRemaining > 0.f || (bWasGhost && bTouching);
	if (SimState.bGhost != bWasGhost)
	{
		Contacts.SetVehicleGhost(Particle, SimState.bGhost);
		UE_LOG(LogCosmicRace, Log, TEXT("GHOST %s %s t=%.3f"), *GetNameSafe(GetOwner()), SimState.bGhost ? TEXT("on") : TEXT("off"), ElapsedSimTime);
	}
}

void UHoverMovementComponent::ApplyRespawn(Chaos::FRigidBodyHandle_Internal& Body, const FVehicleRespawn& Respawn, bool bGhost)
{
	if (bGhost)
	{
		SimState.GhostTimeRemaining = RespawnGhostTime;
	}
	Body.SetX(Respawn.Location);
	Body.SetR(Respawn.Rotation);
	Body.SetV(Respawn.Velocity);
	Body.SetW(FVector::ZeroVector);
	SimState.DriftBoost.bDrifting = false;
	SimState.DriftBoost.DriftDirection = 0.f;
}

void UHoverMovementComponent::StepPlayerRecovery(Chaos::FRigidBodyHandle_Internal& Body, const FVehicleInputState& StepInput, float SimTime, float DeltaTime)
{
	SimState.ResetHoldProgress = 0.f;
	URaceTrackerComponent* Tracker = RaceTracker.Get();
	if (!Tracker || !RecoveryTrack.IsValid())
	{
		return;
	}
	if (RaceRacerId == INDEX_NONE)
	{
		RaceRacerId = Tracker->FindRacerId(Cast<ARaceVehicle>(GetOwner()));
	}
	// Where the cars were after the previous step (the same for every car, whichever steps first).
	const FRaceStepView& Race = Tracker->GetViewForStep(SimTime);
	if (!Race.Racers.IsValidIndex(RaceRacerId))
	{
		return;
	}
	const FRaceStepRacer& Self = Race.Racers[RaceRacerId];
	if (!Self.bHuman || !Self.bInRace || !Self.bStarted || Self.bFinished)
	{
		return;
	}

	bool bResetHeld = StepInput.bReset;
#if !UE_BUILD_SHIPPING
	const float HoldResetAt = CosmicHotshots::VehicleCVars::HoldResetAt.GetValueOnAnyThread();
	bResetHeld = bResetHeld || (HoldResetAt > 0.f && ElapsedSimTime >= HoldResetAt
		&& ElapsedSimTime < HoldResetAt + CosmicHotshots::VehicleCVars::HoldResetFor.GetValueOnAnyThread());
	const float StrandAt = CosmicHotshots::VehicleCVars::StrandPlayerAt.GetValueOnAnyThread();
	if (StrandAt > 0.f && !bTestStranded && ElapsedSimTime >= StrandAt)
	{
		// Test helper: thrown far past the track edge, standing.
		bTestStranded = true;
		const FTrackFrame Frame = RecoveryTrack->GetFrameAtDistance(Self.TrackDistance);
		FVehicleRespawn Strand;
		Strand.Location = FVector(Body.X()) + Frame.Right * (RecoveryTrack->GetHalfWidthAt(Self.TrackDistance) + PlayerStrandSideDistance);
		Strand.Rotation = FQuat(Body.R());
		ApplyRespawn(Body, Strand, false);
		UE_LOG(LogCosmicRace, Log, TEXT("PLAYER_STRAND %s t=%.3f dist=%.0f"), *GetNameSafe(GetOwner()), ElapsedSimTime, Self.TrackDistance);
		return;
	}
#endif

	// The button: held for the hold time, once per press, and not right after a put-back.
	ResetCooldownRemaining = FMath::Max(ResetCooldownRemaining - DeltaTime, 0.f);
	if (!bResetHeld)
	{
		ResetHeldSeconds = 0.f;
		bResetNeedsRelease = false;
	}
	else if (!bResetNeedsRelease && ResetCooldownRemaining <= 0.f)
	{
		ResetHeldSeconds += DeltaTime;
	}
	const bool bRequested = bResetHeld && !bResetNeedsRelease && ResetCooldownRemaining <= 0.f && ResetHeldSeconds >= PlayerResetHoldTime;
	SimState.ResetHoldProgress = PlayerResetHoldTime > 0.f ? FMath::Clamp(ResetHeldSeconds / PlayerResetHoldTime, 0.f, 1.f) : 0.f;

	const FTrackSplineTable& Track = *RecoveryTrack;
	const TOptional<FVehicleRespawn> Respawn = PlayerRecovery.Step(Track, PlayerRecoveryParams, FVector(Body.X()), FQuat(Body.R()),
		Self.TrackDistance, Self.LateralOffset, Track.GetHalfWidthAt(Self.TrackDistance, Self.Line),
		[this, &Race, &Track](float SpotDistance, float Lateral)
		{
			for (int32 Id = 0; Id < Race.Racers.Num(); ++Id)
			{
				const FRaceStepRacer& Other = Race.Racers[Id];
				if (Id != RaceRacerId && Other.bInRace
					&& FMath::Abs(Track.WrappedDelta(SpotDistance, Other.TrackDistance)) < PlayerRecoveryParams.ClearAlong
					&& FMath::Abs(Other.LateralOffset - Lateral) < PlayerRecoveryParams.ClearSide)
				{
					return true;
				}
			}
			return false;
		},
		DeltaTime, bRequested, Self.Line);
	if (!Respawn.IsSet())
	{
		return;
	}

	ApplyRespawn(Body, *Respawn);
	ResetHeldSeconds = 0.f;
	// A fall is not the button's put-back: it does not start the button's cooldown.
	const bool bFall = PlayerRecovery.LastReason == FTrackRecovery::EReason::FallSide || PlayerRecovery.LastReason == FTrackRecovery::EReason::FallChasm;
	bResetNeedsRelease = bResetNeedsRelease || !bFall;
	ResetCooldownRemaining = bFall ? ResetCooldownRemaining : PlayerResetCooldown;
	SimState.ResetHoldProgress = 0.f;
	++SimState.PlayerRespawnCount;
	UE_LOG(LogCosmicRace, Log, TEXT("PLAYER_RESPAWN %s t=%.3f reason=%s from=%.0f to=%.0f lateral=%.0f"),
		*GetNameSafe(GetOwner()), ElapsedSimTime, FTrackRecovery::GetReasonName(PlayerRecovery.LastReason), Self.TrackDistance,
		PlayerRecovery.LastRespawnDistance, Track.Project(Respawn->Location).LateralOffset);
}

void UHoverMovementComponent::StepPlayerCornerLog(const FVehicleInputState& StepInput, float SimTime, float DeltaTime)
{
#if !UE_BUILD_SHIPPING
	URaceTrackerComponent* Tracker = RaceTracker.Get();
	if (!Tracker || !RecoveryTrack.IsValid())
	{
		return;
	}
	// Where the car was after its previous step, like everything else the log reads (SimState is of that step too).
	const FRaceStepView& Race = Tracker->GetViewForStep(SimTime);
	if (!Race.Racers.IsValidIndex(RaceRacerId))
	{
		return;
	}
	const FRaceStepRacer& Self = Race.Racers[RaceRacerId];
	if (!Self.bHuman || !Self.bInRace || !Self.bStarted || Self.bFinished)
	{
		return;
	}
	const FDriftBoostState& DriftBoost = SimState.DriftBoost;
	FCornerLogStep Step;
	Step.RaceTime = Race.RaceTime;
	Step.Lap = Self.LapsCompleted + 1;
	Step.TrackDistance = Self.TrackDistance;
	Step.Curvature = RecoveryTrack->GetCurvatureAtDistance(Self.TrackDistance, Self.Line);
	Step.Speed = SimState.Velocity.Size();
	Step.DeltaTime = DeltaTime;
	Step.bDrifting = DriftBoost.bDrifting;
	Step.bStrongDrift = DriftBoost.bDriftStrong;
	Step.bBoosting = DriftBoost.bBoosting;
	Step.bBraking = StepInput.Brake > 0.f;
	Step.Steer = StepInput.Steer;
	Step.DriftDirection = DriftBoost.DriftDirection;
	Step.WallGapLeft = SimState.WallProbes[0].Clearance;
	Step.WallGapRight = SimState.WallProbes[1].Clearance;
	// The lockout and the overslide time only count down: a jump up is a new touch / a new overslide.
	Step.bTouch = DriftBoost.ClosePassLockoutRemaining > CornerLogLockout;
	Step.bOverslide = DriftBoost.OverslideTimeRemaining > CornerLogOverslide;
	Step.bBoostStarted = DriftBoost.BoostCount != CornerLogBoostCount;
	CornerLogLockout = DriftBoost.ClosePassLockoutRemaining;
	CornerLogOverslide = DriftBoost.OverslideTimeRemaining;
	CornerLogBoostCount = DriftBoost.BoostCount;

	const TOptional<FCornerRecord> Corner = PlayerCornerLog.Step(Step);
	if (!Corner.IsSet())
	{
		return;
	}
	const float SteerInto = Corner->DriftSeconds > 0.f ? Corner->SteerIntoSum / Corner->DriftSeconds : 0.f;
	UE_LOG(LogCosmicRace, Log, TEXT("PLAYER_CORNER %s t=%.3f lap=%d dist=%.0f side=%s time=%.2fs radius=%.0f entryKmh=%.1f minKmh=%.1f exitKmh=%.1f drift=%.2fs strong=%.2fs boost=%.2fs brake=%.2fs drifts=%d boostsFromDrift=%d steerInto=%.2fs steerAgainst=%.2fs steerAvg=%.2f wallGap=%.0f wallGapDrifting=%.0f wallGapAtDriftEnd=%.0f touches=%d overslides=%d"),
		*GetNameSafe(GetOwner()), Corner->StartTime, Corner->Lap, Corner->StartDistance, Corner->Side > 0.f ? TEXT("R") : TEXT("L"), Corner->Seconds,
		1.f / FMath::Max(Corner->MaxCurvature, UE_SMALL_NUMBER), Corner->EntrySpeed * CmPerSecondToKmh, Corner->MinSpeed * CmPerSecondToKmh,
		Corner->ExitSpeed * CmPerSecondToKmh, Corner->DriftSeconds, Corner->StrongDriftSeconds, Corner->BoostSeconds, Corner->BrakeSeconds,
		Corner->Drifts, Corner->BoostsFromDrift, Corner->SteerIntoSeconds, Corner->SteerAgainstSeconds, SteerInto,
		Corner->MinWallGap, Corner->MinWallGapDrifting, Corner->WallGapAtDriftEnd, Corner->Touches, Corner->Overslides);
#endif
}

void UHoverMovementComponent::StepRaceRewards(float SimTime, float DeltaTime)
{
	URaceTrackerComponent* Tracker = RaceTracker.Get();
	if (!Tracker || !Tuning)
	{
		return;
	}
	if (RaceRacerId == INDEX_NONE)
	{
		RaceRacerId = Tracker->FindRacerId(Cast<ARaceVehicle>(GetOwner()));
		if (RaceRacerId == INDEX_NONE)
		{
			return;
		}
	}

	// Tight overtake: this car passed another one side by side. Every overtake event is seen exactly once
	// (GetViewForStep), and the race already applies its per-pair cooldown and confirm time.
	const FRaceStepView& Race = Tracker->GetViewForStep(SimTime);
	for (const FRaceEvent& Event : Race.Events)
	{
		// A ghost (just put back on the track) drives through cars: that is no tight overtake.
		if (SimState.bGhost || Event.Type != ERaceEventType::Overtake || Event.Racer != RaceRacerId
			|| Event.Closeness.LateralDistance > Tuning->TightOvertakeMaxLateral)
		{
			continue;
		}

		const float Multiplier = Character ? Character->TightOvertakeBoostMultiplier : 1.f;
		const float Gain = Tuning->TightOvertakeBoost * Multiplier;
		FDriftBoostState& DriftBoost = SimState.DriftBoost;
		const float Before = DriftBoost.BoostCharge;
		DriftBoost.BoostCharge = FMath::Min(DriftBoost.BoostCharge + Gain, FDriftBoostState::MaxBoostCharge);
		++DriftBoost.TightOvertakeCount;

#if !UE_BUILD_SHIPPING
		UE_LOG(LogCosmicVehicle, Log, TEXT("TIGHT_OVERTAKE %s passed %s t=%.4f lateral=%.1f boost %.3f -> %.3f (x%.2f)"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Tracker->GetRacerVehicle(Event.Other)), Race.RaceTime,
			Event.Closeness.LateralDistance, Before, DriftBoost.BoostCharge, Multiplier);
#endif
	}

	StepSlipstream(Race, DeltaTime);
	StepMalwareBonus(Race);
	StepSurface(Race, DeltaTime);
}

void UHoverMovementComponent::StepSurface(const FRaceStepView& Race, float DeltaTime)
{
	using namespace CosmicHotshots;

	// A track without slow ground: nothing to do, and nothing changes for the car.
	if (!RecoveryTrack.IsValid() || !RecoveryTrack->HasSlowGround())
	{
		return;
	}

	const FTrackSurfaceParams* Under = nullptr;
	if (VehicleCVars::Terrain.GetValueOnGameThread() != 0 && Race.Racers.IsValidIndex(RaceRacerId))
	{
		const FRaceStepRacer& Self = Race.Racers[RaceRacerId];
		Under = RecoveryTrack->GetSurfaceAt(Self.TrackDistance, Self.LateralOffset, Self.Line);
	}

	if (Under && (Under != CurrentSurface || !bOnSurface))
	{
#if !UE_BUILD_SHIPPING
		UE_LOG(LogCosmicVehicle, Log, TEXT("SURFACE in %s t=%.4f %s kmh=%.1f"),
			*GetNameSafe(GetOwner()), Race.RaceTime, *Under->Name.ToString(), SimState.ForwardSpeed * CmPerSecondToKmh);
#endif
		CurrentSurface = Under;
		SimState.SurfaceName = Under->Name;
	}
#if !UE_BUILD_SHIPPING
	if (!Under && bOnSurface)
	{
		UE_LOG(LogCosmicVehicle, Log, TEXT("SURFACE out %s t=%.4f %s kmh=%.1f"),
			*GetNameSafe(GetOwner()), Race.RaceTime, *SimState.SurfaceName.ToString(), SimState.ForwardSpeed * CmPerSecondToKmh);
	}
#endif
	bOnSurface = Under != nullptr;

	// Sinking and slowing come on and go off gradually. A running boost powers through the slowing.
	const float Step = DeltaTime / Tuning->SurfaceBlendTime;
	const float SlowTarget = !Under ? 0.f : (SimState.DriftBoost.IsBoosting() ? 1.f - Under->BoostCancelShare : 1.f);
	SimState.SurfaceSinkLevel = FMath::Clamp(SimState.SurfaceSinkLevel + (Under ? Step : -Step), 0.f, 1.f);
	SimState.SurfaceSlowLevel = SimState.SurfaceSlowLevel < SlowTarget
		? FMath::Min(SimState.SurfaceSlowLevel + Step, SlowTarget) : FMath::Max(SimState.SurfaceSlowLevel - Step, SlowTarget);

	if (FVehicleModifierStack* Stack = Modifiers ? &Modifiers->GetStack() : nullptr)
	{
		static const FName SurfaceSource(TEXT("Surface"));
		if (CurrentSurface && SimState.SurfaceSlowLevel > 0.f)
		{
			FVehicleModifierSpec Spec;
			Spec.SourceId = SurfaceSource;
			Spec.Op = EVehicleModifierOp::Multiply;
			Spec.Stat = EVehicleStat::MaxSpeed;
			Spec.Value = FMath::Lerp(1.f, CurrentSurface->MaxSpeedMultiplier, SimState.SurfaceSlowLevel);
			Stack->AddOrRefresh(Spec);
			Spec.Stat = EVehicleStat::Acceleration;
			Spec.Value = FMath::Lerp(1.f, CurrentSurface->AccelerationMultiplier, SimState.SurfaceSlowLevel);
			Stack->AddOrRefresh(Spec);
		}
		else if (Stack->HasSource(SurfaceSource))
		{
			Stack->Remove(SurfaceSource, 0.f);
		}
	}

	if (!Under && SimState.SurfaceSinkLevel <= 0.f && SimState.SurfaceSlowLevel <= 0.f)
	{
		CurrentSurface = nullptr;
		SimState.SurfaceName = NAME_None;
	}
}

void UHoverMovementComponent::StepSlipstream(const FRaceStepView& Race, float DeltaTime)
{
	using namespace CosmicHotshots;

	FDriftBoostState& DriftBoost = SimState.DriftBoost;
	const bool bWasInSlipstream = DriftBoost.bInSlipstream;
	DriftBoost.bInSlipstream = false;

	// In a wake: another car ahead along the track, close enough and nearly on the same line, both fast.
	// Gaps are measured along the track line, never in a straight line.
	if (VehicleCVars::Slipstream.GetValueOnGameThread() != 0 && Race.Racers.IsValidIndex(RaceRacerId))
	{
		const FRaceStepRacer& Self = Race.Racers[RaceRacerId];
		const float MinSpeed = Tuning->SlipstreamMinSpeedKmh * KmhToCmPerSecond;
		if (Self.bInRace && !Self.bFinished && Self.ProgressSpeed >= MinSpeed)
		{
			for (int32 Id = 0; Id < Race.Racers.Num(); ++Id)
			{
				const FRaceStepRacer& Other = Race.Racers[Id];
				if (Id == RaceRacerId || !Other.bInRace || Other.ProgressSpeed < MinSpeed)
				{
					continue;
				}
				const double Ahead = Other.Progress - Self.Progress;
				if (Ahead > 0.0 && Ahead <= Tuning->SlipstreamMaxDistance
					&& FMath::Abs(Other.LateralOffset - Self.LateralOffset) <= Tuning->SlipstreamMaxLateral)
				{
					DriftBoost.bInSlipstream = true;
					break;
				}
			}
		}
	}

	// Builds up while in the wake, fades out after it.
	const float Rate = DriftBoost.bInSlipstream ? 1.f / Tuning->SlipstreamBuildTime : -1.f / Tuning->SlipstreamFadeTime;
	DriftBoost.SlipstreamLevel = FMath::Clamp(DriftBoost.SlipstreamLevel + Rate * DeltaTime, 0.f, 1.f);

	if (FVehicleModifierStack* Stack = Modifiers ? &Modifiers->GetStack() : nullptr)
	{
		static const FName SlipstreamSource(TEXT("Slipstream"));
		if (DriftBoost.SlipstreamLevel > 0.f)
		{
			const float Strength = DriftBoost.SlipstreamLevel * (Character ? Character->SlipstreamMultiplier : 1.f);
			FVehicleModifierSpec Spec;
			Spec.SourceId = SlipstreamSource;
			Spec.Op = EVehicleModifierOp::Multiply;
			Spec.Stat = EVehicleStat::MaxSpeed;
			Spec.Value = 1.f + Tuning->SlipstreamMaxSpeedBonus * Strength;
			Stack->AddOrRefresh(Spec);
			Spec.Stat = EVehicleStat::Acceleration;
			Spec.Value = 1.f + Tuning->SlipstreamAccelerationBonus * Strength;
			Stack->AddOrRefresh(Spec);
		}
		else if (Stack->HasSource(SlipstreamSource))
		{
			Stack->Remove(SlipstreamSource, 0.f);
		}
	}

#if !UE_BUILD_SHIPPING
	if (DriftBoost.bInSlipstream != bWasInSlipstream)
	{
		UE_LOG(LogCosmicVehicle, Log, TEXT("SLIPSTREAM %s %s t=%.4f level=%.3f"),
			*GetNameSafe(GetOwner()), DriftBoost.bInSlipstream ? TEXT("in") : TEXT("out"), Race.RaceTime, DriftBoost.SlipstreamLevel);
	}
#endif
}

void UHoverMovementComponent::StepMalwareBonus(const FRaceStepView& Race)
{
	FVehicleModifierStack* Stack = Modifiers ? &Modifiers->GetStack() : nullptr;
	if (!Stack)
	{
		return;
	}
	static const FName MalwareSource(TEXT("Malware"));
	const float SpeedOverride = CosmicHotshots::RaceCVars::MalwareSpeedBonus.GetValueOnAnyThread();
	const float SpeedBonus = SpeedOverride >= 0.f ? SpeedOverride : MalwareCarrierSpeedBonus;
	const bool bCarrier = Race.Racers.IsValidIndex(RaceRacerId) && Race.Racers[RaceRacerId].bMalware && !Race.Racers[RaceRacerId].bFinished;
	if (bCarrier && (SpeedBonus > 0.f || MalwareCarrierAccelerationBonus > 0.f))
	{
		FVehicleModifierSpec Spec;
		Spec.SourceId = MalwareSource;
		Spec.Op = EVehicleModifierOp::Multiply;
		Spec.Stat = EVehicleStat::MaxSpeed;
		Spec.Value = 1.f + SpeedBonus;
		Stack->AddOrRefresh(Spec);
		Spec.Stat = EVehicleStat::Acceleration;
		Spec.Value = 1.f + MalwareCarrierAccelerationBonus;
		Stack->AddOrRefresh(Spec);
	}
	else if (Stack->HasSource(MalwareSource))
	{
		Stack->Remove(MalwareSource, 0.f);
	}
}

FVehicleImpactParams UHoverMovementComponent::BuildImpactParams() const
{
	FVehicleImpactParams Params;
	Params.MinImpactSpeed = Tuning->MinImpactSpeed;
	Params.ImpactCooldown = Tuning->ImpactCooldown;
	Params.VehicleBounce = Tuning->VehicleBounce;
	Params.MaxImpactSpeedChange = Tuning->MaxImpactSpeedChange;
	Params.WobbleThreshold = Tuning->WobbleThreshold;
	Params.WobbleDuration = Tuning->WobbleDuration;
	Params.SpinOutThreshold = Tuning->SpinOutThreshold;
	Params.SpinOutDuration = Tuning->SpinOutDuration;
	Params.SpinOutYawRate = Tuning->SpinOutYawRate;
	Params.WallBounce = Tuning->WallBounce;
	Params.WallSpeedLoss = Tuning->WallSpeedLoss;
	Params.WallHardHitSpeed = Tuning->WallHardHitSpeed;
	Params.WallBoostLossMin = Tuning->WallBoostLossMin;
	Params.WallBoostLossMax = Tuning->WallBoostLossMax;
	Params.ClosePassHitLockout = Tuning->ClosePassHitLockout;
	Params.bWallStop = CosmicHotshots::VehicleCVars::WallStop.GetValueOnAnyThread() != 0;
	Params.WallStopMinSin = FMath::Sin(FMath::DegreesToRadians(Tuning->WallStopAngle));
	Params.WallStopMinHeight = Tuning->WallStopMinHeight;
	Params.WallNoseTurnRate = FMath::DegreesToRadians(Tuning->WallNoseTurnRate);
	Params.WallNoseClearSin = FMath::Sin(FMath::DegreesToRadians(Tuning->WallNoseClearAngle));
	Params.WallNoseTurnMinSpeed = Tuning->WallNoseTurnMinSpeed;
	Params.Stability = Stats ? Stats->GetStability() : 1.f;
	Params.SideContactMinCos = FMath::Cos(FMath::DegreesToRadians(Tuning->SideContactMaxAngle));
	if (Modifiers)
	{
		const FVehicleImpactModifiers& ImpactModifiers = Modifiers->GetStack().GetImpactTotals();
		Params.SideSpeedLoss = ImpactModifiers.SideSpeedLoss;
		Params.HitRecoveryTime = ImpactModifiers.HitRecoveryTime;
		Params.HitSpeedLoss = ImpactModifiers.HitSpeedLoss;
	}
	return Params;
}

void UHoverMovementComponent::ApplyImpacts(Chaos::FRigidBodyHandle_Internal& Body, Chaos::FSingleParticlePhysicsProxy& Proxy)
{
	UVehicleContactSubsystem* Contacts = GetWorld()->GetSubsystem<UVehicleContactSubsystem>();
	const Chaos::FGeometryParticleHandle* Particle = Proxy.GetHandle_LowLevel();
	if (!Contacts || !Contacts->IsActive() || !Particle)
	{
		return;
	}

	// The body's particle exists only once physics has created it, so register here, in the physics step.
	if (Particle != RegisteredParticle)
	{
		if (RegisteredParticle)
		{
			Contacts->UnregisterVehicle(RegisteredParticle);
		}
		Contacts->RegisterVehicle(Particle, &Proxy, Cast<ARaceVehicle>(GetOwner()));
		RegisteredParticle = Particle;
		ContactSubsystem = Contacts;
	}

	Contacts->TakeContacts(Particle, RawContacts);
	if (RawContacts.IsEmpty())
	{
		// Nothing touched; cooldowns still have to run out, so let the sim see an empty list.
		ResolvedContacts.Reset();
	}
	else
	{
		// Who was hit. The physics thread waits while this step runs, so reading the other body's owner is safe.
		ResolvedContacts.Reset(RawContacts.Num());
		const float SideContactMinCos = FMath::Cos(FMath::DegreesToRadians(Tuning->SideContactMaxAngle));
		for (const FVehicleRawContact& Raw : RawContacts)
		{
			FVehicleContact& Contact = ResolvedContacts.AddDefaulted_GetRef();
			Contact.Raw = Raw;
			if (const ARaceVehicle* OtherVehicle = Contacts->FindVehicle(Raw.OtherParticle))
			{				Contact.bOtherIsVehicle = true;
				Contact.OtherActor = const_cast<ARaceVehicle*>(OtherVehicle);
				// Mass straight from the physics particle: the game-thread body API is off limits inside the step.
				Contact.OtherMass = Raw.OtherMass;
				Contact.OtherRamPower = OtherVehicle->GetStats()->GetRamPower();
				// Touched on the OTHER car's side: its side-contact push (Glick) counts on top of its RamPower.
				// Passives keep this value constant while they are on, so it does not matter which car stepped first.
				const bool bOnOthersSide = FMath::Abs(FVector::DotProduct(Raw.Normal, Raw.OtherRotation.GetRightVector())) >= SideContactMinCos;
				if (bOnOthersSide && OtherVehicle->GetModifiers())
				{
					Contact.OtherSideRamPower = OtherVehicle->GetModifiers()->GetStack().GetImpactTotals().SideRamPower;
				}
			}
			else if (Raw.OtherProxy)
			{
				UObject* Owner = Raw.OtherProxy->GetOwner();
				if (const UActorComponent* OwnerComponent = Cast<UActorComponent>(Owner))
				{
					Contact.OtherActor = OwnerComponent->GetOwner();
					// How high the thing stands: a wall, rock or wreck towers over the car, a piece of road (a ramp's
					// lip, the far edge of a chasm, a seam between two pieces) does not. Only the first stops a car.
					if (const UPrimitiveComponent* OwnerPrimitive = Cast<UPrimitiveComponent>(OwnerComponent))
					{
						const FBoxSphereBounds& OtherBounds = OwnerPrimitive->Bounds;
						Contact.OtherTopZ = static_cast<float>(OtherBounds.Origin.Z + OtherBounds.BoxExtent.Z);
					}
				}
				else
				{
					Contact.OtherActor = Cast<AActor>(Owner);
				}
			}
		}
	}

	const int32 ImpactsBefore = PendingImpacts.Num();
	FVehicleImpactSim::Apply(Body, BuildImpactParams(), ResolvedContacts, ElapsedSimTime, ImpactState, SimState, PendingImpacts);
	ImpactCounter += PendingImpacts.Num() - ImpactsBefore;
}

UHoverMovementComponent::FDriftModel UHoverMovementComponent::GetDriftModel() const
{
	using namespace CosmicHotshots;
	using VehicleCVars::Resolve;

	FDriftModel Model;
	if (!Tuning)
	{
		return Model;
	}
	if (bTriggerDriftFeel)
	{
		Model.Grip = Resolve(VehicleCVars::ExpDriftGrip, Tuning->TriggerDriftGrip);
		Model.YawMultiplier = Resolve(VehicleCVars::ExpDriftYawMultiplier, Tuning->TriggerDriftYawMultiplier);
		Model.MinTurn = FMath::Clamp(Resolve(VehicleCVars::ExpDriftMinTurn, Tuning->TriggerDriftMinTurn), 0.f, 1.f);
		Model.StrongYawScale = FMath::Max(Resolve(VehicleCVars::ExpDriftStrongYaw, Tuning->StrongDriftYawScale), 1.f);
		Model.StickSlide = FMath::Max(Resolve(VehicleCVars::ExpDriftStickSlide, Tuning->DriftStickSlide), 0.f);
	}
	else
	{
		Model.Grip = Resolve(VehicleCVars::DriftGrip, Tuning->DriftGrip);
		Model.YawMultiplier = Tuning->DriftYawMultiplier;
		Model.MinTurn = Resolve(VehicleCVars::DriftMinTurn, Tuning->DriftMinTurn);
	}
	// The steering stat (a character's Handling, steering modifiers) is for ordinary steering only: a drift
	// turns the same for every car. It multiplies the car's turn rate, which the drift's turn is a multiple
	// of, so it is taken out again here. (Otherwise more Handling makes the drift tighter, harder to hold
	// in a gentle corner: measured, the character with the most Handling drifted the least.)
	if (Stats)
	{
		Model.YawMultiplier /= FMath::Max(Stats->GetModifiers().Steering, UE_KINDA_SMALL_NUMBER);
	}
	return Model;
}

float UHoverMovementComponent::GetBoostSegmentSize() const
{
	return FDriftBoostState::MaxBoostCharge / FMath::Max(Tuning ? Tuning->BoostSegments : 1, 1);
}

FHoverSimParams UHoverMovementComponent::BuildSimParams() const
{
	using namespace CosmicHotshots;

	FHoverSimParams Params;

	// The hover points are given for the tuning's body: a character's own, larger body has them at its own corners.
	const ARaceVehicle* HullVehicle = Cast<ARaceVehicle>(GetOwner());
	const FVector HullSize = HullVehicle ? HullVehicle->GetHullSize() : Tuning->BodySize;
	const FVector HullScale = HullSize / Tuning->BodySize;
	for (const FVector& Point : Tuning->HoverPoints)
	{
		Params.HoverPoints.Add(Point * HullScale);
	}
	Params.RideHeight = VehicleCVars::Resolve(VehicleCVars::RideHeight, Tuning->RideHeight);
	Params.HoverFrequency = VehicleCVars::Resolve(VehicleCVars::HoverFrequency, Tuning->HoverFrequency);
	Params.HoverDampingRatio = VehicleCVars::Resolve(VehicleCVars::HoverDamping, Tuning->HoverDampingRatio);
	Params.TraceRadius = Tuning->HoverTraceRadius;
	Params.GroundedExtraReach = Tuning->GroundedExtraReach;
	Params.MinGroundedPoints = Tuning->MinGroundedPoints;

	Params.GravityAcceleration = VehicleCVars::Resolve(VehicleCVars::Gravity, Tuning->GravityAcceleration);
	Params.AirGravityMultiplier = Tuning->AirGravityMultiplier;

	Params.MaxSpeed = VehicleCVars::Resolve(VehicleCVars::MaxSpeedKmh, Tuning->MaxSpeedKmh) * KmhToCmPerSecond;
	Params.Acceleration = VehicleCVars::Resolve(VehicleCVars::Acceleration, Tuning->Acceleration);
	Params.AccelFalloffExponent = Tuning->AccelFalloffExponent;
	Params.BrakeDeceleration = Tuning->BrakeDeceleration;
	Params.ReverseMaxSpeed = Tuning->ReverseMaxSpeedKmh * KmhToCmPerSecond;
	Params.ReverseAcceleration = Tuning->ReverseAcceleration;
	Params.BrakeToReverseSpeed = Tuning->BrakeToReverseSpeedKmh * KmhToCmPerSecond;
	Params.CoastDrag = Tuning->CoastDrag;
	Params.OverspeedDrag = Tuning->OverspeedDrag;
	Params.AirThrustMultiplier = Tuning->AirThrustMultiplier;

	Params.MaxYawRate = FMath::DegreesToRadians(VehicleCVars::Resolve(VehicleCVars::MaxYawRate, Tuning->MaxYawRate));
	Params.YawResponse = VehicleCVars::Resolve(VehicleCVars::YawResponse, Tuning->YawResponse);
	Params.bInvertSteeringInReverse = Tuning->bInvertSteeringInReverse;
	Params.AirSteeringMultiplier = Tuning->AirSteeringMultiplier;

	// Bake the steering curve into samples so the physics step does not touch the asset's curve.
	const FRichCurve* SteeringCurve = Tuning->SteeringBySpeed.GetRichCurveConst();
	for (int32 Index = 0; Index < FHoverSimParams::SteeringSamples; ++Index)
	{
		const float SpeedRatio = FHoverSimParams::SteeringSampleRange * Index / (FHoverSimParams::SteeringSamples - 1);
		Params.SteeringBySpeed[Index] = SteeringCurve->Eval(SpeedRatio, 1.f);
	}

	// Same for the acceleration curve, baked once per tuning asset (it has many samples); an empty curve
	// falls back to the AccelFalloffExponent shape.
	const bool bUseAccelCurve = VehicleCVars::AccelCurve.GetValueOnGameThread() != 0;
	if (BakedAccelerationTuning != Tuning || bBakedAccelerationCurve != bUseAccelCurve)
	{
		BakedAccelerationTuning = Tuning;
		bBakedAccelerationCurve = bUseAccelCurve;
		const FRichCurve* AccelCurve = Tuning->AccelerationBySpeed.GetRichCurveConst();
		const bool bHasAccelCurve = bUseAccelCurve && AccelCurve && AccelCurve->GetNumKeys() > 0;
		for (int32 Index = 0; Index < FHoverSimParams::AccelerationSamples; ++Index)
		{
			const float SpeedRatio = static_cast<float>(Index) / (FHoverSimParams::AccelerationSamples - 1);
			BakedAccelerationBySpeed[Index] = bHasAccelCurve
				? FMath::Clamp(AccelCurve->Eval(SpeedRatio, 0.f), 0.f, 1.f)
				: 1.f - FMath::Pow(SpeedRatio, Tuning->AccelFalloffExponent);
		}
	}
	Params.AccelerationBySpeed = BakedAccelerationBySpeed;

	Params.LateralGrip = VehicleCVars::Resolve(VehicleCVars::LateralGrip, Tuning->LateralGrip);

	const FDriftModel DriftModel = GetDriftModel();
	Params.DriftGrip = DriftModel.Grip;
	Params.DriftYawMultiplier = DriftModel.YawMultiplier;
	Params.DriftMinTurn = DriftModel.MinTurn;
	Params.DriftMinSpeed = Tuning->DriftMinSpeedKmh * KmhToCmPerSecond;
	Params.DriftEndSpeed = Tuning->DriftEndSpeedKmh * KmhToCmPerSecond;
	Params.DriftChargeRate = Tuning->DriftChargeRate;
	Params.DriftChargeLowSpeed = Tuning->DriftChargeLowSpeedKmh * KmhToCmPerSecond;
	Params.DriftChargeHighSpeed = Tuning->DriftChargeHighSpeedKmh * KmhToCmPerSecond;
	Params.DriftChargeLowSpeedScale = Tuning->DriftChargeLowSpeedScale;
	Params.DriftChargeHighSpeedScale = Tuning->DriftChargeHighSpeedScale;
	Params.DriftSwitchChargeScale = Tuning->DriftSwitchChargeScale;
	Params.DriftSwitchWindow = Tuning->DriftSwitchWindow;
	Params.DriftFullChargeSlipAngle = Tuning->DriftFullChargeSlipAngle;
	Params.DriftCriticalSlipAngle = VehicleCVars::Resolve(VehicleCVars::DriftCriticalAngle, Tuning->DriftCriticalSlipAngle);
	Params.DriftRecoveryTime = Tuning->DriftRecoveryTime;
	Params.OverslideGripMultiplier = Tuning->OverslideGripMultiplier;
	Params.OverslideSteerMultiplier = Tuning->OverslideSteerMultiplier;

	// Brake trigger drift feel: the rest of its values (grip, turn and stick share come from GetDriftModel).
	if (bTriggerDriftFeel)
	{
		using VehicleCVars::Resolve;
		Params.DriftStartYawKick = FMath::DegreesToRadians(Resolve(VehicleCVars::ExpDriftStartKick, Tuning->DriftStartKick));
		Params.DriftBoostExitAlign = FMath::Clamp(Resolve(VehicleCVars::ExpBoostExitAlign, Tuning->DriftBoostExitAlign), 0.f, 1.f);
		Params.DriftStickSlide = FMath::Max(Resolve(VehicleCVars::ExpDriftStickSlide, Tuning->DriftStickSlide), 0.f);
		Params.DriftStrongYawScale = FMath::Max(Resolve(VehicleCVars::ExpDriftStrongYaw, Tuning->StrongDriftYawScale), 1.f);
		Params.DriftStrongSlideScale = FMath::Max(Resolve(VehicleCVars::ExpDriftStrongSlide, Tuning->StrongDriftSlideScale), 1.f);
		Params.DriftStrongChargeScale = FMath::Max(Resolve(VehicleCVars::ExpDriftStrongCharge, Tuning->StrongDriftChargeScale), 1.f);
		Params.DriftKeepSpeed = FMath::Clamp(Resolve(VehicleCVars::ExpDriftKeepSpeed, Tuning->DriftKeepSpeed), 0.f, 1.f);
	}

	Params.BodyHalfWidth = static_cast<float>(HullSize.Y) * 0.5f;
	Params.ClosePassMinSpeed = Tuning->ClosePassMinSpeedKmh * KmhToCmPerSecond;
	Params.ClosePassMaxDistance = Tuning->ClosePassMaxDistance;
	Params.ClosePassFullDistance = FMath::Min(Tuning->ClosePassFullDistance, Tuning->ClosePassMaxDistance);
	Params.ClosePassContactDistance = Tuning->ClosePassContactDistance;
	Params.ClosePassChargeRate = Tuning->ClosePassChargeRate;
	Params.ClosePassHitLockout = Tuning->ClosePassHitLockout;
	Params.ClosePassTraceRadius = FMath::Min(Tuning->ClosePassTraceRadius, static_cast<float>(HullSize.Y) * 0.5f);

	Params.BoostSegments = Tuning->BoostSegments;
	Params.BoostDrainRate = Tuning->BoostDrainRate;
	Params.BoostStartCost = Tuning->BoostStartCost;
	Params.BoostMinStartCharge = Tuning->BoostMinStartCharge;
	Params.BoostImpulse = Tuning->BoostImpulse;
	Params.BoostMaxSpeed = Tuning->BoostMaxSpeedKmh * KmhToCmPerSecond;
	Params.BoostAccelMultiplier = Tuning->BoostAccelMultiplier;
#if !UE_BUILD_SHIPPING
	Params.bInfiniteBoost = VehicleCVars::InfiniteBoost.GetValueOnGameThread() != 0;
#endif

	Params.ControlLossGripMultiplier = Tuning->ControlLossGripMultiplier;
	Params.ControlLossSteerMultiplier = Tuning->ControlLossSteerMultiplier;

	Params.AirLevelStrength = Tuning->AirLevelStrength;
	Params.AirLevelDamping = Tuning->AirLevelDamping;

	// Character x modifier stack (passives, items) multipliers on top of the base tuning.
	// Mass, RamPower and Stability are not driving values: the body and the impact component use them.
	if (Stats)
	{
		const FVehicleStatModifiers StatModifiers = Stats->GetModifiers();
		Params.MaxSpeed *= StatModifiers.MaxSpeed;
		Params.BoostMaxSpeed *= StatModifiers.MaxSpeed;
		Params.Acceleration *= StatModifiers.Acceleration;
		Params.MaxYawRate *= StatModifiers.Steering;
		Params.LateralGrip *= StatModifiers.Grip;
		Params.DriftGrip *= StatModifiers.Grip;
	}

	return Params;
}

void UHoverMovementComponent::AsyncPhysicsTickComponent(float DeltaTime, float SimTime)
{
	Super::AsyncPhysicsTickComponent(DeltaTime, SimTime);

	UWorld* World = GetWorld();
	if (!World || !UpdatedBody || !Tuning)
	{
		return;
	}

	FBodyInstance* BodyInstance = UpdatedBody->GetBodyInstance();
	if (!BodyInstance || !BodyInstance->IsValidBodyInstance())
	{
		return;
	}

	FPhysicsActorHandle Proxy = BodyInstance->GetPhysicsActor();
	Chaos::FRigidBodyHandle_Internal* Body = Proxy ? Proxy->GetPhysicsThreadAPI() : nullptr;
	if (!Body)
	{
		return;
	}

	const Chaos::EObjectStateType ObjectState = Body->ObjectState();
	if (ObjectState != Chaos::EObjectStateType::Dynamic && ObjectState != Chaos::EObjectStateType::Sleeping)
	{
		return;
	}

	FCollisionQueryParams QueryParams(HoverTraceTag, /*bTraceComplex=*/false, GetOwner());

	// Ground = world geometry that blocks vehicles. Querying by object type leaves other vehicles out
	// (a car never hovers on another car); the response check leaves out triggers, checkpoints and
	// item boxes, which only overlap.
	FCollisionObjectQueryParams GroundObjectTypes;
	GroundObjectTypes.AddObjectTypesToQuery(ECC_WorldStatic);
	GroundObjectTypes.AddObjectTypesToQuery(ECC_WorldDynamic);

	// Reused by every hover point of this step, so the sweeps do not allocate each time.
	TArray<FHitResult> Hits;

	auto Trace = [World, &QueryParams, &GroundObjectTypes, &Hits](const FVector& Start, const FVector& End, float Radius, float& OutDistance)
	{
		Hits.Reset();
		World->SweepMultiByObjectType(
			Hits, Start, End, FQuat::Identity,
			GroundObjectTypes, FCollisionShape::MakeSphere(Radius), QueryParams);

		bool bFoundGround = false;
		for (const FHitResult& Hit : Hits)
		{
			const UPrimitiveComponent* HitComponent = Hit.GetComponent();
			if (!HitComponent || HitComponent->GetCollisionResponseToChannel(ECC_Vehicle) != ECR_Block)
			{
				continue;
			}

			// Ground already touching the point: report zero clearance so the spring pushes at full strength.
			const float Distance = Hit.bStartPenetrating ? 0.f : Hit.Distance;
			if (!bFoundGround || Distance < OutDistance)
			{
				OutDistance = Distance;
				bFoundGround = true;
			}
		}
		return bFoundGround;
	};

	// During the start countdown (and while the race waits for its setup) nobody may move: no driver is
	// asked for input, so autopilots and computer drivers do not start counting anything either.
	if (!RaceTracker.IsValid() && !bRaceTrackerSearched)
	{
		bRaceTrackerSearched = true;
		const ARaceGameState* RaceState = World->GetGameState<ARaceGameState>();
		RaceTracker = RaceState ? RaceState->GetTracker() : nullptr;
	}
	bRaceLocked = RaceTracker.IsValid() && !RaceTracker->IsRaceStartedAt(SimTime);
	StepStartBoost(*Body, SimTime);

	FVehicleInputState StepInput = Input;
	bool bBoostPressed = bBoostPressedLatch;
	bool bAbilityPressed = bAbilityPressedLatch;
#if !UE_BUILD_SHIPPING
	// Scripted input drives the player's car only; test dummies just sit there.
	const int32 ScriptedMode = CosmicHotshots::VehicleCVars::ScriptedInput.GetValueOnGameThread();
	if (bRaceLocked)
	{
		StepInput = FVehicleInputState();
		bBoostPressed = false;
		bAbilityPressed = false;
	}
	else if (bTestBot)
	{
		// Test bots only steer and use the throttle; no boost, no ability.
		StepInput = GetAutopilotInput(*Body, TestBotLateralOffset, TestBotThrottleScale, DeltaTime, 0.f);
		bBoostPressed = false;
		bAbilityPressed = false;
	}
	else if (ScriptedMode != 0 && IsOwnerPlayerControlled())
	{
		if (ScriptedMode == DriftChainMode)
		{
			// Mode 8: the autopilot at reduced pace, with two long right-hand drifts in the first sweeper.
			if (DriftChainStartTime < 0.0 && AutopilotDistance >= DriftChainStartDistance && AutopilotDistance < DriftChainStartDistance + DriftChainStartWindow)
			{
				DriftChainStartTime = ElapsedSimTime;
			}
			const double SinceStart = DriftChainStartTime < 0.0 ? -1.0 : ElapsedSimTime - DriftChainStartTime;
			const bool bFirstDrift = SinceStart >= 0.0 && SinceStart < DriftChainHold;
			const bool bSecondDrift = SinceStart >= DriftChainHold + DriftChainPause && SinceStart < 2.0 * DriftChainHold + DriftChainPause;
			// Slow enough to hold the corner until both drifts are done, then flat out (the next corner ends in a wall).
			const bool bDriftsDone = SinceStart >= 2.0 * DriftChainHold + DriftChainPause + DriftChainSlowAfter;
			StepInput = GetAutopilotInput(*Body, bDriftsDone ? 0.f : DriftChainLateralOffset, 1.f, DeltaTime, bDriftsDone ? 0.f : DriftChainMaxSpeed);
			StepInput.bDriftRight = bFirstDrift || bSecondDrift;
		}
		else
		{
			const bool bItemMode = ScriptedMode == ItemUseMode;
			const bool bAutopilot = ScriptedMode == AutopilotMode || bItemMode;
			// The asked offset, kept off the wall: where the road has no slow ground beside it, the autopilot stays on the road.
			float AutopilotLateral = CosmicHotshots::VehicleCVars::AutopilotLateral.GetValueOnAnyThread();
			if (AutopilotLateral != 0.f && AutopilotTrack.IsValid() && AutopilotDistance >= 0.f)
			{
				const float Limit = FMath::Max(AutopilotTrack->GetEdgeHalfWidth(AutopilotDistance, AutopilotLateral, AutopilotLine) - AutopilotWallRoom, 0.f);
				// Off an open edge on purpose (the test of a fall): no limit where that side has no wall.
				if (CosmicHotshots::VehicleCVars::AutopilotOffOpenEdge.GetValueOnAnyThread() == 0
					|| !AutopilotTrack->IsEdgeOpen(AutopilotDistance, AutopilotLateral > 0.f))
				{
					AutopilotLateral = FMath::Clamp(AutopilotLateral, -Limit, Limit);
				}
			}
			StepInput = bAutopilot
				? GetAutopilotInput(*Body, AutopilotLateral, 1.f, DeltaTime,
					AutopilotDistance >= CosmicHotshots::VehicleCVars::AutopilotMaxKmhFrom.GetValueOnAnyThread()
						? CosmicHotshots::VehicleCVars::AutopilotMaxKmh.GetValueOnAnyThread() * KmhToCmPerSecond : 0.f)
				: GetScriptedTestInput(ScriptedMode, ElapsedSimTime);
			const float BoostAt = CosmicHotshots::VehicleCVars::AutopilotBoostAt.GetValueOnAnyThread();
			if (bAutopilot && BoostAt > 0.f && ElapsedSimTime >= BoostAt
				&& ElapsedSimTime < BoostAt + CosmicHotshots::VehicleCVars::AutopilotBoostFor.GetValueOnAnyThread())
			{
				StepInput.bBoost = true;
			}
			if (bItemMode)
			{
				// Mode 9: the autopilot, pressing the use-item button briefly at regular intervals.
				StepInput.bUseItem = FMath::Fmod(ElapsedSimTime, ItemUseInterval) < ItemUsePressLength;
			}
		}
		bBoostPressed = StepInput.bBoost && !bScriptedBoostWasHeld;
		bScriptedBoostWasHeld = StepInput.bBoost;
		bAbilityPressed = StepInput.bUseAbility && !bScriptedAbilityWasHeld;
		bScriptedAbilityWasHeld = StepInput.bUseAbility;
		bScriptedItemInput = true;
	}
#endif

	// A step driver (the AI) decides here, inside the physics step, so its race does not depend on the frame rate.
	bool bStepDriver = false;
	if (StepInputSource && !bRaceLocked)
	{
		FVehicleStepInputContext InputContext;
		InputContext.Location = FVector(Body->X());
		InputContext.Rotation = FQuat(Body->R());
		InputContext.Velocity = FVector(Body->V());
		InputContext.DeltaTime = DeltaTime;
		InputContext.SimTime = SimTime;
		InputContext.ElapsedSimTime = ElapsedSimTime;
		InputContext.State = &SimState;
		InputContext.Modifiers = Modifiers ? &Modifiers->GetStack() : nullptr;

		bStepDriver = StepInputSource->WantsControl(InputContext);
		if (bStepDriver)
		{
			StepInput = StepInputSource->GetStepInput(InputContext);
			// A stuck computer driver asks to be put back on the track (same move as a Warp Gate).
			if (const TOptional<FVehicleRespawn> Respawn = StepInputSource->TakeRespawn())
			{
				ApplyRespawn(*Body, *Respawn);
			}
		}
	}
	if (!bStepDriver && !bRaceLocked)
	{
		StepPlayerRecovery(*Body, StepInput, SimTime, DeltaTime);
		StepPlayerCornerLog(StepInput, SimTime, DeltaTime);
	}
	if (bStepDriver)
	{
		bBoostPressed = StepInput.bBoost && !bStepBoostWasHeld;
		bStepBoostWasHeld = StepInput.bBoost;
		bAbilityPressed = StepInput.bUseAbility && !bStepAbilityWasHeld;
		bStepAbilityWasHeld = StepInput.bUseAbility;
	}

	// Use-item presses are counted and stamped with this step; the item system handles them in its next step.
	const bool bUseItemPressed = (bStepDriver || bScriptedItemInput) ? (StepInput.bUseItem && !bStepUseItemWasHeld) : bUseItemPressedLatch;
	bStepUseItemWasHeld = StepInput.bUseItem;
	bUseItemPressedLatch = false;
	if (bRaceLocked)
	{
		StepInput = FVehicleInputState();
		bBoostPressed = false;
		bAbilityPressed = false;
	}
	bScriptedItemInput = false;
	if (bUseItemPressed)
	{
		++UseItemPressCount;
		UseItemPressSimTime = SimTime;
	}

	// Temporary bonuses first: run durations and fades, then let the passive react to the race state
	// of the previous step. Impacts and the hover step below then use the resulting stats.
	if (Modifiers)
	{
		Modifiers->GetStack().Advance(DeltaTime, SimTime);
#if !UE_BUILD_SHIPPING
		// Test helper: one max-speed modifier with fade in, hold and fade out, to check the stack on its own.
		const float TestSpeedModifier = CosmicHotshots::VehicleCVars::TestSpeedModifier.GetValueOnGameThread();
		if (TestSpeedModifier > 0.f && !bTestModifierApplied && ElapsedSimTime >= TestModifierStartTime && IsOwnerPlayerControlled())
		{
			bTestModifierApplied = true;
			FVehicleModifierSpec Spec;
			Spec.SourceId = TestModifierSource;
			Spec.Stat = EVehicleStat::MaxSpeed;
			Spec.Value = TestSpeedModifier;
			Spec.Duration = TestModifierDuration;
			Spec.FadeIn = TestModifierFade;
			Spec.FadeOut = TestModifierFade;
			Modifiers->GetStack().AddOrRefresh(Spec);
		}
#endif
	}
	if (Passive)
	{
		Passive->StepPassive(DeltaTime, SimTime, SimState, ImpactCounter);
	}

	// Rewards from the race (previous step): a tight overtake fills the boost meter.
	if (!bRaceLocked)
	{
		StepRaceRewards(SimTime, DeltaTime);
	}

	// Hits from the previous step first, so the hover step below already drives the bounced car.
	ApplyImpacts(*Body, *Proxy);
	if (UVehicleContactSubsystem* Contacts = ContactSubsystem.Get(); Contacts && RegisteredParticle)
	{
		StepGhost(*Contacts, RegisteredParticle, DeltaTime);
	}

	const int32 AbilityUsesBefore = SimState.DriftBoost.AbilityUseCount;

	FHoverSimParams StepParams = BuildSimParams();
	// Slow ground takes some of the car's lift: it rides lower.
	if (CurrentSurface)
	{
		StepParams.RideHeight = FMath::Max(StepParams.RideHeight - CurrentSurface->SinkDepth * SimState.SurfaceSinkLevel, 0.f);
	}

	// Track zones: they change the boost meter, the modifier stack and control loss themselves, and hand
	// back a pull or push for this step, a one-off loss of speed (meteor) or a new place (Warp Gate).
	if (Zones && !bRaceLocked)
	{
		const FVehicleZoneStep ZoneStep = Zones->StepZones(DeltaTime, SimTime, FVector(Body->X()), FVector(Body->V()),
			SimState, Modifiers ? &Modifiers->GetStack() : nullptr, StepParams.BoostSegments);
		StepParams.ExternalAcceleration = ZoneStep.Acceleration;
		if (ZoneStep.VelocityScale != 1.f)
		{
			Body->SetV(Body->V() * ZoneStep.VelocityScale);
		}
		if (ZoneStep.bTeleport)
		{
			Body->SetX(ZoneStep.TeleportLocation);
			Body->SetR(ZoneStep.TeleportRotation);
			Body->SetV(ZoneStep.TeleportVelocity);
			Body->SetW(FVector::ZeroVector);
		}
	}

	// Active ability: the component decides whether a press fires it and pays for it from the boost meter.
	// Only a car whose character has no ability still lets the physics spend a segment (placeholder).
	// It also hands back what other cars' abilities do to this car (a pull, a move).
	if (Ability && !bRaceLocked)
	{
		bool bLegacyPress = false;
		const FVehicleZoneStep AbilityStep = Ability->StepAbility(DeltaTime, SimTime, FVector(Body->X()), FVector(Body->V()), bAbilityPressed,
			SimState, Modifiers ? &Modifiers->GetStack() : nullptr, StepParams.BoostSegments, bLegacyPress);
		bAbilityPressed = bLegacyPress;
		StepParams.ExternalAcceleration += AbilityStep.Acceleration;
		if (AbilityStep.VelocityScale != 1.f)
		{
			Body->SetV(Body->V() * AbilityStep.VelocityScale);
		}
		if (AbilityStep.bTeleport)
		{
			Body->SetX(AbilityStep.TeleportLocation);
			Body->SetR(AbilityStep.TeleportRotation);
			Body->SetV(AbilityStep.TeleportVelocity);
			Body->SetW(FVector::ZeroVector);
		}
	}

	FHoverSim::Step(*Body, StepParams, StepInput, bBoostPressed, bAbilityPressed, Trace, DeltaTime, SimState);
	LastStepInput = StepInput;
	OlderBoostCharge = NewestBoostCharge;
	NewestBoostCharge = SimState.DriftBoost.BoostCharge;
	bOlderShielded = bNewestShielded;
	bNewestShielded = SimState.IsShielded();
	NewestBoostChargeSimTime = SimTime;

#if !UE_BUILD_SHIPPING
	// Driving summary of a human's car, so a "my car feels slow" report can be checked against numbers:
	// what the car was really given (throttle, brake, steering) and how fast it went.
	if (IsOwnerPlayerControlled() && !bRaceLocked)
	{
		DriveSummary.Steps += 1;
		DriveSummary.Throttle += StepInput.Throttle;
		DriveSummary.Brake += StepInput.Brake;
		DriveSummary.Steer += FMath::Abs(StepInput.Steer);
		DriveSummary.Speed += SimState.ForwardSpeed;
		DriveSummary.MaxSpeed = FMath::Max(DriveSummary.MaxSpeed, SimState.ForwardSpeed);
		DriveSummary.DriftSteps += SimState.DriftBoost.bDrifting ? 1 : 0;
		DriveSummary.BoostSteps += SimState.DriftBoost.bBoosting ? 1 : 0;
		DriveSummary.Time += DeltaTime;
		if (DriveSummary.Time >= DriveSummaryInterval)
		{
			const float Steps = static_cast<float>(DriveSummary.Steps);
			UE_LOG(LogCosmicVehicle, Log, TEXT("DRIVE %s t=%.3f avgKmh=%.1f maxKmh=%.1f throttle=%.2f brake=%.2f steer=%.2f drift=%.0f%% boost=%.0f%% topSpeedKmh=%.1f"),
				*GetNameSafe(GetOwner()), ElapsedSimTime + DeltaTime, DriveSummary.Speed / Steps * CmPerSecondToKmh, DriveSummary.MaxSpeed * CmPerSecondToKmh,
				DriveSummary.Throttle / Steps, DriveSummary.Brake / Steps, DriveSummary.Steer / Steps,
				100.f * DriveSummary.DriftSteps / Steps, 100.f * DriveSummary.BoostSteps / Steps, Stats ? Stats->GetMaxSpeedKmh() : 0.f);
			DriveSummary = FDriveSummary();
		}
	}
#endif
	bBoostPressedLatch = false;
	bAbilityPressedLatch = false;

#if !UE_BUILD_SHIPPING
	// Placeholder until active abilities exist (Phase 3): make the spent segment visible.
	if (SimState.DriftBoost.AbilityUseCount != AbilityUsesBefore)
	{
		UE_LOG(LogCosmicVehicle, Log, TEXT("ABILITY %s used the (not yet implemented) active ability: one boost segment spent, meter now %.3f"),
			*GetNameSafe(GetOwner()), SimState.DriftBoost.BoostCharge);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(INDEX_NONE, AbilityMessageSeconds, FColor::Cyan, TEXT("Active ability used (placeholder): one boost segment spent"));
		}
	}
#endif

	LogStep(DeltaTime);
}

void UHoverMovementComponent::SetTestBot(float LateralOffset, float ThrottleScale)
{
	bTestBot = true;
	TestBotLateralOffset = LateralOffset;
	TestBotThrottleScale = ThrottleScale;
}

FVehicleInputState UHoverMovementComponent::GetAutopilotInput(const Chaos::FRigidBodyHandle_Internal& Body, float LateralOffset, float ThrottleScale, float DeltaTime, float MaxSpeed)
{
	FVehicleInputState Autopilot;
#if !UE_BUILD_SHIPPING
	if (!AutopilotTrack.IsValid() || ElapsedSimTime < AutopilotSettleEnd)
	{
		return Autopilot;
	}

	const FVector Location(Body.X());
	const FQuat Rotation(Body.R());
	const FTrackProjection Projection = AutopilotDistance < 0.f
		? AutopilotTrack->Project(Location)
		: AutopilotTrack->ProjectNear(Location, AutopilotDistance, AutopilotProjectionWindow, AutopilotReacquireDistance, AutopilotLine);
	AutopilotDistance = Projection.Distance;
	AutopilotLine = Projection.Line;

	// ch.Test.AutopilotLine: the line the autopilot aims along where the track branches (0 = the main one).
	const float Speed = FVector(Body.V()).Size();
	const FTrackFrame AimFrame = AutopilotTrack->GetFrameAtDistance(
		Projection.Distance + AutopilotLookAheadBase + Speed * AutopilotLookAheadTime, CosmicHotshots::VehicleCVars::AutopilotLine.GetValueOnAnyThread());
	const FVector AimPoint = AimFrame.Location + AimFrame.Right * LateralOffset;
	const FVector LocalAim = Rotation.UnrotateVector(AimPoint - Location);
	const float AngleToAim = FMath::RadiansToDegrees(FMath::Atan2(LocalAim.Y, LocalAim.X));

	// Stuck against a wall or another car: back off for a moment, turning the nose towards the aim point
	// (steering is inverted in reverse, like a car, so steer away from the aim).
	if (AutopilotReverseTimeRemaining > 0.f)
	{
		AutopilotReverseTimeRemaining -= DeltaTime;
		Autopilot.Brake = 1.f;
		Autopilot.Steer = AngleToAim >= 0.f ? -1.f : 1.f;
		return Autopilot;
	}

	AutopilotStuckTime = Speed < AutopilotStuckSpeed ? AutopilotStuckTime + DeltaTime : 0.f;
	if (AutopilotStuckTime > AutopilotStuckDelay)
	{
		AutopilotStuckTime = 0.f;
		AutopilotReverseTimeRemaining = AutopilotReverseDuration;
	}

	Autopilot.Steer = FMath::Clamp(AngleToAim / AutopilotFullSteerAngle, -1.f, 1.f);
	Autopilot.Throttle = (FMath::Abs(AngleToAim) > AutopilotSlowAngle ? AutopilotSlowThrottle : 1.f) * ThrottleScale;
	if (MaxSpeed > 0.f && Speed > MaxSpeed)
	{
		Autopilot.Throttle = 0.f;
	}
#endif
	return Autopilot;
}

bool UHoverMovementComponent::IsOwnerPlayerControlled() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && Pawn->IsPlayerControlled();
}

void UHoverMovementComponent::LogStep(float DeltaTime)
{
	ElapsedSimTime += DeltaTime;

#if !UE_BUILD_SHIPPING
	using namespace CosmicHotshots;

	const float LogInterval = VehicleCVars::LogInterval.GetValueOnGameThread();
	if (LogInterval > 0.f && ElapsedSimTime >= NextLogTime)
	{
		NextLogTime = ElapsedSimTime + LogInterval;
		UE_LOG(LogCosmicVehicle, Log,
			TEXT("VEHICLE %s t=%.3f dt=%.5f height=%.2f kmh=%.2f lateral=%.1f yawRate=%.2f yaw=%.2f slip=%.2f x=%.0f y=%.0f z=%.1f grounded=%d drift=%d overslide=%.2f charge=%.3f boost=%d wall=%.0f closePass=%d lockout=%.2f"),
			*GetNameSafe(GetOwner()), ElapsedSimTime, SimState.DeltaTime, SimState.AverageHeight,
			SimState.ForwardSpeed * CmPerSecondToKmh, SimState.LateralSpeed, SimState.YawRate, SimState.Yaw, SimState.SlipAngle,
			SimState.Location.X, SimState.Location.Y, SimState.Location.Z,
			SimState.bGrounded ? 1 : 0,
			SimState.DriftBoost.bDrifting ? 1 : 0, SimState.DriftBoost.OverslideTimeRemaining, SimState.DriftBoost.BoostCharge, SimState.DriftBoost.bBoosting ? 1 : 0,
			SimState.WallClearance, SimState.DriftBoost.bClosePassCharging ? 1 : 0, SimState.DriftBoost.ClosePassLockoutRemaining);

		// Only while something is in the modifier stack, so runs without modifiers log exactly what they always did.
		if (Modifiers && !Modifiers->GetStack().GetModifiers().IsEmpty())
		{
			const FVehicleStatModifiers& Totals = Modifiers->GetStack().GetTotals();
			const FVehicleImpactModifiers& ImpactTotals = Modifiers->GetStack().GetImpactTotals();
			UE_LOG(LogCosmicVehicle, Log, TEXT("MODS %s t=%.3f count=%d maxSpeed=%.4f accel=%.4f steering=%.4f grip=%.4f ram=%.4f stability=%.4f sideRam=%.4f sideLoss=%.4f recovery=%.4f hitLoss=%.4f"),
				*GetNameSafe(GetOwner()), ElapsedSimTime, Modifiers->GetStack().GetModifiers().Num(),
				Totals.MaxSpeed, Totals.Acceleration, Totals.Steering, Totals.Grip, Totals.RamPower, Totals.Stability,
				ImpactTotals.SideRamPower, ImpactTotals.SideSpeedLoss, ImpactTotals.HitRecoveryTime, ImpactTotals.HitSpeedLoss);
		}
	}
#endif
}

void UHoverMovementComponent::RunTestHelpers()
{
#if !UE_BUILD_SHIPPING
	using namespace CosmicHotshots;

	// Test helpers belong to the player's car only (a test dummy has this component too).
	if (!IsOwnerPlayerControlled())
	{
		return;
	}

	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();

	const float StartBoostCharge = VehicleCVars::StartBoostCharge.GetValueOnGameThread();
	if (StartBoostCharge >= 0.f && !bTestBoostChargeApplied)
	{
		bTestBoostChargeApplied = true;
		SimState.DriftBoost.BoostCharge = FMath::Clamp(StartBoostCharge, 0.f, FDriftBoostState::MaxBoostCharge);
	}

	const float StartGhostTime = VehicleCVars::StartGhostTime.GetValueOnGameThread();
	if (StartGhostTime > 0.f && !bTestGhostApplied)
	{
		bTestGhostApplied = true;
		SimState.GhostTimeRemaining = StartGhostTime;
	}

	const float StartShieldTime = VehicleCVars::StartShieldTime.GetValueOnGameThread();
	if (StartShieldTime > 0.f && !bTestShieldApplied)
	{
		bTestShieldApplied = true;
		SimState.ShieldTimeRemaining = StartShieldTime;
	}

	const int32 PlayerCharacterIndex = VehicleCVars::PlayerCharacter.GetValueOnGameThread();
	if (PlayerCharacterIndex >= 0 && !bTestCharacterApplied)
	{
		bTestCharacterApplied = true;
		if (ARaceVehicle* Vehicle = Cast<ARaceVehicle>(GetOwner()))
		{
			// Set before the race started, the game mode already did this before the first physics step; do not apply it twice.
			const UCharacterDefinition* TestCharacter = Settings->FindCharacter(FString::FromInt(PlayerCharacterIndex));
			if (Vehicle->GetCharacter() != TestCharacter)
			{
				Vehicle->SetCharacter(TestCharacter);
			}
		}
	}

	// The dummy car (ch.Test.SpawnDummyAhead) is spawned by ARaceGameMode, before the first physics step.

	const float ScreenshotTime = VehicleCVars::ScreenshotTime.GetValueOnGameThread();
	if (ScreenshotTime > 0.f && !bTestScreenshotTaken && ElapsedSimTime >= ScreenshotTime)
	{
		bTestScreenshotTaken = true;
		FScreenshotRequest::RequestScreenshot(/*bInShowUI=*/true);
	}

	const float AutoQuitTime = VehicleCVars::AutoQuitTime.GetValueOnGameThread();
	if (AutoQuitTime > 0.f && ElapsedSimTime >= AutoQuitTime)
	{
		FPlatformMisc::RequestExit(false);
	}
#endif
}

void UHoverMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// A ghost (just put back on the track) blinks, so everybody sees that it cannot be hit. Display only.
	if (ARaceVehicle* Vehicle = Cast<ARaceVehicle>(GetOwner()))
	{
		const bool bShown = !SimState.bGhost || FMath::Fmod(GetWorld()->GetTimeSeconds(), GhostBlinkPeriod) < GhostBlinkPeriod * 0.5;
		Vehicle->SetVisualShown(bShown);
		Vehicle->SetShieldShown(SimState.IsShielded());

		// The spin of an item hit: the mesh turns fast at first and settles into the car's real heading.
		// What hit the car decides how it is shown (EHitReaction): a spin, hops on the spot, or a nose that swings.
		float SpinYaw = 0.f;
		float HitLift = 0.f;
		float HitRoll = 0.f;
		if (SimState.SpinTimeRemaining > 0.f && SimState.SpinDuration > 0.f)
		{
			const float Left = SimState.SpinTimeRemaining / SimState.SpinDuration;
			const float Done = 1.f - Left;
			if (SimState.HitReaction == static_cast<uint8>(EHitReaction::Bounce) && Tuning)
			{
				// Catapulted up (fastest at the start), a fast fall (fastest at the ground), one more quick small
				// hop, then it stands where it started. In seconds, squeezed together when the time without
				// control is shorter than the whole sequence.
				const float Sequence = Tuning->HitBounceRiseTime + Tuning->HitBounceFallTime + Tuning->HitBounceSecondTime;
				const float Squeeze = FMath::Min(SimState.SpinDuration / FMath::Max(Sequence, UE_KINDA_SMALL_NUMBER), 1.f);
				const float Rise = Tuning->HitBounceRiseTime * Squeeze;
				const float Fall = Tuning->HitBounceFallTime * Squeeze;
				const float Second = Tuning->HitBounceSecondTime * Squeeze;
				const float Elapsed = Done * SimState.SpinDuration;
				if (Elapsed < Rise)
				{
					const float ToTop = 1.f - Elapsed / Rise;
					HitLift = Tuning->HitBounceHeight * (1.f - ToTop * ToTop);
				}
				else if (Elapsed < Rise + Fall)
				{
					const float Fallen = (Elapsed - Rise) / Fall;
					HitLift = Tuning->HitBounceHeight * (1.f - Fallen * Fallen);
				}
				else if (Elapsed < Rise + Fall + Second)
				{
					// Up and down again on one arc.
					const float Hop = (Elapsed - Rise - Fall) / Second;
					HitLift = Tuning->HitBounceSecondHeight * 4.f * Hop * (1.f - Hop);
				}
			}
			else if (SimState.HitReaction == static_cast<uint8>(EHitReaction::Swing) && Tuning)
			{
				// To the side the hit turned it first, then back and forth, dying away to straight.
				SpinYaw = FMath::Sign(SimState.SpinYawTotal) * Tuning->HitSwingAngle * Left * FMath::Sin(Done * Tuning->HitSwingCount * UE_TWO_PI);
			}
			else
			{
				SpinYaw = SimState.SpinYawTotal * (1.f - Left * Left);
			}
		}
		if (Tuning)
		{
			// Timeless Speed has hold of the car: its nose swings left and right.
			SpinYaw += Tuning->HitSwingAngle * SimState.NoseSwing;
		}
		Vehicle->SetVisualRotation(FRotator(0.f, SpinYaw, HitRoll));
		Vehicle->SetVisualLift(HitLift);

		// Aim lines while the car's player holds an item fired straight ahead, and its beam for a moment after it was used.
		const ARaceGameState* RaceState = GetWorld()->GetGameState<ARaceGameState>();
		const FItemSlot HeldSlot = RaceState && RaceState->GetItemSystem() ? RaceState->GetItemSystem()->GetSlot(Vehicle) : FItemSlot();
		float AimRange = 0.f;
		float AimHalfWidth = 0.f;
		const bool bAimItem = HeldSlot.State == EItemSlotState::Ready && HeldSlot.Item && HeldSlot.Item->GetAimIndicator(AimRange, AimHalfWidth);

		// A projectile chasing this car: the red X on its back, smaller as the projectile closes in.
		float ChaseGapShare = 1.f;
		const bool bChased = RaceState && RaceState->GetItemSystem() && RaceState->GetItemSystem()->GetChase(Vehicle, ChaseGapShare);
		Vehicle->SetChaseMarker(bChased, ChaseGapShare);

		// Malware race: the warning sign above the car that carries the Malware.
		const FRacerStanding* MalwareStanding = RaceState ? RaceState->FindStanding(Vehicle) : nullptr;
		Vehicle->SetMalwareMarker(MalwareStanding && MalwareStanding->bMalware && !MalwareStanding->bFinished);
		if (bAimItem)
		{
			ShownAimRange = AimRange;
			ShownAimHalfWidth = AimHalfWidth;
		}
		else if (bHeldAimItem && HeldSlot.State == EItemSlotState::Empty)
		{
			AimFiredRemaining = AimFiredShowTime;
		}
		bHeldAimItem = bAimItem;
		AimFiredRemaining = FMath::Max(AimFiredRemaining - DeltaTime, 0.f);
		Vehicle->SetAimLines(bAimItem && Vehicle->IsPlayerControlled(), AimFiredRemaining > 0.f, ShownAimRange, ShownAimHalfWidth);
	}

#if !UE_BUILD_SHIPPING
	// Run here, in the normal game tick: spawning actors or quitting from inside the physics step is not allowed.
	RunTestHelpers();

	if (CosmicHotshots::VehicleCVars::DebugDraw.GetValueOnGameThread() != 0)
	{
		DrawDebug();
	}
#endif
}

void UHoverMovementComponent::DrawDebug() const
{
#if !UE_BUILD_SHIPPING
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FString Compressions;
	for (const FHoverPointState& Point : SimState.Points)
	{
		const FColor Color = !Point.bOverGround ? FColor::Red : (Point.Compression > 0.f ? FColor::Green : FColor::Yellow);
		DrawDebugLine(World, Point.WorldPosition, Point.TraceEnd, Color);
		DrawDebugPoint(World, Point.WorldPosition, DebugPointSize, Color);
		Compressions += FString::Printf(TEXT(" %.1f"), Point.Compression);
	}

	// Close-pass sweeps: grey = no wall in reach, green = wall in reach, red = touching / locked out.
	for (const FWallProbeState& Probe : SimState.WallProbes)
	{
		const bool bLocked = SimState.DriftBoost.ClosePassLockoutRemaining > 0.f;
		const FColor Color = Probe.Clearance < 0.f ? FColor::Silver : (bLocked ? FColor::Red : FColor::Green);
		DrawDebugLine(World, Probe.Start, Probe.End, Color);
	}

	if (GEngine)
	{
		const FString Text = FString::Printf(
			TEXT("%s\nSpeed: %.0f km/h   Sideways: %.0f cm/s   Slip angle: %.1f deg\nTurn rate: %.0f deg/s\nInput: throttle %.2f  brake %.2f  steer %.2f  drift %s  boost %d\nDrift: %s   Boost meter: %.0f%%   Boosting: %s\nWall gap: %.0f cm   Close pass: %s\nHeight: %.1f cm   Grounded: %s (%d points)\nCompression (cm):%s\nPhysics step: %.2f ms"),
			*GetNameSafe(GetOwner()),
			SimState.ForwardSpeed * CmPerSecondToKmh, SimState.LateralSpeed, SimState.SlipAngle,
			SimState.YawRate,
			Input.Throttle, Input.Brake, Input.Steer, Input.bDriftLeft ? TEXT("L") : (Input.bDriftRight ? TEXT("R") : TEXT("-")), Input.bBoost ? 1 : 0,
			SimState.DriftBoost.IsOversliding() ? TEXT("LOST CONTROL") : !SimState.DriftBoost.bDrifting ? TEXT("no") : (SimState.DriftBoost.DriftDirection > 0.f ? TEXT("RIGHT") : TEXT("LEFT")),
			SimState.DriftBoost.BoostCharge * 100.f, SimState.DriftBoost.bBoosting ? TEXT("yes") : TEXT("no"),
			SimState.WallClearance,
			SimState.DriftBoost.bClosePassCharging ? TEXT("CHARGING") : (SimState.DriftBoost.ClosePassLockoutRemaining > 0.f ? TEXT("locked (wall contact)") : TEXT("no")),
			SimState.AverageHeight,
			SimState.bGrounded ? TEXT("yes") : TEXT("no"), SimState.PointsOverGround,
			*Compressions,
			SimState.DeltaTime * 1000.f);

		// Stable key per vehicle so the text updates in place.
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 0.f, FColor::White, Text);
	}
#endif
}
