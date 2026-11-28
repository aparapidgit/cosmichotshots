// Project settings for Cosmic Hotshots (Project Settings > Game > Cosmic Hotshots).
// Holds the default data assets that C++ classes need, so no asset path is hard-coded.
// Stored in Config/DefaultGame.ini.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "CosmicHotshotsSettings.generated.h"

class UAIDifficultyData;
class UCameraTuningData;
class UCharacterDefinition;
class UDrivingInputConfig;
class UItemLootTable;
class UTrackDefinition;
class URaceTuningData;
class UVehicleTuningData;

/** Render settings of a race with a given number of humans on one screen. */
USTRUCT()
struct FSplitScreenQualityPreset
{
	GENERATED_BODY()

	/**
	 * Console variables set while that many humans race, one "name value" per entry (e.g. "r.ScreenPercentage 75").
	 * Each one goes back to what it was when the number of players changes.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rendering")
	TArray<FString> ConsoleVariables;

	/**
	 * Render resolution while that many humans race, as a factor of the resolution scale the player chose in
	 * Options > Graphics (1 = unchanged). 0.75 with a player's 80 % gives 60 %; with the player's "Auto" it is
	 * 0.75 of the resolution the engine picks for the window.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rendering", meta = (ClampMin = "0.25", ClampMax = "1.0"))
	float ResolutionScale = 1.f;
};

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Cosmic Hotshots"))
class COSMICHOTSHOTSGAME_API UCosmicHotshotsSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UCosmicHotshotsSettings();

	/**
	 * Split-screen render quality: entry N-1 is used while N humans race on one screen (every viewport is a
	 * full render of the scene, so more players need a cheaper picture). An empty or missing entry changes
	 * nothing. The defaults come from measurements on the test track; tune them per track and target PC.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rendering")
	TArray<FSplitScreenQualityPreset> QualityByPlayerCount;

	/**
	 * Overall quality (0 Low .. 3 Epic) of a PC that has never run the game: used once, when no graphics
	 * options are saved yet. After that the player's choice in Options > Graphics counts. (Developer decision:
	 * High, which keeps Lumen and is much cheaper than Epic; Unreal's own benchmark overrates what this game can use.)
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rendering", meta = (ClampMin = "0", ClampMax = "3"))
	int32 FirstRunGraphicsQuality = 2;

	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }

	/**
	 * Finds a roster character by its position in Characters ("0", "1", ...) or by asset name
	 * (case-insensitive, full name or the part after the last underscore). Null when not found.
	 */
	const UCharacterDefinition* FindCharacter(const FString& IndexOrName) const;

	/** Most vehicles on the grid, humans and computer drivers together. Menus, race setup, grid and AI all use this one value. */
	static constexpr int32 MaxGridSize = 8;

	/** Most humans in one race on one PC (split-screen). */
	static constexpr int32 MaxLocalPlayers = 4;

	/** Most laps the race setup menu offers. */
	static constexpr int32 MaxSetupLaps = 9;

	/** Difficulty by index, clamped to the list; the class defaults of UAIDifficultyData when the list is empty. */
	const UAIDifficultyData* GetAIDifficulty(int32 Index) const;

	/**
	 * The characters a race can use, in roster order: every roster entry that has a passive. Entries
	 * without one are the dev test characters. Menus and the AI grid both use this list.
	 */
	TArray<const UCharacterDefinition*> GetRaceCharacters() const;

	/** Playable characters, in roster order. Menus and dev commands read this list. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<TSoftObjectPtr<UCharacterDefinition>> Characters;

	/** Character of vehicles that were not given one. Empty = plain base tuning. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TSoftObjectPtr<UCharacterDefinition> DefaultCharacter;

	/** Tuning used by vehicles whose character has no base tuning of its own. */
	UPROPERTY(Config, EditAnywhere, Category = "Vehicles")
	TSoftObjectPtr<UVehicleTuningData> DefaultVehicleTuning;

	/** Tuning used by race cameras that have no tuning asset of their own. */
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	TSoftObjectPtr<UCameraTuningData> CameraTuning;

	/** Race rules (laps, overtake detection, gaps). Empty = class defaults of URaceTuningData. */
	UPROPERTY(Config, EditAnywhere, Category = "Race")
	TSoftObjectPtr<URaceTuningData> RaceTuning;

	/** Race tracks, in menu order. The first one is used until a track select screen exists. */
	UPROPERTY(Config, EditAnywhere, Category = "Race")
	TArray<TSoftObjectPtr<UTrackDefinition>> Tracks;

	/** Map with the main menu: where the game starts and where "Main menu" buttons lead. */
	UPROPERTY(Config, EditAnywhere, Category = "Menus", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath MainMenuMap;

	/** The Adventure Mode campaign: player character, sections and levels. */
	UPROPERTY(Config, EditAnywhere, Category = "Adventure")
	TSoftObjectPtr<class UAdventureCampaignDefinition> AdventureCampaign;

	/** Map of the Adventure hub: where the player walks between the portals. */
	UPROPERTY(Config, EditAnywhere, Category = "Adventure", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath AdventureHubMap;

	/** Layout, portals and on-foot numbers of the placeholder hub. Empty = class defaults of UAdventureHubTuningData. */
	UPROPERTY(Config, EditAnywhere, Category = "Adventure")
	TSoftObjectPtr<class UAdventureHubTuningData> AdventureHubTuning;

	/** Input actions and bindings for walking in the Adventure hub. */
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<class UOnFootInputConfig> OnFootInput;

	/** Which items the item boxes give. Empty = boxes give nothing. */
	UPROPERTY(Config, EditAnywhere, Category = "Items")
	TSoftObjectPtr<UItemLootTable> ItemLootTable;

	/** Difficulty levels of computer drivers, easiest first. */
	UPROPERTY(Config, EditAnywhere, Category = "AI")
	TArray<TSoftObjectPtr<UAIDifficultyData>> AIDifficulties;

	/** Index into AIDifficulties used when a race does not say otherwise. */
	UPROPERTY(Config, EditAnywhere, Category = "AI", meta = (ClampMin = "0"))
	int32 DefaultAIDifficulty = 1;

	/** Input actions and bindings used while driving. */
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UDrivingInputConfig> DrivingInput;

	/** Input actions and bindings that are not driving (pause). */
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<class USystemInputConfig> SystemInput;
};
