// Character definition: one playable character and their hovercar.
// Menus, HUD and vehicles read characters from these assets; nothing is hard-coded.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Vehicle/VehicleStatModifiers.h"
#include "CharacterDefinition.generated.h"

class UActiveAbilityDefinition;
class UAIDriverStyleData;
class UPassiveDefinition;
class UStaticMesh;
class UTexture2D;
class UVehicleTuningData;

/**
 * A character's driving stats, as the levels the player sees (bars in character select). Level 3 is the base
 * car; each level above or below it is one step of UVehicleTuningData "Character Stats". Mild on purpose:
 * the stats give the characters variety, not a tier list. The four levels of a character add up to 12.
 */
USTRUCT(BlueprintType)
struct FCharacterStatLevels
{
	GENERATED_BODY()

	static constexpr int32 MinLevel = 1;
	static constexpr int32 MaxLevel = 5;
	static constexpr int32 BaseLevel = 3;

	/** Top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Speed = BaseLevel;

	/** How quickly the car gets to its top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Acceleration = BaseLevel;

	/** How easily the car takes a corner (turn rate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Handling = BaseLevel;

	/** The direct fight: how hard the car pushes a rival and how well it holds against a push. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Ram = BaseLevel;
};

UCLASS(BlueprintType)
class COSMICHOTSHOTSGAME_API UCharacterDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	FText DisplayName;

	/** Character colour: tints the placeholder hovercar now, used by HUD and menus later. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	FLinearColor Colour = FLinearColor::White;

	/** Icon for standings, character select and results. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	TSoftObjectPtr<UTexture2D> Portrait;

	/** Hovercar mesh. Empty = grey-box placeholder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hovercar")
	TSoftObjectPtr<UStaticMesh> HovercarMesh;

	/** Base tuning for this hovercar. Empty = the project default tuning. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hovercar")
	TObjectPtr<const UVehicleTuningData> BaseTuning;

	/** The character's driving stats as levels (what character select shows). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hovercar")
	FCharacterStatLevels StatLevels;

	/** Extra multipliers on top of the levels (the test characters use them; 1 for the real characters). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hovercar")
	FVehicleStatModifiers StatModifiers;

	/**
	 * What the car drives with: the levels turned into multipliers by the tuning's step sizes, times
	 * StatModifiers. "ch.Stats.Enabled 0" leaves the levels out (every character on the base car).
	 */
	FVehicleStatModifiers GetStatModifiers(const UVehicleTuningData* Tuning) const;

	/** Passive ability of this character (tunables and on/off switch). Empty = no passive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passive")
	TObjectPtr<const UPassiveDefinition> PassiveDefinition;

	/** Active ability of this character (fired with the ability button for one Energy Core segment). Empty = none designed yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Active ability")
	TObjectPtr<const UActiveAbilityDefinition> ActiveAbility;

	/**
	 * Boost a tight overtake gives this character, as a multiple of the shared amount (TightOvertakeBoost of
	 * the vehicle tuning). Meant for characters whose ability is about overtaking; 1 for everybody for now.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race Bonuses", meta = (ClampMin = "0.0"))
	float TightOvertakeBoostMultiplier = 1.f;

	/**
	 * Slipstream bonus of this character, as a multiple of the shared bonus (Slipstream values of the
	 * vehicle tuning). Meant for a character whose ability is slipstream; 1 for everybody for now.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race Bonuses", meta = (ClampMin = "0.0"))
	float SlipstreamMultiplier = 1.f;

	/** How this character drives as a computer driver (a mix of traits). Empty = the plain driver. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	TObjectPtr<const UAIDriverStyleData> AIStyle;
};
