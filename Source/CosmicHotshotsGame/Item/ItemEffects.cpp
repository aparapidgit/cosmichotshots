#include "Item/ItemEffects.h"

#include "CosmicHotshotsGame.h"
#include "HAL/IConsoleManager.h"
#include "Item/ItemSystemComponent.h"
#include "Item/TrackObject.h"
#include "Race/RaceTrackerComponent.h"
#include "Race/TrackSplineTable.h"
#include "Vehicle/HoverMovementComponent.h"
#include "Vehicle/HoverSim.h"
#include "Vehicle/RaceVehicle.h"

namespace
{
	TAutoConsoleVariable<float> CVarBuzznukaTurnRadius(
		TEXT("ch.Item.Buzznuka.TurnRadius"), -1.f,
		TEXT("Dev: the tightest corner (radius, cm) a Buzznuka can follow. Negative = the item's asset."), ECVF_Cheat);

	/** A beam is checked against the track's walls this often along its length (cm). */
	constexpr float BeamWallSampleStep = 200.f;
}

bool FItemUseContext::QueueHitOn(int32 OtherId, const FItemHit& Hit, float Side) const
{
	FAbilityRemoteEffect Effect;
	Effect.ControlLossTime = Hit.ControlLossTime;
	Effect.SpinTurns = Hit.SpinTurns * Side;
	Effect.SpeedKeep = Hit.SpeedKeep;
	Effect.Reaction = Hit.Reaction;
	Effect.SlideSpeed = Hit.SlideSpeed * Side;
	Effect.SlideMinRoom = Hit.SlideMinRoom;
	Effect.SpinContactWeight = Hit.ContactWeight;
	Effect.SpinThrustShare = Hit.ThrustShare;
	return QueueEffectOn(OtherId, Effect);
}

// ---------------------------------------------------------------------------- Jet Boost

void UJetBoostItemEffect::Use(const FItemUseContext& Context) const
{
	FAbilityRemoteEffect Jet;
	Jet.JetBoostTime = GetItemAs<UJetBoostItemDefinition>(Context)->Duration;
	Context.QueueEffectOn(Context.RacerId, Jet);
}

bool UJetBoostItemEffect::IsWorthUsing(const FItemUseContext& Context) const
{
	// A boost that runs into a corner is wasted: wait for a straight.
	const UJetBoostItemDefinition* Def = GetItemAs<UJetBoostItemDefinition>(Context);
	return Context.IsTrackStraight(Context.Self().TrackDistance, Def->AIStraightLength, Def->AIStraightCurvature);
}

// ---------------------------------------------------------------------------- Energy Cell

bool UEnergyCellItemEffect::CanUse(const FItemUseContext& Context) const
{
	const UHoverMovementComponent* Movement = Context.User ? Context.User->GetHoverMovement() : nullptr;
	if (!Movement)
	{
		return false;
	}
	const float Needed = GetItemAs<UEnergyCellItemDefinition>(Context)->Segments * Movement->GetBoostSegmentSize();
	const float Room = FDriftBoostState::MaxBoostCharge - Movement->GetBoostChargeForStep(Context.SimTime);
	return Room >= Needed - UE_KINDA_SMALL_NUMBER;
}

void UEnergyCellItemEffect::Use(const FItemUseContext& Context) const
{
	FAbilityRemoteEffect Fill;
	Fill.BoostSegmentsDelta = static_cast<float>(GetItemAs<UEnergyCellItemDefinition>(Context)->Segments);
	Context.QueueEffectOn(Context.RacerId, Fill);
}

// ---------------------------------------------------------------------------- Shield

void UShieldItemEffect::Use(const FItemUseContext& Context) const
{
	const UShieldItemDefinition* Def = GetItemAs<UShieldItemDefinition>(Context);
	FAbilityRemoteEffect Shield;
	Shield.ShieldTime = Def->MaxDuration;
	Shield.ShieldRamMultiplier = Def->RamMultiplier;
	Context.QueueEffectOn(Context.RacerId, Shield);
}

bool UShieldItemEffect::IsWorthUsing(const FItemUseContext& Context) const
{
	// A fight is near: a rival close ahead or behind.
	const float Range = GetItemAs<UShieldItemDefinition>(Context)->AIRivalRange;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.IsRival(OtherId) && FMath::Abs(Context.GetAheadDistance(OtherId)) <= Range)
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------- Laser Pulse

bool ULaserPulseItemDefinition::GetAimIndicator(float& OutRange, float& OutHalfWidth) const
{
	OutRange = Range;
	OutHalfWidth = Tolerance;
	return true;
}

int32 ULaserPulseItemEffect::FindTarget(const FItemUseContext& Context, bool bStopAtWalls, float& OutSide, float& OutDistance) const
{
	const ULaserPulseItemDefinition* Def = GetItemAs<ULaserPulseItemDefinition>(Context);
	FVector Origin;
	FVector Nose;
	if (!URaceTrackerComponent::ReadBodyPose(Context.User, Origin, Nose))
	{
		return INDEX_NONE;
	}
	const FVector Forward = Nose.GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);

	// The beam ends where it leaves the track (a wall).
	float Reach = Def->Range;
	if (bStopAtWalls && Context.Track)
	{
		for (float Along = BeamWallSampleStep; Along <= Def->Range; Along += BeamWallSampleStep)
		{
			const FTrackProjection Spot = Context.Track->Project(Origin + Forward * Along);
			if (FMath::Abs(Spot.LateralOffset) > Context.Track->GetEdgeHalfWidth(Spot.Distance, Spot.LateralOffset))
			{
				Reach = Along;
				break;
			}
		}
	}

	int32 Target = INDEX_NONE;
	float TargetAlong = Reach;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (!Context.IsRival(OtherId))
		{
			continue;
		}
		const TOptional<FVector> Location = URaceTrackerComponent::ReadBodyLocation(Context.Tracker->GetRacerVehicle(OtherId));
		if (!Location.IsSet())
		{
			continue;
		}
		const FVector ToOther = Location.GetValue() - Origin;
		const float Along = static_cast<float>(FVector::DotProduct(ToOther, Forward));
		const float Side = static_cast<float>(FVector::DotProduct(ToOther, Right));
		if (Along > 0.f && Along <= TargetAlong && FMath::Abs(Side) <= Def->Tolerance)
		{
			Target = OtherId;
			TargetAlong = Along;
			OutSide = Side >= 0.f ? 1.f : -1.f;
		}
	}
	OutDistance = TargetAlong;
	return Target;
}

void ULaserPulseItemEffect::Use(const FItemUseContext& Context) const
{
	float Side = 1.f;
	float Distance = 0.f;
	const int32 Target = FindTarget(Context, /*bStopAtWalls=*/true, Side, Distance);
	if (Target != INDEX_NONE)
	{
		Context.QueueHitOn(Target, GetItemAs<ULaserPulseItemDefinition>(Context)->Hit, Side);
	}
	UE_LOG(LogCosmicRace, Log, TEXT("LASER %s t=%.3f %s%s reach=%.0f"), *GetNameSafe(Context.User), Context.Race->RaceTime,
		Target != INDEX_NONE ? TEXT("hit ") : TEXT("missed"), Target != INDEX_NONE ? *GetNameSafe(Context.Tracker->GetRacerVehicle(Target)) : TEXT(""), Distance);
}

bool ULaserPulseItemEffect::IsWorthUsing(const FItemUseContext& Context) const
{
	float Side = 1.f;
	float Distance = 0.f;
	return FindTarget(Context, /*bStopAtWalls=*/false, Side, Distance) != INDEX_NONE;
}

// ---------------------------------------------------------------------------- Mine

void UMineItemEffect::Use(const FItemUseContext& Context) const
{
	const UMineItemDefinition* Def = GetItemAs<UMineItemDefinition>(Context);
	const FRaceStepRacer& Self = Context.Self();

	FTrackObject Mine;
	Mine.Type = ETrackObjectType::Mine;
	Mine.Item = Def;
	Mine.OwnerRacerId = Context.RacerId;
	Mine.TrackDistance = Context.Track->WrapDistance(Self.TrackDistance - Def->DropBehind);
	// On the track, even when the car itself is against a wall (on the slow ground beside the road when the car is there).
	const float MaxLateral = FMath::Max(Context.Track->GetEdgeHalfWidth(Mine.TrackDistance, Self.LateralOffset) - Def->TriggerRadius, 0.f);
	Mine.Lateral = FMath::Clamp(Self.LateralOffset, -MaxLateral, MaxLateral);
	Mine.TriggerRadius = Def->TriggerRadius;
	Mine.Hit = Def->Hit;
	Context.Items->AddTrackObject(MoveTemp(Mine));
}

bool UMineItemEffect::IsWorthUsing(const FItemUseContext& Context) const
{
	// A rival follows in this car's lane.
	const UMineItemDefinition* Def = GetItemAs<UMineItemDefinition>(Context);
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (!Context.IsRival(OtherId))
		{
			continue;
		}
		const float Ahead = Context.GetAheadDistance(OtherId);
		if (Ahead < 0.f && Ahead >= -Def->AIRivalRange
			&& FMath::Abs(Context.Race->Racers[OtherId].LateralOffset - Context.Self().LateralOffset) <= Def->AILaneHalfWidth)
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------- Wallmesh

ULaserPulseItemDefinition::ULaserPulseItemDefinition()
{
	Hit.Reaction = EHitReaction::Bounce;
}

UMineItemDefinition::UMineItemDefinition()
{
	Hit.Reaction = EHitReaction::Bounce;
}

UWallmeshItemDefinition::UWallmeshItemDefinition()
{
	// The car stops on the spot (developer decision, 2026-12-17); the short time without control is Claude's value.
	Hit.Reaction = EHitReaction::Stop;
	Hit.ControlLossTime = 0.5f;
	Hit.SpeedKeep = 0.f;
}

void UWallmeshItemEffect::Use(const FItemUseContext& Context) const
{
	const UWallmeshItemDefinition* Def = GetItemAs<UWallmeshItemDefinition>(Context);
	FRandomStream& Random = Context.Items->GetStepRandom();

	FTrackObject Wall;
	Wall.Type = ETrackObjectType::Wallmesh;
	Wall.Item = Def;
	Wall.OwnerRacerId = Context.RacerId;
	Wall.TrackDistance = Context.Track->WrapDistance(Context.Self().TrackDistance - Def->DropBehind);
	// From wall to wall, the slow ground beside the road included (a car there must not get around it).
	const float WallLeft = Context.Track->GetEdgeHalfWidth(Wall.TrackDistance, -1.f);
	const float WallRight = Context.Track->GetEdgeHalfWidth(Wall.TrackDistance, 1.f);
	Wall.TrackHalfWidth = (WallLeft + WallRight) * 0.5f;
	Wall.LateralCentre = (WallRight - WallLeft) * 0.5f;
	Wall.CarHalfWidth = Def->CarHalfWidth;
	Wall.Hit = Def->Hit;

	// Each hole swings around a random place in its own stretch of the track's width, with its own size, reach and pace.
	const int32 NumHoles = FMath::Max(Def->NumHoles, 1);
	const float StretchWidth = 2.f * Wall.TrackHalfWidth / NumHoles;
	for (int32 Index = 0; Index < NumHoles; ++Index)
	{
		FWallHole& Hole = Wall.Holes.AddDefaulted_GetRef();
		Hole.HalfWidth = Random.FRandRange(Def->HoleHalfWidthMin, FMath::Max(Def->HoleHalfWidthMin, Def->HoleHalfWidthMax));
		const float Room = FMath::Max(StretchWidth * 0.5f - Hole.HalfWidth, 0.f);
		Hole.BaseLateral = -Wall.TrackHalfWidth + StretchWidth * (Index + 0.5f) + Random.FRandRange(-Room, Room);
		Hole.Amplitude = Random.FRandRange(Def->SwingMin, FMath::Max(Def->SwingMin, Def->SwingMax));
		Hole.Period = Random.FRandRange(Def->SwingPeriodMin, FMath::Max(Def->SwingPeriodMin, Def->SwingPeriodMax));
		Hole.Phase = Random.FRandRange(0.f, UE_TWO_PI);
	}
	Context.Items->AddTrackObject(MoveTemp(Wall));
}

bool UWallmeshItemEffect::IsWorthUsing(const FItemUseContext& Context) const
{
	// Somebody follows closely enough to meet the wall before reading its holes.
	const float Range = GetItemAs<UWallmeshItemDefinition>(Context)->AIRivalRange;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.IsRival(OtherId))
		{
			const float Ahead = Context.GetAheadDistance(OtherId);
			if (Ahead < 0.f && Ahead >= -Range)
			{
				return true;
			}
		}
	}
	return false;
}

// ---------------------------------------------------------------------------- Buzznuka

int32 UBuzznukaItemEffect::FindTarget(const FItemUseContext& Context) const
{
	const UBuzznukaItemDefinition* Def = GetItemAs<UBuzznukaItemDefinition>(Context);
	int32 Nearest = INDEX_NONE;
	float NearestAhead = Def->LockRange;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (!Context.IsRival(OtherId))
		{
			continue;
		}
		const float Ahead = Context.GetAheadDistance(OtherId);
		if (Ahead >= Def->MinLockGap && Ahead <= NearestAhead)
		{
			Nearest = OtherId;
			NearestAhead = Ahead;
		}
	}
	return Nearest;
}

bool UBuzznukaItemEffect::IsWorthUsing(const FItemUseContext& Context) const
{
	return FindTarget(Context) != INDEX_NONE;
}

void UBuzznukaItemEffect::Use(const FItemUseContext& Context) const
{
	const UBuzznukaItemDefinition* Def = GetItemAs<UBuzznukaItemDefinition>(Context);
	const int32 Target = FindTarget(Context);
	const FRaceStepRacer& Self = Context.Self();

	FItemProjectile Shot;
	Shot.Item = Def;
	Shot.OwnerRacerId = Context.RacerId;
	Shot.TargetRacerId = Target;
	Shot.TrackDistance = Context.Track->WrapDistance(Self.TrackDistance + Def->LaunchAhead);
	const float LaunchHalfWidth = Context.Track->GetEdgeHalfWidth(Shot.TrackDistance, Self.LateralOffset);
	Shot.Lateral = FMath::Clamp(Self.LateralOffset, -LaunchHalfWidth, LaunchHalfWidth);
	Shot.Speed = Def->Speed;
	Shot.SteerSpeed = Def->SteerSpeed;
	const float TurnRadiusOverride = CVarBuzznukaTurnRadius.GetValueOnAnyThread();
	// Without a target it does not follow the track at all: it flies straight.
	Shot.TurnCurvature = Target != INDEX_NONE ? 1.f / FMath::Max(TurnRadiusOverride >= 0.f ? TurnRadiusOverride : Def->TurnRadius, 1.f) : 0.f;
	Shot.SwayAmplitude = Def->SwayAmplitude;
	Shot.SwayPeriod = Def->SwayPeriod;
	Shot.HitRadius = Def->HitRadius;
	Shot.HalfWidth = Def->HalfWidth;
	Shot.TimeRemaining = Target != INDEX_NONE ? Def->MaxTime : Def->StraightMaxTime;
	Shot.StartGap = Target != INDEX_NONE ? FMath::Max(Context.Track->WrappedDelta(Shot.TrackDistance, Context.Race->Racers[Target].TrackDistance), 1.f) : 0.f;
	Shot.Hit = Def->Hit;
	Context.Items->AddProjectile(MoveTemp(Shot));
}

// ---------------------------------------------------------------------------- Dark Stratus

UTimelessSpeedItemDefinition::UTimelessSpeedItemDefinition()
{
	bComebackItem = true;
}

UDarkStratusItemDefinition::UDarkStratusItemDefinition()
{
	bComebackItem = true;
	// Four seconds without control (developer decision), shown as a bounce; the car nearly stops, as after every hit.
	Hit.ControlLossTime = 4.f;
	Hit.SpinTurns = 2.f;
	Hit.SpeedKeep = 0.2f;
	Hit.Reaction = EHitReaction::Bounce;
	Hit.SlideSpeed = 200.f;
	Hit.ThrustShare = 0.5f;
}

bool UDarkStratusItemEffect::CanUse(const FItemUseContext& Context) const
{
	const double Own = Context.Self().Progress;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.IsRival(OtherId) && Context.Race->Racers[OtherId].Progress > Own)
		{
			return true;
		}
	}
	return false;
}

void UDarkStratusItemEffect::Use(const FItemUseContext& Context) const
{
	const UDarkStratusItemDefinition* Def = GetItemAs<UDarkStratusItemDefinition>(Context);
	const FRaceStepRacer& Self = Context.Self();

	FItemProjectile Ball;
	Ball.bSweep = true;
	Ball.Item = Def;
	Ball.OwnerRacerId = Context.RacerId;
	Ball.Progress = Self.Progress + Def->LaunchAhead;
	Ball.TrackDistance = Context.Track->WrapDistance(Self.TrackDistance + Def->LaunchAhead);
	Ball.Lateral = 0.f;
	Ball.Speed = Def->Speed;
	Ball.TimeRemaining = Def->MaxTime;
	Ball.Hit = Def->Hit;
	// Cars behind the one that fired it are never passed.
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.Race->Racers[OtherId].Progress <= Self.Progress)
		{
			Ball.SweptMask |= 1u << OtherId;
		}
	}
	Context.Items->AddProjectile(MoveTemp(Ball));
}

// ---------------------------------------------------------------------------- Timeless Speed

void UTimelessSpeedItemEffect::Use(const FItemUseContext& Context) const
{
	const UTimelessSpeedItemDefinition* Def = GetItemAs<UTimelessSpeedItemDefinition>(Context);
	FAbilityRemoteEffect Slow;
	Slow.SlowTime = Def->Duration;
	Slow.SlowMaxSpeed = Def->MaxSpeedMultiplier;
	Slow.SlowAcceleration = Def->AccelerationMultiplier;
	Slow.SlowFadeOut = Def->FadeOut;
	Slow.ControlLossTime = Def->ControlLossTime;
	Slow.SpeedKeep = Def->SpeedKeep;
	if (Def->SwayAcceleration > 0.f)
	{
		Slow.SwayTime = Def->Duration;
		Slow.SwayAcceleration = Def->SwayAcceleration;
		Slow.SwayPeriod = Def->SwayPeriod;
		Slow.SwayWallMargin = Def->SwayWallMargin;
	}
	const double Own = Context.Self().Progress;
	for (int32 OtherId = 0; OtherId < Context.Race->Racers.Num(); ++OtherId)
	{
		if (Context.IsRival(OtherId) && (!Def->bSpareCarsBehind || Context.Race->Racers[OtherId].Progress > Own))
		{
			Context.QueueEffectOn(OtherId, Slow);
		}
	}
}
