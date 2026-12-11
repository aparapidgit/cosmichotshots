// Item system: item boxes, the roulette, each car's single item slot and using items.
//
// Lives on ARaceGameState and runs in the fixed physics step, so collecting and using items
// is identical at every frame rate. Per step it:
//  - brings back boxes whose respawn time is over;
//  - checks every car (in grid order) against the active boxes by distance: no overlap
//    events, those arrive once per frame;
//  - rolls an item from the loot table for the car's race place, with one seeded random
//    stream; a new item REPLACES an unused held one (developer decision);
//  - runs the roulette timers and uses an item when its car pressed the use button.
// Computer drivers use a ready item when its effect says the moment is good (after a short
// reaction time), or anyway once their patience has run out. What happened is handed to the game
// thread as events: boxes hide and reappear, and the HUD shows the slot. This class contains
// no item behaviour: that is UItemEffect.
//
// It also owns the objects items leave on the track (FTrackObject: mine, Wallmesh): every step
// it checks them against where the cars were after the previous step, and the first car that
// sets one off is hit and the object is gone. Projectiles (FItemProjectile) fly in the same step.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Item/TrackObject.h"
#include "Math/RandomStream.h"
#include "ItemSystemComponent.generated.h"

class AItemBox;
class ARaceVehicle;
class UItemDefinition;
class UItemLootTable;
class URaceTrackerComponent;
struct FItemUseContext;
struct FRaceStepView;

UENUM(BlueprintType)
enum class EItemSlotState : uint8
{
	Empty,
	/** A box was just collected: the roulette is running, the item cannot be used yet. */
	Rolling,
	Ready
};

/** One car's item slot. */
USTRUCT(BlueprintType)
struct FItemSlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	EItemSlotState State = EItemSlotState::Empty;

	/** The item in the slot (also during the roulette, which only delays showing it). */
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	TObjectPtr<const UItemDefinition> Item;

	/** Seconds of roulette left. */
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	float RollTimeRemaining = 0.f;

	/** How many times an unused item was replaced by a new box (the HUD animates a change). */
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	int32 ReplaceCount = 0;

	/** The ready item can be used right now (its effect's own condition is met). */
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	bool bUsable = false;

	/** Seconds the item has been ready (a computer driver out of patience uses it anyway). */
	float ReadyTime = 0.f;
	/** Seconds the item has been ready AND worth using (computer drivers take a good moment after a reaction time). */
	float WorthTime = 0.f;
	/** Use-button presses of the car already handled. */
	int32 HandledUsePresses = 0;
};

UENUM(BlueprintType)
enum class EItemEventType : uint8
{
	Pickup,
	/** Pickup that threw away an unused held item. */
	Replace,
	RollDone,
	Use,
	/** The use button was pressed but the item cannot be used now; it stays in the slot. */
	UseBlocked,
	BoxRespawn,
	/** An item left an object on the track (Vehicle = who left it). */
	ObjectPlaced,
	/** A car set an object off (Vehicle = that car); the object is gone. */
	ObjectHit
};

/** Something the item system did in a physics step, for HUD, VFX and audio. */
USTRUCT(BlueprintType)
struct FItemEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	EItemEventType Type = EItemEventType::Pickup;

	/** Car the event is about; null for BoxRespawn. */
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	TObjectPtr<ARaceVehicle> Vehicle;

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	TObjectPtr<const UItemDefinition> Item;

	/** Index of the box (Pickup, Replace, BoxRespawn), else INDEX_NONE. */
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	int32 BoxIndex = INDEX_NONE;

	/** Id of the track object (ObjectPlaced, ObjectHit), else INDEX_NONE. */
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	int32 ObjectId = INDEX_NONE;

	int32 RacerId = INDEX_NONE;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnItemEvent, const FItemEvent&, Event);

UCLASS(ClassGroup = (Race))
class COSMICHOTSHOTSGAME_API UItemSystemComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UItemSystemComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void AsyncPhysicsTickComponent(float DeltaTime, float SimTime) override;

	/** The race tracker that knows the cars and their places. */
	void SetTracker(URaceTrackerComponent* InTracker);

	/** The car's item slot as of the last frame. Game thread. Empty slot when the car is not in the race. */
	FItemSlot GetSlot(const ARaceVehicle* Vehicle) const;

	/** Dev: puts an item straight into a car's slot, ready to use (replaces what was there). Game thread. */
	void GiveItem(ARaceVehicle* Vehicle, const UItemDefinition* Item);

	const UItemLootTable* GetLootTable() const { return LootTable; }

	/**
	 * Which boxes were active (collectable) after the PREVIOUS physics step, by box index (boxes sorted by
	 * name). For code inside another component's physics step (the AI): the same answer whether the item
	 * system has already run its part of the current step or not.
	 */
	const TArray<bool>& GetBoxesActiveForStep(float SimTime) const;

	/**
	 * Leaves an object on the track; it is in play from this step on. Only from inside the item system's
	 * physics step (an item effect's Use). Returns the object's id.
	 */
	int32 AddTrackObject(FTrackObject Object);

	/**
	 * An object asked for from ANOTHER component's physics step (a car's ability): it is placed in the item
	 * system's next step, whichever of the two components steps first. Physics step.
	 */
	void QueueTrackObject(FTrackObject Object, float SimTime);

	/** A new trail (one use of Veyro's ability): its id for FTrackObject::TrailId. Physics step. */
	int32 NewTrailId();

	/**
	 * The trail caught as many cars as it may, in a step BEFORE the one at SimTime (so the answer is the same
	 * whichever of the two components steps first). Physics step.
	 */
	bool IsTrailSpent(int32 TrailId, float SimTime) const;

	/** Fires a projectile; it flies from this step on. Only from inside the item system's physics step. Returns its id. */
	int32 AddProjectile(FItemProjectile Projectile);

	/**
	 * Is a projectile chasing this car? OutGapShare: its gap to the car as a share of the gap it was fired from
	 * (1 = just fired, 0 = at the car). As of the last frame. Game thread.
	 */
	bool GetChase(const ARaceVehicle* Vehicle, float& OutGapShare) const;

	/** The item system's seeded random stream, for an effect that needs chance (the holes of a Wallmesh). Physics step only. */
	FRandomStream& GetStepRandom() { return Random; }
	/** How often the boxes give comeback items in this race against the loot table; settled at the first box. */
	float GetComebackWeightScale();

	/** A computer driver says how patient it is with a held item, as a share of the shared patience (physics step). */
	void SetAIPatienceScale(int32 RacerId, float Scale);

	/**
	 * The objects on the track after the PREVIOUS physics step, and the time their holes moved by then. For code
	 * inside another component's physics step (the AI): the same pattern as GetBoxesActiveForStep.
	 */
	const TArray<FTrackObject>& GetObjectsForStep(float SimTime, double& OutObjectTime) const;

	/** The time the holes of a Wallmesh move by, as of the last physics step. Game thread. */
	double GetObjectTime() const;

	/** Item events, one frame after the physics step that produced them. */
	UPROPERTY(BlueprintAssignable, Category = "Item")
	FOnItemEvent OnItemEvent;

private:
	struct FBoxState
	{
		FVector Location = FVector::ZeroVector;
		/** Seconds until it comes back; 0 = active. */
		float RespawnRemaining = 0.f;
	};

	struct FPendingGive
	{
		TWeakObjectPtr<ARaceVehicle> Vehicle;
		const UItemDefinition* Item = nullptr;
	};

	void GatherBoxes();
	const UItemDefinition* RollItem(int32 Rank, int32 NumRacing, bool bShielded, const UItemDefinition* HeldItem, float GapToLeader);
	/** Fills the context an item effect is asked with. False when the car is not racing (no effect can run). */
	bool MakeUseContext(const FRaceStepView& Race, int32 RacerId, ARaceVehicle* Vehicle, const UItemDefinition* Item, float SimTime, FItemUseContext& OutContext);
	void UseItem(int32 RacerId, ARaceVehicle* Vehicle, const FItemUseContext& Context);
	void AddEvent(EItemEventType Type, int32 RacerId, ARaceVehicle* Vehicle, const UItemDefinition* Item, int32 BoxIndex);
	/** Checks every track object against the cars; the first car that sets one off is hit and the object is removed. */
	void StepTrackObjects(const FRaceStepView& Race, float DeltaTime, float SimTime);
	void SetOffTrackObject(const FTrackObject& Object, const FRaceStepView& Race, int32 RacerId, float Side, float SimTime);
	/** Moves every projectile; one that reaches a car hits it, one that meets a wall, a Wallmesh or a mine is gone. */
	void StepProjectiles(const FRaceStepView& Race, float DeltaTime, float SimTime);
	/** Game thread: shows, moves and removes the projectiles' placeholder actors. */
	void UpdateProjectileActors();
	/** Game thread: shows and removes the objects' placeholder actors. */
	void UpdateObjectActors(const TArray<FTrackObject>& Added, const TArray<int32>& Removed);
	FString GetItemName(const UItemDefinition* Item) const;

	UPROPERTY(Transient)
	TObjectPtr<URaceTrackerComponent> Tracker;

	UPROPERTY(Transient)
	TObjectPtr<const UItemLootTable> LootTable;

	/** Box actors by box index. Game thread. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AItemBox>> BoxActors;
	bool bBoxesGathered = false;

	/** Placeholder actors of the track objects, by object id. Game thread. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<ATrackObjectActor>> ObjectActors;

	/** Placeholder actors of the projectiles, by projectile id, and the projectiles as of this frame. Game thread. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<ATrackObjectActor>> ProjectileActors;
	TArray<FItemProjectileView> FrameProjectiles;

	// Tuning, copied once.
	float RespawnTime = 5.f;
	float RollDuration = 1.5f;
	float PickupRadius = 250.f;
	float AIUseDelay = 1.f;
	float AIUsePatience = 6.f;
	/** Per racer: this driver's share of AIUsePatience (a box hunter uses its item sooner). 1 where nothing was set. */
	TArray<float> AIPatienceScales;

	// Owned by the physics step.
	TArray<FBoxState> Boxes;
	TArray<FItemSlot> Slots;
	TArray<ARaceVehicle*> StepVehicles;
	TArray<FItemEvent> StepEvents;
	FRandomStream Random;
	/** How often the boxes give comeback items in this race, against the loot table (from the race's AI difficulty). */
	float ComebackWeightScale = 1.f;
	bool bComebackScaleResolved = false;
	int32 ConfigDifficulty = INDEX_NONE;
	int32 DefaultDifficulty = 0;
	TArray<float> ComebackScales;
	int64 StepCount = 0;
	/** Test helpers (ch.Test.StartItem, ch.Test.UseItemAt) already done. */
	bool bTestStartItemGiven = false;
	bool bTestUseDone = false;
	double StepTime = 0.0;
	/** Race time of the race view this step works from (for log lines). */
	double StepRaceTime = 0.0;
	/** Objects on the track, oldest first, and what changed in this step. */
	TArray<FTrackObject> Objects;
	TArray<FTrackObject> StepObjectsAdded;
	TArray<int32> StepObjectsRemoved;
	/** Objects other components asked for, waiting for the next step. */
	TArray<FTrackObject> QueuedObjects;
	/** By driver id: seconds for which no trail piece catches this car (it was just caught by one). */
	TArray<float> TrailSpareRemaining;
	/** By trail id - 1: cars the trail caught, and the step time at which it caught its last one (negative = not yet). */
	TArray<int32> TrailHits;
	TArray<float> TrailSpentAt;
	int32 NextObjectId = 0;
	TArray<FItemProjectile> Projectiles;
	TArray<FItemProjectileView> StepProjectileViews;
	/** Box states after the two newest steps (see GetBoxesActiveForStep). */
	TArray<bool> NewestBoxesActive;
	TArray<bool> OlderBoxesActive;
	/** Track objects and their time after the two newest steps (see GetObjectsForStep). */
	TArray<FTrackObject> NewestObjects;
	TArray<FTrackObject> OlderObjects;
	double NewestObjectTime = 0.0;
	double OlderObjectTime = 0.0;
	float NewestBoxesSimTime = 0.f;
	bool bHasBoxView = false;

	// Handed between the threads under the lock.
	TArray<FBoxState> NewBoxes;
	bool bNewBoxes = false;
	TArray<FPendingGive> PendingGives;
	TArray<FItemSlot> PublishedSlots;
	TArray<FItemEvent> PublishedEvents;
	TArray<FTrackObject> PublishedObjectsAdded;
	TArray<int32> PublishedObjectsRemoved;
	double PublishedObjectTime = 0.0;
	TArray<FItemProjectileView> PublishedProjectiles;
	mutable FCriticalSection Lock;
};
