// Active abilities: what a character does when its driver presses the ability button.
//
// Built like the passives. UActiveAbilityDefinition is the data asset a UCharacterDefinition
// points at (every number of the ability). UActiveAbilityBase is the runtime object, one per
// vehicle, owned by UVehicleAbilityComponent, which asks it two things inside the vehicle's fixed
// physics step: "can you fire now?" (CanActivate) and "fire" (Activate). The component handles
// the cost (one whole Energy Core segment, only when the ability really fires), the cooldown and
// the button; an ability only says what it does.
//
// Computer drivers ask a third thing: "is NOW a good moment?" (IsWorthUsing). CanActivate says
// the ability is possible; IsWorthUsing says a segment spent now buys something (a rival in reach,
// a straight to use the burst on, more cars held back than helped). How long a driver waits for a
// good moment before it fires anyway is its difficulty (UAIDifficultyData::AbilityPatience).
//
// Abilities act through systems that exist: the modifier stack (also on OTHER cars, queued so it
// starts in their next step) and two things the component offers for other cars: a pull or push
// for a while, and moving a car to another place on the track. Positions, "ahead" and ranges are
// measured along the track line. All values are placeholders to be tuned by playtesting.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Vehicle/HitReaction.h"
#include "ActiveAbility.generated.h"

class FTrackSplineTable;
class FVehicleModifierStack;
class UActiveAbilityBase;
class UItemSystemComponent;
class URaceTrackerComponent;
struct FRaceStepRacer;
struct FRaceStepView;
struct FVehicleModifierSpec;

/** Something an ability or an item does to a car that is applied by THAT car, in its next physics step. */
struct FAbilityRemoteEffect
{
	float QueuedAtSimTime = 0.f;
	/** Change of the car's Energy Core, in segments (positive gives, negative takes), applied once. The meter stays between empty and full. */
	float BoostSegmentsDelta = 0.f;
	/** Seconds of lost control (reduced grip and steering), applied once. A longer loss already running is kept. */
	float ControlLossTime = 0.f;
	/**
	 * With ControlLossTime: the car spins around its own axis this many turns while control is lost
	 * (positive = to the right; 0 = no spin), keeps this share of its speed and is pushed sideways at this
	 * speed (cm/s, positive = to the right of the track).
	 */
	float SpinTurns = 0.f;
	float SpeedKeep = 1.f;
	/** How the car is shown while control is lost. A bounce is never thrown to the side, and the car is a ghost that no other hit reaches while it lasts. */
	EHitReaction Reaction = EHitReaction::Spin;
	float SlideSpeed = 0.f;
	/** The push goes the other way when the wall on its side is nearer than this (cm). */
	float SlideMinRoom = 0.f;
	/**
	 * While it has no control the car is this easy to push: multiplier of its Stability (how well it holds
	 * against a push) and its RamPower (how hard it pushes back). 1 = as always.
	 */
	float SpinContactWeight = 1.f;
	/** With a spin: share of its thrust the car has while it spins. */
	float SpinThrustShare = 1.f;
	/**
	 * A slow-down: multipliers on top speed and on acceleration for SlowTime seconds, fading out over SlowFadeOut.
	 * A running shield takes it instead, like a hit.
	 */
	float SlowTime = 0.f;
	float SlowMaxSpeed = 1.f;
	float SlowAcceleration = 1.f;
	float SlowFadeOut = 0.f;
	/**
	 * A sway: for SwayTime seconds the car is pushed left and right across the track by itself, up to
	 * SwayAcceleration (cm/s^2), one swing there and back every SwayPeriod seconds. Never towards a wall
	 * nearer than SwayWallMargin (cm). It shows that something has hold of the car.
	 */
	float SwayTime = 0.f;
	float SwayAcceleration = 0.f;
	float SwayPeriod = 1.f;
	float SwayWallMargin = 0.f;
	/** Seconds of Jet Boost to start (see FDriftBoostState::JetBoostTimeRemaining). A longer one already running is kept. */
	float JetBoostTime = 0.f;
	/** Longest time (s) of a Shield to start (see FHoverSimState::ShieldTimeRemaining), and its multiplier on RamPower and Stability while it lasts. */
	float ShieldTime = 0.f;
	float ShieldRamMultiplier = 1.f;
	/** Move the car to this place on the track (distance along the line, sideways offset), aligned with the track, speed kept. */
	bool bRelocate = false;
	float TrackDistance = 0.f;
	float Lateral = 0.f;
	/** A pull or push (cm/s^2, world space) for Duration seconds. */
	FVector Acceleration = FVector::ZeroVector;
	float Duration = 0.f;
	/**
	 * The pull or push follows the track instead: AlongTrackAcceleration (cm/s^2, negative = backwards) along
	 * the track where the car is in each step, for Duration seconds, so it goes around a bend and not into its wall.
	 */
	bool bAlongTrack = false;
	float AlongTrackAcceleration = 0.f;
	/** The car passes through other cars for this long (s), as after a put-back. */
	float GhostTime = 0.f;
	/** A running Jet Boost ends now (an ability that gave a free boost ended early). */
	bool bEndJetBoost = false;
	/** Something done TO the car that takes neither boost nor control (a pull back): a running shield takes it as well. */
	bool bHostile = false;
};

/** What an ability shows (placeholder looks, drawn on the game thread by UAbilityLookComponent). */
struct FAbilityLook
{
	/** Number of pulses fired so far (a new one starts the rings) and how far they reach (cm). */
	int32 PulseCount = 0;
	float PulseRange = 0.f;
	/** Ghost clones on the track: X = distance along the track (cm), Y = offset to the right (cm). */
	TArray<FVector2f, TInlineAllocator<4>> ClonePlaces;
	/** Lightning: number of strikes so far (a new one starts the bolts) and the racers struck by the last one (one bit each). */
	int32 StrikeCount = 0;
	uint32 StruckMask = 0;
	/** Thread: number of threads so far (a new one shows it) and the racer the last one ties the car to. */
	int32 ThreadCount = 0;
	int32 ThreadRacer = INDEX_NONE;
	/** Glitch: number of jumps so far (a new one shows the afterimages) and the places on the track cars left in the last one. */
	int32 GlitchCount = 0;
	TArray<FVector2f, TInlineAllocator<2>> GlitchPlaces;
	/** The car glows. */
	bool bGlow = false;
};

/** What an ability sees when it is asked whether it can fire, and when it fires. */
struct FAbilityContext
{
	/** Race state after the previous physics step. Never null when an ability is asked. */
	const FRaceStepView* Race = nullptr;
	int32 RacerId = INDEX_NONE;
	float SimTime = 0.f;
	/** This car's own modifier stack. */
	FVehicleModifierStack* Modifiers = nullptr;
	URaceTrackerComponent* Tracker = nullptr;
	const FTrackSplineTable* Track = nullptr;
	/** The race's item system, for abilities that leave something on the track (QueueTrackObject). May be null. */
	UItemSystemComponent* Items = nullptr;
	/** Is this car in a drift in this step? */
	bool bDrifting = false;

	const FRaceStepRacer& Self() const;

	/** Is this other driver a car still racing (on the track, not finished)? */
	bool IsRival(int32 OtherId) const;

	/** How far the other car is ahead of this one along the track (cm, negative = behind). */
	float GetAheadDistance(int32 OtherId) const;

	/** Nearest rival ahead along the track within MaxDistance (cm), or INDEX_NONE. */
	int32 FindNearestRivalAhead(float MaxDistance) const;

	/** Does the track turn no more than MaxCurvature (radians per cm) over Length (cm) from this distance along it? */
	bool IsTrackStraight(float FromDistance, float Length, float MaxCurvature) const;

	/** Puts a modifier on another driver's car; it starts in that car's next step. */
	bool QueueModifierOn(int32 OtherId, const FVehicleModifierSpec& Spec) const;

	/** A pull, push, move, meter change or loss of control for a car (this one included); that car applies it in its next step. */
	bool QueueEffectOn(int32 OtherId, FAbilityRemoteEffect Effect) const;
};

UCLASS(Abstract, BlueprintType)
class COSMICHOTSHOTSGAME_API UActiveAbilityDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual TSubclassOf<UActiveAbilityBase> GetAbilityClass() const PURE_VIRTUAL(UActiveAbilityDefinition::GetAbilityClass, return nullptr;);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability")
	FText DisplayName;

	/** One or two sentences for the character select screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability", meta = (MultiLine = "true"))
	FText Description;

	/** Seconds the ability counts as running after it fired (HUD glow; the cooldown starts when it ends). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability", meta = (ClampMin = "0.0"))
	float ActiveTime = 2.f;

	/** Seconds after the ability ended before it can be used again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability", meta = (ClampMin = "0.0"))
	float Cooldown = 2.f;

	/**
	 * Computer drivers: seconds (somewhere between the two, by driver) the ability must have been possible
	 * before a driver that ran out of patience fires it without a good moment. A good moment is taken
	 * faster: after a quarter of this.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIUseDelayMin = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIUseDelayMax = 4.f;

	/** Computer drivers: the track counts as "a straight" for a burst or a jump when it turns no more than this (radians per cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIStraightCurvature = 0.00006f;

	/** ... over this distance (cm) from the place in question. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIStraightLength = 3000.f;

	/** Seconds the speed changes of the ability take to fade out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability", meta = (ClampMin = "0.0"))
	float FadeOut = 0.5f;
};

UCLASS(Abstract)
class COSMICHOTSHOTSGAME_API UActiveAbilityBase : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(const UActiveAbilityDefinition* InDefinition) { Definition = InDefinition; }
	const UActiveAbilityDefinition* GetDefinition() const { return Definition; }

	/** Is the ability's own condition met right now? (Energy and cooldown are not its business.) */
	virtual bool CanActivate(const FAbilityContext& Context) const { return true; }

	/** Fire. Called only when CanActivate said yes in the same step. */
	virtual void Activate(const FAbilityContext& Context) PURE_VIRTUAL(UActiveAbilityBase::Activate, );

	/**
	 * Computer drivers: is now a good moment to spend a segment on this? Asked only when CanActivate said
	 * yes in the same step. Humans decide for themselves.
	 */
	virtual bool IsWorthUsing(const FAbilityContext& Context) const { return true; }

	/**
	 * Called in every step while the ability runs (the steps after the one it fired in), for abilities that
	 * do something for as long as they last. Return false to end the ability now.
	 */
	virtual bool StepActive(const FAbilityContext& Context, float DeltaTime) { return true; }

	/** Computer drivers: the racer to drive INTO while the ability runs (INDEX_NONE = nobody), after the last StepActive. */
	virtual int32 GetAIChaseTarget() const { return INDEX_NONE; }

	/** What there is to see of the ability after this step. bActive = it is running. Physics step. */
	virtual void FillLook(FAbilityLook& Look, bool bActive) const {}

protected:
	/** Does the track run (nearly) straight from this distance along it, as far as the definition's AIStraightLength? */
	bool IsTrackStraightFrom(const FAbilityContext& Context, float TrackDistance) const;

	template <typename DefinitionType>
	const DefinitionType* GetDefinitionAs() const { return CastChecked<DefinitionType>(Definition); }

private:
	UPROPERTY(Transient)
	TObjectPtr<const UActiveAbilityDefinition> Definition;
};

// ---------------------------------------------------------------------------- Freya: ghost clones

/**
 * Freya: four ghost clones come out of her, first in a line to her left and right, then two ahead and two
 * behind her. They drive with her for ActiveTime seconds; a clone with a rival near it dashes into that rival
 * faster than any car and explodes: the rival loses control and spins. Each clone hits once.
 * The clones live in track coordinates in her own physics step (plain data, no bodies), like a projectile.
 * (The class keeps its first name, from when the ability was a burst for everybody.)
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UFreyaSurgeDefinition : public UActiveAbilityDefinition
{
	GENERATED_BODY()

public:
	UFreyaSurgeDefinition();

	virtual TSubclassOf<UActiveAbilityBase> GetAbilityClass() const override;

	/** Where the clones ride once they are in place: this far ahead of and behind her (cm), this far to each side (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.0"))
	float FormationAhead = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.0"))
	float FormationSide = 350.f;

	/** Seconds the clones take to come out of her into a line and from there to their places. They chase nobody meanwhile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.0"))
	float FormTime = 0.6f;

	/** A clone goes for a rival this close to it (cm, along and across the track). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.0"))
	float SeekRange = 2000.f;

	/** How fast a dashing clone closes in on its rival (cm/s, on top of the rival's own speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "100.0"))
	float DashClosingSpeed = 2500.f;

	/** A rival's centre this close (cm) to a clone is hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "10.0"))
	float HitRadius = 250.f;

	/** A hit rival: seconds without control, turns it spins, share of its speed it keeps and of its thrust while it spins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.0"))
	float ControlLossTime = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.0"))
	float SpinTurns = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpeedKeep = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ThrustShare = 0.2f;

	/** How easy a hit rival is to push while it spins (multiplier of its Stability and RamPower). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float ContactWeight = 0.4f;

	/** A hit rival is thrown away from the clone at this speed (cm/s); the other way when the wall there is nearer than SlideMinRoom (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.0"))
	float SlideSpeed = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clones", meta = (ClampMin = "0.0"))
	float SlideMinRoom = 700.f;

	/** Computer drivers: worth it with a rival at most this far from her (cm along the track, ahead or behind). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIRivalRange = 2500.f;
};

/** One of Freya's clones, in track coordinates. */
struct FFreyaClone
{
	float TrackDistance = 0.f;
	float Lateral = 0.f;
	/** The rival it dashes at, or INDEX_NONE while it rides with her. */
	int32 TargetRacerId = INDEX_NONE;
	bool bGone = false;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UFreyaSurgeAbility : public UActiveAbilityBase
{
	GENERATED_BODY()

public:
	/** Two ahead of her and two behind. */
	static constexpr int32 NumClones = 4;

	virtual void Activate(const FAbilityContext& Context) override;
	virtual bool IsWorthUsing(const FAbilityContext& Context) const override;
	virtual bool StepActive(const FAbilityContext& Context, float DeltaTime) override;
	virtual void FillLook(FAbilityLook& Look, bool bActive) const override;

private:
	/** Where clone number Index rides relative to her at this age of the ability (cm ahead, cm to the right). */
	FVector2D GetFormationOffset(int32 Index) const;

	TArray<FFreyaClone, TInlineAllocator<NumClones>> Clones;
	float Age = 0.f;
	/** Driver ids a clone of this use has already hit (one bit each): no second clone goes for the same rival. */
	uint32 HitMask = 0;
};

// ---------------------------------------------------------------------------- Sulgwen: surge with leader disruption

/**
 * Sulgwen: a thread from her along the track ties to the current leader: it pulls him back sharply (hard
 * braking for a moment; he keeps control) and pushes her forward, with a short burst on top. Blocked while
 * she leads. (The class keeps its first name.)
 */
UCLASS()
class COSMICHOTSHOTSGAME_API USulgwenSurgeDefinition : public UActiveAbilityDefinition
{
	GENERATED_BODY()

public:
	virtual TSubclassOf<UActiveAbilityBase> GetAbilityClass() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surge", meta = (ClampMin = "1.0"))
	float SelfAcceleration = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surge", meta = (ClampMin = "1.0"))
	float SelfMaxSpeed = 1.12f;

	/** The pull on the leader: against the track's direction (cm/s^2) for LeaderPullTime seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thread", meta = (ClampMin = "0.0"))
	float LeaderPullAcceleration = 4000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thread", meta = (ClampMin = "0.0"))
	float LeaderPullTime = 0.5f;

	/** The push on her: along the track (cm/s^2) for SelfPushTime seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thread", meta = (ClampMin = "0.0"))
	float SelfPushAcceleration = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thread", meta = (ClampMin = "0.0"))
	float SelfPushTime = 0.5f;

	/** The pulled leader and the pushed Sulgwen pass through other cars for this long (s), so nobody runs into them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thread", meta = (ClampMin = "0.0"))
	float GhostTime = 1.f;

	/** Computer drivers: worth it on a straight with the leader at most this far ahead (cm): close enough to be caught. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AILeaderRange = 8000.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API USulgwenSurgeAbility : public UActiveAbilityBase
{
	GENERATED_BODY()

public:
	virtual bool CanActivate(const FAbilityContext& Context) const override;
	virtual void Activate(const FAbilityContext& Context) override;
	virtual bool IsWorthUsing(const FAbilityContext& Context) const override;
	virtual void FillLook(FAbilityLook& Look, bool bActive) const override;

private:
	/** Threads thrown so far and the leader the last one tied her to (for the look). */
	int32 Threads = 0;
	int32 ThreadRacer = INDEX_NONE;
};

// ---------------------------------------------------------------------------- Rokka: ram boost

/**
 * Rokka: a free boost for ActiveTime seconds (a boost of its own, as the Jet Boost item) and a heavier car;
 * a rival she touches meanwhile loses control and is thrown aside. It ends after MaxHits rivals.
 */
UCLASS()
class COSMICHOTSHOTSGAME_API URokkaRamDefinition : public UActiveAbilityDefinition
{
	GENERATED_BODY()

public:
	virtual TSubclassOf<UActiveAbilityBase> GetAbilityClass() const override;

	/** The ability ends once she has hit this many rivals. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ram boost", meta = (ClampMin = "1"))
	int32 MaxHits = 3;

	/** Multiplier of her RamPower and Stability while it runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ram boost", meta = (ClampMin = "1.0"))
	float RamMultiplier = 1.5f;

	/** Seconds a hit rival has no control, and the turns it spins meanwhile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ram boost", meta = (ClampMin = "0.0"))
	float ControlLossTime = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ram boost", meta = (ClampMin = "0.0"))
	float SpinTurns = 2.f;

	/** Share of its speed a hit rival keeps, and of its thrust while it spins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ram boost", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpeedKeep = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ram boost", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ThrustShare = 0.2f;

	/** How easy a hit rival is to push while it spins (multiplier of its Stability and RamPower). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ram boost", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float ContactWeight = 0.4f;

	/** A hit rival is thrown to its side of her at this speed (cm/s); the other way when the wall there is nearer than SlideMinRoom (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ram boost", meta = (ClampMin = "0.0"))
	float SlideSpeed = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ram boost", meta = (ClampMin = "0.0"))
	float SlideMinRoom = 700.f;

	/** The same rival is not hit again for this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ram boost", meta = (ClampMin = "0.0"))
	float RivalCooldown = 2.5f;

	/** Computer drivers: worth it with a rival at most this far ahead (cm) to run into. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIChaseRange = 3000.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API URokkaRamAbility : public UActiveAbilityBase
{
	GENERATED_BODY()

public:
	virtual void Activate(const FAbilityContext& Context) override;
	virtual bool IsWorthUsing(const FAbilityContext& Context) const override;
	virtual bool StepActive(const FAbilityContext& Context, float DeltaTime) override;
	virtual int32 GetAIChaseTarget() const override { return ChaseTarget; }
	virtual void FillLook(FAbilityLook& Look, bool bActive) const override { Look.bGlow = bActive; }

private:
	/** Rivals hit since it fired, and the time left before each rival can be hit again. */
	int32 Hits = 0;
	TArray<float> RivalCooldowns;
	/** Computer driver: the nearest rival ahead or alongside that can be hit now. */
	int32 ChaseTarget = INDEX_NONE;
};

// ---------------------------------------------------------------------------- Veyro: glowing trail

/**
 * Veyro: for ActiveTime seconds he leaves a glowing trail behind him, a row of round pieces on the road.
 * A car that drives over a piece loses control; the piece is gone with it, or by itself after a while.
 * In a drift the pieces are wider. His own trail does nothing to him.
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UVeyroTrailDefinition : public UActiveAbilityDefinition
{
	GENERATED_BODY()

public:
	UVeyroTrailDefinition();

	virtual TSubclassOf<UActiveAbilityBase> GetAbilityClass() const override;

	/** A new piece every this many cm he travels along the track, dropped this far (cm) behind him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "50.0"))
	float PieceSpacing = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "0.0"))
	float DropBehind = 350.f;

	/** A car's centre this close (cm) to a piece sets it off: driving straight, and in a drift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "10.0"))
	float PieceRadius = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "10.0"))
	float DriftPieceRadius = 400.f;

	/** A car caught by a piece is not caught by a trail again for this long (s): it would slide from piece to piece. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "0.0"))
	float RehitDelay = 4.f;

	/** Seconds a piece stays when nobody drives over it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "0.1"))
	float PieceLifetime = 3.f;

	/** A free boost when it fires (s; a boost of its own like the Jet Boost item), so he can get ahead of the cars to catch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "0.0"))
	float FreeBoostTime = 2.f;

	/** One trail catches at most this many cars; then all of it is gone and the ability ends (0 = no limit). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "0"))
	int32 MaxHits = 3;

	/** The car that drives over a piece: seconds without control, turns it spins meanwhile, share of its speed it keeps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "0.0"))
	float ControlLossTime = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "0.0"))
	float SpinTurns = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpeedKeep = 0.2f;

	/** How the hit car is shown while it has no control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trail")
	EHitReaction Reaction = EHitReaction::Bounce;

	/** Computer drivers: worth it with a rival at most this far behind (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIRivalRange = 4000.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UVeyroTrailAbility : public UActiveAbilityBase
{
	GENERATED_BODY()

public:
	virtual bool CanActivate(const FAbilityContext& Context) const override;
	virtual void Activate(const FAbilityContext& Context) override;
	virtual bool IsWorthUsing(const FAbilityContext& Context) const override;
	virtual bool StepActive(const FAbilityContext& Context, float DeltaTime) override;

private:
	/** Distance travelled along the track since the last piece (cm), his place in the previous step, and pieces left so far. */
	float SinceLastPiece = 0.f;
	float LastTrackDistance = 0.f;
	int32 Pieces = 0;
	/** This use's trail in the item system (see FTrackObject::TrailId). */
	int32 TrailId = 0;
};

// ---------------------------------------------------------------------------- Killjoke: drive disruption

/**
 * Killjoke: green lightning strikes every rival AHEAD of him (by race place): each has no control for a
 * while and spins on the spot. He cannot use it while he leads. (The class keeps its first name.)
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UKilljokeDisruptionDefinition : public UActiveAbilityDefinition
{
	GENERATED_BODY()

public:
	virtual TSubclassOf<UActiveAbilityBase> GetAbilityClass() const override;

	/** Seconds a struck rival has no control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Disruption", meta = (ClampMin = "0.0"))
	float ControlLossTime = 2.f;

	/** Turns a struck rival spins on the spot meanwhile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Disruption", meta = (ClampMin = "0.0"))
	float SpinTurns = 3.f;

	/** Share of its speed a struck rival keeps at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Disruption", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpeedKeep = 0.2f;

	/** How the hit car is shown while it has no control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Disruption")
	EHitReaction Reaction = EHitReaction::Bounce;

	/** Share of its thrust a struck rival has while it spins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Disruption", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ThrustShare = 0.2f;

	/** How easy a struck rival is to push while it spins (multiplier of its Stability and RamPower). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Disruption", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float ContactWeight = 0.4f;

	/** Computer drivers: worth it with at least AIMinRivals rivals (or all there are ahead, if fewer) at most this far ahead (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIRivalRange = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "1"))
	int32 AIMinRivals = 2;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UKilljokeDisruptionAbility : public UActiveAbilityBase
{
	GENERATED_BODY()

public:
	virtual bool CanActivate(const FAbilityContext& Context) const override;
	virtual void Activate(const FAbilityContext& Context) override;
	virtual bool IsWorthUsing(const FAbilityContext& Context) const override;
	virtual void FillLook(FAbilityLook& Look, bool bActive) const override;

private:
	/** Strikes so far and the racers the last one struck, one bit each (for the look). */
	int32 Strikes = 0;
	uint32 StruckMask = 0;
};

// ---------------------------------------------------------------------------- Glick: magnetic field

/**
 * Glick: a pulse of rings goes out from him; every car in reach is thrown away from him and has no
 * control for a while. (The class keeps its first name, from when the ability pulled cars in.)
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UGlickMagnetDefinition : public UActiveAbilityDefinition
{
	GENERATED_BODY()

public:
	virtual TSubclassOf<UActiveAbilityBase> GetAbilityClass() const override;

	/** Cars within this distance (cm, along and across the track) are hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "100.0"))
	float Range = 2500.f;

	/** The throw: a push away from Glick (cm/s^2) for PushTime seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0.0"))
	float PushAcceleration = 5000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0.0"))
	float PushTime = 0.4f;

	/** Seconds a hit car has no control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0.0"))
	float ControlLossTime = 2.5f;

	/** A hit car spins this many turns on the spot, keeps this share of its speed, has this share of its thrust and is this easy to push meanwhile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0.0"))
	float SpinTurns = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpeedKeep = 0.2f;

	/** How the hit car is shown while it has no control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pulse")
	EHitReaction Reaction = EHitReaction::Bounce;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ThrustShare = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ContactWeight = 0.4f;

	/** A car ahead of him is thrown sideways only; to the other side when the wall on its side is nearer than this (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0.0"))
	float SideMinRoom = 700.f;

	/** Computer drivers: worth it with at least this many cars in reach. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "1"))
	int32 AIMinRivals = 1;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UGlickMagnetAbility : public UActiveAbilityBase
{
	GENERATED_BODY()

public:
	virtual bool CanActivate(const FAbilityContext& Context) const override;
	virtual void Activate(const FAbilityContext& Context) override;
	/** Computer drivers: worth it with enough cars in reach. */
	virtual bool IsWorthUsing(const FAbilityContext& Context) const override;
	virtual void FillLook(FAbilityLook& Look, bool bActive) const override;

private:
	bool IsInRange(const FAbilityContext& Context, int32 OtherId) const;

	/** Pulses fired so far (the look starts its rings when this goes up). */
	int32 Pulses = 0;
};

// ---------------------------------------------------------------------------- Spark: teleport

/** Spark: appears a safe distance behind the nearest rival ahead, if that rival is in range and the spot is free, with a free boost to pass him. */
UCLASS()
class COSMICHOTSHOTSGAME_API USparkTeleportDefinition : public UActiveAbilityDefinition
{
	GENERATED_BODY()

public:
	virtual TSubclassOf<UActiveAbilityBase> GetAbilityClass() const override;

	/** The rival must be at most this far ahead (cm along the track). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Teleport", meta = (ClampMin = "100.0"))
	float Range = 15000.f;

	/** Seconds of free boost after the jump (a boost of its own, as the Jet Boost item: the meter is not touched). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Teleport", meta = (ClampMin = "0.0"))
	float FreeBoostTime = 2.f;

	/** Spark comes out this far (cm) behind the rival, on the rival's line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Teleport", meta = (ClampMin = "100.0"))
	float BehindDistance = 900.f;

	/** No other car may be within this length (cm along the track) and width (cm across) of the spot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Teleport", meta = (ClampMin = "0.0"))
	float FreeLength = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Teleport", meta = (ClampMin = "0.0"))
	float FreeWidth = 300.f;

	/** Computer drivers: worth it when the jump gains at least this much track (cm) and lands on a straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIMinGain = 1500.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API USparkTeleportAbility : public UActiveAbilityBase
{
	GENERATED_BODY()

public:
	virtual bool CanActivate(const FAbilityContext& Context) const override;
	virtual void Activate(const FAbilityContext& Context) override;
	virtual bool IsWorthUsing(const FAbilityContext& Context) const override;
	virtual void FillLook(FAbilityLook& Look, bool bActive) const override;

private:
	/** The rival to appear behind, or INDEX_NONE when the teleport is not possible now. */
	int32 FindTarget(const FAbilityContext& Context) const;

	/** Jumps so far and the place on the track he left in the last one (for the look). */
	int32 Glitches = 0;
	FVector2f LeftPlace = FVector2f::ZeroVector;
};

// ---------------------------------------------------------------------------- Wilqis: position swap

/** Wilqis: swaps places with the nearest rival ahead within a short range; both keep their own speed. */
UCLASS()
class COSMICHOTSHOTSGAME_API UWilqisSwapDefinition : public UActiveAbilityDefinition
{
	GENERATED_BODY()

public:
	virtual TSubclassOf<UActiveAbilityBase> GetAbilityClass() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Position swap", meta = (ClampMin = "100.0"))
	float Range = 3000.f;

	/** Computer drivers: worth it when the rival is at least this far ahead (cm) and where he is the track runs straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.0"))
	float AIMinGain = 800.f;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UWilqisSwapAbility : public UActiveAbilityBase
{
	GENERATED_BODY()

public:
	virtual bool CanActivate(const FAbilityContext& Context) const override;
	virtual void Activate(const FAbilityContext& Context) override;
	virtual bool IsWorthUsing(const FAbilityContext& Context) const override;
	virtual void FillLook(FAbilityLook& Look, bool bActive) const override;

private:
	/** Swaps so far and the two places on the track the cars left in the last one (for the look). */
	int32 Glitches = 0;
	FVector2f LeftPlaces[2] = { FVector2f::ZeroVector, FVector2f::ZeroVector };
};
