#include "Adventure/HubCharacter.h"

#include "Player/PlayerSettingsSubsystem.h"

#include "CosmicHotshotsGame.h"
#include "Adventure/AdventureDefinitions.h"
#include "Adventure/AdventureHubActors.h"
#include "Adventure/AdventureHubTuningData.h"
#include "Adventure/AdventureSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Character/CharacterBody.h"
#include "Character/CharacterDefinition.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Game/CosmicHotshotsSettings.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Input/OnFootInputConfig.h"
#include "Input/SystemInputConfig.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Race/RaceDebug.h"
#include "UI/HubScreens.h"

#define LOCTEXT_NAMESPACE "AdventureHubPlayer"

namespace
{
	/** The placeholder cylinder is 100 cm across and high: scale = wanted size in cm times this. */
	constexpr float HubBodyUnitScale = 0.01f;

	/** The hub HUD is drawn under every menu screen. */
	constexpr int32 HubHudZOrder = -1;

	/** ch.Test.HubVisitBoss stands this share of the interact radius in front of the boss portal. */
	constexpr float HubTestBossStandShare = 0.9f;

	/** ch.Test.HubWalk turns this many degrees a second. */
	constexpr float HubTestWalkTurnRate = 35.f;
}

// --- AHubCharacter

AHubCharacter::AHubCharacter()
{
	// The character turns to where it walks; the camera turns with the player's look input.
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(RootComponent);
	CameraArm->bUsePawnControlRotation = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
}

void AHubCharacter::BeginPlay()
{
	Super::BeginPlay();

	const UAdventureHubTuningData& Tuning = *UAdventureHubTuningData::Get();
	GetCharacterMovement()->MaxWalkSpeed = Tuning.WalkSpeed;
	GetCharacterMovement()->RotationRate = FRotator(0.f, Tuning.TurnRate, 0.f);
	GetCharacterMovement()->JumpZVelocity = Tuning.JumpSpeed;
	GetCharacterMovement()->AirControl = Tuning.JumpAirControl;
	CameraArm->TargetArmLength = Tuning.CameraDistance;
	CameraArm->SetRelativeLocation(FVector(0.f, 0.f, Tuning.CameraPivotHeight));

	const float Radius = GetCapsuleComponent()->GetUnscaledCapsuleRadius();
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	const UAdventureSubsystem* Adventure = UAdventureSubsystem::Get(this);
	const UAdventureCampaignDefinition* Campaign = Adventure ? Adventure->GetCampaign() : nullptr;

	// The player character's own model, when it has one: it stands in the capsule and is animated by its speed.
	const UCharacterDefinition* Player = Campaign ? Campaign->PlayerCharacter.Get() : nullptr;
	if (Player && CosmicHotshots::CharacterBody::SetUpOnFoot(*GetMesh(), Player->Body, HalfHeight))
	{
		BodyCharacter = Player;
		Body->SetVisibility(false);
		UE_LOG(LogCosmicRace, Log, TEXT("HUB body: the model of %s"), *Player->GetName());
		return;
	}

	// Placeholder body: a cylinder the size of the capsule, in the colour of the campaign's player character.
	Body->SetStaticMesh(Tuning.CylinderMesh.LoadSynchronous());
	Body->SetRelativeScale3D(FVector(Radius * 2.f, Radius * 2.f, HalfHeight * 2.f) * HubBodyUnitScale);

	if (UMaterialInterface* Material = Tuning.PlaceholderMaterial.LoadSynchronous())
	{
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, Body);
		Dynamic->SetVectorParameterValue(Tuning.ColourParameter, Campaign && Campaign->PlayerCharacter ? Campaign->PlayerCharacter->Colour : FLinearColor::White);
		Body->SetMaterial(0, Dynamic);
	}
}

void AHubCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (BodyCharacter)
	{
		CosmicHotshots::CharacterBody::UpdateOnFoot(*GetMesh(), BodyCharacter->Body, BodyState, DeltaSeconds,
			GetVelocity().Size2D(), GetCharacterMovement()->IsFalling(), GetVelocity().Z);
	}
}

void AHubCharacter::SetRunning(bool bRunning)
{
	const UAdventureHubTuningData& Tuning = *UAdventureHubTuningData::Get();
	GetCharacterMovement()->MaxWalkSpeed = bRunning ? Tuning.RunSpeed : Tuning.WalkSpeed;
}

// --- AHubPlayerController

void AHubPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();
	OnFootInput = Settings->OnFootInput.LoadSynchronous();
	SystemInput = Settings->SystemInput.LoadSynchronous();

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		return;
	}
	if (!OnFootInput)
	{
		UE_LOG(LogCosmicRace, Warning, TEXT("HUB: no on-foot input config. Set Project Settings > Game > Cosmic Hotshots > On Foot Input (Scripts/create_phase2b_assets.py creates the assets)."));
	}
	else
	{
		// Axes and the run button are polled every frame in PlayerTick; Interact is a press.
		for (const UInputAction* Action : { OnFootInput->Move.Get(), OnFootInput->Look.Get(), OnFootInput->LookMouse.Get(), OnFootInput->Run.Get() })
		{
			if (Action)
			{
				EnhancedInput->BindActionValue(Action);
			}
		}
		if (OnFootInput->Jump)
		{
			EnhancedInput->BindAction(OnFootInput->Jump, ETriggerEvent::Started, this, &AHubPlayerController::HandleJumpPressed);
			EnhancedInput->BindAction(OnFootInput->Jump, ETriggerEvent::Completed, this, &AHubPlayerController::HandleJumpReleased);
		}
		if (OnFootInput->Interact)
		{
			EnhancedInput->BindAction(OnFootInput->Interact, ETriggerEvent::Started, this, &AHubPlayerController::HandleInteractPressed);
		}
	}
	if (SystemInput && SystemInput->Pause)
	{
		EnhancedInput->BindAction(SystemInput->Pause, ETriggerEvent::Started, this, &AHubPlayerController::HandlePausePressed);
	}
}

void AHubPlayerController::BeginPlay()
{
	Super::BeginPlay();

	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);

	// The camera limits and where it looks at the start.
	const UAdventureHubTuningData& Tuning = *UAdventureHubTuningData::Get();
	FRotator StartRotation = GetControlRotation();
	StartRotation.Pitch = Tuning.CameraStartPitch;
	SetControlRotation(StartRotation);

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!InputSubsystem)
	{
		return;
	}
	// This player's changed bindings (Options > Controls) first, so the contexts are built with them.
	if (UPlayerSettingsSubsystem* PlayerSettings = UPlayerSettingsSubsystem::Get(this))
	{
		PlayerSettings->EnsureInputBindings();
	}
	if (OnFootInput && OnFootInput->MappingContext)
	{
		InputSubsystem->AddMappingContext(OnFootInput->MappingContext, OnFootInput->MappingPriority);
	}
	if (SystemInput && SystemInput->MappingContext)
	{
		InputSubsystem->AddMappingContext(SystemInput->MappingContext, SystemInput->MappingPriority);
	}
}

FVector2D AHubPlayerController::GetAxis2D(const UInputAction* Action) const
{
	const UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	return (Action && EnhancedInput) ? EnhancedInput->GetBoundActionValue(Action).Get<FVector2D>() : FVector2D::ZeroVector;
}

bool AHubPlayerController::GetButton(const UInputAction* Action) const
{
	const UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	return (Action && EnhancedInput) ? EnhancedInput->GetBoundActionValue(Action).Get<bool>() : false;
}

void AHubPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (!bHubSetUp)
	{
		bHubSetUp = true;
		SetUpHub();
	}

	ApplyMovementInput(DeltaTime);
	UpdateNearby();
	UpdateSectionIntro();

	if (MessageTimeRemaining > 0.f)
	{
		MessageTimeRemaining -= DeltaTime;
		if (MessageTimeRemaining <= 0.f && HudWidget)
		{
			HudWidget->SetMessage(FText::GetEmpty());
		}
	}
}

void AHubPlayerController::SetUpHub()
{
	if (!IsLocalController())
	{
		return;
	}
	UAdventureSubsystem* Adventure = UAdventureSubsystem::Get(this);
	const UAdventureCampaignDefinition* Campaign = Adventure ? Adventure->GetCampaign() : nullptr;

	if (FApp::CanEverRender())
	{
		HudWidget = CreateWidget<UHubHudWidget>(this, UHubHudWidget::StaticClass());
		HudWidget->AddToPlayerScreen(HubHudZOrder);
	}

	// What the last race changed: said once, when the player is back in the hub.
	if (Adventure && Campaign)
	{
		const FAdventureRaceOutcome Outcome = Adventure->ConsumeLastOutcome();
		const UAdventureLevelDefinition* Unlocked = Campaign->GetLevel(Outcome.UnlockedLevelIndex);
		if (Campaign->Sections.IsValidIndex(Outcome.OpenedSectionIndex))
		{
			ShowMessage(FText::Format(LOCTEXT("GateOpened", "The gate to {0} is open!"), Campaign->Sections[Outcome.OpenedSectionIndex].DisplayName));
		}
		else if (Unlocked)
		{
			ShowMessage(FText::Format(LOCTEXT("LevelUnlocked", "{0} is unlocked!"), Unlocked->DisplayName));
		}
		else if (Outcome.bWon && Outcome.LevelIndex == Campaign->GetNumLevels() - 1)
		{
			ShowMessage(LOCTEXT("CampaignDone", "Every level is won!"));
		}
		UE_LOG(LogCosmicRace, Log, TEXT("HUB entered: %d/%d levels won; last race level=%d won=%d unlocked=%d openedSection=%d"),
			Adventure->GetNumLevelsWon(), Campaign->GetNumLevels(), Outcome.LevelIndex, Outcome.bWon ? 1 : 0, Outcome.UnlockedLevelIndex, Outcome.OpenedSectionIndex);
	}

	// A new adventure begins with the intro, once.
	if (Adventure && Campaign && !Adventure->IsIntroSeen())
	{
		QueueCinematic(Campaign->IntroVideo, LOCTEXT("CinematicIntro", "Intro"), [this]()
		{
			if (UAdventureSubsystem* DoneAdventure = UAdventureSubsystem::Get(this))
			{
				DoneAdventure->MarkIntroSeen();
			}
		});
	}

#if !UE_BUILD_SHIPPING
	// Test helper (ch.Test.HubVisitBoss): stand before this section's boss portal, look at it and press Interact once.
	const int32 TestBossSection = CosmicHotshots::RaceCVars::HubVisitBoss.GetValueOnGameThread();
	for (TActorIterator<AAdventureBossPortal> It(GetWorld()); TestBossSection >= 0 && It; ++It)
	{
		if (It->GetSectionIndex() != TestBossSection)
		{
			continue;
		}
		const UAdventureHubTuningData& TestTuning = *UAdventureHubTuningData::Get();
		const FVector Facing = It->GetActorForwardVector();
		if (APawn* OwnPawn = GetPawn())
		{
			OwnPawn->SetActorLocation(It->GetActorLocation() + Facing * TestTuning.InteractRadius * HubTestBossStandShare
				+ FVector(0.f, 0.f, OwnPawn->GetSimpleCollisionHalfHeight()));
		}
		SetControlRotation(FRotator(0.f, (-Facing).Rotation().Yaw, 0.f));
		UE_LOG(LogCosmicRace, Log, TEXT("HUB test: at the boss portal of section %d"), TestBossSection);
		TryChallengeBoss(*It);
		break;
	}

	// Test helper (ch.Test.HubEnterLevel): walk into this level's portal once, the way the Interact button does.
	const int32 TestLevel = CosmicHotshots::RaceCVars::HubEnterLevel.GetValueOnGameThread();
	if (TestLevel >= 0 && Adventure && !Adventure->HasTestEnteredPortal())
	{
		Adventure->SetTestEnteredPortal();
		for (TActorIterator<AAdventurePortal> It(GetWorld()); It; ++It)
		{
			if (It->GetLevelIndex() == TestLevel)
			{
				if (APawn* OwnPawn = GetPawn())
				{
					OwnPawn->SetActorLocation(It->GetActorLocation() + FVector(0.f, 0.f, OwnPawn->GetSimpleCollisionHalfHeight()));
				}
				UE_LOG(LogCosmicRace, Log, TEXT("HUB test: entering the portal of level %d"), TestLevel);
				TryEnterPortal(*It);
				break;
			}
		}
	}
#endif
}

void AHubPlayerController::ApplyMovementInput(float DeltaTime)
{
	AHubCharacter* HubCharacter = Cast<AHubCharacter>(GetPawn());
	if (!HubCharacter || !OnFootInput)
	{
		return;
	}
	const UAdventureHubTuningData& Tuning = *UAdventureHubTuningData::Get();

#if !UE_BUILD_SHIPPING
	// Test helper (ch.Test.HubWalk): the character walks by itself along yaw 0, the camera looks where it is told.
	const float TestWalk = CosmicHotshots::RaceCVars::HubWalk.GetValueOnGameThread();
	if (TestWalk > 0.f)
	{
		SetControlRotation(FRotator(Tuning.CameraStartPitch, CosmicHotshots::RaceCVars::HubWalkCameraYaw.GetValueOnGameThread(), 0.f));
		// In a circle, so that it never reaches a wall.
		const float Heading = GetWorld()->GetTimeSeconds() * HubTestWalkTurnRate;
		HubCharacter->AddMovementInput(FRotator(0.f, Heading, 0.f).Vector(), FMath::Min(TestWalk, 1.f));
		HubCharacter->SetRunning(TestWalk > 1.f);
		// ch.Test.HubJumpEvery: a jump now and then.
		const float JumpEvery = CosmicHotshots::RaceCVars::HubJumpEvery.GetValueOnGameThread();
		if (JumpEvery > 0.f && FMath::Fmod(GetWorld()->GetTimeSeconds(), JumpEvery) < DeltaTime)
		{
			HubCharacter->Jump();
		}
		const FVector Pelvis = HubCharacter->GetMesh()->GetBoneLocation(TEXT("pelvis")) - HubCharacter->GetActorLocation();
		UE_LOG(LogCosmicRace, Verbose, TEXT("HUB test walk: speed=%.0f pelvis from the capsule=(%.0f, %.0f, %.0f) phase=%d height=%.0f"),
			HubCharacter->GetVelocity().Size2D(), Pelvis.X, Pelvis.Y, Pelvis.Z, static_cast<int32>(HubCharacter->GetBodyState().Phase),
			HubCharacter->GetActorLocation().Z);
		return;
	}
#endif

	// Camera: the stick is a rate, the mouse a movement. Up on either looks up.
	const FVector2D StickLook = GetAxis2D(OnFootInput->Look) * Tuning.StickLookRate * DeltaTime;
	const FVector2D MouseLook = GetAxis2D(OnFootInput->LookMouse) * Tuning.MouseLookScale;
	FRotator Look = GetControlRotation();
	Look.Yaw += StickLook.X + MouseLook.X;
	Look.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Look.Pitch) + StickLook.Y + MouseLook.Y, Tuning.CameraMinPitch, Tuning.CameraMaxPitch);
	Look.Roll = 0.f;
	SetControlRotation(Look);

	// Walking is relative to where the camera looks, on the ground plane.
	const FVector2D Move = GetAxis2D(OnFootInput->Move);
	const FRotator YawOnly(0.f, Look.Yaw, 0.f);
	HubCharacter->AddMovementInput(FRotationMatrix(YawOnly).GetUnitAxis(EAxis::X), Move.Y);
	HubCharacter->AddMovementInput(FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y), Move.X);
	HubCharacter->SetRunning(GetButton(OnFootInput->Run));
}

void AHubPlayerController::UpdateNearby()
{
	NearbyPortal = nullptr;
	NearbyBossPortal = nullptr;
	const APawn* OwnPawn = GetPawn();
	if (!OwnPawn)
	{
		return;
	}
	const UAdventureHubTuningData& Tuning = *UAdventureHubTuningData::Get();
	const UAdventureSubsystem* Adventure = UAdventureSubsystem::Get(this);
	const UAdventureCampaignDefinition* Campaign = Adventure ? Adventure->GetCampaign() : nullptr;

	// The nearest portal within reach (distances on the ground plane).
	float BestDistance = Tuning.InteractRadius;
	for (TActorIterator<AAdventurePortal> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), OwnPawn->GetActorLocation());
		if (Distance <= BestDistance)
		{
			BestDistance = Distance;
			NearbyPortal = *It;
		}
	}

	FText Prompt;
	if (NearbyPortal && Campaign)
	{
		const UAdventureLevelDefinition* Level = Campaign->GetLevel(NearbyPortal->GetLevelIndex());
		const UAdventureLevelDefinition* Before = Campaign->GetLevel(NearbyPortal->GetLevelIndex() - 1);
		const FText LevelName = Level ? Level->DisplayName : FText::GetEmpty();
		Prompt = NearbyPortal->GetState() != EAdventurePortalState::Locked
			? FText::Format(LOCTEXT("PromptEnter", "{0}:  press A / E to race"), LevelName)
			: FText::Format(LOCTEXT("PromptLocked", "{0} is locked:  win {1} first"), LevelName, Before ? Before->DisplayName : LOCTEXT("PromptPrevious", "the level before it"));
	}
	// No level portal in reach: the nearest boss portal. It stands before the gate, so it comes before the gate's hint.
	if (!NearbyPortal)
	{
		float BestBossDistance = Tuning.InteractRadius;
		for (TActorIterator<AAdventureBossPortal> It(GetWorld()); It; ++It)
		{
			const float Distance = FVector::Dist2D(It->GetActorLocation(), OwnPawn->GetActorLocation());
			if (Distance <= BestBossDistance)
			{
				BestBossDistance = Distance;
				NearbyBossPortal = *It;
			}
		}
	}

	if (NearbyBossPortal && Campaign && Campaign->Sections.IsValidIndex(NearbyBossPortal->GetSectionIndex()))
	{
		const FAdventureSection& Section = Campaign->Sections[NearbyBossPortal->GetSectionIndex()];
		const FText BossName = Section.Boss ? Section.Boss->DisplayName : FText::GetEmpty();
		Prompt = NearbyBossPortal->IsChallengeOpen()
			? FText::Format(LOCTEXT("PromptBoss", "Boss {0}:  press A / E to challenge"), BossName)
			: FText::Format(LOCTEXT("PromptBossLocked", "Boss {0} is locked:  win every level of {1} first"), BossName, Section.DisplayName);
	}
	else if (!NearbyPortal && Campaign)
	{
		// A closed gate nearby explains itself.
		for (TActorIterator<AAdventureGate> It(GetWorld()); It; ++It)
		{
			if (!It->IsOpen() && FVector::Dist2D(It->GetActorLocation(), OwnPawn->GetActorLocation()) <= Tuning.GateHintRadius
				&& Campaign->Sections.IsValidIndex(It->GetSectionIndex() - 1))
			{
				Prompt = FText::Format(LOCTEXT("PromptGate", "Gate closed:  win every level of {0}"), Campaign->Sections[It->GetSectionIndex() - 1].DisplayName);
				break;
			}
		}
	}

	if (HudWidget)
	{
		HudWidget->SetPrompt(Prompt);
		if (Adventure && Campaign)
		{
			HudWidget->SetProgress(FText::Format(LOCTEXT("Progress", "Adventure:  {0} / {1} levels won"),
				FText::AsNumber(Adventure->GetNumLevelsWon()), FText::AsNumber(Campaign->GetNumLevels())));
		}
	}
}

void AHubPlayerController::HandleJumpPressed()
{
	ACharacter* HubCharacter = GetCharacter();
	if (HubCharacter && !IsPaused() && !bCinematicPlaying)
	{
		HubCharacter->Jump();
	}
}

void AHubPlayerController::HandleJumpReleased()
{
	if (ACharacter* HubCharacter = GetCharacter())
	{
		HubCharacter->StopJumping();
	}
}

void AHubPlayerController::HandleInteractPressed()
{
	if (IsPaused() || bCinematicPlaying)
	{
		return;
	}
	if (NearbyPortal)
	{
		TryEnterPortal(NearbyPortal);
	}
	else if (NearbyBossPortal)
	{
		TryChallengeBoss(NearbyBossPortal);
	}
}

void AHubPlayerController::TryChallengeBoss(const AAdventureBossPortal* BossPortal)
{
	const UAdventureSubsystem* Adventure = UAdventureSubsystem::Get(this);
	const UAdventureCampaignDefinition* Campaign = Adventure ? Adventure->GetCampaign() : nullptr;
	if (!BossPortal || !Campaign || !Campaign->Sections.IsValidIndex(BossPortal->GetSectionIndex()))
	{
		return;
	}
	const int32 SectionIndex = BossPortal->GetSectionIndex();
	const UCharacterDefinition* Boss = Campaign->Sections[SectionIndex].Boss;
	const FText BossName = Boss ? Boss->DisplayName : FText::GetEmpty();

	if (!BossPortal->IsChallengeOpen())
	{
		UE_LOG(LogCosmicRace, Log, TEXT("ADVENTURE boss of section %d (%s) is locked"), SectionIndex, *BossName.ToString());
		ShowMessage(FText::Format(LOCTEXT("BossLockedMessage", "{0} does not race you yet."), BossName));
		return;
	}

	// The boss race (one against one, on one of the campaign's tracks) is still to be built.
	UE_LOG(LogCosmicRace, Log, TEXT("ADVENTURE boss of section %d (%s) challenged: the boss race is not built yet"), SectionIndex, *BossName.ToString());
	ShowMessage(FText::Format(LOCTEXT("BossLaterMessage", "The race against {0} comes later."), BossName));
}

void AHubPlayerController::TryEnterPortal(const AAdventurePortal* Portal)
{
	UAdventureSubsystem* Adventure = UAdventureSubsystem::Get(this);
	if (!Portal || !Adventure)
	{
		return;
	}
	const UAdventureCampaignDefinition* Campaign = Adventure->GetCampaign();
	const int32 LevelIndex = Portal->GetLevelIndex();
	const UAdventureLevelDefinition* Level = Campaign ? Campaign->GetLevel(LevelIndex) : nullptr;

	// A locked portal says so (the prompt already does) and nothing starts.
	if (!Level || !Adventure->IsLevelUnlocked(LevelIndex))
	{
		UE_LOG(LogCosmicRace, Log, TEXT("ADVENTURE level %d is locked"), LevelIndex);
		ShowMessage(LOCTEXT("PortalLockedMessage", "This portal is locked."));
		return;
	}

	// The level's cinematic first, then its race.
	QueueCinematic(Level->IntroVideo, Level->DisplayName, [this, LevelIndex]()
	{
		if (UAdventureSubsystem* RaceAdventure = UAdventureSubsystem::Get(this))
		{
			RaceAdventure->StartLevel(this, LevelIndex);
		}
	});
}

void AHubPlayerController::QueueCinematic(const FSoftObjectPath& Video, const FText& Name, TFunction<void()> Then)
{
	FPendingCinematic& Pending = CinematicQueue.AddDefaulted_GetRef();
	Pending.Video = Video;
	Pending.Name = Name;
	Pending.Then = MoveTemp(Then);
	if (!bCinematicPlaying)
	{
		PlayNextCinematic();
	}
}

void AHubPlayerController::PlayNextCinematic()
{
	if (CinematicQueue.IsEmpty())
	{
		return;
	}
	FPendingCinematic Pending = MoveTemp(CinematicQueue[0]);
	CinematicQueue.RemoveAt(0);
	bCinematicPlaying = true;
	CinematicThen = MoveTemp(Pending.Then);

	// THE place where a real video takes over: Pending.Video is the media source of the data asset.
	// Playback is not built yet, so an assigned video is reported and the placeholder is shown instead.
	UE_LOG(LogCosmicRace, Log, TEXT("CINEMATIC %s: %s"), *Pending.Name.ToString(),
		Pending.Video.IsValid() ? TEXT("video assigned, playback not built yet: placeholder") : TEXT("placeholder"));

	// Without a window there is nothing to show: the cinematic ends at once.
	if (!FApp::CanEverRender())
	{
		HandleCinematicFinished();
		return;
	}
	UCinematicPlaceholderWidget* Screen = CreateWidget<UCinematicPlaceholderWidget>(this, UCinematicPlaceholderWidget::StaticClass());
	Screen->Setup(Pending.Name, UAdventureHubTuningData::Get()->CinematicPlaceholderDuration);
	Screen->OnFinished.AddUObject(this, &AHubPlayerController::HandleCinematicFinished);
	Screen->ShowScreen();
}

void AHubPlayerController::HandleCinematicFinished()
{
	bCinematicPlaying = false;
	TFunction<void()> Then = MoveTemp(CinematicThen);
	CinematicThen = nullptr;
	if (Then)
	{
		Then();
	}
	if (!bCinematicPlaying)
	{
		PlayNextCinematic();
	}
}

void AHubPlayerController::UpdateSectionIntro()
{
	UAdventureSubsystem* Adventure = UAdventureSubsystem::Get(this);
	const UAdventureCampaignDefinition* Campaign = Adventure ? Adventure->GetCampaign() : nullptr;
	const APawn* OwnPawn = GetPawn();
	if (!Campaign || !OwnPawn || bCinematicPlaying)
	{
		return;
	}

	// The first section is where the adventure starts (the campaign intro covers it); every later section
	// has its own cinematic the first time the character walks into it.
	const int32 SectionIndex = CosmicHotshots::HubLayout::GetSectionAt(*UAdventureHubTuningData::Get(), Campaign->Sections.Num(), OwnPawn->GetActorLocation());
	if (SectionIndex <= 0 || !Campaign->Sections.IsValidIndex(SectionIndex) || !Adventure->IsSectionOpen(SectionIndex) || Adventure->IsSectionIntroSeen(SectionIndex))
	{
		return;
	}
	Adventure->MarkSectionIntroSeen(SectionIndex);
	QueueCinematic(Campaign->Sections[SectionIndex].IntroVideo, Campaign->Sections[SectionIndex].DisplayName, nullptr);
}

void AHubPlayerController::HandlePausePressed()
{
	if (!FApp::CanEverRender() || IsPaused() || !SetPause(true))
	{
		return;
	}
	URaceScreenWidget* PauseMenu = CreateWidget<UHubPauseMenuWidget>(this, UHubPauseMenuWidget::StaticClass());
	PauseMenu->ShowScreen();
}

void AHubPlayerController::ShowMessage(const FText& Message)
{
	MessageTimeRemaining = UAdventureHubTuningData::Get()->MessageDuration;
	if (HudWidget)
	{
		HudWidget->SetMessage(Message);
	}
}

#undef LOCTEXT_NAMESPACE
