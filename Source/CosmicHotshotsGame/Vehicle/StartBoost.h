// Start boost: a perfectly timed throttle at the start of a race gives an instant kick of speed.
//
// The press that counts is the last one before GO: it must start inside the short window just before GO
// and be held until GO. Pressing earlier (and holding through GO) or after GO gives nothing. The boost meter
// is not touched. Fed once per fixed physics step while the race is locked, then asked once on the first
// race step, so the result is the same at every frame rate.

#pragma once

#include "CoreMinimal.h"

enum class EStartBoostResult : uint8
{
	/** No countdown seen (no race, or a race without countdown): no start boost and nothing to report. */
	None,
	/** Pressed inside the window and held until GO. */
	Perfect,
	/** Held at GO, but the press began before the window. */
	Early,
	/** Throttle not held at GO. */
	Late,
};

struct FStartBoostTiming
{
	/** Seconds before GO in which the press has to start. */
	float Window = 0.3f;
	/** Throttle at or above this counts as pressed. */
	float ThrottleThreshold = 0.5f;

	/**
	 * One physics step before the start. TimeToStart = seconds until GO, negative while the start time
	 * is not known yet (a press then counts as too early).
	 */
	void StepLocked(float Throttle, float TimeToStart);

	/** The first step of the race. Returns the result once; later calls return None. */
	EStartBoostResult TakeStart();

	/** Seconds before GO at which the press that counts began (for the log). */
	float GetPressLead() const { return PressLead; }

	void Reset()
	{
		const float KeptWindow = Window;
		const float KeptThreshold = ThrottleThreshold;
		*this = FStartBoostTiming();
		Window = KeptWindow;
		ThrottleThreshold = KeptThreshold;
	}

private:
	bool bHeld = false;
	bool bPressInWindow = false;
	bool bCountdownSeen = false;
	bool bTaken = false;
	float PressLead = -1.f;
};

inline void FStartBoostTiming::StepLocked(float Throttle, float TimeToStart)
{
	if (bTaken)
	{
		return;
	}
	if (TimeToStart > 0.f)
	{
		bCountdownSeen = true;
	}
	const bool bNowHeld = Throttle >= ThrottleThreshold;
	if (bNowHeld && !bHeld)
	{
		bPressInWindow = TimeToStart >= 0.f && TimeToStart <= Window;
		PressLead = TimeToStart;
	}
	bHeld = bNowHeld;
}

inline EStartBoostResult FStartBoostTiming::TakeStart()
{
	if (bTaken)
	{
		return EStartBoostResult::None;
	}
	bTaken = true;
	if (!bCountdownSeen)
	{
		return EStartBoostResult::None;
	}
	if (!bHeld)
	{
		return EStartBoostResult::Late;
	}
	return bPressInWindow ? EStartBoostResult::Perfect : EStartBoostResult::Early;
}
