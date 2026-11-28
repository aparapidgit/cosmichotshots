#include "Player/GraphicsOptions.h"

#include "CosmicHotshotsGame.h"
#include "Engine/Engine.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Game/GameFlowSubsystem.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"

namespace
{
	UGameUserSettings* GetUserSettings()
	{
		return GEngine ? GEngine->GetGameUserSettings() : nullptr;
	}

	/** The quality groups the overall level sets. The resolution scale is a separate option and stays out of it. */
	int32 GetCommonQualityLevel(const UGameUserSettings& Settings)
	{
		const int32 Levels[] = {
			Settings.GetViewDistanceQuality(), Settings.GetAntiAliasingQuality(), Settings.GetShadowQuality(),
			Settings.GetGlobalIlluminationQuality(), Settings.GetReflectionQuality(), Settings.GetPostProcessingQuality(),
			Settings.GetTextureQuality(), Settings.GetVisualEffectQuality(), Settings.GetFoliageQuality(), Settings.GetShadingQuality(),
		};
		for (const int32 Level : Levels)
		{
			if (Level != Levels[0])
			{
				return INDEX_NONE;
			}
		}
		return Levels[0];
	}

	void SetCommonQualityLevel(UGameUserSettings& Settings, int32 Level)
	{
		Settings.SetViewDistanceQuality(Level);
		Settings.SetAntiAliasingQuality(Level);
		Settings.SetShadowQuality(Level);
		Settings.SetGlobalIlluminationQuality(Level);
		Settings.SetReflectionQuality(Level);
		Settings.SetPostProcessingQuality(Level);
		Settings.SetTextureQuality(Level);
		Settings.SetVisualEffectQuality(Level);
		Settings.SetFoliageQuality(Level);
		Settings.SetShadingQuality(Level);
	}

	void LogOptions(const TCHAR* What, const FGraphicsOptions& Options)
	{
		// The live values of what the quality level and split-screen decide, so a log shows what is really drawn.
		const auto LiveValue = [](const TCHAR* Name)
		{
			const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
			return Variable ? Variable->GetString() : FString(TEXT("?"));
		};
		UE_LOG(LogCosmicRace, Log, TEXT("GRAPHICS %s: quality=%d resolutionScale=%.0f windowMode=%d vsync=%d frameLimit=%d  live: screenPercentage=%s lumenGI=%s lumenReflections=%s"),
			What, Options.Quality, Options.ResolutionScale, static_cast<int32>(Options.WindowMode), Options.bVSync ? 1 : 0, Options.FrameRateLimit,
			*LiveValue(TEXT("r.ScreenPercentage")), *LiveValue(TEXT("r.Lumen.DiffuseIndirect.Allow")), *LiveValue(TEXT("r.Lumen.Reflections.Allow")));
	}

	/** Uses what the settings object holds, saves it when allowed, and lets split-screen put its presets back on top. */
	void ApplyAndSave(const UObject* WorldContext, UGameUserSettings& Settings, bool bWindowChanged)
	{
		Settings.ApplyNonResolutionSettings();
		// "Auto" resolution: the engine does nothing for it, which would leave the last fixed percentage in place.
		// Take that percentage off, so the automatic one shows through again.
		if (CosmicHotshots::Graphics::GetResolutionScale() <= CosmicHotshots::Graphics::AutoResolutionScale)
		{
			if (IConsoleVariable* ScreenPercentage = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
			{
				ScreenPercentage->Unset(ECVF_SetByScalability);
			}
		}
		if (bWindowChanged)
		{
			// Command-line overrides (-windowed, -ResX: the test runs) keep the last word.
			Settings.ApplyResolutionSettings(/*bCheckForCommandLineOverrides=*/true);
		}
		// Always saved: the engine writes the live quality levels to the same file by itself anyway (when the
		// window is resized, when the game quits), so "use but do not save" cannot be promised. Tests keep the
		// player's own file out of it with -GameUserSettingsINI=<their own file> on the command line.
		Settings.SaveSettings();
		if (UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(WorldContext))
		{
			Flow->RefreshRenderQuality();
		}
	}
}

float CosmicHotshots::Graphics::GetResolutionScale()
{
	const UGameUserSettings* Settings = GetUserSettings();
	if (!Settings)
	{
		return AutoResolutionScale;
	}
	float Normalized = 0.f;
	float Value = MaxResolutionScale;
	float MinValue = 0.f;
	float MaxValue = MaxResolutionScale;
	Settings->GetResolutionScaleInformationEx(Normalized, Value, MinValue, MaxValue);
	// 0 is the engine's "not chosen": it then picks the resolution from the size of the window.
	return Value <= 0.f ? AutoResolutionScale : FMath::Clamp(Value, MinResolutionScale, MaxResolutionScale);
}

FGraphicsOptions CosmicHotshots::Graphics::GetOptions()
{
	FGraphicsOptions Options;
	if (const UGameUserSettings* Settings = GetUserSettings())
	{
		Options.Quality = GetCommonQualityLevel(*Settings);
		Options.ResolutionScale = GetResolutionScale();
		Options.WindowMode = Settings->GetFullscreenMode();
		Options.bVSync = Settings->IsVSyncEnabled();
		Options.FrameRateLimit = FMath::Max(FMath::RoundToInt32(Settings->GetFrameRateLimit()), 0);
	}
	return Options;
}

void CosmicHotshots::Graphics::ApplyOptions(const UObject* WorldContext, const FGraphicsOptions& Options)
{
	UGameUserSettings* Settings = GetUserSettings();
	if (!Settings)
	{
		return;
	}

	if (Options.Quality != INDEX_NONE)
	{
		SetCommonQualityLevel(*Settings, FMath::Clamp(Options.Quality, 0, NumQualityLevels - 1));
	}
	Settings->SetResolutionScaleValueEx(Options.ResolutionScale <= 0.f ? AutoResolutionScale : FMath::Clamp(Options.ResolutionScale, MinResolutionScale, MaxResolutionScale));
	const bool bWindowChanged = Settings->GetFullscreenMode() != Options.WindowMode;
	Settings->SetFullscreenMode(Options.WindowMode);
	Settings->SetVSyncEnabled(Options.bVSync);
	Settings->SetFrameRateLimit(static_cast<float>(FMath::Max(Options.FrameRateLimit, 0)));

	ApplyAndSave(WorldContext, *Settings, bWindowChanged);
	LogOptions(TEXT("applied"), GetOptions());
}

bool CosmicHotshots::Graphics::IsFirstRun()
{
	// In the editor the quality levels are the editor's own (and saved in its file); without a window there is
	// nothing to draw. "Saved" = the settings file has the quality section the engine writes with every save.
	static const TCHAR* const SavedQualitySection = TEXT("ScalabilityGroups");
	return !GIsEditor && FApp::CanEverRender() && GConfig && !GConfig->DoesSectionExist(SavedQualitySection, GGameUserSettingsIni);
}

void CosmicHotshots::Graphics::ApplyFirstRunDefaults(const UObject* WorldContext)
{
	FGraphicsOptions Options = GetOptions();
	Options.Quality = FMath::Clamp(GetDefault<UCosmicHotshotsSettings>()->FirstRunGraphicsQuality, 0, NumQualityLevels - 1);
	Options.ResolutionScale = AutoResolutionScale;
	UE_LOG(LogCosmicRace, Log, TEXT("GRAPHICS first run: no saved options, using quality %d"), Options.Quality);
	ApplyOptions(WorldContext, Options);
}

FGraphicsOptions CosmicHotshots::Graphics::ApplyAutoDetectedQuality(const UObject* WorldContext)
{
	// The benchmark suggests a level per quality group; the game offers one overall level, so take the
	// lowest of them (the weakest part of the PC decides). The resolution scale stays the player's.
	const Scalability::FQualityLevels Suggested = Scalability::BenchmarkQualityLevels();
	const int32 Groups[] = {
		Suggested.ViewDistanceQuality, Suggested.AntiAliasingQuality, Suggested.ShadowQuality, Suggested.GlobalIlluminationQuality,
		Suggested.ReflectionQuality, Suggested.PostProcessQuality, Suggested.TextureQuality, Suggested.EffectsQuality,
		Suggested.FoliageQuality, Suggested.ShadingQuality,
	};
	int32 Lowest = NumQualityLevels - 1;
	for (const int32 Level : Groups)
	{
		Lowest = FMath::Min(Lowest, Level);
	}
	Lowest = FMath::Clamp(Lowest, 0, NumQualityLevels - 1);
	UE_LOG(LogCosmicRace, Log, TEXT("GRAPHICS benchmark: cpu=%.0f gpu=%.0f -> quality %d"), Suggested.CPUBenchmarkResults, Suggested.GPUBenchmarkResults, Lowest);

	FGraphicsOptions Options = GetOptions();
	Options.Quality = Lowest;
	ApplyOptions(WorldContext, Options);
	return GetOptions();
}

#if !UE_BUILD_SHIPPING
namespace
{
	// Dev: what Options > Graphics does, from the console (and from tests).
	FAutoConsoleCommandWithWorldAndArgs GraphicsSetCommand(
		TEXT("ch.Graphics.Set"),
		TEXT("ch.Graphics.Set <quality 0..3> <resolution scale 50..100, 0 = auto>: overall quality and render resolution, e.g. ch.Graphics.Set 1 80"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() != 2)
			{
				UE_LOG(LogCosmicRace, Warning, TEXT("ch.Graphics.Set: needs <quality 0..3> <resolution scale 50..100>."));
				return;
			}
			FGraphicsOptions Options = CosmicHotshots::Graphics::GetOptions();
			Options.Quality = FCString::Atoi(*Args[0]);
			Options.ResolutionScale = FCString::Atof(*Args[1]);
			CosmicHotshots::Graphics::ApplyOptions(World, Options);
		}));

	FAutoConsoleCommandWithWorldAndArgs GraphicsAutoCommand(
		TEXT("ch.Graphics.Auto"),
		TEXT("Runs the hardware benchmark and uses the overall quality it suggests."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			CosmicHotshots::Graphics::ApplyAutoDetectedQuality(World);
		}));

	FAutoConsoleCommand GraphicsPrintCommand(
		TEXT("ch.Graphics.Print"),
		TEXT("Logs the graphics options and the live values of what they and split-screen decide."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			LogOptions(TEXT("now"), CosmicHotshots::Graphics::GetOptions());
		}));
}
#endif
