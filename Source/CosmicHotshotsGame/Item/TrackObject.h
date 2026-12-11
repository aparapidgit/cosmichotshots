// Track objects: what items leave on the track (a mine, a Wallmesh).
//
// An object is plain data owned by the item system's fixed physics step (UItemSystemComponent):
// it is placed in track coordinates (distance along the line, sideways offset) and checked there
// against the race view of the previous step, never with overlap events, so it acts the same at
// every frame rate and on humans and computer drivers alike. An object stays until the first car
// sets it off (developer decision), its owner included; the car is hit like by any weapon
// (FItemHit; a shield absorbs it). ATrackObjectActor is only the placeholder look.
//
// A projectile (FItemProjectile, the Buzznuka) lives in the same step and the same coordinates:
// it flies along the track faster than a car (never past its target), steers sideways towards
// it and hits the first car in its way. Fired with no car ahead it has no target: it flies
// straight, so any bend carries it into the wall. A corner tighter than it can turn carries it into the outside wall, and
// a mine or a Wallmesh in its way stops it.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Item/ItemDefinition.h"
#include "TrackObject.generated.h"

class FTrackSplineTable;
class UItemSystemComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

enum class ETrackObjectType : uint8
{
	/** A small round trap: a car whose centre comes within its trigger radius sets it off. */
	Mine,
	/** A wall across the whole track with moving holes: a car that crosses it outside a hole sets it off. */
	Wallmesh,
	/**
	 * A piece of a glowing trail (Veyro's ability, not an item): a round spot like a mine that is gone after
	 * a while, never hurts the car that left it, and that projectiles fly over.
	 */
	Trail
};

/** One hole of a Wallmesh. It swings sideways around its base position. */
struct FWallHole
{
	/** Centre of the swing, sideways from the track line (cm, positive = right). */
	float BaseLateral = 0.f;
	/** Half the width of the hole (cm). */
	float HalfWidth = 250.f;
	/** How far the hole swings to each side (cm), how long one swing takes (s) and where in the swing it starts (radians). */
	float Amplitude = 0.f;
	float Period = 3.f;
	float Phase = 0.f;

	/** Centre of the hole at this time, kept so far inside the track that the whole hole stays on it. */
	float GetCentre(double Time, float TrackHalfWidth) const;
};

struct FTrackObject
{
	int32 Id = INDEX_NONE;
	ETrackObjectType Type = ETrackObjectType::Mine;
	/** The item that left it (for events and logs). */
	const UItemDefinition* Item = nullptr;
	/** Driver id of the car that left it. */
	int32 OwnerRacerId = INDEX_NONE;

	/** Where it is: distance along the track line and, for a mine, sideways from it (cm). */
	float TrackDistance = 0.f;
	float Lateral = 0.f;

	/** Mine, trail: a car's centre this close (cm) sets it off. */
	float TriggerRadius = 0.f;

	/** Trail: seconds until it is gone by itself (0 = it stays), and whether the car that left it can cross it. */
	float TimeRemaining = 0.f;
	bool bSpareOwner = false;
	/** Trail: a car that set off a piece is not caught by any trail again for this long (s), so it does not slide from piece to piece. */
	float RehitDelay = 0.f;
	/**
	 * Trail: the trail this piece belongs to (UItemSystemComponent::NewTrailId; 0 = none) and the number of cars
	 * one trail catches (0 = no limit). Once it caught that many, all its pieces are gone.
	 */
	int32 TrailId = 0;
	int32 TrailMaxHits = 0;
	/** Set by QueueTrackObject: the step it was asked for in. */
	float QueuedAtSimTime = 0.f;

	/**
	 * Wallmesh: its holes, half its width and half the width of a car (a car fits a hole only with its whole body).
	 * The wall reaches from wall to wall, slow ground beside the road included: its middle is LateralCentre from the
	 * track's line (0 where both sides are equally wide), and the holes' places are measured from that middle.
	 */
	TArray<FWallHole, TInlineAllocator<4>> Holes;
	float TrackHalfWidth = 0.f;
	float LateralCentre = 0.f;
	float CarHalfWidth = 0.f;

	/** What happens to the car that sets it off. */
	FItemHit Hit;

	/** Wallmesh, owned by the physics step: where each driver was relative to the wall after the previous step (cm past it; unset before the first look). */
	TArray<TOptional<float>, TInlineAllocator<8>> LastAhead;

	/** Wallmesh: does a body of this half width at this sideways offset fit through one of the holes at this time? */
	bool FitsThroughHole(float BodyLateral, double Time, float BodyHalfWidth) const;
};

/** A homing projectile on the track. Owned by the item system's physics step. */
struct FItemProjectile
{
	int32 Id = INDEX_NONE;
	const UItemDefinition* Item = nullptr;
	int32 OwnerRacerId = INDEX_NONE;
	/** The driver it chases. INDEX_NONE = fired with no car ahead: it flies straight, swaying a little, into nothing. */
	int32 TargetRacerId = INDEX_NONE;
	/** Without a target: how far it sways to each side (cm), how long one sway takes (s), and how long it has flown (s). */
	float SwayAmplitude = 0.f;
	float SwayPeriod = 1.f;
	float Age = 0.f;

	/**
	 * A sweep (Dark Stratus) instead of a chase: it follows the track whatever the corner, nothing on the
	 * track stops it, and every car it passes on its way to the leader is hit once. Progress is its place in
	 * the race (cm, like FRaceStepRacer::Progress), SweptMask the driver ids it has passed or never will.
	 */
	bool bSweep = false;
	double Progress = 0.0;
	uint32 SweptMask = 0;

	float TrackDistance = 0.f;
	float Lateral = 0.f;
	/** Sideways speed (cm/s) a corner too tight for it has given it, towards the outside of that corner. */
	float OutwardSpeed = 0.f;

	/** Speed along the track (cm/s), fastest sideways steering towards the target (cm/s). */
	float Speed = 0.f;
	float SteerSpeed = 0.f;
	/** The tightest corner it can follow (radians per cm). */
	float TurnCurvature = 0.f;
	/** A car whose centre is this close (cm) is hit. */
	float HitRadius = 0.f;
	/** Half its own width (cm), for the holes of a Wallmesh. */
	float HalfWidth = 0.f;
	float TimeRemaining = 0.f;
	/** Gap to the target along the track when it was fired (cm): the chase marker shrinks from there. */
	float StartGap = 1.f;
	FItemHit Hit;
};

/** A projectile as the game thread sees it (its look, the chased car's marker, the chased player's screen). */
struct FItemProjectileView
{
	int32 Id = INDEX_NONE;
	float TrackDistance = 0.f;
	float Lateral = 0.f;
	int32 TargetRacerId = INDEX_NONE;
	/** Gap to the target as a share of the gap it was fired from: 1 = just fired, 0 = at the target. */
	float GapShare = 1.f;
	/** A sweep (Dark Stratus): shown as a dark ball. */
	bool bSweep = false;
};

/** Placeholder look of a track object: a red shallow cylinder (mine) or a see-through lattice with gaps (Wallmesh). */
UCLASS()
class COSMICHOTSHOTSGAME_API ATrackObjectActor : public AActor
{
	GENERATED_BODY()

public:
	ATrackObjectActor();

	virtual void Tick(float DeltaSeconds) override;

	/** Builds the look for this object. Items gives the time the holes of a Wallmesh move by. */
	void Init(const FTrackObject& InObject, const UItemSystemComponent* InItems);

	/** Builds the look of a projectile instead: a short red bolt, or a dark ball for a sweep. The item system moves the actor. */
	void InitProjectile(bool bSweep);

private:
	void UpdateWall();

	FTrackObject Object;

	UPROPERTY(Transient)
	TObjectPtr<const UItemSystemComponent> Items;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CylinderMesh;

	/** Mine: the cylinder. Wallmesh: the bars, a fixed number per stretch of wall between holes. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;
};
