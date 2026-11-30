// Brake trigger drift (developer decision): a human driver drifts with the brake input (L2 / S key).
//   - throttle held, one press                 = drift to the side the stick points while the press is
//                                                held (stick centred: the drift waits for the stick,
//                                                without braking),
//   - throttle released, one press (held)      = gentle slowing down (a fraction of the brake),
//   - throttle released, two quick presses     = full brake while the second press is held,
//   - letting go ends a drift at once; pressing again (with throttle) within StrongWindow (0.5 s) of
//     that brings the drift back as a STRONG drift (bigger angle, faster slide, faster boost charge),
//     to the same side, or to the other side if the stick points there.
// It turns the brake axis, throttle and stick into the vehicle's brake and drift-left / drift-right
// inputs; the car with it also gets the brake-trigger drift feel (UHoverMovementComponent::SetTriggerDriftFeel).
// The numbers live in DA_DrivingInput (UDrivingInputConfig, "Brake Trigger Drift"); the console variables
// ch.Input.TriggerDrift.* override them live (negative = the asset).

#pragma once

#include "CoreMinimal.h"

class UDrivingInputConfig;

/** Per-player state of the brake trigger drift. */
class FTriggerDriftInput
{
public:
	/** Where the numbers come from. Null = the class defaults of UDrivingInputConfig. */
	void SetConfig(const UDrivingInputConfig* InConfig);

	/**
	 * Feeds this frame's brake axis (0..1), throttle (0..1) and stick (-1..1) and returns what the car gets.
	 * @param Now  a clock in seconds (real time, so pausing does not break a double press)
	 */
	void Update(float BrakeAxis, float Throttle, float Steer, double Now, float& OutBrake, bool& bOutDriftLeft, bool& bOutDriftRight);

	/** Forget any press in progress (e.g. when the player's car changes). */
	void Reset();

	/**
	 * True while the running drift is a STRONG drift: it came back from a press (with throttle) soon
	 * after letting go of the previous drift (ch.Input.TriggerDrift.StrongWindow).
	 */
	bool IsStrongDrift() const { return Mode == EMode::Drift && bStrongDrift; }

private:
	/** The numbers in use: the config asset's values with the console overrides applied. */
	struct FSettings
	{
		float DoubleTapTime = 0.f;
		float SlowBrakeShare = 0.f;
		float ThrottleThreshold = 0.f;
		float SteerThreshold = 0.f;
		float StrongWindow = 0.f;
	};
	FSettings GetSettings() const;

	/** Diagnostic line on screen and in the log (ch.Input.TriggerDrift.Debug). */
	static void Report(const FString& Text);

	const UDrivingInputConfig* Config = nullptr;

	enum class EMode : uint8
	{
		None,
		/** First press: gentle slowing down. */
		Slow,
		/** Second quick press without throttle. */
		FullBrake,
		/** Second quick press with throttle, stick still centred: waiting for a side. */
		DriftWaitingForStick,
		/** Drifting to DriftDirection while the second press is held. */
		Drift,
	};

	EMode Mode = EMode::None;
	bool bPressed = false;
	/** When the last single press began; a second press soon after it is a double press. */
	double LastPressTime = TNumericLimits<double>::Lowest();
	/** -1 = left, +1 = right. Picked by the stick when the drift starts. */
	float DriftDirection = 0.f;
	/**
	 * When the last drift ended (trigger let go) and to which side it went. A new press with throttle
	 * within StrongWindow brings that drift back as a strong drift.
	 */
	double LastDriftEndTime = TNumericLimits<double>::Lowest();
	float LastDriftDirection = 0.f;
	bool bStrongDrift = false;

	// Diagnostics (ch.Input.TriggerDrift.Debug): why a press did what it did.
	/** When the previous press began (kept even after a double press, unlike LastPressTime). */
	double PreviousPressStart = TNumericLimits<double>::Lowest();
	/** Lowest trigger value since the trigger last counted as released (shows a too-shallow release). */
	float LowestSinceRelease = 1.f;
	/** Lowest trigger value during the current press, and whether a shallow dip was already reported. */
	float LowestWhilePressed = 1.f;
	bool bDipReported = false;
};
