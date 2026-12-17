// Item definition and item effect: what an item box can give and what using it does.
//
// The placeholder item "Empty" has no effect class: using it does nothing. A real power-up
// needs only: a UItemDefinition asset (a subclass of UItemDefinition when the item has values
// of its own), a UItemEffect subclass, and an entry in the loot table. Boxes, HUD and vehicle
// code stay untouched.
//
// An effect is asked three things inside the item system's fixed physics step, like an active
// ability: "can you be used now?" (CanUse; an item that cannot stays in the slot), "do it"
// (Use), and for computer drivers "is NOW a good moment?" (IsWorthUsing). It sees the race as
// it was after the previous step and acts on cars only through what they apply in their own
// next step: the modifier stack's queue and the remote effects of UVehicleAbilityComponent
// (pull, move, Energy Core change, loss of control). That holds for the user's own car too:
// the item system does not step with the car.

#pragma once

#include "CoreMinimal.h"
#include "Ability/ActiveAbility.h"
#include "Engine/DataAsset.h"
#include "Vehicle/HitReaction.h"
#include "ItemDefinition.generated.h"

class ARaceVehicle;
class UItemDefinition;
class UItemSystemComponent;
class UTexture2D;

/**
 * What a weapon item does to the car it hits (developer decision): the car spins around its own axis
 * on the track, slides a little to the side, has no control for two to three seconds and straightens.
 */
USTRUCT(BlueprintType)
struct FItemHit
{
	GENERATED_BODY()

	/** Seconds without control (reduced grip and steering) while the car spins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float ControlLossTime = 3.f;

	/** Turns around its own axis in that time (display only: the car comes out pointing the way it went in). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float SpinTurns = 2.f;

	/** Share of its speed the car keeps: a hit car nearly stops (developer decision, 2026-12-12; it was 0.6). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpeedKeep = 0.2f;

	/** How the hit car is shown while it has no control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
	EHitReaction Reaction = EHitReaction::Bounce;

	/**
	 * Sideways push (cm/s), away from whoever hit the car. Strong (developer decision): the car is thrown out
	 * of the lane, so the driver who hit it does not run into it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float SlideSpeed = 1200.f;

	/** The push goes the other way when the wall on its side is nearer than this (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float SlideMinRoom = 500.f;

	/**
	 * While it spins the car is easy to push aside (developer decision): multiplier of its Stability and its
	 * RamPower, so a car that runs into it shoves it away and loses little speed itself.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float ContactWeight = 0.4f;

	/**
	 * Share of its thrust (throttle and boost) the car has while it spins. Low, so the car does not win its
	 * speed back before the spin is over (developer: the recovery was too quick).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ThrustShare = 0.2f;
};

/**
 * What an item effect sees when it is asked and when it is used: the race, the rivals and the
 * queues of FAbilityContext, plus the car and the item. Modifiers (the car's own stack) is
 * always null here: queue on the user's own car with QueueModifierOn(RacerId, ...).
 */
struct FItemUseContext : public FAbilityContext
{
	/** The car that holds the item. */
	ARaceVehicle* User = nullptr;
	/** The item's definition: its values. */
	const UItemDefinition* Item = nullptr;
	/** The item system: where an item leaves an object on the track (a mine, a Wallmesh). */
	UItemSystemComponent* Items = nullptr;

	/** Hits another driver's car (applied in its next step; a shield absorbs it). Side: +1 = spins and slides to the right, -1 = to the left. */
	bool QueueHitOn(int32 OtherId, const FItemHit& Hit, float Side) const;
};

/**
 * What an item does. One subclass per power-up, used through its class default object: it keeps
 * no state of its own, every value comes from the item's definition (GetItemAs).
 */
UCLASS(Abstract)
class COSMICHOTSHOTSGAME_API UItemEffect : public UObject
{
	GENERATED_BODY()

public:
	/** Can the item be used right now? When not, a press of the use button keeps it in the slot. */
	virtual bool CanUse(const FItemUseContext& Context) const { return true; }

	/** Use it. Called only when CanUse said yes in the same step. */
	virtual void Use(const FItemUseContext& Context) const PURE_VIRTUAL(UItemEffect::Use, );

	/** Computer drivers: is now a good moment? Asked only when CanUse said yes in the same step. */
	virtual bool IsWorthUsing(const FItemUseContext& Context) const { return true; }

protected:
	template <typename DefinitionType>
	static const DefinitionType* GetItemAs(const FItemUseContext& Context) { return CastChecked<DefinitionType>(Context.Item); }
};

UCLASS(BlueprintType)
class COSMICHOTSHOTSGAME_API UItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Short id for debug commands and logs, e.g. "Empty". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FText DisplayName;

	/** Icon for the HUD item slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	TSoftObjectPtr<UTexture2D> Icon;

	/** How common the item is: multiplies its weight in every loot table entry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0.0"))
	float RarityWeight = 1.f;

	/** What using the item does. Empty = placeholder item: nothing happens, only a log line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	TSubclassOf<UItemEffect> EffectClass;

	/** Best and worst race place that can get this item (1 = leader). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "1"))
	int32 MinRank = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "1"))
	int32 MaxRank = 8;

	/** A box never gives this item to the car in last place (developer decision for the mine: nobody is behind to drive over it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	bool bNotForLastPlace = false;

	/** A box never gives this item to a car that has a shield: one running, or this item unused in its slot (developer decision for the shield). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	bool bNotWhileShielded = false;

	/**
	 * A box gives this item only to a car at least this far (cm along the track) behind the leader. 0 = no rule.
	 * Developer decision for the comeback items: not in the pack after the start, only once the car is far behind.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0.0"))
	float MinGapToLeader = 0.f;

	/**
	 * A comeback item (Dark Stratus, Timeless Speed): it reaches the cars at the front from far behind. The
	 * race's AI difficulty scales how often a box gives one (UAIDifficultyData::ComebackItemWeightScale).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	bool bComebackItem = false;

	/**
	 * Can a box give this item to a car in this race place, of this many cars racing, with a shield running or not,
	 * holding this item (unused, may be null), this far (cm along the track) behind the leader?
	 */
	bool CanBeGiven(int32 Rank, int32 NumRacing, bool bShielded, const UItemDefinition* HeldItem, float GapToLeader) const
	{
		return Rank >= MinRank && Rank <= MaxRank
			&& GapToLeader >= MinGapToLeader
			&& !(bNotForLastPlace && NumRacing > 1 && Rank >= NumRacing)
			&& !(bNotWhileShielded && (bShielded || HeldItem == this));
	}

	/**
	 * An item fired straight ahead says how far it reaches (cm) and how far to each side it still hits (cm),
	 * so the car can show its holder roughly where it will hit. False = no aim indicator.
	 */
	virtual bool GetAimIndicator(float& OutRange, float& OutHalfWidth) const { return false; }
};
