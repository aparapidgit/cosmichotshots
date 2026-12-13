#include "Race/RaceTrackerComponent.h"

#include "Chaos/ParticleHandle.h"
#include "Components/PrimitiveComponent.h"
#include "CosmicHotshotsGame.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Game/GameFlowSubsystem.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameModeBase.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "Race/RaceDebug.h"
#include "Race/RaceTuningData.h"
#include "Race/TrackSplineActor.h"
#include "Race/TrackSplineTable.h"
#include "Vehicle/RaceVehicle.h"
#include "Vehicle/VehicleContactSubsystem.h"
#include "Vehicle/VehicleDebug.h"

namespace
{
	const FName CheckpointTag(TEXT("Checkpoint"));
	const TCHAR* CheckpointIndexPrefix = TEXT("CP_");

	/** Used when the level has no checkpoint markers: the lap is split evenly. */
	constexpr int32 FallbackCheckpointCount = 4;

	// Debug drawing only.
	constexpr float DebugLineStep = 500.f;
	constexpr float DebugLineThickness = 8.f;
	constexpr float DebugMarkerSize = 150.f;
	constexpr float DebugCheckpointHeight = 800.f;

}

bool URaceTrackerComponent::ReadBodyPose(const ARaceVehicle* Vehicle, FVector& OutLocation, FVector& OutForward)
{
	const UPrimitiveComponent* Root = Vehicle ? Cast<UPrimitiveComponent>(Vehicle->GetRootComponent()) : nullptr;
	const FBodyInstance* BodyInstance = Root ? Root->GetBodyInstance() : nullptr;
	if (!BodyInstance || !BodyInstance->IsValidBodyInstance())
	{
		return false;
	}
	FPhysicsActorHandle Proxy = BodyInstance->GetPhysicsActor();
	const Chaos::FRigidBodyHandle_Internal* Body = Proxy ? Proxy->GetPhysicsThreadAPI() : nullptr;
	if (!Body)
	{
		return false;
	}
	OutLocation = FVector(Body->X());
	OutForward = FQuat(Body->R()).GetForwardVector();
	return true;
}

TOptional<FVector> URaceTrackerComponent::ReadBodyLocation(const ARaceVehicle* Vehicle)
{
	const UPrimitiveComponent* Root = Vehicle ? Cast<UPrimitiveComponent>(Vehicle->GetRootComponent()) : nullptr;
	const FBodyInstance* BodyInstance = Root ? Root->GetBodyInstance() : nullptr;
	if (!BodyInstance || !BodyInstance->IsValidBodyInstance())
	{
		return {};
	}
	FPhysicsActorHandle Proxy = BodyInstance->GetPhysicsActor();
	const Chaos::FRigidBodyHandle_Internal* Body = Proxy ? Proxy->GetPhysicsThreadAPI() : nullptr;
	if (!Body)
	{
		return {};
	}
	return FVector(Body->X());
}

void URaceTrackerComponent::GetRegisteredVehicles(TArray<ARaceVehicle*>& OutVehicles) const
{
	FScopeLock ScopeLock(&Lock);
	OutVehicles.Reset(Vehicles.Num());
	for (const TWeakObjectPtr<ARaceVehicle>& Vehicle : Vehicles)
	{
		OutVehicles.Add(Vehicle.Get());
	}
}

URaceTrackerComponent::URaceTrackerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Before physics: cars spawned this frame join the race at the frame's first physics step.
	PrimaryComponentTick.TickGroup = TG_PrePhysics;

	// The engine asserts that every component registered for the async physics tick is active.
	bAutoActivate = true;
}

void URaceTrackerComponent::BeginPlay()
{
	Super::BeginPlay();

	Track = ATrackSplineActor::FindTable(GetWorld());
	if (!Track.IsValid() || !Track->IsValid())
	{
		Track.Reset();
		UE_LOG(LogCosmicRace, Warning, TEXT("No track spline (ATrackSplineActor) in this level: race state is not tracked."));
		return;
	}

	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();
	const URaceTuningData* Tuning = Settings->RaceTuning.LoadSynchronous();
	if (!Tuning)
	{
		Tuning = GetDefault<URaceTuningData>();
	}

	Params.NumLaps = Tuning->NumLaps;
	Params.ProjectionWindow = Tuning->ProjectionWindow;
	Params.ReacquireDistance = Tuning->ReacquireDistance;
	Params.OvertakeConfirmTime = Tuning->OvertakeConfirmTime;
	Params.OvertakeMargin = Tuning->OvertakeMargin;
	Params.OvertakePairCooldown = Tuning->OvertakePairCooldown;
	Params.CloseOvertakeLateral = Tuning->CloseOvertakeLateral;
	Params.GapBucketSize = Tuning->GapBucketSize;
	Params.MinGapSpeed = Tuning->MinGapSpeed;
	Params.FinishTimeout = Tuning->FinishTimeout;
	Params.MalwareGiveTime = Tuning->MalwareGiveTime;
	Params.MalwareMaxRankShare = Tuning->MalwareMaxRankShare;
	Params.MalwarePassCooldown = Tuning->MalwarePassCooldown;
	CountdownSeconds = Tuning->CountdownSeconds;
	BuildCheckpoints();

	// The lap count here is only the tuning default; the race setup and ch.Race.Laps are known in the first
	// physics step, which logs the real one (RACE_START).
	UE_LOG(LogCosmicRace, Log, TEXT("RACE_SETUP lapLength=%.0f defaultLaps=%d checkpoints=%d"),
		Track->GetLapLength(), Params.NumLaps, Params.CheckpointDistances.Num());
	if (Track->HasBranches())
	{
		UE_LOG(LogCosmicRace, Log, TEXT("RACE_SETUP the track has %d branch(es): every car has a line besides its distance"), Track->GetNumBranches());
	}
	if (Track->HasCrossing())
	{
		UE_LOG(LogCosmicRace, Log, TEXT("RACE_SETUP the track crosses over itself: a car's place is looked for by height too"));
	}

	// The game mode may spawn cars in its pre-physics tick (test dummy); register them in the same frame.
	if (AGameModeBase* GameMode = GetWorld()->GetAuthGameMode())
	{
		PrimaryComponentTick.AddPrerequisite(GameMode, GameMode->PrimaryActorTick);
	}

	// Enabled here, not in the constructor, so the physics step never sees a component that is not active yet.
	SetAsyncPhysicsTickEnabled(true);
}

void URaceTrackerComponent::BuildCheckpoints()
{
	const URaceTuningData* Tuning = GetDefault<UCosmicHotshotsSettings>()->RaceTuning.LoadSynchronous();
	const float Tolerance = Tuning ? Tuning->CheckpointTolerance : GetDefault<URaceTuningData>()->CheckpointTolerance;
	const float LapLength = Track->GetLapLength();

	// Checkpoint index from the "CP_<index>" tag -> distance along the line.
	TMap<int32, float> Markers;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const AActor* Actor = *It;
		if (!Actor->ActorHasTag(CheckpointTag))
		{
			continue;
		}

		int32 Index = INDEX_NONE;
		for (const FName& Tag : Actor->Tags)
		{
			const FString TagString = Tag.ToString();
			if (TagString.StartsWith(CheckpointIndexPrefix) && TagString.RightChop(FCString::Strlen(CheckpointIndexPrefix)).IsNumeric())
			{
				Index = FCString::Atoi(*TagString.RightChop(FCString::Strlen(CheckpointIndexPrefix)));
			}
		}
		if (Index == INDEX_NONE)
		{
			UE_LOG(LogCosmicRace, Warning, TEXT("Checkpoint %s has no CP_<index> tag; ignored."), *Actor->GetName());
			continue;
		}

		const FTrackProjection Projection = Track->Project(Actor->GetActorLocation());
		if (FMath::Abs(Projection.LateralOffset) > Tolerance)
		{
			UE_LOG(LogCosmicRace, Warning, TEXT("Checkpoint CP_%d (%s) is %.0f cm beside the track line (tolerance %.0f): map and track spline do not match?"),
				Index, *Actor->GetName(), Projection.LateralOffset, Tolerance);
		}
		Markers.Add(Index, Projection.Distance);
	}

	Params.CheckpointDistances.Reset();
	Params.CheckpointDistances.Add(0.f);

	Markers.KeySort(TLess<int32>());
	bool bValid = Markers.Num() > 0;
	float Previous = 0.f;
	for (const TPair<int32, float>& Marker : Markers)
	{
		float Distance = Marker.Value;
		if (Marker.Key == 0)
		{
			// The start/finish marker must sit on spline point 0 (distance 0 or, just before it, LapLength).
			const float FromStart = FMath::Min(Distance, LapLength - Distance);
			if (FromStart > Tolerance)
			{
				UE_LOG(LogCosmicRace, Warning, TEXT("CP_0 is %.0f cm from the start of the track spline (tolerance %.0f)."), FromStart, Tolerance);
			}
			continue;
		}
		if (Distance <= Previous)
		{
			UE_LOG(LogCosmicRace, Warning, TEXT("CP_%d lies at %.0f cm, not after the previous checkpoint (%.0f cm): checkpoints are out of order."),
				Marker.Key, Distance, Previous);
			bValid = false;
			break;
		}
		Params.CheckpointDistances.Add(Distance);
		Previous = Distance;
	}

	if (!bValid)
	{
		Params.CheckpointDistances.Reset();
		for (int32 Index = 0; Index < FallbackCheckpointCount; ++Index)
		{
			Params.CheckpointDistances.Add(LapLength * Index / FallbackCheckpointCount);
		}
		UE_LOG(LogCosmicRace, Warning, TEXT("Using %d evenly spaced checkpoints instead of the level's markers."), FallbackCheckpointCount);
	}
	else
	{
		UE_LOG(LogCosmicRace, Log, TEXT("Checkpoints: %d markers on the track line, all within %.0f cm."), Markers.Num(), Tolerance);
	}
}

void URaceTrackerComponent::RegisterNewVehicles()
{
	for (TActorIterator<ARaceVehicle> It(GetWorld()); It; ++It)
	{
		ARaceVehicle* Vehicle = *It;
		if (FindRacerId(Vehicle) != INDEX_NONE)
		{
			continue;
		}

		FScopeLock ScopeLock(&Lock);
		Vehicles.Add(Vehicle);
		PendingHumanFlags.Add(Vehicle->IsPlayerControlled());
	}
}

int32 URaceTrackerComponent::FindRacerId(const ARaceVehicle* Vehicle) const
{
	FScopeLock ScopeLock(&Lock);
	for (int32 Id = 0; Id < Vehicles.Num(); ++Id)
	{
		if (Vehicles[Id].Get() == Vehicle)
		{
			return Id;
		}
	}
	return INDEX_NONE;
}

ARaceVehicle* URaceTrackerComponent::GetRacerVehicle(int32 RacerId) const
{
	FScopeLock ScopeLock(&Lock);
	return Vehicles.IsValidIndex(RacerId) ? Vehicles[RacerId].Get() : nullptr;
}

FString URaceTrackerComponent::GetRacerName(int32 RacerId) const
{
	const ARaceVehicle* Vehicle = GetRacerVehicle(RacerId);
	return Vehicle ? Vehicle->GetName() : FString::Printf(TEXT("Racer%d"), RacerId);
}

void URaceTrackerComponent::AsyncPhysicsTickComponent(float DeltaTime, float SimTime)
{
	Super::AsyncPhysicsTickComponent(DeltaTime, SimTime);

	if (!Track.IsValid())
	{
		return;
	}

	// First step: fix when the race starts. Console variables and the race setup are known by now.
	if (!bStartDecided)
	{
		bStartDecided = true;
		StepLength = DeltaTime;

		const UGameInstance* GameInstance = GetWorld()->GetGameInstance();
		const UGameFlowSubsystem* Flow = GameInstance ? GameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
		bWaitingForSetup = Flow && Flow->IsWaitingForRaceSetup();
		if (Flow && Flow->GetConfiguredLaps() > 0)
		{
			Params.NumLaps = Flow->GetConfiguredLaps();
		}

		// The race type: from the race setup when there is one, else from the dev console variable.
		const bool bHasConfig = Flow && Flow->HasRaceConfig();
		// ch.Race.Malware (Options > Debug) makes any race a Malware race, also one set up in the menus.
		Params.bMalware = (bHasConfig && Flow->GetRaceConfig().RaceType == ERaceType::Malware) || CosmicHotshots::RaceCVars::Malware.GetValueOnAnyThread() != 0;
		Params.MalwareSeed = bHasConfig ? Flow->GetRaceConfig().AIDriverSeed : 0;
		if (Params.bMalware && !bWaitingForSetup)
		{
			const float GiveTimeOverride = CosmicHotshots::RaceCVars::MalwareGiveTime.GetValueOnAnyThread();
			Params.MalwareGiveTime = GiveTimeOverride >= 0.f ? GiveTimeOverride : Params.MalwareGiveTime;
			Params.MalwareForcedRacer = CosmicHotshots::RaceCVars::MalwareTo.GetValueOnAnyThread();
			UE_LOG(LogCosmicRace, Log, TEXT("MALWARE race: handed out %.1f s after GO to one of the first %.0f %% of the cars"),
				Params.MalwareGiveTime, Params.MalwareMaxRankShare * 100.f);
		}

		const float CountdownOverride = CosmicHotshots::RaceCVars::Countdown.GetValueOnAnyThread();
		const float Countdown = CountdownOverride >= 0.f ? CountdownOverride : CountdownSeconds;
		CountdownStepsRemaining = DeltaTime > 0.f ? FMath::RoundToInt32(Countdown / DeltaTime) : 0;
		bHasCountdown = CountdownStepsRemaining > 0;
		RaceStartSimTime = SimTime + CountdownStepsRemaining * DeltaTime;

		if (!bWaitingForSetup)
		{
			int32 StartLaps = Params.NumLaps;
#if !UE_BUILD_SHIPPING
			if (CosmicHotshots::RaceCVars::Laps.GetValueOnAnyThread() > 0)
			{
				StartLaps = CosmicHotshots::RaceCVars::Laps.GetValueOnAnyThread();
			}
#endif
			UE_LOG(LogCosmicRace, Log, TEXT("RACE_START laps=%d countdown=%.3f"), StartLaps, CountdownStepsRemaining * DeltaTime);
		}
	}

	if (bWaitingForSetup)
	{
		FScopeLock ScopeLock(&Lock);
		PublishedCountdown = -1.f;
		return;
	}
	if (CountdownStepsRemaining > 0)
	{
		--CountdownStepsRemaining;
		FScopeLock ScopeLock(&Lock);
		PublishedCountdown = (CountdownStepsRemaining + 1) * DeltaTime;
		return;
	}

#if !UE_BUILD_SHIPPING
	const int32 LapsOverride = CosmicHotshots::RaceCVars::Laps.GetValueOnAnyThread();
	if (LapsOverride > 0)
	{
		Params.NumLaps = LapsOverride;
	}
#endif

	// Adopt drivers registered since the last step, then read every body's position.
	{
		FScopeLock ScopeLock(&Lock);
		for (const bool bHuman : PendingHumanFlags)
		{
			FRaceTrackerSim::AddRacer(StepState, bHuman);
		}
		PendingHumanFlags.Reset();

		StepLocations.Reset(Vehicles.Num());
		for (const TWeakObjectPtr<ARaceVehicle>& Vehicle : Vehicles)
		{
			StepLocations.Add(ReadBodyLocation(Vehicle.Get()));
		}
	}

	// Which cars touched in the previous step, as driver ids, each pair once and in a fixed order
	// (the Malware passes by touch; Rokka's passive slows the car she touches).
	StepContactPairs.Reset();
	{
		if (UVehicleContactSubsystem* Contacts = GetWorld()->GetSubsystem<UVehicleContactSubsystem>())
		{
			Contacts->TakeVehiclePairs(StepTouchingVehicles);
			for (const TPair<ARaceVehicle*, ARaceVehicle*>& Touching : StepTouchingVehicles)
			{
				const int32 IdA = FindRacerId(Touching.Key);
				const int32 IdB = FindRacerId(Touching.Value);
				if (IdA != INDEX_NONE && IdB != INDEX_NONE && IdA != IdB)
				{
					StepContactPairs.AddUnique(FIntPoint(FMath::Min(IdA, IdB), FMath::Max(IdA, IdB)));
				}
			}
			StepContactPairs.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
		}
	}

	StepEvents.Reset();
	FRaceTrackerSim::Step(StepState, *Track, Params, StepLocations, DeltaTime, StepEvents, StepContactPairs);

	LogStep(StepEvents);

	// Keep the two newest step views for other components' physics steps.
	Swap(NewestView, OlderView);
	NewestView.Racers.SetNum(StepState.Racers.Num());
	NewestView.NumInRace = 0;
	for (int32 Id = 0; Id < StepState.Racers.Num(); ++Id)
	{
		const FRacerSimState& Racer = StepState.Racers[Id];
		FRaceStepRacer& View = NewestView.Racers[Id];
		View.bInRace = Racer.bInitialised && Racer.bActive;
		View.bStarted = Racer.bStarted;
		View.bFinished = Racer.bFinished;
		View.Rank = Racer.Rank;
		View.LapsCompleted = Racer.LapsCompleted;
		View.Progress = Racer.Progress;
		View.bHuman = Racer.bHuman;
		View.TrackDistance = Racer.TrackDistance;
		View.LateralOffset = Racer.LateralOffset;
		View.Line = Racer.Line;
		View.ProgressSpeed = Racer.ProgressSpeed;
		View.GapToCarAhead = Racer.GapToCarAhead;
		View.bMalware = StepState.MalwareCarrier == Id;
		NewestView.NumInRace += View.bInRace ? 1 : 0;
	}
	NewestView.Events = StepEvents;
	NewestView.ContactPairs = StepContactPairs;
	NewestView.LeaderToSecondGap = StepState.LeaderToSecondGap;
	NewestView.RaceTime = StepState.RaceTime;
	NewestView.bRaceFinished = StepState.bRaceFinished;
	NewestViewSimTime = SimTime;
	bHasView = true;

	FScopeLock ScopeLock(&Lock);
	PublishedSnapshot.Racers = StepState.Racers;
	PublishedSnapshot.RankOrder = StepState.RankOrder;
	PublishedSnapshot.LeaderToSecondGap = StepState.LeaderToSecondGap;
	PublishedSnapshot.RaceTime = StepState.RaceTime;
	PublishedSnapshot.NumLaps = Params.NumLaps;
	PublishedSnapshot.bRaceFinished = StepState.bRaceFinished;
	PublishedSnapshot.MalwareCarrier = StepState.MalwareCarrier;
	PublishedCountdown = 0.f;
	PublishedEvents.Append(StepEvents);
	bSnapshotChanged = true;
}

void URaceTrackerComponent::LogStep(const TArray<FRaceEvent>& Events)
{
#if !UE_BUILD_SHIPPING
	for (const FRaceEvent& Event : Events)
	{
		switch (Event.Type)
		{
		case ERaceEventType::LapCompleted:
			UE_LOG(LogCosmicRace, Log, TEXT("LAP %s t=%.4f lap=%d lapTime=%.4f"),
				*GetRacerName(Event.Racer), Event.Time, Event.Lap, Event.LapTime);
			break;
		case ERaceEventType::RacerFinished:
			UE_LOG(LogCosmicRace, Log, TEXT("FINISH %s t=%.4f place=%d%s"),
				*GetRacerName(Event.Racer), Event.Time, Event.Place,
				StepState.Racers[Event.Racer].bMalwareLoss ? TEXT(" (carried the Malware: classified last)") : TEXT(""));
			break;
		case ERaceEventType::MalwareGiven:
			UE_LOG(LogCosmicRace, Log, TEXT("MALWARE given to %s t=%.4f place=%d"), *GetRacerName(Event.Racer), Event.Time, StepState.Racers[Event.Racer].Rank);
			break;
		case ERaceEventType::MalwarePassed:
			UE_LOG(LogCosmicRace, Log, TEXT("MALWARE passed %s -> %s t=%.4f"), *GetRacerName(Event.Other), *GetRacerName(Event.Racer), Event.Time);
			break;
		case ERaceEventType::Overtake:
			UE_LOG(LogCosmicRace, Log, TEXT("OVERTAKE %s passed %s t=%.4f lateral=%.1f gap=%.1f close=%d closeness=%.3f"),
				*GetRacerName(Event.Racer), *GetRacerName(Event.Other), Event.Time,
				Event.Closeness.LateralDistance, Event.Closeness.GapAtConfirm, Event.Closeness.bClose ? 1 : 0, Event.Closeness.Closeness);
			break;
		case ERaceEventType::RaceFinished:
			UE_LOG(LogCosmicRace, Log, TEXT("RACE_FINISHED t=%.4f"), Event.Time);
			break;
		}
	}

	// Periodic state lines, on the same interval as the vehicle log (ch.Debug.VehicleLog).
	const float LogInterval = CosmicHotshots::VehicleCVars::LogInterval.GetValueOnAnyThread();
	if (LogInterval > 0.f && StepState.RaceTime >= NextLogTime)
	{
		NextLogTime = StepState.RaceTime + LogInterval;
		for (const int32 Id : StepState.RankOrder)
		{
			const FRacerSimState& Racer = StepState.Racers[Id];
			if (!Racer.bInitialised)
			{
				continue;
			}
			// A track with branches says which line the car is on; the line of every other track is as it always was.
			UE_LOG(LogCosmicRace, Log, TEXT("RACE %s t=%.3f rank=%d lap=%d cp=%d progress=%.1f dist=%.1f lateral=%.1f gapAhead=%.1f gapAheadTime=%.3f started=%d finished=%d%s"),
				*GetRacerName(Id), StepState.RaceTime, Racer.Rank, FRaceTrackerSim::GetCurrentLap(Racer, Params.NumLaps),
				FRaceTrackerSim::GetNextCheckpoint(Racer, Params), Racer.Progress, Racer.TrackDistance, Racer.LateralOffset,
				Racer.GapToCarAhead.DistanceCm, Racer.GapToCarAhead.TimeSeconds, Racer.bStarted ? 1 : 0, Racer.bFinished ? 1 : 0,
				Track.IsValid() && Track->HasBranches() ? *FString::Printf(TEXT(" line=%d"), Racer.Line) : TEXT(""));
		}
	}
#endif
}

bool URaceTrackerComponent::IsRaceStartedAt(float SimTime) const
{
	if (!Track.IsValid())
	{
		return true; // no race in this level: nothing to wait for
	}
	if (!bStartDecided || bWaitingForSetup)
	{
		return false;
	}
	// Half a step of tolerance: the engine's SimTime is a running sum.
	return !bHasCountdown || SimTime >= RaceStartSimTime - 0.5f * StepLength;
}

float URaceTrackerComponent::GetTimeToStartAt(float SimTime) const
{
	if (!Track.IsValid() || !bStartDecided || bWaitingForSetup)
	{
		return -1.f;
	}
	return bHasCountdown ? FMath::Max(RaceStartSimTime - SimTime, 0.f) : 0.f;
}

float URaceTrackerComponent::GetCountdownRemaining() const
{
	FScopeLock ScopeLock(&Lock);
	return PublishedCountdown;
}

const FRaceStepView& URaceTrackerComponent::GetViewForStep(float SimTime) const
{
	// Tracker already stepped in this physics step: its newest view is of the current step, so hand out the one before.
	return (bHasView && NewestViewSimTime == SimTime) ? OlderView : NewestView;
}

bool URaceTrackerComponent::TakeUpdate(FRaceTrackerSnapshot& OutSnapshot, TArray<FRaceEvent>& OutEvents)
{
	FScopeLock ScopeLock(&Lock);
	OutEvents = MoveTemp(PublishedEvents);
	PublishedEvents.Reset();
	if (!bSnapshotChanged)
	{
		return false;
	}
	OutSnapshot = PublishedSnapshot;
	bSnapshotChanged = false;
	return true;
}

void URaceTrackerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Track.IsValid())
	{
		return;
	}

	// Vehicles are possessed right after they spawn, so the human/AI flag is right by the first tick.
	RegisterNewVehicles();

#if !UE_BUILD_SHIPPING
	if (CosmicHotshots::RaceCVars::DebugTrack.GetValueOnGameThread() != 0)
	{
		DrawDebug();
	}
#endif
}

void URaceTrackerComponent::DrawDebug() const
{
	const UWorld* World = GetWorld();
	const float LapLength = Track->GetLapLength();

	for (float Distance = 0.f; Distance < LapLength; Distance += DebugLineStep)
	{
		const FTrackFrame From = Track->GetFrameAtDistance(Distance);
		const FTrackFrame To = Track->GetFrameAtDistance(FMath::Min(Distance + DebugLineStep, LapLength));
		DrawDebugLine(World, From.Location, To.Location, FColor::Cyan, false, -1.f, 0, DebugLineThickness);
	}

	for (int32 Index = 0; Index < Params.CheckpointDistances.Num(); ++Index)
	{
		const FTrackFrame Frame = Track->GetFrameAtDistance(Params.CheckpointDistances[Index]);
		DrawDebugLine(World, Frame.Location, Frame.Location + FVector::UpVector * DebugCheckpointHeight,
			Index == 0 ? FColor::White : FColor::Yellow, false, -1.f, 0, DebugLineThickness);
	}

	FScopeLock ScopeLock(&Lock);
	for (int32 Id = 0; Id < Vehicles.Num() && Id < PublishedSnapshot.Racers.Num(); ++Id)
	{
		const ARaceVehicle* Vehicle = Vehicles[Id].Get();
		if (!Vehicle)
		{
			continue;
		}
		const FTrackFrame Frame = Track->GetFrameAtDistance(PublishedSnapshot.Racers[Id].TrackDistance);
		DrawDebugLine(World, Vehicle->GetActorLocation(), Frame.Location, FColor::Magenta, false, -1.f, 0, DebugLineThickness);
		DrawDebugPoint(World, Frame.Location, DebugMarkerSize, FColor::Magenta, false, -1.f);
	}
}
