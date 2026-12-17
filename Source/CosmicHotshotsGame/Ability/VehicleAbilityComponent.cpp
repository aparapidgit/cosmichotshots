#include "Ability/VehicleAbilityComponent.h"

#include "CosmicHotshotsGame.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Item/ItemSystemComponent.h"
#include "Race/RaceGameState.h"
#include "Race/RaceTrackerComponent.h"
#include "Race/TrackSplineActor.h"
#include "Race/TrackSplineTable.h"
#include "Vehicle/HoverSim.h"
#include "Vehicle/RaceVehicle.h"
#include "Vehicle/VehicleModifierStack.h"

namespace
{
	TAutoConsoleVariable<float> CVarUseAbilityEvery(
		TEXT("ch.Test.UseAbilityEvery"), 0.f,
		TEXT("Test helper: the human player's ability button is pressed every this many seconds of race time. 0 = off."), ECVF_Cheat);

	/** Spread of the computer drivers' use delay over the drivers: driver id x this, wrapped into 0..1. */
	constexpr float AbilityAIDelaySpread = 0.37f;
	/** A good moment is taken after this share of the driver's use delay (its reaction time). */
	constexpr float AbilityAIReactionShare = 0.25f;

	TAutoConsoleVariable<int32> CVarAbilityRules(
		TEXT("ch.AI.AbilityRules"), 1,
		TEXT("0 = computer drivers fire their ability a little after it becomes possible, whatever the situation (the first AI pass; to compare)."), ECVF_Cheat);

	/** Modifier source of a running Shield's Ram bonus. */
	const FName ShieldSource(TEXT("Item.Shield"));
	/** Modifier source of a slow-down an item put on the car. */
	const FName ItemSlowSource(TEXT("Item.Slow"));
	const FName ItemHitSource(TEXT("Item.Hit"));

	const TCHAR* AbilityBlockText(EAbilityBlock Block)
	{
		switch (Block)
		{
		case EAbilityBlock::Cooldown: return TEXT("still running or cooling down");
		case EAbilityBlock::NoEnergy: return TEXT("not a whole segment in the meter");
		case EAbilityBlock::Condition: return TEXT("condition not met");
		default: return TEXT("");
		}
	}
}

UVehicleAbilityComponent::UVehicleAbilityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UVehicleAbilityComponent::BeginPlay()
{
	Super::BeginPlay();

	Track = ATrackSplineActor::FindTable(GetWorld());
	VehicleName = GetNameSafe(GetOwner());
}

void UVehicleAbilityComponent::SetDefinition(const UActiveAbilityDefinition* InDefinition)
{
	if (Ability && Ability->GetDefinition() == InDefinition)
	{
		return;
	}
	Ability = nullptr;
	const TSubclassOf<UActiveAbilityBase> AbilityClass = InDefinition ? InDefinition->GetAbilityClass() : nullptr;
	if (AbilityClass)
	{
		Ability = NewObject<UActiveAbilityBase>(this, AbilityClass);
		Ability->Initialize(InDefinition);
	}

	FScopeLock Lock(&HudLock);
	HudState = FAbilityHudState();
	HudState.bHasAbility = Ability != nullptr;
	HudState.DisplayName = InDefinition ? InDefinition->DisplayName : FText::GetEmpty();
}

void UVehicleAbilityComponent::QueueEffect(const FAbilityRemoteEffect& Effect)
{
	QueuedEffects.Add(Effect);
}

FAbilityHudState UVehicleAbilityComponent::GetHudState() const
{
	FScopeLock Lock(&HudLock);
	return HudState;
}

FAbilityLookState UVehicleAbilityComponent::GetLookState() const
{
	FScopeLock Lock(&HudLock);
	return LookState;
}

FVehicleZoneStep UVehicleAbilityComponent::StepAbility(float DeltaTime, float SimTime, const FVector& Location, const FVector& Velocity,
	bool bAbilityPressed, FHoverSimState& State, FVehicleModifierStack* Modifiers, int32 BoostSegments, bool& bOutLegacyPress)
{
	FVehicleZoneStep Result;
	bOutLegacyPress = false;

	FDriftBoostState& Boost = State.DriftBoost;
	const float SegmentSize = FDriftBoostState::MaxBoostCharge / FMath::Max(BoostSegments, 1);

	// --- What abilities and items asked of this car in an earlier step: start it now. (Same step = wait for the next one.)
	for (int32 Index = 0; Index < QueuedEffects.Num();)
	{
		const FAbilityRemoteEffect& Effect = QueuedEffects[Index];
		if (Effect.QueuedAtSimTime >= SimTime)
		{
			++Index;
			continue;
		}
		// What would hit the car (take boost, take control) is taken by a running shield instead, which ends.
		const bool bHostile = Effect.bHostile || Effect.BoostSegmentsDelta < 0.f || Effect.ControlLossTime > 0.f || Effect.SlowTime > 0.f;
		// A car that bounces after a hit is a ghost to everything: nothing else reaches it until it has landed (developer decision).
		if (bHostile && State.SpinTimeRemaining > 0.f && State.HitReaction == static_cast<uint8>(EHitReaction::Bounce))
		{
			UE_LOG(LogCosmicRace, Log, TEXT("EFFECT %s is bouncing: a hit passed through it"), *VehicleName);
			QueuedEffects.RemoveAt(Index);
			continue;
		}
		if (bHostile && State.AbsorbHit())
		{
			QueuedEffects.RemoveAt(Index);
			continue;
		}
		if (Effect.ShieldTime > 0.f)
		{
			State.ShieldTimeRemaining = FMath::Max(State.ShieldTimeRemaining, Effect.ShieldTime);
			++State.ShieldCount;
			if (Modifiers)
			{
				for (const EVehicleStat Stat : { EVehicleStat::RamPower, EVehicleStat::Stability })
				{
					FVehicleModifierSpec Spec;
					Spec.SourceId = ShieldSource;
					Spec.Stat = Stat;
					Spec.Value = Effect.ShieldRamMultiplier;
					Modifiers->AddOrRefresh(Spec);
				}
			}
			UE_LOG(LogCosmicRace, Log, TEXT("SHIELD %s on for up to %.1f s, ram x%.2f"), *VehicleName, Effect.ShieldTime, Effect.ShieldRamMultiplier);
		}
		if (Effect.BoostSegmentsDelta != 0.f)
		{
			const float Before = Boost.BoostCharge;
			Boost.BoostCharge = FMath::Clamp(Boost.BoostCharge + Effect.BoostSegmentsDelta * SegmentSize, 0.f, FDriftBoostState::MaxBoostCharge);
			UE_LOG(LogCosmicRace, Log, TEXT("EFFECT %s meter %.3f -> %.3f"), *VehicleName, Before, Boost.BoostCharge);
		}
		if (Effect.ControlLossTime > 0.f)
		{
			State.ControlLossTimeRemaining = FMath::Max(State.ControlLossTimeRemaining, Effect.ControlLossTime);
			// A stop (Wallmesh): the car stands still at once; no spin, no hop, no throw to the side.
			const bool bStop = Effect.Reaction == EHitReaction::Stop;
			if (Effect.SpinTurns != 0.f && !bStop)
			{
				State.SpinDuration = Effect.ControlLossTime;
				State.SpinTimeRemaining = Effect.ControlLossTime;
				State.SpinYawTotal = Effect.SpinTurns * 360.f;
				State.SpinThrustShare = Effect.SpinThrustShare;
				State.HitReaction = static_cast<uint8>(Effect.Reaction);
				++State.SpinCount;
				if (Effect.Reaction == EHitReaction::Bounce)
				{
					// Other cars pass through it while it bounces (the ghost check of the next step).
					State.GhostTimeRemaining = FMath::Max(State.GhostTimeRemaining, Effect.ControlLossTime);
				}
			}
			if (bStop)
			{
				// The stopped car is a ghost while it has no control, so the cars behind do not ram it (developer decision).
				State.GhostTimeRemaining = FMath::Max(State.GhostTimeRemaining, Effect.ControlLossTime);
			}
			Result.VelocityScale *= bStop ? 0.f : Effect.SpeedKeep;
			if (Effect.SlideSpeed != 0.f && Effect.Reaction != EHitReaction::Bounce && !bStop && Track.IsValid() && Track->IsValid() && DeltaTime > UE_SMALL_NUMBER)
			{
				// The sideways push, delivered as one step of acceleration; away from a wall that is near.
				const FTrackProjection Here = Track->Project(Location);
				const float Room = Track->GetEdgeHalfWidth(Here.Distance, Effect.SlideSpeed) - Here.LateralOffset * FMath::Sign(Effect.SlideSpeed);
				const float Slide = Room < Effect.SlideMinRoom ? -Effect.SlideSpeed : Effect.SlideSpeed;
				Result.Acceleration += Track->GetFrameAtDistance(Here.Distance).Right * (Slide / DeltaTime);
			}
			if (Modifiers && !FMath::IsNearlyEqual(Effect.SpinContactWeight, 1.f))
			{
				// Easy to push aside while it has no control.
				for (const EVehicleStat Stat : { EVehicleStat::Stability, EVehicleStat::RamPower })
				{
					FVehicleModifierSpec Spec;
					Spec.SourceId = ItemHitSource;
					Spec.Stat = Stat;
					Spec.Value = Effect.SpinContactWeight;
					Spec.Duration = Effect.ControlLossTime;
					Modifiers->AddOrRefresh(Spec);
				}
			}
			static const TCHAR* ReactionNames[] = { TEXT("spin"), TEXT("bounce"), TEXT("swing"), TEXT("stop") };
			UE_LOG(LogCosmicRace, Log, TEXT("EFFECT %s control lost for %.2f s, spin %.1f turns, speed x%.2f, slide %.0f, thrust x%.2f, shown as %s"),
				*VehicleName, Effect.ControlLossTime, Effect.SpinTurns, Effect.SpeedKeep, Effect.SlideSpeed, Effect.SpinThrustShare,
				ReactionNames[FMath::Min<int32>(static_cast<int32>(Effect.Reaction), UE_ARRAY_COUNT(ReactionNames) - 1)]);
		}
		if (Effect.SlowTime > 0.f)
		{
			if (Modifiers)
			{
				const TPair<EVehicleStat, float> Slowed[] = { { EVehicleStat::MaxSpeed, Effect.SlowMaxSpeed }, { EVehicleStat::Acceleration, Effect.SlowAcceleration } };
				for (const TPair<EVehicleStat, float>& Stat : Slowed)
				{
					FVehicleModifierSpec Spec;
					Spec.SourceId = ItemSlowSource;
					Spec.Stat = Stat.Key;
					Spec.Value = Stat.Value;
					Spec.Duration = Effect.SlowTime;
					Spec.FadeOut = Effect.SlowFadeOut;
					Modifiers->AddOrRefresh(Spec);
				}
			}
			UE_LOG(LogCosmicRace, Log, TEXT("EFFECT %s slowed for %.2f s, top speed x%.2f, acceleration x%.2f"), *VehicleName, Effect.SlowTime, Effect.SlowMaxSpeed, Effect.SlowAcceleration);
		}
		if (Effect.SwayTime > 0.f)
		{
			SwayRemaining = Effect.SwayTime;
			SwayElapsed = 0.f;
			SwayAcceleration = Effect.SwayAcceleration;
			SwayPeriod = FMath::Max(Effect.SwayPeriod, UE_KINDA_SMALL_NUMBER);
			SwayWallMargin = Effect.SwayWallMargin;
		}
		if (Effect.JetBoostTime > 0.f)
		{
			Boost.JetBoostTimeRemaining = FMath::Max(Boost.JetBoostTimeRemaining, Effect.JetBoostTime);
			Boost.bJetBoostKickPending = true;
			UE_LOG(LogCosmicRace, Log, TEXT("EFFECT %s jet boost for %.2f s"), *VehicleName, Effect.JetBoostTime);
		}
		if (Effect.bEndJetBoost && Boost.JetBoostTimeRemaining > 0.f)
		{
			Boost.JetBoostTimeRemaining = 0.f;
			UE_LOG(LogCosmicRace, Log, TEXT("EFFECT %s jet boost ended"), *VehicleName);
		}
		if (Effect.bRelocate && Track.IsValid() && Track->IsValid() && !Result.bTeleport)
		{
			// The same height above the road as now, facing along the track, speed kept.
			const FTrackFrame Here = Track->GetFrameAtDistance(Track->Project(Location).Distance);
			const FTrackFrame There = Track->GetFrameAtDistance(Effect.TrackDistance);
			Result.bTeleport = true;
			Result.TeleportLocation = There.Location + There.Right * Effect.Lateral + FVector(0.0, 0.0, Location.Z - Here.Location.Z);
			Result.TeleportRotation = FRotationMatrix::MakeFromX(There.Direction.GetSafeNormal2D()).ToQuat();
			Result.TeleportVelocity = There.Direction.GetSafeNormal2D() * Velocity.Size2D();
			UE_LOG(LogCosmicRace, Log, TEXT("ABILITY %s moved to dist=%.0f lateral=%.0f"), *VehicleName, Effect.TrackDistance, Effect.Lateral);
		}
		else if (Effect.Duration > 0.f)
		{
			FActivePull& Pull = Pulls.AddDefaulted_GetRef();
			Pull.Acceleration = Effect.Acceleration;
			Pull.bAlongTrack = Effect.bAlongTrack;
			Pull.AlongTrack = Effect.AlongTrackAcceleration;
			Pull.Remaining = Effect.Duration;
			if (Effect.bAlongTrack)
			{
				UE_LOG(LogCosmicRace, Log, TEXT("EFFECT %s pushed along the track at %.0f cm/s^2 for %.2f s"), *VehicleName, Effect.AlongTrackAcceleration, Effect.Duration);
			}
			else
			{
				// How much of it goes along the track and how much to the side (positive = ahead, to the right).
				float Along = 0.f;
				float Side = 0.f;
				if (Track.IsValid() && Track->IsValid())
				{
					const FTrackFrame Here = Track->GetFrameAtDistance(Track->Project(Location).Distance);
					Along = FVector::DotProduct(Effect.Acceleration, Here.Direction.GetSafeNormal2D());
					Side = FVector::DotProduct(Effect.Acceleration, Here.Right.GetSafeNormal2D());
				}
				UE_LOG(LogCosmicRace, Log, TEXT("EFFECT %s pushed at %.0f cm/s^2 (along %.0f, side %.0f) for %.2f s"), *VehicleName, Effect.Acceleration.Size(), Along, Side, Effect.Duration);
			}
		}
		// A ghost for a while (the next step's ghost check switches the car-car contacts off).
		State.GhostTimeRemaining = FMath::Max(State.GhostTimeRemaining, Effect.GhostTime);
		QueuedEffects.RemoveAt(Index);
	}
	State.SpinTimeRemaining = FMath::Max(State.SpinTimeRemaining - DeltaTime, 0.f);

	// The shield runs out by itself, or ended since the last step because it took a hit (impact, zone, item).
	State.ShieldTimeRemaining = FMath::Max(State.ShieldTimeRemaining - DeltaTime, 0.f);
	if (bShieldWasOn && !State.IsShielded())
	{
		if (Modifiers)
		{
			Modifiers->Remove(ShieldSource, 0.f);
		}
		UE_LOG(LogCosmicRace, Log, TEXT("SHIELD %s off (%s)"), *VehicleName,
			State.ShieldAbsorbCount != SeenShieldAbsorbs ? TEXT("absorbed a hit") : TEXT("time ran out"));
	}
	bShieldWasOn = State.IsShielded();
	SeenShieldAbsorbs = State.ShieldAbsorbCount;

	// A sway (Timeless Speed): the car's NOSE swings left and right by itself, one swing there and back every
	// SwayPeriod; the car is not pushed across the track any more (developer decision, 2026-12-17). The swing
	// comes on and dies away over a quarter of a period. Display only: the state carries it to the game thread.
	if (SwayRemaining > 0.f)
	{
		const float Fade = SwayPeriod * 0.25f;
		const float Strength = FMath::Clamp(FMath::Min(SwayElapsed, SwayRemaining) / Fade, 0.f, 1.f);
		State.NoseSwing = Strength * FMath::Sin(UE_TWO_PI * SwayElapsed / SwayPeriod);
		SwayElapsed += DeltaTime;
		SwayRemaining -= DeltaTime;
		if (SwayRemaining <= 0.f)
		{
			State.NoseSwing = 0.f;
		}
	}

	for (int32 Index = Pulls.Num() - 1; Index >= 0; --Index)
	{
		if (!Pulls[Index].bAlongTrack)
		{
			Result.Acceleration += Pulls[Index].Acceleration;
		}
		else if (Track.IsValid() && Track->IsValid())
		{
			Result.Acceleration += Track->GetFrameAtDistance(Track->Project(Location).Distance).Direction.GetSafeNormal2D() * Pulls[Index].AlongTrack;
		}
		Pulls[Index].Remaining -= DeltaTime;
		if (Pulls[Index].Remaining <= 0.f)
		{
			Pulls.RemoveAt(Index);
		}
	}

	State.AbilityChaseRacerId = INDEX_NONE;

	// --- This car's own ability.
	if (!Ability)
	{
		// No ability designed for this character: the old placeholder (the physics spends a segment).
		bOutLegacyPress = bAbilityPressed;
		return Result;
	}

	if (!Tracker.IsValid())
	{
		const ARaceGameState* RaceState = GetWorld() ? GetWorld()->GetGameState<ARaceGameState>() : nullptr;
		Tracker = RaceState ? RaceState->GetTracker() : nullptr;
		ItemSystem = RaceState ? RaceState->GetItemSystem() : nullptr;
	}
	URaceTrackerComponent* RaceTracker = Tracker.Get();
	if (RaceTracker && RacerId == INDEX_NONE)
	{
		RacerId = RaceTracker->FindRacerId(Cast<ARaceVehicle>(GetOwner()));
	}
	const FRaceStepView* Race = RaceTracker ? &RaceTracker->GetViewForStep(SimTime) : nullptr;

	const UActiveAbilityDefinition* Def = Ability->GetDefinition();
	ActiveRemaining = FMath::Max(ActiveRemaining - DeltaTime, 0.f);
	if (ActiveRemaining <= 0.f)
	{
		CooldownRemaining = FMath::Max(CooldownRemaining - DeltaTime, 0.f);
	}

	const bool bEnoughEnergy = Boost.BoostCharge >= SegmentSize - UE_KINDA_SMALL_NUMBER;

	// The ability needs a race it is part of (its place, its rivals).
	const bool bInRace = Race && Race->Racers.IsValidIndex(RacerId) && Race->Racers[RacerId].bInRace
		&& Race->Racers[RacerId].bStarted && !Race->Racers[RacerId].bFinished && Track.IsValid() && Track->IsValid() && Modifiers;
	FAbilityContext Context;
	Context.Race = Race;
	Context.RacerId = RacerId;
	Context.SimTime = SimTime;
	Context.Modifiers = Modifiers;
	Context.Tracker = RaceTracker;
	Context.Track = Track.Get();
	Context.Items = ItemSystem.Get();
	Context.bDrifting = Boost.bDrifting;
	// An ability that does something for as long as it lasts (it may end itself early).
	if (bInRace && ActiveRemaining > 0.f && !Ability->StepActive(Context, DeltaTime))
	{
		ActiveRemaining = 0.f;
		UE_LOG(LogCosmicRace, Log, TEXT("ABILITY %s t=%.4f %s ended early"), *VehicleName, Race->RaceTime, *Def->GetName());
	}
	// For the car's computer driver: whom the running ability wants driven into.
	State.AbilityChaseRacerId = bInRace && ActiveRemaining > 0.f ? Ability->GetAIChaseTarget() : INDEX_NONE;
	const bool bConditionMet = bInRace && Ability->CanActivate(Context);
	const bool bOffCooldown = ActiveRemaining <= 0.f && CooldownRemaining <= 0.f;
	const bool bCanFire = bOffCooldown && bEnoughEnergy && bConditionMet;

	bool bPress = bAbilityPressed;
	bool bAIFiredInGoodMoment = false;
	if (bInRace)
	{
		const bool bHuman = Race->Racers[RacerId].bHuman;
#if !UE_BUILD_SHIPPING
		// Test helper: press the human's button at fixed race times.
		const float TestEvery = CVarUseAbilityEvery.GetValueOnAnyThread();
		if (bHuman && TestEvery > 0.f)
		{
			if (NextTestPress <= 0.0)
			{
				NextTestPress = TestEvery;
			}
			if (Race->RaceTime >= NextTestPress)
			{
				NextTestPress += TestEvery;
				bPress = true;
			}
		}
#endif
		// Computer drivers: take a good moment (the ability says when a segment buys something) after a short
		// reaction time; a driver that has waited longer than its patience fires anyway.
		if (!bHuman)
		{
			const float Delay = FMath::Lerp(Def->AIUseDelayMin, Def->AIUseDelayMax, FMath::Frac(RacerId * AbilityAIDelaySpread));
			const bool bWorth = bCanFire && Ability->IsWorthUsing(Context);
			AIPossibleTime = bCanFire ? AIPossibleTime + DeltaTime : 0.f;
			AIReadyTime = bWorth ? AIReadyTime + DeltaTime : 0.f;
			const bool bRules = CVarAbilityRules.GetValueOnAnyThread() != 0;
			const bool bGoodMoment = bRules && bWorth && AIReadyTime >= Delay * AbilityAIReactionShare;
			// Without the rules (ch.AI.AbilityRules 0): the first AI pass, fire a little after it became possible.
			const bool bImpatient = bCanFire && AIPossibleTime >= Delay + (bRules ? AIPatience : 0.f);
			bPress = bGoodMoment || bImpatient;
			bAIFiredInGoodMoment = bWorth;
		}
	}

	if (bPress)
	{
		const EAbilityBlock Block = !bOffCooldown ? EAbilityBlock::Cooldown : !bEnoughEnergy ? EAbilityBlock::NoEnergy
			: !bConditionMet ? EAbilityBlock::Condition : EAbilityBlock::None;
		const double RaceTime = Race ? Race->RaceTime : 0.0;
		if (Block == EAbilityBlock::None)
		{
			// It fires: only now is the segment spent.
			const float Before = Boost.BoostCharge;
			Boost.BoostCharge = FMath::Max(Boost.BoostCharge - SegmentSize, 0.f);
			Ability->Activate(Context);
			ActiveRemaining = Def->ActiveTime;
			CooldownRemaining = Def->Cooldown;
			AIReadyTime = 0.f;
			AIPossibleTime = 0.f;
			const bool bComputerDriver = bInRace && !Race->Racers[RacerId].bHuman;
			UE_LOG(LogCosmicRace, Log, TEXT("ABILITY %s t=%.4f %s fired, meter %.3f -> %.3f%s"),
				*VehicleName, RaceTime, *Def->GetName(), Before, Boost.BoostCharge,
				!bComputerDriver ? TEXT("") : bAIFiredInGoodMoment ? TEXT("  (ai: good moment)") : TEXT("  (ai: out of patience)"));
		}
		else
		{
			UE_LOG(LogCosmicRace, Log, TEXT("ABILITY %s t=%.4f %s not fired (%s), meter %.3f kept"),
				*VehicleName, RaceTime, *Def->GetName(), AbilityBlockText(Block), Boost.BoostCharge);
		}
	}

	// What there is to see: the ability's places on the track, as places in the world at the car's height above the road.
	FAbilityLook Look;
	Ability->FillLook(Look, ActiveRemaining > 0.f);
	FAbilityLookState NewLook;
	NewLook.PulseCount = Look.PulseCount;
	NewLook.PulseRange = Look.PulseRange;
	NewLook.StrikeCount = Look.StrikeCount;
	NewLook.StruckMask = Look.StruckMask;
	NewLook.ThreadCount = Look.ThreadCount;
	NewLook.ThreadRacer = Look.ThreadRacer;
	NewLook.GlitchCount = Look.GlitchCount;
	NewLook.bGlow = Look.bGlow;
	if (Look.ClonePlaces.Num() + Look.GlitchPlaces.Num() > 0 && Track.IsValid() && Track->IsValid())
	{
		const double Height = Location.Z - Track->GetFrameAtDistance(Track->Project(Location).Distance).Location.Z;
		const auto ToWorld = [this, Height](const FVector2f& Place)
		{
			const FTrackFrame Frame = Track->GetFrameAtDistance(Track->WrapDistance(Place.X));
			return FTransform(FRotationMatrix::MakeFromX(Frame.Direction.GetSafeNormal2D()).ToQuat(),
				Frame.Location + Frame.Right * Place.Y + FVector(0.0, 0.0, Height));
		};
		for (const FVector2f& Place : Look.ClonePlaces)
		{
			NewLook.Clones.Add(ToWorld(Place));
		}
		for (const FVector2f& Place : Look.GlitchPlaces)
		{
			NewLook.GlitchPlaces.Add(ToWorld(Place));
		}
	}

	{
		FScopeLock Lock(&HudLock);
		LookState = MoveTemp(NewLook);
		HudState.ActiveRemaining = ActiveRemaining;
		HudState.CooldownRemaining = CooldownRemaining;
		HudState.CooldownTotal = Def->Cooldown;
		HudState.bEnoughEnergy = bEnoughEnergy;
		HudState.bConditionMet = bConditionMet;
	}
	return Result;
}
