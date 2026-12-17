// Race vehicle: one rigid body hovercar. It does not know whether a human or an
// AI drives it; drivers only call SetInput().

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Vehicle/VehicleImpactComponent.h"
#include "Vehicle/VehicleInputState.h"
#include "RaceVehicle.generated.h"

class UCharacterDefinition;
class UHoverMovementComponent;
class UMaterialInstanceDynamic;
class UPhysicalMaterial;
class URaceCameraComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UVehicleHullComponent;
class UVehicleModifierComponent;
class UVehicleAbilityComponent;
class UAbilityLookComponent;
class UVehicleSurfaceLookComponent;
class UVehiclePassiveComponent;
class UVehicleZoneComponent;
class UVehicleStatsComponent;
class UVehicleTuningData;

UCLASS()
class COSMICHOTSHOTSGAME_API ARaceVehicle : public APawn
{
	GENERATED_BODY()

public:
	ARaceVehicle();

	/** Driver intent for this frame. Called by a PlayerController or an AIController. */
	UFUNCTION(BlueprintCallable, Category = "Vehicle")
	void SetInput(const FVehicleInputState& InInput);

	/** Makes this vehicle the given character's hovercar: tuning, stats, mass and look. Can be called at any time. */
	UFUNCTION(BlueprintCallable, Category = "Vehicle")
	void SetCharacter(const UCharacterDefinition* InCharacter);

	/** This vehicle's character, else the project default character. Can be null (plain base tuning). */
	const UCharacterDefinition* GetCharacter() const;

	UHoverMovementComponent* GetHoverMovement() const { return HoverMovement; }

	/** Shows or hides the car's mesh (a ghost just put back on the track blinks). Display only. */
	void SetVisualShown(bool bShown);

	/** Shows or hides the Shield item's circling plates and keeps them turning. Display only. */
	void SetShieldShown(bool bShown);

	/** Turns the car's mesh around its up axis against the body (the spin of an item hit). Display only. */
	void SetVisualYaw(float YawDegrees);
	/** Display only: the car's mesh turned against the car itself (the spin, the swing and the tumble after a hit). */
	void SetVisualRotation(const FRotator& Rotation);
	/** Display only: the car's mesh this far (cm) above where the car is (the hops after a hit). */
	void SetVisualLift(float Height);

	/**
	 * Aim lines of an item fired straight ahead: where the beam runs and how far to each side it still hits.
	 * bAim shows them to the car's own player only; bFired shows the beam itself to everybody. Display only.
	 */
	void SetAimLines(bool bAim, bool bFired, float Range, float HalfWidth);

	/**
	 * The red X on the back of a car a projectile is chasing, seen by everybody. GapShare: 1 = the projectile
	 * was just fired (biggest X), 0 = it is at the car (smallest). Display only.
	 */
	void SetChaseMarker(bool bShown, float GapShare);

	/** Malware race: the warning sign (an exclamation mark in a triangle) above the car that carries the Malware. Display only. */
	void SetMalwareMarker(bool bShown);
	URaceCameraComponent* GetRaceCamera() const { return RaceCamera; }
	UVehicleImpactComponent* GetImpact() const { return Impact; }
	UVehicleStatsComponent* GetStats() const { return Stats; }
	UVehicleModifierComponent* GetModifiers() const { return Modifiers; }
	UVehiclePassiveComponent* GetPassive() const { return Passive; }
	UVehicleZoneComponent* GetZones() const { return Zones; }
	UVehicleAbilityComponent* GetAbility() const { return Ability; }
	/** The car's visible mesh (for looks that copy it). */
	const UStaticMeshComponent* GetVisualMesh() const { return VisualMesh; }
	/** Where the visible mesh sits in the car's own frame (a character's hovercar mesh may be turned and moved to fit). */
	const FTransform& GetVisualBase() const { return VisualBase; }

	/** Mass of the vehicle's rigid body in kg. */
	float GetBodyMass() const;

	/** Full size of the car's collision body (length, width, height): the character's own hovercar's, else the tuning's. */
	const FVector& GetHullSize() const;

	/**
	 * Base tuning in use: this vehicle's own tuning asset, else the character's, else the
	 * project default (Project Settings > Cosmic Hotshots), else the class defaults.
	 * For final values (with character modifiers) ask GetStats().
	 */
	const UVehicleTuningData* GetActiveTuning() const;

	virtual void PostInitializeComponents() override;

protected:
	/** Resolves character and tuning and applies them to every part of the vehicle. */
	void ApplyCharacter();

	/** Sizes the collision hull from the tuning asset. */
	void ApplyBodyShape(const UVehicleTuningData& ActiveTuning, const UCharacterDefinition* ActiveCharacter);

	/** Applies mass, damping and surface material. Runtime only. */
	void ApplyBodyPhysics(const UVehicleTuningData& ActiveTuning);

	/** Hovercar mesh of the character, or the tinted grey-box placeholder. */
	void ApplyAppearance(const UCharacterDefinition* ActiveCharacter);

	/** Seats the character's own body on the car (in a game world, when the character has a model). */
	void ApplyDriverBody(const UCharacterDefinition* ActiveCharacter);

	/** Forwards impacts to this vehicle's own presentation (camera shake). */
	UFUNCTION()
	void HandleImpact(const FVehicleImpactInfo& ImpactInfo);

	/** Simulated root: the one rigid body of the vehicle, with a rounded two-capsule hull. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<UVehicleHullComponent> Body;

	/** Visual: the character's hovercar mesh, or a grey box. No collision. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	/** Placeholder look of the Shield item: three plates circling the car. Hidden while no shield runs. */
	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<USceneComponent> ShieldPivot;

	/** Placeholder aim lines of an item fired straight ahead: [0] the beam, [1] and [2] the edges of what it still hits. */
	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TArray<TObjectPtr<UStaticMeshComponent>> AimLines;

	/** Placeholder chase marker: two crossed red bars behind the car. Hidden while no projectile chases it. */
	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<USceneComponent> ChasePivot;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ChaseMaterial;

	/** Placeholder Malware marker: a triangle of three bars with an exclamation mark, above the car, turning. */
	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<USceneComponent> MalwarePivot;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MalwareMaterial;

	/** Final values of this vehicle (base tuning x character modifiers). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<UVehicleStatsComponent> Stats;

	/** Temporary stat bonuses and penalties (passives, items, abilities). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<UVehicleModifierComponent> Modifiers;

	/** Runs the character's passive. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<UVehiclePassiveComponent> Passive;

	/** Runs the character's active ability. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<UVehicleAbilityComponent> Ability;

	/** Draws the placeholder looks of the active ability (clones, rings). Display only. */
	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UAbilityLookComponent> AbilityLook;

	/** Draws the placeholder look of slow ground under the car (blocks thrown up, marks in the snow). Display only. */
	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UVehicleSurfaceLookComponent> SurfaceLook;

	/** What the track's zones do to this car. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<UVehicleZoneComponent> Zones;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<UHoverMovementComponent> HoverMovement;

	/** Arcade response to hitting other cars and walls. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<UVehicleImpactComponent> Impact;

	/** Third-person chase camera of this vehicle's driver. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<URaceCameraComponent> RaceCamera;

	/** Character driving this vehicle. When empty, the project default character is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<const UCharacterDefinition> Character;

	/** Tuning override for this one vehicle. When empty, the character's or the project default tuning is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<const UVehicleTuningData> Tuning;

	/** Runtime surface material of the body (friction and restitution come from tuning). */
	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> BodySurfaceMaterial;

	/** Engine cube used while a character has no hovercar mesh. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> GreyBoxMesh;

	/** The character's own body seated on the car, when the character has a model. Display only. */
	UPROPERTY(Transient)
	TObjectPtr<class USkinnedMeshComponent> DriverBody;

	/** Where the visible mesh sits on the car when nothing moves it: a character's hovercar mesh may be turned and moved to fit. */
	FTransform VisualBase = FTransform::Identity;

	/** What the hit reactions add to it: a turn and a lift (display only). */
	FRotator VisualReactionTurn = FRotator::ZeroRotator;
	float VisualReactionLift = 0.f;

	void UpdateVisualTransform();

	/** Tintable material instance of the grey box. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GreyBoxMaterial;
};
