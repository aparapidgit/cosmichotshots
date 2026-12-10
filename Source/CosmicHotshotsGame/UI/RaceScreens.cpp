#include "UI/RaceScreens.h"

#include "CosmicHotshotsGame.h"

#include "Adventure/AdventureSubsystem.h"
#include "UI/MenuScreens.h"
#include "Blueprint/WidgetTree.h"
#include "Character/CharacterDefinition.h"
#include "Components/Border.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/CosmicHotshotsSettings.h"
#include "Game/GameFlowSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Passive/PassiveBase.h"
#include "Race/RaceGameState.h"
#include "Race/RaceTrackerComponent.h"
#include "Vehicle/HoverMovementComponent.h"
#include "Vehicle/RaceVehicle.h"

#define LOCTEXT_NAMESPACE "RaceScreens"

namespace
{
	// Placeholder look: grey and readable. Sizes in Slate units.
	constexpr int32 TitleFontSize = 34;
	constexpr int32 LineFontSize = 18;
	constexpr int32 ButtonFontSize = 22;
	constexpr int32 OverlayFontSize = 96;
	constexpr float ScreenLinePadding = 4.f;
	constexpr float ScreenButtonPadding = 6.f;
	constexpr float TitlePadding = 18.f;
	constexpr int32 ScreenZOrder = 10;
	/** Height of the column of a scrolling screen (Slate units; the screens are laid out for 1080 high). */
	constexpr float ScrollableScreenHeight = 820.f;
	constexpr int32 OverlayZOrder = 5;

	const FLinearColor ScreenBackColour(0.02f, 0.02f, 0.03f, 0.88f);
	/** Opacity of the screen background over a paused race. */
	constexpr float PausedScreenBackOpacity = 0.45f;

	const FLinearColor ButtonColour(0.25f, 0.25f, 0.28f, 1.f);
	const FLinearColor ButtonFocusColour(1.f, 0.8f, 0.15f, 1.f);
	const FLinearColor ScreenOwnRowColour(1.f, 0.85f, 0.2f, 1.f);
	const FLinearColor ScreenDimColour(0.7f, 0.7f, 0.7f, 1.f);

	/** How long "GO!" stays on screen after the start (s). */
	constexpr float GoDisplayTime = 1.f;

	// Default race until the race setup screen exists (Phase 2b).
	constexpr int32 DefaultOpponents = 7;

	// Buttons of the results screen.
	constexpr int32 ResultsRestartAction = 0;
	constexpr int32 ResultsChangeSetupAction = 1;
	constexpr int32 ResultsMainMenuAction = 2;
	constexpr int32 ResultsHubAction = 3;

	UGameFlowSubsystem* GetFlow(const UObject* WorldContext)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		return GameInstance ? GameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	}
}

FString CosmicHotshots::RaceUI::FormatRaceTime(float Seconds)
{
	const int32 TotalMilliseconds = FMath::Max(FMath::RoundToInt32(Seconds * 1000.f), 0);
	return FString::Printf(TEXT("%d:%02d.%03d"), TotalMilliseconds / 60000, (TotalMilliseconds / 1000) % 60, TotalMilliseconds % 1000);
}

int32 CosmicHotshots::RaceUI::GetLocalPlayerNumber(const ARaceVehicle* Vehicle)
{
	const APlayerController* Player = Vehicle ? Cast<APlayerController>(Vehicle->GetController()) : nullptr;
	const ULocalPlayer* LocalPlayer = Player ? Player->GetLocalPlayer() : nullptr;
	const UGameInstance* GameInstance = LocalPlayer ? LocalPlayer->GetGameInstance() : nullptr;
	return GameInstance && GameInstance->GetNumLocalPlayers() > 1 ? LocalPlayer->GetLocalPlayerIndex() + 1 : 0;
}

void CosmicHotshots::RaceUI::StartRaceWithCharacter(const UObject* WorldContext, const UCharacterDefinition* Character)
{
	UGameFlowSubsystem* Flow = GetFlow(WorldContext);
	if (!Flow)
	{
		return;
	}

	FRaceSessionConfig Config;
	Config.HumanCharacters.Add(Character);
	Config.NumAIOpponents = DefaultOpponents;
	const UCosmicHotshotsSettings* Settings = GetDefault<UCosmicHotshotsSettings>();
	Config.Track = Settings->Tracks.IsEmpty() ? nullptr : Settings->Tracks[0].LoadSynchronous();
	Flow->SetRaceConfig(Config);
	Flow->StartRace(WorldContext);
}

// --- FMenuTurnInputProcessor

/**
 * Local multiplayer menus where the players take turns: while it is registered, only the device of the player
 * whose turn it is reaches the menu. The menu's focus belongs to input user 0 (keyboard and first gamepad), so
 * the presses of another gamepad are handed on as user 0's; everybody else's are swallowed. With
 * URaceScreenWidget::MenuPlayerAny nobody is swallowed: every gamepad drives the menu.
 * Who owns a device follows the race setup: gamepad N is player N, or player N+1 when player 1 has the keyboard.
 */
class FMenuTurnInputProcessor : public IInputProcessor
{
public:
	FMenuTurnInputProcessor(const UUserWidget* InScreen, int32 InPlayerIndex, bool bInKeyboardForPlayerOne)
		: Screen(InScreen), PlayerIndex(InPlayerIndex), bKeyboardForPlayerOne(bInKeyboardForPlayerOne)
	{
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		return Filter(InKeyEvent, [&SlateApp, &InKeyEvent]()
		{
			SlateApp.ProcessKeyDownEvent(FKeyEvent(InKeyEvent.GetKey(), InKeyEvent.GetModifierKeys(), MenuUser, InKeyEvent.IsRepeat(), InKeyEvent.GetCharacter(), InKeyEvent.GetKeyCode()));
		});
	}

	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		return Filter(InKeyEvent, [&SlateApp, &InKeyEvent]()
		{
			SlateApp.ProcessKeyUpEvent(FKeyEvent(InKeyEvent.GetKey(), InKeyEvent.GetModifierKeys(), MenuUser, /*bInIsRepeat=*/false, InKeyEvent.GetCharacter(), InKeyEvent.GetKeyCode()));
		});
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		return Filter(InAnalogInputEvent, [&SlateApp, &InAnalogInputEvent]()
		{
			SlateApp.ProcessAnalogInputEvent(FAnalogInputEvent(InAnalogInputEvent.GetKey(), InAnalogInputEvent.GetModifierKeys(), MenuUser,
				InAnalogInputEvent.IsRepeat(), InAnalogInputEvent.GetCharacter(), InAnalogInputEvent.GetKeyCode(), InAnalogInputEvent.GetAnalogValue()));
		});
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("MenuTurn"); }

private:
	/** The input user the menus listen to. */
	static constexpr uint32 MenuUser = 0;

	/** Returns true when the event must not reach the menu as it is. Forward = send it again as the menu's user. */
	template <typename ForwardType>
	bool Filter(const FKeyEvent& Event, ForwardType&& Forward)
	{
		const UUserWidget* TurnScreen = Screen.Get();
		if (bForwarding || !TurnScreen || !TurnScreen->IsInViewport())
		{
			return false;
		}
		// The keyboard is always player 1's.
		const int32 Owner = Event.GetKey().IsGamepadKey() ? static_cast<int32>(Event.GetUserIndex()) + (bKeyboardForPlayerOne ? 1 : 0) : 0;
		if (PlayerIndex != URaceScreenWidget::MenuPlayerAny && Owner != PlayerIndex)
		{
			return true;
		}
		if (Event.GetUserIndex() == MenuUser)
		{
			return false;
		}
		TGuardValue<bool> Guard(bForwarding, true);
		Forward();
		return true;
	}

	TWeakObjectPtr<const UUserWidget> Screen;
	int32 PlayerIndex = 0;
	bool bKeyboardForPlayerOne = false;
	bool bForwarding = false;
};

// --- URaceMenuButton

void URaceMenuButton::Setup(int32 InIndex)
{
	Index = InIndex;
	OnClicked.AddUniqueDynamic(this, &URaceMenuButton::HandleClicked);
}

void URaceMenuButton::HandleClicked()
{
	OnMenuClicked.Broadcast(Index);
}

// --- URaceScreenWidget

TSharedRef<SWidget> URaceScreenWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* Background = WidgetTree->ConstructWidget<UBorder>();
		// Over a paused race the screen is see-through, so the race (and the Options live preview) shows behind it.
		const APlayerController* OwningPlayer = GetOwningPlayer();
		FLinearColor PanelColour = ScreenBackColour;
		if (OwningPlayer && OwningPlayer->IsPaused())
		{
			PanelColour.A = PausedScreenBackOpacity;
		}
		Background->SetBrushColor(PanelColour);
		Background->SetHorizontalAlignment(HAlign_Center);
		Background->SetVerticalAlignment(VAlign_Center);
		WidgetTree->RootWidget = Background;

		Column = WidgetTree->ConstructWidget<UVerticalBox>();
		if (bScrollable)
		{
			// A long list: limited height, and the list scrolls to whichever button gets the focus.
			USizeBox* Limit = WidgetTree->ConstructWidget<USizeBox>();
			Limit->SetMaxDesiredHeight(ScrollableScreenHeight);
			UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
			Scroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll);
			Scroll->AddChild(Column);
			Limit->SetContent(Scroll);
			Background->SetContent(Limit);
		}
		else
		{
			Background->SetContent(Column);
		}

		BuildScreen();
	}
	return Super::RebuildWidget();
}

UTextBlock* URaceScreenWidget::AddText(const FText& Text, int32 FontSize, const FLinearColor& Colour)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();
	Block->SetText(Text);
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = FontSize;
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Colour));
	return Block;
}

UTextBlock* URaceScreenWidget::AddTitle(const FText& Text)
{
	UTextBlock* Block = AddText(Text, TitleFontSize, FLinearColor::White);
	UVerticalBoxSlot* BoxSlot = Column->AddChildToVerticalBox(Block);
	BoxSlot->SetHorizontalAlignment(HAlign_Center);
	BoxSlot->SetPadding(FMargin(0.f, 0.f, 0.f, TitlePadding));
	return Block;
}

UTextBlock* URaceScreenWidget::AddLine(const FText& Text, const FLinearColor& Colour)
{
	UTextBlock* Block = AddText(Text, LineFontSize, Colour);
	UVerticalBoxSlot* BoxSlot = Column->AddChildToVerticalBox(Block);
	BoxSlot->SetHorizontalAlignment(HAlign_Center);
	BoxSlot->SetPadding(FMargin(0.f, ScreenLinePadding));
	return Block;
}

URaceMenuButton* URaceScreenWidget::AddButton(const FText& Text, const FLinearColor& TextColour)
{
	URaceMenuButton* Button = WidgetTree->ConstructWidget<URaceMenuButton>();
	Button->Setup(Buttons.Num());
	Button->SetBackgroundColor(ButtonColour);
	Button->AddChild(AddText(Text, ButtonFontSize, TextColour));
	Button->OnMenuClicked.AddUObject(this, &URaceScreenWidget::HandleButtonClicked);

	UVerticalBoxSlot* BoxSlot = Column->AddChildToVerticalBox(Button);
	BoxSlot->SetHorizontalAlignment(HAlign_Fill);
	BoxSlot->SetPadding(FMargin(0.f, ScreenButtonPadding));
	Buttons.Add(Button);
	return Button;
}

int32 URaceScreenWidget::AddOptionRow(const FText& Label, const TArray<FText>& Values, int32 InitialValue)
{
	URaceMenuButton* Button = AddButton(FText::GetEmpty());

	FRaceMenuOptionRow& Row = OptionRows.AddDefaulted_GetRef();
	Row.ButtonIndex = Buttons.Num() - 1;
	Row.Label = Label;
	Row.Values = Values;
	Row.Value = FMath::Clamp(InitialValue, 0, FMath::Max(Values.Num() - 1, 0));
	Row.Text = Cast<UTextBlock>(Button->GetChildAt(0));
	RefreshOptionRow(Row);
	return Row.ButtonIndex;
}

void URaceScreenWidget::SetOptionRowValues(int32 ButtonIndex, const TArray<FText>& Values, int32 Value)
{
	if (FRaceMenuOptionRow* Row = FindOptionRow(ButtonIndex))
	{
		Row->Values = Values;
		Row->Value = FMath::Clamp(Value, 0, FMath::Max(Values.Num() - 1, 0));
		RefreshOptionRow(*Row);
	}
}

int32 URaceScreenWidget::GetOptionValue(int32 ButtonIndex) const
{
	for (const FRaceMenuOptionRow& Row : OptionRows)
	{
		if (Row.ButtonIndex == ButtonIndex)
		{
			return Row.Value;
		}
	}
	return 0;
}

FRaceMenuOptionRow* URaceScreenWidget::FindOptionRow(int32 ButtonIndex)
{
	return OptionRows.FindByPredicate([ButtonIndex](const FRaceMenuOptionRow& Row) { return Row.ButtonIndex == ButtonIndex; });
}

void URaceScreenWidget::RefreshOptionRow(FRaceMenuOptionRow& Row)
{
	if (!Row.Text || !Row.Values.IsValidIndex(Row.Value))
	{
		return;
	}
	// One value = nothing to choose: no arrows.
	Row.Text->SetText(Row.Values.Num() > 1
		? FText::Format(LOCTEXT("OptionRow", "{0}:   <  {1}  >"), Row.Label, Row.Values[Row.Value])
		: FText::Format(LOCTEXT("OptionRowFixed", "{0}:   {1}"), Row.Label, Row.Values[Row.Value]));
}

void URaceScreenWidget::StepOptionRow(FRaceMenuOptionRow& Row, int32 Step, bool bWrap)
{
	const int32 NumValues = Row.Values.Num();
	if (NumValues <= 1)
	{
		return;
	}
	const int32 NewValue = bWrap ? ((Row.Value + Step) % NumValues + NumValues) % NumValues : FMath::Clamp(Row.Value + Step, 0, NumValues - 1);
	if (NewValue != Row.Value)
	{
		Row.Value = NewValue;
		RefreshOptionRow(Row);
		HandleOptionChanged(Row.ButtonIndex, Row.Value);
	}
}

void URaceScreenWidget::HandleButtonClicked(int32 ButtonIndex)
{
	if (FRaceMenuOptionRow* Row = FindOptionRow(ButtonIndex))
	{
		StepOptionRow(*Row, 1, /*bWrap=*/true);
		return;
	}
	HandleButton(ButtonIndex);
}

void URaceScreenWidget::SetButtonText(int32 ButtonIndex, const FText& Text, const FLinearColor& TextColour)
{
	UTextBlock* Label = Buttons.IsValidIndex(ButtonIndex) ? Cast<UTextBlock>(Buttons[ButtonIndex]->GetChildAt(0)) : nullptr;
	if (Label)
	{
		Label->SetText(Text);
		Label->SetColorAndOpacity(FSlateColor(TextColour));
	}
}

void URaceScreenWidget::ShowScreen()
{
	AddToViewport(ScreenZOrder);
	HandleScreenShown();

	// Local multiplayer: this screen's player only (or everybody), for as long as the screen is up.
	if (MenuPlayer != MenuPlayerNone && !TurnProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		const UGameFlowSubsystem* TurnFlow = UGameFlowSubsystem::Get(this);
		TurnProcessor = MakeShared<FMenuTurnInputProcessor>(this, MenuPlayer, TurnFlow && TurnFlow->IsKeyboardForPlayerOne());
		FSlateApplication::Get().RegisterInputPreProcessor(TurnProcessor);
	}

	APlayerController* Player = GetOwningPlayer();
	if (!Player)
	{
		return;
	}

	// Menu input: the focus sits on a button, so a gamepad works without a mouse.
	// A screen that comes back from a child screen keeps the focus where the player left it.
	const int32 FocusIndex = Buttons.IsValidIndex(LastFocusedButton) ? LastFocusedButton
		: FMath::Clamp(InitialFocusButton, 0, FMath::Max(Buttons.Num() - 1, 0));

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	if (!Buttons.IsEmpty())
	{
		InputMode.SetWidgetToFocus(Buttons[FocusIndex]->TakeWidget());
	}
	Player->SetInputMode(InputMode);
	Player->SetShowMouseCursor(true);
	if (!Buttons.IsEmpty())
	{
		Buttons[FocusIndex]->SetKeyboardFocus();
	}
}

void URaceScreenWidget::OpenChildScreen(URaceScreenWidget* Child)
{
	if (!Child)
	{
		return;
	}
	Child->ParentScreen = this;
	RemoveFromParent();
	Child->ShowScreen();
}

void URaceScreenWidget::GoBack()
{
	if (URaceScreenWidget* Parent = ParentScreen)
	{
		ParentScreen = nullptr;
		RemoveFromParent();
		Parent->ShowScreen();
	}
}

FReply URaceScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Back: the buttons do not use these keys, so they arrive here from whichever button has the focus.
	const FKey Key = InKeyEvent.GetKey();
	// Not on auto-repeat: a held button would go back through several screens.
	if (!InKeyEvent.IsRepeat() && (Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Escape))
	{
		if (ParentScreen)
		{
			GoBack();
			return FReply::Handled();
		}
		if (HandleBackOnRoot())
		{
			return FReply::Handled();
		}
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply URaceScreenWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Left / right on an option row change its value. This has to happen in the preview pass: the focused
	// button answers direction keys itself (focus navigation), so they never reach NativeOnKeyDown.
	const FKey Key = InKeyEvent.GetKey();
	const bool bLeft = Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left;
	const bool bRight = Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right;
	if (bLeft || bRight)
	{
		for (FRaceMenuOptionRow& Row : OptionRows)
		{
			if (Buttons.IsValidIndex(Row.ButtonIndex) && Buttons[Row.ButtonIndex]->HasKeyboardFocus())
			{
				StepOptionRow(Row, bRight ? 1 : -1, /*bWrap=*/false);
				return FReply::Handled();
			}
		}
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void URaceScreenWidget::HideScreen()
{
	RemoveFromParent();
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->SetInputMode(FInputModeGameOnly());
		Player->SetShowMouseCursor(false);
	}
	// The menu had the keyboard's focus whoever owned it: every player's input goes back to the game.
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

void URaceScreenWidget::NativeDestruct()
{
	// Off the viewport: the devices are free again (a screen opened from this one sets up its own filter).
	if (TurnProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(TurnProcessor);
	}
	TurnProcessor.Reset();
	Super::NativeDestruct();
}

void URaceScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Clear focus highlight: the focused (or hovered) button is drawn in the highlight colour.
	int32 NewFocus = INDEX_NONE;
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		const bool bFocused = Buttons[Index]->HasKeyboardFocus() || Buttons[Index]->IsHovered();
		Buttons[Index]->SetBackgroundColor(bFocused ? ButtonFocusColour : ButtonColour);
		if (bFocused && NewFocus == INDEX_NONE)
		{
			NewFocus = Index;
		}
	}
	if (NewFocus != FocusedButton)
	{
		FocusedButton = NewFocus;
		if (NewFocus != INDEX_NONE)
		{
			LastFocusedButton = NewFocus;
		}
		HandleFocusChanged(FocusedButton);
	}
}

// --- UCharacterSelectWidget

bool UCharacterSelectWidget::IsTaken(const UCharacterDefinition* Character) const
{
	UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this);
	if (!bPartOfRaceSetup || !Flow || !Character)
	{
		return false;
	}
	const TArray<TObjectPtr<const UCharacterDefinition>>& Humans = Flow->EditSingleRaceSetup().HumanCharacters;
	for (int32 Index = 0; Index < PlayerIndex && Index < Humans.Num(); ++Index)
	{
		if (Humans[Index] == Character)
		{
			return true;
		}
	}
	return false;
}

void UCharacterSelectWidget::BuildScreen()
{
	UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this);
	const int32 NumHumans = bPartOfRaceSetup && Flow ? Flow->EditSingleRaceSetup().HumanCharacters.Num() : 1;
	AddTitle(NumHumans > 1
		? FText::Format(LOCTEXT("SelectTitlePlayer", "PLAYER {0}: SELECT CHARACTER"), FText::AsNumber(PlayerIndex + 1))
		: LOCTEXT("SelectTitle", "SELECT CHARACTER"));

	Characters.Reset();
	InitialFocusButton = INDEX_NONE;
	for (const UCharacterDefinition* Character : GetDefault<UCosmicHotshotsSettings>()->GetRaceCharacters())
	{
		const bool bTaken = IsTaken(Character);
		if (!bTaken && InitialFocusButton == INDEX_NONE)
		{
			InitialFocusButton = Characters.Num();
		}
		Characters.Add(Character);
		AddButton(bTaken ? FText::Format(LOCTEXT("SelectTaken", "{0}  (taken)"), Character->DisplayName) : Character->DisplayName,
			bTaken ? ScreenDimColour : Character->Colour);
	}
	InitialFocusButton = FMath::Max(InitialFocusButton, 0);

	DescriptionText = AddLine(FText::GetEmpty(), ScreenDimColour);
}

void UCharacterSelectWidget::HandleFocusChanged(int32 ButtonIndex)
{
	if (!DescriptionText)
	{
		return;
	}
	const UCharacterDefinition* Focused = Characters.IsValidIndex(ButtonIndex) ? Characters[ButtonIndex] : nullptr;
	const UPassiveDefinition* Passive = Focused ? Focused->PassiveDefinition.Get() : nullptr;
	const FText PassiveLine = Passive ? FText::Format(LOCTEXT("PassiveLine", "{0}: {1}"), Passive->DisplayName, Passive->Description) : FText::GetEmpty();
	if (!Focused)
	{
		DescriptionText->SetText(PassiveLine);
		return;
	}
	// The four driving stats as bars of five cells (placeholder look: text).
	const auto Bar = [](int32 Level)
	{
		const int32 Filled = FMath::Clamp(Level, 0, FCharacterStatLevels::MaxLevel);
		return FText::FromString(FString::ChrN(Filled, TEXT('#')) + FString::ChrN(FCharacterStatLevels::MaxLevel - Filled, TEXT('-')));
	};
	const FCharacterStatLevels& Levels = Focused->StatLevels;
	DescriptionText->SetText(FText::Format(
		LOCTEXT("StatLines", "{0}\nSpeed [{1}]   Acceleration [{2}]   Handling [{3}]   Ram [{4}]"),
		PassiveLine, Bar(Levels.Speed), Bar(Levels.Acceleration), Bar(Levels.Handling), Bar(Levels.Ram)));
}

void UCharacterSelectWidget::HandleButton(int32 ButtonIndex)
{
	if (!Characters.IsValidIndex(ButtonIndex))
	{
		return;
	}

	UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this);
	if (bPartOfRaceSetup && Flow)
	{
		if (IsTaken(Characters[ButtonIndex]))
		{
			return;
		}
		// This player's pick. The players after pick again (their old pick may be this very character).
		TArray<TObjectPtr<const UCharacterDefinition>>& Humans = Flow->EditSingleRaceSetup().HumanCharacters;
		if (!Humans.IsValidIndex(PlayerIndex))
		{
			Humans.SetNum(PlayerIndex + 1);
		}
		Humans[PlayerIndex] = Characters[ButtonIndex];
		for (int32 Later = PlayerIndex + 1; Later < Humans.Num(); ++Later)
		{
			Humans[Later] = nullptr;
		}
		UE_LOG(LogCosmicRace, Log, TEXT("FLOW character select: player %d picked %s"), PlayerIndex + 1, *GetNameSafe(Characters[ButtonIndex]));

		if (PlayerIndex + 1 < Humans.Num())
		{
			UCharacterSelectWidget* NextPlayer = CreateScreen<UCharacterSelectWidget>();
			NextPlayer->SetPartOfRaceSetup(true);
			NextPlayer->SetPlayerIndex(PlayerIndex + 1);
			NextPlayer->SetMenuPlayer(PlayerIndex + 1);
			OpenChildScreen(NextPlayer);
		}
		else
		{
			// The track is player 1's choice again.
			UTrackSelectWidget* TrackSelect = CreateScreen<UTrackSelectWidget>();
			TrackSelect->SetMenuPlayer(Humans.Num() > 1 ? 0 : MenuPlayerNone);
			OpenChildScreen(TrackSelect);
		}
		return;
	}

	HideScreen();
	CosmicHotshots::RaceUI::StartRaceWithCharacter(this, Characters[ButtonIndex]);
}

// --- URaceResultsWidget

void URaceResultsWidget::SetResults(const FRaceResultData& InResults)
{
	Results = InResults;
}

void URaceResultsWidget::BuildScreen()
{
	AddTitle(LOCTEXT("ResultsTitle", "RESULTS"));

	for (const FRaceResultEntry& Entry : Results.Entries)
	{
		const FText Name = Entry.Character ? Entry.Character->DisplayName : FText::FromString(GetNameSafe(Entry.Vehicle));
		const FString TimeText = Entry.bFinished
			? FString::Printf(TEXT("%s   best lap %s"), *CosmicHotshots::RaceUI::FormatRaceTime(Entry.TotalTime), *CosmicHotshots::RaceUI::FormatRaceTime(Entry.BestLapTime))
			: FString(TEXT("did not finish"));
		const FString MalwareMark = Entry.bMalwareLoss ? FString(TEXT("   MALWARE")) : FString();
		// One human is "YOU"; several are told apart by their player number.
		const int32 PlayerNumber = CosmicHotshots::RaceUI::GetLocalPlayerNumber(Entry.Vehicle);
		const FString HumanMark = !Entry.bHuman ? FString() : PlayerNumber > 0 ? FString::Printf(TEXT("  (P%d)"), PlayerNumber) : FString(TEXT("  (YOU)"));
		AddLine(FText::FromString(FString::Printf(TEXT("%d.  %s%s   %s%s"), Entry.Place, *Name.ToString(), *HumanMark, *TimeText, *MalwareMark)),
			Entry.bHuman ? ScreenOwnRowColour : FLinearColor::White);
	}

	ButtonActions.Reset();
	const UAdventureSubsystem* Adventure = UAdventureSubsystem::Get(this);
	if (Adventure && Adventure->GetCurrentLevel() != INDEX_NONE)
	{
		// An Adventure race: a win leads back to the hub (where the next portal is open now);
		// otherwise the player tries again or walks back.
		if (Adventure->GetLastOutcome().bWon)
		{
			AddLine(LOCTEXT("AdventureWon", "You won the level!"), ScreenOwnRowColour);
			AddButton(LOCTEXT("ResultsContinue", "Continue"));
			ButtonActions.Add(ResultsHubAction);
		}
		else
		{
			AddLine(LOCTEXT("AdventureNotWon", "Finish 1st to open the next level."), ScreenDimColour);
			AddButton(LOCTEXT("ResultsRetry", "Retry"));
			ButtonActions.Add(ResultsRestartAction);
			AddButton(LOCTEXT("ResultsReturnToHub", "Return to hub"));
			ButtonActions.Add(ResultsHubAction);
		}
		return;
	}

	AddButton(LOCTEXT("Restart", "Restart"));
	ButtonActions.Add(ResultsRestartAction);
	AddButton(LOCTEXT("ChangeSetup", "Change setup"));
	ButtonActions.Add(ResultsChangeSetupAction);
	AddButton(LOCTEXT("ResultsMainMenu", "Main menu"));
	ButtonActions.Add(ResultsMainMenuAction);
}

void URaceResultsWidget::HandleButton(int32 ButtonIndex)
{
	UGameFlowSubsystem* Flow = GetFlow(this);
	if (!Flow || !ButtonActions.IsValidIndex(ButtonIndex))
	{
		return;
	}

	HideScreen();
	switch (ButtonActions[ButtonIndex])
	{
	case ResultsMainMenuAction:
		Flow->OpenMainMenu(this);
		break;

	case ResultsChangeSetupAction:
		// Back to the main menu map, straight into the race setup with the last choices.
		Flow->OpenMainMenu(this, /*bOpenRaceSetup=*/true);
		break;

	case ResultsHubAction:
		Flow->OpenAdventureHub(this);
		break;

	default:
		// Restart / Retry: the same setup again (same track, same rivals).
		Flow->StartRace(this);
		break;
	}
}

// --- URaceOverlayWidget

TSharedRef<SWidget> URaceOverlayWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* Root = WidgetTree->ConstructWidget<UBorder>();
		Root->SetBrushColor(FLinearColor::Transparent);
		Root->SetHorizontalAlignment(HAlign_Center);
		Root->SetVerticalAlignment(VAlign_Center);
		WidgetTree->RootWidget = Root;

		BigText = WidgetTree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = BigText->GetFont();
		Font.Size = OverlayFontSize;
		BigText->SetFont(Font);
		BigText->SetJustification(ETextJustify::Center);
		Root->SetContent(BigText);

		// Never in the way of the game or of a menu.
		SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	return Super::RebuildWidget();
}

void URaceOverlayWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const ARaceGameState* RaceState = GetWorld() ? GetWorld()->GetGameState<ARaceGameState>() : nullptr;
	if (!BigText || !RaceState)
	{
		return;
	}

	FText Text;
	const float Countdown = RaceState->GetTracker()->GetCountdownRemaining();
	if (Countdown > 0.f)
	{
		bCountdownSeen = true;
		Text = FText::AsNumber(FMath::CeilToInt32(Countdown));
	}
	else if (Countdown == 0.f && bCountdownSeen && GoTime < GoDisplayTime)
	{
		GoTime = FMath::Max(GoTime, 0.f) + InDeltaTime;
		const ARaceVehicle* Vehicle = Cast<ARaceVehicle>(GetOwningPlayerPawn());
		const UHoverMovementComponent* Movement = Vehicle ? Vehicle->GetHoverMovement() : nullptr;
		const bool bPerfectStart = Movement && Movement->GetSimState().DriftBoost.StartBoostCount > 0;
		Text = bPerfectStart ? LOCTEXT("GoPerfect", "GO!\nPERFECT START!") : LOCTEXT("Go", "GO!");
	}
	else if (RaceState->GetRacePhase() == ERacePhase::Racing)
	{
		// Finished, while the others are still driving.
		const FRacerStanding* Standing = RaceState->FindStanding(Cast<ARaceVehicle>(GetOwningPlayerPawn()));
		if (Standing && Standing->bFinished)
		{
			Text = Standing->bMalwareLoss
				? FText::Format(LOCTEXT("FinishMalware", "FINISH\nMALWARE: place {0}"), FText::AsNumber(Standing->Rank))
				: FText::Format(LOCTEXT("Finish", "FINISH\nPlace {0}"), FText::AsNumber(Standing->Rank));
		}
	}
	BigText->SetText(Text);
}

#undef LOCTEXT_NAMESPACE
