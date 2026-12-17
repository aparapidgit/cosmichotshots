#include "Ability/ActiveAbility.h"

#include "Ability/VehicleAbilityComponent.h"
#include "CosmicHotshotsGame.h"
#include "Item/ItemSystemComponent.h"
#include "Item/ItemDefinition.h"
#include "Item/TrackObject.h"
#include "Race/RaceTrackerComponent.h"
#include "Race/TrackSplineTable.h"
#include "Vehicle/RaceVehicle.h"
#include "Vehicle/VehicleModifierComponent.h"
#include "Vehicle/VehicleModifierStack.h"

namespace
{
	// One modifier source per ability, so its speed changes show up (and end) as one thing.
	const FName SulgwenAbilitySource(TEXT("Ability.Sulgwen"));
	const FName RokkaAbilitySource(TEXT("Ability.Rokka"));
	// Rokka's computer driver also goes for a car this far (cm) behind her nose: one alongside.
	constexpr float RokkaChaseAlongside = 400.f;

	const int32 LeaderRank = 1;
	/** "Is the track straight" is sampled this often (cm). */
	constexpr float AIStraightSampleStep = 500.f;

	FVehicleModifierSpec MakeAbilityModifier(FName Source, EVehicleStat Stat, float Value, float Duration, float FadeOut)
	{
		FVehicleModifierSpec Spec;
		Spec.SourceId = Source;
		Spec.Stat = Stat;
		Spec.Value = Value;
		Spec.Duration = Duration;
		Spec.FadeOut = FadeOut;
		return Spec;
	}
}

// ---------------------------------------------------------------------------- context

const FRaceStepRacer& FAbilityContext::Self() const
{
	return Race->Racers[RacerId];
}

bool FAbilityContext::IsRival(int32 OtherId) const
{
	return OtherId != RacerId && Race->Racers.IsValidIndex(OtherId) && Race->Racers[OtherId].bInRace && !Race->Racers[OtherId].bFinished;
}

float FAbilityContext::GetAheadDistance(int32 OtherId) const
{
	return Track->WrappedDelta(Self().TrackDistance, Race->Racers[OtherId].TrackDistance);
}

int32 FAbilityContext::FindNearestRivalAhead(float MaxDistance) const
{
	int32 Nearest = INDEX_NONE;
	float NearestAhead = MaxDistance;
	for (int32 OtherId = 0; OtherId < Race->Racers.Num(); ++OtherId)
	{
		if (!IsRival(OtherId))
		{
			continue;
		}
		const float Ahead = GetAheadDistance(OtherId);
		if (Ahead > 0.f && Ahead <= NearestAhead)
		{
			Nearest = OtherId;
			NearestAhead = Ahead;
		}
	}
	return Nearest;
}

bool FAbilityContext::IsTrackStraight(float FromDistance, float Length, float MaxCurvature) const
{
	if (!Track)
	{
		return true;
	}
	for (float Ahead = 0.f; Ahead <= Length; Ahead += AIStraightSampleStep)
	{
		if (FMath::Abs(Track->GetCurvatureAtDistance(FromDistance + Ahead)) > MaxCurvature)
		{
			return false;
		}
	}
	return true;
}

bool FAbilityContext::QueueModifierOn(int32 OtherId, const FVehicleModifierSpec& Spec) const
{
	const ARaceVehicle* Other = Tracker ? Tracker->GetRacerVehicle(OtherId) : nullptr;
	if (!Other || !Other->GetModifiers())
	{
		return false;
	}
	Other->GetModifiers()->GetStack().Queue(Spec, SimTime);
	return true;
}

bool FAbilityContext::QueueEffectOn(int32 OtherId, FAbilityRemoteEffect Effect) const
{
	const ARaceVehicle* Other = Tracker ? Tracker->GetRacerVehicle(OtherId) : nullptr;
	if (!Other || !Other->GetAbility())
	{
		return false;
	}
	Effect.QueuedAtSimTime = SimTime;
	Other->GetAbility()->QueueEffect(Effect);
	return true;
}

// ---------------------------------------------------------------------------- Freya

UFreyaSurgeDefinition::UFreyaSurgeDefinition()
{
	ActiveTime = 5.5f;
}

TSubclassOf<UActiveAbilityBase> UFreyaSurgeDefinition::GetAbilityClass() const
{
	return UFreyaSurgeAbility::StaticClass();
}

void UFreyaSurgeAbility::Activate(const FAbilityContext& Context)
{
	// All four start on her and come out from there.
	Age = 0.f;
	HitMask = 0;
	Clones.Reset();
	for (int32 Index = 0; Index < NumClones; ++Index)
	{
		FFreyaClone& Clone = Clones.AddDefaulted_GetRef();
		Clone.TrackDistance = Context.Self().TrackDistance;
		Clone.Lateral = Context.Self().LateralOffset;
	}
}

void UFreyaSurgeAbility::FillLook(FAbilityLook& Look, bool bActive) const
{
	for (const FFreyaClone& Clone : Clones)
	{
		if (bActive && !Clone.bGone)
		{
			Look.ClonePlaces.Add(FVector2f(Clone.TrackDistance, Clone.Lateral));
		}
	}
}

FVector2D UFreyaSurgeAbility::GetFormationOffset(int32 Index) const
{
	const UFreyaSurgeDefinition* Def = GetDefinitionAs<UFreyaSurgeDefinition>();
	// Clones 0 and 1 end up ahead of her (left, right), 2 and 3 behind her (left, right).
	const bool bAhead = Index < NumClones / 2;
	const float SideSign = Index % 2 == 0 ? -1.f : 1.f;
	// First half of FormTime: out of her into a line across the track (the two for the front nearest her, the
	// two for the back outside them). Second half: from the line to their places.
	const float HalfForm = FMath::Max(Def->FormTime * 0.5f, UE_KINDA_SMALL_NUMBER);
	const float LineAlpha = FMath::Clamp(Age / HalfForm, 0.f, 1.f);
	const float PlaceAlpha = FMath::Clamp((Age - HalfForm) / HalfForm, 0.f, 1.f);
	const float LineSide = SideSign * Def->FormationSide * (bAhead ? 1.f : 2.f) * LineAlpha;
	return FVector2D((bAhead ? 1.f : -1.f) * Def->FormationAhead * PlaceAlpha, FMath::Lerp(LineSide, SideSign * Def->FormationSide, PlaceAlpha));
}

bool UFreyaSurgeAbility::StepActive(const FAbilityContext& Context, float DeltaTime)
{
	const UFreyaSurgeDefinition* Def = GetDefinitionAs<UFreyaSurgeDefinition>();
	Age += DeltaTime;
	const FRaceStepRacer& Self = Context.Self();
	// The clones stay between the walls; slow ground beside the road is theirs too (a rival there can be rammed).
	const float MaxLeft = Context.Track->GetEdgeHalfWidth(Self.TrackDistance, -1.f);
	const float MaxRight = Context.Track->GetEdgeHalfWidth(Self.TrackDistance, 1.f);
	bool bAnyLeft = false;

	for (int32 Index = 0; Index < Clones.Num(); ++Index)
	{
		FFreyaClone& Clone = Clones[Index];
		if (Clone.bGone)
		{
			continue;
		}
		bAnyLeft = true;

		// A rival that left the race is no target any more.
		if (Clone.TargetRacerId != INDEX_NONE && !Context.IsRival(Clone.TargetRacerId))
		{
			Clone.TargetRacerId = INDEX_NONE;
		}

		if (Clone.TargetRacerId == INDEX_NONE)
		{
			// Riding with her, in its place.
			const FVector2D Offset = GetFormationOffset(Index);
			Clone.TrackDistance = Context.Track->WrapDistance(Self.TrackDistance + Offset.X);
			Clone.Lateral = FMath::Clamp(Self.LateralOffset + Offset.Y, -MaxLeft, MaxRight);
			if (Age < Def->FormTime)
			{
				continue;
			}
			// In place: the nearest rival in reach that no other clone is after.
			float BestDistance = Def->SeekRange;
			for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
			{
				if (!Context.IsRival(OtherId) || (HitMask & (1u << OtherId)) != 0 || Clones.ContainsByPredicate([OtherId](const FFreyaClone& Other) { return !Other.bGone && Other.TargetRacerId == OtherId; }))
				{
					continue;
				}
				const FRaceStepRacer& Other = Context.Race->Racers[OtherId];
				const float Along = Context.Track->WrappedDelta(Clone.TrackDistance, Other.TrackDistance);
				const float Distance = FMath::Sqrt(FMath::Square(Along) + FMath::Square(Other.LateralOffset - Clone.Lateral));
				if (Distance <= BestDistance)
				{
					BestDistance = Distance;
					Clone.TargetRacerId = OtherId;
				}
			}
			continue;
		}

		// Dashing: it keeps up with the rival and closes in on top of that.
		const FRaceStepRacer& Target = Context.Race->Racers[Clone.TargetRacerId];
		Clone.TrackDistance = Context.Track->WrapDistance(Clone.TrackDistance + Target.ProgressSpeed * DeltaTime);
		const float Along = Context.Track->WrappedDelta(Clone.TrackDistance, Target.TrackDistance);
		const float Side = Target.LateralOffset - Clone.Lateral;
		const float Distance = FMath::Sqrt(FMath::Square(Along) + FMath::Square(Side));
		const float Step = Def->DashClosingSpeed * DeltaTime;
		if (Distance > Def->HitRadius + Step)
		{
			Clone.TrackDistance = Context.Track->WrapDistance(Clone.TrackDistance + Along / Distance * Step);
			Clone.Lateral = FMath::Clamp(Clone.Lateral + Side / Distance * Step, -MaxLeft, MaxRight);
			continue;
		}

		// It explodes on the rival, which is thrown away from where the clone came from.
		FAbilityRemoteEffect Hit;
		// Every hit of an item or ability is a bounce on the spot (developer decision, 2026-12-17).
		Hit.Reaction = EHitReaction::Bounce;
		Hit.ControlLossTime = Def->ControlLossTime;
		Hit.SpinTurns = Def->SpinTurns;
		Hit.SpeedKeep = Def->SpeedKeep;
		Hit.SpinThrustShare = Def->ThrustShare;
		Hit.SpinContactWeight = Def->ContactWeight;
		Hit.SlideSpeed = Side >= 0.f ? Def->SlideSpeed : -Def->SlideSpeed;
		Hit.SlideMinRoom = Def->SlideMinRoom;
		Context.QueueEffectOn(Clone.TargetRacerId, Hit);
		UE_LOG(LogCosmicRace, Log, TEXT("ABILITY clone hit: clone %d of racer %d hit racer %d"), Index, Context.RacerId, Clone.TargetRacerId);
		HitMask |= 1u << Clone.TargetRacerId;
		Clone.bGone = true;
	}
	// With the last clone gone the ability is over.
	return bAnyLeft;
}

// ---------------------------------------------------------------------------- Sulgwen

TSubclassOf<UActiveAbilityBase> USulgwenSurgeDefinition::GetAbilityClass() const
{
	return USulgwenSurgeAbility::StaticClass();
}

bool USulgwenSurgeAbility::CanActivate(const FAbilityContext& Context) const
{
	// Blocked while she leads: there is nobody to disrupt.
	return Context.Self().Rank != LeaderRank;
}

void USulgwenSurgeAbility::Activate(const FAbilityContext& Context)
{
	const USulgwenSurgeDefinition* Def = GetDefinitionAs<USulgwenSurgeDefinition>();
	Context.Modifiers->AddOrRefresh(MakeAbilityModifier(SulgwenAbilitySource, EVehicleStat::Acceleration, Def->SelfAcceleration, Def->ActiveTime, Def->FadeOut));
	Context.Modifiers->AddOrRefresh(MakeAbilityModifier(SulgwenAbilitySource, EVehicleStat::MaxSpeed, Def->SelfMaxSpeed, Def->ActiveTime, Def->FadeOut));

	// The thread pushes her along the track ...
	++Threads;
	ThreadRacer = INDEX_NONE;
	// Both moves follow the track where the car is, and both cars are ghosts meanwhile.
	FAbilityRemoteEffect Push;
	Push.bAlongTrack = true;
	Push.AlongTrackAcceleration = Def->SelfPushAcceleration;
	Push.Duration = Def->SelfPushTime;
	Push.GhostTime = Def->GhostTime;
	Context.QueueEffectOn(Context.RacerId, Push);

	// ... and pulls the leader back against it, wherever on the track he is.
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.IsRival(OtherId) && Context.Race->Racers[OtherId].Rank == LeaderRank)
		{
			FAbilityRemoteEffect Pull;
			Pull.bAlongTrack = true;
			Pull.AlongTrackAcceleration = -Def->LeaderPullAcceleration;
			Pull.Duration = Def->LeaderPullTime;
			Pull.GhostTime = Def->GhostTime;
			ThreadRacer = OtherId;
			Pull.bHostile = true;
			Context.QueueEffectOn(OtherId, Pull);
		}
	}
}

void USulgwenSurgeAbility::FillLook(FAbilityLook& Look, bool bActive) const
{
	Look.ThreadCount = Threads;
	Look.ThreadRacer = ThreadRacer;
}

// ---------------------------------------------------------------------------- Veyro

UVeyroTrailDefinition::UVeyroTrailDefinition()
{
	ActiveTime = 6.f;
}

TSubclassOf<UActiveAbilityBase> UVeyroTrailDefinition::GetAbilityClass() const
{
	return UVeyroTrailAbility::StaticClass();
}

bool UVeyroTrailAbility::CanActivate(const FAbilityContext& Context) const
{
	return Context.Items != nullptr;
}

void UVeyroTrailAbility::Activate(const FAbilityContext& Context)
{
	// The first piece comes at once.
	SinceLastPiece = GetDefinitionAs<UVeyroTrailDefinition>()->PieceSpacing;
	LastTrackDistance = Context.Self().TrackDistance;
	Pieces = 0;
	TrailId = Context.Items->NewTrailId();

	FAbilityRemoteEffect FreeBoost;
	FreeBoost.JetBoostTime = GetDefinitionAs<UVeyroTrailDefinition>()->FreeBoostTime;
	if (FreeBoost.JetBoostTime > 0.f)
	{
		Context.QueueEffectOn(Context.RacerId, FreeBoost);
	}
}

bool UVeyroTrailAbility::StepActive(const FAbilityContext& Context, float DeltaTime)
{
	const UVeyroTrailDefinition* Def = GetDefinitionAs<UVeyroTrailDefinition>();
	if (!Context.Items)
	{
		return false;
	}
	// The trail caught as many cars as it may: it is gone, and the ability with it.
	if (Def->MaxHits > 0 && Context.Items->IsTrailSpent(TrailId, Context.SimTime))
	{
		return false;
	}
	const FRaceStepRacer& Self = Context.Self();
	// Only driving forwards lays trail (a put-back or a spin does not).
	SinceLastPiece += FMath::Max(Context.Track->WrappedDelta(LastTrackDistance, Self.TrackDistance), 0.f);
	LastTrackDistance = Self.TrackDistance;
	if (SinceLastPiece < Def->PieceSpacing)
	{
		return true;
	}
	SinceLastPiece = 0.f;

	FTrackObject Piece;
	Piece.Type = ETrackObjectType::Trail;
	Piece.OwnerRacerId = Context.RacerId;
	Piece.TrackDistance = Context.Track->WrapDistance(Self.TrackDistance - Def->DropBehind);
	Piece.Lateral = Self.LateralOffset;
	Piece.TriggerRadius = Context.bDrifting ? Def->DriftPieceRadius : Def->PieceRadius;
	Piece.TimeRemaining = Def->PieceLifetime;
	Piece.bSpareOwner = true;
	Piece.RehitDelay = Def->RehitDelay;
	Piece.TrailId = TrailId;
	Piece.TrailMaxHits = Def->MaxHits;
	// As an item hit (thrown aside, easy to push while it spins), with the trail's own time, turns and speed.
	Piece.Hit.ControlLossTime = Def->ControlLossTime;
	Piece.Hit.SpinTurns = Def->SpinTurns;
	Piece.Hit.SpeedKeep = Def->SpeedKeep;
	Piece.Hit.Reaction = Def->Reaction;
	Context.Items->QueueTrackObject(MoveTemp(Piece), Context.SimTime);
	++Pieces;
	return true;
}

// ---------------------------------------------------------------------------- Rokka

TSubclassOf<UActiveAbilityBase> URokkaRamDefinition::GetAbilityClass() const
{
	return URokkaRamAbility::StaticClass();
}

void URokkaRamAbility::Activate(const FAbilityContext& Context)
{
	const URokkaRamDefinition* Def = GetDefinitionAs<URokkaRamDefinition>();
	Hits = 0;
	RivalCooldowns.Reset();
	ChaseTarget = INDEX_NONE;

	FAbilityRemoteEffect FreeBoost;
	FreeBoost.JetBoostTime = Def->ActiveTime;
	Context.QueueEffectOn(Context.RacerId, FreeBoost);
	Context.Modifiers->AddOrRefresh(MakeAbilityModifier(RokkaAbilitySource, EVehicleStat::RamPower, Def->RamMultiplier, Def->ActiveTime, Def->FadeOut));
	Context.Modifiers->AddOrRefresh(MakeAbilityModifier(RokkaAbilitySource, EVehicleStat::Stability, Def->RamMultiplier, Def->ActiveTime, Def->FadeOut));
}

bool URokkaRamAbility::StepActive(const FAbilityContext& Context, float DeltaTime)
{
	const URokkaRamDefinition* Def = GetDefinitionAs<URokkaRamDefinition>();
	RivalCooldowns.SetNumZeroed(Context.Race->Racers.Num());
	for (float& Cooldown : RivalCooldowns)
	{
		Cooldown = FMath::Max(Cooldown - DeltaTime, 0.f);
	}

	// Every car she touched in the previous step (the contacts of the fixed step) is hit.
	for (const FIntPoint& Pair : Context.Race->ContactPairs)
	{
		const int32 OtherId = Pair.X == Context.RacerId ? Pair.Y : Pair.Y == Context.RacerId ? Pair.X : INDEX_NONE;
		if (Hits >= Def->MaxHits || !Context.IsRival(OtherId) || RivalCooldowns[OtherId] > 0.f)
		{
			continue;
		}
		FAbilityRemoteEffect Hit;
		// Every hit of an item or ability is a bounce on the spot (developer decision, 2026-12-17).
		Hit.Reaction = EHitReaction::Bounce;
		Hit.ControlLossTime = Def->ControlLossTime;
		Hit.SpinTurns = Def->SpinTurns;
		Hit.SpeedKeep = Def->SpeedKeep;
		Hit.SpinThrustShare = Def->ThrustShare;
		Hit.SpinContactWeight = Def->ContactWeight;
		// Thrown to its own side of her.
		Hit.SlideSpeed = Context.Race->Racers[OtherId].LateralOffset >= Context.Self().LateralOffset ? Def->SlideSpeed : -Def->SlideSpeed;
		Hit.SlideMinRoom = Def->SlideMinRoom;
		if (Context.QueueEffectOn(OtherId, Hit))
		{
			RivalCooldowns[OtherId] = Def->RivalCooldown;
			++Hits;
			UE_LOG(LogCosmicRace, Log, TEXT("ABILITY ram hit: racer %d hit racer %d (%d of %d)"), Context.RacerId, OtherId, Hits, Def->MaxHits);
		}
	}

	ChaseTarget = INDEX_NONE;
	if (Hits < Def->MaxHits)
	{
		// Computer driver: go for the nearest rival ahead or alongside that a hit would count on.
		float NearestAhead = Def->AIChaseRange;
		for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
		{
			if (!Context.IsRival(OtherId) || RivalCooldowns[OtherId] > 0.f)
			{
				continue;
			}
			const float Ahead = Context.GetAheadDistance(OtherId);
			if (Ahead > -RokkaChaseAlongside && Ahead <= NearestAhead)
			{
				ChaseTarget = OtherId;
				NearestAhead = Ahead;
			}
		}
		return true;
	}
	// The last rival is hit: the free boost and the heavier car end now.
	FAbilityRemoteEffect EndBoost;
	EndBoost.bEndJetBoost = true;
	Context.QueueEffectOn(Context.RacerId, EndBoost);
	Context.Modifiers->Remove(RokkaAbilitySource, Def->FadeOut);
	return false;
}

// ---------------------------------------------------------------------------- Killjoke

TSubclassOf<UActiveAbilityBase> UKilljokeDisruptionDefinition::GetAbilityClass() const
{
	return UKilljokeDisruptionAbility::StaticClass();
}

bool UKilljokeDisruptionAbility::CanActivate(const FAbilityContext& Context) const
{
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.IsRival(OtherId) && Context.Race->Racers[OtherId].Rank < Context.Self().Rank)
		{
			return true;
		}
	}
	return false;
}

void UKilljokeDisruptionAbility::Activate(const FAbilityContext& Context)
{
	const UKilljokeDisruptionDefinition* Def = GetDefinitionAs<UKilljokeDisruptionDefinition>();
	++Strikes;
	StruckMask = 0;
	// Every rival ahead is struck the same: no control, spinning on the spot (no push to the side).
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.IsRival(OtherId) && Context.Race->Racers[OtherId].Rank < Context.Self().Rank)
		{
			FAbilityRemoteEffect Strike;
			Strike.ControlLossTime = Def->ControlLossTime;
			Strike.SpinTurns = Def->SpinTurns;
			Strike.SpeedKeep = Def->SpeedKeep;
			Strike.Reaction = Def->Reaction;
			Strike.SpinThrustShare = Def->ThrustShare;
			Strike.SpinContactWeight = Def->ContactWeight;
			Context.QueueEffectOn(OtherId, Strike);
			StruckMask |= 1u << OtherId;
		}
	}
}

void UKilljokeDisruptionAbility::FillLook(FAbilityLook& Look, bool bActive) const
{
	Look.StrikeCount = Strikes;
	Look.StruckMask = StruckMask;
}

// ---------------------------------------------------------------------------- Glick

TSubclassOf<UActiveAbilityBase> UGlickMagnetDefinition::GetAbilityClass() const
{
	return UGlickMagnetAbility::StaticClass();
}

bool UGlickMagnetAbility::IsInRange(const FAbilityContext& Context, int32 OtherId) const
{
	if (!Context.IsRival(OtherId))
	{
		return false;
	}
	const float Ahead = Context.GetAheadDistance(OtherId);
	const float Sideways = Context.Race->Racers[OtherId].LateralOffset - Context.Self().LateralOffset;
	return FMath::Sqrt(Ahead * Ahead + Sideways * Sideways) <= GetDefinitionAs<UGlickMagnetDefinition>()->Range;
}

void UGlickMagnetAbility::FillLook(FAbilityLook& Look, bool bActive) const
{
	Look.PulseCount = Pulses;
	Look.PulseRange = GetDefinitionAs<UGlickMagnetDefinition>()->Range;
}

bool UGlickMagnetAbility::CanActivate(const FAbilityContext& Context) const
{
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (IsInRange(Context, OtherId))
		{
			return true;
		}
	}
	return false;
}

void UGlickMagnetAbility::Activate(const FAbilityContext& Context)
{
	const UGlickMagnetDefinition* Def = GetDefinitionAs<UGlickMagnetDefinition>();
	const FTrackFrame OwnFrame = Context.Track->GetFrameAtDistance(Context.Self().TrackDistance);
	const FVector OwnPlace = OwnFrame.Location + OwnFrame.Right * Context.Self().LateralOffset;
	++Pulses;

	// Each car in range is thrown away from where Glick is now and has no control for a while.
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (!IsInRange(Context, OtherId))
		{
			continue;
		}
		const FRaceStepRacer& Other = Context.Race->Racers[OtherId];
		const FTrackFrame OtherFrame = Context.Track->GetFrameAtDistance(Other.TrackDistance);
		const FVector OtherPlace = OtherFrame.Location + OtherFrame.Right * Other.LateralOffset;

		FVector Away;
		if (Context.GetAheadDistance(OtherId) > 0.f)
		{
			// A car ahead of him is thrown to the side, never forward: to its own side of him, or the
			// other way when the wall is near there.
			float Side = Other.LateralOffset >= Context.Self().LateralOffset ? 1.f : -1.f;
			if (Context.Track->GetEdgeHalfWidth(Other.TrackDistance, Side) - Other.LateralOffset * Side < Def->SideMinRoom)
			{
				Side = -Side;
			}
			Away = OtherFrame.Right.GetSafeNormal2D() * Side;
		}
		else
		{
			// A car level with him or behind is thrown away from him (one exactly on his spot: back).
			Away = (OtherPlace - OwnPlace).GetSafeNormal2D();
			if (Away.IsNearlyZero())
			{
				Away = -OwnFrame.Direction.GetSafeNormal2D();
			}
		}
		FAbilityRemoteEffect Throw;
		Throw.Acceleration = Away * Def->PushAcceleration;
		Throw.Duration = Def->PushTime;
		Throw.ControlLossTime = Def->ControlLossTime;
		Throw.SpinTurns = Def->SpinTurns;
		Throw.SpeedKeep = Def->SpeedKeep;
		Throw.Reaction = Def->Reaction;
		Throw.SpinThrustShare = Def->ThrustShare;
		Throw.SpinContactWeight = Def->ContactWeight;
		Context.QueueEffectOn(OtherId, Throw);
	}
}

// ---------------------------------------------------------------------------- Spark

TSubclassOf<UActiveAbilityBase> USparkTeleportDefinition::GetAbilityClass() const
{
	return USparkTeleportAbility::StaticClass();
}

int32 USparkTeleportAbility::FindTarget(const FAbilityContext& Context) const
{
	const USparkTeleportDefinition* Def = GetDefinitionAs<USparkTeleportDefinition>();
	const int32 Target = Context.FindNearestRivalAhead(Def->Range);
	// The spot behind the rival must still be ahead of Spark: no teleporting backwards.
	if (Target == INDEX_NONE || Context.GetAheadDistance(Target) <= Def->BehindDistance)
	{
		return INDEX_NONE;
	}

	// The spot must be free of other cars.
	const FRaceStepRacer& Rival = Context.Race->Racers[Target];
	const float SpotDistance = Rival.TrackDistance - Def->BehindDistance;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (!Context.IsRival(OtherId))
		{
			continue;
		}
		const FRaceStepRacer& Other = Context.Race->Racers[OtherId];
		if (FMath::Abs(Context.Track->WrappedDelta(SpotDistance, Other.TrackDistance)) < Def->FreeLength
			&& FMath::Abs(Other.LateralOffset - Rival.LateralOffset) < Def->FreeWidth)
		{
			return INDEX_NONE;
		}
	}
	return Target;
}

bool USparkTeleportAbility::CanActivate(const FAbilityContext& Context) const
{
	return FindTarget(Context) != INDEX_NONE;
}

void USparkTeleportAbility::Activate(const FAbilityContext& Context)
{
	const int32 Target = FindTarget(Context);
	if (Target == INDEX_NONE)
	{
		return;
	}
	// Behind the rival, on the rival's line, with a free boost: he still has to overtake by driving.
	FAbilityRemoteEffect Move;
	Move.JetBoostTime = GetDefinitionAs<USparkTeleportDefinition>()->FreeBoostTime;
	Move.bRelocate = true;
	Move.TrackDistance = Context.Race->Racers[Target].TrackDistance - GetDefinitionAs<USparkTeleportDefinition>()->BehindDistance;
	Move.Lateral = Context.Race->Racers[Target].LateralOffset;
	Context.QueueEffectOn(Context.RacerId, Move);
	++Glitches;
	LeftPlace = FVector2f(Context.Self().TrackDistance, Context.Self().LateralOffset);
}

void USparkTeleportAbility::FillLook(FAbilityLook& Look, bool bActive) const
{
	Look.GlitchCount = Glitches;
	if (Glitches > 0)
	{
		Look.GlitchPlaces.Add(LeftPlace);
	}
}

// ---------------------------------------------------------------------------- Wilqis

TSubclassOf<UActiveAbilityBase> UWilqisSwapDefinition::GetAbilityClass() const
{
	return UWilqisSwapAbility::StaticClass();
}

bool UWilqisSwapAbility::CanActivate(const FAbilityContext& Context) const
{
	return Context.FindNearestRivalAhead(GetDefinitionAs<UWilqisSwapDefinition>()->Range) != INDEX_NONE;
}

void UWilqisSwapAbility::Activate(const FAbilityContext& Context)
{
	const int32 Target = Context.FindNearestRivalAhead(GetDefinitionAs<UWilqisSwapDefinition>()->Range);
	if (Target == INDEX_NONE)
	{
		return;
	}
	// Both cars move in their NEXT step, so they are never in the same place: each takes the other's
	// spot on the track, aligned with the track, with its own speed.
	const FRaceStepRacer& Rival = Context.Race->Racers[Target];
	FAbilityRemoteEffect ToRivalsPlace;
	ToRivalsPlace.bRelocate = true;
	ToRivalsPlace.TrackDistance = Rival.TrackDistance;
	ToRivalsPlace.Lateral = Rival.LateralOffset;

	FAbilityRemoteEffect ToOwnPlace;
	ToOwnPlace.bRelocate = true;
	ToOwnPlace.TrackDistance = Context.Self().TrackDistance;
	ToOwnPlace.Lateral = Context.Self().LateralOffset;

	Context.QueueEffectOn(Context.RacerId, ToRivalsPlace);
	Context.QueueEffectOn(Target, ToOwnPlace);
	++Glitches;
	LeftPlaces[0] = FVector2f(Context.Self().TrackDistance, Context.Self().LateralOffset);
	LeftPlaces[1] = FVector2f(Rival.TrackDistance, Rival.LateralOffset);
}

void UWilqisSwapAbility::FillLook(FAbilityLook& Look, bool bActive) const
{
	Look.GlitchCount = Glitches;
	if (Glitches > 0)
	{
		Look.GlitchPlaces.Append(LeftPlaces, UE_ARRAY_COUNT(LeftPlaces));
	}
}

// ---------------------------------------------------------------------------- Computer drivers: is now a good moment?

bool UActiveAbilityBase::IsTrackStraightFrom(const FAbilityContext& Context, float TrackDistance) const
{
	const UActiveAbilityDefinition* Def = GetDefinition();
	return !Def || Context.IsTrackStraight(TrackDistance, Def->AIStraightLength, Def->AIStraightCurvature);
}

bool UFreyaSurgeAbility::IsWorthUsing(const FAbilityContext& Context) const
{
	// The clones go for whoever is near her, ahead or behind.
	const float Range = GetDefinitionAs<UFreyaSurgeDefinition>()->AIRivalRange;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.IsRival(OtherId) && FMath::Abs(Context.GetAheadDistance(OtherId)) <= Range)
		{
			return true;
		}
	}
	return false;
}

bool UVeyroTrailAbility::IsWorthUsing(const FAbilityContext& Context) const
{
	// A trail is for whoever comes behind: with a rival close behind him.
	const float Range = GetDefinitionAs<UVeyroTrailDefinition>()->AIRivalRange;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		const float Ahead = Context.IsRival(OtherId) ? Context.GetAheadDistance(OtherId) : 1.f;
		if (Ahead < 0.f && Ahead >= -Range)
		{
			return true;
		}
	}
	return false;
}

bool URokkaRamAbility::IsWorthUsing(const FAbilityContext& Context) const
{
	// A free boost that takes out whoever she runs into: with somebody ahead to run into.
	return Context.FindNearestRivalAhead(GetDefinitionAs<URokkaRamDefinition>()->AIChaseRange) != INDEX_NONE;
}

bool USulgwenSurgeAbility::IsWorthUsing(const FAbilityContext& Context) const
{
	// Her push plus a leader pulled back: only when the leader is near enough for that to turn into a pass.
	const float LeaderRange = GetDefinitionAs<USulgwenSurgeDefinition>()->AILeaderRange;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.IsRival(OtherId) && Context.Race->Racers[OtherId].Rank == LeaderRank)
		{
			const float Ahead = Context.GetAheadDistance(OtherId);
			return Ahead > 0.f && Ahead <= LeaderRange && IsTrackStraightFrom(Context, Context.Self().TrackDistance);
		}
	}
	return false;
}

bool UKilljokeDisruptionAbility::IsWorthUsing(const FAbilityContext& Context) const
{
	// It takes control from everybody ahead of him: the more of them are near, the more places it can win.
	const UKilljokeDisruptionDefinition* Def = GetDefinitionAs<UKilljokeDisruptionDefinition>();
	int32 NumAhead = 0;
	int32 NumNear = 0;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.IsRival(OtherId) && Context.Race->Racers[OtherId].Rank < Context.Self().Rank)
		{
			++NumAhead;
			const float Ahead = Context.GetAheadDistance(OtherId);
			NumNear += (Ahead > 0.f && Ahead <= Def->AIRivalRange) ? 1 : 0;
		}
	}
	return NumNear >= 1 && NumNear >= FMath::Min(Def->AIMinRivals, NumAhead);
}

bool UGlickMagnetAbility::IsWorthUsing(const FAbilityContext& Context) const
{
	// The pulse throws every car in reach off its line, whether ahead or behind.
	int32 NumInRange = 0;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		NumInRange += IsInRange(Context, OtherId) ? 1 : 0;
	}
	return NumInRange >= GetDefinitionAs<UGlickMagnetDefinition>()->AIMinRivals;
}

bool USparkTeleportAbility::IsWorthUsing(const FAbilityContext& Context) const
{
	// A short hop is a wasted segment, and coming out in a corner behind a rival is asking for a wall.
	const USparkTeleportDefinition* Def = GetDefinitionAs<USparkTeleportDefinition>();
	const int32 Target = FindTarget(Context);
	return Target != INDEX_NONE && Context.GetAheadDistance(Target) - Def->BehindDistance >= Def->AIMinGain
		&& IsTrackStraightFrom(Context, Context.Race->Racers[Target].TrackDistance - Def->BehindDistance);
}

bool UWilqisSwapAbility::IsWorthUsing(const FAbilityContext& Context) const
{
	const UWilqisSwapDefinition* Def = GetDefinitionAs<UWilqisSwapDefinition>();
	const int32 Target = Context.FindNearestRivalAhead(Def->Range);
	return Target != INDEX_NONE && Context.GetAheadDistance(Target) >= Def->AIMinGain
		&& IsTrackStraightFrom(Context, Context.Race->Racers[Target].TrackDistance);
}
