#include "Game/RaceGameMode.h"

#include "CosmicHotshotsGame.h"
#include "AI/AIDifficultyData.h"
#include "AI/RaceAIController.h"
#include "Character/CharacterDefinition.h"
#include "Race/RaceDebug.h"
#include "Debug/RaceDebugHUD.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Game/GameFlowSubsystem.h"
#include "Engine/GameInstance.h"
#include "Item/ItemBox.h"
#include "GameFramework/PlayerController.h"
#include "Vehicle/VehicleDebug.h"
#include "GameFramework/PlayerStart.h"
#include "Player/RacePlayerController.h"
#include "Race/RaceGameState.h"
#include "Race/RacePlayerState.h"
#include "Vehicle/HoverMovementComponent.h"
#include "Vehicle/RaceVehicle.h"
#include "Race/TrackSplineActor.h"
#include "Race/TrackSplineTable.h"
#include "Zone/TrackZoneActor.h"
#include "Zone/TrackZoneDefinition.h"
#include "Zone/TrackZoneTable.h"
#include "Zone/VehicleZoneComponent.h"

namespace
{
	const FName ItemBoxPlaceholderTag(TEXT("ItemBox"));

	/** Seeds of the drivers that take over human cars after the finish (grid slots use 0..7). */
	constexpr int32 FinishDriverSeedBase = 100;

	/** Mixed into the race's seed for the grid draw, so it is not the same draw as the drivers' or the styles'. */
	constexpr uint32 GridOrderSalt = 0x47524944u;
}

ARaceGameMode::ARaceGameMode()
{
	DefaultPawnClass = ARaceVehicle::StaticClass();
	PlayerControllerClass = ARacePlayerController::StaticClass();
	GameStateClass = ARaceGameState::StaticClass();
	PlayerStateClass = ARacePlayerState::StaticClass();

	// Dev-only boost meter until the real UMG HUD exists (Phase 2).
	HUDClass = ARaceDebugHUD::StaticClass();

	// Test helpers only; the tick does nothing else.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void ARaceGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bGridFilled)
	{
		return;
	}
	bGridFilled = true;

	// The race setup: from the menus (UGameFlowSubsystem) when there is one, else from the dev console variables.
	const UGameFlowSubsystem* Flow = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	const bool bHasConfig = Flow && Flow->HasRaceConfig();
	const bool bWaitingForSetup = Flow && Flow->IsWaitingForRaceSetup();

	const bool bItemBoxes = !bWaitingForSetup
		&& (bHasConfig ? Flow->GetRaceConfig().bItemBoxes : CosmicHotshots::RaceCVars::ItemBoxes.GetValueOnGameThread() != 0);
	ReplaceItemBoxPlaceholders(bItemBoxes);
	if (bWaitingForSetup)
	{
		// The player is still choosing (character select): the grid stays empty and nothing starts.
		return;
	}

	// Local multiplayer: one local player per human of the setup. A player added here gets a controller and a
	// car on the next grid slot at once, so every human's car exists before the first physics step.
	if (UGameFlowSubsystem* MutableFlow = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameFlowSubsystem>() : nullptr)
	{
		const int32 WantedPlayers = bHasConfig ? Flow->GetRaceConfig().HumanCharacters.Num() : CosmicHotshots::RaceCVars::LocalPlayers.GetValueOnGameThread();
		const bool bKeyboardForPlayerOne = bHasConfig ? Flow->GetRaceConfig().bKeyboardForPlayerOne : CosmicHotshots::RaceCVars::KeyboardPlayerOne.GetValueOnGameThread() != 0;
		const int32 NumPlayers = MutableFlow->SetLocalPlayerCount(WantedPlayers, bKeyboardForPlayerOne);
		if (NumPlayers > 1)
		{
			UE_LOG(LogCosmicRace, Log, TEXT("FLOW local players: %d humans in this race"), NumPlayers);
		}
	}

	// Characters the humans picked. Without a setup (dev), every human after the first takes the next race
	// character nobody drives, so characters stay unique per race.
	{
		TArray<const UCharacterDefinition*> FreeCharacters = GetDefault<UCosmicHotshotsSettings>()->GetRaceCharacters();
		int32 PlayerIndex = 0;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It, ++PlayerIndex)
		{
			ARaceVehicle* HumanVehicle = It->IsValid() ? Cast<ARaceVehicle>((*It)->GetPawn()) : nullptr;
			if (!HumanVehicle)
			{
				continue;
			}
			if (bHasConfig)
			{
				const TArray<TObjectPtr<const UCharacterDefinition>>& Picked = Flow->GetRaceConfig().HumanCharacters;
				if (Picked.IsValidIndex(PlayerIndex) && Picked[PlayerIndex])
				{
					HumanVehicle->SetCharacter(Picked[PlayerIndex]);
				}
			}
			else if (PlayerIndex > 0 && !FreeCharacters.IsEmpty())
			{
				HumanVehicle->SetCharacter(FreeCharacters[0]);
			}
			FreeCharacters.Remove(HumanVehicle->GetCharacter());
		}
	}

#if !UE_BUILD_SHIPPING
	{

		// Test helper (ch.Test.PlayerCharacter): here, before the first physics step, when the console
		// variable was set before the race started (-ExecCmds). Set later, the vehicle's own test helper applies it.
		const int32 PlayerCharacterIndex = CosmicHotshots::VehicleCVars::PlayerCharacter.GetValueOnGameThread();
		const APlayerController* FirstPlayer = GetWorld()->GetFirstPlayerController();
		if (ARaceVehicle* PlayerVehicle = FirstPlayer ? Cast<ARaceVehicle>(FirstPlayer->GetPawn()) : nullptr; PlayerVehicle && PlayerCharacterIndex >= 0)
		{
			PlayerVehicle->SetCharacter(GetDefault<UCosmicHotshotsSettings>()->FindCharacter(FString::FromInt(PlayerCharacterIndex)));
		}

		// Test helper (ch.Test.PlayerGridSlot): the console variable is not loaded yet when the player's
		// car is spawned, so move the car to its slot now, still before the first physics step.
		const TArray<APlayerStart*> Starts = GetSortedPlayerStarts();
		APawn* PlayerPawn = FirstPlayer ? FirstPlayer->GetPawn() : nullptr;
		if (PlayerPawn && !Starts.IsEmpty() && CosmicHotshots::VehicleCVars::PlayerGridSlot.GetValueOnGameThread() >= 0)
		{
			const APlayerStart* Slot = Starts[GetPlayerGridSlot(0, Starts.Num())];
			PlayerPawn->SetActorLocationAndRotation(Slot->GetActorLocation(), Slot->GetActorRotation(), false, nullptr, ETeleportType::ResetPhysics);
		}

	}
#endif

	{
		int32 HumanIndex = 0;
		const int32 NumGridSlots = FMath::Min(GetSortedPlayerStarts().Num(), UCosmicHotshotsSettings::MaxGridSize);
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It && NumGridSlots > 0; ++It, ++HumanIndex)
		{
			UE_LOG(LogCosmicRace, Log, TEXT("GRID %s slot=%d driver=human"), *GetNameSafe(It->IsValid() ? (*It)->GetPawn() : nullptr), GetPlayerGridSlot(HumanIndex, NumGridSlots));
		}
	}

	// The rest of the grid, in the first pre-physics tick: every car exists before the first physics step.
	FreeGridSlots = FindFreeGridSlots();
#if !UE_BUILD_SHIPPING
	SpawnTestBots();
#endif
	SpawnAIOpponents();
	SpawnFinishDrivers();
#if !UE_BUILD_SHIPPING
	SpawnTestDummy();
	SpawnTestZones();
#endif
	// Last: every car and every zone exists by now.
	SetupTrackZones();
}

void ARaceGameMode::SpawnTestZones()
{
#if !UE_BUILD_SHIPPING
	const FString Wanted = CosmicHotshots::RaceCVars::SpawnZones.GetValueOnGameThread();
	const TSharedPtr<const FTrackSplineTable> Track = ATrackSplineActor::FindTable(GetWorld());
	if (Wanted.IsEmpty() || !Track.IsValid() || !Track->IsValid())
	{
		return;
	}

	constexpr float MetresToCm = 100.f;
	TArray<FString> Entries;
	Wanted.ParseIntoArray(Entries, TEXT("/"));
	for (const FString& Entry : Entries)
	{
		FString TypeName;
		FString PlaceText;
		if (!Entry.Split(TEXT("@"), &TypeName, &PlaceText))
		{
			continue;
		}
		TArray<FString> Place;
		PlaceText.ParseIntoArray(Place, TEXT(":"));
		const float Distance = Place.IsValidIndex(0) ? FCString::Atof(*Place[0]) * MetresToCm : 0.f;
		const float Sideways = Place.IsValidIndex(1) ? FCString::Atof(*Place[1]) * MetresToCm : 0.f;
		const float Turned = Place.IsValidIndex(2) ? FCString::Atof(*Place[2]) : 0.f;

		// The zone types are the project's assets /Game/Data/Zones/DA_Zone_<Type>.
		const FString AssetPath = FString::Printf(TEXT("/Game/Data/Zones/DA_Zone_%s.DA_Zone_%s"), *TypeName, *TypeName);
		const UTrackZoneDefinition* Definition = LoadObject<UTrackZoneDefinition>(nullptr, *AssetPath);
		if (!Definition)
		{
			UE_LOG(LogCosmicRace, Warning, TEXT("ch.Test.SpawnZones: no zone type %s (%s)."), *TypeName, *AssetPath);
			continue;
		}

		const FTrackFrame Frame = Track->GetFrameAtDistance(Distance);
		FRotator Rotation = Frame.Direction.GetSafeNormal2D().Rotation();
		Rotation.Yaw += Turned;
		ATrackZone* Zone = GetWorld()->SpawnActor<ATrackZone>(ATrackZone::StaticClass(), Frame.Location + Frame.Right * Sideways, Rotation);
		if (Zone)
		{
			Zone->SetDefinition(Definition);
		}
	}
#endif
}

void ARaceGameMode::SetupTrackZones()
{
	const TSharedPtr<const FTrackSplineTable> Track = ATrackSplineActor::FindTable(GetWorld());
	if (!Track.IsValid() || !Track->IsValid())
	{
		return;
	}

	// Zones in a fixed order (by name), so every run of a race sees the same list.
	TArray<ATrackZone*> ZoneActors;
	for (TActorIterator<ATrackZone> It(GetWorld()); It; ++It)
	{
		if (It->GetDefinition())
		{
			ZoneActors.Add(*It);
		}
	}
	if (ZoneActors.IsEmpty())
	{
		return;
	}
	ZoneActors.Sort([](const ATrackZone& A, const ATrackZone& B) { return A.GetName() < B.GetName(); });

	const TSharedRef<FTrackZoneTable> Table = MakeShared<FTrackZoneTable>();
	for (int32 Index = 0; Index < ZoneActors.Num(); ++Index)
	{
		ATrackZone* Actor = ZoneActors[Index];
		const UTrackZoneDefinition* Definition = Actor->GetDefinition();
		const FTrackProjection Projection = Track->Project(Actor->GetActorLocation());

		FTrackZoneEntry& Entry = Table->Zones.AddDefaulted_GetRef();
		Entry.Definition = Definition;
		Entry.Name = Actor->GetName();
		Entry.TrackDistance = Projection.Distance;
		Entry.Lateral = Projection.LateralOffset;
		Entry.HalfWidth = Definition->HalfWidth > 0.f ? Definition->HalfWidth : Track->GetHalfWidthAt(Projection.Distance);
		Entry.WorldLocation = Actor->GetActorLocation();
		Entry.ArrowDirection = Actor->GetActorForwardVector().GetSafeNormal2D();
		Entry.Seed = Index;
		Actor->SetTrackPlacement(Entry.Seed, Entry.HalfWidth, Projection.Direction);

		UE_LOG(LogCosmicRace, Log, TEXT("ZONE_SETUP %s type=%s dist=%.0f lateral=%.0f"),
			*Entry.Name, *Definition->GetName(), Entry.TrackDistance, Entry.Lateral);
	}

	const ARaceGameState* RaceState = GetGameState<ARaceGameState>();
	URaceTrackerComponent* Tracker = RaceState ? RaceState->GetTracker() : nullptr;
	for (TActorIterator<ARaceVehicle> It(GetWorld()); It; ++It)
	{
		It->GetZones()->SetZones(Table, Track, Tracker);
	}
}

void ARaceGameMode::SpawnTestDummy()
{
#if !UE_BUILD_SHIPPING
	using namespace CosmicHotshots;

	const float DummyDistance = VehicleCVars::SpawnDummyAhead.GetValueOnGameThread();
	const APlayerController* FirstPlayer = GetWorld()->GetFirstPlayerController();
	const APawn* PlayerPawn = FirstPlayer ? FirstPlayer->GetPawn() : nullptr;
	if (DummyDistance <= 0.f || !PlayerPawn)
	{
		return;
	}

	const FVector Location = PlayerPawn->GetActorLocation()
		+ PlayerPawn->GetActorForwardVector() * DummyDistance
		+ PlayerPawn->GetActorRightVector() * VehicleCVars::DummyLateralOffset.GetValueOnGameThread();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ARaceVehicle* Dummy = GetWorld()->SpawnActor<ARaceVehicle>(PlayerPawn->GetClass(), Location,
		PlayerPawn->GetActorRotation() + FRotator(0.0, VehicleCVars::DummyYawOffset.GetValueOnGameThread(), 0.0), SpawnParameters);

	const int32 DummyCharacterIndex = VehicleCVars::DummyCharacter.GetValueOnGameThread();
	if (Dummy && DummyCharacterIndex >= 0)
	{
		Dummy->SetCharacter(GetDefault<UCosmicHotshotsSettings>()->FindCharacter(FString::FromInt(DummyCharacterIndex)));
	}
#endif
}

void ARaceGameMode::SpawnTestBots()
{
#if !UE_BUILD_SHIPPING
	using namespace CosmicHotshots;

	// Each bot drives its own line beside the centre and a slightly different throttle, so the
	// field spreads out and the faster ones catch and overtake the slower ones.
	static constexpr float BotLateralOffsets[] = { 400.f, -400.f, 150.f, -150.f, 650.f, -650.f, 0.f };
	static constexpr float BotThrottleScales[] = { 1.f, 0.97f, 0.94f, 0.99f, 0.96f, 0.93f, 0.98f };
	static_assert(UE_ARRAY_COUNT(BotLateralOffsets) == UE_ARRAY_COUNT(BotThrottleScales));

	const int32 RequestedBots = FMath::Clamp(VehicleCVars::TestBots.GetValueOnGameThread(), 0, static_cast<int32>(UE_ARRAY_COUNT(BotLateralOffsets)));
	if (RequestedBots == 0)
	{
		return;
	}

	const TArray<APlayerStart*> Starts = GetSortedPlayerStarts();
	const UClass* VehicleClass = DefaultPawnClass ? DefaultPawnClass.Get() : ARaceVehicle::StaticClass();
	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();
	const int32 NumCharacters = Settings->Characters.Num();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	int32 Spawned = 0;
	for (int32 Bot = 0; Bot < RequestedBots; ++Bot)
	{
		if (FreeGridSlots.IsEmpty())
		{
			UE_LOG(LogCosmicVehicle, Warning, TEXT("ch.Test.Bots: only %d free grid slots, %d bots requested."), Spawned, RequestedBots);
			break;
		}
		const int32 Slot = FreeGridSlots[0];
		FreeGridSlots.RemoveAt(0);

		ARaceVehicle* BotVehicle = GetWorld()->SpawnActor<ARaceVehicle>(const_cast<UClass*>(VehicleClass),
			Starts[Slot]->GetActorLocation(), Starts[Slot]->GetActorRotation(), SpawnParameters);
		if (!BotVehicle)
		{
			continue;
		}
		if (NumCharacters > 0)
		{
			// ch.Test.BotCharacter: every bot the same roster character; negative = one after the other through the roster.
			const int32 BotCharacter = VehicleCVars::BotCharacter.GetValueOnGameThread();
			BotVehicle->SetCharacter(Settings->FindCharacter(FString::FromInt(BotCharacter >= 0 ? BotCharacter : (Bot + 1) % NumCharacters)));
		}
		BotVehicle->GetHoverMovement()->SetTestBot(BotLateralOffsets[Bot], BotThrottleScales[Bot]);
		++Spawned;
	}
#endif
}

void ARaceGameMode::ReplaceItemBoxPlaceholders(bool bItemBoxes)
{
	// The test track marks its item box spots with plain cubes tagged "ItemBox" (and the map has them with
	// collision on). They never stay in a race: each one is hidden and, when item boxes are on, a real
	// AItemBox takes its place. Levels built with AItemBox / AItemBoxCluster actors need none of this.
	TArray<AActor*> Placeholders;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(ItemBoxPlaceholderTag) && !It->IsA<AItemBox>())
		{
			Placeholders.Add(*It);
		}
	}
	// Fixed order, so box indices are the same in every run.
	Placeholders.Sort([](const AActor& A, const AActor& B) { return A.GetName() < B.GetName(); });

	for (AActor* Placeholder : Placeholders)
	{
		Placeholder->SetActorEnableCollision(false);
		Placeholder->SetActorHiddenInGame(true);
		if (bItemBoxes)
		{
			GetWorld()->SpawnActor<AItemBox>(AItemBox::StaticClass(), Placeholder->GetActorLocation(), FRotator::ZeroRotator);
		}
	}

	if (!bItemBoxes)
	{
		// "Item boxes off": boxes placed in the level directly go too.
		for (TActorIterator<AItemBox> It(GetWorld()); It; ++It)
		{
			It->Destroy();
		}
	}
}

TArray<int32> ARaceGameMode::FindFreeGridSlots()
{
	// Slots the human players did not take (ChoosePlayerStart), in the order they are handed out, at most MaxGridSize slots in all.
	const int32 NumSlots = FMath::Min(GetSortedPlayerStarts().Num(), UCosmicHotshotsSettings::MaxGridSize);
	TArray<int32> FreeSlots;
	for (const int32 Slot : GetGridOrder(NumSlots))
	{
		bool bTaken = false;
		for (int32 PlayerIndex = 0; PlayerIndex < GetNumPlayers(); ++PlayerIndex)
		{
			bTaken |= GetPlayerGridSlot(PlayerIndex, NumSlots) == Slot;
		}
		if (!bTaken)
		{
			FreeSlots.Add(Slot);
		}
	}
	return FreeSlots;
}

void ARaceGameMode::SpawnAIOpponents()
{
	using namespace CosmicHotshots;

	const UGameFlowSubsystem* Flow = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	const bool bHasConfig = Flow && Flow->HasRaceConfig();
	const int32 Requested = FMath::Clamp(bHasConfig ? Flow->GetRaceConfig().NumAIOpponents : RaceCVars::AIOpponents.GetValueOnGameThread(),
		0, UCosmicHotshotsSettings::MaxGridSize - 1);
	if (Requested == 0)
	{
		return;
	}

	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();
	const int32 DifficultyIndex = bHasConfig ? Flow->GetRaceConfig().AIDifficulty : RaceCVars::AIDifficulty.GetValueOnGameThread();
	const UAIDifficultyData* Difficulty = Settings->GetAIDifficulty(DifficultyIndex >= 0 ? DifficultyIndex : Settings->DefaultAIDifficulty);

	// Characters are unique per race: skip the ones the humans drive. Roster entries without a passive are
	// the dev test characters, not racers.
	TArray<const UCharacterDefinition*> Available;
	for (const TSoftObjectPtr<UCharacterDefinition>& Entry : Settings->Characters)
	{
		const UCharacterDefinition* Candidate = Entry.LoadSynchronous();
		if (!Candidate || !Candidate->PassiveDefinition)
		{
			continue;
		}
		bool bTaken = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const ARaceVehicle* HumanVehicle = It->IsValid() ? Cast<ARaceVehicle>((*It)->GetPawn()) : nullptr;
			bTaken |= HumanVehicle && HumanVehicle->GetCharacter() == Candidate;
		}
		if (!bTaken)
		{
			Available.Add(Candidate);
		}
	}

	const TArray<APlayerStart*> Starts = GetSortedPlayerStarts();
	UClass* VehicleClass = DefaultPawnClass ? DefaultPawnClass.Get() : ARaceVehicle::StaticClass();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

#if !UE_BUILD_SHIPPING
	// Test helper (ch.Test.GridSeed): the slots these drivers fill, shuffled.
	if (const int32 GridSeed = RaceCVars::TestGridSeed.GetValueOnGameThread(); GridSeed != 0 && !bHasConfig)
	{
		FRandomStream Stream(static_cast<int32>(MurmurFinalize32(static_cast<uint32>(GridSeed))));
		for (int32 Index = FMath::Min(Requested, FreeGridSlots.Num()) - 1; Index > 0; --Index)
		{
			FreeGridSlots.Swap(Index, Stream.RandRange(0, Index));
		}
	}
#endif

	TArray<ARaceAIController*> Drivers;
	for (int32 Index = 0; Index < Requested; ++Index)
	{
		if (FreeGridSlots.IsEmpty())
		{
			UE_LOG(LogCosmicRace, Warning, TEXT("ch.Race.AIOpponents: no free grid slot for computer driver %d of %d."), Index + 1, Requested);
			break;
		}
		const int32 Slot = FreeGridSlots[0];
		FreeGridSlots.RemoveAt(0);

		ARaceVehicle* Vehicle = GetWorld()->SpawnActor<ARaceVehicle>(VehicleClass,
			Starts[Slot]->GetActorLocation(), Starts[Slot]->GetActorRotation(), SpawnParameters);
		ARaceAIController* Driver = Vehicle ? GetWorld()->SpawnActor<ARaceAIController>(SpawnParameters) : nullptr;
		if (!Driver)
		{
			continue;
		}
		// The setup names the rivals' characters (menus draw them); without that, the free roster characters in order.
		const UCharacterDefinition* SetupCharacter = bHasConfig && Flow->GetRaceConfig().AICharacters.IsValidIndex(Index)
			? Flow->GetRaceConfig().AICharacters[Index].Get() : nullptr;
		// ch.Test.AICharacter: every computer driver the same roster character (to compare the characters with one driver).
		const int32 TestCharacter = RaceCVars::TestAICharacter.GetValueOnGameThread();
		if (TestCharacter >= 0)
		{
			Vehicle->SetCharacter(GetDefault<UCosmicHotshotsSettings>()->FindCharacter(FString::FromInt(TestCharacter)));
		}
		else if (SetupCharacter)
		{
			Vehicle->SetCharacter(SetupCharacter);
		}
		else if (!Available.IsEmpty())
		{
			Vehicle->SetCharacter(Available[Index % Available.Num()]);
		}
		// The grid slot and the race's own seed make the driver: the same race setup always gives the same
		// drivers, and another race puts different ones on the same slots.
		Driver->Configure(Difficulty, bHasConfig ? static_cast<int32>(HashCombineFast(::GetTypeHash(Flow->GetRaceConfig().AIDriverSeed), ::GetTypeHash(Slot))) : Slot);
		Driver->Possess(Vehicle);
		Drivers.Add(Driver);
		UE_LOG(LogCosmicRace, Log, TEXT("GRID %s slot=%d driver=computer"), *Vehicle->GetName(), Slot);
	}
	// For the Debug switch "random styles": every driver also learns the style it would drive with then.
	ARaceAIController::AssignShuffledStyles(Drivers, bHasConfig ? static_cast<int32>(::GetTypeHash(Flow->GetRaceConfig().AIDriverSeed)) : 0);
}

void ARaceGameMode::SpawnFinishDrivers()
{
	// One computer driver stands by on every human's car and takes it over when that car has finished,
	// so it keeps driving instead of sitting on the track (developer decision).
	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();
	const UAIDifficultyData* Difficulty = Settings->GetAIDifficulty(Settings->DefaultAIDifficulty);

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	int32 PlayerIndex = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It, ++PlayerIndex)
	{
		ARaceVehicle* HumanVehicle = It->IsValid() ? Cast<ARaceVehicle>((*It)->GetPawn()) : nullptr;
		ARaceAIController* Driver = HumanVehicle ? GetWorld()->SpawnActor<ARaceAIController>(SpawnParameters) : nullptr;
		if (Driver)
		{
			Driver->Configure(Difficulty, FinishDriverSeedBase + PlayerIndex);
			Driver->DriveAfterFinish(HumanVehicle);
		}
	}
}

TArray<APlayerStart*> ARaceGameMode::GetSortedPlayerStarts() const
{
	TArray<APlayerStart*> Starts;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Starts.Add(*It);
	}
	Starts.Sort([](const APlayerStart& A, const APlayerStart& B)
	{
		return A.GetName() < B.GetName();
	});
	return Starts;
}

AActor* ARaceGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	const TArray<APlayerStart*> Starts = GetSortedPlayerStarts();
	if (Starts.IsEmpty())
	{
		return Super::ChoosePlayerStart_Implementation(Player);
	}

	// One slot per player, in join order.
	return Starts[GetPlayerGridSlot(FMath::Max(GetNumPlayers() - 1, 0), Starts.Num())];
}

TArray<int32> ARaceGameMode::GetGridOrder(int32 NumSlots) const
{
	TArray<int32> Order;
	for (int32 Slot = 0; Slot < NumSlots; ++Slot)
	{
		Order.Add(Slot);
	}
	const UGameFlowSubsystem* Flow = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	if (!Flow || !Flow->HasRaceConfig() || CosmicHotshots::RaceCVars::RandomGrid.GetValueOnGameThread() == 0)
	{
		return Order;
	}
	// Only the slots the race's cars fill are shuffled, so a small grid still stands at the front.
	const FRaceSessionConfig& Config = Flow->GetRaceConfig();
	const int32 NumCars = FMath::Clamp(FMath::Max(Config.HumanCharacters.Num(), 1) + Config.NumAIOpponents, 0, NumSlots);
	FRandomStream Stream(static_cast<int32>(MurmurFinalize32(HashCombineFast(::GetTypeHash(Config.AIDriverSeed), GridOrderSalt))));
	for (int32 Index = NumCars - 1; Index > 0; --Index)
	{
		Order.Swap(Index, Stream.RandRange(0, Index));
	}
	return Order;
}

int32 ARaceGameMode::GetPlayerGridSlot(int32 PlayerIndex, int32 NumSlots) const
{
#if !UE_BUILD_SHIPPING
	// Test helper: the first player can start from any slot (e.g. the last one, to test comeback passives).
	const int32 TestSlot = CosmicHotshots::VehicleCVars::PlayerGridSlot.GetValueOnGameThread();
	if (PlayerIndex == 0 && TestSlot >= 0)
	{
		return TestSlot % NumSlots;
	}
#endif
	return GetGridOrder(NumSlots)[PlayerIndex % NumSlots];
}
