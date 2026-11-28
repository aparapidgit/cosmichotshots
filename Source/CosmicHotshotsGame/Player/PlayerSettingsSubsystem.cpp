#include "Player/PlayerSettingsSubsystem.h"

#include "EnhancedInputSubsystems.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "Input/DrivingInputConfig.h"
#include "Input/OnFootInputConfig.h"
#include "Input/SystemInputConfig.h"
#include "InputMappingContext.h"
#include "Misc/ScopeExit.h"
#include "UserSettings/EnhancedInputUserSettings.h"

#include "CosmicHotshotsGame.h"
#include "Camera/CameraTuningData.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/RaceCameraComponent.h"
#include "Engine/LocalPlayer.h"
#include "Game/CosmicHotshotsSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Vehicle/RaceVehicle.h"

#define LOCTEXT_NAMESPACE "PlayerSettings"

namespace
{
	TAutoConsoleVariable<int32> CVarSettingsPersist(
		TEXT("ch.Settings.Persist"), 1,
		TEXT("0 = player settings are neither loaded nor saved (always the defaults). Read on the first use of the settings."), ECVF_Cheat);

	TAutoConsoleVariable<FString> CVarSettingsSlot(
		TEXT("ch.Settings.Slot"), TEXT("PlayerSettings"),
		TEXT("Name of the player settings save slot (the local player index is appended). Tests use their own name."), ECVF_Cheat);

	/** Save games are per platform user; the game has one. */
	constexpr int32 SettingsSaveUserIndex = 0;
}

UPlayerSettingsSubsystem* UPlayerSettingsSubsystem::Get(const APlayerController* PlayerController)
{
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	return LocalPlayer ? LocalPlayer->GetSubsystem<UPlayerSettingsSubsystem>() : nullptr;
}

const UCameraTuningData* UPlayerSettingsSubsystem::GetCameraTuning()
{
	if (const UCameraTuningData* ProjectDefault = GetDefault<UCosmicHotshotsSettings>()->CameraTuning.LoadSynchronous())
	{
		return ProjectDefault;
	}
	return GetDefault<UCameraTuningData>();
}

bool UPlayerSettingsSubsystem::IsPersistenceEnabled()
{
	return FApp::CanEverRender() && CVarSettingsPersist.GetValueOnGameThread() != 0;
}

bool UPlayerSettingsSubsystem::ShouldPersist() const
{
	return IsPersistenceEnabled();
}

FString UPlayerSettingsSubsystem::GetSlotName() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const int32 PlayerIndex = LocalPlayer ? FMath::Max(LocalPlayer->GetLocalPlayerIndex(), 0) : 0;
	return FString::Printf(TEXT("%s_%d"), *CVarSettingsSlot.GetValueOnGameThread(), PlayerIndex);
}

void UPlayerSettingsSubsystem::EnsureLoaded()
{
	if (bLoaded)
	{
		// (The player's input may not have existed on the first use.)
		EnsureInputBindings();
		return;
	}
	bLoaded = true;
	ON_SCOPE_EXIT { EnsureInputBindings(); };

	if (!ShouldPersist())
	{
		return;
	}
	const FString SlotName = GetSlotName();
	if (const UPlayerSettingsSave* Save = Cast<UPlayerSettingsSave>(UGameplayStatics::LoadGameFromSlot(SlotName, SettingsSaveUserIndex)))
	{
		Settings = Save->Settings;
		UE_LOG(LogCosmicRace, Log, TEXT("SETTINGS loaded %s: fov=%.0f shake=%d speedLines=%d hud=%d hudHidden=%d bindings=%d"),
			*SlotName, Settings.BaseFov, static_cast<int32>(Settings.CameraShake), static_cast<int32>(Settings.SpeedLines),
			Settings.bHudVisible ? 1 : 0, Settings.HiddenHudElements, Settings.InputBindings.Num());
	}
}

const FPlayerSettingsData& UPlayerSettingsSubsystem::GetSettings()
{
	EnsureLoaded();
	return Settings;
}

float UPlayerSettingsSubsystem::GetBaseFov()
{
	EnsureLoaded();
	const UCameraTuningData* Tuning = GetCameraTuning();
	const float BaseFov = Settings.BaseFov >= 0.f ? Settings.BaseFov : Tuning->FovNormal;
	return FMath::Clamp(BaseFov, Tuning->MinBaseFov, Tuning->MaxBaseFov);
}

void UPlayerSettingsSubsystem::SetBaseFov(float InBaseFov)
{
	EnsureLoaded();
	const UCameraTuningData* Tuning = GetCameraTuning();
	Settings.BaseFov = FMath::Clamp(InBaseFov, Tuning->MinBaseFov, Tuning->MaxBaseFov);
	HandleSettingsChanged();
}

void UPlayerSettingsSubsystem::SetCameraShake(EEffectIntensity Intensity)
{
	EnsureLoaded();
	Settings.CameraShake = Intensity;
	HandleSettingsChanged();
}

void UPlayerSettingsSubsystem::SetSpeedLines(EEffectIntensity Intensity)
{
	EnsureLoaded();
	Settings.SpeedLines = Intensity;
	HandleSettingsChanged();
}

bool UPlayerSettingsSubsystem::IsHudVisible()
{
	EnsureLoaded();
	return Settings.bHudVisible;
}

void UPlayerSettingsSubsystem::SetHudVisible(bool bVisible)
{
	EnsureLoaded();
	Settings.bHudVisible = bVisible;
	HandleSettingsChanged();
}

bool UPlayerSettingsSubsystem::IsHudElementEnabled(EHudElement Element)
{
	EnsureLoaded();
	return (Settings.HiddenHudElements & (1 << static_cast<int32>(Element))) == 0;
}

void UPlayerSettingsSubsystem::SetHudElementEnabled(EHudElement Element, bool bEnabled)
{
	EnsureLoaded();
	const int32 Bit = 1 << static_cast<int32>(Element);
	Settings.HiddenHudElements = bEnabled ? (Settings.HiddenHudElements & ~Bit) : (Settings.HiddenHudElements | Bit);
	HandleSettingsChanged();
}

bool UPlayerSettingsSubsystem::IsHudElementDrawn(EHudElement Element)
{
	return IsHudVisible() && IsHudElementEnabled(Element);
}

FText UPlayerSettingsSubsystem::GetHudElementName(EHudElement Element)
{
	switch (Element)
	{
	case EHudElement::Standings:
		return LOCTEXT("HudStandings", "Standings");
	case EHudElement::PlaceAndLap:
		return LOCTEXT("HudPlaceAndLap", "Place and lap");
	case EHudElement::ItemSlot:
		return LOCTEXT("HudItemSlot", "Item slot");
	case EHudElement::ActiveEffects:
		return LOCTEXT("HudActiveEffects", "Active effects");
	case EHudElement::PassiveIndicator:
		return LOCTEXT("HudPassive", "Passive indicator");
	case EHudElement::EnergyCore:
		return LOCTEXT("HudEnergyCore", "Energy Core meter");
	case EHudElement::StandingsItemMarker:
		return LOCTEXT("HudItemMarker", "Item marker in standings");
	default:
		return FText::GetEmpty();
	}
}

float UPlayerSettingsSubsystem::ToScale(EEffectIntensity Intensity) const
{
	switch (Intensity)
	{
	case EEffectIntensity::Off:
		return 0.f;
	case EEffectIntensity::Low:
		return GetCameraTuning()->LowIntensityScale;
	default:
		return 1.f;
	}
}

void UPlayerSettingsSubsystem::ApplyToCamera(URaceCameraComponent* Camera)
{
	if (!Camera)
	{
		return;
	}
	EnsureLoaded();
	Camera->SetBaseFov(GetBaseFov());
	Camera->SetShakeScale(ToScale(Settings.CameraShake));
	Camera->SetSpeedLinesScale(ToScale(Settings.SpeedLines));
}

// --- Controls

UEnhancedInputUserSettings* UPlayerSettingsSubsystem::GetInputUserSettings() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	return InputSubsystem ? InputSubsystem->GetUserSettings() : nullptr;
}

void UPlayerSettingsSubsystem::EnsureInputBindings()
{
	if (bInputBindingsReady)
	{
		return;
	}
	UEnhancedInputUserSettings* UserSettings = GetInputUserSettings();
	if (!UserSettings)
	{
		// The player has no input yet (or user settings are off in the project settings): try again later.
		return;
	}

	// Every context of the game, whether this map uses it or not: the Controls screen lists them all, and a
	// change must be in place before its context is added.
	if (!bInputContextsRegistered)
	{
		bInputContextsRegistered = true;
		const UCosmicHotshotsSettings* Project = GetDefault<UCosmicHotshotsSettings>();
		const UDrivingInputConfig* Driving = Project->DrivingInput.LoadSynchronous();
		const USystemInputConfig* System = Project->SystemInput.LoadSynchronous();
		const UOnFootInputConfig* OnFoot = Project->OnFootInput.LoadSynchronous();
		for (const UInputMappingContext* Context : { Driving ? Driving->MappingContext.Get() : nullptr, System ? System->MappingContext.Get() : nullptr,
			OnFoot ? OnFoot->MappingContext.Get() : nullptr })
		{
			if (Context)
			{
				UserSettings->RegisterInputMappingContext(Context);
			}
		}
	}

	// The saved changes can only be applied once the settings file has been read. That happens on the first
	// use of the settings, which is later than a controller's BeginPlay (console variables that redirect or
	// switch off the file are not there yet): until then the bindings are the defaults.
	if (!bLoaded)
	{
		return;
	}
	bInputBindingsReady = true;

	// The changes this player saved.
	int32 NumApplied = 0;
	for (const TPair<FName, FKey>& Binding : Settings.InputBindings)
	{
		FMapPlayerKeyArgs Args;
		Args.MappingName = Binding.Key;
		Args.Slot = EPlayerMappableKeySlot::First;
		Args.NewKey = Binding.Value;
		FGameplayTagContainer Failure;
		UserSettings->MapPlayerKey(Args, Failure);
		if (Failure.IsEmpty())
		{
			++NumApplied;
		}
		else
		{
			// A binding that no longer exists in the assets (renamed or removed): it stays in the file, unused.
			UE_LOG(LogCosmicRace, Warning, TEXT("SETTINGS binding %s -> %s not applied: %s"), *Binding.Key.ToString(), *Binding.Value.ToString(), *Failure.ToStringSimple());
		}
	}
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UE_LOG(LogCosmicRace, Log, TEXT("SETTINGS bindings ready for player %d: %d changed"), LocalPlayer ? LocalPlayer->GetLocalPlayerIndex() + 1 : 0, NumApplied);
}

TArray<FInputBindingInfo> UPlayerSettingsSubsystem::GetInputBindings()
{
	EnsureLoaded();
	TArray<FInputBindingInfo> Result;
	const UEnhancedInputUserSettings* UserSettings = GetInputUserSettings();
	const UEnhancedPlayerMappableKeyProfile* Profile = UserSettings ? UserSettings->GetCurrentKeyProfile() : nullptr;
	if (!Profile)
	{
		return Result;
	}
	for (const TPair<FName, FKeyMappingRow>& Row : Profile->GetPlayerMappingRows())
	{
		for (const FPlayerKeyMapping& Mapping : Row.Value.Mappings)
		{
			FInputBindingInfo& Info = Result.AddDefaulted_GetRef();
			Info.Name = Mapping.GetMappingName();
			Info.DisplayName = Mapping.GetDisplayName();
			Info.Category = Mapping.GetDisplayCategory();
			Info.CurrentKey = Mapping.GetCurrentKey();
			Info.DefaultKey = Mapping.GetDefaultKey();
		}
	}
	// A fixed order (the profile's map has none): by name, which starts with the category and the action.
	Result.Sort([](const FInputBindingInfo& A, const FInputBindingInfo& B) { return A.Name.LexicalLess(B.Name); });
	return Result;
}

bool UPlayerSettingsSubsystem::RemapInputBinding(FName BindingName, const FKey& NewKey)
{
	EnsureLoaded();
	UEnhancedInputUserSettings* UserSettings = GetInputUserSettings();
	if (!UserSettings || !NewKey.IsValid())
	{
		return false;
	}

	FMapPlayerKeyArgs Args;
	Args.MappingName = BindingName;
	Args.Slot = EPlayerMappableKeySlot::First;
	Args.NewKey = NewKey;
	FGameplayTagContainer Failure;
	UserSettings->MapPlayerKey(Args, Failure);
	if (!Failure.IsEmpty())
	{
		UE_LOG(LogCosmicRace, Warning, TEXT("SETTINGS binding %s -> %s refused: %s"), *BindingName.ToString(), *NewKey.ToString(), *Failure.ToStringSimple());
		return false;
	}

	// Only what differs from the default is saved.
	const FPlayerKeyMapping* Mapping = UserSettings->FindCurrentMappingForSlot(BindingName, EPlayerMappableKeySlot::First);
	if (Mapping && Mapping->GetDefaultKey() == NewKey)
	{
		Settings.InputBindings.Remove(BindingName);
	}
	else
	{
		Settings.InputBindings.Add(BindingName, NewKey);
	}
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UE_LOG(LogCosmicRace, Log, TEXT("SETTINGS binding of player %d: %s -> %s"), LocalPlayer ? LocalPlayer->GetLocalPlayerIndex() + 1 : 0, *BindingName.ToString(), *NewKey.ToString());
	HandleSettingsChanged();
	return true;
}

void UPlayerSettingsSubsystem::ResetInputBindings()
{
	EnsureLoaded();
	UEnhancedInputUserSettings* UserSettings = GetInputUserSettings();
	if (!UserSettings)
	{
		return;
	}
	for (const TPair<FName, FKey>& Binding : Settings.InputBindings)
	{
		FMapPlayerKeyArgs Args;
		Args.MappingName = Binding.Key;
		Args.Slot = EPlayerMappableKeySlot::First;
		FGameplayTagContainer Failure;
		UserSettings->ResetAllPlayerKeysInRow(Args, Failure);
	}
	Settings.InputBindings.Reset();
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UE_LOG(LogCosmicRace, Log, TEXT("SETTINGS bindings of player %d reset to the defaults"), LocalPlayer ? LocalPlayer->GetLocalPlayerIndex() + 1 : 0);
	HandleSettingsChanged();
}

void UPlayerSettingsSubsystem::ResetInputBindingsOfDevice(bool bGamepad)
{
	EnsureLoaded();
	UEnhancedInputUserSettings* UserSettings = GetInputUserSettings();
	if (!UserSettings)
	{
		return;
	}
	// A binding belongs to the device of its DEFAULT key (the Controls screen never moves one to the other device).
	int32 NumReset = 0;
	for (const FInputBindingInfo& Binding : GetInputBindings())
	{
		if (Binding.DefaultKey.IsGamepadKey() == bGamepad && Settings.InputBindings.Contains(Binding.Name))
		{
			FMapPlayerKeyArgs Args;
			Args.MappingName = Binding.Name;
			Args.Slot = EPlayerMappableKeySlot::First;
			FGameplayTagContainer Failure;
			UserSettings->ResetAllPlayerKeysInRow(Args, Failure);
			Settings.InputBindings.Remove(Binding.Name);
			++NumReset;
		}
	}
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UE_LOG(LogCosmicRace, Log, TEXT("SETTINGS %s bindings of player %d reset to the defaults (%d were changed)"), bGamepad ? TEXT("gamepad") : TEXT("keyboard"),
		LocalPlayer ? LocalPlayer->GetLocalPlayerIndex() + 1 : 0, NumReset);
	HandleSettingsChanged();
}

int32 UPlayerSettingsSubsystem::GetNumChangedInputBindings(bool bGamepad)
{
	int32 NumChanged = 0;
	for (const FInputBindingInfo& Binding : GetInputBindings())
	{
		NumChanged += (Binding.DefaultKey.IsGamepadKey() == bGamepad && Binding.CurrentKey != Binding.DefaultKey) ? 1 : 0;
	}
	return NumChanged;
}

#if !UE_BUILD_SHIPPING
namespace
{
	UPlayerSettingsSubsystem* FindSettingsOfPlayer(const UWorld* World, const FString& PlayerNumber)
	{
		const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		const ULocalPlayer* LocalPlayer = GameInstance ? GameInstance->GetLocalPlayerByIndex(FMath::Max(FCString::Atoi(*PlayerNumber) - 1, 0)) : nullptr;
		return LocalPlayer ? LocalPlayer->GetSubsystem<UPlayerSettingsSubsystem>() : nullptr;
	}

	// Dev: what Options > Controls does, from the console (and from tests).
	FAutoConsoleCommandWithWorldAndArgs RemapCommand(
		TEXT("ch.Input.Remap"),
		TEXT("ch.Input.Remap <player 1..4> <binding name> <key>: puts a binding on another key, e.g. ch.Input.Remap 1 Driving.Boost.LeftShift SpaceBar"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UPlayerSettingsSubsystem* PlayerSettings = Args.Num() == 3 ? FindSettingsOfPlayer(World, Args[0]) : nullptr;
			if (!PlayerSettings || !PlayerSettings->RemapInputBinding(FName(*Args[1]), FKey(*Args[2])))
			{
				UE_LOG(LogCosmicRace, Warning, TEXT("ch.Input.Remap: needs <player> <binding name> <key> (ch.Input.Print lists the names)."));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs ResetBindingsCommand(
		TEXT("ch.Input.Reset"),
		TEXT("ch.Input.Reset <player 1..4>: all bindings of that player back to the defaults."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UPlayerSettingsSubsystem* PlayerSettings = Args.Num() == 1 ? FindSettingsOfPlayer(World, Args[0]) : nullptr)
			{
				PlayerSettings->ResetInputBindings();
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs PrintBindingsCommand(
		TEXT("ch.Input.Print"),
		TEXT("ch.Input.Print <player 1..4>: logs every remappable binding of that player with its key."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UPlayerSettingsSubsystem* PlayerSettings = Args.Num() == 1 ? FindSettingsOfPlayer(World, Args[0]) : nullptr)
			{
				for (const FInputBindingInfo& Binding : PlayerSettings->GetInputBindings())
				{
					UE_LOG(LogCosmicRace, Log, TEXT("BINDING player %s  %s = %s%s"), *Args[0], *Binding.Name.ToString(), *Binding.CurrentKey.ToString(),
						Binding.CurrentKey == Binding.DefaultKey ? TEXT("") : *FString::Printf(TEXT("   (default %s)"), *Binding.DefaultKey.ToString()));
				}
			}
		}));
}
#endif

void UPlayerSettingsSubsystem::HandleSettingsChanged()
{
	if (ShouldPersist())
	{
		UPlayerSettingsSave* Save = Cast<UPlayerSettingsSave>(UGameplayStatics::CreateSaveGameObject(UPlayerSettingsSave::StaticClass()));
		Save->Settings = Settings;
		const FString SlotName = GetSlotName();
		const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, SlotName, SettingsSaveUserIndex);
		UE_LOG(LogCosmicRace, Log, TEXT("SETTINGS saved %s: fov=%.0f shake=%d speedLines=%d hud=%d hudHidden=%d bindings=%d ok=%d"),
			*SlotName, Settings.BaseFov, static_cast<int32>(Settings.CameraShake), static_cast<int32>(Settings.SpeedLines),
			Settings.bHudVisible ? 1 : 0, Settings.HiddenHudElements, Settings.InputBindings.Num(), bSaved ? 1 : 0);
	}

	// Live preview: the vehicle this player drives right now.
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const APlayerController* PlayerController = LocalPlayer ? LocalPlayer->GetPlayerController(LocalPlayer->GetWorld()) : nullptr;
	if (const ARaceVehicle* Vehicle = PlayerController ? Cast<ARaceVehicle>(PlayerController->GetPawn()) : nullptr)
	{
		ApplyToCamera(Vehicle->GetRaceCamera());

		// While the game is paused (Options from the pause menu) the view is not refreshed by itself: do it now.
		if (PlayerController->IsPaused() && PlayerController->PlayerCameraManager)
		{
			PlayerController->PlayerCameraManager->UpdateCamera(0.f);
		}
	}
}

#undef LOCTEXT_NAMESPACE
