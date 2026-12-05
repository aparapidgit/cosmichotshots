#include "Character/CharacterDefinition.h"

#include "HAL/IConsoleManager.h"
#include "Vehicle/VehicleTuningData.h"

namespace
{
	TAutoConsoleVariable<int32> CVarStatsEnabled(
		TEXT("ch.Stats.Enabled"), 1,
		TEXT("0 = every character drives the base car: the driving stat levels (Speed, Acceleration, Handling, Ram) are left out, to compare. Read when a car gets its character."), ECVF_Cheat);

	/** Multiplier of a stat at a level: 1 at the base level, one step more or less per level. */
	float LevelMultiplier(int32 Level, float Step)
	{
		const int32 Clamped = FMath::Clamp(Level, FCharacterStatLevels::MinLevel, FCharacterStatLevels::MaxLevel);
		return 1.f + static_cast<float>(Clamped - FCharacterStatLevels::BaseLevel) * Step;
	}
}

FVehicleStatModifiers UCharacterDefinition::GetStatModifiers(const UVehicleTuningData* Tuning) const
{
	FVehicleStatModifiers Out = StatModifiers;
	if (!Tuning || CVarStatsEnabled.GetValueOnAnyThread() == 0)
	{
		return Out;
	}
	Out.MaxSpeed *= LevelMultiplier(StatLevels.Speed, Tuning->StatSpeedStep);
	Out.Acceleration *= LevelMultiplier(StatLevels.Acceleration, Tuning->StatAccelerationStep);
	Out.Steering *= LevelMultiplier(StatLevels.Handling, Tuning->StatHandlingStep);
	// Ram is both sides of a direct fight: the push the car gives and how well it holds against one.
	const float Ram = LevelMultiplier(StatLevels.Ram, Tuning->StatRamStep);
	Out.RamPower *= Ram;
	Out.Stability *= Ram;
	return Out;
}
