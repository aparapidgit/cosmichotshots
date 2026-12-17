// Live tuning and debug switches for vehicles (console variables, dev only use).

#pragma once

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

namespace CosmicHotshots::VehicleCVars
{
	/** Tuning overrides. A negative value means "use the data asset". */
	extern TAutoConsoleVariable<float> RideHeight;
	extern TAutoConsoleVariable<float> HoverFrequency;
	extern TAutoConsoleVariable<float> HoverDamping;
	extern TAutoConsoleVariable<float> Gravity;
	extern TAutoConsoleVariable<float> MaxSpeedKmh;
	extern TAutoConsoleVariable<float> Acceleration;
	extern TAutoConsoleVariable<float> MaxYawRate;
	extern TAutoConsoleVariable<float> YawResponse;
	extern TAutoConsoleVariable<float> LateralGrip;
	extern TAutoConsoleVariable<float> DriftGrip;
	extern TAutoConsoleVariable<float> DriftMinTurn;
	extern TAutoConsoleVariable<float> DriftCriticalAngle;

	/** 1 = acceleration follows the AccelerationBySpeed curve, 0 = the older exponent shape (comparing). */
	extern TAutoConsoleVariable<int32> AccelCurve;

	/** 1 = slipstream bonus behind other cars, 0 = off (comparing). */
	extern TAutoConsoleVariable<int32> Slipstream;
	extern TAutoConsoleVariable<int32> Terrain;
	extern TAutoConsoleVariable<int32> WallStop;
	extern TAutoConsoleVariable<float> AutopilotLateral;
	extern TAutoConsoleVariable<float> AutopilotBoostAt;
	extern TAutoConsoleVariable<int32> AutopilotLine;
	extern TAutoConsoleVariable<int32> AutopilotOffOpenEdge;
	extern TAutoConsoleVariable<float> AutopilotMaxKmh;
	extern TAutoConsoleVariable<float> AutopilotMaxKmhFrom;
	extern TAutoConsoleVariable<float> AutopilotBoostFor;

	/** Start boost overrides (window in s, kick in cm/s). Negative = use the asset. */
	extern TAutoConsoleVariable<float> StartBoostWindow;
	extern TAutoConsoleVariable<float> StartBoostImpulse;

	/** Test helper: a scripted player's car presses the throttle this many seconds before GO. Negative = at GO. */
	extern TAutoConsoleVariable<float> StartThrottleBefore;

	/**
	 * Brake trigger drift feel (human drivers): live overrides of the "Brake Trigger Drift" values of the
	 * vehicle tuning (camera snap: of the camera tuning). Negative = use the asset.
	 */
	extern TAutoConsoleVariable<float> ExpDriftGrip;
	extern TAutoConsoleVariable<float> ExpDriftYawMultiplier;
	extern TAutoConsoleVariable<float> ExpDriftMinTurn;
	extern TAutoConsoleVariable<float> ExpDriftStartKick;
	extern TAutoConsoleVariable<float> ExpBoostExitAlign;
	extern TAutoConsoleVariable<float> ExpDriftStickSlide;
	extern TAutoConsoleVariable<float> ExpDriftStrongYaw;
	extern TAutoConsoleVariable<float> ExpDriftStrongSlide;
	extern TAutoConsoleVariable<float> ExpDriftStrongCharge;
	extern TAutoConsoleVariable<float> ExpDriftKeepSpeed;
	extern TAutoConsoleVariable<float> ExpCameraSnapTime;
	extern TAutoConsoleVariable<float> ExpCameraSnapLag;

	/** 1 = the boost meter is always full (tuning boosts without having to drift first). */
	extern TAutoConsoleVariable<int32> InfiniteBoost;

	/** 1 = draw hover traces and print vehicle state on screen. */
	extern TAutoConsoleVariable<int32> DebugDraw;

	/** Seconds of simulation time between state lines in the log. 0 = off. */
	extern TAutoConsoleVariable<float> LogInterval;

	/** Test helper: quit the game after this many seconds of simulation time. 0 = off. */
	extern TAutoConsoleVariable<float> AutoQuitTime;

	/** Test helper: spawn a stationary dummy car this far ahead of the player (cm). 0 = off. */
	extern TAutoConsoleVariable<float> SpawnDummyAhead;

	/** Test helper: sideways offset of the dummy car (cm, positive = to the right). */
	extern TAutoConsoleVariable<float> DummyLateralOffset;

	/** Test helper: roster index of the character given to the player's car at start. Negative = leave as is. */
	extern TAutoConsoleVariable<int32> PlayerCharacter;

	/** Test helper: roster index of the character given to the dummy car. Negative = project default. */
	extern TAutoConsoleVariable<int32> DummyCharacter;

	/** Test helper: the dummy car is turned by this many degrees (90 = side on to the player). */
	extern TAutoConsoleVariable<float> DummyYawOffset;

	/**
	 * Test helper: number of test bots (0..7) placed on the free grid slots at the start. They drive the
	 * test autopilot, each with its own line and throttle. NOT the race AI.
	 */
	extern TAutoConsoleVariable<int32> TestBots;

	/** Test helper: roster index of the character every test bot gets. Negative = one after the other through the roster. */
	extern TAutoConsoleVariable<int32> BotCharacter;

	/** Test helper: grid slot (0 = pole) the first player starts from. Negative = normal order. Read in the first tick of the race (-ExecCmds, or the console before the level starts). */
	extern TAutoConsoleVariable<int32> PlayerGridSlot;

	/** Test helper: max-speed multiplier added to the player's modifier stack at 2 s (1 s fade in, 2 s hold, 1 s fade out). 0 = off. */
	extern TAutoConsoleVariable<float> TestSpeedModifier;

	/** Test helper: boost meter value (0..1) given to the player's car at start. Negative = leave as is. */
	extern TAutoConsoleVariable<float> StartBoostCharge;

	/** Test helper: at this simulation time (s) the player's car is thrown far off the track once (it must be put back). 0 = off. */
	extern TAutoConsoleVariable<float> StrandPlayerAt;

	/** Test helper: the player's car starts as a ghost for this many seconds (it passes through other cars). 0 = off. */
	extern TAutoConsoleVariable<float> StartGhostTime;

	/** Test helper: the player's car starts with a Shield (item) for this many seconds, without its Ram bonus. 0 = off. */
	extern TAutoConsoleVariable<float> StartShieldTime;

	/** Test helper: from this simulation time (s) the scripted player holds the reset button for HoldResetFor seconds. 0 = off. */
	extern TAutoConsoleVariable<float> HoldResetAt;
	extern TAutoConsoleVariable<float> HoldResetFor;

	/** Test helper: take one screenshot at this simulation time (seconds). 0 = off. */
	extern TAutoConsoleVariable<float> ScreenshotTime;

	/** Test helper: ignore the driver and feed a fixed input sequence. 1 = drive test, 2 = drift and boost test, 3 = wall hit test, 4 = close pass, 5 = overtake, 6 = autopilot laps. */
	extern TAutoConsoleVariable<int32> ScriptedInput;

	/** Returns the console override when it is set (>= 0), otherwise the data asset value. */
	inline float Resolve(const TAutoConsoleVariable<float>& CVar, float AssetValue)
	{
		const float Override = CVar.GetValueOnGameThread();
		return Override >= 0.f ? Override : AssetValue;
	}
}
