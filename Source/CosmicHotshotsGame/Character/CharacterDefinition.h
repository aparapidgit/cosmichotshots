// Character definition: one playable character and their hovercar.
// Menus, HUD and vehicles read characters from these assets; nothing is hard-coded.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Vehicle/VehicleStatModifiers.h"
#include "CharacterDefinition.generated.h"

class UActiveAbilityDefinition;
class UAIDriverStyleData;
class UAnimSequence;
class UBlendSpace;
class UPassiveDefinition;
class USkeletalMesh;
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

/** One bone of a pose given by hand: how far the bone is turned from where the model's own pose has it. */
USTRUCT(BlueprintType)
struct FCharacterPoseBone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pose")
	FName Bone;

	/**
	 * The turn in the body's own frame (X forward, Y right, Z up), on top of what the bone's parents already did:
	 * positive pitch lifts a hanging limb forward, positive yaw swings a limb that points forward to the right.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pose")
	FRotator Turn = FRotator::ZeroRotator;
};

/**
 * The character's own body (a rigged model): on foot in the Adventure hub and seated in the hovercar in a race.
 * Display only. A character without a model (Mesh empty) keeps the placeholders: the hub's cylinder, no driver.
 */
USTRUCT(BlueprintType)
struct FCharacterBodyLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** How tall the character stands (cm); the model is scaled to it. 0 = the model's own size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "0", Units = "cm"))
	float Height = 180.f;

	/** Turns the model so that it faces the game's forward (a model that faces +Y needs -90). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (Units = "deg"))
	float MeshYaw = -90.f;

	/** On foot: idle, walk and run by speed (the axis is the speed in cm/s at which each animation's feet do not slide). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|On foot")
	TSoftObjectPtr<UBlendSpace> OnFootBlendSpace;

	/** The top of the blend space's speed axis (cm/s). Faster than this the run is played faster instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|On foot", meta = (ClampMin = "1", Units = "cm/s"))
	float BlendSpaceTopSpeed = 500.f;

	/** The run is never played faster than this; above it the feet slide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|On foot", meta = (ClampMin = "1"))
	float MaxPlayRate = 1.45f;

	/** On foot: played once when the character leaves the ground upwards. Empty = the blend space goes on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|On foot")
	TSoftObjectPtr<UAnimSequence> JumpAnimation;

	/** On foot: looped while the character is in the air after the jump animation (or falls without a jump). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|On foot")
	TSoftObjectPtr<UAnimSequence> FallAnimation;

	/** On foot: played once on landing, when the character lands slower than LandMaxSpeed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|On foot")
	TSoftObjectPtr<UAnimSequence> LandAnimation;

	/** A character that lands faster than this over the ground (cm/s) runs on at once, without the landing animation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|On foot", meta = (ClampMin = "0", Units = "cm/s"))
	float LandMaxSpeed = 150.f;

	/** Seconds over which the pose on the ground blends into the jump (short: the jump must answer the button). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|On foot", meta = (ClampMin = "0", Units = "s"))
	float JumpBlendTime = 0.1f;

	/** Seconds over which the jump blends into the fall loop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|On foot", meta = (ClampMin = "0", Units = "s"))
	float FallBlendTime = 0.25f;

	/** Seconds over which the pose in the air blends into the landing, or into walking and running on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|On foot", meta = (ClampMin = "0", Units = "s"))
	float LandBlendTime = 0.15f;

	/** Seated in the car: an animation to loop. Empty = the pose given by hand below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Seated")
	TSoftObjectPtr<UAnimSequence> SeatedAnimation;

	/** Seated in the car without an animation: the bones to turn, a parent before its children. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Seated")
	TArray<FCharacterPoseBone> SeatedPose;

	/** The bone that is put on the seat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Seated")
	FName SeatBone = TEXT("pelvis");

	/** Where the seat is on the placeholder car, from the middle of its top face (cm; X forward, Z up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Seated")
	FVector SeatOffset = FVector(-40.0, 0.0, -25.0);

	/** Size of the seated body against the standing one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Seated", meta = (ClampMin = "0.1"))
	float SeatScale = 1.f;

	/** Scale that brings the model to Height. */
	float GetModelScale(const USkeletalMesh& Model) const;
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

	/** Length of the hovercar on the track (cm): the mesh is scaled evenly until its longest side is this long. 0 = the mesh's own size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hovercar", meta = (ClampMin = "0", Units = "cm"))
	float HovercarLength = 0.f;

	/** Turn of the hovercar mesh about its up axis (degrees), so that its nose points the way the car drives. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hovercar", meta = (Units = "deg"))
	float HovercarYaw = 0.f;

	/** Where the mesh's own origin goes, in cm from the middle of the car's body, in the car's directions (X forward, Z up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hovercar")
	FVector HovercarOffset = FVector::ZeroVector;

	/**
	 * Size of this hovercar's collision body (length, width, height in cm), centred on the car's body: the model's
	 * bounding box along and across, the height of its bodywork. Any side 0 = the shared body of the vehicle tuning
	 * (UVehicleTuningData::BodySize). The hover points and the car's width for drivers and close passes follow it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hovercar", meta = (ClampMin = "0"))
	FVector HovercarHullSize = FVector::ZeroVector;

	/** The driver's seat on this hovercar, in cm from the middle of the car's body; the body's own seat offset is added to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hovercar")
	FVector HovercarSeat = FVector::ZeroVector;

	/** The character's own body: on foot in the hub, seated in the car. No model = placeholders. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	FCharacterBodyLook Body;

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
