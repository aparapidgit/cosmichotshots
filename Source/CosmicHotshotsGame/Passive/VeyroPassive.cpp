#include "Passive/VeyroPassive.h"

#include "Race/RaceTrackerComponent.h"
#include "Race/TrackSplineTable.h"
#include "Vehicle/VehicleModifierStack.h"

namespace
{
	// Named after the character ASSET (DA_Character_Slot7): the HUD finds a running passive by that name.
	const FName VeyroSource(TEXT("Passive.Slot7"));
}

TSubclassOf<UPassiveBase> UVeyroPassiveDefinition::GetPassiveClass() const
{
	return UVeyroPassive::StaticClass();
}

void UVeyroPassive::Step(const FPassiveStepContext& Context)
{
	const UVeyroPassiveDefinition* Tuning = CastChecked<UVeyroPassiveDefinition>(Definition);

	// Where the other cars are around this one, by the race view of the previous step.
	bool bLeft = false;
	bool bRight = false;
	bool bAhead = false;
	bool bBehind = false;
	const FTrackSplineTable* Track = Context.Tracker ? Context.Tracker->GetTrack().Get() : nullptr;
	if (Track && Track->IsValid() && Context.Race && Context.Race->Racers.IsValidIndex(Context.RacerId))
	{
		const FRaceStepRacer& Self = Context.Race->Racers[Context.RacerId];
		if (Self.bInRace && Self.bStarted && !Self.bFinished)
		{
			for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
			{
				const FRaceStepRacer& Other = Context.Race->Racers[OtherId];
				if (OtherId == Context.RacerId || !Other.bInRace || Other.bFinished)
				{
					continue;
				}
				const float Along = Track->WrappedDelta(Self.TrackDistance, Other.TrackDistance);
				const float Side = Other.LateralOffset - Self.LateralOffset;
				if (FMath::Abs(Along) <= Tuning->SideMaxAlong && FMath::Abs(Side) <= Tuning->SideMaxLateral && FMath::Abs(Side) > Tuning->LineMaxLateral)
				{
					(Side > 0.f ? bRight : bLeft) = true;
				}
				if (FMath::Abs(Along) >= Tuning->LineMinAlong && FMath::Abs(Along) <= Tuning->LineMaxAlong && FMath::Abs(Side) <= Tuning->LineMaxLateral)
				{
					(Along > 0.f ? bAhead : bBehind) = true;
				}
			}
		}
	}
	Boxed = bLeft && bRight ? 1 : bAhead && bBehind ? 2 : 0;

	if (!Switch.Update(Boxed != 0, Context.DeltaTime, Tuning->ActivateDelay, Tuning->DeactivateDelay))
	{
		return;
	}
	if (!Switch.bOn)
	{
		Context.Modifiers->Remove(VeyroSource, Tuning->FadeOut);
		return;
	}
	FVehicleModifierSpec Spec;
	Spec.SourceId = VeyroSource;
	Spec.FadeIn = Tuning->FadeIn;
	Spec.FadeOut = Tuning->FadeOut;
	Spec.Stat = EVehicleStat::Acceleration;
	Spec.Value = Tuning->AccelerationMultiplier;
	Context.Modifiers->AddOrRefresh(Spec);
	Spec.Stat = EVehicleStat::MaxSpeed;
	Spec.Value = Tuning->MaxSpeedMultiplier;
	Context.Modifiers->AddOrRefresh(Spec);
}

void UVeyroPassive::Deactivate(FVehicleModifierStack& Modifiers)
{
	Switch.Reset();
	Boxed = 0;
	Modifiers.Remove(VeyroSource);
}

FString UVeyroPassive::GetDebugString() const
{
	return FString::Printf(TEXT("Veyro boxed in: %s"), Switch.bOn ? TEXT("ACTIVE") : TEXT("off"));
}

FString UVeyroPassive::GetLogState() const
{
	return FString::Printf(TEXT("Veyro active=%d"), Switch.bOn ? 1 : 0);
}
