#include "Item/ItemSystemComponent.h"

#include "CosmicHotshotsGame.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "AI/AIDifficultyData.h"
#include "Engine/GameInstance.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Game/GameFlowSubsystem.h"
#include "Race/RaceDebug.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/IConsoleManager.h"
#include "Item/ItemBox.h"
#include "Item/ItemDefinition.h"
#include "Item/ItemLootTable.h"
#include "Race/RaceGameState.h"
#include "Race/RaceTrackerComponent.h"
#include "Race/RaceTuningData.h"
#include "Race/TrackSplineTable.h"
#include "Vehicle/HoverMovementComponent.h"
#include "Vehicle/RaceVehicle.h"

namespace
{
	TAutoConsoleVariable<FString> CVarForceItem(
		TEXT("ch.Item.Force"), TEXT(""),
		TEXT("Dev: every box gives the item with this id (e.g. Empty). Empty text = normal loot table."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarNoPositionBias(
		TEXT("ch.Item.NoPositionBias"), 0,
		TEXT("Dev: 1 = the race place does not influence which item a box gives."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarComebackScale(
		TEXT("ch.Item.ComebackScale"), -1.f,
		TEXT("How often the boxes give comeback items (Dark Stratus, Timeless Speed) against the loot table. Negative = the race's AI difficulty decides. Read when a race starts."),
		ECVF_Default);

	TAutoConsoleVariable<int32> CVarItemSeed(
		TEXT("ch.Item.Seed"), 1234,
		TEXT("Seed of the item roulette. The same seed and the same race give the same items."), ECVF_Cheat);

	TAutoConsoleVariable<FString> CVarStartItem(
		TEXT("ch.Test.StartItem"), TEXT(""),
		TEXT("Test helper: every human's car starts with the item with this id, ready to use."), ECVF_Cheat);

	/**
	 * A car counts as having crossed a Wallmesh only when it moved less than this (cm) along the track in
	 * the step: a car put somewhere else (teleport, swap, put-back) did not drive through the wall.
	 */
	constexpr float WallCrossMaxStep = 500.f;

	TAutoConsoleVariable<float> CVarUseItemAt(
		TEXT("ch.Test.UseItemAt"), 0.f,
		TEXT("Test helper: at this race time (s) every human's car uses its item once. 0 = off."), ECVF_Cheat);

	/** Dev: rolls the loot table many times for one race place and prints what came out. */
	FAutoConsoleCommandWithWorldAndArgs PrintLootCommand(
		TEXT("ch.Item.PrintLoot"),
		TEXT("Dev: ch.Item.PrintLoot <place> [cars racing, default 8] [1 = the car has a shield] [metres behind the leader, default 0] rolls the loot table 1000 times for such a car and prints the result."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			constexpr int32 NumRolls = 1000;
			const ARaceGameState* RaceState = World ? World->GetGameState<ARaceGameState>() : nullptr;
			const UItemLootTable* Table = RaceState ? RaceState->GetItemSystem()->GetLootTable() : nullptr;
			if (!Table)
			{
				UE_LOG(LogCosmicRace, Warning, TEXT("ch.Item.PrintLoot: no loot table (Project Settings > Cosmic Hotshots > Items)."));
				return;
			}

			const int32 Rank = Args.Num() > 0 ? FMath::Max(FCString::Atoi(*Args[0]), 1) : 1;
			const int32 NumRacing = Args.Num() > 1 ? FMath::Max(FCString::Atoi(*Args[1]), 1) : UCosmicHotshotsSettings::MaxGridSize;
			const bool bShielded = Args.Num() > 2 && FCString::Atoi(*Args[2]) != 0;
			const float GapToLeader = Args.Num() > 3 ? FCString::Atof(*Args[3]) * 100.f : 0.f;
			FRandomStream Stream(CVarItemSeed.GetValueOnGameThread());
			TMap<FName, int32> Counts;
			for (int32 Roll = 0; Roll < NumRolls; ++Roll)
			{
				const UItemDefinition* Item = Table->Pick(Rank, NumRacing, bShielded, nullptr, GapToLeader, RaceState->GetItemSystem()->GetComebackWeightScale(), Stream, CVarNoPositionBias.GetValueOnGameThread() == 0);
				Counts.FindOrAdd(Item ? Item->ItemId : FName(TEXT("(nothing)")))++;
			}
			for (const TPair<FName, int32>& Count : Counts)
			{
				UE_LOG(LogCosmicRace, Log, TEXT("LOOT place=%d of %d shielded=%d item=%s %d of %d"), Rank, NumRacing, bShielded ? 1 : 0, *Count.Key.ToString(), Count.Value, NumRolls);
			}
		}));
}

UItemSystemComponent::UItemSystemComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Before physics: boxes placed this frame are in play from the frame's first physics step.
	PrimaryComponentTick.TickGroup = TG_PrePhysics;

	// The engine asserts that every component registered for the async physics tick is active.
	bAutoActivate = true;
}

void UItemSystemComponent::SetTracker(URaceTrackerComponent* InTracker)
{
	Tracker = InTracker;
}

void UItemSystemComponent::BeginPlay()
{
	Super::BeginPlay();

	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();
	LootTable = Settings->ItemLootTable.LoadSynchronous();

	const URaceTuningData* Tuning = Settings->RaceTuning.LoadSynchronous();
	if (!Tuning)
	{
		Tuning = GetDefault<URaceTuningData>();
	}
	// The race's AI difficulty says how often the comeback items come out of the boxes.
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UGameFlowSubsystem* Flow = GameInstance ? GameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	// (Kept per difficulty: a test sets the difficulty by console variable after this, so the first box decides.)
	ConfigDifficulty = Flow && Flow->HasRaceConfig() ? Flow->GetRaceConfig().AIDifficulty : INDEX_NONE;
	DefaultDifficulty = Settings->DefaultAIDifficulty;
	ComebackScales.Reset();
	for (int32 Index = 0; Index < Settings->AIDifficulties.Num(); ++Index)
	{
		ComebackScales.Add(Settings->GetAIDifficulty(Index)->ComebackItemWeightScale);
	}
	bComebackScaleResolved = false;

	RespawnTime = Tuning->ItemBoxRespawnTime;
	RollDuration = Tuning->ItemRollDuration;
	PickupRadius = Tuning->ItemPickupRadius;
	AIUseDelay = Tuning->AIItemUseDelay;
	AIUsePatience = Tuning->AIItemUsePatience;

	Random.Initialize(CVarItemSeed.GetValueOnGameThread());

	// The game mode may place boxes in its pre-physics tick; gather them in the same frame.
	if (AGameModeBase* GameMode = GetWorld()->GetAuthGameMode())
	{
		PrimaryComponentTick.AddPrerequisite(GameMode, GameMode->PrimaryActorTick);
	}

	// Enabled here, not in the constructor, so the physics step never sees a component that is not active yet.
	SetAsyncPhysicsTickEnabled(true);
}

void UItemSystemComponent::GatherBoxes()
{
	// Every box in the level, in a fixed order (by name), so box indices and the roulette are repeatable.
	BoxActors.Reset();
	for (TActorIterator<AItemBox> It(GetWorld()); It; ++It)
	{
		BoxActors.Add(*It);
	}
	BoxActors.Sort([](const AItemBox& A, const AItemBox& B) { return A.GetName() < B.GetName(); });

	FScopeLock ScopeLock(&Lock);
	NewBoxes.Reset(BoxActors.Num());
	for (const AItemBox* Box : BoxActors)
	{
		NewBoxes.AddDefaulted_GetRef().Location = Box->GetActorLocation();
	}
	bNewBoxes = true;
}

void UItemSystemComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bBoxesGathered)
	{
		bBoxesGathered = true;
		GatherBoxes();
	}

	TArray<FItemEvent> Events;
	TArray<FTrackObject> ObjectsAdded;
	TArray<int32> ObjectsRemoved;
	{
		FScopeLock ScopeLock(&Lock);
		Events = MoveTemp(PublishedEvents);
		PublishedEvents.Reset();
		ObjectsAdded = MoveTemp(PublishedObjectsAdded);
		PublishedObjectsAdded.Reset();
		ObjectsRemoved = MoveTemp(PublishedObjectsRemoved);
		PublishedObjectsRemoved.Reset();
		FrameProjectiles = PublishedProjectiles;
	}
	UpdateObjectActors(ObjectsAdded, ObjectsRemoved);
	UpdateProjectileActors();

	for (const FItemEvent& Event : Events)
	{
		if (BoxActors.IsValidIndex(Event.BoxIndex) && BoxActors[Event.BoxIndex])
		{
			BoxActors[Event.BoxIndex]->SetBoxActive(Event.Type == EItemEventType::BoxRespawn);
		}
		OnItemEvent.Broadcast(Event);
	}
}

void UItemSystemComponent::UpdateObjectActors(const TArray<FTrackObject>& Added, const TArray<int32>& Removed)
{
	const TSharedPtr<const FTrackSplineTable> Track = Tracker ? Tracker->GetTrack() : nullptr;
	for (const FTrackObject& Object : Added)
	{
		if (!Track || !Track->IsValid())
		{
			break;
		}
		const FTrackFrame Frame = Track->GetFrameAtDistance(Object.TrackDistance);
		// The actor's forward is the track's direction and its right the track's right: a wall's bars lie along Y.
		const FRotator Rotation = FRotationMatrix::MakeFromXY(Frame.Direction, Frame.Right).Rotator();
		ATrackObjectActor* Actor = GetWorld()->SpawnActor<ATrackObjectActor>(Frame.Location + Frame.Right * Object.Lateral, Rotation);
		if (Actor)
		{
			Actor->Init(Object, this);
			ObjectActors.Add(Object.Id, Actor);
		}
	}
	for (const int32 ObjectId : Removed)
	{
		TObjectPtr<ATrackObjectActor> Actor;
		if (ObjectActors.RemoveAndCopyValue(ObjectId, Actor) && Actor)
		{
			Actor->Destroy();
		}
	}
}

const TArray<FTrackObject>& UItemSystemComponent::GetObjectsForStep(float SimTime, double& OutObjectTime) const
{
	const bool bOlder = bHasBoxView && NewestBoxesSimTime == SimTime;
	OutObjectTime = bOlder ? OlderObjectTime : NewestObjectTime;
	return bOlder ? OlderObjects : NewestObjects;
}

void UItemSystemComponent::UpdateProjectileActors()
{
	const TSharedPtr<const FTrackSplineTable> Track = Tracker ? Tracker->GetTrack() : nullptr;
	if (!Track || !Track->IsValid())
	{
		return;
	}
	// Actors of projectiles that are gone.
	for (auto It = ProjectileActors.CreateIterator(); It; ++It)
	{
		const int32 Id = It.Key();
		if (!FrameProjectiles.ContainsByPredicate([Id](const FItemProjectileView& View) { return View.Id == Id; }))
		{
			if (It.Value())
			{
				It.Value()->Destroy();
			}
			It.RemoveCurrent();
		}
	}
	for (const FItemProjectileView& View : FrameProjectiles)
	{
		const FTrackFrame Frame = Track->GetFrameAtDistance(View.TrackDistance);
		const FVector Location = Frame.Location + Frame.Right * View.Lateral;
		const FRotator Rotation = FRotationMatrix::MakeFromXY(Frame.Direction, Frame.Right).Rotator();
		TObjectPtr<ATrackObjectActor>& Actor = ProjectileActors.FindOrAdd(View.Id);
		if (!Actor)
		{
			Actor = GetWorld()->SpawnActor<ATrackObjectActor>(Location, Rotation);
			if (Actor)
			{
				Actor->InitProjectile(View.bSweep);
			}
		}
		else
		{
			Actor->SetActorLocationAndRotation(Location, Rotation);
		}
	}
}

bool UItemSystemComponent::GetChase(const ARaceVehicle* Vehicle, float& OutGapShare) const
{
	const int32 RacerId = Tracker && !FrameProjectiles.IsEmpty() ? Tracker->FindRacerId(Vehicle) : INDEX_NONE;
	bool bChased = false;
	for (const FItemProjectileView& View : FrameProjectiles)
	{
		if (RacerId != INDEX_NONE && View.TargetRacerId == RacerId && (!bChased || View.GapShare < OutGapShare))
		{
			bChased = true;
			OutGapShare = View.GapShare;
		}
	}
	return bChased;
}

int32 UItemSystemComponent::AddProjectile(FItemProjectile Projectile)
{
	Projectile.Id = NextObjectId++;
	if (Projectile.bSweep)
	{
		UE_LOG(LogCosmicRace, Log, TEXT("PROJECTILE %s#%d t=%.3f fired by %s along the track"), *GetItemName(Projectile.Item), Projectile.Id, StepRaceTime,
			*GetNameSafe(StepVehicles.IsValidIndex(Projectile.OwnerRacerId) ? StepVehicles[Projectile.OwnerRacerId] : nullptr));
	}
	else
	UE_LOG(LogCosmicRace, Log, TEXT("PROJECTILE %s#%d t=%.3f fired by %s at %s gap=%.0f"), *GetItemName(Projectile.Item), Projectile.Id, StepRaceTime,
		*GetNameSafe(StepVehicles.IsValidIndex(Projectile.OwnerRacerId) ? StepVehicles[Projectile.OwnerRacerId] : nullptr),
		StepVehicles.IsValidIndex(Projectile.TargetRacerId) ? *GetNameSafe(StepVehicles[Projectile.TargetRacerId]) : TEXT("nothing (no car ahead)"), Projectile.StartGap);
	Projectiles.Add(MoveTemp(Projectile));
	return Projectiles.Last().Id;
}

void UItemSystemComponent::StepProjectiles(const FRaceStepView& Race, float DeltaTime, float SimTime)
{
	StepProjectileViews.Reset();
	const FTrackSplineTable* Track = Tracker->GetTrack().Get();
	if (!Track || !Track->IsValid())
	{
		Projectiles.Reset();
		return;
	}

	for (int32 Index = 0; Index < Projectiles.Num(); ++Index)
	{
		FItemProjectile& Shot = Projectiles[Index];
		if (Shot.bSweep)
		{
			// A sweep flies along the middle of the track at its own speed, whatever the corner and whatever is
			// left on the track. Every car it passes on the way is hit once (pushed away from it); it is gone
			// once no car is ahead of it any more: it has passed the leader.
			Shot.TimeRemaining -= DeltaTime;
			Shot.Progress += Shot.Speed * DeltaTime;
			Shot.TrackDistance = Track->WrapDistance(Shot.TrackDistance + Shot.Speed * DeltaTime);
			bool bCarAhead = false;
			for (int32 RacerId = 0; RacerId < Race.Racers.Num(); ++RacerId)
			{
				const FRaceStepRacer& Racer = Race.Racers[RacerId];
				if (RacerId == Shot.OwnerRacerId || !Racer.bInRace || Racer.bFinished || (Shot.SweptMask & (1u << RacerId)) != 0)
				{
					continue;
				}
				if (Racer.Progress > Shot.Progress)
				{
					bCarAhead = true;
					continue;
				}
				Shot.SweptMask |= 1u << RacerId;
				FItemUseContext Context;
				Context.Race = &Race;
				Context.RacerId = Shot.OwnerRacerId;
				Context.SimTime = SimTime;
				Context.Tracker = Tracker;
				Context.Track = Track;
				Context.QueueHitOn(RacerId, Shot.Hit, Racer.LateralOffset >= Shot.Lateral ? 1.f : -1.f);
				UE_LOG(LogCosmicRace, Log, TEXT("PROJECTILE %s#%d t=%.3f passed %s"), *GetItemName(Shot.Item), Shot.Id, Race.RaceTime,
					*GetNameSafe(StepVehicles.IsValidIndex(RacerId) ? StepVehicles[RacerId] : nullptr));
			}
			const TCHAR* SweepEnded = !bCarAhead ? TEXT("passed the leader") : Shot.TimeRemaining <= 0.f ? TEXT("ran out of time") : nullptr;
			if (SweepEnded)
			{
				UE_LOG(LogCosmicRace, Log, TEXT("PROJECTILE %s#%d t=%.3f %s"), *GetItemName(Shot.Item), Shot.Id, Race.RaceTime, SweepEnded);
				Projectiles.RemoveAt(Index--);
				continue;
			}
			FItemProjectileView& SweepView = StepProjectileViews.AddDefaulted_GetRef();
			SweepView.Id = Shot.Id;
			SweepView.TrackDistance = Shot.TrackDistance;
			SweepView.Lateral = Shot.Lateral;
			SweepView.bSweep = true;
			continue;
		}

		const TCHAR* Ended = nullptr;
		int32 HitRacerId = INDEX_NONE;
		float HitSide = 1.f;

		const bool bHasTarget = Shot.TargetRacerId != INDEX_NONE;
		const bool bTargetRacing = Race.Racers.IsValidIndex(Shot.TargetRacerId) && Race.Racers[Shot.TargetRacerId].bInRace && !Race.Racers[Shot.TargetRacerId].bFinished;
		Shot.TimeRemaining -= DeltaTime;
		if (bHasTarget && !bTargetRacing)
		{
			Ended = TEXT("its target left the race");
		}
		else if (Shot.TimeRemaining <= 0.f)
		{
			Ended = TEXT("ran out of time");
		}

		const float OldDistance = Shot.TrackDistance;
		if (!Ended)
		{
			// Along the track at its own speed, but never past its target: level with it, it stays level until it
			// has steered across to it. Sideways towards the target, as fast as it can steer. A corner tighter
			// than it can turn pushes it towards the outside of that corner, faster and faster.
			// Without a target it only flies on, swaying a little.
			const float GapBefore = bHasTarget ? Track->WrappedDelta(Shot.TrackDistance, Race.Racers[Shot.TargetRacerId].TrackDistance) : Shot.Speed * DeltaTime;
			Shot.TrackDistance = Track->WrapDistance(Shot.TrackDistance + FMath::Clamp(GapBefore, 0.f, Shot.Speed * DeltaTime));
			const float Curvature = Track->GetCurvatureAtDistance(Shot.TrackDistance);
			const float Excess = FMath::Max(FMath::Abs(Curvature) - Shot.TurnCurvature, 0.f);
			if (Excess > 0.f)
			{
				// Positive curvature = right-hand corner: the outside is to the left.
				Shot.OutwardSpeed -= FMath::Sign(Curvature) * FMath::Square(Shot.Speed) * Excess * DeltaTime;
			}
			else
			{
				Shot.OutwardSpeed = FMath::FInterpConstantTo(Shot.OutwardSpeed, 0.f, DeltaTime, FMath::Square(Shot.Speed) * Shot.TurnCurvature);
			}
			float Steer = 0.f;
			if (bHasTarget)
			{
				const float ToTarget = Race.Racers[Shot.TargetRacerId].LateralOffset - Shot.Lateral;
				Steer = FMath::Clamp(ToTarget, -Shot.SteerSpeed * DeltaTime, Shot.SteerSpeed * DeltaTime);
			}
			else
			{
				const float SwayRate = UE_TWO_PI / FMath::Max(Shot.SwayPeriod, UE_KINDA_SMALL_NUMBER);
				Steer = Shot.SwayAmplitude * (FMath::Sin((Shot.Age + DeltaTime) * SwayRate) - FMath::Sin(Shot.Age * SwayRate));
			}
			Shot.Age += DeltaTime;
			Shot.Lateral += Steer + Shot.OutwardSpeed * DeltaTime;
			if (FMath::Abs(Shot.Lateral) > Track->GetEdgeHalfWidth(Shot.TrackDistance, Shot.Lateral))
			{
				Ended = TEXT("hit the wall");
			}
		}

		// What items left on the track is in its way: a Wallmesh stops it (unless it fits a hole), a mine goes off with it.
		for (int32 ObjectIndex = 0; !Ended && ObjectIndex < Objects.Num(); ++ObjectIndex)
		{
			const FTrackObject& Object = Objects[ObjectIndex];
			const float Past = Track->WrappedDelta(Object.TrackDistance, Shot.TrackDistance);
			if (Object.Type == ETrackObjectType::Mine)
			{
				if (FMath::Square(Past) + FMath::Square(Shot.Lateral - Object.Lateral) <= FMath::Square(Object.TriggerRadius))
				{
					Ended = TEXT("set off a mine");
					UE_LOG(LogCosmicRace, Log, TEXT("OBJECT %s#%d t=%.3f set off by a projectile"), *GetItemName(Object.Item), Object.Id, Race.RaceTime);
					StepObjectsRemoved.Add(Object.Id);
					Objects.RemoveAt(ObjectIndex);
				}
			}
			else if (Object.Type == ETrackObjectType::Wallmesh && Past >= 0.f && Track->WrappedDelta(Object.TrackDistance, OldDistance) < 0.f && Past <= Shot.Speed * DeltaTime * 2.f
				&& !Object.FitsThroughHole(Shot.Lateral, StepTime, Shot.HalfWidth))
			{
				Ended = TEXT("stopped by a Wallmesh");
			}
		}

		// The first car in its way is hit, the target or not; never the car that fired it.
		float NearestSquared = FMath::Square(Shot.HitRadius);
		for (int32 RacerId = 0; !Ended && RacerId < Race.Racers.Num(); ++RacerId)
		{
			const FRaceStepRacer& Racer = Race.Racers[RacerId];
			if (RacerId == Shot.OwnerRacerId || !Racer.bInRace || Racer.bFinished)
			{
				continue;
			}
			const float Side = Racer.LateralOffset - Shot.Lateral;
			const float DistanceSquared = FMath::Square(Track->WrappedDelta(Shot.TrackDistance, Racer.TrackDistance)) + FMath::Square(Side);
			if (DistanceSquared <= NearestSquared)
			{
				NearestSquared = DistanceSquared;
				HitRacerId = RacerId;
				HitSide = Side >= 0.f ? 1.f : -1.f;
			}
		}

		const float Gap = bTargetRacing ? Track->WrappedDelta(Shot.TrackDistance, Race.Racers[Shot.TargetRacerId].TrackDistance) : 0.f;
		if (HitRacerId != INDEX_NONE)
		{
			FItemUseContext Context;
			Context.Race = &Race;
			Context.RacerId = Shot.OwnerRacerId;
			Context.SimTime = SimTime;
			Context.Tracker = Tracker;
			Context.Track = Track;
			Context.QueueHitOn(HitRacerId, Shot.Hit, HitSide);
			UE_LOG(LogCosmicRace, Log, TEXT("PROJECTILE %s#%d t=%.3f hit %s"), *GetItemName(Shot.Item), Shot.Id, Race.RaceTime,
				*GetNameSafe(StepVehicles.IsValidIndex(HitRacerId) ? StepVehicles[HitRacerId] : nullptr));
		}
		if (Ended)
		{
			UE_LOG(LogCosmicRace, Log, TEXT("PROJECTILE %s#%d t=%.3f %s"), *GetItemName(Shot.Item), Shot.Id, Race.RaceTime, Ended);
		}
		if (Ended || HitRacerId != INDEX_NONE)
		{
			Projectiles.RemoveAt(Index--);
			continue;
		}

		FItemProjectileView& View = StepProjectileViews.AddDefaulted_GetRef();
		View.Id = Shot.Id;
		View.TrackDistance = Shot.TrackDistance;
		View.Lateral = Shot.Lateral;
		View.TargetRacerId = Shot.TargetRacerId;
		View.GapShare = bHasTarget ? FMath::Clamp(Gap / FMath::Max(Shot.StartGap, 1.f), 0.f, 1.f) : 1.f;
	}
}

double UItemSystemComponent::GetObjectTime() const
{
	FScopeLock ScopeLock(&Lock);
	return PublishedObjectTime;
}

int32 UItemSystemComponent::AddTrackObject(FTrackObject Object)
{
	Object.Id = NextObjectId++;

	// A trail is many pieces and no item: no event and no log line per piece.
	if (Object.Type != ETrackObjectType::Trail)
	{
		FItemEvent& Event = StepEvents.AddDefaulted_GetRef();
		Event.Type = EItemEventType::ObjectPlaced;
		Event.RacerId = Object.OwnerRacerId;
		Event.Vehicle = StepVehicles.IsValidIndex(Object.OwnerRacerId) ? StepVehicles[Object.OwnerRacerId] : nullptr;
		Event.Item = Object.Item;
		Event.ObjectId = Object.Id;
		UE_LOG(LogCosmicRace, Log, TEXT("OBJECT %s#%d t=%.3f placed by %s at=%.0f side=%.0f"), *GetItemName(Object.Item), Object.Id, StepRaceTime,
			*GetNameSafe(Event.Vehicle), Object.TrackDistance, Object.Lateral);
	}

	StepObjectsAdded.Add(Object);
	Objects.Add(MoveTemp(Object));
	return Objects.Last().Id;
}

void UItemSystemComponent::QueueTrackObject(FTrackObject Object, float SimTime)
{
	Object.QueuedAtSimTime = SimTime;
	QueuedObjects.Add(MoveTemp(Object));
}

int32 UItemSystemComponent::NewTrailId()
{
	TrailHits.Add(0);
	TrailSpentAt.Add(-1.f);
	return TrailHits.Num();
}

bool UItemSystemComponent::IsTrailSpent(int32 TrailId, float SimTime) const
{
	return TrailSpentAt.IsValidIndex(TrailId - 1) && TrailSpentAt[TrailId - 1] >= 0.f && TrailSpentAt[TrailId - 1] < SimTime;
}

void UItemSystemComponent::SetOffTrackObject(const FTrackObject& Object, const FRaceStepView& Race, int32 RacerId, float Side, float SimTime)
{
	// The hit goes through the car's own next step like any weapon's, so a shield absorbs it; the object is gone either way.
	FItemUseContext Context;
	Context.Race = &Race;
	Context.RacerId = Object.OwnerRacerId;
	Context.SimTime = SimTime;
	Context.Tracker = Tracker;
	Context.Track = Tracker->GetTrack().Get();
	Context.QueueHitOn(RacerId, Object.Hit, Side);

	ARaceVehicle* Vehicle = StepVehicles.IsValidIndex(RacerId) ? StepVehicles[RacerId] : nullptr;
	StepObjectsRemoved.Add(Object.Id);
	if (Object.Type == ETrackObjectType::Trail)
	{
		// Not an item: no item event.
		UE_LOG(LogCosmicRace, Log, TEXT("OBJECT Trail#%d t=%.3f of %s hit %s"), Object.Id, Race.RaceTime,
			*GetNameSafe(StepVehicles.IsValidIndex(Object.OwnerRacerId) ? StepVehicles[Object.OwnerRacerId] : nullptr), *GetNameSafe(Vehicle));
		return;
	}
	FItemEvent& Event = StepEvents.AddDefaulted_GetRef();
	Event.Type = EItemEventType::ObjectHit;
	Event.RacerId = RacerId;
	Event.Vehicle = Vehicle;
	Event.Item = Object.Item;
	Event.ObjectId = Object.Id;
	UE_LOG(LogCosmicRace, Log, TEXT("OBJECT %s#%d t=%.3f hit %s"), *GetItemName(Object.Item), Object.Id, Race.RaceTime, *GetNameSafe(Event.Vehicle));
}

void UItemSystemComponent::StepTrackObjects(const FRaceStepView& Race, float DeltaTime, float SimTime)
{
	const FTrackSplineTable* Track = Tracker->GetTrack().Get();
	if (!Track || !Track->IsValid())
	{
		return;
	}

	// What other components asked for in an earlier step (the same step waits for the next one, so the
	// order in which the components step does not matter).
	for (int32 Index = 0; Index < QueuedObjects.Num();)
	{
		if (QueuedObjects[Index].QueuedAtSimTime >= SimTime)
		{
			++Index;
			continue;
		}
		AddTrackObject(MoveTemp(QueuedObjects[Index]));
		QueuedObjects.RemoveAt(Index);
	}

	TrailSpareRemaining.SetNumZeroed(Race.Racers.Num());
	for (float& Spare : TrailSpareRemaining)
	{
		Spare = FMath::Max(Spare - DeltaTime, 0.f);
	}

	for (int32 ObjectIndex = 0; ObjectIndex < Objects.Num(); ++ObjectIndex)
	{
		FTrackObject& Object = Objects[ObjectIndex];
		Object.LastAhead.SetNum(Race.Racers.Num());
		bool bSetOff = false;

		// A trail piece is gone by itself after its time, or when its trail caught as many cars as it may.
		if (Object.Type == ETrackObjectType::Trail && Object.TimeRemaining > 0.f)
		{
			Object.TimeRemaining -= DeltaTime;
			const bool bTrailSpent = Object.TrailMaxHits > 0 && TrailHits.IsValidIndex(Object.TrailId - 1) && TrailHits[Object.TrailId - 1] >= Object.TrailMaxHits;
			if (Object.TimeRemaining <= 0.f || bTrailSpent)
			{
				StepObjectsRemoved.Add(Object.Id);
				Objects.RemoveAt(ObjectIndex--);
				continue;
			}
		}

		// In driver order, so the first car is the same at every frame rate.
		for (int32 RacerId = 0; RacerId < Race.Racers.Num() && !bSetOff; ++RacerId)
		{
			const FRaceStepRacer& Racer = Race.Racers[RacerId];
			if (!Racer.bInRace || Racer.bFinished)
			{
				Object.LastAhead[RacerId].Reset();
				continue;
			}
			// How far the car is past the object along the track, and to its right.
			const float Ahead = Track->WrappedDelta(Object.TrackDistance, Racer.TrackDistance);
			const float Side = Racer.LateralOffset - Object.Lateral;

			if (Object.Type == ETrackObjectType::Mine || Object.Type == ETrackObjectType::Trail)
			{
				const bool bTrail = Object.Type == ETrackObjectType::Trail;
				const bool bSpared = (Object.bSpareOwner && RacerId == Object.OwnerRacerId) || (bTrail && TrailSpareRemaining[RacerId] > 0.f);
				if (!bSpared && FMath::Square(Ahead) + FMath::Square(Side) <= FMath::Square(Object.TriggerRadius))
				{
					// The car is thrown away from the mine.
					SetOffTrackObject(Object, Race, RacerId, Side >= 0.f ? 1.f : -1.f, SimTime);
					bSetOff = true;
					if (bTrail)
					{
						TrailSpareRemaining[RacerId] = Object.RehitDelay;
						if (TrailHits.IsValidIndex(Object.TrailId - 1) && ++TrailHits[Object.TrailId - 1] == Object.TrailMaxHits)
						{
							TrailSpentAt[Object.TrailId - 1] = SimTime;
							UE_LOG(LogCosmicRace, Log, TEXT("OBJECT trail of %s t=%.3f caught %d cars: gone"),
								*GetNameSafe(StepVehicles.IsValidIndex(Object.OwnerRacerId) ? StepVehicles[Object.OwnerRacerId] : nullptr), Race.RaceTime, Object.TrailMaxHits);
						}
					}
				}
				continue;
			}

			// Wallmesh: the car went from one side of the wall to the other in this step, forwards or backwards.
			const TOptional<float> Last = Object.LastAhead[RacerId];
			Object.LastAhead[RacerId] = Ahead;
			if (!Last.IsSet() || (Last.GetValue() < 0.f) == (Ahead < 0.f) || FMath::Abs(Ahead - Last.GetValue()) > WallCrossMaxStep)
			{
				continue;
			}
			if (Object.FitsThroughHole(Racer.LateralOffset, StepTime, Object.CarHalfWidth))
			{
				UE_LOG(LogCosmicRace, Log, TEXT("OBJECT %s#%d t=%.3f passed by %s through a hole"), *GetItemName(Object.Item), Object.Id, Race.RaceTime,
					*GetNameSafe(StepVehicles.IsValidIndex(RacerId) ? StepVehicles[RacerId] : nullptr));
			}
			else
			{
				// The car is pushed towards the middle of the track.
				SetOffTrackObject(Object, Race, RacerId, Racer.LateralOffset >= 0.f ? -1.f : 1.f, SimTime);
				bSetOff = true;
			}
		}

		if (bSetOff)
		{
			Objects.RemoveAt(ObjectIndex--);
		}
	}
}

const TArray<bool>& UItemSystemComponent::GetBoxesActiveForStep(float SimTime) const
{
	return (bHasBoxView && NewestBoxesSimTime == SimTime) ? OlderBoxesActive : NewestBoxesActive;
}

FItemSlot UItemSystemComponent::GetSlot(const ARaceVehicle* Vehicle) const
{
	const int32 RacerId = Tracker ? Tracker->FindRacerId(Vehicle) : INDEX_NONE;
	FScopeLock ScopeLock(&Lock);
	return PublishedSlots.IsValidIndex(RacerId) ? PublishedSlots[RacerId] : FItemSlot();
}

void UItemSystemComponent::GiveItem(ARaceVehicle* Vehicle, const UItemDefinition* Item)
{
	FScopeLock ScopeLock(&Lock);
	FPendingGive& Give = PendingGives.AddDefaulted_GetRef();
	Give.Vehicle = Vehicle;
	Give.Item = Item;
}

FString UItemSystemComponent::GetItemName(const UItemDefinition* Item) const
{
	return Item ? Item->ItemId.ToString() : FString(TEXT("None"));
}

void UItemSystemComponent::SetAIPatienceScale(int32 RacerId, float Scale)
{
	if (RacerId < 0 || RacerId >= UCosmicHotshotsSettings::MaxGridSize)
	{
		return;
	}
	if (AIPatienceScales.Num() != UCosmicHotshotsSettings::MaxGridSize)
	{
		AIPatienceScales.Init(1.f, UCosmicHotshotsSettings::MaxGridSize);
	}
	AIPatienceScales[RacerId] = Scale;
}

float UItemSystemComponent::GetComebackWeightScale()
{
	if (!bComebackScaleResolved)
	{
		bComebackScaleResolved = true;
		const int32 Wanted = ConfigDifficulty != INDEX_NONE ? ConfigDifficulty : CosmicHotshots::RaceCVars::AIDifficulty.GetValueOnAnyThread();
		const int32 Index = FMath::Clamp(Wanted >= 0 ? Wanted : DefaultDifficulty, 0, FMath::Max(ComebackScales.Num() - 1, 0));
		const float Override = CVarComebackScale.GetValueOnAnyThread();
		ComebackWeightScale = Override >= 0.f ? Override : (ComebackScales.IsValidIndex(Index) ? ComebackScales[Index] : 1.f);
		UE_LOG(LogCosmicRace, Log, TEXT("ITEM_SETUP comebackItemScale=%.2f"), ComebackWeightScale);
	}
	return ComebackWeightScale;
}

const UItemDefinition* UItemSystemComponent::RollItem(int32 Rank, int32 NumRacing, bool bShielded, const UItemDefinition* HeldItem, float GapToLeader)
{
	if (!LootTable)
	{
		return nullptr;
	}
#if !UE_BUILD_SHIPPING
	const FString Forced = CVarForceItem.GetValueOnAnyThread();
	if (!Forced.IsEmpty())
	{
		if (const UItemDefinition* ForcedItem = LootTable->FindItem(FName(*Forced)))
		{
			return ForcedItem;
		}
	}
	const bool bUseBias = CVarNoPositionBias.GetValueOnAnyThread() == 0;
#else
	const bool bUseBias = true;
#endif
	return LootTable->Pick(Rank, NumRacing, bShielded, HeldItem, GapToLeader, GetComebackWeightScale(), Random, bUseBias);
}

void UItemSystemComponent::AddEvent(EItemEventType Type, int32 RacerId, ARaceVehicle* Vehicle, const UItemDefinition* Item, int32 BoxIndex)
{
	FItemEvent& Event = StepEvents.AddDefaulted_GetRef();
	Event.Type = Type;
	Event.RacerId = RacerId;
	Event.Vehicle = Vehicle;
	Event.Item = Item;
	Event.BoxIndex = BoxIndex;

#if !UE_BUILD_SHIPPING
	const TCHAR* TypeText = TEXT("PICKUP");
	switch (Type)
	{
	case EItemEventType::Replace: TypeText = TEXT("REPLACE"); break;
	case EItemEventType::RollDone: TypeText = TEXT("ROLL_DONE"); break;
	case EItemEventType::Use: TypeText = TEXT("USE"); break;
	case EItemEventType::UseBlocked: TypeText = TEXT("USE_BLOCKED"); break;
	case EItemEventType::BoxRespawn: TypeText = TEXT("RESPAWN"); break;
	default: break;
	}
	UE_LOG(LogCosmicRace, Log, TEXT("ITEM %s t=%.3f car=%s item=%s box=%d"), TypeText, StepTime, *GetNameSafe(Vehicle), *GetItemName(Item), BoxIndex);
#endif
}

bool UItemSystemComponent::MakeUseContext(const FRaceStepView& Race, int32 RacerId, ARaceVehicle* Vehicle, const UItemDefinition* Item,
	float SimTime, FItemUseContext& OutContext)
{
	OutContext.Race = &Race;
	OutContext.RacerId = RacerId;
	OutContext.SimTime = SimTime;
	OutContext.Tracker = Tracker;
	OutContext.Track = Tracker->GetTrack().Get();
	OutContext.User = Vehicle;
	OutContext.Item = Item;
	OutContext.Items = this;

	// An effect needs a race the car is part of (its place, its rivals, the track).
	return Race.Racers.IsValidIndex(RacerId) && Race.Racers[RacerId].bInRace && Race.Racers[RacerId].bStarted
		&& !Race.Racers[RacerId].bFinished && OutContext.Track && OutContext.Track->IsValid();
}

void UItemSystemComponent::UseItem(int32 RacerId, ARaceVehicle* Vehicle, const FItemUseContext& Context)
{
	FItemSlot& Slot = Slots[RacerId];
	const UItemDefinition* Item = Slot.Item;
	Slot.State = EItemSlotState::Empty;
	Slot.Item = nullptr;
	Slot.ReadyTime = 0.f;
	Slot.WorthTime = 0.f;
	Slot.bUsable = false;

	if (Item && Item->EffectClass)
	{
		Item->EffectClass.GetDefaultObject()->Use(Context);
	}
#if !UE_BUILD_SHIPPING
	else
	{
		// Placeholder item: nothing happens. The log line shows the loop is complete.
		UE_LOG(LogCosmicRace, Log, TEXT("Used %s item (no effect yet): %s"), *GetItemName(Item), *GetNameSafe(Vehicle));
	}
#endif
	AddEvent(EItemEventType::Use, RacerId, Vehicle, Item, INDEX_NONE);
}

void UItemSystemComponent::AsyncPhysicsTickComponent(float DeltaTime, float SimTime)
{
	Super::AsyncPhysicsTickComponent(DeltaTime, SimTime);

	if (!Tracker)
	{
		return;
	}

	StepTime = StepCount * static_cast<double>(DeltaTime);
	++StepCount;
	StepEvents.Reset();
	StepObjectsAdded.Reset();
	StepObjectsRemoved.Reset();

	// Boxes found on the game thread, and items handed out by dev commands.
	TArray<FPendingGive> Gives;
	{
		FScopeLock ScopeLock(&Lock);
		if (bNewBoxes)
		{
			Boxes = NewBoxes;
			bNewBoxes = false;
		}
		Gives = MoveTemp(PendingGives);
		PendingGives.Reset();
	}

	Tracker->GetRegisteredVehicles(StepVehicles);
	if (Slots.Num() < StepVehicles.Num())
	{
		Slots.SetNum(StepVehicles.Num());
	}

	for (const FPendingGive& Give : Gives)
	{
		const int32 RacerId = StepVehicles.IndexOfByKey(Give.Vehicle.Get());
		if (RacerId != INDEX_NONE)
		{
			Slots[RacerId].State = EItemSlotState::Ready;
			Slots[RacerId].Item = Give.Item;
			Slots[RacerId].RollTimeRemaining = 0.f;
			Slots[RacerId].ReadyTime = 0.f;
			Slots[RacerId].WorthTime = 0.f;
		}
	}

#if !UE_BUILD_SHIPPING
	// Test helpers: an item in the humans' slots from the first step, and one use at a fixed race time.
	const FString StartItemId = CVarStartItem.GetValueOnAnyThread();
	if (!bTestStartItemGiven && !StartItemId.IsEmpty() && LootTable && StepVehicles.Num() > 0)
	{
		bTestStartItemGiven = true;
		const UItemDefinition* StartItem = LootTable->FindItem(FName(*StartItemId));
		for (int32 RacerId = 0; StartItem && RacerId < StepVehicles.Num(); ++RacerId)
		{
			if (StepVehicles[RacerId] && StepVehicles[RacerId]->IsPlayerControlled())
			{
				Slots[RacerId].State = EItemSlotState::Ready;
				Slots[RacerId].Item = StartItem;
			}
		}
	}
	const float TestUseAt = CVarUseItemAt.GetValueOnAnyThread();
	const bool bTestUseNow = TestUseAt > 0.f && !bTestUseDone && Tracker->GetViewForStep(SimTime).RaceTime >= TestUseAt;
	bTestUseDone |= bTestUseNow;
#else
	const bool bTestUseNow = false;
#endif

	// Boxes come back.
	for (int32 BoxIndex = 0; BoxIndex < Boxes.Num(); ++BoxIndex)
	{
		FBoxState& Box = Boxes[BoxIndex];
		if (Box.RespawnRemaining > 0.f)
		{
			Box.RespawnRemaining -= DeltaTime;
			if (Box.RespawnRemaining <= 0.f)
			{
				Box.RespawnRemaining = 0.f;
				AddEvent(EItemEventType::BoxRespawn, INDEX_NONE, nullptr, nullptr, BoxIndex);
			}
		}
	}

	// Race places of the previous step: the same whichever component stepped first.
	const FRaceStepView& Race = Tracker->GetViewForStep(SimTime);
	StepRaceTime = Race.RaceTime;
	const float PickupRadiusSquared = FMath::Square(PickupRadius);

	for (int32 RacerId = 0; RacerId < StepVehicles.Num(); ++RacerId)
	{
		ARaceVehicle* Vehicle = StepVehicles[RacerId];
		if (!Vehicle)
		{
			continue;
		}
		FItemSlot& Slot = Slots[RacerId];

		// The roulette.
		const bool bWasReady = Slot.State == EItemSlotState::Ready;
		if (Slot.State == EItemSlotState::Rolling)
		{
			Slot.RollTimeRemaining -= DeltaTime;
			if (Slot.RollTimeRemaining <= 0.f)
			{
				Slot.RollTimeRemaining = 0.f;
				Slot.State = EItemSlotState::Ready;
				Slot.ReadyTime = 0.f;
				Slot.WorthTime = 0.f;
				AddEvent(EItemEventType::RollDone, RacerId, Vehicle, Slot.Item, INDEX_NONE);
			}
		}
		else if (bWasReady)
		{
			Slot.ReadyTime += DeltaTime;
		}

		// What the ready item's effect says about this moment. An item without an effect (the placeholder) can always be used.
		const UItemEffect* Effect = Slot.State == EItemSlotState::Ready && Slot.Item && Slot.Item->EffectClass
			? Slot.Item->EffectClass.GetDefaultObject() : nullptr;
		FItemUseContext Context;
		const bool bHasContext = MakeUseContext(Race, RacerId, Vehicle, Slot.Item, SimTime, Context);
		const bool bCanUse = Slot.State == EItemSlotState::Ready && (!Effect || (bHasContext && Effect->CanUse(Context)));
		Slot.bUsable = bCanUse;

		// Using the item. A press made in this same physics step waits for the next one, so the
		// result does not depend on whether the car or the item system stepped first.
		const UHoverMovementComponent* Movement = Vehicle->GetHoverMovement();
		const bool bHuman = Race.Racers.IsValidIndex(RacerId) ? Race.Racers[RacerId].bHuman : Vehicle->IsPlayerControlled();
		bool bUse = false;
		if (Movement->GetUseItemPressCount() != Slot.HandledUsePresses && Movement->GetUseItemPressSimTime() < SimTime)
		{
			Slot.HandledUsePresses = Movement->GetUseItemPressCount();
			bUse = true;
		}
		bUse |= bTestUseNow && bHuman;
		// Computer drivers and test cars do not press buttons for items: they take a good moment after a short
		// reaction time, and use the item anyway once their patience has run out.
		if (!bHuman && bWasReady)
		{
			const bool bWorth = bCanUse && (!Effect || Effect->IsWorthUsing(Context));
			Slot.WorthTime = bWorth ? Slot.WorthTime + DeltaTime : 0.f;
			if ((bWorth && Slot.WorthTime >= AIUseDelay) || (bCanUse && Slot.ReadyTime >= AIUseDelay + AIUsePatience * (AIPatienceScales.IsValidIndex(RacerId) ? AIPatienceScales[RacerId] : 1.f)))
			{
				bUse = true;
			}
		}
		if (bUse && Slot.State == EItemSlotState::Ready)
		{
			if (bCanUse)
			{
				UseItem(RacerId, Vehicle, Context);
			}
			else
			{
				AddEvent(EItemEventType::UseBlocked, RacerId, Vehicle, Slot.Item, INDEX_NONE);
			}
		}

		// Collecting a box: the car's body centre comes within the pickup radius.
		const TOptional<FVector> Location = URaceTrackerComponent::ReadBodyLocation(Vehicle);
		if (!Location.IsSet())
		{
			continue;
		}
		for (int32 BoxIndex = 0; BoxIndex < Boxes.Num(); ++BoxIndex)
		{
			FBoxState& Box = Boxes[BoxIndex];
			if (Box.RespawnRemaining > 0.f || FVector::DistSquared(Box.Location, Location.GetValue()) > PickupRadiusSquared)
			{
				continue;
			}

			// The box breaks for every car, but a car that still holds an item keeps it and gets nothing new
			// (developer decision; a box used to replace the held item).
			Box.RespawnRemaining = RespawnTime;
			if (Slot.State != EItemSlotState::Empty)
			{
				continue;
			}
			const int32 Rank = Race.Racers.IsValidIndex(RacerId) && Race.Racers[RacerId].Rank > 0 ? Race.Racers[RacerId].Rank : StepVehicles.Num();

			const int32 NumRacing = Race.NumInRace > 0 ? Race.NumInRace : StepVehicles.Num();
			// How far behind the leader the car is, along the race (some items are only for a car far behind).
			double LeaderProgress = 0.0;
			for (const FRaceStepRacer& Racer : Race.Racers)
			{
				if (Racer.bInRace)
				{
					LeaderProgress = FMath::Max(LeaderProgress, Racer.Progress);
				}
			}
			const float GapToLeader = Race.Racers.IsValidIndex(RacerId) && Race.Racers[RacerId].bInRace
				? static_cast<float>(FMath::Max(LeaderProgress - Race.Racers[RacerId].Progress, 0.0)) : 0.f;
			Slot.Item = RollItem(Rank, NumRacing, Movement->IsShieldedForStep(SimTime), nullptr, GapToLeader);
			Slot.State = EItemSlotState::Rolling;
			Slot.RollTimeRemaining = RollDuration;
			Slot.ReadyTime = 0.f;
			Slot.WorthTime = 0.f;
			Slot.bUsable = false;
			AddEvent(EItemEventType::Pickup, RacerId, Vehicle, Slot.Item, BoxIndex);
		}
	}

	StepTrackObjects(Race, DeltaTime, SimTime);
	StepProjectiles(Race, DeltaTime, SimTime);

	// Keep the two newest box states for other components' physics steps.
	Swap(NewestBoxesActive, OlderBoxesActive);
	NewestBoxesActive.SetNum(Boxes.Num());
	for (int32 BoxIndex = 0; BoxIndex < Boxes.Num(); ++BoxIndex)
	{
		NewestBoxesActive[BoxIndex] = Boxes[BoxIndex].RespawnRemaining <= 0.f;
	}
	NewestBoxesSimTime = SimTime;
	Swap(NewestObjects, OlderObjects);
	NewestObjects = Objects;
	OlderObjectTime = NewestObjectTime;
	NewestObjectTime = StepTime;
	bHasBoxView = true;

	FScopeLock ScopeLock(&Lock);
	PublishedSlots = Slots;
	PublishedEvents.Append(StepEvents);
	PublishedObjectsAdded.Append(StepObjectsAdded);
	PublishedObjectsRemoved.Append(StepObjectsRemoved);
	PublishedObjectTime = StepTime;
	PublishedProjectiles = StepProjectileViews;
}
