// The character's own body (FCharacterBodyLook of the character definition) put into the world: on foot on a
// character's skeletal mesh, and seated on a car. Display only: no collision, no physics, no gameplay.
//
// On foot the body plays the definition's blend space by the speed it is given (idle, walk, run).
// Seated it loops the definition's seated animation, or, while there is none, holds the pose given by hand
// (bones turned from the model's own pose), which costs no animation update at all.

#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class USkeletalMeshComponent;
class USkinnedMeshComponent;
struct FCharacterBodyLook;

/** Which animation the body on foot is in. */
enum class ECharacterOnFootPhase : uint8
{
	/** On the ground: idle, walk and run by speed. */
	Ground,
	/** Just left the ground: the jump animation, once. */
	Jump,
	/** In the air: the fall loop. */
	Fall,
	/** Just landed: the landing animation, once. */
	Land,
};

/** What the body on foot remembers between frames. Kept by whoever owns the mesh. */
struct FCharacterOnFootState
{
	ECharacterOnFootPhase Phase = ECharacterOnFootPhase::Ground;

	/** Seconds in this phase. */
	float PhaseTime = 0.f;
};

namespace CosmicHotshots::CharacterBody
{
	/**
	 * Puts the model on a character's mesh component, standing on the bottom of a capsule of this half height,
	 * and starts the on-foot blend space. False when the body has no model (the component is left alone).
	 */
	bool SetUpOnFoot(USkeletalMeshComponent& Mesh, const FCharacterBodyLook& Body, float CapsuleHalfHeight);

	/**
	 * On foot, every frame. On the ground the animation follows the speed over the ground (cm/s); in the air
	 * (bInAir, VerticalSpeed up positive) the jump animation plays once and then the fall loop, and a slow
	 * landing plays the landing animation. Each change is blended over the body's blend times.
	 */
	void UpdateOnFoot(USkeletalMeshComponent& Mesh, const FCharacterBodyLook& Body, FCharacterOnFootState& State,
		float DeltaSeconds, float Speed, bool bInAir, float VerticalSpeed);

	/**
	 * Creates the seated body on Parent. SeatCentre is where the seat's reference point is, in cm from the middle
	 * of the car's body in the car's directions; the body's seat offset is added to it. ParentInCar is where
	 * Parent's origin is and how it is turned in that same frame (a hovercar mesh may be turned and moved to fit
	 * the car). The body keeps its own size whatever Parent's scale is. Null when the body has no model.
	 */
	USkinnedMeshComponent* CreateSeated(AActor& Owner, USceneComponent& Parent, const FCharacterBodyLook& Body, const FVector& SeatCentre,
		const FTransform& ParentInCar = FTransform::Identity);
}
