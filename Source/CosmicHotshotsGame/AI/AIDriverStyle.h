// Driving style of a character as a computer driver (developer design): a mix of five traits, each 0..1.
// A trait moves values the driver already has, inside the limits of the race's difficulty; top speed,
// braking and the corner limit stay the difficulty's. The difficulty also says how strongly a style
// shows (UAIDifficultyData::StyleStrength). One UAIDriverStyleData asset per character, referenced by
// UCharacterDefinition::AIStyle; a character without one drives with every trait at 0 (the plain driver).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AIDriverStyle.generated.h"

USTRUCT(BlueprintType)
struct FAIDriverStyle
{
	GENERATED_BODY()

	/** Drifts gentler corners too, holds the drift, boosts out of the corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Drifter = 0.f;

	/** Goes further off its line for an item box, uses the item at once, aims at the car ahead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BoxHunter = 0.f;

	/** Middle line, more room to walls, edges and cars, rarely forces a pass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Safe = 0.f;

	/** Saves the meter for straights and (later) for short cuts over slow ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Booster = 0.f;

	/** Passes as soon as it is behind a car (and keeps boost for it), defends, takes the inside, touches more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Fighter = 0.f;

	/** Every trait times Strength, kept inside 0..1. */
	FAIDriverStyle Scaled(float Strength) const
	{
		FAIDriverStyle Out;
		Out.Drifter = FMath::Clamp(Drifter * Strength, 0.f, 1.f);
		Out.BoxHunter = FMath::Clamp(BoxHunter * Strength, 0.f, 1.f);
		Out.Safe = FMath::Clamp(Safe * Strength, 0.f, 1.f);
		Out.Booster = FMath::Clamp(Booster * Strength, 0.f, 1.f);
		Out.Fighter = FMath::Clamp(Fighter * Strength, 0.f, 1.f);
		return Out;
	}
};

UCLASS(BlueprintType)
class COSMICHOTSHOTSGAME_API UAIDriverStyleData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FAIDriverStyle Style;
};
