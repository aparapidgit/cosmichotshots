#include "Vehicle/VehicleDebug.h"

namespace CosmicHotshots::VehicleCVars
{
	static constexpr float UseAssetValue = -1.f;

	TAutoConsoleVariable<float> RideHeight(
		TEXT("ch.Vehicle.RideHeight"), UseAssetValue,
		TEXT("Override hover ride height in cm. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> HoverFrequency(
		TEXT("ch.Vehicle.HoverFrequency"), UseAssetValue,
		TEXT("Override hover spring frequency in Hz. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> HoverDamping(
		TEXT("ch.Vehicle.HoverDamping"), UseAssetValue,
		TEXT("Override hover damping ratio. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> Gravity(
		TEXT("ch.Vehicle.Gravity"), UseAssetValue,
		TEXT("Override vehicle gravity in cm/s^2. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> MaxSpeedKmh(
		TEXT("ch.Vehicle.MaxSpeed"), UseAssetValue,
		TEXT("Override top speed in km/h. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> Acceleration(
		TEXT("ch.Vehicle.Acceleration"), UseAssetValue,
		TEXT("Override forward acceleration in cm/s^2. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> MaxYawRate(
		TEXT("ch.Vehicle.MaxYawRate"), UseAssetValue,
		TEXT("Override turn rate in degrees per second. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> YawResponse(
		TEXT("ch.Vehicle.YawResponse"), UseAssetValue,
		TEXT("Override steering response in 1/s. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> LateralGrip(
		TEXT("ch.Vehicle.LateralGrip"), UseAssetValue,
		TEXT("Override sideways grip in 1/s. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> DriftCriticalAngle(
		TEXT("ch.Vehicle.DriftCriticalAngle"), UseAssetValue,
		TEXT("Override the critical drift slip angle in degrees. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> DriftGrip(
		TEXT("ch.Vehicle.DriftGrip"), UseAssetValue,
		TEXT("Override sideways grip while drifting in 1/s. Negative = use the tuning data asset."), ECVF_Cheat);

	// Brake trigger drift feel (human drivers): live overrides of the "Brake Trigger Drift" tuning values.
	// Negative = use the tuning data asset.
	TAutoConsoleVariable<float> ExpDriftGrip(
		TEXT("ch.Input.TriggerDrift.DriftGrip"), UseAssetValue,
		TEXT("Override TriggerDriftGrip (sideways grip in a drift, 1/s). With DriftYaw it sets the angle the drift holds; too little grip and the slide grows past the critical angle. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpDriftYawMultiplier(
		TEXT("ch.Input.TriggerDrift.DriftYaw"), UseAssetValue,
		TEXT("Override TriggerDriftYawMultiplier (turn rate multiplier in a drift). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpDriftMinTurn(
		TEXT("ch.Input.TriggerDrift.DriftMinTurn"), UseAssetValue,
		TEXT("Override TriggerDriftMinTurn (share of the full drift turn with the stick fully against the drift, 0..1). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpDriftStartKick(
		TEXT("ch.Input.TriggerDrift.DriftKick"), UseAssetValue,
		TEXT("Override DriftStartKick (turn rate in degrees per second added when a drift starts). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpBoostExitAlign(
		TEXT("ch.Input.TriggerDrift.BoostExitAlign"), UseAssetValue,
		TEXT("Override DriftBoostExitAlign (share 0..1 of the slide a boost started in a drift turns into the nose's direction). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpDriftStickSlide(
		TEXT("ch.Input.TriggerDrift.DriftSlide"), UseAssetValue,
		TEXT("Override DriftStickSlide (sideways push in cm/s2 at full stick in a drift; 0 = off). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpDriftStrongYaw(
		TEXT("ch.Input.TriggerDrift.StrongYaw"), UseAssetValue,
		TEXT("Override StrongDriftYawScale (strong drift turn rate = drift's times this). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpDriftStrongSlide(
		TEXT("ch.Input.TriggerDrift.StrongSlide"), UseAssetValue,
		TEXT("Override StrongDriftSlideScale (strong drift slide = drift's times this). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpDriftStrongCharge(
		TEXT("ch.Input.TriggerDrift.StrongCharge"), UseAssetValue,
		TEXT("Override StrongDriftChargeScale (strong drift fills the boost meter this many times faster). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpDriftKeepSpeed(
		TEXT("ch.Input.TriggerDrift.DriftKeepSpeed"), UseAssetValue,
		TEXT("Override DriftKeepSpeed (share 0..1 of the speed a drift loses given back; 1 = no loss, 0 = the drift slows the car). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpCameraSnapTime(
		TEXT("ch.Input.TriggerDrift.CameraSnapTime"), UseAssetValue,
		TEXT("Override DriftExitSnapTime of the camera tuning (seconds the camera follows faster after a boost pulled the car out of a drift). Negative = use the asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> ExpCameraSnapLag(
		TEXT("ch.Input.TriggerDrift.CameraSnapLag"), UseAssetValue,
		TEXT("Override DriftExitSnapLagScale of the camera tuning (how many times faster it catches up at the start of that snap). Negative = use the asset."), ECVF_Cheat);

	TAutoConsoleVariable<int32> Slipstream(
		TEXT("ch.Vehicle.Slipstream"), 1,
		TEXT("1 = a car close behind another one builds a slipstream bonus (top speed, acceleration). 0 = off (for comparing)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> Terrain(
		TEXT("ch.Vehicle.Terrain"), 1,
		TEXT("1 = slow ground beside the road (grass, snow, mud, water) slows the car and lets it sink. 0 = it drives like the road (for comparing)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> WallStop(
		TEXT("ch.Vehicle.WallStop"), 1,
		TEXT("1 = a head-on hit of a wall or object stops the car on the spot and a side contact turns its nose away from the wall. 0 = the bounce off the wall from before (for comparing)."), ECVF_Cheat);

	TAutoConsoleVariable<float> StartBoostWindow(
		TEXT("ch.Vehicle.StartBoost.Window"), UseAssetValue,
		TEXT("Override the start boost window: seconds before GO in which the throttle press must begin. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> StartBoostImpulse(
		TEXT("ch.Vehicle.StartBoost.Impulse"), UseAssetValue,
		TEXT("Override the start boost kick in cm/s. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> StrandPlayerAt(
		TEXT("ch.Test.StrandPlayerAt"), 0.f,
		TEXT("Test helper: at this simulation time (s) the player's car is thrown far off the track once (it must be put back). 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> StartGhostTime(
		TEXT("ch.Test.StartGhostTime"), 0.f,
		TEXT("Test helper: the player's car starts as a ghost for this many seconds (it passes through other cars, as after being put back on the track). 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> StartShieldTime(
		TEXT("ch.Test.StartShieldTime"), 0.f,
		TEXT("Test helper: the player's car starts with a Shield (item) for this many seconds, without its Ram bonus. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> HoldResetAt(
		TEXT("ch.Test.HoldResetAt"), 0.f,
		TEXT("Test helper: from this simulation time (s) the scripted player holds the reset button for ch.Test.HoldResetFor seconds. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> HoldResetFor(
		TEXT("ch.Test.HoldResetFor"), 1.5f,
		TEXT("Test helper: seconds the scripted player holds the reset button (see ch.Test.HoldResetAt)."), ECVF_Cheat);

	TAutoConsoleVariable<float> StartThrottleBefore(
		TEXT("ch.Test.StartThrottleBefore"), -1.f,
		TEXT("Test helper: a scripted player's car presses the throttle this many seconds before GO (start boost). Negative = only at GO."), ECVF_Cheat);

	TAutoConsoleVariable<int32> AccelCurve(
		TEXT("ch.Vehicle.AccelCurve"), 1,
		TEXT("1 = forward acceleration follows the tuning asset's AccelerationBySpeed curve. 0 = the older AccelFalloffExponent shape (for comparing)."), ECVF_Cheat);

	TAutoConsoleVariable<float> DriftMinTurn(
		TEXT("ch.Vehicle.DriftMinTurn"), UseAssetValue,
		TEXT("Override the share of the full turn a drifting car makes with the steering fully against the drift (0..1). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<int32> InfiniteBoost(
		TEXT("ch.Vehicle.InfiniteBoost"), 0,
		TEXT("1 = the boost meter is always full."), ECVF_Cheat);

	TAutoConsoleVariable<int32> DebugDraw(
		TEXT("ch.Debug.Vehicle"), 0,
		TEXT("1 = draw hover traces and print vehicle state on screen."), ECVF_Cheat);

	TAutoConsoleVariable<float> LogInterval(
		TEXT("ch.Debug.VehicleLog"), 0.f,
		TEXT("Seconds of simulation time between vehicle state lines in the log. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> AutoQuitTime(
		TEXT("ch.Test.AutoQuitTime"), 0.f,
		TEXT("Test helper: quit after this many seconds of simulation time. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> SpawnDummyAhead(
		TEXT("ch.Test.SpawnDummyAhead"), 0.f,
		TEXT("Test helper: spawn a stationary dummy car this far ahead of the player in cm. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> DummyLateralOffset(
		TEXT("ch.Test.DummyLateralOffset"), 0.f,
		TEXT("Test helper: sideways offset of the dummy car in cm (positive = to the right)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> PlayerCharacter(
		TEXT("ch.Test.PlayerCharacter"), -1,
		TEXT("Test helper: roster index of the character given to the player's car at start. Negative = leave as is."), ECVF_Cheat);

	TAutoConsoleVariable<int32> DummyCharacter(
		TEXT("ch.Test.DummyCharacter"), -1,
		TEXT("Test helper: roster index of the character given to the dummy car. Negative = project default."), ECVF_Cheat);

	TAutoConsoleVariable<int32> TestBots(
		TEXT("ch.Test.Bots"), 0,
		TEXT("Test helper: number of test bots (0..7) on the free grid slots, driving the test autopilot. Read in the first tick of the race (set it with -ExecCmds or in the console before the level starts)."), ECVF_Cheat);

	TAutoConsoleVariable<float> DummyYawOffset(
		TEXT("ch.Test.DummyYawOffset"), 0.f,
		TEXT("Test helper: the dummy car is turned by this many degrees (90 = side on to the player)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> BotCharacter(
		TEXT("ch.Test.BotCharacter"), -1,
		TEXT("Test helper: roster index of the character every test bot gets. Negative = one after the other through the roster."), ECVF_Cheat);

	TAutoConsoleVariable<int32> PlayerGridSlot(
		TEXT("ch.Test.PlayerGridSlot"), -1,
		TEXT("Test helper: grid slot (0 = pole) the first player starts from. Negative = normal order. Read in the first tick of the race (-ExecCmds, or the console before the level starts)."), ECVF_Cheat);

	TAutoConsoleVariable<float> TestSpeedModifier(
		TEXT("ch.Test.SpeedModifier"), 0.f,
		TEXT("Test helper: max-speed multiplier added to the player's modifier stack at 2 s (1 s fade in, 2 s hold, 1 s fade out). 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> StartBoostCharge(
		TEXT("ch.Test.StartBoostCharge"), -1.f,
		TEXT("Test helper: boost meter value (0..1) given to the player's car at start. Negative = leave as is."), ECVF_Cheat);

	TAutoConsoleVariable<float> ScreenshotTime(
		TEXT("ch.Test.ScreenshotTime"), 0.f,
		TEXT("Test helper: take one screenshot at this simulation time in seconds. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> AutopilotLateral(
		TEXT("ch.Test.AutopilotLateral"), 0.f,
		TEXT("Test helper: the scripted autopilot (ch.Test.ScriptedInput 6 or 9) drives this far (cm) to the right of the track line; negative = to the left. Past the road's half width it drives on the slow ground beside the road."), ECVF_Cheat);

	TAutoConsoleVariable<int32> AutopilotLine(
		TEXT("ch.Test.AutopilotLine"), 0,
		TEXT("Test helper: the line of the track the scripted autopilot aims along where the track branches. 0 = the main line, 1.. = that branch."), ECVF_Cheat);

	TAutoConsoleVariable<int32> AutopilotOffOpenEdge(
		TEXT("ch.Test.AutopilotOffOpenEdge"), 0,
		TEXT("Test helper: 1 = ch.Test.AutopilotLateral is not held back where the track's edge on that side has no wall, so the autopilot drives off it (the test of a fall)."), ECVF_Cheat);

	TAutoConsoleVariable<float> AutopilotMaxKmh(
		TEXT("ch.Test.AutopilotMaxKmh"), 0.f,
		TEXT("Test helper: the scripted autopilot drives no faster than this (km/h). 0 = no limit."), ECVF_Cheat);

	TAutoConsoleVariable<float> AutopilotMaxKmhFrom(
		TEXT("ch.Test.AutopilotMaxKmhFrom"), 0.f,
		TEXT("Test helper: ch.Test.AutopilotMaxKmh holds only from this distance along the lap (cm) on. 0 = everywhere."), ECVF_Cheat);

	TAutoConsoleVariable<float> AutopilotBoostAt(
		TEXT("ch.Test.AutopilotBoostAt"), 0.f,
		TEXT("Test helper: the scripted autopilot holds the boost button from this simulation time (s) for ch.Test.AutopilotBoostFor seconds. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> AutopilotBoostFor(
		TEXT("ch.Test.AutopilotBoostFor"), 3.f,
		TEXT("Test helper: how long (s) ch.Test.AutopilotBoostAt holds the boost button."), ECVF_Cheat);

	TAutoConsoleVariable<int32> ScriptedInput(
		TEXT("ch.Test.ScriptedInput"), 0,
		TEXT("Test helper: ignore the driver and feed a fixed input sequence. 1 = drive test, 2 = drift and boost test, 3 = wall hit test, 4 = close pass along a wall, 5 = straight past a dummy (overtake), 6 = autopilot along the track line (laps), 7 = lean into a dummy beside (side contact), 8 = autopilot with two long drifts (drift chain), 9 = autopilot that presses the use-item button every 8 s, 10 = drift then boost while drifting (drift exit), 11 = drift, stick centred, then stick to the other side (drift slide), 12 = drift, let go, strong drift."), ECVF_Cheat);
}
