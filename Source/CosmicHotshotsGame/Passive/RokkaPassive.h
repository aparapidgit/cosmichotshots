// Rokka's passive (slot 8, pink; developer decision): a car that touches Rokka is slowed a little
// for a moment. The contact is any car-car contact of the fixed physics step (the pairs the race
// tracker took from UVehicleContactSubsystem after the previous step), so it is the same at every
// frame rate; a ghost (a car just put back on the track) touches nobody. The same rival is not
// slowed again before the cooldown has run out.
// It replaces the first idea for slot 8 (defending the lead, USlot8Passive, kept in the code unused).

#pragma once

#include "CoreMinimal.h"
#include "Passive/PassiveBase.h"
#include "RokkaPassive.generated.h"

UCLASS()
class COSMICHOTSHOTSGAME_API URokkaPassiveDefinition : public UPassiveDefinition
{
	GENERATED_BODY()

public:
	virtual TSubclassOf<UPassiveBase> GetPassiveClass() const override;

	/** Top speed and acceleration multipliers on the car that touched her. Placeholders, tune by playtesting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rokka", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float VictimMaxSpeedMultiplier = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rokka", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float VictimAccelerationMultiplier = 0.8f;

	/** Seconds at full effect, then FadeOut seconds to wear off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rokka", meta = (ClampMin = "0.0"))
	float Duration = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rokka", meta = (ClampMin = "0.0"))
	float FadeIn = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rokka", meta = (ClampMin = "0.0"))
	float FadeOut = 0.5f;

	/** Seconds before the same rival is slowed again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rokka", meta = (ClampMin = "0.0"))
	float RivalCooldown = 3.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API URokkaPassive : public UPassiveBase
{
	GENERATED_BODY()

public:
	virtual void Step(const FPassiveStepContext& Context) override;
	virtual void Deactivate(FVehicleModifierStack& Modifiers) override;
	virtual FString GetDebugString() const override;
	virtual FString GetLogState() const override;

private:
	/** Seconds left before each rival (by driver id) can be slowed again. */
	TArray<float> Cooldowns;
	int32 TriggerCount = 0;
	/** Seconds since the last rival was slowed; negative = never. */
	float TimeSinceTrigger = -1.f;
};
