// Race game mode: spawns a race vehicle at a PlayerStart. The race rules (laps,
// ranking, overtakes, results) live in ARaceGameState and its URaceTrackerComponent.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RaceGameMode.generated.h"

UCLASS()
class COSMICHOTSHOTSGAME_API ARaceGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARaceGameMode();

	/**
	 * Picks grid slots in a fixed order (PlayerStarts sorted by name, one per player),
	 * so every run starts from the same place. Proper grid assignment comes with the race manager.
	 */
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	virtual void Tick(float DeltaSeconds) override;

private:
	/**
	 * Test helper (ch.Test.SpawnDummyAhead): spawns a stationary dummy car ahead of the first player's car.
	 * Runs in the first pre-physics tick, before any physics step, so every frame rate gets the same race.
	 */
	void SpawnTestDummy();

	/** Dev: spawns the zones named in ch.Test.SpawnZones. */
	void SpawnTestZones();

	/** Builds the zone table from the zone actors on the map and hands it to every car. */
	void SetupTrackZones();

	/**
	 * Test helper (ch.Test.Bots): fills the free grid slots with test bots that drive the test autopilot,
	 * each with its own line, throttle and roster character. Same first-tick timing as the dummy. NOT the race AI.
	 */
	void SpawnTestBots();

	/**
	 * Grid slot of a human player: drawn by the race's seed when the race was set up in the menus (GetGridOrder),
	 * else join order; the first player's slot can be overridden with ch.Test.PlayerGridSlot.
	 */
	int32 GetPlayerGridSlot(int32 PlayerIndex, int32 NumSlots) const;

	/**
	 * The grid slots in the order they are handed out: humans first (join order), then the computer drivers.
	 * A race set up in the menus shuffles the slots its cars fill (the front ones) by the race's seed, so
	 * nobody always starts in front (developer decision); ch.Race.RandomGrid 0 and a race without a setup
	 * keep front to back.
	 */
	TArray<int32> GetGridOrder(int32 NumSlots) const;

	/** Hides the test track's placeholder cubes for item boxes and, when item boxes are on, puts real AItemBox actors there. */
	void ReplaceItemBoxPlaceholders(bool bItemBoxes);

	/** Puts a stand-by computer driver on every human's car; it takes over when that car has finished the race. */
	void SpawnFinishDrivers();

	/** Grid slots (at most MaxGridSize) the human players did not take, in the order of GetGridOrder. */
	TArray<int32> FindFreeGridSlots();

	/**
	 * Puts computer drivers on the free grid slots: one ARaceVehicle and one ARaceAIController each, with a
	 * character nobody else drives. How many and how good comes from ch.Race.AIOpponents / ch.Race.AIDifficulty
	 * until the race setup menu provides it.
	 */
	void SpawnAIOpponents();

	/** PlayerStarts in grid order (sorted by name). */
	TArray<class APlayerStart*> GetSortedPlayerStarts() const;

	/** Grid slots without a car yet, front to back. Filled once in the first tick. */
	TArray<int32> FreeGridSlots;

	/** The first tick has put the test cars and the computer drivers on the grid. */
	bool bGridFilled = false;
};
