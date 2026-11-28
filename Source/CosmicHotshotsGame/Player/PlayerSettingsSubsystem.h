// Player settings: what one local player chose in Options, saved between sessions.
//
// One subsystem per local player (split-screen players each get their own), stored in its own save
// slot "PlayerSettings_<local player index>". Options screens write here; the subsystem saves at once
// and applies the change to that player's race camera, so Options opened from the pause menu previews live.
// Without a window (headless tests) nothing is loaded or saved: tests always run on the defaults.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "PlayerSettingsSubsystem.generated.h"

class APlayerController;
class UCameraTuningData;
class URaceCameraComponent;

/**
 * The parts of the race HUD a player can switch off one by one in Options.
 * Adding an indicator = one value here (before Count), its name in GetHudElementName and its widget in the HUD.
 * Saved as bits by value: never reorder or reuse values.
 */
UENUM(BlueprintType)
enum class EHudElement : uint8
{
	Standings,
	PlaceAndLap,
	ItemSlot,
	ActiveEffects,
	PassiveIndicator,
	EnergyCore,
	/** The "holds an item" mark next to a racer in the standings. */
	StandingsItemMarker,
	Count UMETA(Hidden),
};

/** Strength of an optional effect (camera shake, speed lines). */
UENUM(BlueprintType)
enum class EEffectIntensity : uint8
{
	Off,
	Low,
	Normal,
};

USTRUCT(BlueprintType)
struct FPlayerSettingsData
{
	GENERATED_BODY()

	/** Base FOV (horizontal degrees on 16:9). Negative = the Normal preset of the camera tuning. */
	UPROPERTY(BlueprintReadOnly, Category = "Camera")
	float BaseFov = -1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Camera")
	EEffectIntensity CameraShake = EEffectIntensity::Normal;

	UPROPERTY(BlueprintReadOnly, Category = "Camera")
	EEffectIntensity SpeedLines = EEffectIntensity::Normal;

	/** The show / hide HUD button. Remembered between races. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bHudVisible = true;

	/** HUD elements switched off in Options: one bit per EHudElement value. Everything is on by default. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 HiddenHudElements = 0;

	/**
	 * Bindings this player changed in Options > Controls: binding name (the row's name in the input mapping
	 * context, e.g. "Driving.Boost.Gamepad_FaceButton_Bottom") -> the key it is on now. Bindings that are not
	 * listed have their default key.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Controls")
	TMap<FName, FKey> InputBindings;
};

/** One remappable binding as the Controls screen shows it. */
USTRUCT(BlueprintType)
struct FInputBindingInfo
{
	GENERATED_BODY()

	/** The row's name in its input mapping context; what RemapInputBinding takes. */
	UPROPERTY(BlueprintReadOnly, Category = "Controls")
	FName Name;

	/** The action's name for the player ("Boost"). */
	UPROPERTY(BlueprintReadOnly, Category = "Controls")
	FText DisplayName;

	/** "Driving", "System", "On foot". */
	UPROPERTY(BlueprintReadOnly, Category = "Controls")
	FText Category;

	UPROPERTY(BlueprintReadOnly, Category = "Controls")
	FKey CurrentKey;

	UPROPERTY(BlueprintReadOnly, Category = "Controls")
	FKey DefaultKey;
};

/** The save file of one local player's settings. */
UCLASS()
class COSMICHOTSHOTSGAME_API UPlayerSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FPlayerSettingsData Settings;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UPlayerSettingsSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	/** The settings subsystem of the player behind this controller. Null for controllers without a local player. */
	static UPlayerSettingsSubsystem* Get(const APlayerController* PlayerController);

	/** Loaded from the save slot on first use. */
	const FPlayerSettingsData& GetSettings();

	/** Base FOV in degrees with the "Normal preset" default resolved and the tuning limits applied. */
	float GetBaseFov();

	void SetBaseFov(float InBaseFov);
	void SetCameraShake(EEffectIntensity Intensity);
	void SetSpeedLines(EEffectIntensity Intensity);

	/** The show / hide HUD button state. It never changes the Options toggles. */
	bool IsHudVisible();
	void SetHudVisible(bool bVisible);

	/** The Options toggle of one HUD element. It never changes the button state. */
	bool IsHudElementEnabled(EHudElement Element);
	void SetHudElementEnabled(EHudElement Element, bool bEnabled);

	/** The visibility rule: an element is drawn only when the HUD is shown AND its Options toggle is on. */
	bool IsHudElementDrawn(EHudElement Element);

	/** Name of a HUD element for the Options screen. */
	static FText GetHudElementName(EHudElement Element);

	/** Hands the camera settings to a race camera (call when this player gets a vehicle). */
	void ApplyToCamera(URaceCameraComponent* Camera);

	/** The camera tuning the Options screens and the settings use (project default, else class defaults). */
	static const UCameraTuningData* GetCameraTuning();

	/** False without a window, or with ch.Settings.Persist 0: nothing the player changes in Options is written to disk. */
	static bool IsPersistenceEnabled();

	// --- Controls (remappable bindings)
	//
	// Built on Enhanced Input's user settings (UEnhancedInputUserSettings): they hold the bindings of this
	// player and put a changed key in place of the default one whenever the player's mappings are rebuilt.
	// The changed bindings are saved here, with the player's other settings (not in the engine's own file).

	/**
	 * Makes this player's bindings known to the input system and applies the saved changes. Called by
	 * everything that reads the settings; controllers call it when the player's input is set up. Does
	 * nothing once it has succeeded.
	 */
	void EnsureInputBindings();

	/** Every remappable binding of the game, with the key this player has it on. */
	TArray<FInputBindingInfo> GetInputBindings();

	/** Puts a binding on another key (saved at once, used from the next frame). False = no such binding or key. */
	bool RemapInputBinding(FName BindingName, const FKey& NewKey);

	/** All of this player's bindings back to their default keys. */
	void ResetInputBindings();

	/** The bindings of one device back to their defaults: the gamepad's, or the keyboard's. The other device's stay. */
	void ResetInputBindingsOfDevice(bool bGamepad);

	/** How many of this player's bindings differ from the default, on the gamepad or on the keyboard. */
	int32 GetNumChangedInputBindings(bool bGamepad);

private:
	void EnsureLoaded();

	class UEnhancedInputUserSettings* GetInputUserSettings() const;

	/** The bindings are registered and the saved changes applied. */
	bool bInputBindingsReady = false;

	/** The game's mapping contexts are known to this player's input user settings. */
	bool bInputContextsRegistered = false;

	/** Saves the settings and applies them to the vehicle this player drives now, if any. */
	void HandleSettingsChanged();

	/** False without a window, or with ch.Settings.Persist 0: the settings stay in memory only. */
	bool ShouldPersist() const;

	FString GetSlotName() const;

	float ToScale(EEffectIntensity Intensity) const;

	UPROPERTY(Transient)
	FPlayerSettingsData Settings;

	bool bLoaded = false;
};
