#include "Character/CharacterBodyAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "BonePose.h"

bool FCharacterBodyAnimProxy::Evaluate(FPoseContext& Output)
{
	const bool bEvaluated = FAnimSingleNodeInstanceProxy::Evaluate(Output);
	FCompactPose& Pose = Output.Pose;
	const int32 NumBones = Pose.GetNumBones();

	if (BlendFrom.Num() == NumBones && BlendElapsed < BlendTime)
	{
		// Ease in and out, so that the blend neither starts nor ends with a jerk.
		const float Alpha = FMath::SmoothStep(0.f, 1.f, BlendElapsed / BlendTime);
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
		{
			const FTransform& From = BlendFrom[Bone.GetInt()];
			FTransform& To = Pose[Bone];
			To.SetRotation(FQuat::Slerp(From.GetRotation(), To.GetRotation(), Alpha));
			To.SetTranslation(FMath::Lerp(From.GetTranslation(), To.GetTranslation(), Alpha));
			To.SetScale3D(FMath::Lerp(From.GetScale3D(), To.GetScale3D(), Alpha));
		}
	}
	else
	{
		BlendFrom.Reset();
	}

	LastPose.SetNumUninitialized(NumBones, EAllowShrinking::No);
	for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
	{
		LastPose[Bone.GetInt()] = Pose[Bone];
	}
	return bEvaluated;
}

void FCharacterBodyAnimProxy::UpdateAnimationNode(const FAnimationUpdateContext& InContext)
{
	BlendElapsed += InContext.GetDeltaTime();
	FAnimSingleNodeInstanceProxy::UpdateAnimationNode(InContext);
}

void FCharacterBodyAnimProxy::StartBlend(float Seconds)
{
	if (Seconds <= 0.f || LastPose.Num() == 0)
	{
		BlendFrom.Reset();
		return;
	}
	// A blend that is still running goes on from what is on screen: LastPose is the blended pose.
	BlendFrom = LastPose;
	BlendTime = Seconds;
	BlendElapsed = 0.f;
}

void UCharacterBodyAnimInstance::BlendFromCurrentPose(float Seconds)
{
	// Waits for a pose still being worked out on another thread, as every change of the animation does.
	GetProxyOnGameThread<FCharacterBodyAnimProxy>().StartBlend(Seconds);
}

FAnimInstanceProxy* UCharacterBodyAnimInstance::CreateAnimInstanceProxy()
{
	return new FCharacterBodyAnimProxy(this);
}
