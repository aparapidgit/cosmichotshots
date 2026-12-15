// Animation instance of a character's body on foot: plays ONE animation or blend space at a time (as the engine's
// single-node instance) and, when told that the animation is about to change, blends from the pose it showed last
// into the new animation over a short time. So idle / walk / run, jump, fall and landing follow each other without
// a cut and without an Animation Blueprint. Display only.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimSingleNodeInstanceProxy.h"
#include "CharacterBodyAnimInstance.generated.h"

/** The single-node proxy plus the blend from the last pose. Evaluated on the animation thread. */
struct FCharacterBodyAnimProxy : public FAnimSingleNodeInstanceProxy
{
	explicit FCharacterBodyAnimProxy(UAnimInstance* InAnimInstance)
		: FAnimSingleNodeInstanceProxy(InAnimInstance)
	{
	}

	virtual bool Evaluate(FPoseContext& Output) override;
	virtual void UpdateAnimationNode(const FAnimationUpdateContext& InContext) override;

	/** From now on the pose shown last fades into whatever plays, over this many seconds. */
	void StartBlend(float Seconds);

private:
	/** Local bone transforms of the pose shown last. */
	TArray<FTransform> LastPose;

	/** The pose the running blend started from. Empty = no blend. */
	TArray<FTransform> BlendFrom;

	float BlendTime = 0.f;
	float BlendElapsed = 0.f;
};

UCLASS(Transient, NotBlueprintable)
class COSMICHOTSHOTSGAME_API UCharacterBodyAnimInstance : public UAnimSingleNodeInstance
{
	GENERATED_BODY()

public:
	/** Call right before the animation is changed: the change is blended over this many seconds. */
	void BlendFromCurrentPose(float Seconds);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
