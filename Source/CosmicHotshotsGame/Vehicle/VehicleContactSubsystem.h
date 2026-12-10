// Vehicle contacts, captured inside every fixed physics step.
//
// Hit events (OnComponentHit) reach the game thread once per FRAME, so a reaction
// built on them depends on the frame rate. Instead, a Chaos sim callback with
// contact modification sees every contact pair of every physics step. It only reads
// them, with one exception: a pair of two vehicles of which one is a ghost (just put back
// on the track, see UHoverMovementComponent::StepGhost) is switched off, so the two pass
// through each other and no impact is recorded. For each registered vehicle it
// records the contacts of that step: what was touched, the normal, and the vehicle's
// velocity just before the solve. The vehicle's next physics step takes them, compares
// with its velocity after the solve to see how hard the solver really pushed, and
// applies the arcade reaction (FVehicleImpactSim). Every frame rate gets exactly the
// same impacts, always one step (1/120 s) after the contact.
//
// Threading: the callback runs on the physics thread during the solve; registration
// and TakeContacts run on the game thread (TakeContacts from AsyncPhysicsTickComponent,
// while the physics thread waits). A lock guards the shared data anyway. When a body
// leaves the physics scene, contacts with it are dropped before anyone can read them.

#pragma once

#include "CoreMinimal.h"
#include "Chaos/ParticleHandleFwd.h"
#include "Subsystems/WorldSubsystem.h"
#include "VehicleContactSubsystem.generated.h"

class ARaceVehicle;
class FVehicleContactCallback;
class IPhysicsProxyBase;

/** One contact of a vehicle in one physics step, as the physics engine saw it before solving. */
struct FVehicleRawContact
{
	/** The other body, as an identity key only (never dereferenced outside the callback). */
	const Chaos::FGeometryParticleHandle* OtherParticle = nullptr;
	/** The other body's proxy: its owner tells which actor was hit. Valid while the contact exists. */
	const IPhysicsProxyBase* OtherProxy = nullptr;
	/** Unit vector from the other body towards this vehicle. */
	FVector Normal = FVector::ZeroVector;
	FVector Point = FVector::ZeroVector;
	/**
	 * This vehicle's velocity just before the solver handled the contacts. Compared with the velocity
	 * after the solve, it tells how hard the solver really pushed along each contact normal.
	 */
	FVector SelfVelocityBeforeSolve = FVector::ZeroVector;
	/** Gap along the normal before the solve (negative = already overlapping). */
	float Separation = 0.f;
	/** Mass of the other body in kg (0 for walls and other bodies that do not move). */
	float OtherMass = 0.f;
	/** Orientation of the other body before the solve (tells whether it was touched on its side). */
	FQuat OtherRotation = FQuat::Identity;
};

UCLASS()
class COSMICHOTSHOTSGAME_API UVehicleContactSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Starts recording contacts for a vehicle body. Call from the physics step once the particle exists. */
	void RegisterVehicle(const Chaos::FGeometryParticleHandle* Particle, const IPhysicsProxyBase* Proxy, ARaceVehicle* Vehicle);
	void UnregisterVehicle(const Chaos::FGeometryParticleHandle* Particle);

	/** Moves the contacts recorded for this vehicle in the last physics step into OutContacts. */
	void TakeContacts(const Chaos::FGeometryParticleHandle* Particle, TArray<FVehicleRawContact>& OutContacts);

	/**
	 * A ghost passes through other vehicles (walls and the ground still stop it): every contact pair between
	 * it and another registered vehicle is switched off in the solver and recorded for neither.
	 */
	void SetVehicleGhost(const Chaos::FGeometryParticleHandle* Particle, bool bGhost);

	/**
	 * Was a contact pair of this vehicle with another vehicle switched off since the last call (they overlap
	 * or nearly do)? Asked once per physics step by the vehicle; the answer is cleared.
	 */
	bool TakeGhostTouching(const Chaos::FGeometryParticleHandle* Particle);

	/**
	 * The pairs of vehicles that touched in the last physics step (each pair may appear twice, in either order;
	 * a ghost's pairs are not in it). Taken once per step by the race tracker (Malware race); the list is emptied.
	 */
	void TakeVehiclePairs(TArray<TPair<ARaceVehicle*, ARaceVehicle*>>& OutPairs);

	/** The vehicle that owns this particle, or null when it is not a registered vehicle. Game thread. */
	ARaceVehicle* FindVehicle(const Chaos::FGeometryParticleHandle* Particle) const;

	bool IsActive() const { return Callback != nullptr; }

private:
	FVehicleContactCallback* Callback = nullptr;
};
