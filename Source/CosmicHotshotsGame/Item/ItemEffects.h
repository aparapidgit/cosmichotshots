// The power-ups: one definition class (the item's values) and one effect class (what it does)
// per item. The assets are /Game/Data/Items/DA_Item_<Item>, written by
// Scripts/create_item_assets.py. All values are placeholders to be tuned by playtesting.
//
//  - Jet Boost: drives the car like the boost for a few seconds, separate from the Energy Core
//    (nothing is added to the meter or taken from it).
//  - Energy Cell (shown to the player as "Energy Core"): fills whole segments of the Energy
//    Core; it cannot be used while the meter has no room for all of them.
//  - Shield: the car loses no control and no boost to hits, with a stronger Ram, until its
//    longest time is over or something aimed at it (meteor, zone, rival's item) hits it: that
//    hit is absorbed whole and ends the shield. Walls and cars do not end it.
//  - Laser Pulse: an instant beam straight ahead of the car's nose. The first car within its
//    reach and within a tolerance to either side is hit (FItemHit). A wall ends the beam.
//  - Mine: left on the track behind the car. It stays until the first car drives over it
//    (its owner included); that car is hit (FItemHit).
//  - Wallmesh: a hologram wall left behind the car across the whole track, with holes that
//    move sideways. It stays until the first car goes through the wall itself and not through
//    a hole; that car is hit (FItemHit, two seconds without control).
//  - Buzznuka: a homing projectile. It picks the nearest car ahead along the track by itself
//    and chases it along the track; the first car in its way is hit (FItemHit). A corner too
//    tight for it, a Wallmesh or a mine stops it. It locks only on a car clearly AHEAD, never
//    on one alongside or behind; fired with no such car it flies straight, swaying a little,
//    into nothing (developer decision), and the first bend carries it into the wall.
//  - Dark Stratus: a ball that flies fast along the track from the car that fired it to the
//    leader. Every car it passes is disturbed for a moment (a short FItemHit). Nothing on the
//    track stops it. For the cars at the back (developer decision).
//  - Timeless Speed: the cars ahead of the user are slowed for a few seconds and have no control
//    meanwhile (no spin); the cars behind are spared. For the cars at the back (developer decision).

#pragma once

#include "CoreMinimal.h"
#include "Item/ItemDefinition.h"
#include "ItemEffects.generated.h"

// ---------------------------------------------------------------------------- Jet Boost

UCLASS()
class COSMICHOTSHOTSGAME_API UJetBoostItemDefinition : public UItemDefinition
{
	GENERATED_BODY()

public:
	/** Seconds the Jet Boost runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jet Boost", meta = (ClampMin = "0.1"))
	float Duration = 4.f;

	/** Computer drivers: worth it where the track turns no more than this (radians per cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIStraightCurvature = 0.00006f;

	/** ... over this distance (cm) ahead of the car. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIStraightLength = 3000.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UJetBoostItemEffect : public UItemEffect
{
	GENERATED_BODY()

public:
	virtual void Use(const FItemUseContext& Context) const override;
	virtual bool IsWorthUsing(const FItemUseContext& Context) const override;
};

// ---------------------------------------------------------------------------- Energy Cell

UCLASS()
class COSMICHOTSHOTSGAME_API UEnergyCellItemDefinition : public UItemDefinition
{
	GENERATED_BODY()

public:
	/** Whole segments of the Energy Core the item fills. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Energy Cell", meta = (ClampMin = "1"))
	int32 Segments = 1;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UEnergyCellItemEffect : public UItemEffect
{
	GENERATED_BODY()

public:
	/** Only while the meter has room for every segment the item gives. */
	virtual bool CanUse(const FItemUseContext& Context) const override;
	virtual void Use(const FItemUseContext& Context) const override;
};

// ---------------------------------------------------------------------------- Shield

UCLASS()
class COSMICHOTSHOTSGAME_API UShieldItemDefinition : public UItemDefinition
{
	GENERATED_BODY()

public:
	/** Longest time (s) the shield lasts when nothing hits it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shield", meta = (ClampMin = "0.1"))
	float MaxDuration = 20.f;

	/** Multiplier on the Ram stat (RamPower and Stability) while the shield lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shield", meta = (ClampMin = "1.0"))
	float RamMultiplier = 1.3f;

	/** Computer drivers: worth it with a rival at most this far ahead or behind along the track (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIRivalRange = 1500.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UShieldItemEffect : public UItemEffect
{
	GENERATED_BODY()

public:
	virtual void Use(const FItemUseContext& Context) const override;
	virtual bool IsWorthUsing(const FItemUseContext& Context) const override;
};

// ---------------------------------------------------------------------------- Laser Pulse

UCLASS()
class COSMICHOTSHOTSGAME_API ULaserPulseItemDefinition : public UItemDefinition
{
	GENERATED_BODY()

public:
	ULaserPulseItemDefinition();

	virtual bool GetAimIndicator(float& OutRange, float& OutHalfWidth) const override;

	/** Reach of the beam (cm) from the car. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Laser Pulse", meta = (ClampMin = "100.0"))
	float Range = 6000.f;

	/** A car this far (cm) to either side of the beam's line is still hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Laser Pulse", meta = (ClampMin = "0.0"))
	float Tolerance = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Laser Pulse")
	FItemHit Hit;
};

UCLASS()
class COSMICHOTSHOTSGAME_API ULaserPulseItemEffect : public UItemEffect
{
	GENERATED_BODY()

public:
	virtual void Use(const FItemUseContext& Context) const override;
	/** Computer drivers: only with a car in the beam. */
	virtual bool IsWorthUsing(const FItemUseContext& Context) const override;

private:
	/**
	 * The first rival in the beam, or INDEX_NONE. OutSide: +1 when it is to the right of the beam's line, else -1.
	 * With bStopAtWalls the beam ends where it leaves the track.
	 */
	int32 FindTarget(const FItemUseContext& Context, bool bStopAtWalls, float& OutSide, float& OutDistance) const;
};

// ---------------------------------------------------------------------------- Mine

UCLASS()
class COSMICHOTSHOTSGAME_API UMineItemDefinition : public UItemDefinition
{
	GENERATED_BODY()

public:
	UMineItemDefinition();

	/** The mine is left this far (cm) behind the car along the track, at the car's place across it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mine", meta = (ClampMin = "0.0"))
	float DropBehind = 500.f;

	/** A car whose centre comes this close (cm) sets the mine off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mine", meta = (ClampMin = "10.0"))
	float TriggerRadius = 220.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mine")
	FItemHit Hit;

	/** Computer drivers: worth it with a rival at most this far behind along the track (cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIRivalRange = 3000.f;

	/** ... and at most this far to the side of the car (cm): a rival that follows in its lane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AILaneHalfWidth = 300.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UMineItemEffect : public UItemEffect
{
	GENERATED_BODY()

public:
	virtual void Use(const FItemUseContext& Context) const override;
	virtual bool IsWorthUsing(const FItemUseContext& Context) const override;
};

// ---------------------------------------------------------------------------- Wallmesh

UCLASS()
class COSMICHOTSHOTSGAME_API UWallmeshItemDefinition : public UItemDefinition
{
	GENERATED_BODY()

public:
	UWallmeshItemDefinition();

	/** The wall is left this far (cm) behind the car along the track. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wallmesh", meta = (ClampMin = "0.0"))
	float DropBehind = 800.f;

	/** Number of holes. Each gets its own stretch of the track's width to move in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wallmesh", meta = (ClampMin = "1", ClampMax = "4"))
	int32 NumHoles = 3;

	/** Half the width of a hole (cm): each hole gets its own size between the two. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wallmesh", meta = (ClampMin = "50.0"))
	float HoleHalfWidthMin = 220.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wallmesh", meta = (ClampMin = "50.0"))
	float HoleHalfWidthMax = 340.f;

	/** Half the width of a car (cm): a car gets through only when its whole body fits the hole. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wallmesh", meta = (ClampMin = "0.0"))
	float CarHalfWidth = 100.f;

	/** How far a hole swings to each side (cm): each hole gets its own swing between the two. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wallmesh", meta = (ClampMin = "0.0"))
	float SwingMin = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wallmesh", meta = (ClampMin = "0.0"))
	float SwingMax = 400.f;

	/** Seconds one swing there and back takes: each hole gets its own between the two. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wallmesh", meta = (ClampMin = "0.5"))
	float SwingPeriodMin = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wallmesh", meta = (ClampMin = "0.5"))
	float SwingPeriodMax = 4.f;

	/** The car that goes through the wall loses control for two seconds (developer decision). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wallmesh")
	FItemHit Hit;

	/** Computer drivers: worth it with a rival at most this far behind along the track (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIRivalRange = 4000.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UWallmeshItemEffect : public UItemEffect
{
	GENERATED_BODY()

public:
	virtual void Use(const FItemUseContext& Context) const override;
	virtual bool IsWorthUsing(const FItemUseContext& Context) const override;
};

// ---------------------------------------------------------------------------- Buzznuka

UCLASS()
class COSMICHOTSHOTSGAME_API UBuzznukaItemDefinition : public UItemDefinition
{
	GENERATED_BODY()

public:
	/** Speed along the track (cm/s). Faster than any car, so it catches what it chases. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "100.0"))
	float Speed = 8000.f;

	/** Fastest sideways steering towards the target (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "0.0"))
	float SteerSpeed = 1500.f;

	/** The tightest corner it can follow, as a radius (cm). In a tighter one it is carried into the outside wall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "100.0"))
	float TurnRadius = 5000.f;

	/** A car whose centre is this close (cm) is hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "10.0"))
	float HitRadius = 200.f;

	/** Half its own width (cm): what has to fit through a hole of a Wallmesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "0.0"))
	float HalfWidth = 30.f;

	/** It appears this far (cm) ahead of the car that fired it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "0.0"))
	float LaunchAhead = 300.f;

	/** It locks only on a car at least this far ahead along the track (cm): never on one alongside or behind ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "0.0"))
	float MinLockGap = 600.f;

	/** ... and at most this far ahead (cm). With no such car it is fired straight ahead without a target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "0.0"))
	float LockRange = 40000.f;

	/** Without a target: seconds it flies at most, how far it sways to each side (cm) and how long one sway takes (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "0.1"))
	float StraightMaxTime = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "0.0"))
	float SwayAmplitude = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "0.1"))
	float SwayPeriod = 0.6f;

	/** Seconds it flies at most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka", meta = (ClampMin = "0.1"))
	float MaxTime = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buzznuka")
	FItemHit Hit;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UBuzznukaItemEffect : public UItemEffect
{
	GENERATED_BODY()

public:
	virtual void Use(const FItemUseContext& Context) const override;
	/** Computer drivers: only with a car to lock on. */
	virtual bool IsWorthUsing(const FItemUseContext& Context) const override;

private:
	/** The nearest rival clearly ahead and within the lock range, or INDEX_NONE. */
	int32 FindTarget(const FItemUseContext& Context) const;
};

// ---------------------------------------------------------------------------- Dark Stratus

UCLASS()
class COSMICHOTSHOTSGAME_API UDarkStratusItemDefinition : public UItemDefinition
{
	GENERATED_BODY()

public:
	UDarkStratusItemDefinition();

	/** Speed along the track (cm/s). Far faster than any car: it has to reach the leader. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dark Stratus", meta = (ClampMin = "100.0"))
	float Speed = 12000.f;

	/** It appears this far (cm) ahead of the car that fired it, in the middle of the track. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dark Stratus", meta = (ClampMin = "0.0"))
	float LaunchAhead = 300.f;

	/** Seconds it flies at most (a leader further away than it gets in this time is not reached). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dark Stratus", meta = (ClampMin = "0.1"))
	float MaxTime = 15.f;

	/** What happens to every car it passes: a short disturbance, weaker than a weapon's hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dark Stratus")
	FItemHit Hit;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UDarkStratusItemEffect : public UItemEffect
{
	GENERATED_BODY()

public:
	/** Only with a car ahead in the race. */
	virtual bool CanUse(const FItemUseContext& Context) const override;
	virtual void Use(const FItemUseContext& Context) const override;
};

// ---------------------------------------------------------------------------- Timeless Speed

UCLASS()
class COSMICHOTSHOTSGAME_API UTimelessSpeedItemDefinition : public UItemDefinition
{
	GENERATED_BODY()

public:
	UTimelessSpeedItemDefinition();

	/** Seconds every other car is slowed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeless Speed", meta = (ClampMin = "0.1"))
	float Duration = 4.5f;

	/** Multipliers on the other cars' top speed and acceleration while it lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeless Speed", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float MaxSpeedMultiplier = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeless Speed", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float AccelerationMultiplier = 0.7f;

	/** Seconds the slow-down takes to wear off after Duration. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeless Speed", meta = (ClampMin = "0.0"))
	float FadeOut = 0.5f;

	/** Seconds the other cars have no control (reduced grip and steering, no spin). 0 = they keep control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeless Speed", meta = (ClampMin = "0.0"))
	float ControlLossTime = 4.5f;

	/**
	 * Only the cars AHEAD of the user in the race are slowed (developer decision): the ones behind are spared,
	 * so the last cars are not hit by every Timeless Speed used further up.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeless Speed")
	bool bSpareCarsBehind = true;

	/**
	 * What shows that the item has hold of a car (developer decision): while it lasts the car sways left and
	 * right across the track by itself, pushed with up to this acceleration (cm/s^2), one swing there and back
	 * every SwayPeriod seconds, never towards a wall nearer than SwayWallMargin (cm). 0 = no sway.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeless Speed", meta = (ClampMin = "0.0"))
	float SwayAcceleration = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeless Speed", meta = (ClampMin = "0.2"))
	float SwayPeriod = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeless Speed", meta = (ClampMin = "0.0"))
	float SwayWallMargin = 300.f;

	/** Share of its speed every other car keeps at the moment the item is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeless Speed", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpeedKeep = 0.8f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UTimelessSpeedItemEffect : public UItemEffect
{
	GENERATED_BODY()

public:
	virtual void Use(const FItemUseContext& Context) const override;
};
