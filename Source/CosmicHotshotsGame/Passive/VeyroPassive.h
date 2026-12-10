// Veyro's passive (slot 7, black; developer decision): boxed in.
// While Veyro is sandwiched between two cars he accelerates harder and has a higher top speed:
//  - a car close on his left AND a car close on his right, or
//  - a car close ahead AND a car close behind, both in his lane.
// The condition must hold for a short delay in both directions, so the bonus does not flicker.
// It replaces the first idea for slot 7 (drift chain, USlot7Passive, kept in the code unused).

#pragma once

#include "CoreMinimal.h"
#include "Passive/PassiveBase.h"
#include "VeyroPassive.generated.h"

UCLASS()
class COSMICHOTSHOTSGAME_API UVeyroPassiveDefinition : public UPassiveDefinition
{
	GENERATED_BODY()

public:
	virtual TSubclassOf<UPassiveBase> GetPassiveClass() const override;

	/** Acceleration and top speed multipliers while boxed in. Placeholders, tune by playtesting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro", meta = (ClampMin = "1.0"))
	float AccelerationMultiplier = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro", meta = (ClampMin = "1.0"))
	float MaxSpeedMultiplier = 1.1f;

	/** Left and right: a car counts when it is at most this far ahead or behind along the track (cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro|Side by side", meta = (ClampMin = "0.0"))
	float SideMaxAlong = 800.f;

	/** ... and at most this far to the side (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro|Side by side", meta = (ClampMin = "0.0"))
	float SideMaxLateral = 900.f;

	/** Ahead and behind: a car counts when it is at most this far ahead or behind along the track (cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro|Nose to tail", meta = (ClampMin = "0.0"))
	float LineMaxAlong = 1800.f;

	/** ... and at most this far to the side (cm): in Veyro's lane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro|Nose to tail", meta = (ClampMin = "0.0"))
	float LineMaxLateral = 350.f;

	/** A car nearer than this along the track (cm) is alongside, not ahead or behind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro|Nose to tail", meta = (ClampMin = "0.0"))
	float LineMinAlong = 250.f;

	/** Seconds the condition must hold before the bonus starts, and must be gone before it ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro", meta = (ClampMin = "0.0"))
	float ActivateDelay = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro", meta = (ClampMin = "0.0"))
	float DeactivateDelay = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro", meta = (ClampMin = "0.0"))
	float FadeIn = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veyro", meta = (ClampMin = "0.0"))
	float FadeOut = 1.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UVeyroPassive : public UPassiveBase
{
	GENERATED_BODY()

public:
	virtual void Step(const FPassiveStepContext& Context) override;
	virtual void Deactivate(FVehicleModifierStack& Modifiers) override;
	virtual FString GetDebugString() const override;
	virtual FString GetLogState() const override;

private:
	FPassiveSwitch Switch;
	/** How Veyro is boxed in right now: 0 = not, 1 = left and right, 2 = ahead and behind. */
	int32 Boxed = 0;
};
