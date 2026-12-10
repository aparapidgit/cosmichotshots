#include "Passive/RokkaPassive.h"

#include "Race/RaceTrackerComponent.h"
#include "Vehicle/VehicleModifierStack.h"

namespace
{
	// Named after the character ASSET (DA_Character_Slot8), as the HUD expects of a passive's modifiers.
	const FName RokkaSource(TEXT("Passive.Slot8"));
}

TSubclassOf<UPassiveBase> URokkaPassiveDefinition::GetPassiveClass() const
{
	return URokkaPassive::StaticClass();
}

void URokkaPassive::Step(const FPassiveStepContext& Context)
{
	const URokkaPassiveDefinition* Tuning = CastChecked<URokkaPassiveDefinition>(Definition);
	for (float& Cooldown : Cooldowns)
	{
		Cooldown = FMath::Max(Cooldown - Context.DeltaTime, 0.f);
	}
	if (TimeSinceTrigger >= 0.f)
	{
		TimeSinceTrigger += Context.DeltaTime;
	}
	if (!Context.Race || !Context.Race->Racers.IsValidIndex(Context.RacerId))
	{
		return;
	}
	const FRaceStepRacer& Self = Context.Race->Racers[Context.RacerId];
	if (!Self.bInRace || !Self.bStarted || Self.bFinished)
	{
		return;
	}
	Cooldowns.SetNumZeroed(Context.Race->Racers.Num());

	for (const FIntPoint& Pair : Context.Race->ContactPairs)
	{
		const int32 OtherId = Pair.X == Context.RacerId ? Pair.Y : Pair.Y == Context.RacerId ? Pair.X : INDEX_NONE;
		if (!Context.Race->Racers.IsValidIndex(OtherId) || Context.Race->Racers[OtherId].bFinished || Cooldowns[OtherId] > 0.f)
		{
			continue;
		}
		FVehicleModifierSpec Spec;
		Spec.SourceId = RokkaSource;
		Spec.Duration = Tuning->Duration;
		Spec.FadeIn = Tuning->FadeIn;
		Spec.FadeOut = Tuning->FadeOut;
		Spec.Stat = EVehicleStat::MaxSpeed;
		Spec.Value = Tuning->VictimMaxSpeedMultiplier;
		if (!Context.QueueModifierOn(OtherId, Spec))
		{
			continue;
		}
		Spec.Stat = EVehicleStat::Acceleration;
		Spec.Value = Tuning->VictimAccelerationMultiplier;
		Context.QueueModifierOn(OtherId, Spec);
		Cooldowns[OtherId] = Tuning->RivalCooldown;
		++TriggerCount;
		TimeSinceTrigger = 0.f;
	}
}

void URokkaPassive::Deactivate(FVehicleModifierStack& Modifiers)
{
	// What she already put on other cars runs out by itself.
	Cooldowns.Reset();
	TimeSinceTrigger = -1.f;
}

FString URokkaPassive::GetDebugString() const
{
	const URokkaPassiveDefinition* Tuning = CastChecked<URokkaPassiveDefinition>(Definition);
	const bool bRecent = TimeSinceTrigger >= 0.f && TimeSinceTrigger <= Tuning->Duration + Tuning->FadeOut;
	return FString::Printf(TEXT("Rokka touch: %s (slowed %d)"), bRecent ? TEXT("ACTIVE") : TEXT("waiting"), TriggerCount);
}

FString URokkaPassive::GetLogState() const
{
	return FString::Printf(TEXT("Rokka slowed=%d"), TriggerCount);
}
