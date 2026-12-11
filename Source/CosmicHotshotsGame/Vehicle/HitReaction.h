// Copyright Cosmic Hotshots. All Rights Reserved.

// How a car that was hit and has lost control is SHOWN while the loss lasts (developer design, 2026-12-11):
// what hit it decides the reaction. The time without control, the speed it keeps, its weak thrust and
// the missing boost are the same for all three; only the bounce has rules of its own (no throw to the
// side, and the car is a ghost that nothing else hits while it bounces).

#pragma once

#include "CoreMinimal.h"
#include "HitReaction.generated.h"

UENUM(BlueprintType)
enum class EHitReaction : uint8
{
	/** The car turns around its own axis on the spot (Buzznuka, Rokka's ram, Freya's clones, a Wallmesh, zones). */
	Spin,
	/** The car hops on the spot a few times like a ball, each hop lower (mine, Glick's pulse). */
	Bounce,
	/** The car slides on with its nose swinging left and right, never a full turn (Laser Pulse, Dark Stratus, Killjoke's lightning, Veyro's trail). */
	Swing
};
