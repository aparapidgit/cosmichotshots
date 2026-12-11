#include "UI/MenuScreens.h"

#include "CosmicHotshotsGame.h"
#include "AI/AIDifficultyData.h"
#include "Camera/CameraTuningData.h"
#include "Input/DrivingInputConfig.h"
#include "Input/OnFootInputConfig.h"
#include "Input/SystemInputConfig.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "PlayerMappableKeySettings.h"
#include "Player/GraphicsOptions.h"
#include "Player/PlayerSettingsSubsystem.h"
#include "UI/AdventureScreens.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Components/TextBlock.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/GameFlowSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "MenuScreens"

namespace
{
	// Buttons of the main menu, top to bottom.
	constexpr int32 MainMenuSingleRaceButton = 0;
	constexpr int32 MainMenuAdventureButton = 1;
	constexpr int32 MainMenuOptionsButton = 2;
	constexpr int32 MainMenuExitButton = 3;

	// Answers of the exit confirmation. "Cancel" comes first and has the focus.
	constexpr int32 ExitDialogCancelAnswer = 0;
	constexpr int32 ExitDialogExitAnswer = 1;

	// Buttons of the Options screen.
	constexpr int32 OptionsCameraButton = 0;
	constexpr int32 OptionsHudButton = 1;
	constexpr int32 OptionsControlsButton = 2;
	constexpr int32 OptionsGraphicsButton = 3;
	// Only in builds that have the test helpers (not shipping).
	constexpr int32 OptionsDebugButton = 4;

	// Options > Debug: one row = one console variable and the values the row steps through.
	struct FDebugOptionValue
	{
		const TCHAR* Label;
		/** What the console variable is set to. */
		const TCHAR* Value;
	};
	struct FDebugOptionRow
	{
		const TCHAR* Label;
		const TCHAR* CVar;
		TArray<FDebugOptionValue> Values;
	};
	// One zone of every type along the lap (type @ metres along the track : metres to the right), for ch.Test.SpawnZones.
	const TCHAR* DebugTestZones = TEXT("TurboHub@300:0/EnergyDock@550:-4/DustVortex@800:3/ArrowsPad@1050:0/Magnetonium@1300:6/SpectralTower@1550:0/GravityAbyss@1800:-4/WarpGate@2050:0/MeteorCluster@2300:0");
	const TArray<FDebugOptionRow>& GetDebugOptionRows()
	{
		static const TArray<FDebugOptionValue> OffOn = { { TEXT("Off"), TEXT("0") }, { TEXT("On"), TEXT("1") } };
		static const TArray<FDebugOptionRow> Rows = {
			{ TEXT("Malware in every race"), TEXT("ch.Race.Malware"), OffOn },
			{ TEXT("AI reacts to the Malware"), TEXT("ch.AI.MalwareAwareness"), OffOn },
			{ TEXT("Test zones on the track"), TEXT("ch.Test.SpawnZones"), { { TEXT("Off"), TEXT("") }, { TEXT("On"), DebugTestZones } } },
			{ TEXT("Zone outlines"), TEXT("ch.Debug.Zones"), OffOn },
			{ TEXT("Item from every box"), TEXT("ch.Item.Force"), {
				{ TEXT("Loot table"), TEXT("") }, { TEXT("Jet Boost"), TEXT("JetBoost") }, { TEXT("Energy Core"), TEXT("EnergyCell") },
				{ TEXT("Shield"), TEXT("Shield") }, { TEXT("Laser Pulse"), TEXT("LaserPulse") }, { TEXT("Mine"), TEXT("Mine") },
				{ TEXT("Wallmesh"), TEXT("Wallmesh") }, { TEXT("Buzznuka"), TEXT("Buzznuka") },
				{ TEXT("Dark Stratus"), TEXT("DarkStratus") }, { TEXT("Timeless Speed"), TEXT("TimelessSpeed") } } },
			{ TEXT("AI sees mines and Wallmesh"), TEXT("ch.AI.TrapAwareness"), OffOn },
			{ TEXT("Passives"), TEXT("ch.Passives.Enabled"), OffOn },
			{ TEXT("Character stats"), TEXT("ch.Stats.Enabled"), OffOn },
			{ TEXT("AI rubber banding"), TEXT("ch.AI.RubberBanding"), OffOn },
			{ TEXT("AI driving styles"), TEXT("ch.AI.Styles"), OffOn },
			{ TEXT("AI styles handed out at random"), TEXT("ch.AI.RandomStyles"), OffOn },
		};
		return Rows;
	}

	// Options > Graphics. Frame rate limits offered (0 = no limit) and the step of the resolution row (percent).
	constexpr int32 GraphicsFrameLimits[] = { 0, 30, 60, 90, 120, 144 };
	constexpr float GraphicsResolutionStep = 5.f;
	/** Position of "Custom" on the quality row, after the real levels. */
	constexpr int32 GraphicsCustomQualityValue = CosmicHotshots::Graphics::NumQualityLevels;
	// The window mode row's values are these, in this order.
	constexpr EWindowMode::Type GraphicsWindowModes[] = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };

	// Answers of the "this button is in use" dialog. "Swap" comes first and has the focus.
	constexpr int32 ConflictSwapAnswer = 0;

	/** A trigger is one button whether it is read as a button or as an analog axis. */
	FKey ToPhysicalButton(const FKey& Key)
	{
		return Key == EKeys::Gamepad_LeftTriggerAxis ? EKeys::Gamepad_LeftTrigger : Key == EKeys::Gamepad_RightTriggerAxis ? EKeys::Gamepad_RightTrigger : Key;
	}

	bool IsSameButton(const FKey& A, const FKey& B)
	{
		return A.IsValid() && ToPhysicalButton(A) == ToPhysicalButton(B);
	}

	/**
	 * Can two bindings be live at the same moment? Their names start with the context ("Driving.", "System.",
	 * "OnFoot."): the system context is used with both others, driving and on foot never together.
	 */
	bool AreUsedTogether(FName BindingA, FName BindingB)
	{
		FString ContextA;
		FString ContextB;
		BindingA.ToString().Split(TEXT("."), &ContextA, nullptr);
		BindingB.ToString().Split(TEXT("."), &ContextB, nullptr);
		static const FString SystemContext(TEXT("System"));
		return ContextA == ContextB || ContextA == SystemContext || ContextB == SystemContext;
	}

	// Buttons of the Controls screen.
	constexpr int32 ControlsGamepadButton = 0;
	constexpr int32 ControlsKeyboardButton = 1;
	constexpr int32 ControlsResetAllButton = 2;

	// Answers of the "reset the bindings?" confirmations. "Cancel" comes first and has the focus.
	constexpr int32 ResetDialogCancelAnswer = 0;
	constexpr int32 ResetDialogResetAnswer = 1;

	/** Input action assets are named "IA_<Action>": the overview shows the part after this prefix. */
	const TCHAR* const InputActionNamePrefix = TEXT("IA_");

	const FLinearColor ControlsGroupColour(1.f, 0.85f, 0.2f, 1.f);
	const FLinearColor ControlsNoteColour(0.7f, 0.7f, 0.7f, 1.f);

	/** Names of the bindings of the pause action start with this (Scripts/create_remap_assets.py). */
	const TCHAR* const PauseBindingPrefix = TEXT("System.Pause.");

	// Buttons of the pause menu, top to bottom.
	constexpr int32 PauseResumeButton = 0;
	constexpr int32 PauseOptionsButton = 1;
	constexpr int32 PauseRestartButton = 2;
	constexpr int32 PauseMainMenuButton = 3;

	// Answers of the "leave the race" confirmation. "Cancel" comes first and has the focus.
	constexpr int32 LeaveDialogCancelAnswer = 0;
	constexpr int32 LeaveDialogLeaveAnswer = 1;

	/** Two FOV values closer than this (degrees) are the same position of the FOV slider. */
	constexpr float FovMatchTolerance = 0.5f;

	// Values of the "Player 1 drives with" row.
	constexpr int32 PlayerOneGamepadValue = 0;
	constexpr int32 PlayerOneKeyboardValue = 1;

	const FLinearColor JoinWaitingColour(1.f, 0.85f, 0.2f, 1.f);
	const FLinearColor JoinReadyColour(0.4f, 1.f, 0.4f, 1.f);

	TArray<FText> MakeRivalValues(int32 NumHumans)
	{
		TArray<FText> Values;
		for (int32 Rivals = 0; Rivals <= UCosmicHotshotsSettings::MaxGridSize - NumHumans; ++Rivals)
		{
			Values.Add(FText::AsNumber(Rivals));
		}
		return Values;
	}
}

/**
 * Sees the accept button of every gamepad while the race setup is up, before Slate hands the press to a widget:
 * a gamepad that is not player 1's has no focus in the menu, so its presses would otherwise go nowhere.
 */
class FRaceJoinInputProcessor : public IInputProcessor
{
public:
	explicit FRaceJoinInputProcessor(URaceSetupWidget* InScreen) : Screen(InScreen) {}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		URaceSetupWidget* SetupScreen = Screen.Get();
		if (!SetupScreen || !SetupScreen->IsInViewport() || InKeyEvent.IsRepeat() || InKeyEvent.GetKey() != EKeys::Gamepad_FaceButton_Bottom)
		{
			return false;
		}
		// Gamepad N reports as input user N.
		return SetupScreen->HandleGamepadJoinPress(InKeyEvent.GetUserIndex());
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("RaceJoin"); }

private:
	TWeakObjectPtr<URaceSetupWidget> Screen;
};

// --- UMenuDialogWidget

void UMenuDialogWidget::Setup(const FText& InTitle, const FText& InMessage, const TArray<FText>& InAnswers, int32 InInitialFocus)
{
	Title = InTitle;
	Message = InMessage;
	Answers = InAnswers;
	InitialFocusButton = InInitialFocus;
}

void UMenuDialogWidget::BuildScreen()
{
	AddTitle(Title);
	if (!Message.IsEmpty())
	{
		AddLine(Message);
	}
	for (const FText& Answer : Answers)
	{
		AddButton(Answer);
	}
}

void UMenuDialogWidget::HandleButton(int32 ButtonIndex)
{
	// Back to the screen below first, so the answer can open the next screen from there (or quit).
	GoBack();
	OnChoice.Broadcast(ButtonIndex);
}

// --- UMainMenuWidget

void UMainMenuWidget::BuildScreen()
{
	AddTitle(LOCTEXT("MainMenuTitle", "COSMIC HOTSHOTS"));
	AddButton(LOCTEXT("SingleRace", "Single Race"));
	AddButton(LOCTEXT("AdventureMode", "Adventure Mode"));
	AddButton(LOCTEXT("Options", "Options"));
	AddButton(LOCTEXT("ExitGame", "Exit Game"));
}

void UMainMenuWidget::HandleButton(int32 ButtonIndex)
{
	switch (ButtonIndex)
	{
	case MainMenuSingleRaceButton:
		OpenRaceSetup();
		break;

	case MainMenuAdventureButton:
		OpenChildScreen(CreateScreen<UAdventureMenuWidget>());
		break;

	case MainMenuOptionsButton:
		OpenChildScreen(CreateScreen<UOptionsWidget>());
		break;

	case MainMenuExitButton:
	{
		UMenuDialogWidget* Dialog = CreateScreen<UMenuDialogWidget>();
		Dialog->Setup(LOCTEXT("ExitTitle", "EXIT GAME"), LOCTEXT("ExitMessage", "Exit the game?"),
			{ LOCTEXT("ExitCancel", "Cancel"), LOCTEXT("ExitConfirm", "Exit game") }, ExitDialogCancelAnswer);
		Dialog->OnChoice.AddUObject(this, &UMainMenuWidget::HandleExitChoice);
		OpenChildScreen(Dialog);
		break;
	}

	default:
		break;
	}
}

void UMainMenuWidget::OpenRaceSetup()
{
	OpenChildScreen(CreateScreen<URaceSetupWidget>());
}

void UMainMenuWidget::HandleExitChoice(int32 AnswerIndex)
{
	if (AnswerIndex == ExitDialogExitAnswer)
	{
		UE_LOG(LogCosmicRace, Log, TEXT("FLOW main menu: exit game"));
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, /*bIgnorePlatformRestrictions=*/false);
	}
}

// --- URaceSetupWidget

void URaceSetupWidget::BuildScreen()
{
	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();
	UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this);
	const FRaceSessionConfig Setup = Flow ? Flow->EditSingleRaceSetup() : FRaceSessionConfig();

	AddTitle(LOCTEXT("SetupTitle", "SINGLE RACE"));

	// Local multiplayer: 1 to 4 humans on one screen (split-screen). Row value = humans - 1.
	const int32 SetupHumans = FMath::Clamp(Setup.HumanCharacters.Num(), 1, UCosmicHotshotsSettings::MaxLocalPlayers);
	TArray<FText> PlayerValues;
	for (int32 Players = 1; Players <= UCosmicHotshotsSettings::MaxLocalPlayers; ++Players)
	{
		PlayerValues.Add(FText::AsNumber(Players));
	}
	PlayersRow = AddOptionRow(LOCTEXT("SetupPlayers", "Players"), PlayerValues, SetupHumans - 1);

	// Who gets which gamepad: gamepad N is player N, or player 1 takes the keyboard and the gamepads start at player 2.
	PlayerOneDeviceRow = AddOptionRow(LOCTEXT("SetupPlayerOneDevice", "Player 1 drives with"),
		{ LOCTEXT("SetupPlayerOneGamepad", "Gamepad 1"), LOCTEXT("SetupPlayerOneKeyboard", "Keyboard") },
		Setup.bKeyboardForPlayerOne ? PlayerOneKeyboardValue : PlayerOneGamepadValue);

	// One line per possible extra player: who still has to press the accept button on their gamepad.
	JoinedPlayers.Init(false, UCosmicHotshotsSettings::MaxLocalPlayers);
	JoinLines.Reset();
	for (int32 PlayerIndex = 1; PlayerIndex < UCosmicHotshotsSettings::MaxLocalPlayers; ++PlayerIndex)
	{
		JoinLines.Add(AddLine(FText::GetEmpty()));
	}

	RivalsRow = AddOptionRow(LOCTEXT("SetupRivals", "Rivals"), MakeRivalValues(SetupHumans), Setup.NumAIOpponents);

	// Value 0 = the track's own lap count, value N = N laps (the same meaning as FRaceSessionConfig::NumLaps).
	TArray<FText> LapValues;
	LapValues.Add(LOCTEXT("SetupLapsDefault", "Track default"));
	for (int32 Laps = 1; Laps <= UCosmicHotshotsSettings::MaxSetupLaps; ++Laps)
	{
		LapValues.Add(FText::AsNumber(Laps));
	}
	LapsRow = AddOptionRow(LOCTEXT("SetupLaps", "Laps"), LapValues, Setup.NumLaps);

	TArray<FText> DifficultyValues;
	for (int32 Index = 0; Index < Settings->AIDifficulties.Num(); ++Index)
	{
		const UAIDifficultyData* Difficulty = Settings->AIDifficulties[Index].LoadSynchronous();
		DifficultyValues.Add(Difficulty && !Difficulty->DisplayName.IsEmpty() ? Difficulty->DisplayName
			: FText::Format(LOCTEXT("SetupDifficultyFallback", "Level {0}"), FText::AsNumber(Index + 1)));
	}
	if (DifficultyValues.IsEmpty())
	{
		DifficultyValues.Add(LOCTEXT("SetupDifficultyDefault", "Default"));
	}
	DifficultyRow = AddOptionRow(LOCTEXT("SetupDifficulty", "AI difficulty"), DifficultyValues,
		Setup.AIDifficulty >= 0 ? Setup.AIDifficulty : Settings->DefaultAIDifficulty);

	// Value 0 = off, 1 = on.
	ItemBoxesRow = AddOptionRow(LOCTEXT("SetupItemBoxes", "Item boxes"), { LOCTEXT("SetupOff", "Off"), LOCTEXT("SetupOn", "On") }, Setup.bItemBoxes ? 1 : 0);

	// Value = ERaceType.
	RaceTypeRow = AddOptionRow(LOCTEXT("SetupRaceType", "Race type"), { LOCTEXT("SetupTypeStandard", "Standard"), LOCTEXT("SetupTypeMalware", "Malware") },
		static_cast<int32>(Setup.RaceType));

	AddButton(LOCTEXT("SetupNext", "Next"));
	NextButton = RaceTypeRow + 1;
	HintLine = AddLine(FText::GetEmpty(), JoinWaitingColour);
	InitialFocusButton = RivalsRow;
	RefreshPlayers();
}

int32 URaceSetupWidget::GetNumPlayers() const
{
	return GetOptionValue(PlayersRow) + 1;
}

bool URaceSetupWidget::IsKeyboardForPlayerOne() const
{
	return GetOptionValue(PlayerOneDeviceRow) == PlayerOneKeyboardValue;
}

bool URaceSetupWidget::HaveAllPlayersJoined() const
{
	for (int32 PlayerIndex = 1; PlayerIndex < GetNumPlayers(); ++PlayerIndex)
	{
		if (!JoinedPlayers.IsValidIndex(PlayerIndex) || !JoinedPlayers[PlayerIndex])
		{
			return false;
		}
	}
	return true;
}

void URaceSetupWidget::RefreshPlayers()
{
	const int32 NumPlayers = GetNumPlayers();
	SetOptionRowValues(RivalsRow, MakeRivalValues(NumPlayers), GetOptionValue(RivalsRow));

	// Player P (1-based) drives gamepad P, or gamepad P-1 when player 1 has the keyboard.
	const int32 GamepadOffset = IsKeyboardForPlayerOne() ? 0 : 1;
	for (int32 PlayerIndex = 1; PlayerIndex < UCosmicHotshotsSettings::MaxLocalPlayers; ++PlayerIndex)
	{
		UTextBlock* Line = JoinLines.IsValidIndex(PlayerIndex - 1) ? JoinLines[PlayerIndex - 1].Get() : nullptr;
		if (!Line)
		{
			continue;
		}
		if (PlayerIndex >= NumPlayers)
		{
			Line->SetText(FText::GetEmpty());
			continue;
		}
		const bool bJoined = JoinedPlayers[PlayerIndex];
		Line->SetText(bJoined
			? FText::Format(LOCTEXT("SetupJoined", "Player {0}: ready  (gamepad {1})"), FText::AsNumber(PlayerIndex + 1), FText::AsNumber(PlayerIndex + GamepadOffset))
			: FText::Format(LOCTEXT("SetupJoinPrompt", "Player {0}: press A / Cross on gamepad {1}"), FText::AsNumber(PlayerIndex + 1), FText::AsNumber(PlayerIndex + GamepadOffset)));
		Line->SetColorAndOpacity(FSlateColor(bJoined ? JoinReadyColour : JoinWaitingColour));
	}
	if (HintLine && HaveAllPlayersJoined())
	{
		HintLine->SetText(FText::GetEmpty());
	}
}

void URaceSetupWidget::HandleOptionChanged(int32 ButtonIndex, int32 Value)
{
	if (ButtonIndex == PlayerOneDeviceRow)
	{
		// Other gamepads belong to other players now: everybody joins again.
		JoinedPlayers.Init(false, UCosmicHotshotsSettings::MaxLocalPlayers);
	}
	if (ButtonIndex == PlayersRow || ButtonIndex == PlayerOneDeviceRow)
	{
		RefreshPlayers();
	}
}

bool URaceSetupWidget::HandleGamepadJoinPress(int32 GamepadIndex)
{
	const int32 PlayerIndex = GamepadIndex + (IsKeyboardForPlayerOne() ? 1 : 0);
	if (PlayerIndex < 1 || PlayerIndex >= GetNumPlayers() || !JoinedPlayers.IsValidIndex(PlayerIndex))
	{
		// Player 1's gamepad (it runs the menu), or a gamepad nobody plays with.
		return false;
	}
	if (!JoinedPlayers[PlayerIndex])
	{
		JoinedPlayers[PlayerIndex] = true;
		UE_LOG(LogCosmicRace, Log, TEXT("FLOW race setup: player %d joined on gamepad %d"), PlayerIndex + 1, GamepadIndex + 1);
		RefreshPlayers();
	}
	// Another player's button never clicks the menu, joined already or not.
	return true;
}

void URaceSetupWidget::HandleScreenShown()
{
	Super::HandleScreenShown();
	if (!JoinProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		JoinProcessor = MakeShared<FRaceJoinInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(JoinProcessor);
	}
}

void URaceSetupWidget::NativeDestruct()
{
	// Off the viewport (a child screen opened, or the menu was left): the gamepads are the menu's again.
	if (JoinProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(JoinProcessor);
	}
	JoinProcessor.Reset();
	Super::NativeDestruct();
}

void URaceSetupWidget::HandleButton(int32 ButtonIndex)
{
	UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this);
	if (ButtonIndex != NextButton || !Flow)
	{
		return;
	}

	if (!HaveAllPlayersJoined())
	{
		// Nobody starts a race for a player who has no gamepad in their hands.
		if (HintLine)
		{
			HintLine->SetText(LOCTEXT("SetupJoinHint", "Every player has to join first (or lower Players)."));
		}
		return;
	}

	FRaceSessionConfig& Setup = Flow->EditSingleRaceSetup();
	// Players who were in the last setup keep their character; new ones start without one.
	Setup.HumanCharacters.SetNum(GetNumPlayers());
	Setup.bKeyboardForPlayerOne = IsKeyboardForPlayerOne();
	Setup.NumAIOpponents = GetOptionValue(RivalsRow);
	Setup.NumLaps = GetOptionValue(LapsRow);
	Setup.AIDifficulty = GetOptionValue(DifficultyRow);
	Setup.bItemBoxes = GetOptionValue(ItemBoxesRow) != 0;
	Setup.RaceType = GetOptionValue(RaceTypeRow) == static_cast<int32>(ERaceType::Malware) ? ERaceType::Malware : ERaceType::Standard;

	UCharacterSelectWidget* CharacterSelect = CreateScreen<UCharacterSelectWidget>();
	CharacterSelect->SetPartOfRaceSetup(true);
	CharacterSelect->SetMenuPlayer(GetNumPlayers() > 1 ? 0 : MenuPlayerNone);
	OpenChildScreen(CharacterSelect);
}

// --- UOptionsWidget

void UOptionsWidget::BuildScreen()
{
	AddTitle(LOCTEXT("OptionsTitle", "OPTIONS"));
	AddButton(LOCTEXT("OptionsCamera", "Camera"));
	AddButton(LOCTEXT("OptionsHud", "HUD"));
	AddButton(LOCTEXT("OptionsControls", "Controls"));
	AddButton(LOCTEXT("OptionsGraphics", "Graphics"));
#if !UE_BUILD_SHIPPING
	AddButton(LOCTEXT("OptionsDebug", "Debug (temporary)"));
#endif
	AddButton(LOCTEXT("OptionsBack", "Back"));
}

void UOptionsWidget::HandleButton(int32 ButtonIndex)
{
	if (ButtonIndex == OptionsCameraButton)
	{
		OpenChildScreen(CreateScreen<UCameraOptionsWidget>());
	}
	else if (ButtonIndex == OptionsHudButton)
	{
		OpenChildScreen(CreateScreen<UHudOptionsWidget>());
	}
	else if (ButtonIndex == OptionsControlsButton)
	{
		OpenChildScreen(CreateScreen<UControlsOptionsWidget>());
	}
	else if (ButtonIndex == OptionsGraphicsButton)
	{
		OpenChildScreen(CreateScreen<UGraphicsOptionsWidget>());
	}
#if !UE_BUILD_SHIPPING
	else if (ButtonIndex == OptionsDebugButton)
	{
		OpenChildScreen(CreateScreen<UDebugOptionsWidget>());
	}
#endif
	else
	{
		GoBack();
	}
}

// --- UDebugOptionsWidget

void UDebugOptionsWidget::BuildScreen()
{
	AddTitle(LOCTEXT("DebugTitle", "DEBUG (TEMPORARY)"));

	// One row per entry of the table: the row's button index is the entry's index. The value shown is the one
	// the console variable has now (the first value when it has something else).
	for (const FDebugOptionRow& Row : GetDebugOptionRows())
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Row.CVar);
		const FString Current = Variable ? Variable->GetString() : FString();
		TArray<FText> Texts;
		int32 Selected = 0;
		for (int32 Index = 0; Index < Row.Values.Num(); ++Index)
		{
			Texts.Add(FText::FromString(Row.Values[Index].Label));
			if (Current == Row.Values[Index].Value)
			{
				Selected = Index;
			}
		}
		AddOptionRow(FText::FromString(Row.Label), Texts, Selected);
	}

	AddLine(LOCTEXT("DebugHint", "For testing. Each switch counts from the next race on and lasts until the game is closed."), FLinearColor(0.7f, 0.7f, 0.7f, 1.f));
	AddButton(LOCTEXT("DebugBack", "Back"));
}

void UDebugOptionsWidget::HandleOptionChanged(int32 ButtonIndex, int32 Value)
{
	const TArray<FDebugOptionRow>& Rows = GetDebugOptionRows();
	if (!Rows.IsValidIndex(ButtonIndex) || !Rows[ButtonIndex].Values.IsValidIndex(Value))
	{
		return;
	}
	if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Rows[ButtonIndex].CVar))
	{
		Variable->Set(Rows[ButtonIndex].Values[Value].Value, ECVF_SetByConsole);
		UE_LOG(LogCosmicRace, Log, TEXT("DEBUG_OPTION %s = \"%s\""), Rows[ButtonIndex].CVar, Rows[ButtonIndex].Values[Value].Value);
	}
}

void UDebugOptionsWidget::HandleButton(int32 ButtonIndex)
{
	// The only plain button is Back.
	GoBack();
}

// --- UCameraOptionsWidget

void UCameraOptionsWidget::BuildScreen()
{
	AddTitle(LOCTEXT("CameraTitle", "CAMERA"));

	UPlayerSettingsSubsystem* Settings = UPlayerSettingsSubsystem::Get(GetOwningPlayer());
	const UCameraTuningData* Tuning = UPlayerSettingsSubsystem::GetCameraTuning();
	const FPlayerSettingsData Current = Settings ? Settings->GetSettings() : FPlayerSettingsData();
	const float CurrentFov = Settings ? Settings->GetBaseFov() : Tuning->FovNormal;

	// The slider: every step between the limits, plus the three presets wherever they fall.
	FovValues.Reset();
	for (float Fov = Tuning->MinBaseFov; Fov <= Tuning->MaxBaseFov + UE_KINDA_SMALL_NUMBER; Fov += FMath::Max(Tuning->FovOptionStep, 1.f))
	{
		FovValues.Add(Fov);
	}
	for (const float Preset : { Tuning->FovClose, Tuning->FovNormal, Tuning->FovWide })
	{
		if (Preset >= Tuning->MinBaseFov && Preset <= Tuning->MaxBaseFov && !FovValues.ContainsByPredicate([Preset](float Fov) { return FMath::IsNearlyEqual(Fov, Preset, FovMatchTolerance); }))
		{
			FovValues.Add(Preset);
		}
	}
	FovValues.Sort();

	TArray<FText> FovTexts;
	int32 CurrentFovIndex = 0;
	for (int32 Index = 0; Index < FovValues.Num(); ++Index)
	{
		const float Fov = FovValues[Index];
		const FText Degrees = FText::AsNumber(FMath::RoundToInt32(Fov));
		const FText PresetName = FMath::IsNearlyEqual(Fov, Tuning->FovClose, FovMatchTolerance) ? LOCTEXT("FovClose", "Close")
			: FMath::IsNearlyEqual(Fov, Tuning->FovNormal, FovMatchTolerance) ? LOCTEXT("FovNormal", "Normal")
			: FMath::IsNearlyEqual(Fov, Tuning->FovWide, FovMatchTolerance) ? LOCTEXT("FovWide", "Wide")
			: FText::GetEmpty();
		FovTexts.Add(PresetName.IsEmpty() ? Degrees : FText::Format(LOCTEXT("FovPreset", "{0}  ({1})"), Degrees, PresetName));

		if (FMath::Abs(Fov - CurrentFov) < FMath::Abs(FovValues[CurrentFovIndex] - CurrentFov))
		{
			CurrentFovIndex = Index;
		}
	}
	FovRow = AddOptionRow(LOCTEXT("CameraFov", "Field of view"), FovTexts, CurrentFovIndex);

	// Row values are the EEffectIntensity values in order.
	const TArray<FText> IntensityTexts = { LOCTEXT("IntensityOff", "Off"), LOCTEXT("IntensityLow", "Low"), LOCTEXT("IntensityNormal", "Normal") };
	ShakeRow = AddOptionRow(LOCTEXT("CameraShake", "Camera shake"), IntensityTexts, static_cast<int32>(Current.CameraShake));
	SpeedLinesRow = AddOptionRow(LOCTEXT("CameraSpeedLines", "Speed lines"), IntensityTexts, static_cast<int32>(Current.SpeedLines));

	AddButton(LOCTEXT("CameraBack", "Back"));
}

void UCameraOptionsWidget::HandleOptionChanged(int32 ButtonIndex, int32 Value)
{
	UPlayerSettingsSubsystem* Settings = UPlayerSettingsSubsystem::Get(GetOwningPlayer());
	if (!Settings)
	{
		return;
	}

	if (ButtonIndex == FovRow && FovValues.IsValidIndex(Value))
	{
		Settings->SetBaseFov(FovValues[Value]);
	}
	else if (ButtonIndex == ShakeRow)
	{
		Settings->SetCameraShake(static_cast<EEffectIntensity>(Value));
	}
	else if (ButtonIndex == SpeedLinesRow)
	{
		Settings->SetSpeedLines(static_cast<EEffectIntensity>(Value));
	}
}

void UCameraOptionsWidget::HandleButton(int32 ButtonIndex)
{
	// The only plain button is Back.
	GoBack();
}

// --- UHudOptionsWidget

void UHudOptionsWidget::BuildScreen()
{
	AddTitle(LOCTEXT("HudTitle", "HUD"));

	// One row per HUD element, in enum order: the row's button index IS the EHudElement value. Value 0 = off, 1 = on.
	UPlayerSettingsSubsystem* Settings = UPlayerSettingsSubsystem::Get(GetOwningPlayer());
	const TArray<FText> OnOffTexts = { LOCTEXT("HudOff", "Off"), LOCTEXT("HudOn", "On") };
	for (int32 Index = 0; Index < static_cast<int32>(EHudElement::Count); ++Index)
	{
		const EHudElement Element = static_cast<EHudElement>(Index);
		AddOptionRow(UPlayerSettingsSubsystem::GetHudElementName(Element), OnOffTexts, !Settings || Settings->IsHudElementEnabled(Element) ? 1 : 0);
	}

	AddLine(LOCTEXT("HudHint", "The show / hide HUD button (D-pad Up, H) hides the whole HUD and does not change these."), FLinearColor(0.7f, 0.7f, 0.7f, 1.f));
	AddButton(LOCTEXT("HudBack", "Back"));
}

void UHudOptionsWidget::HandleOptionChanged(int32 ButtonIndex, int32 Value)
{
	UPlayerSettingsSubsystem* Settings = UPlayerSettingsSubsystem::Get(GetOwningPlayer());
	if (Settings && ButtonIndex >= 0 && ButtonIndex < static_cast<int32>(EHudElement::Count))
	{
		Settings->SetHudElementEnabled(static_cast<EHudElement>(ButtonIndex), Value != 0);
	}
}

void UHudOptionsWidget::HandleButton(int32 ButtonIndex)
{
	// The only plain button is Back.
	GoBack();
}

// --- UGraphicsOptionsWidget

TArray<FText> UGraphicsOptionsWidget::MakeQualityValues(bool bWithCustom) const
{
	TArray<FText> Values = { LOCTEXT("QualityLow", "Low"), LOCTEXT("QualityMedium", "Medium"), LOCTEXT("QualityHigh", "High"), LOCTEXT("QualityEpic", "Epic") };
	if (bWithCustom)
	{
		Values.Add(LOCTEXT("QualityCustom", "Custom"));
	}
	return Values;
}

void UGraphicsOptionsWidget::BuildScreen()
{
	using namespace CosmicHotshots::Graphics;
	const FGraphicsOptions Options = GetOptions();

	AddTitle(LOCTEXT("GraphicsTitle", "GRAPHICS"));

	const bool bCustom = Options.Quality == INDEX_NONE;
	QualityRow = AddOptionRow(LOCTEXT("GraphicsQuality", "Quality"), MakeQualityValues(bCustom), bCustom ? GraphicsCustomQualityValue : Options.Quality);

	// The row's positions: "Auto" (the engine picks by the size of the window) and the fixed percentages; the
	// one in use is Auto, or the percentage nearest to the scale in use.
	ResolutionValues.Reset();
	TArray<FText> ResolutionTexts;
	ResolutionValues.Add(AutoResolutionScale);
	ResolutionTexts.Add(LOCTEXT("GraphicsResolutionAuto", "Auto"));
	const bool bAutoResolution = Options.ResolutionScale <= AutoResolutionScale;
	int32 ResolutionIndex = bAutoResolution ? 0 : INDEX_NONE;
	for (float Scale = MinResolutionScale; Scale <= MaxResolutionScale + UE_KINDA_SMALL_NUMBER; Scale += GraphicsResolutionStep)
	{
		if (!bAutoResolution && (ResolutionIndex == INDEX_NONE || FMath::Abs(Scale - Options.ResolutionScale) < FMath::Abs(ResolutionValues[ResolutionIndex] - Options.ResolutionScale)))
		{
			ResolutionIndex = ResolutionValues.Num();
		}
		ResolutionValues.Add(Scale);
		ResolutionTexts.Add(FText::Format(LOCTEXT("GraphicsPercent", "{0} %"), FText::AsNumber(FMath::RoundToInt32(Scale))));
	}
	ResolutionRow = AddOptionRow(LOCTEXT("GraphicsResolution", "Render resolution"), ResolutionTexts, ResolutionIndex);

	int32 WindowModeIndex = 1;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(GraphicsWindowModes); ++Index)
	{
		if (GraphicsWindowModes[Index] == Options.WindowMode)
		{
			WindowModeIndex = Index;
		}
	}
	WindowModeRow = AddOptionRow(LOCTEXT("GraphicsWindowMode", "Display"),
		{ LOCTEXT("WindowFullscreen", "Fullscreen"), LOCTEXT("WindowBorderless", "Borderless"), LOCTEXT("WindowWindowed", "Window") }, WindowModeIndex);

	// Value 0 = off, 1 = on.
	VSyncRow = AddOptionRow(LOCTEXT("GraphicsVSync", "VSync"), { LOCTEXT("GraphicsOff", "Off"), LOCTEXT("GraphicsOn", "On") }, Options.bVSync ? 1 : 0);

	TArray<FText> LimitTexts;
	int32 LimitIndex = 0;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(GraphicsFrameLimits); ++Index)
	{
		const int32 Limit = GraphicsFrameLimits[Index];
		LimitTexts.Add(Limit == 0 ? LOCTEXT("GraphicsNoLimit", "No limit") : FText::Format(LOCTEXT("GraphicsFps", "{0} FPS"), FText::AsNumber(Limit)));
		if (FMath::Abs(Limit - Options.FrameRateLimit) < FMath::Abs(GraphicsFrameLimits[LimitIndex] - Options.FrameRateLimit))
		{
			LimitIndex = Index;
		}
	}
	FrameLimitRow = AddOptionRow(LOCTEXT("GraphicsFrameLimit", "Frame rate limit"), LimitTexts, LimitIndex);

	AddButton(LOCTEXT("GraphicsAuto", "Auto detect quality"));
	AutoButton = FrameLimitRow + 1;
	AddButton(LOCTEXT("GraphicsBack", "Back"));
	AddLine(LOCTEXT("GraphicsNote", "With several players on one screen the picture is made cheaper on top of these."), ControlsNoteColour);
}

void UGraphicsOptionsWidget::ApplyRows()
{
	FGraphicsOptions Options = CosmicHotshots::Graphics::GetOptions();
	// "Custom" is not a level to choose: on it the quality groups stay as they are.
	const int32 QualityValue = GetOptionValue(QualityRow);
	Options.Quality = QualityValue == GraphicsCustomQualityValue ? INDEX_NONE : QualityValue;
	Options.ResolutionScale = ResolutionValues.IsValidIndex(GetOptionValue(ResolutionRow)) ? ResolutionValues[GetOptionValue(ResolutionRow)] : Options.ResolutionScale;
	Options.WindowMode = GraphicsWindowModes[FMath::Clamp(GetOptionValue(WindowModeRow), 0, static_cast<int32>(UE_ARRAY_COUNT(GraphicsWindowModes)) - 1)];
	Options.bVSync = GetOptionValue(VSyncRow) != 0;
	Options.FrameRateLimit = GraphicsFrameLimits[FMath::Clamp(GetOptionValue(FrameLimitRow), 0, static_cast<int32>(UE_ARRAY_COUNT(GraphicsFrameLimits)) - 1)];
	CosmicHotshots::Graphics::ApplyOptions(this, Options);
}

void UGraphicsOptionsWidget::HandleOptionChanged(int32 ButtonIndex, int32 Value)
{
	ApplyRows();
	// A real level was chosen: "Custom" has nothing left to stand for.
	if (ButtonIndex == QualityRow && Value != GraphicsCustomQualityValue)
	{
		SetOptionRowValues(QualityRow, MakeQualityValues(/*bWithCustom=*/false), Value);
	}
}

void UGraphicsOptionsWidget::HandleButton(int32 ButtonIndex)
{
	if (ButtonIndex == AutoButton)
	{
		const FGraphicsOptions Detected = CosmicHotshots::Graphics::ApplyAutoDetectedQuality(this);
		const bool bCustom = Detected.Quality == INDEX_NONE;
		SetOptionRowValues(QualityRow, MakeQualityValues(bCustom), bCustom ? GraphicsCustomQualityValue : Detected.Quality);
		return;
	}
	GoBack();
}

// --- UControlsOptionsWidget

void UControlsOptionsWidget::BuildScreen()
{
	AddTitle(LOCTEXT("ControlsTitle", "CONTROLS"));
	AddButton(FText::GetEmpty());
	AddButton(FText::GetEmpty());
	AddButton(LOCTEXT("ControlsResetAll", "Reset all to defaults"));
	AddButton(LOCTEXT("ControlsBack", "Back"));
	AddLine(LOCTEXT("ControlsMenus", "Menus:   D-pad or stick to move,  A / Enter to accept,  B / Escape to go back"), ControlsNoteColour);
	RefreshButtons();
}

void UControlsOptionsWidget::RefreshButtons()
{
	UPlayerSettingsSubsystem* PlayerSettings = UPlayerSettingsSubsystem::Get(GetOwningPlayer());
	const int32 GamepadChanged = PlayerSettings ? PlayerSettings->GetNumChangedInputBindings(/*bGamepad=*/true) : 0;
	const int32 KeyboardChanged = PlayerSettings ? PlayerSettings->GetNumChangedInputBindings(/*bGamepad=*/false) : 0;
	SetButtonText(ControlsGamepadButton, GamepadChanged > 0
		? FText::Format(LOCTEXT("ControlsGamepadChanged", "Gamepad   ({0} changed)"), FText::AsNumber(GamepadChanged)) : LOCTEXT("ControlsGamepad", "Gamepad"));
	SetButtonText(ControlsKeyboardButton, KeyboardChanged > 0
		? FText::Format(LOCTEXT("ControlsKeyboardChanged", "Keyboard   ({0} changed)"), FText::AsNumber(KeyboardChanged)) : LOCTEXT("ControlsKeyboard", "Keyboard"));
}

void UControlsOptionsWidget::HandleScreenShown()
{
	Super::HandleScreenShown();
	RefreshButtons();
}

void UControlsOptionsWidget::HandleButton(int32 ButtonIndex)
{
	if (ButtonIndex == ControlsGamepadButton || ButtonIndex == ControlsKeyboardButton)
	{
		UControlsBindingsWidget* Bindings = CreateScreen<UControlsBindingsWidget>();
		Bindings->SetGamepad(ButtonIndex == ControlsGamepadButton);
		OpenChildScreen(Bindings);
		return;
	}
	if (ButtonIndex == ControlsResetAllButton)
	{
		UMenuDialogWidget* Dialog = CreateScreen<UMenuDialogWidget>();
		Dialog->Setup(LOCTEXT("ResetAllTitle", "RESET CONTROLS"), LOCTEXT("ResetAllMessage", "Put every gamepad and keyboard binding back to its default?"),
			{ LOCTEXT("ResetCancel", "Cancel"), LOCTEXT("ResetConfirm", "Reset") }, ResetDialogCancelAnswer);
		Dialog->OnChoice.AddUObject(this, &UControlsOptionsWidget::HandleResetChoice);
		OpenChildScreen(Dialog);
		return;
	}
	GoBack();
}

void UControlsOptionsWidget::HandleResetChoice(int32 AnswerIndex)
{
	UPlayerSettingsSubsystem* PlayerSettings = UPlayerSettingsSubsystem::Get(GetOwningPlayer());
	if (AnswerIndex == ResetDialogResetAnswer && PlayerSettings)
	{
		PlayerSettings->ResetInputBindings();
	}
	RefreshButtons();
}

// --- UControlsBindingsWidget

/** While a binding waits for its new key, every key press belongs to the Controls screen and to nothing else. */
class FBindingListenInputProcessor : public IInputProcessor
{
public:
	explicit FBindingListenInputProcessor(UControlsBindingsWidget* InScreen) : Screen(InScreen) {}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		UControlsBindingsWidget* BindingsScreen = Screen.Get();
		if (!BindingsScreen || !BindingsScreen->IsInViewport())
		{
			return false;
		}
		// A held key repeats: it is still the press that was taken (or the one that opened the prompt).
		return InKeyEvent.IsRepeat() ? true : BindingsScreen->HandleListenKey(InKeyEvent.GetKey());
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("BindingListen"); }

private:
	TWeakObjectPtr<UControlsBindingsWidget> Screen;
};

UControlsBindingsWidget::UControlsBindingsWidget()
{
	// More rows than fit on a screen.
	bScrollable = true;
}

void UControlsBindingsWidget::BuildScreen()
{
	AddTitle(bGamepad ? LOCTEXT("ControlsGamepadTitle", "CONTROLS: GAMEPAD") : LOCTEXT("ControlsKeyboardTitle", "CONTROLS: KEYBOARD"));
	AddLine(bGamepad
		? LOCTEXT("ControlsGamepadHelp", "Accept on a row, then press the new button.   View / Share cancels.   * = changed")
		: LOCTEXT("ControlsKeyboardHelp", "Accept on a row, then press the new key.   Escape cancels.   * = changed"), ControlsNoteColour);

	Rows.Reset();
	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();
	const UDrivingInputConfig* Driving = Settings->DrivingInput.LoadSynchronous();
	const USystemInputConfig* System = Settings->SystemInput.LoadSynchronous();
	const UOnFootInputConfig* OnFoot = Settings->OnFootInput.LoadSynchronous();
	AddBindingGroup(LOCTEXT("ControlsDriving", "Driving"), Driving ? Driving->MappingContext.Get() : nullptr);
	AddBindingGroup(LOCTEXT("ControlsSystem", "System"), System ? System->MappingContext.Get() : nullptr);
	AddBindingGroup(LOCTEXT("ControlsOnFoot", "On foot (Adventure hub)"), OnFoot ? OnFoot->MappingContext.Get() : nullptr);

	// After the rows (their button index is their row index): reset this device, then Back.
	AddButton(bGamepad ? LOCTEXT("ControlsResetGamepad", "Reset gamepad to defaults") : LOCTEXT("ControlsResetKeyboard", "Reset keyboard to defaults"));
	ResetButton = Rows.Num();
	AddButton(LOCTEXT("ControlsBindingsBack", "Back"));
	BackButton = ResetButton + 1;
	for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
	{
		RefreshRow(RowIndex);
	}
}

void UControlsBindingsWidget::AddBindingGroup(const FText& GroupName, const UInputMappingContext* MappingContext)
{
	if (!MappingContext)
	{
		return;
	}
	AddLine(GroupName, ControlsGroupColour);

	// Actions with a key for each direction (steer left / right, move forward / back): one of their rows is negated.
	const auto HasModifier = [](const FEnhancedActionKeyMapping& Mapping, const UClass* ModifierClass)
	{
		return Mapping.Modifiers.ContainsByPredicate([ModifierClass](const UInputModifier* Modifier) { return Modifier && Modifier->IsA(ModifierClass); });
	};
	TSet<const UInputAction*> DirectionalActions;
	for (const FEnhancedActionKeyMapping& Mapping : MappingContext->GetMappings())
	{
		if (Mapping.Action && HasModifier(Mapping, UInputModifierNegate::StaticClass()))
		{
			DirectionalActions.Add(Mapping.Action);
		}
	}

	for (const FEnhancedActionKeyMapping& Mapping : MappingContext->GetMappings())
	{
		const UPlayerMappableKeySettings* KeySettings = Mapping.GetPlayerMappableKeySettings();
		if (!Mapping.Action || Mapping.Key.IsGamepadKey() != bGamepad)
		{
			continue;
		}
		FString ActionName = Mapping.Action->GetName();
		ActionName.RemoveFromStart(InputActionNamePrefix);
		ActionName = FName::NameToDisplayString(ActionName, /*bIsBool=*/false);
		// A key of a directional action says which way it goes: swizzled = the forward / back axis, negated = the other way.
		if (DirectionalActions.Contains(Mapping.Action) && !Mapping.Key.IsAxis1D() && !Mapping.Key.IsAxis2D())
		{
			const bool bNegated = HasModifier(Mapping, UInputModifierNegate::StaticClass());
			const bool bForwardAxis = HasModifier(Mapping, UInputModifierSwizzleAxis::StaticClass());
			ActionName += bForwardAxis ? (bNegated ? TEXT(" back") : TEXT(" forward")) : (bNegated ? TEXT(" left") : TEXT(" right"));
		}
		const FText ActionText = FText::FromString(ActionName);

		// Sticks and the mouse are axes: there is no "press the new one" for them, so they are shown as they are.
		// (An analog trigger is an axis too, but a trigger or any button can stand in for it.)
		const bool bAnalogTrigger = Mapping.Key == EKeys::Gamepad_LeftTriggerAxis || Mapping.Key == EKeys::Gamepad_RightTriggerAxis;
		const bool bFixedAxis = (Mapping.Key.IsAxis1D() || Mapping.Key.IsAxis2D() || Mapping.Key.IsAxis3D()) && !bAnalogTrigger;
		if (bFixedAxis || !KeySettings || KeySettings->Name.IsNone())
		{
			AddLine(FText::Format(LOCTEXT("ControlsFixedLine", "{0}:   {1}   (fixed)"), ActionText, Mapping.Key.GetDisplayName()), ControlsNoteColour);
			continue;
		}

		FBindingRow& Row = Rows.AddDefaulted_GetRef();
		Row.BindingName = KeySettings->Name;
		Row.ActionName = ActionText;
		Row.bAnalogTrigger = bAnalogTrigger;
		AddButton(FText::GetEmpty());
		// Buttons are numbered in the order they are added, and this screen adds nothing but rows before Back.
		Row.ButtonIndex = Rows.Num() - 1;
	}
}

void UControlsBindingsWidget::RefreshRow(int32 RowIndex)
{
	if (!Rows.IsValidIndex(RowIndex))
	{
		return;
	}
	const FBindingRow& Row = Rows[RowIndex];
	if (RowIndex == ListeningRow)
	{
		SetButtonText(Row.ButtonIndex, FText::Format(bGamepad
			? LOCTEXT("ControlsListenGamepad", "{0}:   press a button ...")
			: LOCTEXT("ControlsListenKeyboard", "{0}:   press a key ..."), Row.ActionName), ControlsGroupColour);
		return;
	}

	FKey CurrentKey;
	bool bChanged = false;
	if (UPlayerSettingsSubsystem* PlayerSettings = UPlayerSettingsSubsystem::Get(GetOwningPlayer()))
	{
		for (const FInputBindingInfo& Binding : PlayerSettings->GetInputBindings())
		{
			if (Binding.Name == Row.BindingName)
			{
				CurrentKey = Binding.CurrentKey;
				bChanged = Binding.CurrentKey != Binding.DefaultKey;
				break;
			}
		}
	}
	SetButtonText(Row.ButtonIndex, FText::Format(bChanged ? LOCTEXT("ControlsRowChanged", "{0}:   {1}   *") : LOCTEXT("ControlsRow", "{0}:   {1}"),
		Row.ActionName, CurrentKey.IsValid() ? CurrentKey.GetDisplayName() : LOCTEXT("ControlsNone", "-")),
		bChanged ? ControlsGroupColour : FLinearColor::White);
}

void UControlsBindingsWidget::HandleButton(int32 ButtonIndex)
{
	if (ButtonIndex == ResetButton)
	{
		UMenuDialogWidget* Dialog = CreateScreen<UMenuDialogWidget>();
		Dialog->Setup(LOCTEXT("ResetDeviceTitle", "RESET CONTROLS"),
			bGamepad ? LOCTEXT("ResetGamepadMessage", "Put every gamepad binding back to its default?") : LOCTEXT("ResetKeyboardMessage", "Put every keyboard binding back to its default?"),
			{ LOCTEXT("ResetDeviceCancel", "Cancel"), LOCTEXT("ResetDeviceConfirm", "Reset") }, ResetDialogCancelAnswer);
		Dialog->OnChoice.AddUObject(this, &UControlsBindingsWidget::HandleResetChoice);
		OpenChildScreen(Dialog);
		return;
	}
	const int32 RowIndex = Rows.IndexOfByPredicate([ButtonIndex](const FBindingRow& Row) { return Row.ButtonIndex == ButtonIndex; });
	if (RowIndex == INDEX_NONE)
	{
		GoBack();
		return;
	}

	// Wait for the new key: from now on every key press comes to HandleListenKey first.
	ListeningRow = RowIndex;
	RefreshRow(RowIndex);
	if (!ListenProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		ListenProcessor = MakeShared<FBindingListenInputProcessor>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(ListenProcessor);
	}
}

bool UControlsBindingsWidget::HandleListenKey(const FKey& Key)
{
	if (!Rows.IsValidIndex(ListeningRow))
	{
		return false;
	}
	const int32 RowIndex = ListeningRow;

	// The cancel keys are never bound from this screen.
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Left)
	{
		StopListening();
		RefreshRow(RowIndex);
		return true;
	}

	// The other device, the mouse, or a stick pushed far enough to count as a key: keep waiting.
	const bool bStickDirection = Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Gamepad_LeftStick_Left
		|| Key == EKeys::Gamepad_LeftStick_Right || Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down
		|| Key == EKeys::Gamepad_RightStick_Left || Key == EKeys::Gamepad_RightStick_Right;
	if (Key.IsGamepadKey() != bGamepad || Key.IsMouseButton() || bStickDirection)
	{
		return true;
	}

	// A trigger pressed for a binding that is an analog trigger by default stays analog (how far it is pulled).
	FKey NewKey = Key;
	if (Rows[RowIndex].bAnalogTrigger)
	{
		NewKey = Key == EKeys::Gamepad_LeftTrigger ? EKeys::Gamepad_LeftTriggerAxis : Key == EKeys::Gamepad_RightTrigger ? EKeys::Gamepad_RightTriggerAxis : Key;
	}

	StopListening();
	UPlayerSettingsSubsystem* PlayerSettings = UPlayerSettingsSubsystem::Get(GetOwningPlayer());
	if (!PlayerSettings)
	{
		RefreshRow(RowIndex);
		return true;
	}

	// Is the button doing something else in the same situation already?
	const FName OwnName = Rows[RowIndex].BindingName;
	const FInputBindingInfo* Conflict = nullptr;
	const TArray<FInputBindingInfo> Bindings = PlayerSettings->GetInputBindings();
	for (const FInputBindingInfo& Binding : Bindings)
	{
		if (Binding.Name != OwnName && IsSameButton(Binding.CurrentKey, NewKey) && AreUsedTogether(Binding.Name, OwnName))
		{
			Conflict = &Binding;
			break;
		}
	}
	if (!Conflict)
	{
		PlayerSettings->RemapInputBinding(OwnName, NewKey);
		RefreshRow(RowIndex);
		return true;
	}

	// Ask: swap the two, or leave everything as it was.
	PendingRow = RowIndex;
	PendingKey = NewKey;
	PendingConflict = Conflict->Name;
	RefreshRow(RowIndex);
	UE_LOG(LogCosmicRace, Log, TEXT("SETTINGS binding conflict: %s wants %s, which %s has"), *OwnName.ToString(), *NewKey.ToString(), *Conflict->Name.ToString());

	UMenuDialogWidget* Dialog = CreateScreen<UMenuDialogWidget>();
	Dialog->Setup(LOCTEXT("ConflictTitle", "ALREADY IN USE"),
		FText::Format(LOCTEXT("ConflictMessage", "{0} is already used for {1} ({2}).\nSwap gives {1} the button {3} had."),
			NewKey.GetDisplayName(), FText::FromString(FName::NameToDisplayString(Conflict->DisplayName.ToString(), /*bIsBool=*/false)),
			Conflict->Category, Rows[RowIndex].ActionName),
		{ LOCTEXT("ConflictSwap", "Swap"), LOCTEXT("ConflictCancel", "Cancel") }, ConflictSwapAnswer);
	Dialog->OnChoice.AddUObject(this, &UControlsBindingsWidget::HandleConflictChoice);
	OpenChildScreen(Dialog);
	return true;
}

void UControlsBindingsWidget::HandleConflictChoice(int32 AnswerIndex)
{
	UPlayerSettingsSubsystem* PlayerSettings = UPlayerSettingsSubsystem::Get(GetOwningPlayer());
	if (AnswerIndex == ConflictSwapAnswer && PlayerSettings && Rows.IsValidIndex(PendingRow))
	{
		// The other binding takes the button this one gives up; then this one takes the new button.
		const FName OwnName = Rows[PendingRow].BindingName;
		FKey OldKey;
		for (const FInputBindingInfo& Binding : PlayerSettings->GetInputBindings())
		{
			if (Binding.Name == OwnName)
			{
				OldKey = Binding.CurrentKey;
			}
		}
		if (OldKey.IsValid())
		{
			PlayerSettings->RemapInputBinding(PendingConflict, OldKey);
			PlayerSettings->RemapInputBinding(OwnName, PendingKey);
		}
	}
	PendingRow = INDEX_NONE;
	PendingConflict = NAME_None;
	for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
	{
		RefreshRow(RowIndex);
	}
}

void UControlsBindingsWidget::HandleResetChoice(int32 AnswerIndex)
{
	UPlayerSettingsSubsystem* PlayerSettings = UPlayerSettingsSubsystem::Get(GetOwningPlayer());
	if (AnswerIndex == ResetDialogResetAnswer && PlayerSettings)
	{
		PlayerSettings->ResetInputBindingsOfDevice(bGamepad);
	}
	for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
	{
		RefreshRow(RowIndex);
	}
}

void UControlsBindingsWidget::HandleScreenShown()
{
	Super::HandleScreenShown();
	// Back from the conflict dialog (or shown for the first time): the rows say what is bound now.
	for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
	{
		RefreshRow(RowIndex);
	}
}

void UControlsBindingsWidget::StopListening()
{
	ListeningRow = INDEX_NONE;
	if (ListenProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(ListenProcessor);
	}
	ListenProcessor.Reset();
}

void UControlsBindingsWidget::NativeDestruct()
{
	StopListening();
	Super::NativeDestruct();
}

// --- UPauseMenuWidget

void UPauseMenuWidget::BuildScreen()
{
	AddTitle(LOCTEXT("PauseTitle", "PAUSED"));
	AddButton(LOCTEXT("PauseResume", "Resume"));
	AddButton(LOCTEXT("PauseOptions", "Options"));
	AddButton(LOCTEXT("PauseRestart", "Restart"));
	AddButton(LOCTEXT("PauseMainMenu", "Main menu"));
}

void UPauseMenuWidget::Resume()
{
	APlayerController* Player = GetOwningPlayer();
	HideScreen();
	if (Player)
	{
		Player->SetPause(false);
	}
	UE_LOG(LogCosmicRace, Log, TEXT("FLOW pause: resumed"));
}

bool UPauseMenuWidget::HandleBackOnRoot()
{
	Resume();
	return true;
}

FReply UPauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// The pause button itself closes the menu again (the game does not see input while the menu is up).
	// Not on auto-repeat: the press that opened the menu is still held and would close it at once.
	// "The pause button" is whatever this player has the pause action on (Options > Controls).
	bool bPauseKey = false;
	if (UPlayerSettingsSubsystem* PlayerSettings = InKeyEvent.IsRepeat() ? nullptr : UPlayerSettingsSubsystem::Get(GetOwningPlayer()))
	{
		for (const FInputBindingInfo& Binding : PlayerSettings->GetInputBindings())
		{
			bPauseKey |= Binding.CurrentKey == InKeyEvent.GetKey() && Binding.Name.ToString().StartsWith(PauseBindingPrefix);
		}
	}
	// Escape is the back button too: the base class resumes with it.
	if (bPauseKey && InKeyEvent.GetKey() != EKeys::Escape)
	{
		Resume();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UPauseMenuWidget::HandleButton(int32 ButtonIndex)
{
	UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this);
	switch (ButtonIndex)
	{
	case PauseResumeButton:
		Resume();
		break;

	case PauseOptionsButton:
		OpenChildScreen(CreateScreen<UOptionsWidget>());
		break;

	case PauseRestartButton:
		if (Flow)
		{
			Resume();
			Flow->StartRace(this);
		}
		break;

	case PauseMainMenuButton:
	{
		UMenuDialogWidget* Dialog = CreateScreen<UMenuDialogWidget>();
		Dialog->Setup(LOCTEXT("LeaveTitle", "MAIN MENU"), LOCTEXT("LeaveMessage", "Leave the race?"),
			{ LOCTEXT("LeaveCancel", "Cancel"), LOCTEXT("LeaveConfirm", "Leave race") }, LeaveDialogCancelAnswer);
		Dialog->OnChoice.AddUObject(this, &UPauseMenuWidget::HandleMainMenuChoice);
		OpenChildScreen(Dialog);
		break;
	}

	default:
		break;
	}
}

void UPauseMenuWidget::HandleMainMenuChoice(int32 AnswerIndex)
{
	UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this);
	if (AnswerIndex == LeaveDialogLeaveAnswer && Flow)
	{
		Resume();
		Flow->OpenMainMenu(this);
	}
}

// --- UTrackSelectWidget

void UTrackSelectWidget::BuildScreen()
{
	AddTitle(LOCTEXT("TrackTitle", "SELECT TRACK"));

	Tracks.Reset();
	for (const TSoftObjectPtr<UTrackDefinition>& Entry : GetDefault<UCosmicHotshotsSettings>()->Tracks)
	{
		if (const UTrackDefinition* Track = Entry.LoadSynchronous())
		{
			Tracks.Add(Track);
			AddButton(FText::Format(LOCTEXT("TrackButton", "{0}   ({1} laps)"), Track->DisplayName, FText::AsNumber(Track->DefaultLaps)));
		}
	}
	if (Tracks.IsEmpty())
	{
		AddLine(LOCTEXT("NoTracks", "No tracks in Project Settings > Game > Cosmic Hotshots > Tracks."));
	}
}

void UTrackSelectWidget::HandleButton(int32 ButtonIndex)
{
	UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this);
	if (!Tracks.IsValidIndex(ButtonIndex) || !Flow)
	{
		return;
	}

	Flow->EditSingleRaceSetup().Track = Tracks[ButtonIndex];
	HideScreen();
	Flow->StartSingleRace(this);
}

#undef LOCTEXT_NAMESPACE
