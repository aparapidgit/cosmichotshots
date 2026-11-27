#include "Game/GameFlowSubsystem.h"

#include "CosmicHotshotsGame.h"
#include "Adventure/AdventureSubsystem.h"
#include "Character/CharacterDefinition.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Game/CosmicHotshotsSettings.h"
#include "GameMapsSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Race/RaceDebug.h"

UGameFlowSubsystem* UGameFlowSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
}

TArray<const UCharacterDefinition*> UGameFlowSubsystem::DrawRivalCharacters(int32 Count, const TArray<const UCharacterDefinition*>& Taken, int32& OutSeed)
{
	TArray<const UCharacterDefinition*> Pool = GetDefault<UCosmicHotshotsSettings>()->GetRaceCharacters();
	Pool.RemoveAll([&Taken](const UCharacterDefinition* Candidate) { return Taken.Contains(Candidate); });

	const int32 CVarSeed = CosmicHotshots::RaceCVars::AICharacterSeed.GetValueOnGameThread();
	OutSeed = CVarSeed >= 0 ? CVarSeed : static_cast<int32>(FPlatformTime::Cycles64() & MAX_int32);
	FRandomStream Random(OutSeed);
	for (int32 Index = Pool.Num() - 1; Index > 0; --Index)
	{
		Pool.Swap(Index, Random.RandRange(0, Index));
	}
	Pool.SetNum(FMath::Clamp(Count, 0, Pool.Num()));
	return Pool;
}

int32 UGameFlowSubsystem::SetLocalPlayerCount(int32 Count, bool bKeyboardForPlayerOne)
{
	UGameInstance* GameInstance = GetGameInstance();
	Count = FMath::Clamp(Count, 1, UCosmicHotshotsSettings::MaxLocalPlayers);

	// Which gamepad drives whom: the engine's own switch (the game viewport hands gamepad N to player N+1).
	// With one player it stays off, so keyboard and gamepad both drive that player.
	const bool bOffsetGamepads = bKeyboardForPlayerOne && Count > 1;
	if (UGameMapsSettings* MapsSettings = UGameMapsSettings::GetGameMapsSettings(); MapsSettings && MapsSettings->GetSkipAssigningGamepadToPlayer1() != bOffsetGamepads)
	{
		MapsSettings->SetSkipAssigningGamepadToPlayer1(bOffsetGamepads);
		UE_LOG(LogCosmicRace, Log, TEXT("FLOW local players: player 1 drives with %s"), bOffsetGamepads ? TEXT("the keyboard (gamepad 1 = player 2)") : TEXT("gamepad 1 or the keyboard"));
	}

	// The last one first, so the players that stay keep their index (and their settings).
	const int32 NumBefore = GameInstance->GetNumLocalPlayers();
	while (GameInstance->GetNumLocalPlayers() > Count)
	{
		ULocalPlayer* Leaving = GameInstance->GetLocalPlayerByIndex(GameInstance->GetNumLocalPlayers() - 1);
		// Their car goes with them: an empty car must not stay on the grid.
		APlayerController* LeavingController = Leaving ? Leaving->GetPlayerController(GetWorld()) : nullptr;
		if (APawn* LeavingPawn = LeavingController ? LeavingController->GetPawn() : nullptr)
		{
			LeavingPawn->Destroy();
		}
		if (!GameInstance->RemoveLocalPlayer(Leaving))
		{
			UE_LOG(LogCosmicRace, Warning, TEXT("FLOW local players: player %d not removed"), GameInstance->GetNumLocalPlayers());
			break;
		}
	}
	while (GameInstance->GetNumLocalPlayers() < Count)
	{
		// Controller id = player index: gamepad N drives player N (the keyboard stays with player 1).
		FString Error;
		const int32 ControllerId = GameInstance->GetNumLocalPlayers();
		if (!GameInstance->CreateLocalPlayer(ControllerId, Error, /*bSpawnPlayerController=*/true))
		{
			UE_LOG(LogCosmicRace, Warning, TEXT("FLOW local players: player %d not created: %s"), ControllerId + 1, *Error);
			break;
		}
	}
	if (GameInstance->GetNumLocalPlayers() != NumBefore)
	{
		UE_LOG(LogCosmicRace, Log, TEXT("FLOW local players: %d -> %d"), NumBefore, GameInstance->GetNumLocalPlayers());
	}
	ApplyQualityForPlayerCount(GameInstance->GetNumLocalPlayers());
	return GameInstance->GetNumLocalPlayers();
}

void UGameFlowSubsystem::ApplyQualityForPlayerCount(int32 NumPlayers)
{
	// ch.Render.SplitScreenQuality 0: as if there were no presets (what was applied is put back).
	const bool bEnabled = CosmicHotshots::RaceCVars::SplitScreenQuality.GetValueOnGameThread() != 0;
	const int32 Wanted = bEnabled ? NumPlayers : 0;
	if (Wanted == QualityAppliedPlayers)
	{
		return;
	}
	QualityAppliedPlayers = Wanted;

	IConsoleManager& Console = IConsoleManager::Get();
	for (const TPair<FString, FString>& Saved : QualitySavedValues)
	{
		if (IConsoleVariable* Variable = Console.FindConsoleVariable(*Saved.Key))
		{
			Variable->Set(*Saved.Value, ECVF_SetByGameSetting);
		}
	}
	if (!QualitySavedValues.IsEmpty())
	{
		UE_LOG(LogCosmicRace, Log, TEXT("FLOW quality: %d render settings put back"), QualitySavedValues.Num());
	}
	QualitySavedValues.Reset();

	const TArray<FSplitScreenQualityPreset>& Presets = GetDefault<UCosmicHotshotsSettings>()->QualityByPlayerCount;
	if (!Presets.IsValidIndex(Wanted - 1))
	{
		return;
	}
	FString Applied;
	for (const FString& Entry : Presets[Wanted - 1].ConsoleVariables)
	{
		FString Name;
		FString Value;
		IConsoleVariable* Variable = Entry.TrimStartAndEnd().Split(TEXT(" "), &Name, &Value) ? Console.FindConsoleVariable(*Name) : nullptr;
		if (!Variable)
		{
			UE_LOG(LogCosmicRace, Warning, TEXT("FLOW quality: '%s' is not \"console variable value\" (Project Settings > Cosmic Hotshots > Rendering)."), *Entry);
			continue;
		}
		QualitySavedValues.Add(Name, Variable->GetString());
		// Below the console's priority: a value typed in the console (or given to a test) still wins.
		Variable->Set(*Value.TrimStartAndEnd(), ECVF_SetByGameSetting);
		Applied += (Applied.IsEmpty() ? TEXT("") : TEXT(", ")) + Entry;
	}
	if (!Applied.IsEmpty() || Wanted > 1)
	{
		UE_LOG(LogCosmicRace, Log, TEXT("FLOW quality: preset for %d players: %s"), Wanted, Applied.IsEmpty() ? TEXT("(nothing)") : *Applied);
	}
}

bool UGameFlowSubsystem::IsKeyboardForPlayerOne() const
{
	if (GetGameInstance()->GetNumLocalPlayers() > 1)
	{
		return GetDefault<UGameMapsSettings>()->GetSkipAssigningGamepadToPlayer1();
	}
	return SingleRaceSetup.bKeyboardForPlayerOne;
}

void UGameFlowSubsystem::OpenAdventureHub(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const FSoftObjectPath& HubMap = GetDefault<UCosmicHotshotsSettings>()->AdventureHubMap;
	if (!World || !HubMap.IsValid())
	{
		UE_LOG(LogCosmicRace, Warning, TEXT("FLOW adventure hub: no map set (Project Settings > Game > Cosmic Hotshots > Adventure Hub Map)."));
		return;
	}
	// The race is over; the hub is not a race.
	ClearRaceConfig();
	UE_LOG(LogCosmicRace, Log, TEXT("FLOW adventure hub: opening %s"), *HubMap.GetLongPackageName());
	UGameplayStatics::OpenLevel(World, FName(*HubMap.GetLongPackageName()));
}

bool UGameFlowSubsystem::ConsumeRaceSetupRequest()
{
	const bool bRequested = bRaceSetupRequested;
	bRaceSetupRequested = false;
	return bRequested;
}

void UGameFlowSubsystem::StartSingleRace(const UObject* WorldContext)
{
	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();

	FRaceSessionConfig NewConfig = SingleRaceSetup;
	if (NewConfig.HumanCharacters.IsEmpty())
	{
		NewConfig.HumanCharacters.Add(nullptr);
	}
	if (!NewConfig.Track && !Settings->Tracks.IsEmpty())
	{
		NewConfig.Track = Settings->Tracks[0].LoadSynchronous();
	}
	NewConfig.NumAIOpponents = FMath::Clamp(NewConfig.NumAIOpponents, 0, UCosmicHotshotsSettings::MaxGridSize - NewConfig.HumanCharacters.Num());

	NewConfig.HumanCharacters.SetNum(FMath::Min(NewConfig.HumanCharacters.Num(), UCosmicHotshotsSettings::MaxLocalPlayers));
	NewConfig.NumAIOpponents = FMath::Clamp(NewConfig.NumAIOpponents, 0, UCosmicHotshotsSettings::MaxGridSize - NewConfig.HumanCharacters.Num());

	// Rivals: a random draw from the characters nobody drives, made now. Characters stay unique per race.
	TArray<const UCharacterDefinition*> Taken;
	for (const UCharacterDefinition* Human : NewConfig.HumanCharacters)
	{
		Taken.Add(Human);
	}
	int32 Seed = 0;

	// A human after the first who picked nothing gets a free character from the same kind of draw.
	for (int32 PlayerIndex = 1; PlayerIndex < NewConfig.HumanCharacters.Num(); ++PlayerIndex)
	{
		if (!NewConfig.HumanCharacters[PlayerIndex])
		{
			const TArray<const UCharacterDefinition*> Drawn = DrawRivalCharacters(1, Taken, Seed);
			NewConfig.HumanCharacters[PlayerIndex] = Drawn.IsEmpty() ? nullptr : Drawn[0];
			Taken.Add(NewConfig.HumanCharacters[PlayerIndex]);
		}
	}
	FString RivalNames;
	NewConfig.AICharacters.Reset();
	for (const UCharacterDefinition* Rival : DrawRivalCharacters(NewConfig.NumAIOpponents, Taken, Seed))
	{
		RivalNames += (NewConfig.AICharacters.IsEmpty() ? TEXT("") : TEXT(",")) + GetNameSafe(Rival);
		NewConfig.AICharacters.Add(Rival);
	}
	NewConfig.AIDriverSeed = Seed;

	// A Single Race is never an Adventure level.
	if (UAdventureSubsystem* Adventure = UAdventureSubsystem::Get(WorldContext))
	{
		Adventure->ClearCurrentLevel();
	}

	UE_LOG(LogCosmicRace, Log, TEXT("FLOW single race: players=%d keyboardP1=%d player=%s rivals=%d laps=%d difficulty=%d items=%d track=%s seed=%d ai=[%s]"),
		NewConfig.HumanCharacters.Num(), NewConfig.bKeyboardForPlayerOne ? 1 : 0, *GetNameSafe(NewConfig.HumanCharacters[0]), NewConfig.NumAIOpponents, NewConfig.NumLaps, NewConfig.AIDifficulty,
		NewConfig.bItemBoxes ? 1 : 0, *GetNameSafe(NewConfig.Track), Seed, *RivalNames);

	SetRaceConfig(NewConfig);
	StartRace(WorldContext);
}

void UGameFlowSubsystem::OpenMainMenu(const UObject* WorldContext, bool bOpenRaceSetup)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	ClearRaceConfig();
	bRaceSetupRequested = bOpenRaceSetup;
	if (UAdventureSubsystem* Adventure = UAdventureSubsystem::Get(WorldContext))
	{
		Adventure->ClearCurrentLevel();
	}

	const FSoftObjectPath& MenuMap = GetDefault<UCosmicHotshotsSettings>()->MainMenuMap;
	if (!MenuMap.IsValid())
	{
		UE_LOG(LogCosmicRace, Warning, TEXT("FLOW main menu: no map set (Project Settings > Game > Cosmic Hotshots > Main Menu Map); reloading the current map."));
		UGameplayStatics::OpenLevel(World, FName(*UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString=*/true)));
		return;
	}
	UE_LOG(LogCosmicRace, Log, TEXT("FLOW main menu: opening %s"), *MenuMap.GetLongPackageName());
	UGameplayStatics::OpenLevel(World, FName(*MenuMap.GetLongPackageName()));
}

void UGameFlowSubsystem::SetRaceConfig(const FRaceSessionConfig& InConfig)
{
	Config = InConfig;
	bHasConfig = true;
}

void UGameFlowSubsystem::ClearRaceConfig()
{
	Config = FRaceSessionConfig();
	bHasConfig = false;
}

int32 UGameFlowSubsystem::GetConfiguredLaps() const
{
	if (!bHasConfig)
	{
		return 0;
	}
	if (Config.NumLaps > 0)
	{
		return Config.NumLaps;
	}
	return Config.Track ? Config.Track->DefaultLaps : 0;
}

void UGameFlowSubsystem::StartRace(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	// The configured track's map, else the map that is open now (dev: there is only the test track).
	FString MapName = UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString=*/true);
	if (bHasConfig && Config.Track && Config.Track->Map.IsValid())
	{
		MapName = Config.Track->Map.GetLongPackageName();
	}
	UGameplayStatics::OpenLevel(World, FName(*MapName));
}

bool UGameFlowSubsystem::IsWaitingForRaceSetup() const
{
	return !bHasConfig && CosmicHotshots::RaceCVars::SkipMenus.GetValueOnAnyThread() == 0;
}
