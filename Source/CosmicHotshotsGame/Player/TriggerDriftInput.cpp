#include "Player/TriggerDriftInput.h"

#include "CosmicHotshotsGame.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Input/DrivingInputConfig.h"
#include "Misc/AutomationTest.h"

namespace
{
	// Live overrides of the DA_DrivingInput values. Negative = use the asset.
	constexpr float UseAssetValue = -1.f;

	TAutoConsoleVariable<float> CVarDoubleTapTime(
		TEXT("ch.Input.TriggerDrift.DoubleTapTime"), UseAssetValue,
		TEXT("Override: seconds between two brake presses (no throttle) that count as a double press = full brake. Negative = DA_DrivingInput."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarSlowBrake(
		TEXT("ch.Input.TriggerDrift.SlowBrake"), UseAssetValue,
		TEXT("Override: share of the full brake (0..1) one press without throttle gives. Negative = DA_DrivingInput."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarSteerThreshold(
		TEXT("ch.Input.TriggerDrift.SteerThreshold"), UseAssetValue,
		TEXT("Override: how far (0..1) the stick must point to one side to pick a drift's side. Negative = DA_DrivingInput."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarThrottleThreshold(
		TEXT("ch.Input.TriggerDrift.ThrottleThreshold"), UseAssetValue,
		TEXT("Override: throttle (0..1) held on a brake press that makes it a drift. Negative = DA_DrivingInput."), ECVF_Cheat);

	TAutoConsoleVariable<float> CVarStrongWindow(
		TEXT("ch.Input.TriggerDrift.StrongWindow"), UseAssetValue,
		TEXT("Override: seconds after letting go of a drift in which a new press brings it back as a strong drift. Negative = DA_DrivingInput."), ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarTriggerDriftDebug(
		TEXT("ch.Input.TriggerDrift.Debug"), 0,
		TEXT("1 = print on screen and to the log what each brake-trigger press did and why (TRIGGERDRIFT lines)."), ECVF_Cheat);

	float ResolveValue(const TAutoConsoleVariable<float>& CVar, float AssetValue)
	{
		const float Override = CVar.GetValueOnGameThread();
		return Override >= 0.f ? Override : AssetValue;
	}

	// How long each diagnostic line stays on screen.
	constexpr float DebugMessageSeconds = 4.f;

	// The trigger is analog: it counts as pressed above the first value and as released below the second,
	// so a trigger resting halfway does not flicker between pressed and released.
	constexpr float PressThreshold = 0.5f;
	constexpr float ReleaseThreshold = 0.3f;
	// Diagnostics only: a press that eased below PressThreshold and came back above this was meant as a second tap.
	constexpr float DipReturnThreshold = 0.8f;
}

void FTriggerDriftInput::SetConfig(const UDrivingInputConfig* InConfig)
{
	Config = InConfig;
}

FTriggerDriftInput::FSettings FTriggerDriftInput::GetSettings() const
{
	const UDrivingInputConfig* Source = Config ? Config : GetDefault<UDrivingInputConfig>();
	FSettings Settings;
	Settings.DoubleTapTime = ResolveValue(CVarDoubleTapTime, Source->DoubleTapTime);
	Settings.SlowBrakeShare = FMath::Clamp(ResolveValue(CVarSlowBrake, Source->SlowBrakeShare), 0.f, 1.f);
	Settings.ThrottleThreshold = ResolveValue(CVarThrottleThreshold, Source->DriftThrottleThreshold);
	Settings.SteerThreshold = ResolveValue(CVarSteerThreshold, Source->DriftSteerThreshold);
	Settings.StrongWindow = ResolveValue(CVarStrongWindow, Source->StrongDriftWindow);
	return Settings;
}

void FTriggerDriftInput::Report(const FString& Text)
{
#if !UE_BUILD_SHIPPING
	if (CVarTriggerDriftDebug.GetValueOnGameThread() == 0)
	{
		return;
	}
	UE_LOG(LogCosmicVehicle, Log, TEXT("TRIGGERDRIFT %s"), *Text);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, DebugMessageSeconds, FColor::Yellow, FString::Printf(TEXT("L2: %s"), *Text));
	}
#endif
}

void FTriggerDriftInput::Reset()
{
	Mode = EMode::None;
	bPressed = false;
	LastPressTime = TNumericLimits<double>::Lowest();
	DriftDirection = 0.f;
	LastDriftEndTime = TNumericLimits<double>::Lowest();
	LastDriftDirection = 0.f;
	bStrongDrift = false;
	PreviousPressStart = TNumericLimits<double>::Lowest();
	LowestSinceRelease = 1.f;
	LowestWhilePressed = 1.f;
	bDipReported = false;
}

void FTriggerDriftInput::Update(float BrakeAxis, float Throttle, float Steer, double Now, float& OutBrake, bool& bOutDriftLeft, bool& bOutDriftRight)
{
	const float Axis = FMath::Clamp(BrakeAxis, 0.f, 1.f);
	const FSettings Settings = GetSettings();
	const float SteerThreshold = Settings.SteerThreshold;
	const float DoubleTapTime = Settings.DoubleTapTime;
	const float ThrottleThreshold = Settings.ThrottleThreshold;
	const double SinceDriftEnded = Now - LastDriftEndTime;
	const bool bStrongWindowOpen = SinceDriftEnded <= Settings.StrongWindow;

	if (!bPressed && Axis >= PressThreshold && Throttle >= ThrottleThreshold && bStrongWindowOpen)
	{
		// Pressed again (with throttle) soon after letting go of a drift: back into that drift, now strong.
		bPressed = true;
		bStrongDrift = true;
		Mode = EMode::Drift;
		// The same side as the drift before, unless the stick now points clearly to the other side.
		const float StickSide = FMath::Abs(Steer) >= SteerThreshold ? FMath::Sign(Steer) : 0.f;
		const bool bReversed = StickSide != 0.f && StickSide != LastDriftDirection;
		DriftDirection = bReversed ? StickSide : LastDriftDirection;
		LastDriftEndTime = TNumericLimits<double>::Lowest();
		LastPressTime = TNumericLimits<double>::Lowest();
		Report(FString::Printf(TEXT("press -> STRONG DRIFT %s%s (pressed again %.2f s after the drift ended)"),
			DriftDirection > 0.f ? TEXT("RIGHT") : TEXT("LEFT"), bReversed ? TEXT(", turned by the stick") : TEXT(""), SinceDriftEnded));
		PreviousPressStart = Now;
		LowestWhilePressed = Axis;
		bDipReported = false;
	}
	else if (!bPressed && Axis >= PressThreshold)
	{
		bPressed = true;
		const bool bDoublePress = Now - LastPressTime <= DoubleTapTime;
		if (Throttle >= ThrottleThreshold)
		{
			// Throttle held = the player wants to keep going: one press drifts. Without throttle the trigger
			// only slows down or brakes, so a drift can never turn into a brake by accident, nor the other way.
			Mode = EMode::DriftWaitingForStick;
			bStrongDrift = false;
			LastPressTime = TNumericLimits<double>::Lowest();
		}
		else if (bDoublePress)
		{
			Mode = EMode::FullBrake;
			// A third quick press starts over as a single press, it does not chain double presses.
			LastPressTime = TNumericLimits<double>::Lowest();
		}
		else
		{
			Mode = EMode::Slow;
			LastPressTime = Now;
		}

		const double SincePrevious = Now - PreviousPressStart;
		Report(FString::Printf(TEXT("press -> %s | throttle %.2f (drift needs %.2f) | since previous press %.2f s (double press within %.2f s) | trigger went down to %.2f between presses | stick %.2f"),
			Mode == EMode::DriftWaitingForStick ? TEXT("DRIFT (throttle held)")
				: Mode == EMode::FullBrake ? TEXT("FULL BRAKE (second quick press, no throttle)")
				: (SincePrevious <= DoubleTapTime ? TEXT("SLOW (third press starts over)") : TEXT("SLOW (single press, no throttle)")),
			Throttle, ThrottleThreshold, SincePrevious < 100.0 ? SincePrevious : -1.0, DoubleTapTime, LowestSinceRelease, Steer));
		PreviousPressStart = Now;
		LowestWhilePressed = Axis;
		bDipReported = false;
	}
	else if (bPressed && Axis <= ReleaseThreshold)
	{
		bPressed = false;
		LowestSinceRelease = Axis;
		if (Mode == EMode::Drift)
		{
			// Letting go ends the drift at once; a quick new press (see above) brings it back as a strong drift.
			LastDriftEndTime = Now;
			LastDriftDirection = DriftDirection;
		}
		Mode = EMode::None;
		bStrongDrift = false;
	}
	else if (bPressed)
	{
		// A quick second tap where the trigger never went low enough counts as nothing: say so once.
		LowestWhilePressed = FMath::Min(LowestWhilePressed, Axis);
		if (!bDipReported && LowestWhilePressed < PressThreshold && Axis >= DipReturnThreshold)
		{
			bDipReported = true;
			Report(FString::Printf(TEXT("trigger eased to %.2f and was pressed again, but it must drop below %.2f to count as released: no second press"),
				LowestWhilePressed, ReleaseThreshold));
		}
	}
	else
	{
		LowestSinceRelease = FMath::Min(LowestSinceRelease, Axis);
	}

	// The drift's side comes from the stick: at once if it already points somewhere, otherwise as soon as it does.
	if (Mode == EMode::DriftWaitingForStick && FMath::Abs(Steer) >= SteerThreshold)
	{
		Mode = EMode::Drift;
		DriftDirection = Steer > 0.f ? 1.f : -1.f;
		Report(FString::Printf(TEXT("drift side picked: %s (the car starts drifting only above the minimum drift speed)"),
			DriftDirection > 0.f ? TEXT("RIGHT") : TEXT("LEFT")));
	}

	OutBrake = 0.f;
	bOutDriftLeft = false;
	bOutDriftRight = false;
	switch (Mode)
	{
	case EMode::Slow:
		OutBrake = Axis * Settings.SlowBrakeShare;
		break;
	case EMode::FullBrake:
		OutBrake = Axis;
		break;
	case EMode::Drift:
		// The drift lasts while the second press is held; the stick then only widens or tightens it.
		bOutDriftLeft = DriftDirection < 0.f;
		bOutDriftRight = DriftDirection > 0.f;
		break;
	case EMode::DriftWaitingForStick:
	case EMode::None:
		break;
	}
}

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTriggerDriftInputTest, "CosmicHotshots.Input.TriggerDrift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTriggerDriftInputTest::RunTest(const FString& Parameters)
{
	const UDrivingInputConfig* Defaults = GetDefault<UDrivingInputConfig>();
	const float SlowBrake = Defaults->SlowBrakeShare;
	const float TapTime = Defaults->DoubleTapTime;
	const float StrongWindow = Defaults->StrongDriftWindow;
	float Brake = 0.f;
	bool bLeft = false;
	bool bRight = false;

	constexpr float NoThrottle = 0.f;
	constexpr float FullThrottle = 1.f;
	FTriggerDriftInput Scheme;

	// No throttle, single press: gentle slowing down, nothing else (even with the stick to one side).
	Scheme.Update(1.f, NoThrottle, -1.f, 10.0, Brake, bLeft, bRight);
	TestEqual(TEXT("single press without throttle slows down"), Brake, SlowBrake);
	TestFalse(TEXT("single press without throttle does not drift"), bLeft || bRight);
	Scheme.Update(0.f, NoThrottle, 0.f, 10.1, Brake, bLeft, bRight);
	TestEqual(TEXT("release stops braking"), Brake, 0.f);

	// No throttle, quick second press: full brake, even with the stick to one side.
	Scheme.Update(1.f, NoThrottle, -1.f, 10.2, Brake, bLeft, bRight);
	TestEqual(TEXT("double press without throttle brakes fully"), Brake, 1.f);
	TestFalse(TEXT("double press without throttle does not drift"), bLeft || bRight);
	Scheme.Update(0.f, NoThrottle, 0.f, 10.5, Brake, bLeft, bRight);

	// Throttle held, ONE press with the stick to the left: drift left while held, no brake.
	Scheme.Reset();
	Scheme.Update(1.f, FullThrottle, -0.8f, 20.0, Brake, bLeft, bRight);
	TestTrue(TEXT("one press + throttle + stick left drifts left"), bLeft && !bRight);
	TestEqual(TEXT("drifting does not brake"), Brake, 0.f);
	// Counter-steering during the drift keeps the drift's direction.
	Scheme.Update(1.f, FullThrottle, 0.9f, 20.6, Brake, bLeft, bRight);
	TestTrue(TEXT("drift keeps its direction while held"), bLeft && !bRight);
	TestFalse(TEXT("a first-press drift is not strong"), Scheme.IsStrongDrift());
	// Let go: the drift ends at once.
	Scheme.Update(0.f, FullThrottle, 0.9f, 20.7, Brake, bLeft, bRight);
	TestFalse(TEXT("letting go ends the drift at once"), bLeft || bRight);
	// Pressed again within the strong window, stick centred: back into the same drift, now strong.
	Scheme.Update(1.f, FullThrottle, 0.f, 20.7 + StrongWindow * 0.5, Brake, bLeft, bRight);
	TestTrue(TEXT("quick new press with the stick centred keeps the drift's side"), bLeft && !bRight);
	TestTrue(TEXT("quick new press makes the drift strong"), Scheme.IsStrongDrift());
	TestEqual(TEXT("strong drift does not brake"), Brake, 0.f);
	// Let go: the strong drift ends at once too.
	Scheme.Update(0.f, FullThrottle, 0.f, 21.0, Brake, bLeft, bRight);
	TestFalse(TEXT("letting go ends the strong drift"), bLeft || bRight);
	TestFalse(TEXT("the ended drift is no longer strong"), Scheme.IsStrongDrift());
	// Pressed again quickly with the stick to the other side: a strong drift to that side.
	Scheme.Update(1.f, FullThrottle, 0.9f, 21.1, Brake, bLeft, bRight);
	TestTrue(TEXT("quick new press with the stick the other way turns the drift"), bRight && !bLeft);
	TestTrue(TEXT("the turned drift is strong"), Scheme.IsStrongDrift());
	Scheme.Update(0.f, FullThrottle, 0.f, 21.2, Brake, bLeft, bRight);
	// Pressed again too late: a normal drift (the stick picks the side again).
	Scheme.Update(1.f, FullThrottle, 0.8f, 21.2 + StrongWindow + 0.1, Brake, bLeft, bRight);
	TestTrue(TEXT("late new press is a normal drift to the stick's side"), bRight && !bLeft);
	TestFalse(TEXT("late new press is not strong"), Scheme.IsStrongDrift());
	Scheme.Update(0.f, FullThrottle, 0.f, 22.5, Brake, bLeft, bRight);
	// Without throttle a quick new press does not bring the drift back: it slows down.
	Scheme.Update(1.f, NoThrottle, 0.f, 22.6, Brake, bLeft, bRight);
	TestFalse(TEXT("quick new press without throttle does not drift"), bLeft || bRight);
	TestEqual(TEXT("quick new press without throttle slows down"), Brake, SlowBrake);
	Scheme.Update(0.f, NoThrottle, 0.f, 22.7, Brake, bLeft, bRight);

	// Throttle held, stick centred on the press: no brake, the drift waits for the stick.
	Scheme.Update(1.f, FullThrottle, 0.f, 30.0, Brake, bLeft, bRight);
	TestEqual(TEXT("waiting drift does not brake"), Brake, 0.f);
	TestFalse(TEXT("waiting drift has no side yet"), bLeft || bRight);
	Scheme.Update(1.f, FullThrottle, 0.6f, 30.1, Brake, bLeft, bRight);
	TestTrue(TEXT("stick to the right starts the waiting drift to the right"), bRight && !bLeft);
	Scheme.Update(0.f, FullThrottle, 0.f, 30.5, Brake, bLeft, bRight);

	// No throttle, second press too late: just another single press.
	Scheme.Update(1.f, NoThrottle, 0.f, 40.0, Brake, bLeft, bRight);
	Scheme.Update(0.f, NoThrottle, 0.f, 40.1, Brake, bLeft, bRight);
	Scheme.Update(1.f, NoThrottle, -1.f, 40.0 + TapTime + 0.1, Brake, bLeft, bRight);
	TestFalse(TEXT("slow second press does not drift"), bLeft || bRight);
	TestEqual(TEXT("slow second press slows down"), Brake, SlowBrake);

	return true;
}

#endif
