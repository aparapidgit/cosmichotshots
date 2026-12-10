// Menu screens outside a race: the main menu and a small dialog (message or confirmation).
//
// Built on URaceScreenWidget (plain UMG in C++, gamepad focus, screen stack with a back button).
// The screens contain no game logic: they open other screens or call UGameFlowSubsystem.

#pragma once

#include "CoreMinimal.h"
#include "UI/RaceScreens.h"
#include "MenuScreens.generated.h"

class UTrackDefinition;

/**
 * A title, one line of text and a row of answers. Used for confirmations ("Exit the game?") and for
 * plain messages. Any answer closes the dialog; OnChoice then says which one it was. The back button
 * closes it without an answer.
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UMenuDialogWidget : public URaceScreenWidget
{
	GENERATED_BODY()

public:
	/** Call before the dialog is shown. InInitialFocus = the answer under the focus (the safe one). */
	void Setup(const FText& InTitle, const FText& InMessage, const TArray<FText>& InAnswers, int32 InInitialFocus = 0);

	FOnRaceMenuButtonClicked OnChoice;

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;

private:
	FText Title;
	FText Message;
	TArray<FText> Answers;
};

/** Main menu: Single Race, Adventure Mode, Options, Exit Game. */
UCLASS()
class COSMICHOTSHOTSGAME_API UMainMenuWidget : public URaceScreenWidget
{
	GENERATED_BODY()

public:
	/** Opens the Single Race setup on top of the menu (the Single Race button, and "Change setup" after a race). */
	void OpenRaceSetup();

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;

private:
	void HandleExitChoice(int32 AnswerIndex);
};

/**
 * Single Race setup: players, rivals, laps, AI difficulty, item boxes. "Next" writes the choices into the
 * flow subsystem's Single Race setup and goes on to the character select, then the track select.
 * The screen starts from the last setup, so "Change setup" after a race shows the previous choices.
 */
UCLASS()
class COSMICHOTSHOTSGAME_API URaceSetupWidget : public URaceScreenWidget
{
	GENERATED_BODY()

public:
	/**
	 * The accept button of a gamepad was pressed (seen before any widget, on every gamepad). GamepadIndex 0 = the
	 * first gamepad. Returns true when the press was a player's "I am here" and must not reach the menu.
	 */
	bool HandleGamepadJoinPress(int32 GamepadIndex);

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;
	virtual void HandleOptionChanged(int32 ButtonIndex, int32 Value) override;
	virtual void HandleScreenShown() override;
	virtual void NativeDestruct() override;

private:
	int32 GetNumPlayers() const;
	bool IsKeyboardForPlayerOne() const;

	/** Players 2..N have all pressed the accept button on their gamepad. */
	bool HaveAllPlayersJoined() const;

	/** The rivals row offers 0 .. (grid size - humans); the lines of players 2..4 say who still has to join. */
	void RefreshPlayers();

	/** Watches every gamepad while the screen is up (Slate input pre-processor). */
	TSharedPtr<class FRaceJoinInputProcessor> JoinProcessor;

	/** Per player index: has joined. Player 1 runs the menu and is always in. */
	TArray<bool> JoinedPlayers;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UTextBlock>> JoinLines;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> HintLine;

	// Button indices of the option rows.
	int32 PlayersRow = INDEX_NONE;
	int32 PlayerOneDeviceRow = INDEX_NONE;
	int32 RivalsRow = INDEX_NONE;
	int32 LapsRow = INDEX_NONE;
	int32 DifficultyRow = INDEX_NONE;
	int32 ItemBoxesRow = INDEX_NONE;
	int32 RaceTypeRow = INDEX_NONE;
	int32 NextButton = INDEX_NONE;
};

/** Options: the list of option groups. Opened from the main menu and from the pause menu. */
UCLASS()
class COSMICHOTSHOTSGAME_API UOptionsWidget : public URaceScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;
};

/**
 * Options > Camera: base FOV (a stepped slider with the presets Close / Normal / Wide on it), camera shake
 * and speed lines. Every change goes to the player's settings at once: saved, and shown on the running
 * race when the screen was opened from the pause menu.
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UCameraOptionsWidget : public URaceScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;
	virtual void HandleOptionChanged(int32 ButtonIndex, int32 Value) override;

private:
	/** FOV of every position of the slider, in degrees. */
	TArray<float> FovValues;

	int32 FovRow = INDEX_NONE;
	int32 ShakeRow = INDEX_NONE;
	int32 SpeedLinesRow = INDEX_NONE;
};

/**
 * Options > Debug (TEMPORARY, for testing; not in shipping builds): switches for what is being tested, each
 * one a console variable the next race reads when it starts (Malware race, test zones, a forced item,
 * passives, character stats, AI helpers). They last until the game is closed and are not saved.
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UDebugOptionsWidget : public URaceScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;
	virtual void HandleOptionChanged(int32 ButtonIndex, int32 Value) override;
};

/**
 * Options > HUD: one On / Off row per HUD element (EHudElement), all on by default. These toggles are
 * independent of the show / hide HUD button: an element is drawn only when both allow it.
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UHudOptionsWidget : public URaceScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;
	virtual void HandleOptionChanged(int32 ButtonIndex, int32 Value) override;
};

/**
 * Options > Graphics: overall quality, render resolution, window mode, VSync and frame rate limit, plus
 * "auto detect" (Unreal's hardware benchmark picks the quality). Every change is used and saved at once, so
 * opened from the pause menu the race behind shows it. These options belong to the machine, not to a player.
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UGraphicsOptionsWidget : public URaceScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;
	virtual void HandleOptionChanged(int32 ButtonIndex, int32 Value) override;

private:
	/** The quality row's values: the four levels, and "Custom" while the saved quality groups differ. */
	TArray<FText> MakeQualityValues(bool bWithCustom) const;

	/** Reads every row and hands the result to the graphics options. */
	void ApplyRows();

	/** Resolution scale (percent) of every position of its row. */
	TArray<float> ResolutionValues;

	int32 QualityRow = INDEX_NONE;
	int32 ResolutionRow = INDEX_NONE;
	int32 WindowModeRow = INDEX_NONE;
	int32 VSyncRow = INDEX_NONE;
	int32 FrameLimitRow = INDEX_NONE;
	int32 AutoButton = INDEX_NONE;
};

/**
 * Options > Controls: which device's bindings to look at and change (gamepad, or keyboard), and "reset
 * everything": all of this player's bindings back to the defaults, after a confirmation.
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UControlsOptionsWidget : public URaceScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;
	virtual void HandleScreenShown() override;

private:
	void HandleResetChoice(int32 AnswerIndex);

	/** The device buttons say how many bindings are changed. */
	void RefreshButtons();
};

/**
 * Options > Controls > Gamepad / Keyboard: every binding of that device, grouped by where it is used (driving,
 * system, on foot), with the button or key the player has it on. The list comes from the input mapping contexts,
 * so a new action or binding in the assets shows up here by itself.
 *
 * Changing one: accept on its row, then press the new button or key (of the same device). Escape or the
 * gamepad's View / Share button cancels. The change is the owning player's own, saved with their settings and
 * used at once. A binding that differs from its default is marked. Stick and mouse axes are listed but fixed.
 *
 * Conflicts: when the new button already does something else in the same situation (driving bindings clash with
 * driving and system bindings, on-foot bindings with on-foot and system ones), the player chooses to swap the
 * two or to leave everything as it was. Nothing can be left without a button from here: a binding only ever
 * changes to another button, and the two cancel buttons cannot be given away, so pause always stays reachable.
 */
UCLASS()
class COSMICHOTSHOTSGAME_API UControlsBindingsWidget : public URaceScreenWidget
{
	GENERATED_BODY()

public:
	UControlsBindingsWidget();

	/** Call before the screen is shown: true = the gamepad's bindings, false = the keyboard's. */
	void SetGamepad(bool bInGamepad) { bGamepad = bInGamepad; }

	/**
	 * A key went down while the screen waits for the new button of a binding (seen before any widget).
	 * Returns true when the screen took the press, which is always while it is waiting.
	 */
	bool HandleListenKey(const FKey& Key);

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;
	virtual void HandleScreenShown() override;
	virtual void NativeDestruct() override;

private:
	/** The answer to "this button is in use": swap the two bindings, or change nothing. */
	void HandleConflictChoice(int32 AnswerIndex);

	/** The answer to "reset this device's bindings?". */
	void HandleResetChoice(int32 AnswerIndex);

	int32 ResetButton = INDEX_NONE;

	// What the conflict dialog is about: the row being changed, its new key, and the binding that has that key now.
	int32 PendingRow = INDEX_NONE;
	FKey PendingKey;
	FName PendingConflict;

	/** One group: its name, then a row per binding of the mapping context that belongs to this screen's device. */
	void AddBindingGroup(const FText& GroupName, const class UInputMappingContext* MappingContext);

	/** Writes a row's label: action, key, the "changed" mark, or the prompt while the screen waits for its new key. */
	void RefreshRow(int32 RowIndex);

	void StopListening();

	/** A binding with a button of its own on this screen. */
	struct FBindingRow
	{
		int32 ButtonIndex = INDEX_NONE;
		FName BindingName;
		FText ActionName;
		/** The default is an analog trigger: a trigger pressed for it is bound as the analog axis again. */
		bool bAnalogTrigger = false;
	};
	TArray<FBindingRow> Rows;

	/** Row waiting for its new key, INDEX_NONE = none. */
	int32 ListeningRow = INDEX_NONE;

	/** Takes every key press while a row is waiting (Slate input pre-processor). */
	TSharedPtr<class FBindingListenInputProcessor> ListenProcessor;

	int32 BackButton = INDEX_NONE;
	bool bGamepad = true;
};

/** Pause menu of a race: Resume, Options, Restart, Main menu. The game is paused while it is open. */
UCLASS()
class COSMICHOTSHOTSGAME_API UPauseMenuWidget : public URaceScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;
	virtual bool HandleBackOnRoot() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void Resume();
	void HandleMainMenuChoice(int32 AnswerIndex);
};

/** Track select: one button per track of the project; picking one starts the race. */
UCLASS()
class COSMICHOTSHOTSGAME_API UTrackSelectWidget : public URaceScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildScreen() override;
	virtual void HandleButton(int32 ButtonIndex) override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<const UTrackDefinition>> Tracks;
};
