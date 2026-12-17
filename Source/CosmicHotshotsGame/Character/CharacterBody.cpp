#include "Character/CharacterBody.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "AnimationRuntime.h"
#include "Character/CharacterBodyAnimInstance.h"
#include "Character/CharacterDefinition.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> CVarBodies(
		TEXT("ch.Character.Bodies"), 1,
		TEXT("0 = no character shows its own model: the hub keeps the placeholder cylinder and no driver sits on a car (to compare). Read when the hub character or a car gets its character."),
		ECVF_Cheat);

	/** A model must be at least this tall (cm) to be scaled to the character's height. */
	constexpr float MinModelHeight = 1.f;

	void MakeDisplayOnly(USkinnedMeshComponent& Component)
	{
		Component.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component.SetGenerateOverlapEvents(false);
		Component.SetCanEverAffectNavigation(false);
	}

	/** Turns the listed bones of a poseable mesh from the pose it has now. Turns are in the body's frame (X forward). */
	void ApplyPose(UPoseableMeshComponent& Mesh, const FCharacterBodyLook& Body)
	{
		// The model's own space is the body's frame turned back by MeshYaw.
		const FQuat ToBody = FRotator(0.f, Body.MeshYaw, 0.f).Quaternion();
		for (const FCharacterPoseBone& PoseBone : Body.SeatedPose)
		{
			if (Mesh.GetBoneIndex(PoseBone.Bone) == INDEX_NONE)
			{
				continue;
			}
			FTransform Bone = Mesh.GetBoneTransformByName(PoseBone.Bone, EBoneSpaces::ComponentSpace);
			const FQuat Turn = ToBody.Inverse() * PoseBone.Turn.Quaternion() * ToBody;
			Bone.SetRotation((Turn * Bone.GetRotation()).GetNormalized());
			Mesh.SetBoneTransformByName(PoseBone.Bone, Bone, EBoneSpaces::ComponentSpace);
		}
	}
}

float FCharacterBodyLook::GetModelScale(const USkeletalMesh& Model) const
{
	const float ModelHeight = Model.GetBounds().BoxExtent.Z * 2.f;
	return (Height > 0.f && ModelHeight >= MinModelHeight) ? Height / ModelHeight : 1.f;
}

bool CosmicHotshots::CharacterBody::SetUpOnFoot(USkeletalMeshComponent& Mesh, const FCharacterBodyLook& Body, float CapsuleHalfHeight)
{
	USkeletalMesh* Model = CVarBodies.GetValueOnGameThread() != 0 ? Body.Mesh.LoadSynchronous() : nullptr;
	if (!Model)
	{
		return false;
	}
	MakeDisplayOnly(Mesh);
	Mesh.SetSkeletalMesh(Model);
	Mesh.SetRelativeLocationAndRotation(FVector(0.f, 0.f, -CapsuleHalfHeight), FRotator(0.f, Body.MeshYaw, 0.f));
	Mesh.SetRelativeScale3D(FVector(Body.GetModelScale(*Model)));

	if (UBlendSpace* BlendSpace = Body.OnFootBlendSpace.LoadSynchronous())
	{
		// The single-node instance of the body: it blends from one animation into the next.
		Mesh.SetAnimInstanceClass(UCharacterBodyAnimInstance::StaticClass());
		Mesh.SetAnimation(BlendSpace);
		Mesh.Play(true);
	}
	return true;
}

namespace
{
	/** Starts one of the body's on-foot animations (single node). False when the body has none for it. */
	bool PlayOnFoot(USkeletalMeshComponent& Mesh, UAnimationAsset* Asset, bool bLoop, float BlendTime)
	{
		if (!Asset)
		{
			return false;
		}
		if (UCharacterBodyAnimInstance* BodyAnim = Cast<UCharacterBodyAnimInstance>(Mesh.GetAnimInstance()))
		{
			BodyAnim->BlendFromCurrentPose(BlendTime);
		}
		Mesh.SetAnimation(Asset);
		Mesh.Play(bLoop);
		if (UAnimSingleNodeInstance* Node = Mesh.GetSingleNodeInstance())
		{
			Node->SetPlayRate(1.f);
		}
		return true;
	}

	float GetLength(const TSoftObjectPtr<UAnimSequence>& Animation)
	{
		const UAnimSequence* Sequence = Animation.Get();
		return Sequence ? Sequence->GetPlayLength() : 0.f;
	}
}

void CosmicHotshots::CharacterBody::UpdateOnFoot(USkeletalMeshComponent& Mesh, const FCharacterBodyLook& Body, FCharacterOnFootState& State,
	float DeltaSeconds, float Speed, bool bInAir, float VerticalSpeed)
{
	// Which phase the body is in now.
	const ECharacterOnFootPhase Before = State.Phase;
	ECharacterOnFootPhase Phase = Before;
	const bool bWasInAir = Before == ECharacterOnFootPhase::Jump || Before == ECharacterOnFootPhase::Fall;
	if (bInAir)
	{
		if (!bWasInAir)
		{
			// Leaving the ground upwards is a jump; walking off an edge is a fall.
			Phase = VerticalSpeed > 0.f ? ECharacterOnFootPhase::Jump : ECharacterOnFootPhase::Fall;
		}
		else if (Before == ECharacterOnFootPhase::Jump && State.PhaseTime >= GetLength(Body.JumpAnimation))
		{
			Phase = ECharacterOnFootPhase::Fall;
		}
	}
	else if (bWasInAir)
	{
		Phase = Speed <= Body.LandMaxSpeed ? ECharacterOnFootPhase::Land : ECharacterOnFootPhase::Ground;
	}
	else if (Before == ECharacterOnFootPhase::Land && (State.PhaseTime >= GetLength(Body.LandAnimation) || Speed > Body.LandMaxSpeed))
	{
		Phase = ECharacterOnFootPhase::Ground;
	}

	State.PhaseTime += DeltaSeconds;
	if (Phase != Before)
	{
		State.Phase = Phase;
		State.PhaseTime = 0.f;
		bool bStarted = false;
		switch (Phase)
		{
		case ECharacterOnFootPhase::Jump:
			// A body without a jump animation goes straight to its fall loop.
			bStarted = PlayOnFoot(Mesh, Body.JumpAnimation.LoadSynchronous(), false, Body.JumpBlendTime)
				|| PlayOnFoot(Mesh, Body.FallAnimation.LoadSynchronous(), true, Body.JumpBlendTime);
			break;
		case ECharacterOnFootPhase::Fall:
			bStarted = PlayOnFoot(Mesh, Body.FallAnimation.LoadSynchronous(), true, Body.FallBlendTime);
			break;
		case ECharacterOnFootPhase::Land:
			bStarted = PlayOnFoot(Mesh, Body.LandAnimation.LoadSynchronous(), false, Body.LandBlendTime);
			break;
		default:
			break;
		}
		// Back on the ground: the blend space again. A phase without an animation keeps what was playing.
		if (!bStarted && Phase == ECharacterOnFootPhase::Ground)
		{
			PlayOnFoot(Mesh, Body.OnFootBlendSpace.LoadSynchronous(), true, Body.LandBlendTime);
		}
	}

	UAnimSingleNodeInstance* Node = Mesh.GetSingleNodeInstance();
	if (!Node || Node->GetAnimationAsset() != Body.OnFootBlendSpace.Get())
	{
		return;
	}
	// Up to the blend space's top speed the blend follows the speed; faster than that the run is played faster.
	const float TopSpeed = FMath::Max(Body.BlendSpaceTopSpeed, 1.f);
	Node->SetBlendSpacePosition(FVector(FMath::Min(Speed, TopSpeed), 0.f, 0.f));
	Node->SetPlayRate(FMath::Clamp(Speed / TopSpeed, 1.f, FMath::Max(Body.MaxPlayRate, 1.f)));
}

USkinnedMeshComponent* CosmicHotshots::CharacterBody::CreateSeated(AActor& Owner, USceneComponent& Parent, const FCharacterBodyLook& Body, const FVector& SeatCentre,
	const FTransform& ParentInCar)
{
	USkeletalMesh* Model = CVarBodies.GetValueOnGameThread() != 0 ? Body.Mesh.LoadSynchronous() : nullptr;
	if (!Model)
	{
		return nullptr;
	}

	USkinnedMeshComponent* Seated = nullptr;
	UPoseableMeshComponent* Posed = nullptr;
	UAnimSequence* Animation = Body.SeatedAnimation.LoadSynchronous();
	if (Animation)
	{
		USkeletalMeshComponent* Animated = NewObject<USkeletalMeshComponent>(&Owner);
		Animated->SetSkeletalMesh(Model);
		Animated->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Seated = Animated;
	}
	else
	{
		Posed = NewObject<UPoseableMeshComponent>(&Owner);
		Posed->SetSkinnedAssetAndUpdate(Model);
		Seated = Posed;
	}
	MakeDisplayOnly(*Seated);

	// The seat bone goes on the seat. Where that bone is comes from the model's own pose (no seated pose moves it).
	const float Scale = Body.GetModelScale(*Model) * Body.SeatScale;
	const FQuat Facing = FRotator(0.f, Body.MeshYaw, 0.f).Quaternion();
	const int32 SeatBoneIndex = Model->GetRefSkeleton().FindBoneIndex(Body.SeatBone);
	const FVector SeatBone = SeatBoneIndex != INDEX_NONE
		? FAnimationRuntime::GetComponentSpaceTransformRefPose(Model->GetRefSkeleton(), SeatBoneIndex).GetLocation()
		: FVector::ZeroVector;
	const FVector Origin = SeatCentre + Body.SeatOffset - Facing.RotateVector(SeatBone * Scale);

	// The parent may be stretched (the placeholder car is a scaled cube): the body keeps its own size, and its
	// place is given in the parent's stretched units.
	const FVector ParentScale = Parent.GetRelativeScale3D();
	const FVector SafeScale(
		FMath::IsNearlyZero(ParentScale.X) ? 1.0 : ParentScale.X,
		FMath::IsNearlyZero(ParentScale.Y) ? 1.0 : ParentScale.Y,
		FMath::IsNearlyZero(ParentScale.Z) ? 1.0 : ParentScale.Z);
	Seated->SetupAttachment(&Parent);
	Seated->SetUsingAbsoluteScale(true);
	const FQuat ParentTurn = ParentInCar.GetRotation();
	Seated->SetRelativeLocationAndRotation(
		ParentTurn.UnrotateVector(Origin - ParentInCar.GetLocation()) / SafeScale, ParentTurn.Inverse() * Facing);
	Seated->SetRelativeScale3D(FVector(Scale));
	Seated->RegisterComponent();

	if (Posed)
	{
		ApplyPose(*Posed, Body);
	}
	else if (USkeletalMeshComponent* Animated = Cast<USkeletalMeshComponent>(Seated))
	{
		Animated->PlayAnimation(Animation, true);
	}
	return Seated;
}
