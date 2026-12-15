// The player's on-foot body in the Adventure hub and the controller that drives it.
//
// AHubCharacter is a plain third-person character: a capsule with the body of the campaign's player
// character (Spark's model, idle / walking / running by its speed; a cylinder in the character's colour
// while a character has no model) and a spring-arm camera that follows the control rotation.
// AHubPlayerController turns Enhanced Input into walking, running and looking, finds the portal or
// closed gate the character stands at, shows the prompt and the hub HUD, and enters a portal on Interact.
// Neither holds progress: what is open comes from UAdventureSubsystem.

#pragma once

#include "CoreMinimal.h"
#include "Character/CharacterBody.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HubCharacter.generated.h"

class AAdventureBossPortal;
class AAdventurePortal;
class UCameraComponent;
class UInputAction;
class UOnFootInputConfig;
class USpringArmComponent;
class UStaticMeshComponent;
class USystemInputConfig;

UCLASS()
class COSMICHOTSHOTSGAME_API AHubCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AHubCharacter();

	/** Hold to run: switches between the walk and the run speed of the hub tuning. */
	void SetRunning(bool bRunning);

	/** Which on-foot animation the body is in (for tests and logs). */
	const FCharacterOnFootState& GetBodyState() const { return BodyState; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	/** The character whose model walks here (the campaign's player character), when it has one. */
	UPROPERTY(Transient)
	TObjectPtr<const class UCharacterDefinition> BodyCharacter;

	/** Which animation the model is in (ground, jump, fall, landing). */
	FCharacterOnFootState BodyState;

	/** Placeholder body of a character without a model. */
	UPROPERTY(VisibleAnywhere, Category = "Hub")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Hub")
	TObjectPtr<USpringArmComponent> CameraArm;

	UPROPERTY(VisibleAnywhere, Category = "Hub")
	TObjectPtr<UCameraComponent> Camera;
};

UCLASS()
class COSMICHOTSHOTSGAME_API AHubPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void SetupInputComponent() override;

private:
	/** Hub HUD, the unlock message of the last race and the test hooks. Once, in the first tick. */
	void SetUpHub();

	/** Walking, running and the camera from this frame's input. */
	void ApplyMovementInput(float DeltaTime);

	/** Finds the portal or closed gate the character stands at and writes the prompt. */
	void UpdateNearby();

	/** Jump button, pressed and let go. */
	void HandleJumpPressed();
	void HandleJumpReleased();

	/** Interact button: enters the portal the character stands at, when it is open. */
	void HandleInteractPressed();

	/** Starts the race of a portal's level, or says why not. */
	void TryEnterPortal(const AAdventurePortal* Portal);

	/** Interact at a boss portal. The boss race is not built yet: it only says so, or that the boss is still locked. */
	void TryChallengeBoss(const AAdventureBossPortal* BossPortal);

	void HandlePausePressed();

	void ShowMessage(const FText& Message);

	/**
	 * Cinematics play one after the other; Then runs when its cinematic has ended (or was skipped).
	 * Video = the real video of the data asset; empty (always, for now) = the placeholder screen named Name.
	 */
	void QueueCinematic(const FSoftObjectPath& Video, const FText& Name, TFunction<void()> Then);
	void PlayNextCinematic();
	void HandleCinematicFinished();

	/** Plays the intro of a section the character has walked into for the first time. */
	void UpdateSectionIntro();

	struct FPendingCinematic
	{
		FSoftObjectPath Video;
		FText Name;
		TFunction<void()> Then;
	};
	TArray<FPendingCinematic> CinematicQueue;

	/** What to run when the cinematic on screen has ended. */
	TFunction<void()> CinematicThen;
	bool bCinematicPlaying = false;

	FVector2D GetAxis2D(const UInputAction* Action) const;
	bool GetButton(const UInputAction* Action) const;

	UPROPERTY(Transient)
	TObjectPtr<const UOnFootInputConfig> OnFootInput;

	UPROPERTY(Transient)
	TObjectPtr<const USystemInputConfig> SystemInput;

	UPROPERTY(Transient)
	TObjectPtr<class UHubHudWidget> HudWidget;

	/** Portal within reach right now. */
	UPROPERTY(Transient)
	TObjectPtr<const AAdventurePortal> NearbyPortal;

	/** Boss portal within reach right now (only when no level portal is). */
	UPROPERTY(Transient)
	TObjectPtr<const AAdventureBossPortal> NearbyBossPortal;

	bool bHubSetUp = false;

	/** Seconds the current message still stays on screen. */
	float MessageTimeRemaining = 0.f;
};
