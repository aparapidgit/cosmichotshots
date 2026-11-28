// Graphics options of the game (Options > Graphics).
//
// A thin layer over Unreal's own UGameUserSettings, which stores them per machine (not per player) in the
// user's Saved/Config/.../GameUserSettings.ini and applies them when the game starts. This file only
// narrows that to the few choices the game offers and keeps them in step with the split-screen quality
// presets (UGameFlowSubsystem): with several humans on one screen the presets sit on top of the player's
// choice, and the render resolution is the player's resolution scale times the preset's factor.

#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"

/** What Options > Graphics shows and changes. */
struct FGraphicsOptions
{
	/** Overall quality 0..3 (Low, Medium, High, Epic). INDEX_NONE = the quality groups differ (set by hand in the ini). */
	int32 Quality = 3;

	/** Render resolution in percent of the window's (see MinResolutionScale / MaxResolutionScale). */
	float ResolutionScale = 100.f;

	EWindowMode::Type WindowMode = EWindowMode::WindowedFullscreen;

	bool bVSync = false;

	/** Frames per second the game is held to; 0 = no limit. */
	int32 FrameRateLimit = 0;
};

namespace CosmicHotshots::Graphics
{
	constexpr int32 NumQualityLevels = 4;
	constexpr float MinResolutionScale = 50.f;
	constexpr float MaxResolutionScale = 100.f;

	/** The options in use now. */
	COSMICHOTSHOTSGAME_API FGraphicsOptions GetOptions();

	/**
	 * Uses the options at once and saves them. WorldContext: any object of the running game.
	 * (ch.Settings.Persist does not cover these: the engine saves them by itself. A test that changes them
	 * runs with -GameUserSettingsINI=<its own file>.)
	 */
	COSMICHOTSHOTSGAME_API void ApplyOptions(const UObject* WorldContext, const FGraphicsOptions& Options);

	/** Runs Unreal's hardware benchmark and uses the quality it suggests. Returns the options afterwards. */
	COSMICHOTSHOTSGAME_API FGraphicsOptions ApplyAutoDetectedQuality(const UObject* WorldContext);

	/** The player's resolution scale in percent (what split-screen multiplies by its factor). */
	COSMICHOTSHOTSGAME_API float GetResolutionScale();
}
